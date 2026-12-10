#pragma once

// The rock relief layer of the 3D terrain preview (spec V3D-13 section 4,
// part 13a): strata ledges, gullies and knobs on rock ground, in the fine
// height field, with the shading that goes with them (4.6).
//
// Plain C++, no Godot types, integer arithmetic for every value that reaches
// a buffer (V3D-06 17): wrapping uint64 hashes, int64 products and floor
// division. The cells (4.1) and the water gap (4.2) are built once on the
// main thread; rock_at (4.3) is a pure function of the plan and a vertex, so
// the bands (detail.cpp, build_detail_band) give the same R for any split.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "terrain/ground.hpp"
#include "terrain/terrain_data.hpp"

namespace unmapped::terrain {

struct WaterModel;  // water.hpp
struct DetailPlan;  // detail.hpp

// --- Height calibration (3, 15) --------------------------------------------------------

// The world's height scale of the stored units against the relief reading,
// per mille: 1000 for every world file. P1-07 took mechanism (b): the stored
// integers are unchanged and only the unit's true size moved (4 cm above sea
// level), so the relief reading the where-constants were calibrated in is
// the stored unit itself and 400 is never needed (spec 16, superseding 15).
inline constexpr std::int32_t HEIGHT_CAL_PM_TODAY = 1000;
// c(x) of 3: a where-constant calibrated on today's worlds, scaled.
[[nodiscard]] constexpr std::int64_t height_cal(std::int64_t x, std::int32_t cal_pm) noexcept {
    return (x * cal_pm + 500) / 1000;
}
// The height scale of a world file by its generator version (empty: unknown).
// Every version so far is today's: 1000.
[[nodiscard]] std::int32_t height_cal_pm_for(std::string_view generator_version) noexcept;

// kq of 4: the relief k in per mille, round(100 k) 10; 1000 at k = 1.
[[nodiscard]] std::int32_t relief_kq(float k) noexcept;

// --- Constants (tuning values of 4 in bold there) --------------------------------------

// 4.1 the rock weight (where-rules: world slope g, through c(x)).
inline constexpr std::int64_t RK_SLOPE_LO_G = 224;   // 35 deg of today's world
inline constexpr std::int64_t RK_SLOPE_HI_G = 457;   // 55 deg
inline constexpr std::int64_t RK_ALPINE_PM = 600;
inline constexpr std::int64_t RK_MW_FLOOR_PM = 300;  // steep ground outside the mountains (Q-V3D-13-6)
inline constexpr std::int64_t RK_MW_LO_PM = 150;
inline constexpr std::int64_t RK_MW_SPAN_PM = 350;
inline constexpr std::int64_t RK_E_MIN_DM = 200;
inline constexpr std::int32_t LWET_ZERO = 12;  // chamfer units (3 a cell): 4 cells
inline constexpr std::int32_t LWET_FULL = 24;
// 4.2 the water gap.
inline constexpr std::int64_t GAP_MM = 24000;
inline constexpr std::int64_t GAP_RAMP_MM = 16000;
inline constexpr std::int64_t GAP_INDEX_MM = 40000;  // the index's widening (GAP_MM + GAP_RAMP_MM)
// r3 (as built): the ribbons' and the white sheet's vertices also read the
// drawn ground through Terrain3D's coarser LOD surfaces (V3D-12 r3 B,
// lod_surface up to LOD 4: the corners of the 2^4 s lattice cell around the
// vertex, up to 16 s sqrt 2 away), so the gap around ribbon and entry
// pieces is max(GAP_MM, 16 s 1415 / 1000 + GAP_LOD_SLACK_MM): 98.6 m at s = 4.
inline constexpr std::int64_t GAP_LOD_SLACK_MM = 8000;
[[nodiscard]] constexpr std::int64_t ribbon_gap_mm(std::int64_t s_mm) noexcept {
    return std::max<std::int64_t>(GAP_MM, 16 * s_mm * 1415 / 1000 + GAP_LOD_SLACK_MM);
}
// 4.3 strata (shape rules: the drawn base slope gd, and p, its rise across the beds).
// r4: beds of a per-world thickness sequence, eight to a 128 m block (mean 16 m,
// each at least 6 m), a third of them weak (no riser).
inline constexpr std::int64_t ST_STEP_MM = 16000;      // the mean bed (and the reference bed of the offset C)
inline constexpr std::int64_t ST_BLOCK_MM = 128000;
inline constexpr int ST_BEDS = 8;                      // beds a block
inline constexpr std::int64_t ST_BED_MIN_MM = 6000;
inline constexpr std::int64_t ST_WEAK_IN = 3;          // one bed in ST_WEAK_IN is weak
inline constexpr std::int64_t ST_RISER_MM = 6000;
inline constexpr std::int64_t ST_RISE_MAX_MM = 13600;  // a riser rises at most this; a thick bed's ledge takes the rest
inline constexpr std::int64_t ST_LEDGE_MIN_PM = 350;
inline constexpr std::int64_t ST_LEDGE_MAX_PM = 950;
inline constexpr std::int64_t ST_LEDGE_RISE_PM = 150;  // E (at least; see bed_rise_pm)
inline constexpr std::int64_t ST_DIP_LO_PM = 141;      // tan 8 deg
inline constexpr std::int64_t ST_DIP_SPAN_PM = 224;    // to tan 20 deg (364)
inline constexpr std::array<std::int64_t, 2> ST_WARP_MM = {16000, 8000};
inline constexpr std::array<std::int32_t, 2> ST_WARP_LAMBDA_M = {640, 416};
inline constexpr std::array<std::int32_t, 4> GATE_ST = {68, 116, 381, 554};
inline constexpr std::array<std::int32_t, 2> GATE_G = {45, 86};
inline constexpr std::array<std::int32_t, 2> GATE_P = {45, 86};  // p: beds that barely rise across the slope show none
// Ledge strength: noise at 160 and 64 m, 0 at or below LEDGE_T0, full from LEDGE_T1;
// faded to 0 in gully floors (c0 from LEDGE_GUL_LO up over LEDGE_GUL_SPAN).
inline constexpr std::array<std::int32_t, 2> LEDGE_LAMBDA_M = {160, 64};
inline constexpr std::int64_t LEDGE_T0 = -4000;
inline constexpr std::int64_t LEDGE_T1 = 2000;
inline constexpr std::int64_t LEDGE_GUL_LO = -26000;
inline constexpr std::int64_t LEDGE_GUL_SPAN = 14000;
// Gullies and knobs.
inline constexpr std::array<std::int32_t, 2> GUL_LAMBDA_DM = {1600, 560};
inline constexpr std::array<std::int64_t, 2> GUL_AMP_MM = {16000, 4000};
inline constexpr std::int64_t GUL_STRETCH = 6;
inline constexpr std::array<std::int32_t, 2> KN_LAMBDA_DM = {640, 240};
inline constexpr std::array<std::int64_t, 2> KN_AMP_MM = {1800, 900};
inline constexpr std::int64_t ROCK_MAX_MM = 12000;
// 4.6 darkening.
inline constexpr std::int64_t GUL_DARK = 110;
inline constexpr std::int64_t RISER_DARK = 28;
// 6 the coverage line.
inline constexpr std::int32_t COVER_RK_MIN = 500;
// r5 (4.6, gentle rock): the dome terms, per mille of the full strata, gully
// and knob weight, faded in by w_lo = 1000 - gate_g(gdv).
inline constexpr std::int64_t DOME_ST_PM = 700;
inline constexpr std::int64_t DOME_GUL_PM = 500;
inline constexpr std::int64_t DOME_KN_PM = 1000;
// r5 (4.7, ground kinds; r6: shares, tone groups and soft boundaries).
inline constexpr std::int32_t KIND_W_MIN = 150;
inline constexpr std::int32_t KIND_W_FULL = 350;      // r6: the kinds' coverage ramps from KIND_W_MIN to here
inline constexpr std::int64_t TALUS_MM = 4000;
inline constexpr std::array<std::uint8_t, 3> SOLID_IDS = {11, 15, 16};
inline constexpr std::uint8_t LICHEN_ID = 7;
inline constexpr std::uint8_t TURF_ID = 8;
// r7: scree has its own texture slot (rocks_ground_01), not a ground type:
// Terrain3D draws ids up to 31, the ground types stop at 16.
inline constexpr std::uint8_t SCREE_ID = 17;
// r6: tone groups: runs of beds at least TONE_MIN_MM thick (bedding height),
// so a tone band is at least about 9 m across on a 60 degree wall.
inline constexpr std::int64_t TONE_MIN_MM = 16000;
inline constexpr std::int64_t TONE_SOFT_MM = 9000;    // half-width (plan) of the blend across a tone boundary
inline constexpr std::int64_t KIND_SWAP_T = 16384;
inline constexpr std::int64_t KIND_SWAP_SOFT = 6000;  // half-width of the swap's blend in noise units (about 8 m)
inline constexpr std::int64_t GRAD_MIN_PM = 50;       // the bedding gradient's floor (per mille)
inline constexpr std::array<std::int64_t, 2> JITTER_PLAN_MM = {7000, 1500};  // r7: the tone boundary's wander in plan (n12, n10)
inline constexpr std::int64_t LICHEN_T0 = 6000;
inline constexpr std::int64_t LICHEN_T1 = 14000;
inline constexpr std::int64_t TURF_T0 = -8000;
inline constexpr std::int64_t TURF_SPAN = 8000;
inline constexpr std::int64_t LEDGE_PATCH_SHIFT = 4000;
// r7: narrower floors (r6 22000 and 8000 gave tongues 60 m wide).
inline constexpr std::int64_t GULLY_LOOSE_C0 = 23500;   // loose from c_0 below -23500, full 5000 lower
inline constexpr std::int64_t GULLY_LOOSE_SPAN = 5000;
// r7: scree broken up inside: the loose share times ramp(b, SCREE_BREAK_T0,
// SCREE_BREAK_SPAN), b = (2 n9 + n5) / 3 (patch_key 33, 34), so rock shows
// through and a tongue is a chain of patches.
inline constexpr std::int64_t SCREE_BREAK_T0 = -4000;
inline constexpr std::int64_t SCREE_BREAK_SPAN = 6000;
// r7: the ground kinds' own water gap (they change textures only, never R):
// none within KIND_GAP_MM of a piece's reach, full KIND_GAP_RAMP_MM further,
// so gully sides above a stream take kinds (water reads and writes the
// ground to reach + 9 m).
inline constexpr std::int64_t KIND_GAP_MM = 11000;
inline constexpr std::int64_t KIND_GAP_RAMP_MM = 8000;
inline constexpr std::int64_t WEAK_LOOSE = 380;
inline constexpr std::int64_t FOOT_LOOSE = 900;
inline constexpr std::int64_t LOOSE_T0 = 350;           // scree share ramps from loose 350 to 650
inline constexpr std::int64_t LOOSE_T1 = 650;
inline constexpr std::int64_t BAND_MIN_MM = 8000;       // a weak bed or talus band narrower (plan) than this
inline constexpr std::int64_t BAND_FULL_MM = 16000;     // fades out; full from here
inline constexpr std::int64_t BAND_SOFT_MM = 6000;      // its edges ramp over this (plan)
inline constexpr std::int64_t GENTLE_G0 = 208;          // patches: full below this world slope, none from GENTLE_G1
inline constexpr std::int64_t GENTLE_G1 = 288;
inline constexpr std::int64_t PAIR_MIN_PM = 40;         // a second id below this share is dropped
// The colour map's scale (per mille) for each kind's share: lichen and turf
// textures carry the heath and moor tints and texture 9 the alpine tint, far
// too light on bare rock; rock 15 (rock_08) reads near white.
inline constexpr std::int64_t LICHEN_DIM_PM = 560;
inline constexpr std::int64_t TURF_DIM_PM = 640;
// r7: each tone's scale of red, green and blue (per mille), so the three
// read as close relatives: Rock030 grey as it is, rock_08 (beige, r/b 1.40
// in its sRGB mean) a grey of about Rock030's lightness, rock_face (rust,
// r/b 1.96) a grey-brown (r6: 600 and 850 on all three channels, which kept
// their hues: a rust patch on grey).
inline constexpr std::array<std::array<std::int64_t, 3>, 3> TONE_RGB_PM = {{{1000, 1000, 1000}, {480, 530, 600}, {600, 780, 1000}}};
// r7: scree (rocks_ground_01, tinted to the rock colour) takes the colour
// map as it is (scale 1000), so it keeps the tone of the rock around it; r6's
// SCREE_DIM_PM 280 and SCREE_FLOOR_BYTE were for texture 9's pale tint.
// Terrain3D's roughness modifier on texture 15 (rock_08) with the ground
// kinds on: its roughness map averages 0.52 (Rock030 0.69, rock_face 0.83),
// and as a large patch it reads as a white sheen against the sky.
inline constexpr float PALE_ROUGHNESS_MOD = 0.3f;
// r7: the rock textures' blend sharpness (ids 11, 15, 16, 17), in the rock
// shader patch (4.8) per pixel by the bilinear share of those ids; Terrain3D's
// 0.5 (an exponent of 34 on each vertex's own samples: boundaries drawn as
// teeth one vertex apart) stays everywhere else (r6 set 0.2 for the whole
// terrain, which softened every biome edge).
inline constexpr float KIND_BLEND_SHARPNESS = 0.1f;
// r7: lighter and darker beds inside a tone: each bed's lightness (per mille)
// is BED_LIGHT_MIN + (h >> 20) mod (1001 - BED_LIGHT_MIN), blended with the
// nearer neighbour's over BED_LIGHT_SOFT_MM of plan, times 1000 - LIGHT_NOISE_PM
// + LIGHT_NOISE_PM (n12' + 32768) / 65536, n12' = (2 n12 + n10) / 3.
inline constexpr std::int64_t BED_LIGHT_MIN = 800;
inline constexpr std::int64_t BED_LIGHT_SOFT_MM = 4000;
inline constexpr std::int64_t LIGHT_NOISE_PM = 120;
// byte dim / 1000, rounded.
[[nodiscard]] constexpr std::uint8_t kind_dim_byte(std::uint8_t byte, std::int64_t dim_pm) noexcept {
    return static_cast<std::uint8_t>((static_cast<std::int64_t>(byte) * dim_pm + 500) / 1000);
}
inline constexpr std::array<std::int32_t, 6> KIND_LAMBDA_M = {32, 24, 96, 10, 9, 5};  // patch_key 29 to 34
inline constexpr std::uint64_t STRATA_KEY = 0x7374726174613133ull;  // "strata13"
inline constexpr std::uint64_t BEDS_KEY = 0x6265647331336134ull;    // "beds13a4"
// Unit vectors x 1024 at 22.5 deg steps.
inline constexpr std::array<std::array<std::int32_t, 2>, 16> DIR16 = {{{1024, 0},
                                                                      {946, 392},
                                                                      {724, 724},
                                                                      {392, 946},
                                                                      {0, 1024},
                                                                      {-392, 946},
                                                                      {-724, 724},
                                                                      {-946, 392},
                                                                      {-1024, 0},
                                                                      {-946, -392},
                                                                      {-724, -724},
                                                                      {-392, -946},
                                                                      {0, -1024},
                                                                      {392, -946},
                                                                      {724, -724},
                                                                      {946, -392}}};

// The trapezoid of 4.3: 0 to a, rising to 1000 at b, 1000 to c, falling to 0 at d.
[[nodiscard]] std::int64_t rock_gate(std::int64_t x, std::int64_t a, std::int64_t b, std::int64_t c, std::int64_t d) noexcept;
[[nodiscard]] std::int64_t gate_st(std::int64_t gd) noexcept;
// w_g: 0 to 45, 1000 from 86 on (the spec's upper points 2000, 2000 read as "never falls").
[[nodiscard]] std::int64_t gate_g(std::int64_t gd) noexcept;
// w_st's rise gate on p: 0 to 45, 1000 from 86 on.
[[nodiscard]] std::int64_t gate_p(std::int64_t p) noexcept;
// The ledge share Lv (per mille) of a bed h mm thick at rise p (r4: 4.3), and
// of the 16 m reference bed at a drawn base slope gd (the offset C).
[[nodiscard]] std::int64_t ledge_share_h(std::int64_t p, std::int64_t h) noexcept;
[[nodiscard]] std::int64_t ledge_share(std::int64_t gd) noexcept;
// E of a bed h mm thick (per mille): max(ST_LEDGE_RISE_PM, 1000 - ST_RISE_MAX_MM 1000 / h).
[[nodiscard]] std::int64_t bed_rise_pm(std::int64_t h) noexcept;
// T(u) of a bed h thick with ledge rise e and ledge share lv (0 <= u <= h), and T(u) - u.
[[nodiscard]] std::int64_t strata_t(std::int64_t u, std::int64_t h, std::int64_t e, std::int64_t lv) noexcept;
[[nodiscard]] std::int64_t strata_d(std::int64_t u, std::int64_t h, std::int64_t e, std::int64_t lv) noexcept;
// The world's dip direction index q (0 to 15) and dip (per mille, tan 8 to 20 deg).
[[nodiscard]] int strata_dip(std::uint64_t seed) noexcept;
[[nodiscard]] std::int64_t strata_dip_pm(std::uint64_t seed) noexcept;
// One block of beds: start[k] (mm from the block's base) of bed k, start[8] = ST_BLOCK_MM; bit k of weak: bed k is weak.
struct BedBlock {
    std::array<std::int32_t, ST_BEDS + 1> start{};
    std::uint32_t weak = 0;
};
[[nodiscard]] BedBlock bed_block(std::uint64_t seed, std::int64_t j) noexcept;
// The largest whole degree d with 320 tan d <= g (0 to 89).
[[nodiscard]] int slope_degrees(std::int64_t g) noexcept;
// L_wet of a chamfer distance D.
[[nodiscard]] std::int64_t lwet_ramp(std::int64_t d) noexcept;

// --- 4.1 the cells --------------------------------------------------------------------------

struct RockCellInputs {
    int n = 0;
    std::span<const std::int16_t> elevation;  // dm
    std::span<const std::int32_t> hd;         // V3D-06's hd (dm), for the aspect
    const GroundCells* cells = nullptr;       // type and painted (empty: type 0, none painted)
    std::span<const std::uint8_t> water;      // empty: none
    std::span<const std::int16_t> mw;         // V3D-06's mountain weight (empty: 0)
    std::int32_t kq = 1000;
    std::int32_t cal_pm = HEIGHT_CAL_PM_TODAY;
};

struct RockCells {
    int n = 0;
    std::int32_t kq = 1000;
    std::int32_t cal_pm = HEIGHT_CAL_PM_TODAY;
    std::vector<std::int16_t> rk;     // per mille
    std::vector<std::int16_t> l_wet;  // per mille
    std::vector<std::int16_t> ax;     // unit downslope x 1024
    std::vector<std::int16_t> az;
    std::vector<std::int16_t> g;      // world slope (320 = 45 deg), clamped to int16
    std::vector<std::int16_t> gd;     // drawn base slope g kq / 1000
};

// The parts of rk (4.1) for one cell of world slope g, type, mountain weight
// mw and elevation e (dm); wet, painted and land as the cell has them.
[[nodiscard]] std::int64_t rock_weight(std::int64_t g, std::uint8_t type, bool painted, std::uint8_t water, std::int64_t mw,
                                       std::int64_t e_dm, std::int32_t cal_pm) noexcept;
[[nodiscard]] RockCells build_rock_cells(const RockCellInputs& in);

// --- 4.2 the water gap ----------------------------------------------------------------------

struct WaterGap {
    struct Box {
        std::int64_t x0, z0, x1, z1;  // mm, world frame (as PointMm)
    };
    int n = 0;
    std::int64_t origin_mm = 0;
    std::vector<Box> boxes;                  // one per level tile: the box of its level vertices
    std::vector<std::uint32_t> first;        // per coarse cell (n * n + 1), CSR
    std::vector<std::uint32_t> ids;          // piece id, or pieces + box id
    std::uint32_t pieces = 0;
    std::int64_t ribbon_gap = GAP_MM;  // ribbon_gap_mm of the model's spacing
};
// The index of every channel, ribbon and entry piece and every level tile's box
// whose influence square (reach + its gap + GAP_RAMP_MM) meets a coarse cell.
[[nodiscard]] WaterGap build_water_gap(const WaterModel& m, int n);
// tau_p of 4.2 at a point (world mm): 1000 when nothing is near.
// gap_mm, ramp_mm: GAP_MM and GAP_RAMP_MM for the relief; the ground kinds
// (4.7 r7) use KIND_GAP_MM and KIND_GAP_RAMP_MM, and then the ribbons' LOD
// slack (ribbon_gap_mm) is not added: it guards the drawn ground, not textures.
[[nodiscard]] std::int64_t water_gap_tau(const WaterGap& gap, const WaterModel& m, std::int64_t x_mm, std::int64_t z_mm,
                                         std::int64_t gap_mm = GAP_MM, std::int64_t ramp_mm = GAP_RAMP_MM) noexcept;

// --- 4.3 the layer --------------------------------------------------------------------------

struct RockPlan {
    RockCells cells;
    WaterGap gap;
    const WaterModel* water = nullptr;  // null: no water model (tau_p = 1000)
    std::uint64_t seed = 0;
    Relief relief;
    std::int32_t kq = 1000;
    int dip = 0;
    std::int32_t dx = 1024, dz = 0;
    std::int64_t dip_pm = ST_DIP_LO_PM;
    std::array<std::uint32_t, 2> warp_keys{};
    std::array<std::uint32_t, 2> ledge_keys{};
    std::int64_t bed_j0 = 0;          // the first cached block
    std::vector<BedBlock> beds;       // blocks bed_j0 .. (others computed on demand)
    std::array<std::uint32_t, 2> gul_keys{};
    std::array<std::uint32_t, 2> kn_keys{};
    std::array<std::uint32_t, 6> kind_keys{};  // r5: patch_key 29, 30, 31; r6: 32; r7: 33, 34 (4.7)
};

[[nodiscard]] RockPlan make_rock_plan(RockCells cells, const WaterModel* water, std::uint64_t seed, Relief relief);

// The bed holding bedding height sigma (mm): its thickness h, u = sigma - its base (0 <= u < h), weak.
struct BedAt {
    std::int64_t h = ST_STEP_MM;
    std::int64_t u = 0;
    bool weak = false;
    std::uint64_t hash = 0;  // h_k of 4.3 (r5: the bed's kind and texture angle, 4.7)
};
[[nodiscard]] BedAt bed_at(const RockPlan& rp, std::int64_t sigma) noexcept;
// p of 4.3: the uphill rise of the bedding across a slope of drawn base gd
// and unit downslope (ax, az) x 1024 (320 = 45 deg).
[[nodiscard]] std::int64_t strata_rise(const RockPlan& rp, std::int64_t gd, std::int64_t ax, std::int64_t az) noexcept;
// The ledge-strength noise at (xm, zm) metres (per mille, before the gully fade).
[[nodiscard]] std::int64_t ledge_noise(const RockPlan& rp, std::int64_t xm, std::int64_t zm) noexcept;
// The gully fade of the ledges at first-octave gully value c0 (per mille).
[[nodiscard]] std::int64_t ledge_gully_fade(std::int64_t c0) noexcept;

// R and the parts the shading reads, at one fine vertex.
struct RockParts {
    std::int32_t r = 0;     // R, drawn mm
    std::int32_t w = 0;     // omega, per mille
    std::int32_t w_st = 0;
    std::int32_t w_g = 0;
    std::int32_t c0 = 0;    // the first gully octave (-32768 to 32768)
    std::int32_t ls = 0;    // ledge strength (per mille, gully fade included)
    bool riser = false;     // u > uL on a bed that is not weak
    bool weak = false;
    bool foot = false;      // r5: u in [uL - TALUS_MM, uL] on a bed that is not weak, w_st and ls >= 300
    std::int64_t sigma = 0; // r5: the bedding height (mm)
    // r6 (4.7): the bed (h, u, uL in mm), the drawn base slope, the world slope
    // (bilinear of the cells, set by rock_at) and |grad sigma| (per mille).
    std::int32_t h = 0;
    std::int32_t u = 0;
    std::int32_t ul = 0;
    std::int32_t gd = 0;
    std::int32_t g = 0;
    std::int32_t grad = GRAD_MIN_PM;
    std::int32_t wk = 0;    // r7 (4.7): the ground kinds' weight (omega with KIND_GAP_MM), >= w
};
// omega of 4.3 at fine vertex (xf, yf) (pads, water gap and rock weight only:
// independent of k).
[[nodiscard]] std::int64_t rock_omega(const RockPlan& rp, const DetailPlan& dp, int xf, int yf) noexcept;
// 4.3 at fine vertex (xf, yf) of world height B (mm, the V3D-12 field).
[[nodiscard]] RockParts rock_at(const RockPlan& rp, const DetailPlan& dp, int xf, int yf, std::int64_t b_mm) noexcept;
// R alone from omega and the drawn base: the arithmetic of 4.3 (U200, U201).
// r3: the two DIR16 frames either side of the unit aspect (ax, az) x 1024
// and their weights (per mille, summing to 1000; continuous in the aspect).
struct GullyFrames {
    std::array<std::size_t, 2> q{};
    std::array<std::int64_t, 2> w{};
};
[[nodiscard]] GullyFrames gully_frames(std::int64_t ax, std::int64_t az) noexcept;
[[nodiscard]] RockParts rock_terms(const RockPlan& rp, std::int64_t w, std::int64_t gdv, std::int64_t ax, std::int64_t az,
                                   std::int64_t xm, std::int64_t zm, std::int64_t b_mm) noexcept;
// Hc of 4.4 (world-equivalent mm).
[[nodiscard]] constexpr std::int64_t rock_hc(std::int64_t b_mm, std::int64_t r_mm, std::int64_t kq) noexcept {
    const std::int64_t a = r_mm * 1000;
    const std::int64_t q = a / kq;
    return b_mm + ((a % kq != 0 && a < 0) ? q - 1 : q);
}
// drawn of 4.4 (float metres): Relief::map(B / 1000) + R / 1000.
[[nodiscard]] float rock_drawn(const Relief& relief, std::int64_t b_mm, std::int64_t r_mm) noexcept;
// 4.6's darkening amount dk (0 to 88) of a vertex's parts.
[[nodiscard]] std::int64_t rock_dark(const RockParts& p) noexcept;

// --- 4.7 Ground kinds (r5; r6 shares) ---------------------------------------------------------
enum class GroundKind : std::uint8_t { none = 0, rock = 1, scree = 2, lichen = 3, turf = 4 };
inline constexpr int GROUND_KIND_COUNT = 5;
struct KindOut {
    std::uint32_t control = 0;
    GroundKind kind = GroundKind::none;
    std::int32_t dim = 1000;  // the colour map's scale (per mille, green)
    std::array<std::int32_t, 3> dim_rgb{1000, 1000, 1000};  // r7: per channel, from the two drawn ids
    std::int32_t scree = 0;   // the scree share (per mille)
};
// The colour map's scale (per mille) of channel ch (0 red, 1 green, 2 blue).
[[nodiscard]] std::int64_t kind_colour_scale(const KindOut& k, std::size_t ch) noexcept;
// r7: omega with the ground kinds' water gap (KIND_GAP_MM).
[[nodiscard]] std::int64_t kind_omega(const RockPlan& rp, const DetailPlan& dp, int xf, int yf) noexcept;
// r7: the lightness (per mille) of the bed holding bedding height sigma, blended
// with the nearer neighbour's over BED_LIGHT_SOFT_MM of plan (grad per mille).
[[nodiscard]] std::int64_t bed_light(const RockPlan& rp, std::int64_t sigma, std::int64_t grad) noexcept;
// The tone group of 4.7 holding bedding height sigma: its tone id (11, 15
// or 16) and texture angle, the distances (mm) to its lower and upper
// boundary and the tones of the groups below and above.
struct ToneAt {
    std::uint8_t tone = 11;
    std::uint8_t angle = 0;
    std::uint8_t below = 11;
    std::uint8_t above = 11;
    std::int64_t d_lo = 0;
    std::int64_t d_hi = 0;
};
[[nodiscard]] ToneAt tone_at(const RockPlan& rp, std::int64_t sigma) noexcept;
// 4.7 on r4's control word `cc` at a vertex (xm, zm metres) whose RockParts
// are `parts`; snow_near (per mille) is the bilinear share of the vertex's
// coarse corners whose control has the snow overlay. The control is returned
// unchanged (kind none, dim 1000) where w < KIND_W_MIN, the base is above 10
// or the snow overlay holds (blend >= 128). (V3D-13 4.10 r14's forest
// floor share here is gone in r15: litter is written after the trees are
// placed, apply_mountain_litter in detail.hpp.)
[[nodiscard]] KindOut ground_kind(const RockPlan& rp, const RockParts& parts, std::int64_t xm, std::int64_t zm, std::uint32_t cc,
                                  std::int64_t snow_near) noexcept;
// The tone id of a group hash (4.7): 11 for (h >> 40) mod 20 below 8, 15 below 14, else 16.
[[nodiscard]] std::uint8_t bed_rock_id(std::uint64_t bed_hash) noexcept;
// A control word Terrain3D draws as intended: base at most 16, overlay at
// most 17 (r7: scree, SCREE_ID, is only ever an overlay),
// bits 0 to 9 (auto shader, hole, navigation, UV scale) clear, and not
// base == overlay at blend 255 (Terrain3D then samples neither slot and the
// pixel is black).
[[nodiscard]] bool control_drawable(std::uint32_t control) noexcept;
[[nodiscard]] std::optional<bool> parse_on_off(std::string_view v) noexcept;
[[nodiscard]] std::string ground_kinds_status_text(const std::array<std::uint64_t, GROUND_KIND_COUNT>& counts);
// (byte (255 - dk) + 127) / 255.
[[nodiscard]] constexpr std::uint8_t rock_dark_byte(std::uint32_t byte, std::int64_t dk) noexcept {
    return static_cast<std::uint8_t>((static_cast<std::int64_t>(byte) * (255 - dk) + 127) / 255);
}

// --- R in the field (4.4) ---------------------------------------------------------------------

// RockTiles (terrain_data.hpp, held by GroundField): R per fine vertex in 64 m tiles.
[[nodiscard]] RockTiles rock_tiles_for(int v, int s);

// One band's R: the tiles meeting its rows that hold any R != 0 (rows
// outside the band 0), with its statistics.
struct RockBandOut {
    std::vector<std::uint32_t> tile_ids;
    std::vector<std::int32_t> values;  // per tile, per x per
    std::uint64_t nonzero = 0;
    std::array<std::uint64_t, GROUND_KIND_COUNT> kinds{};  // r5: vertices per ground kind
    double sum_sq_m = 0.0;  // sum of (R / 1000)^2 over the vertices with R != 0
    std::uint64_t usec = 0;
};
// Merges the bands' tiles in order into `tiles` (each tile's rows come from one band).
void merge_rock_bands(std::span<const RockBandOut> bands, RockTiles& tiles);

// The world-equivalent height of a fine vertex: unmap(drawn - R) + R / k (metres).
[[nodiscard]] float world_equiv_vertex(const GroundField& field, int xf, int yf) noexcept;
// The same at (X, Z): unmap(ground_height - r) + r / k, r the R of the drawn
// triangle under (X, Z); with no rock there exactly relief.unmap(ground_height).
[[nodiscard]] float world_equiv(const GroundField& field, float X, float Z) noexcept;
// R (metres) on the drawn triangle under (X, Z).
[[nodiscard]] float rock_drawn_m(const GroundField& field, float X, float Z) noexcept;

// --- Options, status and the coverage line (6) --------------------------------------------

[[nodiscard]] std::optional<bool> parse_rock_relief(std::string_view v) noexcept;
[[nodiscard]] std::string rock_relief_refusal(std::string_view v);
[[nodiscard]] bool parse_look_v3d12(std::string_view v) noexcept;
[[nodiscard]] std::string look_v3d12_refusal(std::string_view v);
inline constexpr const char* ROCK_RELIEF_OFF_STATUS = "rock relief: off";

struct RockReliefStats {
    std::uint64_t vertices = 0;  // with R != 0
    std::uint64_t total = 0;
    double rms_m = 0.0;
    double build_ms = 0.0;
};
// "rock relief: <n> vertices (<p>%), rms <m> m; built in <ms> ms".
[[nodiscard]] std::string rock_relief_status_text(const RockReliefStats& s);

struct RockCover {
    std::uint64_t cells = 0;
    std::int64_t strata_pm = 0;
    std::int64_t ledges_pm = 0;
    std::int64_t gullies_pm = 0;
    std::array<int, 9> deciles{};  // d10 .. d90, whole degrees
};
// Over the land cells with rk >= COVER_RK_MIN (types from `cells`, empty: all land):
// strata min(gate_st(gd), gate_p(p)) >= 500; ledges that and its product with
// ledge_noise at the cell's vertex >= 500 (r4); gullies gate_g(gd) >= 500.
[[nodiscard]] RockCover rock_cover(const RockPlan& rp, const GroundCells& cells);
// "rock cover: <n> cells with rk >= 500; strata <a> permille, ledges <l> permille, gullies <b> permille; drawn slope deciles <d10> .. <d90> deg".
[[nodiscard]] std::string rock_cover_text(const RockCover& c);
// The status's short form: "rock cover: strata <a> permille, ledges <l> permille, gullies <b> permille".
[[nodiscard]] std::string rock_cover_status_text(const RockCover& c);

}  // namespace unmapped::terrain
