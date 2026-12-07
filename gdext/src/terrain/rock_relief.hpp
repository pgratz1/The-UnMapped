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

// The world's height scale against today's worlds, per mille: 1000 for every
// world file today, 400 for the lower worlds of the coming generator change
// (spec 15; the world gives no sign of it yet, 13 item 2).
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
// 4.3 strata (shape rules: the drawn base slope gd).
inline constexpr std::int64_t ST_STEP_MM = 16000;
inline constexpr std::int64_t ST_RISER_MM = 6000;
inline constexpr std::int64_t ST_LEDGE_MIN_PM = 350;
inline constexpr std::int64_t ST_LEDGE_MAX_PM = 950;
inline constexpr std::int64_t ST_LEDGE_RISE_PM = 150;  // E
inline constexpr std::int64_t ST_DIP_PM = 60;
inline constexpr std::int64_t ST_WARP_MM = 9000;
inline constexpr std::int32_t ST_WARP_LAMBDA_M = 384;
inline constexpr std::array<std::int32_t, 4> GATE_ST = {68, 116, 381, 554};
inline constexpr std::array<std::int32_t, 2> GATE_G = {45, 86};
// Gullies and knobs.
inline constexpr std::array<std::int32_t, 2> GUL_LAMBDA_DM = {960, 400};
inline constexpr std::array<std::int64_t, 2> GUL_AMP_MM = {9000, 2500};
inline constexpr std::int64_t GUL_STRETCH = 4;
inline constexpr std::array<std::int32_t, 2> KN_LAMBDA_DM = {640, 240};
inline constexpr std::array<std::int64_t, 2> KN_AMP_MM = {1800, 900};
inline constexpr std::int64_t ROCK_MAX_MM = 12000;
// 4.6 darkening.
inline constexpr std::int64_t GUL_DARK = 60;
inline constexpr std::int64_t RISER_DARK = 28;
// 6 the coverage line.
inline constexpr std::int32_t COVER_RK_MIN = 500;
inline constexpr std::uint64_t STRATA_KEY = 0x7374726174613133ull;  // "strata13"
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
// The ledge share Lv (per mille) at a drawn base slope gd.
[[nodiscard]] std::int64_t ledge_share(std::int64_t gd) noexcept;
// T(u) and d_st of 4.3 at u (0 <= u < ST_STEP_MM) for a ledge share Lv.
[[nodiscard]] std::int64_t strata_t(std::int64_t u, std::int64_t lv) noexcept;
[[nodiscard]] std::int64_t strata_d(std::int64_t u, std::int64_t lv) noexcept;
// The world's dip direction index q (0 to 15).
[[nodiscard]] int strata_dip(std::uint64_t seed) noexcept;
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
[[nodiscard]] std::int64_t water_gap_tau(const WaterGap& gap, const WaterModel& m, std::int64_t x_mm, std::int64_t z_mm) noexcept;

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
    std::uint32_t warp_key = 0;
    std::array<std::uint32_t, 2> gul_keys{};
    std::array<std::uint32_t, 2> kn_keys{};
};

[[nodiscard]] RockPlan make_rock_plan(RockCells cells, const WaterModel* water, std::uint64_t seed, Relief relief);

// R and the parts the shading reads, at one fine vertex.
struct RockParts {
    std::int32_t r = 0;     // R, drawn mm
    std::int32_t w = 0;     // omega, per mille
    std::int32_t w_st = 0;
    std::int32_t w_g = 0;
    std::int32_t c0 = 0;    // the first gully octave (-32768 to 32768)
    bool riser = false;     // u > uL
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
    std::int64_t gullies_pm = 0;
    std::array<int, 9> deciles{};  // d10 .. d90, whole degrees
};
// Over the land cells with rk >= COVER_RK_MIN (types from `cells`, empty: all land).
[[nodiscard]] RockCover rock_cover(const RockCells& rc, const GroundCells& cells);
// "rock cover: <n> cells with rk >= 500; strata <a> permille, gullies <b> permille; drawn slope deciles <d10> .. <d90> deg".
[[nodiscard]] std::string rock_cover_text(const RockCover& c);
// The status's short form: "rock cover: strata <a> permille, gullies <b> permille".
[[nodiscard]] std::string rock_cover_status_text(const RockCover& c);

}  // namespace unmapped::terrain
