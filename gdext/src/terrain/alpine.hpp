#pragma once

// Trees on mountains and the snow line of the 3D terrain preview (spec
// V3D-13 4.10).
//
// Plain C++, no Godot types. The mountain frame gives every coarse cell its
// place on its own mountain: the foot and summit around it, its relative
// height t (0 at the foot, 1000 at the summit), a mountain gate m (how much
// the cell belongs to a mountain at all), how sheltered it lies (hollows
// positive, ridges negative) and how much it faces north. The tree rule,
// the forest-floor share under trees and the lowered, irregular snow line
// read it. The world file is unchanged; everything here is a drawing rule
// of the viewer. The unit tests (gdext/tests/alpine_test.cpp) use this file
// without Godot.

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace unmapped::terrain {

struct GroundCells;

// --- The frame (4.10.1) ------------------------------------------------------------------

// Summit and foot: the largest and smallest world elevation over a square
// window of ALP_WINDOW cells each way (1.5 km), each then averaged over
// ALP_SMOOTH cells each way, so they change smoothly from cell to cell.
inline constexpr int ALP_WINDOW = 96;
inline constexpr int ALP_SMOOTH = 24;
// The gate m: 0 where the mountain (summit less foot) is under ALP_H0_DM of
// relief height, 1000 from ALP_H1_DM (240 m and 400 m true, at --relief 1).
// Every *_DM here is in relief decimetres, the stored height unit
// (terrain_data.hpp, relief_mm; P1-07 keeps the numbers).
// The body: the gate also rises from ALP_BODY_T0 to ALP_BODY_T1 of relative
// height, so the plains round a mountain keep their own rules.
inline constexpr std::int32_t ALP_H0_DM = 6000;
inline constexpr std::int32_t ALP_H1_DM = 10000;
inline constexpr std::int32_t ALP_BODY_T0 = 80;
inline constexpr std::int32_t ALP_BODY_T1 = 220;
// Shelter: the cell's depth below the mean of the cells within ALP_SHELTER_R
// (a hollow is positive), ALP_SHELTER_DM of depth giving 1000.
inline constexpr int ALP_SHELTER_R = 6;
inline constexpr std::int32_t ALP_SHELTER_DM = 120;
// North: the uphill gradient towards +Z (north is -Z) over the two
// neighbours, ALP_NORTH_DM of rise over 32 m giving 1000.
inline constexpr std::int32_t ALP_NORTH_DM = 200;

struct AlpineFrame {
    int n = 0;
    std::vector<std::int32_t> foot_dm;
    std::vector<std::int32_t> summit_dm;
    std::vector<std::int16_t> t_pm;        // relative height, 0 to 1000
    std::vector<std::int16_t> m_pm;        // mountain gate, 0 to 1000
    std::vector<std::int16_t> shelter_pm;  // -1000 (ridge) to 1000 (hollow)
    std::vector<std::int16_t> north_pm;    // 0 to 1000
    std::vector<std::int32_t> slope_pm;    // world slope (rise per metre x 1000) over the two neighbours
    [[nodiscard]] bool on() const noexcept { return n > 0; }
};

// From the world elevation (dm, n * n) and the ground cells (empty spans or
// null: every cell land). Sea and lake cells (type 13, 14 or water) count
// for the foot.
[[nodiscard]] AlpineFrame build_alpine_frame(int n, std::span<const std::int16_t> elevation);

// The frame's fields at (xm, zm) metres from the map's corner (cell (i, j)
// at (16 i, 16 j)), bilinear.
struct AlpineAt {
    std::int32_t t = 0;
    std::int32_t m = 0;
    std::int32_t shelter = 0;
    std::int32_t north = 0;
    std::int32_t height_dm = 0;  // summit less foot
    std::int32_t slope = 0;      // world slope, rise per metre x 1000
};
[[nodiscard]] AlpineAt alpine_at(const AlpineFrame& f, std::int64_t xm, std::int64_t zm) noexcept;

// --- The tree line (4.10.2) --------------------------------------------------------------

// The wandering line: t_eff = t + ALP_WANDER_NOISE * n / 32768 (n the noise
// of wavelength ALP_WANDER_LAMBDA_M, patch_key ALP_WANDER_KEY) - ALP_WANDER_SHELTER
// * shelter / 1000 + ALP_WANDER_NORTH * north / 1000: lower on ridges and
// north faces, higher in hollows. Per mille of the mountain's height.
inline constexpr std::int32_t ALP_WANDER_NOISE = 70;
inline constexpr std::int32_t ALP_WANDER_LAMBDA_M = 288;
inline constexpr int ALP_WANDER_KEY = 61;
inline constexpr std::int32_t ALP_WANDER_SHELTER = 90;
inline constexpr std::int32_t ALP_WANDER_NORTH = 60;
// Forest thinning with height: full up to ALP_THIN_T0, falling to
// ALP_SPARSE_PM at ALP_SPARSE_T (the top quarter begins), then sparse and
// only where sheltered, none from ALP_TREE_LINE_T.
inline constexpr std::int32_t ALP_THIN_T0 = 500;
inline constexpr std::int32_t ALP_SPARSE_T = 750;
inline constexpr std::int32_t ALP_SPARSE_PM = 300;
inline constexpr std::int32_t ALP_TREE_LINE_T = 900;
// Shrubs, heath and tufts go ALP_SHRUB_LIFT higher.
inline constexpr std::int32_t ALP_SHRUB_LIFT = 60;
// Drawn slope (rise per metre x 1000): trees full up to ALP_SLOPE_FULL
// (32 degrees), none from ALP_SLOPE_NONE (45 degrees); shrubs to
// ALP_SHRUB_SLOPE_NONE (49 degrees).
inline constexpr std::int32_t ALP_SLOPE_FULL = 625;
inline constexpr std::int32_t ALP_SLOPE_NONE = 1000;
inline constexpr std::int32_t ALP_SHRUB_SLOPE_NONE = 1150;
// Density of mountain forest (Q8 trees per 16 m cell at full; 655 = 100 per
// hectare) and of mountain shrubs, before thinning; the cell's own density
// is kept where it is higher.
inline constexpr std::uint32_t ALP_TREE_Q8 = 655;
inline constexpr std::uint32_t ALP_SHRUB_Q8 = 197;
// The mountain forest's density by the cell's ground type 0 to 10 (per
// mille): dry steppe and blighted waste carry little or none.
inline constexpr std::array<std::int32_t, 11> ALP_TYPE_PM = {0, 1000, 1000, 1000, 600, 600, 300, 800, 800, 1000, 0};
// The keep draw of a candidate under the mountain rule.
inline constexpr std::uint64_t ALP_KEEP_KEY = 0x414C50494E454B50ull;  // "ALPINEKP"
// A tree is not set where the drawn control at its nearest vertex is at
// least ALP_BARE_PM rock, scree or snow (the two drawn shares).
inline constexpr std::int32_t ALP_BARE_PM = 600;
// The share (per mille) of bare ground (rock 11, 15, 16, scree 17, snow 12)
// in a control value's two drawn ids; snow counts double (a partial snow
// blend already reads as snow). soil (r15): the rock's share is discounted
// by this much (alpine_soil_pm at the tree), as the forest floor of r14 took
// it, so the trees stand where they stood while the rock stays drawn.
[[nodiscard]] std::int32_t control_bare_pm(std::uint32_t control, std::int32_t soil = 0) noexcept;
// Stunted near the tree line: scale falls by up to ALP_STUNT_PM from t_eff
// ALP_STUNT_T0 to the tree line; the species: conifers (montane) from
// ALP_MONTANE_T, the alpine community from ALP_ALPINE_T, small, stunted and
// dead trees from ALP_STUNTED_T.
inline constexpr std::int32_t ALP_STUNT_T0 = 600;
inline constexpr std::int32_t ALP_STUNT_PM = 450;
inline constexpr std::int32_t ALP_MONTANE_T = 250;
inline constexpr std::int32_t ALP_ALPINE_T = 450;
inline constexpr std::int32_t ALP_STUNTED_T = 750;

// t_eff at (xm, zm) for a frame sample (per mille, may leave 0..1000).
[[nodiscard]] std::int32_t alpine_t_eff(const AlpineAt& a, std::uint64_t seed, std::int64_t xm, std::int64_t zm) noexcept;
// The height factor of trees (shrub false) or shrubs at t_eff with shelter.
[[nodiscard]] std::int32_t alpine_height_pm(std::int32_t t_eff, std::int32_t shelter, bool shrub) noexcept;
// The slope factor at a drawn slope (rise per metre x 1000).
[[nodiscard]] std::int32_t alpine_slope_pm(std::int32_t slope_pm, bool shrub) noexcept;
// The scale of a tree at t_eff (per mille of its drawn scale).
[[nodiscard]] std::int32_t alpine_scale_pm(std::int32_t t_eff) noexcept;

// --- Forest floor under groups of trees (4.10.3, r15) --------------------------------------

// The share (per mille) of forest floor the mountain forest could hold at
// (xm, zm): ALP_SOIL_GAIN x the tree rule's density (height x slope x m), at
// most 1000; 0 off the mountains. Since r15 it is not drawn: it is the
// share of rock the trees' bare-ground reading discounts (control_bare_pm),
// so a tree may stand on rock without litter under it. Its slope factor
// reads the cells' slope (bilinear) drawn at relief kq (per mille); the
// vertex's own drawn slope takes it off faces past ALP_SOIL_FACE_T0 to
// ALP_SOIL_FACE_T1 (55 to 75 degrees).
inline constexpr std::int32_t ALP_SOIL_GAIN = 3000;
inline constexpr std::uint8_t ALP_SOIL_ID = 2;
inline constexpr std::array<std::int32_t, 3> ALP_SOIL_RGB_PM = {860, 880, 780};
inline constexpr std::int32_t ALP_SOIL_FACE_T0 = 1428;
inline constexpr std::int32_t ALP_SOIL_FACE_T1 = 3732;
[[nodiscard]] std::int32_t alpine_soil_pm(const AlpineFrame& f, std::uint64_t seed, std::int64_t xm, std::int64_t zm,
                                          std::int32_t kq, std::int32_t vertex_slope_pm) noexcept;

// r15 (Paul, headset 2026-12-08: "patches of leaves around some of the more
// dense trees ... breaking out to rock further from the trees"): leaf
// litter is drawn only under and close around groups of placed trees. Each
// tree on a mountain (Instance::alpine > 0, every candidate before the far
// tier's thinning) adds LIT_KERNEL_PM x (1 - d / r) at distance d < r, r =
// LIT_RADIUS_M x its scale; the sum S (per mille, at the fine vertices) is
// broken by noise of LIT_LAMBDA_M (LIT_KEY, LIT_KEY + 1) of amplitude
// LIT_NOISE and gives litter = ramp(S + noise, LIT_S0, LIT_S1): a lone tree
// (S at most 1000 at its trunk) gets a small patch at most, two or three
// close trees a patch, a stand a floor. It is gated by the mountain (m over
// 0 to LIT_GATE_M), and none on faces (ALP_SOIL_FACE_T0 to T1, the vertex's
// drawn slope) or in hollows and gully floors (the drawn ground
// LIT_HOLLOW_MM0 to MM1 below the mean of the four vertices LIT_HOLLOW_M
// away).
inline constexpr float LIT_RADIUS_M = 8.0f;
inline constexpr std::int32_t LIT_KERNEL_PM = 1000;
inline constexpr std::int32_t LIT_S0 = 1000;
inline constexpr std::int32_t LIT_S1 = 2000;
inline constexpr std::int32_t LIT_NOISE = 600;
inline constexpr std::array<std::int32_t, 2> LIT_LAMBDA_M = {10, 3};
inline constexpr int LIT_KEY = 63;
inline constexpr std::int32_t LIT_GATE_M = 300;
inline constexpr float LIT_HOLLOW_M = 8.0f;
inline constexpr std::int32_t LIT_HOLLOW_MM0 = 250;
inline constexpr std::int32_t LIT_HOLLOW_MM1 = 700;
// r17: litter_pm and insert_soil are r15's rule, no longer drawn (4.10.6
// replaces it; U246 keeps them); LIT_RADIUS_M, LIT_GATE_M and the hollow
// ramp are the floor's.
// The litter share (per mille) at (xm, zm) from the trees' sum S (per
// mille), the gate m, the vertex's drawn slope and its hollow depth (mm,
// positive in a hollow).
[[nodiscard]] std::int32_t litter_pm(std::int32_t sum_pm, std::uint64_t seed, std::int64_t xm, std::int64_t zm, std::int32_t m,
                                     std::int32_t vertex_slope_pm, std::int32_t hollow_mm) noexcept;
// A control value with `soil` (per mille) of forest floor (ALP_SOIL_ID)
// taken from its litter-bearing ids (LITTER_TAKES: the pale alpine base,
// rock 11, 15, 16, heath and moor, i.e. lichen and turf): never from scree,
// snow, water or a base it does not hold; none where the snow overlay holds
// (blend >= 128). The larger two shares are drawn, as 4.7.
[[nodiscard]] bool litter_takes(std::uint32_t id) noexcept;
[[nodiscard]] std::uint32_t insert_soil(std::uint32_t control, std::int64_t soil) noexcept;
// The drawn share (0 to 255) of ALP_SOIL_ID in a control value.
[[nodiscard]] std::int64_t control_soil_share(std::uint32_t control) noexcept;

// A tree for the litter: its place (world metres, the map's centre at 0)
// and kernel radius (r17: and V3D-02's kind, 0 broadleaf, 1 conifer).
struct LitterTree {
    float x = 0.0f;
    float z = 0.0f;
    float r = 0.0f;
    std::uint8_t kind = 1;
};

// --- The floor of mountain stands (4.10.6, r17) -------------------------------------------
//
// Paul (headset, 2026-12-09): the mossy rock under the conifers "should
// probably cover more of the area where the trees are ... variants with
// different degrees of moss and leaves". r17 replaces r15's litter rule by a
// floor in four kinds, all existing texture slots: thin moss on rock (7,
// coast_land_rocks_01), mossy rock with gravel (8, coast_sand_rocks_02, the
// liked one), moss and litter mixed (8 with 3 or 2) and full litter (3,
// mud_forest, under conifers; 2, forest_leaves_03, under broadleaves).
//
// Cover: the wide sum W (each mountain tree adds 1000 (1 - d / r) within r =
// FLOOR_RADIUS_M x its scale) broken by noise (FLOOR_LAMBDA_M, FLOOR_KEY and
// + 1, amplitude FLOOR_NOISE) gives cover = ramp(W + noise, FLOOR_W0,
// FLOOR_W1): a sparse stand (trees 15 to 20 m apart) is covered, the cover
// frays out 10 to 20 m past its last trees. Gated by the mountain (m over 0
// to LIT_GATE_M), off faces (the vertex's drawn slope FLOOR_FACE_T0 to T1,
// 45 to 60 degrees: no tree stands past 45) and off hollows and gully
// floors (LIT_HOLLOW_MM0 to MM1, as r15).
//
// Kind: the richness R = S (r15's near sum, LIT_RADIUS_M) + RICH_NOISE x
// (3 n48 + n12) / 4 / 32768 (RICH_KEY, + 1) - RICH_EDGE x (1000 - cover) /
// 1000, so the kind follows the trees' density, changes in patches of tens
// of metres inside a stand, and thins toward the fraying edge. R below
// RICH_THIN0 is thin moss, from RICH_THIN1 mossy gravel (blended between);
// from RICH_MIX0 to MIX1 the litter rises to MIX_LITTER_PM of the floor
// (moss and litter mixed), from RICH_LITTER0 to LITTER1 to the whole floor.
// The litter is leaves (2) where the broadleaf share of S plus LEAF_NOISE x
// n9 / 32768 (LEAF_KEY) is at least 500, else needles (3).
inline constexpr float FLOOR_RADIUS_M = 20.0f;
inline constexpr std::int32_t FLOOR_W0 = 250;
inline constexpr std::int32_t FLOOR_W1 = 700;
inline constexpr std::int32_t FLOOR_NOISE = 450;
inline constexpr std::array<std::int32_t, 2> FLOOR_LAMBDA_M = {14, 5};
inline constexpr int FLOOR_KEY = 65;  // and 66
inline constexpr std::int32_t FLOOR_FACE_T0 = 1000;  // 45 degrees
inline constexpr std::int32_t FLOOR_FACE_T1 = 1732;  // 60 degrees
inline constexpr std::int32_t RICH_NOISE = 650;
inline constexpr std::array<std::int32_t, 2> RICH_LAMBDA_M = {48, 12};
inline constexpr int RICH_KEY = 67;  // and 68
inline constexpr std::int32_t RICH_EDGE = 450;
inline constexpr std::int32_t RICH_THIN0 = 100;
inline constexpr std::int32_t RICH_THIN1 = 350;
inline constexpr std::int32_t RICH_MIX0 = 950;
inline constexpr std::int32_t RICH_MIX1 = 1200;
inline constexpr std::int32_t RICH_LITTER0 = 1500;
inline constexpr std::int32_t RICH_LITTER1 = 1800;
inline constexpr std::int32_t MIX_LITTER_PM = 450;
inline constexpr std::int32_t LEAF_NOISE = 300;
inline constexpr std::int32_t LEAF_LAMBDA_M = 9;
inline constexpr int LEAF_KEY = 69;
inline constexpr std::uint8_t FLOOR_THIN_ID = 7;
inline constexpr std::uint8_t FLOOR_MOSS_ID = 8;
inline constexpr std::uint8_t FLOOR_NEEDLE_ID = 3;
inline constexpr std::uint8_t FLOOR_LEAF_ID = 2;
// The floor's cover (per mille) from the wide sum W, the gate m, the
// vertex's drawn slope (per mille) and hollow depth (mm).
[[nodiscard]] std::int32_t floor_cover_pm(std::int32_t wide_sum, std::uint64_t seed, std::int64_t xm, std::int64_t zm, std::int32_t m,
                                          std::int32_t vertex_slope_pm, std::int32_t hollow_mm) noexcept;
// The richness R from the near sum S and the cover.
[[nodiscard]] std::int32_t floor_richness(std::int32_t near_sum, std::int32_t cover_pm, std::uint64_t seed, std::int64_t xm,
                                          std::int64_t zm) noexcept;
// The floor's two ids: a with 1000 - b_pm, b with b_pm (a == b: one id).
// share_pm: the part of the cover the floor takes (thin moss leaves rock
// showing: THIN_SHARE_PM at the poorest, rising to 1000 with mossy gravel).
inline constexpr std::int32_t THIN_SHARE_PM = 550;
struct FloorMix {
    std::uint8_t a = FLOOR_MOSS_ID;
    std::uint8_t b = FLOOR_MOSS_ID;
    std::int32_t b_pm = 0;
    std::int32_t share_pm = 1000;
};
// leaf_pm: the broadleaf share of S (per mille), before the noise.
[[nodiscard]] FloorMix floor_mix(std::int32_t richness, std::int32_t leaf_pm, std::uint64_t seed, std::int64_t xm, std::int64_t zm) noexcept;
// The kind of a mix (status and tests): 0 thin moss, 1 mossy gravel, 2 moss
// and litter, 3 litter.
[[nodiscard]] int floor_kind(const FloorMix& f) noexcept;
// A control value with `cover` x f.share_pm (per mille) of the floor taken from its
// litter-bearing ids (litter_takes), the taken share split a : b as the
// mix; the two largest shares are drawn (a second under 40 per mille
// dropped). Unchanged where the snow overlay holds (blend >= 128).
[[nodiscard]] std::uint32_t insert_floor(std::uint32_t control, std::int64_t cover, const FloorMix& f) noexcept;
// The colour map's scale (per mille, channel ch) of a control's drawn pair:
// thin moss LICHEN_DIM_PM, mossy gravel TURF_DIM_PM, litter ALP_SOIL_RGB_PM,
// rock tones 15 and 16 TONE_RGB_PM, else 1000; an id that is the vertex's
// own coarse base (own_base) 1000. The floor's colour is old x
// scale(after) / scale(before), so a drawn texture meets its own scale (as
// 4.7 r7).
[[nodiscard]] std::int64_t floor_colour_scale(std::uint32_t control, std::size_t ch, std::uint32_t own_base) noexcept;
// The sums S at the fine vertices (v per side, spacing s m; vertex (x, y)
// at world (x s - half, y s - half), half = 8 n), capped at 65535.
[[nodiscard]] std::vector<std::uint16_t> litter_sums(int v, int s, float half, std::span<const LitterTree> trees);

// --- The snow line (4.10.4) --------------------------------------------------------------

// SNOW_LOWER_PM: the snow line comes down by this share of each mountain's
// height (per mille; Paul's first step, a tenth). The world's temperature at
// the cell is lowered by the lapse (6.5 C per km: 65 tenths of a degree per
// 10,000 dm) over that height times the gate, and by SNOW_NORTH_PM and
// SNOW_SHELTER_PM more of the height on north faces and in hollows (less on
// ridges).
inline constexpr std::int32_t SNOW_LOWER_PM = 100;
inline constexpr std::int32_t SNOW_NORTH_PM = 40;
inline constexpr std::int32_t SNOW_SHELTER_PM = 40;
inline constexpr std::int64_t SNOW_LAPSE_PER_10KM_DM = 65;
// The temperature offset (tenths of a degree, <= 0) of a cell.
[[nodiscard]] std::int32_t snow_temperature_offset(const AlpineFrame& f, std::size_t k) noexcept;
// Recomputes the cells' snow line and alpine snow with the offset (the rule
// of ground.cpp with the lowered temperature). temperature empty: nothing.
void lower_snow_line(const AlpineFrame& f, int n, std::span<const std::int16_t> elevation,
                     std::span<const std::int16_t> temperature, GroundCells& cells);
// The fine snow blend (0 to 255) at a vertex: the bilinear blend of the
// coarse corners shifted by the hollow (curv_mm: the mean of the four
// neighbours less the vertex, world-equivalent mm, positive in a hollow)
// and the patch noise, most at the line's lower edge; none on drawn
// slopes past SNOW_DRAWN_NONE (50 degrees).
inline constexpr std::int32_t SNOW_HOLLOW_MM = 1500;   // curvature giving the full hollow shift
inline constexpr std::int32_t SNOW_HOLLOW_SHIFT = 70;  // blend steps
inline constexpr std::int32_t SNOW_PATCH_SHIFT = 90;
inline constexpr std::int32_t SNOW_PATCH_LAMBDA_M = 24;
inline constexpr int SNOW_PATCH_KEY = 62;
inline constexpr std::int32_t SNOW_DRAWN_FULL = 1000;  // 45 degrees
inline constexpr std::int32_t SNOW_DRAWN_NONE = 1192;  // 50 degrees
[[nodiscard]] std::int64_t fine_snow_blend(std::int64_t blend, std::uint64_t seed, std::int64_t xm, std::int64_t zm,
                                           std::int64_t curv_mm, std::int32_t drawn_slope_pm) noexcept;

// --- Rounder summits (spec 20.2, r20) ---------------------------------------------------

// A coarse RGBA8 texture, n x n, texel (i, j) for cell (i, j): R, G the
// ground's normal x and z (encoded (v + 1) 127.5) smoothed over the cell's
// 3 x 3 mean of drawn heights and their central differences (about 50 m);
// B the crest weight 0 to 255; A 255. The weight is
//   sharp(q) x high(range) x m / 1000 x ramp(t, CREST_T) x dry,
// q = (centre less the mean of the 8 neighbours) / (the 3 x 3 range), from
// CREST_Q[0] (none) to CREST_Q[1] (full): 1 on a lone peak, 0.75 on a
// ridge, 0 on an even slope, below 0 in a hollow; high: the 3 x 3 range of
// drawn heights from CREST_RANGE_M[0] to [1] (no rounding of low swells);
// dry: 0 within CREST_DRY_CELLS cells of water, a river or a sea or lake
// cell (the water gap of 4.2 stays untouched). The weight then spreads to
// the eight neighbours at half (a crest band about 16 m either side). Float,
// rendering only.
inline constexpr float CREST_Q[2] = {0.10f, 0.35f};
inline constexpr float CREST_RANGE_M[2] = {3.0f, 8.0f};
inline constexpr std::int32_t CREST_T[2] = {150, 400};
inline constexpr int CREST_DRY_CELLS = 3;
struct CrestInputs {
    int n = 0;
    std::span<const std::int16_t> elevation;  // dm, the world's
    std::span<const std::uint8_t> water;      // empty: none
    std::span<const std::uint8_t> river;      // empty: none
    std::span<const std::uint8_t> type;       // ground types (13 sea, 14 lake); empty: none
    float k = 1.0f;                           // drawn metres per relief metre (Relief::k)
};
struct CrestStats {
    std::uint64_t cells = 0;   // cells with a weight > 0
    std::uint64_t full = 0;    // cells at 255
};
[[nodiscard]] std::vector<std::uint8_t> crest_texels(const AlpineFrame& f, const CrestInputs& in, CrestStats* stats = nullptr);
[[nodiscard]] std::string crest_status_text(const CrestStats& s);

// --- Counting (status) -------------------------------------------------------------------

// Trees per quarter of relative height on mountain cells (m >= 500).
struct AlpineQuarters {
    std::array<std::uint64_t, 4> trees{};
    std::uint64_t cells = 0;
};
[[nodiscard]] std::string alpine_quarters_text(const AlpineQuarters& q);

}  // namespace unmapped::terrain
