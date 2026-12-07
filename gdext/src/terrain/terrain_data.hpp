#pragma once

// Terrain data of the 3D terrain preview (spec V3D-01 sections 5 and 6).
//
// Plain C++, no Godot types: the layout of a world's map on Terrain3D's
// region grid, the height and colour buffers built from the world's layers,
// the conversions between cells and world metres, and the HUD line of 8.4.
// TerrainPreview (terrain_preview.hpp) turns the buffers into Godot images;
// the unit tests (gdext/tests/) use this file without Godot.
//
// Floating point is allowed here: nothing computed in this file reaches a
// world file (the preview opens world.db read-only).

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "worldgen/inspect/geography.hpp"

namespace unmapped::terrain {

inline constexpr float CELL_M = 16.0f;         // metres per cell and per vertex (5.1)
inline constexpr int REGION_SIZE = 256;        // vertices per region side (5.1)
inline constexpr std::uint8_t A_NEUTRAL = 128; // colour-map alpha: roughness unchanged (5.3, V7)

struct Layout {
    int n = 0;              // map side in cells (512, 1024 or 2048)
    float spacing = CELL_M; // vertex spacing in metres
    int region_size = REGION_SIZE;
    int region_min = 0;     // lowest region location on each axis: -n/512
    int region_count = 0;   // regions per axis: n/256
    float origin = 0.0f;    // X and Z of vertex (0, 0): -8n
};

struct Vec2 {
    float x = 0.0f;
    float z = 0.0f;
};

struct CellHit {
    int x = 0;
    int y = 0;
    bool inside = false;
};

// The layout for a width x height elevation layer; nullopt with problem set
// to 5.1's refusal text unless width = height is 512, 1024 or 2048.
[[nodiscard]] std::optional<Layout> layout_for(int width, int height, std::string& problem);

// n*n heights in metres, row-major (5.2). water_depth empty means absent.
// Throws std::invalid_argument when a non-empty span is not n*n long.
[[nodiscard]] std::vector<float> build_heights(const Layout& layout, std::span<const std::int16_t> elevation,
                                               std::span<const std::uint16_t> water_depth);

// 4*n*n bytes RGBA (5.3). biome empty (or no biome records) means grey.
// Throws std::invalid_argument when a non-empty biome span is not n*n long.
[[nodiscard]] std::vector<std::uint8_t> build_colours(const Layout& layout, std::span<const std::uint8_t> biome,
                                                      std::span<const worldgen::inspect::BiomeRecord> records);

// The number of cells whose code has no biome record (drawn magenta).
[[nodiscard]] std::size_t unknown_biome_cells(std::span<const std::uint8_t> biome,
                                              std::span<const worldgen::inspect::BiomeRecord> records);

// 0xRRGGBB of the record keyed `ocean`, else 0x183878 (5.4).
[[nodiscard]] std::uint32_t sea_colour(std::span<const worldgen::inspect::BiomeRecord> records);

// (X, Z) of cell (x, y): 16 (x - n/2), 16 (y - n/2).
[[nodiscard]] Vec2 cell_to_world(const Layout& layout, int x, int y);

// The cell nearest to (X, Z); inside iff it is a cell of the map.
[[nodiscard]] CellHit world_to_cell(const Layout& layout, float X, float Z);

// The largest of the four heights around (X, Z), clamped to the map (6).
[[nodiscard]] float ground_clamp(const Layout& layout, std::span<const float> heights, float X, float Z);

// Bilinear height at (X, Z), clamped to the map (6; HUD only).
[[nodiscard]] float sample_bilinear(const Layout& layout, std::span<const float> heights, float X, float Z);

// The lower of the two triangulations of the cell square at (X, Z), with
// the grid point of sample_bilinear (spec V3D-02 6.5): never above the
// surface Terrain3D draws.
[[nodiscard]] float ground_low(const Layout& layout, std::span<const float> heights, float X, float Z);

// The surface Terrain3D draws near its clipmap target (LOD 0, no geomorph):
// each cell square split along its (i, j)-(i + 1, j + 1) diagonal. The
// one of the two triangulations that ground_low takes the lower of.
[[nodiscard]] float ground_drawn_on(const Layout& layout, std::span<const float> heights, float X, float Z);

// --- Relief preview (V3D-11, headset feedback 1) -------------------------------------

// --relief k: a drawing-time preview of lower mountains; the world file is
// unchanged. Heights above sea level (0 m, the sea plane) are drawn at
// sea + (h - sea) k; heights at or below it (the sea floor, the shore line)
// are unscaled. Lakes and rivers are part of the height field (a lake's
// surface is e + depth), so they scale with the land they lie on. k = 1 is
// the identity, exactly. Rules that classify by height or slope read the
// world's own heights (unmap, or the elevation layer), so the same places
// are snow, rock and forest at every k.
inline constexpr float SEA_LEVEL_M = 0.0f;
inline constexpr double RELIEF_MIN = 0.3;
inline constexpr double RELIEF_MAX = 1.0;

struct Relief {
    float k = 1.0f;
    [[nodiscard]] bool identity() const noexcept { return k == 1.0f; }
    [[nodiscard]] float map(float h) const noexcept {
        return identity() || h <= SEA_LEVEL_M ? h : SEA_LEVEL_M + (h - SEA_LEVEL_M) * k;
    }
    // The world's height of a drawn height (map's inverse; exact at k = 1).
    [[nodiscard]] float unmap(float h) const noexcept {
        return identity() || h <= SEA_LEVEL_M ? h : SEA_LEVEL_M + (h - SEA_LEVEL_M) / k;
    }
};

// The value of --relief: a number from 0.3 to 1.0; nullopt with problem set
// to "--relief <text>: a number from 0.3 to 1.0" otherwise.
[[nodiscard]] std::optional<float> parse_relief(std::string_view text, std::string& problem);

// k as printed: at most two decimals, no trailing zeros ("0.6", "0.35", "1").
[[nodiscard]] std::string relief_label(float k);

// map() over every height (nothing at k = 1).
void apply_relief(const Relief& relief, std::span<float> heights) noexcept;

// --- Rock relief (spec V3D-13 4.4) -------------------------------------------------

// R (drawn mm) per fine vertex in tiles of 64 m (per x per vertices; absent
// tile: 0). Built by rock_relief.cpp; empty without the rock relief layer.
struct RockTiles {
    int v = 0;       // vertices per side of the field
    int per = 16;    // vertices per tile side
    int tiles = 0;   // per side
    std::vector<std::int32_t> slot;  // tile -> offset / (per per), -1 none
    std::vector<std::int32_t> pool;  // mm
    [[nodiscard]] bool empty() const noexcept { return pool.empty(); }
    [[nodiscard]] std::int32_t at(int xf, int yf) const noexcept;
    [[nodiscard]] std::size_t bytes() const noexcept { return slot.size() * 4 + pool.size() * 4; }
};

// --- The ground field (spec V3D-06 8) ----------------------------------------------

// The heights Terrain3D draws: with ground detail the fine field at spacing
// s (layout.n = V = N f vertices per side, origin -8N, so cell_to_world and
// world_to_cell work on fine vertices), without it the 16 m buffer (f = 1).
// Kept here rather than in detail.hpp so that the vegetation and marker
// headers can name it without the detail code.
struct GroundField {
    Layout layout;
    std::vector<float> heights;
    int f = 1;
    // The relief the heights are drawn at (already applied to them); rules
    // that classify by slope or by height read relief.unmap of them, or
    // world_equiv (rock_relief.hpp) where the rock relief layer is on.
    Relief relief;
    // V3D-13: R per fine vertex (empty: no rock relief).
    RockTiles rock;
};

// A field of f = 1 over the coarse buffer (--ground-detail off).
[[nodiscard]] GroundField coarse_field(const Layout& layout, std::vector<float> heights);

// V3D-06 8: the one height query, ground_low on the field; and ground_clamp
// on the field (the camera). Thread-safe readers of an immutable field.
[[nodiscard]] float ground_height(const GroundField& field, float X, float Z);
[[nodiscard]] float ground_top(const GroundField& field, float X, float Z);
// V3D-11 (headset feedback 1): the drawn surface on the field, continuous
// across cells; what the VR rig stands on. ground_top (the largest corner)
// stood the rig up to a cell's corner spread above the drawn ground and
// stepped at every cell edge.
[[nodiscard]] float ground_drawn(const GroundField& field, float X, float Z);
// Headset feedback 2: the steepest rise per metre of the drawn triangle
// under (X, Z) (the triangle of ground_drawn).
[[nodiscard]] float ground_drawn_slope(const GroundField& field, float X, float Z);
// The field at coarse cell (cx, cy): fine vertex (cx f, cy f).
[[nodiscard]] float field_at_cell(const GroundField& field, int cx, int cy);

// --- HUD (8.4) ------------------------------------------------------------------

// What the HUD reads of a world. Spans empty when the layer is absent.
struct HudWorld {
    const Layout* layout = nullptr;
    std::span<const float> heights;
    // V3D-06 10: the "above ground" value from the field when set.
    const GroundField* field = nullptr;
    std::span<const std::int16_t> elevation;
    std::span<const std::uint16_t> water_depth;
    std::span<const std::uint8_t> biome;
    std::span<const std::uint16_t> region;
    // Name of a biome code ("" when unknown) and of a region id ("" when none).
    std::function<std::string(std::int64_t)> biome_name;
    std::function<std::string(std::int64_t)> region_name;
};

// The first HUD line for a camera at (X, Y, Z) metres flying at speed m/s
// with the given frame rate.
[[nodiscard]] std::string hud_line(const HudWorld& world, float X, float Y, float Z, float speed, int fps);

// The key line under it.
inline constexpr const char* HUD_KEYS =
    "WASD move, E/Q up/down, Ctrl fast, wheel speed, R start, T trees, G ground, J detail, H hide, K textures, L light, V models, C cover, F fog, X corruption, P quality, O water";
// The mouse line under it (Paul, 2026-11-29).
inline constexpr const char* HUD_MOUSE =
    "mouse looks (Esc frees the cursor, a click in the view captures it); hold the right button and left-click to show what is under the pointer";

// One decimal, without a negative zero ("12.5", "-0.1", "0.0").
[[nodiscard]] std::string one_decimal(double value);

}  // namespace unmapped::terrain
