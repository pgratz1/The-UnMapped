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
#include "terrain/water.hpp"

namespace unmapped::terrain {

struct DetailPlan;
struct VegetationInputs;
struct RockExclusion;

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
// V3D-12 r11 (headset feedback 7, item 3): cover's LOD switch is per
// instance with a dither band of +-COVER_LOD_SOFT of its distance (the
// models' block), and these kinds draw their LOD 0 at both: c6 meadow herbs,
// c7 tall grass, c10 reeds, c11 silver grass.
inline constexpr float COVER_LOD_SOFT = 0.2f;
[[nodiscard]] constexpr bool cover_keeps_lod0(int kind) noexcept { return kind == 6 || kind == 7 || kind == 10 || kind == 11; }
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
// V3D-10 reduction round 2: `lead` metres more of streaming radius than
// drawn (vr: COVER_LEAD_VR), so a cell is computed and attached before it
// comes into view at the fly speed; what is drawn (visible_max, the ranges)
// still follows `radius`.
inline constexpr double COVER_LEAD_VR = 48.0;
[[nodiscard]] NearParams cover_params(double radius, double lead = 0.0);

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
    std::uint8_t rock = 11;     // headset feedback 5 (T): the coarse cell's rock patch (11, 15 or 16; 11 without look.rock)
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
    std::span<const std::uint16_t> water_depth;  // coarse, empty when absent (c10's water level)
    // V3D-10 reduction round 2 (Paul, 2026-11-29): reeds (c10) on open wet
    // ground only, none on wood types (2 forest floor, 3 carr, at the tile
    // or its coarse cell) and none within REED_CANOPY_M of a tree (a
    // candidate of kind 0 or 1 of `trees`; none tested when null). False:
    // V3D-09's rule (wet carr and a quarter of a bank under trees), kept by
    // --look-v3d09 all.
    bool reeds_open = false;
    const VegetationInputs* trees = nullptr;
    // Headset feedback 3 (N): when set, no instance inside a boulder's
    // footprint (rock_footprint.hpp); null: none left out.
    const RockExclusion* rocks = nullptr;
    // V3D-12 4.3: when set, the water filter (reeds c10 by the reed rule,
    // the others by the cover rule); river_cells: river cells admit cover.
    const WaterFilter* water_filter = nullptr;
    bool river_cells = false;
    bool rock_look = true;  // headset feedback 5 (T): stones take the cell's rock variant (as boulders), else 11
    // V3D-14 6.12 (--bog-plants): reeds and sedges beside and in the margin
    // of still and slow water (bog.hpp); needs water_filter. False: cover
    // exactly as before.
    bool bog = false;
    // V3D-14 r10 (6.12): engineer's aid UNMAPPED_BOG_R9=1: the shore reeds
    // as r9 built them (the coarse rings' edge reeds, no stretch), for
    // counting against r10 in one build. Off in every shipped path.
    bool bog_r9 = false;
};
inline constexpr float REED_CANOPY_M = 5.0f;
// The reed rule's wood types.
[[nodiscard]] constexpr bool reed_wood_type(int base) noexcept { return base == 2 || base == 3; }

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
    std::uint8_t cell = 0;    // V3D-09 3.4: the atlas cell (0 for every V3D-08 kind)
    std::uint8_t blight = 0;  // tune 2: the tile's corruption c / 4 (row 7's colour factor in cover_buffer)
    std::uint8_t brown = 0;   // c8 to c11: the dry share x 255 / 1000 (towards brown in cover_buffer)
    std::uint8_t rock = 0;    // headset feedback 5 (T): c5 the rock patch id its tint is read by, 0 the ground
};

// 4.3 for cover cell (i, j) (tiles 16 i to 16 i + 15 by 16 j to 16 j + 15),
// per kind, in placement order (v, u, kind, k).
[[nodiscard]] std::array<std::vector<CoverInstance>, COVER_KIND_COUNT> cover_candidates(const CoverInputs& in, int i, int j);
// The tile key and the jitter of 4.3.
[[nodiscard]] std::uint64_t cover_tile_hash(std::uint64_t seed, int u, int v) noexcept;
[[nodiscard]] float cover_jitter(std::uint64_t draw) noexcept;

// 5.2: 20 floats per instance: the 3 x 4 transform rows, the colour (the
// ground's tint for this kind times 0.9 + 0.2 tint/255) and the custom
// data (fade / 255, tint / 255, cell / 8, 0; V3D-09 3.4: the atlas cell in
// z, 0 for V3D-08's instances). tints: linear RGB per ground id.
// The colour of an instance is tints[rock] for a stone (rock != 0), else tints[ground].
using CoverTints = std::array<std::array<float, 3>, GROUND_TYPE_COUNT>;
[[nodiscard]] std::vector<float> cover_buffer(std::span<const CoverInstance> instances, const CoverTints& tints);

