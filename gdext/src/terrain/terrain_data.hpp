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
#include "worldgen/stages/elevation.hpp"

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

// --- Heights and relief (V3D-11 headset feedback 1; P1-07, spec V3D-13 16) ---------

// The frame the preview's rules work in: the relief reading of the world
// file, a stored height unit read as a decimetre above and below sea level.
// It is the frame the generator writes its own height and slope tuning in
// (worldgen/stages/elevation.hpp: above sea level a value is a relief value,
// true = 0.4 x relief), and the frame every height and slope threshold of
// gdext/src/terrain/ was calibrated in (the `_DM` constants, the slope units
// g). Since P1-07 the true height is worldgen::height_mm; the relief reading
// is derived from it here and nowhere else: relief_mm(e) = height_mm(e) x
// HEIGHT_SEA_MM / HEIGHT_LAND_MM above sea level, height_mm(e) below.
[[nodiscard]] constexpr std::int64_t relief_mm(std::int64_t e) noexcept {
    // height_mm takes 32-bit heights only (P6-01 9.2) and is linear on each side of the sea, so the unit steps
    // carry the conversion and sums of heights (64-bit) stay exact.
    return e > 0 ? e * (worldgen::height_mm(1) / worldgen::HEIGHT_LAND_MM * worldgen::HEIGHT_SEA_MM) : e * -worldgen::height_mm(-1);
}
// The true height of a relief height above sea level, per unit: 0.4.
inline constexpr float TRUE_K = static_cast<float>(worldgen::HEIGHT_LAND_MM) / static_cast<float>(worldgen::HEIGHT_SEA_MM);
// The same in per mille (the slope rules' "target relief", 400).
inline constexpr std::int32_t TRUE_KQ = static_cast<std::int32_t>(1000 * worldgen::HEIGHT_LAND_MM / worldgen::HEIGHT_SEA_MM);
static_assert(relief_mm(1) == 100 && relief_mm(-3) == -300 && relief_mm(0) == 0 && TRUE_KQ == 400);

// What is drawn: relief heights above sea level (0 m, the sea plane) at
// sea + (h - sea) k, at or below it unscaled (the sea floor, the shore
// line). Lakes and rivers are part of the height field (a lake's surface is
// e + depth, both land units), so they scale with the land they lie on.
// k = TRUE_K x --relief: at --relief 1 (the default) the drawn surface is
// the true one, worldgen::height_mm; another --relief is a drawing-time
// exaggeration of it (the world file is unchanged). k = 1 (--relief 2.5)
// draws the relief reading itself, the look before P1-07. Rules that
// classify by height or slope read the relief reading (unmap, or the
// elevation layer), so the same places are snow, rock and forest at every k.
inline constexpr float SEA_LEVEL_M = 0.0f;
inline constexpr double RELIEF_MIN = 0.75;
inline constexpr double RELIEF_MAX = 2.5;

struct Relief {
    float k = 1.0f;
    [[nodiscard]] bool identity() const noexcept { return k == 1.0f; }
    [[nodiscard]] float map(float h) const noexcept {
        return identity() || h <= SEA_LEVEL_M ? h : SEA_LEVEL_M + (h - SEA_LEVEL_M) * k;
    }
    // The relief height of a drawn height (map's inverse; exact at k = 1).
    [[nodiscard]] float unmap(float h) const noexcept {
        return identity() || h <= SEA_LEVEL_M ? h : SEA_LEVEL_M + (h - SEA_LEVEL_M) / k;
    }
};

// The Relief of a --relief value (k = TRUE_K x option; TRUE_K exactly at 1).
[[nodiscard]] Relief relief_of_option(float option) noexcept;
// The --relief value of a Relief (k / TRUE_K; exactly 1 at TRUE_K).
[[nodiscard]] float relief_option(const Relief& relief) noexcept;
// The default: --relief 1, the true surface.
[[nodiscard]] inline Relief true_relief() noexcept { return Relief{TRUE_K}; }

// The value of --relief: a number from 0.75 to 2.5; nullopt with problem set
// to "--relief <text>: a number from 0.75 to 2.5" otherwise.
[[nodiscard]] std::optional<float> parse_relief(std::string_view text, std::string& problem);

// k as printed: at most two decimals, no trailing zeros ("0.6", "0.35", "1").
[[nodiscard]] std::string relief_label(float k);
// relief_label of the --relief value of a Relief ("1" at the default).
[[nodiscard]] std::string relief_option_label(const Relief& relief);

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
// V3D-15 4: the keys line of V3D-14, kept for the scripted runs (their
// pictures can show it; spec V3D-15 7, W1) and the VR mirror window.
inline constexpr const char* HUD_KEYS_V3D14 =
    "WASD move, E/Q up/down, Ctrl fast, wheel speed, R start, T trees, G ground, J detail, H hide, K textures, L light, V models, C cover, F fog, X corruption, P quality, O water, Y time, I moods";
// V3D-15 4: the flat walk's two help lines.
inline constexpr const char* HUD_KEYS =
    "WASD move, mouse look, Space jump (twice: fly; flying: up), Shift sneak (flying: down), Ctrl or W twice sprint, wheel fly speed, B tour, N marker, Y time of day, F1 or H text, F2 picture, F3 details, F11 full screen, Esc frees the mouse";
inline constexpr const char* HUD_ALT_KEYS =
    "Alt+ R start, T trees, G ground, J detail, K textures, L light, V models, C cover, F fog, X corruption, P quality, O water, I moods, M markers, Z wind, N mist, U weather";
// The mouse line under it (Paul, 2026-11-29).
inline constexpr const char* HUD_MOUSE =
    "mouse looks (Esc frees the cursor, a click in the view captures it); hold the right button and left-click to show what is under the pointer";

// One decimal, without a negative zero ("12.5", "-0.1", "0.0").
[[nodiscard]] std::string one_decimal(double value);

}  // namespace unmapped::terrain
