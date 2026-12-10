#pragma once

// Ground detail of the 3D terrain preview (spec V3D-06 sections 3 to 9, 14).
//
// Plain C++, no Godot types, no threads: the fine layouts, the integer
// upsampling of the 16 m heights, the coarse factor fields, the seeded
// detail noise, the pads under markers, the field itself and the fine
// control and colour maps, and the statistics of the bench. Every value
// that reaches a buffer is integer arithmetic (17): uint32 and uint64
// wrapping hashes, int64 products and floor division written out. The
// scene (terrain_preview.cpp) runs build_detail_band on worker tasks, one
// band of rows each; every vertex is a pure function of the DetailPlan and
// its coordinates, so the result is the same for any band split.

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "terrain/ground.hpp"
#include "terrain/look.hpp"
#include "terrain/terrain_data.hpp"

namespace unmapped::terrain {

struct WaterModel;  // water.hpp (V3D-12)
struct RockPlan;
struct AlpineFrame;    // rock_relief.hpp (V3D-13)
struct LitterTree;     // alpine.hpp (V3D-13 4.10.3)
struct RockBandOut;

// --- Constants (5 to 7) ---------------------------------------------------------------

// Retuned after Paul's flight of 2026-11-28 (bursty ground, dramatic towards
// the mountains, terraces under places; gdext/README.md "Rugged ground").
inline constexpr std::int32_t A_MAX_CM = 3000;  // the fine layer's cap (V3D-06 r1: 1200)
// The octaves of 16 m and less keep r1's cap, so that the steps between
// vertices stay as before; only the longer octaves grow beyond it.
inline constexpr std::int32_t A_SHORT_CAP_CM = 1200;
inline constexpr std::int32_t SHORT_LAMBDA = 16;  // m
// Mountain weight mw (per mille) = max(proximity, relief, wide relief):
//   proximity p = clamp(1000 - D_alpine 1000 / PROX_REACH), squared (p p / 1000);
//   relief rc = clamp((R9 - REL_LO_DM) 1000 / (REL_HI_DM - REL_LO_DM)), R9 the
//   max - min of the elevation over 9 x 9 cells;
//   wide relief rw = clamp((R33 - WIDE_LO_DM) 1000 / (WIDE_HI_DM - WIDE_LO_DM)),
//   R33 over (2 WIDE_R + 1)^2 cells (528 m), so a valley floor between peaks
//   is rough.
// M = 1000 + M_GAIN mw / 1000 (r1: 1000 + m_rel + prox / 2, at most 2500).
inline constexpr std::int32_t PROX_REACH = 384;  // chamfer units (3 per cell): 128 cells, 2,048 m
// The *_DM values are relief decimetres, the stored height unit (4 cm true
// above sea level since P1-07; terrain_data.hpp, relief_mm): the numbers are
// those Paul reviewed and stay.
inline constexpr std::int32_t REL_LO_DM = 80;
inline constexpr std::int32_t REL_HI_DM = 1500;
inline constexpr std::int32_t WIDE_R = 24;
inline constexpr std::int32_t WIDE_LO_DM = 600;
inline constexpr std::int32_t WIDE_HI_DM = 8000;
inline constexpr std::int32_t M_GAIN = 3000;
// The patch field: z (per mille, -1000 to 1000) = (PATCH_W_LARGE n_large +
// (1000 - PATCH_W_LARGE) n_small) / 32768 of two value-noise octaves.
inline constexpr std::int32_t PATCH_LAMBDA_SMALL = 320;   // m
inline constexpr std::int32_t PATCH_LAMBDA_LARGE = 1024;  // m
inline constexpr std::int32_t PATCH_W_LARGE = 600;
// Patch factor P (per mille) piecewise linear in z through these knots,
// constant beyond the ends. Second retune (Paul, 2026-11-28: patches rougher
// and more common): 55 to 60 % of the ground at P <= 1000, 21 to 24 % at
// P >= 2000, P up to 7000 (first retune: {-450, 330}, {250, 1000}, {450, 2000},
// {600, 4000}).
inline constexpr std::array<std::array<std::int32_t, 2>, 5> PATCH_KNOTS = {
    {{-450, 330}, {40, 830}, {240, 2000}, {400, 4500}, {550, 7000}}};
// Rough weight R (per mille): smoothstep of z from ROUGH_Z0 to ROUGH_Z1
// (first retune: 300 to 550).
inline constexpr std::int32_t ROUGH_Z0 = 160;
inline constexpr std::int32_t ROUGH_Z1 = 400;
// Hummocks: three octaves, rounded (no billow), half the cell's ridge in mountains.
inline constexpr std::array<std::int32_t, 3> HUM_LAMBDA = {96, 48, 24};
inline constexpr std::array<std::int32_t, 3> HUM_PM = {350, 400, 250};
inline constexpr std::int32_t HUM_PATCH_CM = 1500;  // at R 1000 on grassland-like ground (first retune: 700)
inline constexpr std::int32_t HUM_MOUNT_CM = 2000;  // times mw (2000 - mw) / 1000, so foothills get most of it
// The mountain hummocks read P at most this (the first retune's top), and the
// cell takes the larger of the patch and mountain hummocks (first retune: the sum).
inline constexpr std::int32_t HUM_MOUNT_P_MAX = 4000;
inline constexpr std::int32_t H_MAX_CM = 2000;
// The hummocks take this share (per mille) of the cell's ridge.
inline constexpr std::int32_t HUM_RIDGE_PM = 500;
// Pads: a terrace at P (the mean of hd over the footprint). Within
// TERRACE_FLAT_MM of P the ground is cut or filled to P exactly; beyond it
// the terrace follows the slope at TERRACE_SLOPE_PM of it. The level blend
// falls off over fall = clamp(3 cut + 8, PAD_FALL, PAD_FALL_MAX) m beyond r0
// (cut: the largest cut or fill in metres), the noise over PAD_QUIET more
// metres at full calm and then PAD_APRON more.
inline constexpr std::int64_t TERRACE_FLAT_MM = 8000;
inline constexpr std::int64_t TERRACE_SLOPE_PM = 500;
inline constexpr std::int32_t PAD_FALL = 16;      // m, at least (r1: always 48)
inline constexpr std::int32_t PAD_FALL_MAX = 96;  // m
inline constexpr std::int32_t PAD_QUIET = 8;      // m
inline constexpr std::int32_t PAD_APRON = 64;     // m
inline constexpr std::uint64_t DETAIL_KEY = 0x64657461696C3036ull;
inline constexpr int DETAIL_DEFAULT_SPACING = 4;
inline constexpr int DETAIL_DEFAULT_THREADS = 8;
inline constexpr int DETAIL_MAX_THREADS = 16;
inline constexpr int DETAIL_BAND_ROWS = 256;

struct DetailAmplitude {
    std::int32_t amp_cm;
    std::int32_t ridge_pm;
    std::int32_t billow_pm;
};
// Table 5, indexed by land type 0 to 10.
extern const std::array<DetailAmplitude, 11> DETAIL_AMPLITUDE;

// 6: octave wavelengths (m) and weights (per mille); octave 5 only at s = 2.
inline constexpr std::array<std::int32_t, 6> OCT_LAMBDA = {128, 64, 32, 16, 8, 4};
inline constexpr std::array<std::int32_t, 6> OCT_PM = {361, 252, 177, 124, 86, 60};

// Floor division for b > 0 (C++ division truncates).
[[nodiscard]] constexpr std::int64_t fdiv(std::int64_t a, std::int64_t b) noexcept {
    const std::int64_t q = a / b;
    return (a % b != 0 && a < 0) ? q - 1 : q;
}

// --- Options and layouts (3.2, 13.2) ----------------------------------------------------

// `off` gives 0; 8, 4 or 2 that spacing; anything else nullopt.
[[nodiscard]] std::optional<int> parse_ground_detail(std::string_view v);
[[nodiscard]] std::optional<int> parse_detail_threads(std::string_view v);
[[nodiscard]] std::string ground_detail_refusal(std::string_view v);
[[nodiscard]] std::string detail_threads_refusal(std::string_view v);
inline constexpr const char* DETAIL_LIMIT_NOTE = "--ground-detail 2 is limited to maps of 512 and 1024 cells: 4 m used";
inline constexpr const char* DETAIL_OFF_STATUS = "ground detail: off (16 m, as V3D-05)";

// The spacing used for a requested one on a map of n cells: 2 at 2048 is 4.
[[nodiscard]] int effective_spacing(int n, int s) noexcept;
// The fine layout of 3.2 for a coarse layout and spacing s in {2, 4, 8}.
[[nodiscard]] Layout fine_layout(const Layout& coarse, int s);
// 7 + log2(16 / s).
[[nodiscard]] int detail_mesh_lods(int s) noexcept;

// --- Upsampling (4) --------------------------------------------------------------------

// hd of V3D-01 5.2 in decimetres per cell: e + d where e > 0 and d > 0, else e.
[[nodiscard]] std::vector<std::int32_t> coarse_decimetres(std::span<const std::int16_t> elevation,
                                                          std::span<const std::uint16_t> water_depth);
// The four Catmull-Rom weights W(-1), W(0), W(1), W(2) at a of f, scaled by 2 f^3.
[[nodiscard]] std::array<std::int64_t, 4> catmull_rom_weights(int a, int f) noexcept;
// up_mm at fine vertex (xf, yf) of a map of n cells at factor f.
[[nodiscard]] std::int64_t upsample_mm(std::span<const std::int32_t> hd, int n, int f, int xf, int yf) noexcept;

// --- Coarse factor fields (5) ----------------------------------------------------------

// 3 per orthogonal step, 4 per diagonal; sources 0, others 6 n.
[[nodiscard]] std::vector<std::int32_t> chamfer_distance(const std::vector<std::uint8_t>& source, int n);
// clamp((D - 3) 1000 / 6, 0, 1000), and 0 for D <= 4 (built: the diagonal
// neighbour of a wet cell is 0, so every quad touching one is noise free).
[[nodiscard]] std::int32_t detail_ramp(std::int32_t d) noexcept;

struct DetailFactors {
    int n = 0;
    std::vector<std::int32_t> a_cell;   // cm
    std::vector<std::int16_t> ridge;    // Rb, per mille
    std::vector<std::int16_t> billow;   // Bb, per mille
    std::vector<std::int16_t> w_noise;  // per mille
    std::vector<std::int16_t> w_level;  // per mille
    std::vector<std::int16_t> m;        // M, 1000 to 1000 + M_GAIN
    std::vector<std::int16_t> mw;       // mountain weight, per mille
    std::vector<std::int16_t> patch;    // P on the cell (after the mountain lift), per mille
    std::vector<std::int16_t> rough;    // R, per mille
    std::vector<std::int32_t> h_cell;   // hummock amplitude, cm
};

// The patch field's z (per mille) at (xm, zm) metres, P(z) and R(z).
[[nodiscard]] std::int32_t patch_z(std::uint64_t seed, std::int64_t xm, std::int64_t zm) noexcept;
[[nodiscard]] std::int32_t patch_factor(std::int32_t z) noexcept;
[[nodiscard]] std::int32_t rough_weight(std::int32_t z) noexcept;
[[nodiscard]] std::uint32_t patch_key(std::uint64_t seed, int k) noexcept;  // k 1 small, 2 large, 3 hummocks, 4 clusters

// Section 5 from the elevation (dm), the ground cells (empty: every cell type
// 0, none painted) and the water layer (empty when absent).
[[nodiscard]] DetailFactors build_detail_factors(const Layout& layout, std::span<const std::int16_t> elevation,
                                                 const GroundCells& cells, std::span<const std::uint8_t> water,
                                                 std::uint64_t seed = 0);

// --- Noise (6) -------------------------------------------------------------------------

[[nodiscard]] std::uint32_t octave_key(std::uint64_t seed, int o) noexcept;
[[nodiscard]] std::uint32_t warp_key(std::uint64_t seed, int axis) noexcept;  // axis 1 x, 2 z
// One value-noise octave n_o at (X_m, Z_m) metres from the map's corner.
[[nodiscard]] std::int32_t noise_octave(std::uint32_t key, std::int32_t lambda, std::int64_t xm, std::int64_t zm) noexcept;
// The number of octaves used at spacing s (lambda >= 2 s).
[[nodiscard]] int octave_count(int s) noexcept;
// N(v) of 6 with the given ridge and billow (per mille).
[[nodiscard]] std::int32_t detail_noise(const std::array<std::uint32_t, 6>& keys, int octaves, std::int64_t xm,
                                        std::int64_t zm, std::int32_t ridge, std::int32_t billow) noexcept;

// --- Pads (7) --------------------------------------------------------------------------

// A place a pad lies under: its model cell and r0 (m).
struct PadPlace {
    int cell_x = 0;
    int cell_y = 0;
    std::int32_t r0 = 0;
};

struct Pad {
    int cell_x = 0;
    int cell_y = 0;
    std::int64_t x = 0;  // anchor, metres from the map's corner (16 cell_x)
    std::int64_t z = 0;
    std::int32_t r0 = 0;
    std::int64_t p_mm = 0;   // P: the mean of 100 hd over the footprint's cells
    std::int32_t rel_dm = 0;  // max - min of hd over the footprint's cells
    std::int32_t fall = PAD_FALL;  // m, the level blend's fall-off
};

// The terrace's height (mm) over a point whose upsampled ground is up_mm.
[[nodiscard]] std::int64_t terrace_mm(const Pad& pad, std::int64_t up_mm) noexcept;
// The noise fade of a pad (per mille, 1000 inside r0 + PAD_QUIET, 0 from
// r0 + fall + PAD_APRON on) at Chebyshev distance d.
[[nodiscard]] std::int64_t pad_calm(const Pad& pad, std::int64_t d) noexcept;
// The reach of a pad's influence beyond its anchor (m).
[[nodiscard]] std::int64_t pad_reach(const Pad& pad) noexcept;

// 7: one pad per place in order, none on a model cell of a lake or the sea
// (water 2 or 3) or with E <= 0 (built; the spec's water != 0 would drop the
// river cells most settlements stand on). hd as coarse_decimetres.
[[nodiscard]] std::vector<Pad> build_pads(std::span<const PadPlace> places, int n, std::span<const std::int32_t> hd,
                                          std::span<const std::int16_t> elevation, std::span<const std::uint8_t> water);
// sm(t) of 7.
[[nodiscard]] std::int64_t pad_smooth(std::int64_t t) noexcept;
// rho_i(d) of 7: the level blend, 1000 within r0, 0 from r0 + fall on.
[[nodiscard]] std::int64_t pad_rho(const Pad& pad, std::int64_t d) noexcept;

// --- The plan and the bands (8, 9) -----------------------------------------------------

struct DetailPlan {
    int n = 0;   // coarse cells per side
    int s = 4;   // spacing
    int f = 4;   // 16 / s
    int v = 0;   // n f
    std::uint64_t seed = 0;
    std::vector<std::int32_t> hd;
    DetailFactors factors;
    std::vector<Pad> pads;
    // Pads per 256 m block (16 x 16 cells) whose influence square meets it.
    int blocks = 0;
    std::vector<std::vector<std::uint32_t>> block_pads;
    std::array<std::uint32_t, 6> keys{};
    std::array<std::uint32_t, 3> hum_keys{};
    int octaves = 0;
    std::uint32_t warp_x = 0;
    std::uint32_t warp_z = 0;
    // Fine control and colour (9): coarse control (empty: control 0 on every
    // vertex) and colour (RGBA, empty: no colour); look.rock picks the rock id.
    std::span<const std::uint32_t> control;
    std::span<const std::uint8_t> colour;
    bool textured = false;
    Look look;
    // V3D-07: real textures pick the rock overlay by rock_patch (8) and
    // multiply land and shore colours by macro_byte (7.3).
    bool rock_patches = false;
    // V3D-13 r5 (4.7): ground kinds on the rock relief's vertices (needs rock).
    bool ground_kinds = false;
    bool macro = false;
    // V3D-12: when set, the bands carve the channels (3.6) and paint the beds
    // and the wet band (4.1, 4.2); null: V3D-11's ground.
    const WaterModel* water = nullptr;
    // V3D-12 8.3: microseconds spent carving, summed over the band threads (optional).
    std::atomic<std::uint64_t>* carve_usec = nullptr;
    // V3D-13 4.5: when set, the bands add the rock relief R to the V3D-12
    // field, read control and colour from Hc and write the drawn heights
    // (Relief::map(B) + R, the relief applied in the band); null: V3D-12's
    // ground exactly (heights in world metres, the caller applies relief).
    const RockPlan* rock = nullptr;
    // V3D-13 4.10: when set, the fine control lowers the snow line's edge
    // into hollows and breaks it into patches (alpine.hpp; the litter under
    // the trees is apply_mountain_litter's, r15); alpine_kq is the relief
    // (per mille) that turns the world-equivalent slope into the drawn one.
    // Null: as before.
    const AlpineFrame* alpine = nullptr;
    std::int32_t alpine_kq = 1000;
};

// The plan of a world: factors, pads and keys; spans in `plan` point into
// the caller's buffers, which must outlive every band.
[[nodiscard]] DetailPlan make_detail_plan(const Layout& coarse, int s, std::uint64_t seed,
                                          std::span<const std::int16_t> elevation,
                                          std::span<const std::uint16_t> water_depth, const GroundCells& cells,
                                          std::span<const std::uint8_t> water, std::span<const PadPlace> places,
                                          std::span<const std::uint32_t> control, std::span<const std::uint8_t> colour,
                                          bool textured, const Look& look);

// detail_noise split into the octaves longer than SHORT_LAMBDA and the rest.
[[nodiscard]] std::array<std::int32_t, 2> detail_noise_parts(const std::array<std::uint32_t, 6>& keys, int octaves,
                                                            std::int64_t xm, std::int64_t zm, std::int32_t ridge,
                                                            std::int32_t billow) noexcept;
// The hummock noise (-32768 to 32767) with the given ridge (per mille).
[[nodiscard]] std::int32_t hummock_noise(const std::array<std::uint32_t, 3>& keys, std::int64_t xm, std::int64_t zm,
                                         std::int32_t ridge) noexcept;
// H (mm) at fine vertex (xf, yf), and N_pad (per mille) there: the calm of
// the pads, 1000 away from every pad.
[[nodiscard]] std::int64_t field_mm(const DetailPlan& plan, int xf, int yf) noexcept;
[[nodiscard]] std::int32_t pad_noise_factor(const DetailPlan& plan, std::int64_t xm, std::int64_t zm) noexcept;

// Rows y0 <= y < y1 of the outputs, each v * v long (control and colour
// may be empty: not built). Writes only those rows.
// With plan.rock, `rock_out` (optional) receives the band's R tiles.
void build_detail_band(const DetailPlan& plan, int y0, int y1, std::span<float> heights,
                       std::span<std::uint32_t> control, std::span<std::uint8_t> colour, RockBandOut* rock_out = nullptr);

// The whole field, control and colour, in `bands` bands in order (U66).
struct DetailBuffers {
    std::vector<float> heights;
    std::vector<std::uint32_t> control;
    std::vector<std::uint8_t> colour;
    RockTiles rock;  // V3D-13: R per vertex (empty without plan.rock)
};
[[nodiscard]] DetailBuffers build_detail_buffers(const DetailPlan& plan, int bands, bool with_maps);
// The plain build of the field alone (the check's path); with plan.rock the
// drawn field with its R tiles and relief.
[[nodiscard]] GroundField build_ground_field(const DetailPlan& plan);

// V3D-13 4.10.6 (r17; r15's litter of 4.10.3 folded in): the floor of the
// mountain stands, written into the fine control and colour (v x v,
// plan.v) once the trees are placed: the wide and near sums (litter_sums
// with FLOOR_RADIUS_M and LIT_RADIUS_M), floor_cover_pm with plan.alpine's
// gate and the drawn heights' slope and hollow at the vertex, the kind from
// floor_richness and floor_mix, inserted by insert_floor; the colour is
// scaled by floor_colour_scale(after) / floor_colour_scale(before), own
// base the nearest coarse corner's. Nothing without plan.alpine.
struct LitterStats {
    std::uint64_t trees = 0;
    std::uint64_t vertices = 0;       // vertices with any floor drawn
    std::uint64_t mountain = 0;       // vertices with a mountain gate within a tree's wide reach
    std::uint64_t full = 0;           // vertices with cover at least 500
    std::array<std::uint64_t, 4> kinds{};  // of those, by floor_kind: thin moss, mossy gravel, moss and litter, litter
    std::uint64_t leaves = 0;         // of kinds 2 and 3, litter of leaves (the rest needles)
    int densest_x = -1;               // the vertex of the largest near sum with cover at least 500 and m at least 500 (diagnosis)
    int densest_y = -1;
    std::int32_t densest_sum = 0;
    int highest_x = -1;               // the highest vertex (t at most ALP_SPARSE_T, m at least 500) between trees (S 0) with cover at least 900
    int highest_y = -1;
    std::int32_t highest_t = -1;
};
LitterStats apply_mountain_litter(const DetailPlan& plan, std::span<const LitterTree> trees, std::span<const float> heights,
                                  std::span<std::uint32_t> control, std::span<std::uint8_t> colour);

// 9's rock_f for a slope g_f (mm over 2 s m) at spacing s.
[[nodiscard]] std::int64_t fine_rock(std::int64_t g_f, int s) noexcept;
// 9's control at one fine vertex given the H of its four neighbours.
[[nodiscard]] std::uint32_t fine_control(const DetailPlan& plan, int xf, int yf, std::int64_t h, std::int64_t hl,
                                         std::int64_t hr, std::int64_t hu, std::int64_t hd_) noexcept;
// 9's colour (RGBA) at one fine vertex.
[[nodiscard]] std::array<std::uint8_t, 4> fine_colour(const DetailPlan& plan, int xf, int yf) noexcept;
// The warp of 9 at a fine vertex, 1/16 m.
[[nodiscard]] std::array<std::int32_t, 2> fine_warp(const DetailPlan& plan, int xf, int yf) noexcept;

// --- Stats (14) -------------------------------------------------------------------------

struct DetailTypeStats {
    int type = 0;
    std::uint64_t vertices = 0;
    double rms = 0.0;      // m, median of the 64 m window standard deviations
    double steep_pm = 0.0;  // per mille of vertices with rock_f > 0
    double steep_base_pm = 0.0;  // the same on the upsampled 16 m ground alone
    std::uint64_t windows = 0;
};
[[nodiscard]] std::vector<DetailTypeStats> detail_stats(const DetailPlan& plan, const GroundField& field,
                                                        const GroundCells& cells);
// "<type> rms <m> m, steep <pm>; ..." of 13.3.
[[nodiscard]] std::string detail_stats_text(std::span<const DetailTypeStats> stats);

// FNV-1a 64 of a buffer's bytes (U57, T50, T52).
[[nodiscard]] std::uint64_t fnv1a64(const void* data, std::size_t bytes) noexcept;

}  // namespace unmapped::terrain