// 5.3 as plain arithmetic: the instance's size factor at distance d with
// fade value cut in [0, 1).
[[nodiscard]] float cover_keep(float d, float cut, float full = COVER_FULL, float end = COVER_END) noexcept;

// 5.1: the cover grid (32 m cells, m = N / 2 per axis) with boxes from the
// field's lowest and highest vertex over the cell (and its border) - 1 m
// and + 2 m.
[[nodiscard]] NearGrid build_cover_grid(const Layout& coarse, const GroundField& field);


// --- V3D-09 3.4 and 7.4: kinds c6 and c7, atlas cells, corruption ------------------

// V3D-09 3.4 (c6, c7) and the scan kinds of V3D-09's fern pass (c8 to c11,
// Paul 2026-11-29; README "Ferns, reeds and silver grass").
inline constexpr int COVER_KIND_COUNT_V9 = 12;  // c6 meadow herbs, c7 tall grass, c8 bracken, c9 ferns, c10 reeds, c11 silver grass
inline constexpr std::array<const char*, COVER_KIND_COUNT_V9> COVER_KIND_NAMES_V9 = {
    "grass tuft", "dry grass", "fern", "leaf litter", "twigs", "stones", "meadow herbs", "tall grass",
    "bracken", "ferns", "reeds", "silver grass"};
// 4.1's table with the columns c6 and c7 of 3.4 (grassland's c6 205 before
// the meadow factor; c7 154 where cover_patch >= 650, else 0) and the base
// densities of c8 to c11 before their own factors (cover_candidates_v9).
extern const std::array<std::array<std::uint32_t, COVER_KIND_COUNT_V9>, GROUND_TYPE_COUNT> COVER_DENSITY_V9;
extern const std::array<CoverSize, COVER_KIND_COUNT_V9> COVER_SIZE_V9;
// c8 to c11 are scaled by their height (the manifest's height_m is the
// mesh's height for them, not its largest extent).
inline constexpr std::array<float, COVER_KIND_COUNT_V9> COVER_TARGET_M_V9 = {0.8f, 0.7f, 0.8f, 0.6f, 0.8f, 0.25f, 0.65f, 1.1f,
                                                                             0.75f, 0.4f, 2.0f, 1.5f};
inline constexpr int COVER_TALL_PATCH = 650;
// 3.4: the meadow factor m (per mille) of a cover_patch value: 0 below 300,
// rising linearly to 2,000 at 500, falling to 0 at 700.
[[nodiscard]] int meadow_factor(int patch) noexcept;
// 4.2 on COVER_DENSITY_V9 (kinds 0 to 7); for kinds 0 to 5 equal to cover_expected.
[[nodiscard]] std::uint32_t cover_expected_v9(const CoverGround& g, int kind, int density_pm);
// 3.4: the atlas cells allowed for kind (2 or 6) on ground `ground`, among
// the first `cells` of the asset's atlas (empty: cell 0); c8 to c11 every
// cell on every ground.
[[nodiscard]] std::vector<int> cover_cells_allowed(int kind, int ground, int cells);

// --- c8 to c11: bracken, ferns, reeds, silver grass ---------------------------------

// Seeded patch fields of their own (as cover_patch, other keys and lattices),
// in [0, 1000].
inline constexpr std::uint64_t BRACKEN_PATCH_KEY = 0x7633642D6272616Bull;  // "v3d-brak"
inline constexpr std::uint64_t FERN_PATCH_KEY = 0x7633642D6665726Eull;     // "v3d-fern"
inline constexpr std::uint64_t REED_PATCH_KEY = 0x7633642D72656564ull;     // "v3d-reed"
inline constexpr std::uint64_t SILVER_PATCH_KEY = 0x7633642D73696C76ull;   // "v3d-silv"
inline constexpr float BRACKEN_PATCH_M = 30.0f;
inline constexpr float FERN_PATCH_M = 9.0f;
inline constexpr float REED_PATCH_M = 14.0f;
inline constexpr float SILVER_PATCH_M = 40.0f;
[[nodiscard]] int cover_patch_keyed(std::uint64_t seed, std::uint64_t key, float lattice_m, float X, float Z) noexcept;
// Count factors (per mille) of those patch values: bracken 0 below 450, 2000
// at 750, 2500 at 1000 (dense stands with gaps); ferns 0 below 400, 2000
// from 800; reeds 0 below 250, 1000 at 450, 1600 from 800 (belts with
// gaps); silver grass 0 below 350, 3000 from 900 (loose groups).
[[nodiscard]] int bracken_patch_factor(int patch) noexcept;
[[nodiscard]] int fern_patch_factor(int patch) noexcept;
[[nodiscard]] int reed_patch_factor(int patch) noexcept;
[[nodiscard]] int silver_patch_factor(int patch) noexcept;
// Bracken grows under broadleaf and mixed woods: 1000 up to 400 m, falling
// to 0 at 900 m (where the conifers take over, species_draw_at); metres of
// the relief reading (elevation_dm is the stored unit; 160 m and 360 m true
// since P1-07, terrain_data.hpp).
[[nodiscard]] int bracken_altitude_factor(int elevation_dm) noexcept;

