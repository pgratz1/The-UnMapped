#pragma once

// Ground cover of the 3D terrain preview (spec V3D-08 4, 5).
//
// Plain C++, no Godot types: the six cover kinds and their densities per
// ground type, the ground read at a tile centre, the keyed placement in
// 2 m tiles and the instance buffer. The cover cells (32 m) are a second
// NearCells (near_cells.hpp) with CoverParams. TerrainPreview
// (terrain_preview_cover.cpp) runs the placement on worker tasks and draws
// the instances with a fading shader; the unit tests
// (gdext/tests/cover_test.cpp) use this file without Godot.

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "terrain/ground.hpp"
#include "terrain/near_cells.hpp"
#include "terrain/terrain_data.hpp"

namespace unmapped::terrain {

struct DetailPlan;

inline constexpr int COVER_KIND_COUNT = 6;  // c0 grass tuft, c1 dry grass, c2 fern, c3 leaf litter, c4 twigs, c5 stones
inline constexpr std::array<const char*, COVER_KIND_COUNT> COVER_KIND_NAMES = {"grass tuft", "dry grass", "fern",
                                                                               "leaf litter", "twigs", "stones"};

// 4.1: expected count per 2 m tile in Q8 (256 = one per tile), by ground id 0 to 16.
extern const std::array<std::array<std::uint32_t, COVER_KIND_COUNT>, GROUND_TYPE_COUNT> COVER_DENSITY;
// 4.1: size range per kind (per mille of the model's own size).
struct CoverSize {
    int min_pm;
    int max_pm;
};
extern const std::array<CoverSize, COVER_KIND_COUNT> COVER_SIZE;

inline constexpr float COVER_FULL = 48.0f;  // m: full density to here
inline constexpr float COVER_END = 80.0f;   // m: gone by here
inline constexpr int COVER_CELL_TILES = 16; // tiles per cover cell side (32 m)
inline constexpr double COVER_CELL_M = 32.0;
inline constexpr double COVER_RADIUS_DEFAULT = 128.0;
inline constexpr float COVER_LOD1_FROM = 24.0f;
// The model size each cover kind is scaled to (m: the prep's height, for
// flat litter and ferns the card width); the grass tuft's 0.6 m since the
// V3D-08 tuning round (was 0.75 with the low clumps).
inline constexpr std::array<float, COVER_KIND_COUNT> COVER_TARGET_M = {0.8f, 0.7f, 0.8f, 0.6f, 0.8f, 0.25f};

// V3D-08 second tuning round (Paul, 2026-11-29: grass higher and much
// denser, but bursty): the grasses (c0, c1) vary in seeded patches, as
// V3D-06's roughness does. cover_patch is a value noise of two octaves
// (lattices of COVER_PATCH_M and COVER_PATCH_M / 3, weights 0.7 and 0.3) in
// [0, 1000]; cover_patch_density maps it to a count factor (per mille: 0
// up to 150, bare; 0 to 600 to 350, thin; 600 to 1300 to 650, sward; 1300
// to 2600 to 1000, thick stands) and cover_patch_height to a size factor
// (600 to 1600 per mille).
inline constexpr float COVER_PATCH_M = 18.0f;
inline constexpr std::uint64_t COVER_PATCH_KEY = 0x7633642D70617463ull;  // "v3d-patc"
[[nodiscard]] int cover_patch(std::uint64_t seed, float X, float Z) noexcept;
[[nodiscard]] int cover_patch_density(int patch) noexcept;
[[nodiscard]] int cover_patch_height(int patch) noexcept;
inline constexpr std::uint64_t COVER_KEY = 0x7633642D67636F76ull;  // "v3d-gcov"
inline constexpr double COVER_BOX_BELOW = 1.0;
inline constexpr double COVER_BOX_ABOVE = 2.0;

// 5.1: the cover cells' NearParams for a radius (default 128 m).
[[nodiscard]] NearParams cover_params(double radius);

// 4.2: what cover reads of the ground at one point.
struct CoverGround {
    std::uint8_t base = 0;
    std::uint8_t overlay = 0;
    std::uint8_t blend = 0;
    std::uint8_t painted = 0;
    std::uint8_t water = 0;
    std::int32_t slope_cm = 0;  // cm per m, the larger |dh| to the four neighbours
    std::int32_t R = 0;         // rough weight, per mille
    std::int32_t mw = 0;        // mountain weight, per mille
    std::int32_t calm = 0;      // pad calm, per mille (1000: a pad's calm core)
    bool land = false;          // E > 0
};

// The inputs of cover placement. Pointers and spans must outlive every use;
// the scene keeps them unchanged while a worker task reads them.
struct CoverInputs {
    const Layout* layout = nullptr;              // coarse
    std::span<const std::int16_t> elevation;     // coarse
    std::span<const std::uint8_t> water;         // coarse, empty when absent
    const GroundCells* cells = nullptr;          // coarse
    const GroundField* field = nullptr;          // the ground drawn (fine or coarse)
    std::span<const std::uint32_t> control;      // as imported, field.layout.n squared
    const DetailPlan* plan = nullptr;            // factors and pads; null with --ground-detail off
    std::uint64_t seed = 0;
    int density_pm = 1000;                       // --cover-density
};

// 4.2 at (X, Z): base, overlay and blend from the control at the nearest
// field vertex; painted, water and E from the coarse cell; the slope from
// the field; R, mw and the pads' calm from the plan (0 without one).
[[nodiscard]] CoverGround cover_ground_at(const CoverInputs& in, double X, double Z);
// 4.2: e of a kind (Q8 per tile), with the density multiplier.
[[nodiscard]] std::uint32_t cover_expected(const CoverGround& g, int kind, int density_pm);

struct CoverInstance {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    std::uint16_t yaw1024 = 0;
    std::uint16_t scale_pm = 0;
    std::uint8_t tint = 0;
    std::uint8_t fade = 0;
    std::uint8_t ground = 0;  // the tile's base id
};

// 4.3 for cover cell (i, j) (tiles 16 i to 16 i + 15 by 16 j to 16 j + 15),
// per kind, in placement order (v, u, kind, k).
[[nodiscard]] std::array<std::vector<CoverInstance>, COVER_KIND_COUNT> cover_candidates(const CoverInputs& in, int i, int j);
// The tile key and the jitter of 4.3.
[[nodiscard]] std::uint64_t cover_tile_hash(std::uint64_t seed, int u, int v) noexcept;
[[nodiscard]] float cover_jitter(std::uint64_t draw) noexcept;

// 5.2: 20 floats per instance: the 3 x 4 transform rows, the colour (the
// ground's tint for this kind times 0.9 + 0.2 tint/255) and the custom
// data (fade / 255, tint / 255, 0, 0). tints: linear RGB per ground id.
using CoverTints = std::array<std::array<float, 3>, GROUND_TYPE_COUNT>;
[[nodiscard]] std::vector<float> cover_buffer(std::span<const CoverInstance> instances, const CoverTints& tints);

// 5.3 as plain arithmetic: the instance's size factor at distance d with
// fade value cut in [0, 1).
[[nodiscard]] float cover_keep(float d, float cut, float full = COVER_FULL, float end = COVER_END) noexcept;

// 5.1: the cover grid (32 m cells, m = N / 2 per axis) with boxes from the
// field's lowest and highest vertex over the cell (and its border) - 1 m
// and + 2 m.
[[nodiscard]] NearGrid build_cover_grid(const Layout& coarse, const GroundField& field);

}  // namespace unmapped::terrain
