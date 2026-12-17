#pragma once

// Vegetation of the 3D terrain preview (spec V3D-02 section 6).
//
// Plain C++, no Godot types: the five placeholder kinds, their densities
// per ground type, and the deterministic placement from the world seed and
// cell coordinates, with the instance cap. TerrainPreview hands the result
// to Terrain3D's instancer; the unit tests (gdext/tests/vegetation_test.cpp)
// use this file without Godot.

#include <array>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

#include "terrain/alpine.hpp"
#include "terrain/ground.hpp"
#include "terrain/terrain_data.hpp"
#include "terrain/water.hpp"

namespace unmapped::terrain {

inline constexpr int VEGETATION_KINDS = 5;  // mesh ids 0 broadleaf, 1 conifer, 2 shrub, 3 reed, 4 snag
inline constexpr std::uint64_t DEFAULT_INSTANCE_CAP = 2000000;
inline constexpr std::uint64_t MAX_INSTANCE_CAP = 4000000;

struct VegetationKindInfo {
    const char* name;
    int lods;
    float lod0_range;  // m
    float lod1_range;  // m; 0 with one LOD
    int scale_min_pm;  // per mille
    int scale_max_pm;
};

// Table 6.1, indexed by mesh id.
extern const std::array<VegetationKindInfo, VEGETATION_KINDS> VEGETATION_KINDS_INFO;

// One row of 6.3 per land type 0 to 10.
struct VegetationDensity {
    int fallback_timber;  // t when the timber layer is absent
    int conifer_c0;       // %
    int tree_q8;          // trees (Q8 per cell) at t = 255: 393 (60 per ha), 983 (150) on forest types
    int shrub_q8;
    int reed_q8;
    int snag_q8;
};

extern const std::array<VegetationDensity, 11> VEGETATION_DENSITY;

// 6.3: the expected counts (Q8 per cell) of the five kinds on a land type
// with timber t at elevation E (relief decimetres: the stored unit,
// terrain_data.hpp).
[[nodiscard]] std::array<std::uint32_t, VEGETATION_KINDS> expected_counts(std::uint8_t type, int timber,
                                                                          std::int64_t elevation_dm);

// 6.4: SplitMix64's mix and the per-world key.
[[nodiscard]] std::uint64_t mix64(std::uint64_t z) noexcept;
[[nodiscard]] std::uint64_t scatter_key(std::uint64_t seed) noexcept;

// An instance's offset from its cell's vertex, one axis (Paul, 2026-11-27;
// replaces 6.4's jx, jz in [-6, 6) from bits 0 to 19 of h, which left a
// 4 m empty lane between cells, so trees stood in rows 16 m apart). Each
// axis has its own keyed draw, mix64(h ^ JITTER_KEY_X) and
// mix64(h ^ JITTER_KEY_Z); its top 10 bits k give (2k + 1) / 128 - 8 m:
// 1024 steps of 1/64 m covering the whole cell, [-7.992, 7.992], so the
// nearest vertex is still the instance's own cell.
inline constexpr std::uint64_t JITTER_KEY_X = 0x6A09E667F3BCC909ull;
inline constexpr std::uint64_t JITTER_KEY_Z = 0xBB67AE8584CAA73Bull;
[[nodiscard]] float cell_jitter(std::uint64_t draw) noexcept;

struct Instance {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    std::uint16_t yaw1024 = 0;
    std::uint16_t scale_pm = 0;
    std::uint8_t tint = 0;
    // V3D-08 6.2: the instance's hash h of 6.4 and its cell's ground type,
    // read only by the species choice.
    std::uint8_t ground = 0;
    std::uint64_t hash = 0;
    // Headset feedback 2: the drawn ground at (x, z) and its slope (rise per
    // metre), from which instance_floats sinks a model by its own foot.
    float drawn = 0.0f;
    float slope = 0.0f;
    // V3D-08 second tuning round: the instance's place, read only by the
    // species choice (species_draw_at), all from its terrain cell: the
    // elevation (dm), how much the cell faces north (0 to 255: the uphill
    // gradient towards +Z, 255 at 0.4), how steep it is (255 at a gradient
    // of 0.8), how near fresh water is (255 one cell away, 170 two, 85
    // three) and how poor its timber is (255 - timber), and the hash of its
    // stand (the nearest seeded site on a jittered 288 m grid).
    std::int16_t elevation_dm = 0;
    std::uint8_t north = 0;
    std::uint8_t steep = 0;
    std::uint8_t river = 0;
    std::uint8_t poor = 0;
    std::uint32_t stand = 0;
    // V3D-13 4.10: 1 + the instance's wandering relative height t_eff on its
    // mountain (alpine.hpp) where the mountain rule placed it (gate at least
    // ALP_CLASS_GATE); 0 elsewhere. Read by the place class and the species.
    std::int16_t alpine = 0;
};

// The place fields above for terrain cell (x, y). The stand's sites: one per
// STAND_CELLS x STAND_CELLS block of terrain cells, jittered by a keyed draw.
inline constexpr int STAND_CELLS = 18;  // 288 m
inline constexpr std::uint64_t STAND_KEY = 0x5354414E44535421ull;  // "STANDST!"
struct InstancePlace {
    std::int16_t elevation_dm = 0;
    std::uint8_t north = 0;
    std::uint8_t steep = 0;
    std::uint8_t river = 0;
    std::uint8_t poor = 0;
    std::uint32_t stand = 0;
};
struct VegetationInputs;
struct RockExclusion;
[[nodiscard]] InstancePlace instance_place(const VegetationInputs& in, int x, int y);

struct Placement {
    std::array<std::vector<Instance>, VEGETATION_KINDS> kinds;  // kept, in placement order
    std::uint64_t candidates = 0;                               // S
    std::uint64_t cap = 0;                                      // B
    [[nodiscard]] std::uint64_t kept() const noexcept {
        std::uint64_t n = 0;
        for (const auto& k : kinds) {
            n += k.size();
        }
        return n;
    }
};

// 6.3, 6.4. timber and water empty when absent. Throws std::invalid_argument
// on a size mismatch. Built on place_candidates over the whole map.
[[nodiscard]] Placement place_vegetation(const Layout& layout, std::span<const float> heights,
                                         std::span<const std::int16_t> elevation, std::span<const std::uint8_t> timber,
                                         std::span<const std::uint8_t> water, const GroundCells& cells,
                                         std::uint64_t seed, std::uint64_t cap, const GroundField* ground = nullptr);

// --- Tiers (spec V3D-03 4, 5) -------------------------------------------------------

// One candidate of 6.4 before any cap: the instance, its keyed thin draw and
// its mesh id.
struct Candidate {
    Instance instance;
    std::uint32_t thin = 0;
    std::uint8_t kind = 0;
};

// The inputs of a placement, as place_vegetation's arguments. timber and
// water empty when absent. The pointers and spans must outlive every use;
// the scene keeps them unchanged while a worker task reads them.
struct VegetationInputs {
    const Layout* layout = nullptr;
    std::span<const float> heights;
    std::span<const std::int16_t> elevation;
    std::span<const std::uint8_t> timber;
    std::span<const std::uint8_t> water;
    const GroundCells* cells = nullptr;
    std::uint64_t seed = 0;
    // V3D-06 10: when set, Y = ground_height on this field (heights above
    // then only sizes the inputs); null: ground_low on heights, as before.
    const GroundField* ground = nullptr;
    // Headset feedback 3 (O): when set, a tree, snag or shrub candidate whose
    // trunk would stand inside a boulder's footprint (widened by
    // TREE_ROCK_MARGIN_M at its scale) is left out: the plant gives way to
    // the boulder (rock_footprint.hpp). Null: none left out.
    const RockExclusion* rocks = nullptr;
    // V3D-12 4.3: when set, a candidate the water filter drops is left out
    // (trees, shrubs and snags by the tree rule, reed clumps by the reed
    // rule); null: none. river_cells: river cells (water 1) admit candidates
    // (the filter keeps them out of the water).
    const WaterFilter* water_filter = nullptr;
    bool river_cells = false;
    // V3D-13 4.10: when set, trees, snags and shrubs on mountain cells follow
    // the mountain rule (alpine.hpp): more of them up the slopes, thinning
    // with height and slope to the tree line; null: V3D-11's rule. control:
    // the drawn fine control (control_v vertices per side at control_s m);
    // when set, a mountain candidate on bare ground (control_bare_pm at its
    // nearest vertex at least ALP_BARE_PM, its rock discounted by
    // alpine_soil_pm at the candidate, r15) is left out. alpine_kq: the
    // relief per mille (the soil's slope factor).
    const AlpineFrame* alpine = nullptr;
    std::span<const std::uint32_t> control;
    int control_v = 0;
    int control_s = 0;
    std::int32_t alpine_kq = 1000;
};
// The gate at which a mountain instance takes its class and species from
// its relative height (4.10).
inline constexpr std::int32_t ALP_CLASS_GATE = 300;

// 6.4's candidates of terrain cells x0 <= x < x1, y0 <= y < y1 (clamped to
// the map), in placement order (y, x, kind, k): the whole map's list
// filtered by cell. Throws std::invalid_argument on a size mismatch.
[[nodiscard]] std::vector<Candidate> place_candidates(const VegetationInputs& in, int x0, int y0, int x1, int y1);

// 4.1: the kinds of the far tier (trees and snags); shrubs and reeds are
// near-only.
inline constexpr std::array<bool, VEGETATION_KINDS> FAR_KIND = {true, true, false, false, true};
inline constexpr std::uint64_t DEFAULT_FAR_BUDGET = 2000000;  // Paul, 2026-11-27 (spec r1: 1,000,000)
inline constexpr std::uint64_t THIN_ALL = std::uint64_t{1} << 32;  // T when the budget holds every far candidate

// 4.2: the far tier. threshold T, far_candidates S_far, budget B;
// placement.kinds the far instances (thin < T) in placement order, ids 2
// and 3 empty; placement.candidates S (every kind), placement.cap B.
struct FarTier {
    std::uint64_t threshold = THIN_ALL;
    std::uint64_t far_candidates = 0;
    std::uint64_t budget = 0;
    Placement placement;
    // V3D-13 4.10.3 (r15): with the mountain rule, every tree candidate
    // (kinds 0 and 1, before the thinning) that took the mountain class
    // (Instance::alpine > 0), for the leaf litter under groups of trees:
    // radius LIT_RADIUS_M x its scale.
    std::vector<LitterTree> litter_trees;
};
[[nodiscard]] FarTier place_far_tier(const VegetationInputs& in, std::uint64_t budget);

// Whether a candidate belongs to the far tier of threshold T (4.2).
[[nodiscard]] inline bool is_far(const Candidate& c, std::uint64_t threshold) noexcept {
    return FAR_KIND[c.kind] && static_cast<std::uint64_t>(c.thin) < threshold;
}

// 4.2: Extra of near cell (i, j), terrain cells 16i to 16i + 15 and 16j to
// 16j + 15, per kind, in placement order.
[[nodiscard]] std::array<std::vector<Instance>, VEGETATION_KINDS> near_instances(const VegetationInputs& in, int i, int j,
                                                                                  std::uint64_t threshold);

// 7.2: 16 floats per instance, the 3 x 4 transform rows (basis row, origin
// component) then RGBA. tint_mode 0 grey (v, v, v), 1 the tier colours
// (v, 0.45 v, 0.45 v).
[[nodiscard]] std::vector<float> instance_buffer(std::span<const Instance> instances, std::uint8_t tint_mode);

// Headset feedback 2 (trees above the ground on slopes): an instance on the
// field stands on the drawn surface (ground_drawn), sunk by its foot's
// radius (root flare included) times its scale times the drawn slope, the
// slope taken at most FOOT_SLOPE_MAX (35 degrees), so that the downhill side
// of the foot is not in the air on slopes up to 35 degrees. With a model
// (instance_floats with the variant's foot radius) the radius is the
// model's; Instance::y (placeholders, the V3D-08 look, the pick) uses the
// kind's FOOT_RADIUS_M. Every tier of a model reads instance_floats, so the
// near models, the impostor cards and the far tier stand alike.
inline constexpr float FOOT_SLOPE_MAX = 0.7002f;  // tan 35 degrees
inline constexpr std::array<float, VEGETATION_KINDS> FOOT_RADIUS_M = {1.5f, 1.5f, 0.3f, 0.0f, 1.0f};
// radius_m: at the instance's scale.
[[nodiscard]] float foot_sink_r(float radius_m, float slope) noexcept;
[[nodiscard]] float foot_sink(int kind, std::uint16_t scale_pm, float slope) noexcept;
// The instance's Y on the field: ground_drawn less foot_sink.
[[nodiscard]] float foot_y(const GroundField& field, int kind, std::uint16_t scale_pm, float X, float Z);

// The foot of a model (x, y, z, Y up), for measuring: of the points within
// FOOT_BAND_M of the lowest, the lowest in each of FOOT_BINS directions about
// the vertical axis (empty directions left out), in direction order.
inline constexpr int FOOT_BINS = 16;
inline constexpr float FOOT_BAND_M = 0.1f;
[[nodiscard]] std::vector<std::array<float, 3>> model_foot(std::span<const std::array<float, 3>> points);

// Headset feedback 3 (item L, trees with roots set too high): a model with
// modelled roots stands with its ground line, where the roots meet the
// trunk, at the drawn ground, so the roots are buried and only their tops
// show. model_ground_line reads it from the bark (`points`, the
// lower_surface_points of LOD 0, model space, Y up) in horizontal slices of
// ROOT_SLICE_M: each slice's footprint is the median, over FOOT_BINS
// directions about the slice's own centre, of the farthest point (a slice
// with fewer than 8 points or directions is not judged); the trunk's is the
// least footprint in the reference band (the lower of 1.3 m and 12 % of the
// height to the lower of 2.0 m and 20 %). The line is the top of the
// highest slice below the band (and below ROOT_LIFT_MAX_M) wider than
// ROOT_TRUNK_RATIO times the trunk, where the roots have merged into it;
// the model stands ROOT_EXPOSE of that height deep, so the roots' tops
// show above the ground. A model has roots when the line is at
// least two slices up, the widest slice under it is at least
// ROOT_FLARE_MIN times the trunk, and (with `vertices`, LOD 0's own
// vertices) there are at least ROOT_DETAIL_MIN times as many vertices per
// metre of height under the line as in the reference band: roots are
// modelled detail, where a tapering trunk of rings (the LOLIPOP oaks and
// maples) is not. lift 0 and no ring: no roots, the model stands as before.
// ring: the trunk's outline at the line, the farthest point in each
// direction within half a slice of it (model coordinates).
inline constexpr float ROOT_SLICE_M = 0.05f;
inline constexpr float ROOT_FLARE_MIN = 1.6f;
inline constexpr float ROOT_TRUNK_RATIO = 1.4f;
inline constexpr float ROOT_LIFT_MAX_M = 1.0f;
inline constexpr float ROOT_DETAIL_MIN = 3.0f;
inline constexpr float ROOT_EXPOSE = 0.8f;
struct GroundLine {
    float lift = 0.0f;     // m above the lowest point: ROOT_EXPOSE x the line
    float base_r = 0.0f;   // the widest slice footprint under the line (diagnosis)
    float trunk_r = 0.0f;  // the trunk's footprint (diagnosis)
    float detail = 0.0f;   // the vertex density ratio (diagnosis; 0 untested)
    std::vector<std::array<float, 3>> ring;
};
[[nodiscard]] GroundLine model_ground_line(std::span<const std::array<float, 3>> points,
                                           std::span<const std::array<float, 3>> vertices = {});
// The line at a given lift (a manifest's override): the ring at lo + lift;
// lift <= 0 gives no line.
[[nodiscard]] GroundLine ground_line_at(std::span<const std::array<float, 3>> points, float lift);
// The points model_ground_line reads of a triangle mesh (indices in threes;
// empty: the vertices in threes): its vertices and, for every triangle with
// a vertex within `height` of the lowest vertex, points along its edges at
// most `step` apart, so a slice of a coarse trunk still holds its outline.
inline constexpr float ROOT_SAMPLE_HEIGHT_M = 2.6f;
inline constexpr float ROOT_SAMPLE_STEP_M = 0.03f;
[[nodiscard]] std::vector<std::array<float, 3>> lower_surface_points(std::span<const std::array<float, 3>> vertices,
                                                                     std::span<const std::int32_t> indices,
                                                                     float height = ROOT_SAMPLE_HEIGHT_M,
                                                                     float step = ROOT_SAMPLE_STEP_M);

// V3D-13 13x (Paul's headset run of 2026-12-10: a broadleaf's low branch
// passing into the slope and out again): a tree model's low-branch profile,
// read from LOD 0's bark (model space, Y up, the instance's scale not yet
// applied). Every vertex, and points at most BRANCH_STEP_M apart along the
// edges of each triangle that reaches below BRANCH_MAX_H_M, that lies at
// least BRANCH_MIN_R_M (and 2.5 trunk radii) from the vertical axis through
// the model's origin and from BRANCH_MIN_H_M above the ground line (the
// lowest point plus lift; roots stay out) to BRANCH_MAX_H_M is binned by
// direction (BRANCH_DIRS about the axis) and by ring (BRANCH_RING_M wide);
// each bin keeps its lowest point. `low` is the least height of the points
// above the lowest point of the model, `reach` their largest distance from
// the axis; no points (a narrow trunk, a stump): low +inf, reach 0.
inline constexpr int BRANCH_DIRS = 16;
inline constexpr float BRANCH_RING_M = 0.5f;
inline constexpr float BRANCH_STEP_M = 0.25f;
inline constexpr float BRANCH_MIN_R_M = 0.6f;
inline constexpr float BRANCH_MIN_H_M = 0.4f;
inline constexpr float BRANCH_MAX_H_M = 8.0f;
struct BranchProfile {
    std::vector<std::array<float, 3>> points;
    float low = std::numeric_limits<float>::infinity();
    float reach = 0.0f;
    float base = 0.0f;  // the lowest point of the model (model Y)
};
[[nodiscard]] BranchProfile branch_profile(std::span<const std::array<float, 3>> vertices, std::span<const std::int32_t> indices,
                                           float trunk_r, float lift);

// V3D-13 r19 (Paul's headset run of 2026-12-10 evening: thick leaning birch
// trunks ending in an open cut a metre above a stream bank): a model with
// several stems from the ground (the LOLIPOP birches 3 and 4: two stems whose
// bases lie 1.1 to 1.9 m apart, the second 0.03 to 0.14 m above the lowest
// point) stood on the foot of its lowest stem only (model_foot's band is
// FOOT_BAND_M), so on a slope the other stem's cut floated. stem_feet splits
// the bark (triangles, `indices` in threes or empty: the vertices in threes)
// into pieces joined by shared positions; a piece whose lowest point is
// within STEM_BASE_M of the model's lowest is a stem, and each stem gives the
// model_foot of its own points. Branches start higher and are left out.
// counts (V3D-15 6.4): the number of points of each stem, in order.
inline constexpr float STEM_BASE_M = 0.5f;
[[nodiscard]] std::vector<std::array<float, 3>> stem_feet(std::span<const std::array<float, 3>> vertices,
                                                          std::span<const std::int32_t> indices, int* stems = nullptr,
                                                          std::vector<int>* counts = nullptr);

}  // namespace unmapped::terrain