// The nearest fresh water (river 1 or lake 2; never the sea, 3) within
// `reach` coarse cells (Chebyshev) of the point's coarse cell, ring by ring,
// each ring scanned row by row: ring 0 when none, and that cell's water
// level in metres (a lake's surface e + depth, a river cell's e).
struct FreshWater {
    int ring = 0;
    float level = 0.0f;
};
inline constexpr int REED_REACH = 3;
[[nodiscard]] FreshWater fresh_water_near(const CoverInputs& in, double X, double Z, int reach = REED_REACH);
// Ferns like wet ground: 1000 with no water near, else 1000 + 3000 x (1000,
// 667, 333)[ring - 1] / 1000.
[[nodiscard]] int fern_wet_factor(int ring) noexcept;
// Reeds at a water's edge (Q8 per tile, before the patch and 4.2's
// modifiers): 768 x (1000, 550, 200)[ring - 1] / 1000, times the height
// factor (0 below 0.6 m under the level, 1000 up to 0.5 m above it, 0 at
// 1.5 m), the flat factor (1000 up to a slope of 15 cm per m, 0 at 35) and
// a quarter on forest floor (reeds want light); with `open` (round 2) 0 on
// the wood types instead.
// Only on land types 1 to 8; 0 without fresh water near.
[[nodiscard]] std::uint32_t reed_edge_q8(const CoverGround& g, int ring, float dh_m, bool open = false) noexcept;
// Corruption (7.4 rows 4 and 5 for c8 to c11): thinned with the share
// dry * 7 / 10 (draw CORRUPT_THIN) and browned by the dry share.
inline constexpr int CORRUPT_THIN = 8;

struct CoverV9 {
    // The atlas cells of each kind's asset (the manifest's `cells`).
    std::array<int, COVER_KIND_COUNT_V9> cells = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
    // 7.3's grid (n * n coarse cells, per mille); empty: no corruption.
    std::span<const std::uint16_t> corruption;
};
// 4.3 with kinds 0 to 11 (the loop j = 0..11, so c0 to c5 are V3D-08's draws),
// the atlas cell of 3.4 (cell = allowed[(h >> 56) mod n]) and the
// corruption swaps of 7.4 at the tile's coarse cell: the bare threshold of
// c0 and c1 raised by c / 4, c0 drawn as c1 with the dry share, c6 dropped
// with 1 - its keep share. With no corruption c0 to c5 equal cover_candidates.
[[nodiscard]] std::array<std::vector<CoverInstance>, COVER_KIND_COUNT_V9> cover_candidates_v9(const CoverInputs& in, int i, int j,
                                                                                             const CoverV9& v9);


// Headset feedback 5 (T, small rocks): stones (c5) are drawn with a boulder
// model scaled to STONE_WIDTH_M across (its largest horizontal extent, base
// at y = 0), not the decimated pebble set of stone_01 (80 triangles for
// about ten pebbles). A stone lies on the lowest ground under its outline
// (the centre and four points STONE_FOOT_R_M x scale away, as boulders do)
// and sinks STONE_SINK_M x scale into it (about a quarter of its height), so
// no side floats on a slope.
inline constexpr float STONE_WIDTH_M = 0.30f;
inline constexpr float STONE_FOOT_R_M = 0.14f;
inline constexpr float STONE_SINK_M = 0.035f;
[[nodiscard]] float stone_settle_y(const GroundField& field, float X, float Z, std::uint16_t scale_pm);

// A plain indexed triangle mesh (positions, normals, UVs, tangents optional:
// empty or one per vertex).
struct PlainMesh {
    std::vector<std::array<float, 3>> pos;
    std::vector<std::array<float, 3>> nrm;
    std::vector<std::array<float, 2>> uv;
    std::vector<std::array<float, 4>> tan;
    std::vector<std::int32_t> idx;
};
// Vertex clustering on grid^3 cells of the mesh's bounding box: one vertex
// per occupied cell (position, UV and tangent the mean of its vertices,
// normal the normalised sum), cells numbered in order of first use by the
// index list; a triangle is kept when its three cells differ and no earlier
// kept triangle has the same three cells in the same turn. Deterministic.
[[nodiscard]] PlainMesh cluster_mesh(const PlainMesh& in, int grid);
// The largest grid of 2 to 8 whose clustered mesh has at most max_tris
// triangles (and at least 4), clustered; grid 2's when none.
[[nodiscard]] PlainMesh cluster_mesh_to(const PlainMesh& in, std::size_t max_tris);
inline constexpr std::size_t STONE_FAR_TRIS = 32;

}  // namespace unmapped::terrain
