#pragma once

// Water of the 3D terrain preview (spec V3D-12, part 1: the core).
//
// ---------------------------------------------------------------------------
// HAND-OVER NOTE FOR PART 2 (V3D-12 part 1, 2026-12-02)
//
// What exists (plain C++, no Godot types, in unmapped_terrain_core; tests in
// gdext/tests/water_test.cpp, U153 to U168 = the spec's U146 to U161 in order):
//   * Tables of 3.3 (river_depth_mm, river_speed_mms, hydraulic_width_mm,
//     node_width_mm), river_threshold (T, W81), trace_rivers (3.3, 3.4: U,
//     widths, pieces, kinds, stained, opacity ends), lake grouping and levels
//     (3.2: build_lakes), the levels of 3.5 (compute_levels; the scene runs
//     the per-node measure in parallel through measure_node_level), carving
//     (3.6: carve_mm, WaterModel::carve), the piece index, the level grid and
//     water_level (3.7), the nearest-piece query, the inland surface as plain
//     vertex data per 512 m tile (inland_tile, 3.7 meshes incl. CUSTOM0 and
//     COLOR.a), ribbons as plain vertex data per tile and width band
//     (ribbon_tile, 3.8 rules 1 to 6), the vegetation filter (4.3:
//     WaterFilter), the bed paint and wet band (4.1, 4.2: bed_paint,
//     wet_band_m, applied in detail.cpp's bands), the camera floors (7),
//     water_alpha and the colour table (5.2), the normal texture (5.3),
//     --at-water places (8.2), option parsing, refusals and the status and
//     HUD texts (8.1, 8.3).
//   * Scene side already wired (terrain_preview_water.cpp, terrain_preview.cpp):
//     the options of 8.1 are parsed (all of them; --water-time, --water-fade
//     and --water-glint are only stored for part 2), --look-v3d11 water
//     restores V3D-11's water, --at-water picks the start, the world's water
//     model is built in open_world (build_water_model) before the detail
//     bands, the bands carve and paint, trees and cover are filtered, the
//     camera floors read water_level, markers stand on max(field, level), and
//     the status line of 8.3 is printed. An INTERIM inland surface is drawn
//     (lakes and channels, LOD 0 only, StandardMaterial alpha 0.8, no
//     ribbons), node "InlandWater" under the preview: part 2 replaces it
//     with the shader of 5.1 and the LOD 1 meshes and adds the ribbon nodes
//     (ribbon_tile gives the vertex data). The sea plane is unchanged (part 2
//     gives it the shader).
// Entry points the scene needs: build_water_model (once per world, after the
//   DetailPlan exists), WaterModel::water_level / nearest / level_at_vertex,
//   inland_tile, ribbon_tile, ribbon_band_range, WaterFilter, camera floors,
//   water_status_text, water_hud_text, at_water_place, water_alpha and
//   friends, water_normal_texture.
// Not built in part 1: the shader and its look (5), key O, HUD wiring of
//   water_hud_text, bench line and paths (6.4, 8.3), terrain checks (9.2),
//   ribbon and LOD 1 nodes in the scene, the sea material.
// Deviations (each also in the stage report):
//   * River cells (water 1) admit tree and cover candidates when the new
//     water is on (the 4.3 filter then keeps them out of the water); before,
//     every river cell was empty of trees and cover. Lake and sea cells stay
//     excluded as before.
//   * Bank and ribbon bed colours: the colour map is mixed toward the
//     gravel colour by the overlay's blend (128/255 on banks), not replaced.
//   * The bank and ribbon overlay 13 replaces the vertex's overlay only when
//     its blend is larger (the control has one overlay slot; replacing a
//     rock overlay of blend 255 by a faint bed bared the base type on every
//     steep stream as a pale band).
//   * The texture of id 13 is still V3D-02's near-white "water" tile, so
//     beds read pale grey rather than 0x7A7264 gravel / 0x6B6250 silt; the
//     colour map carries the bed colours. Part 2 (look) should give id 13
//     a gravel/silt texture or a darker albedo_color.
//   * VR: vr_step reads one ground for foot and fly; it gets
//     max(ground_drawn, level - 1.4), so in VR fly mode the floor over deep
//     water is the wading support, not level + 0.3 (7).
//   * Markers: only Y and top are raised to the water level; the marker
//     meshes still sit on the field.
//   * Ribbon strips are emitted per piece with both end sections (the
//     shared node section has identical vertices in both strips); "P_4
//     emitted once" holds for the geometry, not the vertex count.
//   * The level grid is a dense int32 per vertex only inside 64 m tiles that
//     hold water (as 3.7), stored as a tile table plus pool.
//   * With --ground-detail off the level grid lives on the coarse field
//     (s = 16000, lakes only, no channels).
// r6 (headset feedback 4, 2026-12-04): ribbons are drawn at rl_surf (the
//   drawn surface, never rising, never under the ground; stream_surfaces)
//   with no dry rule; their soft edges run level to under a bank or thin out
//   (ribbon_across); the last section of a strip is its successor's first;
//   ribbons fade with the other water's cover, not the piece's opacity;
//   inland edge vertices keep their level and fade (inland_edge_alpha);
//   shallow inland water has an alpha floor of 0.30 (shader, water_alpha).
// ---------------------------------------------------------------------------
//
// Integer and keyed where spec 10 says so: positions and heights in mm, int64
// products, floor division written out. Floats only for what is drawn
// (ribbon heights on the float ground, shader constants, mesh positions).

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "terrain/terrain_data.hpp"

namespace unmapped::terrain {

// --- Tables (3.3) ------------------------------------------------------------------

inline constexpr std::array<int, 8> W_D8_DX = {1, 1, 0, -1, -1, -1, 0, 1};
inline constexpr std::array<int, 8> W_D8_DY = {0, 1, 1, 1, 0, -1, -1, -1};
inline constexpr std::int64_t HALF_ORTH_MM = 8000;
inline constexpr std::int64_t HALF_DIAG_MM = 11314;
inline constexpr std::int64_t TAPER_MM = 1500000;
inline constexpr std::int64_t TRICKLE_MM = 400;
inline constexpr std::int64_t WIDTH_MAX_MM = 64000;
inline constexpr std::int64_t FREEBOARD_MM = 300;
inline constexpr std::int64_t MEASURE_PAD_MM = 2000;
inline constexpr std::int64_t CARVE_FULL_MM = 2000;  // tau 1024 up to hc + this
inline constexpr std::int64_t CARVE_REACH_MM = 8000; // tau 0 from hc + this
inline constexpr std::int64_t BANK_MM = 2000;        // bank paint and wet band beyond hc

// r4 (headset feedback 2, finding 3): carving removes at most CUT_MAX_MM of
// ground above the water's level (and the water's own depth below it); the
// allowance falls 1:1 to nothing past the cut's full width, so a carved face
// is never more than 1:1 steeper than the ground it was cut from. A river's
// bed (r <= hc) is still cut to its full profile, so a deeper cut is a short
// steep run at the bed's edge; a ribbon's section whose ground stays above
// its level is not drawn (WaterModel::dry_sections).
inline constexpr std::int64_t CUT_MAX_MM = 2000;
// The allowance at a target t, water level S and a distance `beyond` (mm)
// past the full width: max(0, CUT_MAX + max(0, S - t) - max(0, beyond)).
[[nodiscard]] std::int64_t cut_allowance_mm(std::int64_t t, std::int64_t level, std::int64_t beyond) noexcept;

// D (mm) of class c >= 1: min(2500, 400 + 150 (c - 1)).
[[nodiscard]] std::int32_t river_depth_mm(int c) noexcept;
// v (mm/s) of class c >= 1: min(1200, 300 + 70 c).
[[nodiscard]] std::int32_t river_speed_mms(int c) noexcept;
// wA(A) = min(64000, isqrt(floor(4 000 000 A / T))) mm.
[[nodiscard]] std::int64_t hydraulic_width_mm(std::int64_t a, std::int64_t t) noexcept;
// w(node) = 400 + floor((wA - 400) min(U, 1.5e6) / 1.5e6) mm.
[[nodiscard]] std::int64_t node_width_mm(std::int64_t a, std::int64_t t, std::int64_t u) noexcept;
// 2 s: the narrowest channel at fine spacing s (mm).
[[nodiscard]] constexpr std::int64_t channel_min_width_mm(std::int64_t s_mm) noexcept { return 2 * s_mm; }

// --- Inputs (3.1) --------------------------------------------------------------------

// The layers read; a span is empty when its layer is absent (all n * n).
struct WaterInputs {
    int n = 0;
    std::span<const std::uint8_t> water;        // 0 dry, 1 river, 2 lake, 3 ocean
    std::span<const std::uint16_t> water_depth; // dm
    std::span<const std::uint8_t> flow_dir;     // D8, 8 on ocean
    std::span<const std::uint32_t> flow_accum;  // cells
    std::span<const std::uint8_t> river;        // class 1 to 15
    std::span<const std::uint32_t> lake;        // lake id
    std::span<const std::int16_t> elevation;    // dm
    std::span<const std::uint8_t> ground_type;  // GroundCells::type, empty: none stained
    std::optional<std::int64_t> wind_toward;    // D8 code of the climate row
};

// W81: the smallest flow_accum over cells of river class 1 (else over every
// river cell); nullopt without river cells or the layers.
[[nodiscard]] std::optional<std::int64_t> river_threshold(const WaterInputs& in);

// --- Lakes (3.2) ---------------------------------------------------------------------

struct Lake {
    std::uint32_t id = 0;      // the lake layer's id, or 1 + the group's order
    std::int64_t level_mm = 0; // L = 100 (e + d)
    std::uint32_t cells = 0;
    bool stained = false;      // 5.2: more than half the distinct 8-adjacent land cells marsh or fen
};
struct Lakes {
    std::vector<Lake> lakes;          // by id ascending
    std::vector<std::int32_t> of_cell; // index into lakes per cell, -1 none
};
[[nodiscard]] Lakes build_lakes(const WaterInputs& in);

// --- Tracing (3.3, 3.4) --------------------------------------------------------------

struct PointMm {
    std::int64_t x = 0;
    std::int64_t z = 0;
    friend bool operator==(const PointMm&, const PointMm&) = default;
};
// Cell (x, y)'s centre: (16000 (x - n/2), 16000 (y - n/2)).
[[nodiscard]] PointMm cell_centre_mm(int n, int x, int y) noexcept;

enum class PieceKind : std::uint8_t { ribbon = 0, channel = 1, entry = 2 };
enum class InKind : std::uint8_t { source = 0, river = 1, lake = 2 };

struct Piece {
    std::uint32_t cell = 0;   // k
    std::int32_t from = -1;   // in-node cell u, -1 for a source
    InKind in = InKind::source;
    std::int32_t down = -1;   // d (may be off the map: -1)
    std::array<PointMm, 5> p{};
    std::uint8_t cls = 0;
    std::int32_t depth_mm = 0;  // D
    std::int64_t w_in = 0;      // w(I) mm
    std::int64_t w_out = 0;     // w(O) mm
    PieceKind kind = PieceKind::ribbon;
    bool stained = false;
    std::uint8_t ground = 0;  // r13: GroundType of cell k (0: none known)
    bool fade_in = false;   // from a lake: opacity 0 at P0, 1 from P2
    bool fade_out = false;  // into the sea or a lake: 1 to P2, 0 at P4
    std::int64_t s_in = 0;  // levels (mm), channel and entry pieces only
    std::int64_t s_out = 0;
    [[nodiscard]] bool is_channel() const noexcept { return kind != PieceKind::ribbon; }
};

struct RiverNet {
    int n = 0;
    std::int64_t s_mm = 4000;
    std::int64_t threshold = 0;          // T
    std::vector<Piece> pieces;           // in (k, u) order
    std::vector<std::int64_t> u_out;     // U(O_k) per cell, -1 off the net
    std::vector<std::uint32_t> first;    // per cell: first piece, then one past the end (n*n + 1)
    std::vector<std::uint8_t> has_channel; // per cell
    std::vector<std::int64_t> s_out;     // S(O_k) per cell with a channel piece
    std::vector<std::uint32_t> order;    // traced river cells by (flow_accum, index): 3.5's order
    std::vector<std::int32_t> down;      // d per cell, -1 off the net
    std::vector<std::uint8_t> down_water; // the water code of d per cell
    std::uint8_t class_min = 0;
    std::uint8_t class_max = 0;
    [[nodiscard]] std::size_t channel_count() const noexcept;
    [[nodiscard]] std::size_t ribbon_count() const noexcept;
};

// 3.3 and 3.4 for fine spacing s_mm. Empty when the river, flow_dir,
// flow_accum or water layer is absent or there is no river cell.
[[nodiscard]] RiverNet trace_rivers(const WaterInputs& in, const Lakes& lakes, std::int64_t s_mm);

// Along a piece: the nearest segment j, a and b of 3.5 (a clamped to
// [0, b]), the squared distance and the fraction numerator q = j b + a over
// 4 b.
struct PieceHit {
    int j = 0;
    std::int64_t a = 0;
    std::int64_t b = 1;
    std::int64_t r2 = 0;
    std::int64_t r = 0;
};
[[nodiscard]] PieceHit piece_hit(const Piece& p, PointMm v) noexcept;
// x0 + floor((x1 - x0) (j b + a) / (4 b)).
[[nodiscard]] std::int64_t along(std::int64_t x0, std::int64_t x1, const PieceHit& h) noexcept;
[[nodiscard]] std::int64_t width_at(const Piece& p, const PieceHit& h) noexcept;
[[nodiscard]] std::int64_t level_at(const Piece& p, const PieceHit& h) noexcept;
// Opacity of 3.4 step 4 at a hit, 0 to 1.
[[nodiscard]] float piece_opacity(const Piece& p, const PieceHit& h) noexcept;

// --- Levels (3.5) -------------------------------------------------------------------

// The uncarved world field at fine vertex (xf, yf), mm (detail.hpp's field_mm).
using FieldMm = std::function<std::int64_t(int xf, int yf)>;
struct FieldGrid {
    int v = 0;               // vertices per side
    std::int64_t s_mm = 4000;
    std::int64_t origin_mm = 0; // X and Z of vertex 0: -8000 n
};
// S_meas(P) of 3.5: min of the field over vertices within hc + 2000 mm of P, - 300.
[[nodiscard]] std::int64_t measure_node_level(const FieldGrid& grid, const FieldMm& field, PointMm p, std::int64_t hc);

// The nodes whose S_meas pass 1 reads, in a fixed order; the scene may
// measure them in parallel (each a pure function) and hand the results to
// compute_levels.
// r20 (V3D-13 stream round, Paul's gully on seed 42 at 2048): a stream on
// the drawn valley's low line. The pieces run through the 16 m cells'
// centres, while the drawn ground (a field of s = 2 to 4 m) puts a valley's
// low line anywhere in the cell: a stream ran on a gully's side wall, a
// metre over its floor, 4 m off it. The centre C of a cell whose pieces are
// all ribbons (and whose cell below has no channel, so a channel's level
// nodes stay where they are measured) moves across its flow (from the main
// in-node's cell to the cell below) to the lowest point of the uncarved
// field within VALLEY_SEEK_MM, when that low lies at least VALLEY_RISE_MM
// inside the search with a wall past it (the ground beyond it rises at least
// VALLEY_WALL_MM: a valley, not a side slope or a wobble on a slope crossed
// at a slant) and at least VALLEY_GAIN_MM under the centre's ground; a cost of
// VALLEY_COST_PER_M a metre off the line prefers the nearer of equal lows.
// Every piece's I, C and O (and so P0 to P4) are made from the moved
// centres, so the pieces still join.
inline constexpr std::int64_t VALLEY_SEEK_MM = 6000;
inline constexpr std::int64_t VALLEY_STEP_MM = 250;
inline constexpr std::int64_t VALLEY_RISE_MM = 1000;
inline constexpr std::int64_t VALLEY_GAIN_MM = 100;
inline constexpr float VALLEY_COST_PER_M = 10.0f;  // field mm per metre off the line
inline constexpr std::int64_t VALLEY_WALL_MM = 250;  // the ground past the low rises at least this over it
// The offset (mm, along the left normal (t.z, -t.x) of the unit flow t) of
// the valley's low from c; 0 when there is none to move to.
[[nodiscard]] std::int64_t valley_low_offset_mm(const FieldGrid& grid, const std::function<std::int64_t(int, int)>& field, PointMm c,
                                                std::array<float, 2> t);
// The terrain check's and the status line's measure (T176): of the ribbon
// sections (rl_section_points, not under other water), those where the
// drawn ground across the flow (VALLEY_SEEK_MM each way) has a valley low
// (VALLEY_RISE_MM inside the search, the ground past it rising at least
// STREAM_LOW_TOL_M) outside the strip's half width with
// the centre's drawn ground more than STREAM_LOW_TOL_M over it.
inline constexpr float STREAM_LOW_TOL_M = 0.25f;
// What the move leaves (the curve between two centres, a cell beside a
// channel, a low the move could not reach): where a ribbon section's
// centre stands more than VALLEY_FLOOR_TOL_MM over its valley's low (found
// as above on the uncarved field across the section's own direction), the
// carve lowers every vertex of a triangle the strip crosses (r <= hw + s)
// to the low less RIBBON_CUT_BED_MM, at most VALLEY_FLOOR_MAX_MM, with
// r5's sides (the removal falling 1:CUT_SIDE_RUN past hw + s). The levels
// are measured on that ground, so they still never rise.
inline constexpr std::int64_t VALLEY_FLOOR_TOL_MM = 100;
inline constexpr std::int64_t VALLEY_FLOOR_MAX_MM = 2000;
// Moves the centres and rebuilds the pieces' points; returns the cells moved.
std::int64_t valley_centres(RiverNet& net, const WaterInputs& in, const FieldGrid& grid, const std::function<std::int64_t(int, int)>& field);

struct LevelNode {
    PointMm p;
    std::int64_t hc = 0;
};
[[nodiscard]] std::vector<LevelNode> level_nodes(const RiverNet& net);
// Passes 1 and 2 with the measured values of level_nodes (same order); fills
// net.s_out and every channel piece's s_in and s_out.
void compute_levels(RiverNet& net, const Lakes& lakes, std::span<const std::int64_t> measured);
// Both in one, serially (the tests' path).
void compute_levels(RiverNet& net, const Lakes& lakes, const FieldGrid& grid, const FieldMm& field);

// --- Carving (3.6) -----------------------------------------------------------------

// new_p of one channel piece at a vertex v of uncarved height up_mm.
[[nodiscard]] std::int64_t carve_piece_mm(const Piece& p, PointMm v, std::int64_t up_mm) noexcept;

// --- Stream levels and pools (r3: headset feedback 1, C) ---------------------------------

inline constexpr std::int64_t POOL_MIN_DEPTH_MM = 150;  // a hollow deeper than this is a pool
// r5 (headset feedback 3, finding 1): a pool is kept only when its flood is
// deeper than this; a shallower hollow is drained through a cut, so a
// stream on a slope is one strip rather than a chain of small pools.
inline constexpr std::int64_t POOL_KEEP_MM = 400;
// r5 (finding 4): a ribbon's cut has a flat floor to hw + s and sides of
// 1:CUT_SIDE_RUN past it (a V notch with 1:1 sides before).
inline constexpr std::int64_t CUT_SIDE_RUN = 2;
inline constexpr std::int64_t POOL_CAP_MM = 96000;      // a pool's box at most this across (r4: 40 m before)
inline constexpr std::int64_t RIBBON_CUT_BED_MM = 50;   // a cut lays the ground this far under the level
inline constexpr std::int64_t RIBBON_CUT_FALL_MM = 2000;
// r14 (headset feedback 10, item 1): a canyon's floor reaches at least this
// far past the stream's half width (and 1.5 s); its cut ends this far past
// the floor.
inline constexpr std::int64_t CANYON_FLOOR_MM = 600;
inline constexpr std::int64_t CANYON_REACH_MM = 9000;
inline constexpr float CANYON_TAPER_M = 12.0f;  // r19: the floor narrows to its stream over this at each end of a canyon
inline constexpr std::int64_t POOL_DRAIN_TOL_MM = 50;
inline constexpr std::int64_t POOL_OVER_STREAM_MM = 20;  // r19: a drained pool stands this far over the stream through it  // r19: a stream this far under a pool, in a carved bed, drains it
// r15 (headset feedback 11, item 1): a section hangs when its surface stands
// more than its depth, its sink and this over its drawn ground.
inline constexpr float DROP_HANG_M = 0.10f;
// The level never rises downstream: L_i = max(g_i, L_{i+1}), the last
// max(g_last, after). g the ground at the sections, downstream order.
[[nodiscard]] std::vector<std::int64_t> never_rising(std::span<const std::int64_t> g, std::optional<std::int64_t> after);
// The hollows of a path: runs [a, b) of sections with L - g > 0 whose
// deepest point is more than min_depth under L (L is constant over a run).
struct Hollow {
    std::size_t a = 0;
    std::size_t b = 0;
    std::size_t deepest = 0;
    std::int64_t level = 0;
    std::int64_t depth = 0;
};
[[nodiscard]] std::vector<Hollow> find_hollows(std::span<const std::int64_t> g, std::span<const std::int64_t> L, std::int64_t min_depth);
// The flood of a pool (a priority flood from (sx, sy)): the region grows by
// its lowest neighbour; its level W is the highest height taken so far, and
// the pool spills when the next vertex is lower than W (the saddle), or
// when W reaches max_level (the spill on the stream's own path). The pool
// is the vertices under W, ascending. Refused as capped when the region's
// box grows past cap vertices across (then level and vertices are the
// basin under the level reached before: a pool whose outlet is cut down to
// it), as blocked at a vertex `blocked` names (other water, the sea) or the
// map's edge.
using HeightAt = std::function<std::int64_t(int, int)>;
using BlockedAt = std::function<bool(int, int)>;
struct Flood {
    enum class Kind : std::uint8_t { pool, capped, blocked } kind = Kind::capped;
    std::int64_t level = 0;
    std::int64_t bottom = 0;
    std::vector<std::uint32_t> vertices;
};
[[nodiscard]] Flood flood_pool(int v, const HeightAt& h, const BlockedAt& blocked, int sx, int sy, std::int64_t max_level, int cap);
// The levels of a path through its hollows: going downstream, from the
// first section of a hollow the level is D, the pool's level (seed[i] set,
// a pool or a dip whose 2D spill is lower than the path's own) or, past
// the cap (cap[i] = 1), the least ground so far; it stays D until the
// ground falls to D or below, never above L and never rising. carry_in is D
// from upstream. Fills level and cut (1 where the ground is above the
// level: the ground is cut down there) and returns D at the end while
// still draining.
inline constexpr std::int64_t NO_SEED = INT64_MAX;
[[nodiscard]] std::optional<std::int64_t> drain_path(std::span<const std::int64_t> g, std::span<const std::int64_t> L,
                                                     std::span<const std::uint8_t> cap, std::span<const std::int64_t> seed,
                                                     std::optional<std::int64_t> carry_in, std::vector<std::int64_t>& level,
                                                     std::vector<std::uint8_t>& cut);

// r19 (V3D-13 water round): pools on the drawn ground. A pool's level was
// found by its flood on the ground before the canyons, sunk beds and cuts
// were carved; on the drawn (carved) ground each pool (8-connected vertices
// of one level that are drawn as the pool) stands no higher than what its
// water would spill into: at every vertex of the pool whose drawn ground
// lies under the level and that is not an outlet, each neighbour outside
// the pool limits the level to the larger of its drawn ground and any other
// water there (another pool, `other`, a stream at or over the level); where
// a stream whose bed reaches that neighbour runs lower (`stream`: the pool's
// outflow, its bed cut through the ring) the vertex becomes an outlet (r5:
// the pool fades out toward it) and the level stays; a stream held lower
// through it in a
// carved bed (`drain`, more than POOL_DRAIN_TOL_MM under) drains it to that
// stream. A neighbour whose drawn ground stands at or above the rim joins
// the pool's ring at the new level (the shore lies where the level meets
// the ground); a pool left with less than POOL_MIN_DEPTH_MM of water over
// its ground is removed. `pool` is ascending by vertex (y * v + x) and so
// is the result.
struct PoolPoint {
    std::uint32_t vertex = 0;
    std::int32_t level = 0;  // world mm
    bool outlet = false;     // r5: a ring vertex whose ground lies under the level (the water leaves there)
};
struct PoolGround {
    std::function<std::int64_t(int, int)> drawn;                  // drawn (carved) ground, world mm
    std::function<std::optional<std::int64_t>(int, int)> other;   // standing or channel water at a vertex (channel, lake), world mm
    std::function<std::optional<std::int64_t>(int, int)> stream;  // a ribbon whose bed reaches the vertex: its surface there, world mm
    std::function<std::optional<std::int64_t>(int, int)> drain;   // a stream held in a carved bed at a vertex, world mm
    std::function<bool(int, int)> excluded;                       // a vertex not drawn as a pool (a lake's, a channel's)
};
struct PoolRelevel {
    std::int64_t rimmed = 0;   // pools lowered
    std::int64_t dried = 0;    // pools removed
    std::int64_t shore = 0;    // shore vertices added
    std::int64_t drop_mm = 0;  // the largest lowering
    std::int64_t by_drain = 0;  // of the pools lowered, by a stream held lower through them
    std::int64_t outlets = 0;   // ring vertices made outlets toward a stream that leaves lower
    std::array<std::int64_t, 4> drops{};  // lowered by under 0.10 m, 0.30 m, 1 m, more
};
PoolRelevel pools_on_ground(std::vector<PoolPoint>& pool, int v, const PoolGround& g);

// --- The model (3.7) ----------------------------------------------------------------

struct NearPiece {
    std::int32_t piece = -1;
    PieceHit hit;
    std::int64_t half = 0;  // hc or hw at the hit (mm)
};

struct LevelTiles {
    int tiles = 0;                    // per side
    int per = 16;                     // vertices per tile side
    std::vector<std::int32_t> slot;   // tile -> pool offset / (per*per), -1 none
    std::vector<std::int32_t> pool;   // mm, NO_LEVEL where none
    std::vector<std::uint8_t> flag;   // parallel to pool: bit 0 a pool of r3 C (still water), bit 1 its outlet (r5: drawn at the level, alpha 0)
};
inline constexpr std::int32_t NO_LEVEL = INT32_MIN;
inline constexpr std::int32_t LEVEL_TILE_M = 64;

struct WaterModel {
    int n = 0;
    FieldGrid grid;
    Relief relief;
    Lakes lakes;
    RiverNet net;
    bool carve = false;  // channels carved (ground detail on)
    // Piece index per coarse cell: every piece whose polyline comes within
    // w/2 + 8000 mm of the cell's square (CSR).
    std::vector<std::uint32_t> index_first;
    std::vector<std::uint32_t> index_ids;
    LevelTiles levels;
    std::uint32_t wind = 7;
    bool wind_assumed = true;
    // r3 (headset feedback 1). C: the surface level (world mm) of every ribbon
    // and entry piece at each of its LOD 0 sections (ribbon_sections order),
    // never rising downstream; rl_u the section's place along the piece (j +
    // a / b); rl_cut 1 where the drawn ground is cut under the ribbon (a
    // hollow past the pool cap). Empty for channel pieces.
    std::vector<std::uint32_t> rl_first;  // pieces + 1
    std::vector<std::int32_t> rl_level;
    std::vector<float> rl_u;
    std::vector<std::uint8_t> rl_cut;
    std::vector<std::uint8_t> piece_cut;  // per piece: any rl_cut
    // r6 (headset feedback 4, B and D): the drawn surface at each rl section's
    // centre (drawn m): max(level, drawn ground after every cut) + the
    // stream's depth, then never rising downstream along the net (a running
    // maximum from the mouth up, into the successor; a tributary into its
    // main strip at P_2). So the strip is never under the ground (no dry
    // gap) and never rises. Empty without levels.
    std::vector<float> rl_surf;
    // r6 (rapids and rocks, 6.1): the white share q at each rl section
    // (smoothed, with the decay below a rapid); rl_cut is 1 where the ground
    // stands above the never-rising level (the cut of r3 C, kept for a
    // draped section so the stream still never rises) and 2 where r5 A cuts a
    // bed under a level section (never where q >= 0.5).
    std::vector<float> rl_white;
    // r10 (headset feedback 6, items 2 and 3): the sink weight of each rl
    // section (0 to 1; 1 - drape_weight(q) where a slow stream 1 m or wider
    // lies sunk in a carved bed, rl_cut 3; 0 elsewhere), and q carried
    // upstream (the larger of q and the next section's less
    // SHEET_UP_DECAY_PER_M a metre), so the white sheet runs on under a
    // pool's surface above its outlet as it does below an inflow.
    std::vector<float> rl_sink;
    std::vector<std::int32_t> rl_sink_mm;  // r10: how far (world mm) the surface lies under the level
    std::vector<float> rl_white_up;
    // r6: a channel's q at its in-node and out-node (index by piece; 0 for ribbons).
    std::vector<float> piece_white_in;
    std::vector<float> piece_white_out;
    std::vector<float> piece_stain_in;   // r22 (water): the stained share at P_0 and P_4 (smoothed along the net)
    std::vector<float> piece_stain_out;
    std::int64_t stain_switches = 0;  // r22 (water): channel joints where the stained flag changes (each a straight colour line before r22 (water))
    float stain_joint_step = 0.0f;    // r22 (water): the largest step of the stained share at a joint (0: continuous)
    // r6.4: per coarse cell, 1 where the ground is rock, scree or alpine.
    std::vector<std::uint8_t> rocky;
    std::uint64_t seed = 0;
    bool white_sheet = true;  // r9: LOD 0 draws white strips 1 m or wider as the sheet (white_sheet_tile)
    bool bed_r21 = true;      // r21: wide strips in a carved bed (WaterBuild::bed_r21)
    std::int64_t wide_beds = 0;        // r21: rl sections with q >= 0.5 sunk in a wide bed
    std::int64_t wide_beds_shallow = 0;  // r21: of those, with a weight under 1 (a steep fall)
    std::int64_t drape_sections = 0;  // rl sections with q >= 0.5
    std::int64_t drape_cut = 0;       // of those, cut because the ground rose along the path
    std::int64_t pools = 0;               // pools drawn
    std::int64_t pool_vertices = 0;
    std::int64_t hollows_cut = 0;         // hollows past the cap or at other water: cut instead
    std::int64_t hollows_capped_pool = 0; // of those cut, how many keep a pool under the cap
    std::int64_t hollows_shallow = 0;     // hollows whose 2D spill leaves no pool deeper than POOL_MIN_DEPTH_MM
    std::int64_t cut_depth_max_mm = 0;
    std::optional<PointMm> deepest_pool;  // the centre of the deepest pool's hollow
    std::int64_t deepest_pool_mm = 0;
    std::int64_t deepest_flood_mm = 0;    // r20: the deepest flood before carving (deepest_pool_mm is the deepest pool as drawn)
    std::int64_t valley_moved = 0;        // r20: cells whose centre moved to the valley's low line
    // D: per cell, the distance along the net from O_k to the river's mouth
    // into the sea (mm); -1 none.
    std::vector<std::int64_t> to_mouth_mm;
    // r4 (finding 1): the flow coordinate s (m) at each piece's P_0 and the
    // length (m, along the slope) of its four segments; s runs on unbroken
    // from a piece into its successor (it is negative, 0 at the net's end).
    std::vector<float> piece_s0;
    std::vector<std::array<float, 4>> piece_seg;
    // r4: dry sections of ribbons (a cut that would pass CUT_MAX_MM).
    std::int64_t dry_sections = 0;
    std::int64_t sink_carried = 0;  // r11: sections lowered to a sunk surface upstream (never rising)
    std::int64_t surf_capped = 0;   // r13: slow sections where the never-rising surface stopped at the banks
    std::int64_t surf_lowered = 0;  // r13: clear sections lowered from over their banks to them
    // r13: 1 at an rl section where the never-rising surface stopped at the
    // banks (the drawn centre may rise from it to the next: a sill).
    std::vector<std::uint8_t> rl_capped;
    // r14 (headset feedback 10, item 1): water never flows uphill. After the
    // never-rising surface of r6 (with r13's cap at the banks), a second pass
    // from the sources down holds every section at or under the surface above
    // it (a running minimum, into the successor). Where the ground then
    // stands over that surface less the stream's depth, a small canyon is cut
    // (rl_canyon_mm: the floor's height in world mm at the section,
    // NO_LEVEL none): floor to the half width + max(CANYON_FLOOR_MM, 1.5 s), walls 1:1 as
    // drawn, the allowance falling 1:1 (drawn) to nothing at CANYON_REACH_MM
    // past the floor. A drawn pool standing over the stream that comes into
    // it is lowered to that stream (rl_pool: 1 at a section in a drawn pool's
    // hollow).
    std::vector<std::int32_t> rl_canyon_mm;
    // r20: the valley floor under a ribbon off its drawn valley's low line
    // (valley_floors): per piece (vf_first, np + 1) its sections' u and the
    // floor (world mm, NO_LEVEL none) the carve lowers the strip's ground to.
    std::vector<std::uint32_t> vf_first;
    std::vector<float> vf_u;
    std::vector<std::int32_t> vf_mm;
    std::int64_t floor_sections = 0;       // r20: sections with a valley floor
    std::int64_t floor_capped = 0;         // r20: of those, held at VALLEY_FLOOR_MAX_MM
    [[nodiscard]] std::int32_t valley_floor_mm(std::uint32_t piece, const PieceHit& h) const noexcept;
    // r14 (item 3): the muddy share of each rl section: 1 where a stained or
    // muddy ribbon lies sunk (its sink weight), smoothed along the stream
    // both ways over MUD_SMOOTH_M (into the successor and back), so the
    // colour of muddy and clear water blends over tens of metres.
    std::vector<float> rl_mud;
    // r14 (item 2): where white water (q >= DRAPE_FULL_Q) meets clear water
    // (a drawn pool, a channel or a lake at the next section, or a pool's
    // outlet above it): the point, its q and the stream's half width (m),
    // at least JOINT_MERGE_M apart; joint_index lists them per coarse cell.
    struct WhiteJoint {
        float x = 0.0f;
        float z = 0.0f;
        float q = 0.0f;
        float half = 0.0f;
    };
    std::vector<WhiteJoint> white_joints;
    std::vector<std::uint32_t> joint_first;  // per coarse cell (n * n + 1)
    std::vector<std::uint32_t> joint_ids;
    // r14: the foam a joint spreads over the clear water round it at (X, Z):
    // its q falling to 0 at JOINT_FOAM_M past the stream's half width.
    [[nodiscard]] float joint_foam(float X, float Z) const noexcept;
    std::vector<std::uint8_t> rl_pool;
    std::vector<std::uint8_t> piece_canyon;  // per piece: 1 when any section has a canyon
    std::int64_t surf_held = 0;            // r14: sections lowered to the surface above them
    std::int64_t canyon_sections = 0;      // r14: sections with a canyon
    std::int64_t canyon_runs = 0;          // r14: canyons (runs of consecutive sections)
    std::int64_t canyon_depth_max_mm = 0;  // r14: the deepest (world mm, centre ground over the floor)
    std::optional<PointMm> canyon_deepest;
    std::int64_t pools_lowered = 0;  // r14: perched pools lowered to the stream coming in
    std::int64_t pools_dropped = 0;  // r14: of those, left with no water over their ground
    std::vector<std::uint8_t> piece_into_higher;  // r14: per piece, 1 when its run is not held (it ends in higher water)
    std::vector<std::array<float, 3>> canyon_spots;  // engineer's aid: x, z, depth (world m) at each canyon run's deepest section
    std::int64_t surf_dropped = 0;  // r15 (headset feedback 11, item 1): sections lowered toward the receiver at a join
    std::int64_t drops = 0;         // r15: tributaries so lowered
    std::vector<std::array<float, 2>> drop_spots;  // r15, engineer's aid: each dropped tributary's join (x, z m)
    std::int64_t surf_settled = 0;
    std::int64_t settle_canyons = 0;  // r15: of those, sections whose rim was cut (a canyon)  // r15 (T129): sections lowered by the last never-rising pass
    std::int64_t surf_backed = 0;  // r14 (round 10b): sections drowned by the channel, lake or sea a stream ends in
    std::int64_t rises_into_higher = 0;  // r14: rises left on a run into a channel, lake or sea above the stream coming in
    std::int64_t rises_kept = 0;     // r14: rises left (into an entry, a channel or a lake)
    // r14: the canyon floor (world mm) of a ribbon piece at h; NO_LEVEL none.
    [[nodiscard]] std::int32_t canyon_floor_mm(std::uint32_t piece, const PieceHit& h) const noexcept;
    // r19 (V3D-13 water round): the path distance (m) from each rl section
    // with a canyon to the nearest section of its run without one, along the
    // stream both ways (1e9 where none is known), and the floor's half width
    // there: hw + max(CANYON_FLOOR_MM, 1.5 s) narrowing to hw +
    // CANYON_FLOOR_MM over the last CANYON_TAPER_M of each end of the run,
    // so a canyon ends in a funnel, not a square cross wall.
    std::vector<float> rl_canyon_end_m;
    [[nodiscard]] std::int64_t canyon_half_mm(std::uint32_t piece, const PieceHit& h) const noexcept;
    // r19: pools on the drawn ground (pools_on_drawn_ground): pools lowered
    // to the rim, the stream or the other water they would spill into on the
    // carved ground, pools left dry, and shore vertices added to a pool
    // whose water reached past its ring.
    std::int64_t pools_rimmed = 0;
    std::int64_t pools_dried = 0;
    std::int64_t pool_shore_added = 0;
    std::int64_t pool_rim_drop_mm = 0;  // the largest lowering (world mm)
    PoolRelevel pool_relevel;  // r19: the whole tally
    // r19 (T140): the depth of water at the edge of a pool's drawn surface:
    // pool vertices (level grid) with a neighbour without their level, and
    // of those how many stand more than 0.10 m and 0.30 m over their drawn
    // ground (water ending in the air: a slab's edge), the deepest and where.
    struct PoolEdgeStats {
        std::int64_t edge = 0;
        std::int64_t over10 = 0;
        std::int64_t over30 = 0;
        std::int64_t pools_over30 = 0;
        float worst_m = 0.0f;
        float worst_x = 0.0f;
        float worst_z = 0.0f;
    };
    [[nodiscard]] PoolEdgeStats pool_edge_stats(const FieldMm& uncarved) const;
    // r19: the pools' outlet vertices (y * v + x, ascending): where a pool's
    // water leaves over falling ground (r5: not drawn; the pool fades out
    // over its last triangle there). pool_edge_stats does not count an edge
    // vertex beside one.
    std::vector<std::uint32_t> pool_outlets;
    // Engineer's aid (r21): the build's phases and their wall time (us).
    std::vector<std::pair<const char*, std::int64_t>> phase_us;

    [[nodiscard]] PointMm vertex_mm(int xf, int yf) const noexcept {
        return {grid.origin_mm + xf * grid.s_mm, grid.origin_mm + yf * grid.s_mm};
    }
    // The pieces listed at the coarse cell under (x, z) mm.
    [[nodiscard]] std::span<const std::uint32_t> pieces_near(PointMm v) const noexcept;
    // Nearest piece of the wanted kinds (channels: channel and entry).
    [[nodiscard]] NearPiece nearest(PointMm v, bool channels, bool ribbons) const noexcept;
    // 3.6: the carved height of a vertex of uncarved height up_mm.
    [[nodiscard]] std::int64_t carve_mm(PointMm v, std::int64_t up_mm) const noexcept;
    // 3.2: the lake index of a fine vertex (-1 none; lowest id when several).
    [[nodiscard]] std::int32_t lake_of_vertex(int xf, int yf) const noexcept;
    // W(v) in world mm, NO_LEVEL for none.
    [[nodiscard]] std::int32_t level_at_vertex(int xf, int yf) const noexcept;
    // True when W(v) is a pool's (r3 C).
    [[nodiscard]] bool pool_at_vertex(int xf, int yf) const noexcept;
    // r5: a pool's outlet vertex (the ground below the pool's level beside
    // its edge): drawn at the level with alpha 0, so the pool stays flat and
    // fades out where its water leaves.
    [[nodiscard]] bool pool_outlet_at_vertex(int xf, int yf) const noexcept;
    // r3 C: a ribbon or entry piece's surface level (world mm) at a point on it.
    [[nodiscard]] std::int64_t ribbon_level_mm(std::uint32_t piece, const PieceHit& h, bool* cut = nullptr) const noexcept;
    // r6: rl_surf at h (interpolated along u); nullopt where the piece has no levels.
    [[nodiscard]] std::optional<float> ribbon_surface_m(std::uint32_t piece, const PieceHit& h) const noexcept;
    // r6: q of a ribbon or entry piece at h (rl_white interpolated; 0 without levels).
    [[nodiscard]] float ribbon_white(std::uint32_t piece, const PieceHit& h) const noexcept;
    // r10: rl_sink and rl_white_up at h (interpolated; 0 without levels).
    [[nodiscard]] float ribbon_sink(std::uint32_t piece, const PieceHit& h) const noexcept;
    [[nodiscard]] float ribbon_sink_mm(std::uint32_t piece, const PieceHit& h) const noexcept;  // r10: surface under the level, world mm
    [[nodiscard]] float ribbon_white_up(std::uint32_t piece, const PieceHit& h) const noexcept;
    // r14 (headset feedback 10, item 3): the mud weight at h (rl_mud
    // interpolated; 0 without levels).
    [[nodiscard]] float ribbon_mud(std::uint32_t piece, const PieceHit& h) const noexcept;
    // r10: the sunk bed of a ribbon piece at h: its sink weight, the bed's
    // floor (world mm), the floor's half width and the run of its banks
    // (world mm across per mm up). sigma 0: none.
    struct SunkBed {
        float sigma = 0.0f;
        std::int64_t bed_mm = 0;
        std::int64_t surf_mm = 0;    // the water's surface (world mm)
        std::int64_t floor_mm = 0;   // the floor reaches this far from the centre line
        float run = 1.0f;
        // r21: the share of the carve made (1 - drape_weight(q) (1 - sigma)):
        // 1 for a slow stream and a white one at full weight; on a steep fall
        // each vertex is lowered by this share of its full cut, so the rock's
        // own relief stays in a shallow bed (no flat-floored trench).
        float scale = 1.0f;
    };
    [[nodiscard]] SunkBed sunk_bed(std::uint32_t piece, const PieceHit& h) const noexcept;
    // r6: q of a channel piece at h (in-node to out-node along the piece).
    [[nodiscard]] float channel_white(std::uint32_t piece, const PieceHit& h) const noexcept;
    [[nodiscard]] float channel_stain(std::uint32_t piece, const PieceHit& h) const noexcept;  // r22 (water)
    // r6.4: rock, scree or alpine ground under (X, Z) m.
    [[nodiscard]] bool rocky_at(float X, float Z) const noexcept;
    // 3.7's query on drawn metres: the plane of the LOD 0 triangle when its
    // three vertices have W (relief applied), else 0 when ground_drawn there
    // is below 0, else none.
    [[nodiscard]] std::optional<float> water_level(const GroundField& field, float X, float Z) const;
    // r5 (finding 2): the level as water_level, with how much of the inland
    // surface is drawn there (1, falling to 0 toward a pool's outlet). A
    // triangle that mixes a pool's level with any other level is not drawn
    // (r5, finding 4) and has no level.
    struct Cover {
        std::optional<float> level;
        float vis = 0.0f;
    };
    [[nodiscard]] Cover water_cover(const GroundField& field, float X, float Z) const;
};

// Builds lakes, the net, the levels (serially unless `measured` is given for
// level_nodes), the piece index and the level grid. s_mm the fine spacing
// (16000 with ground detail off: no channels, no ribbons).
struct WaterBuild {
    const WaterInputs* in = nullptr;
    FieldGrid grid;
    FieldMm field;                 // uncarved world field, mm
    Relief relief;
    bool detail = true;            // ground detail on
    const std::vector<std::int64_t>* measured = nullptr;
    std::uint64_t seed = 0;        // r6: the world seed (stones are keyed by it)
    bool shore_r19 = true;         // r19: pools on the drawn ground, canyon ends tapered (off: r18, an engineer's aid)
    bool valley_r20 = true;        // r20: streams on the drawn valley's low line (off: r19, an engineer's aid)
    bool bed_r21 = true;           // r21: wide strips in a carved bed whatever their q (off: r20, an engineer's aid)
};
[[nodiscard]] WaterModel build_water_model(const WaterBuild& b);
// The net with T and widths and kinds only (for level_nodes before the build).
[[nodiscard]] RiverNet water_net_only(const WaterInputs& in, const Lakes& lakes, std::int64_t s_mm, bool detail);

// --- Bed paint and wet band (4.1, 4.2) --------------------------------------------------

inline constexpr std::uint32_t SILT_RGB = 0x6B6250;
inline constexpr std::uint32_t SILT_STAINED_RGB = 0x4A3F2E;
inline constexpr std::uint32_t GRAVEL_RGB = 0x7A7264;
inline constexpr std::uint32_t GRAVEL_STAINED_RGB = 0x5A4C36;
inline constexpr std::uint32_t BED_ID = 13;
// Part 2: the bed texture (id 13) under this stage's water is the shore's
// sand at this linear mean, neutral grey; the colour map's bed colour does
// the rest (a mean of 1 bared the sand's bright grains as white flecks).
inline constexpr double BED_TEXTURE_MEAN = 0.55;

// What a fine vertex's ground becomes by the water: none (keep), base 13
// (channel bed), or overlay 13 at `blend` on the land ground; with the
// colour to mix toward.
struct BedPaint {
    enum class Kind : std::uint8_t { none, base, overlay } kind = Kind::none;
    std::uint32_t blend = 0;   // 0 to 255
    std::uint32_t rgb = 0;
};
// r13: with the vertex's carved height (world mm), a sunk stream's bank
// paint stops where the ground stands more than SINK_PAINT_OVER_MM over the
// water's surface (it spread as a pale scalloped rim wider than the water).
inline constexpr std::int64_t SINK_PAINT_OVER_MM = 100;
[[nodiscard]] BedPaint bed_paint(const WaterModel& m, PointMm v, std::optional<std::int64_t> h_carved = std::nullopt) noexcept;
// m of 4.2 (191 to 255) at a vertex of uncarved world height h_mm.
[[nodiscard]] std::uint32_t wet_band_m(const WaterModel& m, int xf, int yf, std::int64_t h_mm) noexcept;
// (byte m + 127) / 255.
[[nodiscard]] constexpr std::uint8_t wet_byte(std::uint32_t byte, std::uint32_t m) noexcept {
    return static_cast<std::uint8_t>((byte * m + 127) / 255);
}
// Applies bed and band to one vertex's control and colour (detail.cpp's bands).
void apply_water_ground(const WaterModel& m, int xf, int yf, std::int64_t h_uncarved_mm, std::uint32_t* control,
                        std::uint8_t* rgba) noexcept;

// 4.1: the coarse colours (RGBA, n * n) of lake cells become the silt bed.
void lake_bed_colours(const WaterInputs& in, const Lakes& lakes, std::span<std::uint8_t> rgba);

// --- Inland surface (3.7 meshes) ---------------------------------------------------------

inline constexpr int SURFACE_TILE_M = 512;
inline constexpr float INLAND_LOD1_FROM_M = 1200.0f;
// r6.4: a stone along water (the boulder model, scaled to d across and
// STONE_HEIGHT d high), its base (lowest point) at y.
// r9: scatter, the stones spread over rocky ground beside a stream, thinning out over SCATTER_M.
enum class StoneKind : std::uint8_t { bank = 0, stream = 1, pool = 2, spring = 3, scatter = 4 };
struct WaterStone {
    float x = 0.0f;
    float y = 0.0f;  // the base: never above the drawn ground under the stone (but by fill)
    float z = 0.0f;
    float d = 0.0f;  // across, m
    std::uint8_t shape = 0;
    float yaw = 0.0f;  // radians
    StoneKind kind = StoneKind::bank;
    float keep = 0.0f;  // keyed, 0 to 1: kept under the cap when below the cap's scale
    // The plane of its base follows the ground (slope dy/dx, dy/dz, at most
    // STONE_TILT_MAX): its base at (x + a, z + b) lies at y + gx a + gz b.
    float gx = 0.0f;
    float gz = 0.0f;
    // r11: how far a stone in the stream was raised with the white water's
    // fill of its V (its base then lies under the opaque white surface).
    float fill = 0.0f;
};
using SpringStone = WaterStone;

// r9 (headset feedback 5): one section of a strip's white part at LOD 0,
// for the white sheet (white_sheet_tile): the centre, the left normal, the
// half widths to each side and the soft edge beyond (m), q, the sheet's
// weight w (0 to 1), s along the net, the speed, the piece's anchor and
// base speed, the surface kind; brk: no segment from the section before.
struct WhiteSec {
    float x = 0.0f;
    float z = 0.0f;
    float lx = 0.0f;
    float lz = 0.0f;
    float hl = 0.0f;
    float hr = 0.0f;
    float extra = 0.0f;
    float q = 0.0f;
    float w = 0.0f;
    float s = 0.0f;
    float speed = 0.0f;
    float ax = 0.0f;
    float az = 0.0f;
    float base_speed = 0.0f;
    float kind = 4.0f;
    std::uint32_t piece = 0;
    bool brk = true;
    // r12 (headset feedback 8): the sheet's water level at this cross line
    // and how far it stands over the ground at each half width (m), set by
    // white_sheet_levels; lv -inf: no level (the sheet lies on its ground).
    float lv = -1.0e30f;
    float hgl = 0.0f;
    float hgr = 0.0f;
    // r15 (headset feedback 11, item 4): the surface of the other water this
    // cross line lies over (a lake, the sea, a pool), 1e30 none.
    float top = 1.0e30f;
    // r21: the sink weight of a white section in its carved bed and its sunk
    // surface (drawn m); the sheet's level moves to it by the weight.
    float sunk = 0.0f;
    float surf = 0.0f;
    bool clip = false;  // r21: the sheet is clipped at its soft edge
};

struct WaterMeshData {
    std::vector<float> positions;  // x, y, z
    std::vector<float> custom0;    // flow x, flow z, speed m/s, kind
    std::vector<float> alpha;      // COLOR.a
    std::vector<std::uint32_t> indices;
    // Ribbons only (part 2): UV = the piece's anchor P_2 (x, z m), UV2 =
    // (LOD 0 or 1, v(c) m/s); the shader picks each piece's LOD by the
    // anchor's distance to the head (3.8 rule 6 per piece, see the scene).
    std::vector<float> uv;
    std::vector<float> uv2;
    // Ribbons (r3 B): CUSTOM1, how far the vertex lies under Terrain3D's LOD
    // 1 to 4 surfaces (m, 0 when above); the shader lifts it by its LOD's.
    std::vector<float> custom1;
    // Ribbons: the first vertex of each section drawn, and the count across.
    std::vector<std::uint32_t> section_first;
    std::vector<std::uint8_t> section_count;
    std::vector<std::uint32_t> section_piece;  // r5: the piece of each section (checks)
    std::vector<float> section_u;              // r5: its place along the piece, j + a / b
    // r6: COLOR.r = the white share q per vertex (in-stream stones' foam
    // included), COLOR.g = 1 at a ribbon's soft edge vertices (the shader's
    // ragged edge); empty: 0. Per section: its q and whether it is draped.
    std::vector<float> white;
    std::vector<float> edge;
    std::vector<float> section_white;
    std::vector<float> section_drape;
    // r6.4: the stones along the pieces of a LOD 0 mesh (banks and in-stream).
    std::vector<WaterStone> stones;
    // r9: COLOR.b, the rim foam (1 along a white sheet's edges and round a
    // stone in it; V3D-14 r10: on a ribbon, the wake of its in-stream
    // stones, stone_wake); empty: 0. And the white sections a LOD 0 ribbon mesh
    // hands to the sheet (white_sheet_tile) instead of drawing them.
    std::vector<float> rim;
    std::vector<WhiteSec> white_secs;
    std::vector<float> fill;  // r11: the sheet's fill depth allowed at each vertex (m; empty for other meshes)
    // V3D-12 r22 (inland LOD 0 only, a measure): channel edge vertices drawn
    // with alpha 0 over open water (the level more than OPEN_EDGE_M over the
    // carved ground), which fade the surface out along the grid's lines; of
    // them inside the bed (r <= hc); the first one's place.
    std::int64_t open_edges = 0;
    std::int64_t open_edges_bed = 0;
    float open_edge_x = 0.0f;
    float open_edge_z = 0.0f;
    [[nodiscard]] std::size_t vertex_count() const noexcept { return alpha.size(); }
};
// Surface kinds of CUSTOM0.w.
// r13: muddy_ribbon, a ribbon over soft lowland ground (grassland, carr,
// marsh, fen, shore): clear while it runs, muddy where it lies sunk in its
// bed; a plain ribbon (heath, moor, forest floor, rock...) stays clear sunk.
enum class SurfaceKind : std::uint8_t { lake = 0, river = 1, stained_lake = 2, stained_river = 3, ribbon = 4, stained_ribbon = 5, muddy_ribbon = 6 };
// r13: the surface kind of a ribbon piece (stained, muddy or plain).
[[nodiscard]] SurfaceKind ribbon_surface_kind(const Piece& p) noexcept;
// The inland mesh of 512 m tile (tx, tz) (0-based from the map corner), LOD 0
// (every vertex) or 1 (every f-th). `field` is the drawn field (the sea test
// reads its uncarved heights through `uncarved`, world mm).
[[nodiscard]] WaterMeshData inland_tile(const WaterModel& m, const FieldMm& uncarved, int tx, int tz, int lod);
[[nodiscard]] int surface_tiles(const WaterModel& m) noexcept;

// r6 (headset feedback 4, A and B; r4 lowered such a vertex to its ground,
// which on a channel two or three vertices wide made a crown across the
// river and a sloping skirt at its edge): a vertex on the edge of the inland
// mesh (a neighbour of one with no surface) stays at its level; where its
// ground lies under that level its alpha is 0, so the surface ends either
// under a bank or by fading out, never with a visible side.
[[nodiscard]] float inland_edge_alpha(float level, float ground, bool edge) noexcept;
// r3 (A, D, E): one fine vertex of the inland surface. thickness is the
// level less the drawn ground there (m; the opacity's t from data, not the
// depth texture), sea the weight of the sea's look (D: 1 within
// MOUTH_CROSS_M of the mouth, falling to 0 MOUTH_BLEND_M further up), sea_w
// the sea's own weight at the vertex in the cross-fade (0 where the inland
// surface alone is drawn), alpha COLOR.a.
inline constexpr float MOUTH_CROSS_M = 24.0f;
inline constexpr float MOUTH_BLEND_M = 64.0f;
struct InlandVertex {
    bool drawn = false;
    bool pool = false;    // r5: still water of a pool: never lowered at an edge
    bool outlet = false;  // r5: a pool's outlet (alpha 0)
    float level = 0.0f;      // drawn metres
    float thickness = 0.0f;  // m
    float sea = 0.0f;
    float sea_w = 1.0f;
    float alpha = 1.0f;
    std::array<float, 4> custom0{};
    float white = 0.0f;  // r6: q (channels; pools and lakes from the stream that runs in)
    float past_bed = 0.0f;  // r22 (water): a channel vertex's r - hc (m)
    float stain = 0.0f;     // r22 (water): a channel vertex's stained share (UV2.y)
};
inline constexpr float OPEN_EDGE_M = 0.05f;  // r22 (water): water this deep or more is open water
// r22 (water) (3.7 amended): the inland mesh draws a channel's level out to
// hc + this (1.5 s, more than the diagonal step s * sqrt 2); the level grid
// keeps hc + s.
[[nodiscard]] constexpr std::int64_t channel_level_reach_mm(std::int64_t s_mm) noexcept { return s_mm + s_mm / 2; }
[[nodiscard]] InlandVertex inland_vertex(const WaterModel& m, const FieldMm& uncarved, int xf, int zf);
// r4 (finding 2): the drawn ground under every inland surface, per pixel.
// Tiles of `per` fine cells (64 m) that hold a level or a ribbon; each
// stores its (per + 1)^2 vertex heights (drawn m) in an atlas `cols` tiles
// wide; `index` (tiles^2) holds the tile's slot + 1, 0 none. The shader
// interpolates on the drawn triangulation (diagonal (i, j)-(i+1, j+1)).
struct GroundAtlas {
    int tiles = 0;
    int per = 16;
    int cols = 64;
    int rows = 0;
    std::vector<float> index;
    std::vector<float> atlas;  // (cols (per + 1)) x (rows (per + 1))
    [[nodiscard]] int width() const noexcept { return cols * (per + 1); }
    [[nodiscard]] int height() const noexcept { return rows * (per + 1); }
};
[[nodiscard]] GroundAtlas ground_atlas(const WaterModel& m, const GroundField& drawn);
// The atlas's height at (X, Z) as the shader reads it; nullopt outside.
[[nodiscard]] std::optional<float> atlas_ground(const GroundAtlas& a, const GroundField& drawn, float X, float Z);
// r4 (finding 6): the sea as a fixed mesh (never moved), fine over the map
// and growing outward to SEA_SIDE / 2: an 800 km two-triangle plane gave
// interpolated positions centimetres off near the camera, and the waves and
// the shallows jumped as the head moved.
struct SeaGrid {
    std::vector<float> xs;  // the coordinates of the grid lines (both axes)
    std::vector<float> positions;
    std::vector<std::uint32_t> indices;
};
[[nodiscard]] SeaGrid sea_grid(float map_side_m, float outer_half_m);
// A: the sea's data texture, RG8 over the map at every `step`-th fine vertex
// (size = v / step, at most 4096): R = sqrt(depth / SEA_DEPTH_MAX_M) of the
// drawn ground under 0 m, G = the sea's weight (0 under drawn inland water,
// the cross-fade at mouths, else 1; the least over a step's block).
inline constexpr float SEA_DEPTH_MAX_M = 16.0f;
struct SeaTexture {
    int size = 0;
    int step = 1;
    std::vector<std::uint8_t> rg;
};
[[nodiscard]] SeaTexture sea_texture(const WaterModel& m, const FieldMm& uncarved, const GroundField& drawn);

// --- Ribbons (3.8) ------------------------------------------------------------------

inline constexpr float RIBBON_LIFT_M = 0.03f;
inline constexpr float RIBBON_LIFT_LOD1_M = 0.10f;
inline constexpr std::int64_t RIBBON_EDGE_MM = 150;
inline constexpr std::int64_t RIBBON_STEP_MM = 1000;
inline constexpr float RIBBON_FADE_M = 4.0f;
inline constexpr float RIBBON_LOD0_M = 300.0f;
inline constexpr float RIBBON_SPEED_MAX = 3.0f;
// r3 (B, C, F): a side of a ribbon lies on max(ground, min(level, ground + DIP)),
// so a dip shallower than a pool is bridged and a bank is never cut; no
// triangle lies under the drawn ground by more than CLEAR (sampled inside);
// sections kept only where a straight strip would miss by more than SIMPLIFY;
// after a drop the strip fades back in over REFADE.
inline constexpr float RIBBON_DIP_M = 0.15f;
inline constexpr float RIBBON_CLEAR_M = 0.01f;
inline constexpr float RIBBON_SIMPLIFY_M = 0.02f;
inline constexpr float RIBBON_REFADE_M = 2.0f;
// r5 (finding 2): where a ribbon runs into other water (a pool, a channel, a
// lake, the sea) it fades out as the water under it deepens from 0 to this,
// and its own depth shrinks to RIBBON_MEET_M over that water, so the two
// surfaces meet with no gap (it faded over RIBBON_FADE_M before the water's
// edge, and back in over RIBBON_REFADE_M after a pool, which left gaps).
inline constexpr float RIBBON_XFADE_M = 0.30f;
inline constexpr float RIBBON_MEET_M = 0.01f;
// r5 (finding 6): a narrow stream (band 0) is drawn at this share of its
// width, varied along it by +-RIBBON_TRICKLE_VARY, at RIBBON_TRICKLE_ALPHA
// of the opacity, and its centre line seeks the lowest ground within
// RIBBON_SEEK_M across (smoothed, 0 at the piece's ends) plus a small wobble.
inline constexpr float RIBBON_TRICKLE_WIDTH = 0.70f;
inline constexpr float RIBBON_TRICKLE_VARY = 0.25f;
inline constexpr float RIBBON_TRICKLE_ALPHA = 0.70f;
inline constexpr float RIBBON_SEEK_M = 1.5f;
inline constexpr float RIBBON_WOBBLE_M = 0.30f;
// r6 (headset feedback 4, A): a ribbon's surface is level across and ends by
// passing under the ground: each soft edge lies one step past the first
// offset (sampled every reach / RIBBON_EDGE_STEPS from +-hw) where the
// ground reaches the surface, at the surface (alpha 1; the shader fades the
// last centimetres by thickness). Where no bank rises within the reach (a low
// bank), the edge lies at the reach on the ground less RIBBON_EDGE_UNDER_M
// with alpha 0, so the water thins out at about 1:RIBBON_EDGE_RUN. The reach
// is RIBBON_EDGE_RUN times the stream's depth, at least RIBBON_EDGE_MM and at
// most RIBBON_REACH_MM. Before: the edge lay 0.15 m past +-hw, under the
// ground by 0.3 of the depth, a visible 15 to 25 cm wall over a flat bank.
inline constexpr float RIBBON_EDGE_RUN = 10.0f;
inline constexpr int RIBBON_EDGE_STEPS = 8;
inline constexpr std::int64_t RIBBON_REACH_MM = 2500;
inline constexpr float RIBBON_EDGE_UNDER_M = 0.02f;
inline constexpr float RIBBON_TOP_MIN_M = 0.01f;  // r14 (round 10b): the least water over the ground under the ceiling
// r5: the lateral shift of a narrow stream's centre at s (m along the net),
// given the best offset toward low ground (already smoothed and tapered).
[[nodiscard]] float trickle_wobble_m(float s) noexcept;
// r5: the width factor of a narrow stream at s.
[[nodiscard]] float trickle_width_factor(float s) noexcept;
// Rule 1: the section positions of one piece from P0 to P4 (both ends),
// grid lines X, Z and X - Z multiples of s from the field origin.
[[nodiscard]] std::vector<PointMm> ribbon_sections(const Piece& p, const FieldGrid& grid);
// The width band of a piece: 0 below 1 m, 1 to 3 m, 2 above (at w(O)).
[[nodiscard]] int ribbon_band(const Piece& p) noexcept;
// Visibility range of a band (m) at flat (vr false) or vr.
[[nodiscard]] float ribbon_band_range(int band, bool vr) noexcept;
// The ribbon mesh of a 512 m tile (pieces by the tile of C_k) and band; lod 0
// or 1. ground(X, Z) is ground_drawn (drawn metres).
using GroundFn = std::function<float(float, float)>;
[[nodiscard]] WaterMeshData ribbon_tile(const WaterModel& m, const GroundField& field, int tx, int tz, int band, int lod);
// The same for a given list of ribbon and entry pieces (ribbon_tile filters
// every piece of the net, so a whole map through it is quadratic); appends
// to `out` with UV and UV2 filled.
void ribbon_mesh(const WaterModel& m, const GroundField& field, std::span<const std::uint32_t> pieces, int lod, WaterMeshData& out);
// The piece of cell d whose in-node is p's cell (its successor); -1 none.
[[nodiscard]] std::int32_t ribbon_successor(const RiverNet& net, const Piece& p);
// The main piece of cell k (the largest w_in, ties lowest index); -1 none.
[[nodiscard]] std::int32_t ribbon_main_piece(const RiverNet& net, std::uint32_t k);
// The ribbon and entry pieces per 512 m tile and band: lists[(tz tiles + tx) 3 + band], in piece order.
[[nodiscard]] std::vector<std::vector<std::uint32_t>> ribbon_buckets(const WaterModel& m);
// One ribbon section across (rule 2 to 4), for tests: positions and alpha
// of the five (lod 0), four (lod 0, narrow: no centre vertex, r3 F) or
// three (lod 1) vertices. `level` (drawn m, r3 C) is the water's level at
// the centre: the centre lies at max(level, ground) + lift, each side at
// max(ground, min(that, ground + RIBBON_DIP_M)) + lift (r3 B: no 1:2 cap).
// r4 (finding 2): the water's surface at the centre is L = max(level, ground)
// + ribbon_depth_m(w); a vertex at offset o lies at its ground plus
// min(L - ground_o, (L - ground_c) taper_o), taper 1 at the centre, 0.5 at
// +-hw (1 on a narrow strip) and -0.3 at the soft edge: water fills a hollow
// across the strip and thins out toward its edges on a bank or a crown, and
// the shader fades it with the thickness over the drawn ground per pixel.
struct RibbonSection {
    std::array<std::array<float, 3>, 5> pos{};
    std::array<float, 5> alpha{};
    std::array<float, 5> off{};    // offset across (m, along the left normal)
    std::array<float, 5> thick{};  // r4: the water over the ground at the vertex (m, signed)
    std::array<float, 5> edge{};   // r6: 1 at a soft edge vertex, 0.5 at +-hw, 0 at the centre
    int count = 5;
    float speed = 0.0f;
    float surface = 0.0f;  // r6: the water's surface at the centre (L)
    float depth = 0.0f;    // r6: the depth ribbon_across used
    std::array<float, 5> white{};  // r6: q per vertex
    // V3D-14 r10: the wake of an in-stream stone per vertex (stone_wake, 0
    // to 1; COLOR.b of a ribbon). Before r10 the stone wrote q = 1 into
    // `white` on the vertices behind it, which drew hard-edged white
    // rectangles on a riffle (Paul's twilight shot at 278 859).
    std::array<float, 5> stone{};
    float q = 0.0f;        // r6: the section's white share
    float drape = 0.0f;    // r6: its drape weight
};
[[nodiscard]] RibbonSection ribbon_across(PointMm c, std::array<float, 2> normal, std::int64_t hw, float opacity,
                                          const GroundFn& ground, int lod, std::optional<float> level = std::nullopt,
                                          bool narrow = false, float depth_factor = 1.0f, float reach_min_m = 0.0f,
                                          std::optional<float> top_m = std::nullopt, bool cap_low_bank = false);
// r21 (cap_low_bank): a side whose soft edge finds no bank within its reach
// keeps its +-hw vertex at most the depth over its own ground.
// --- r10 (headset feedback 6) -------------------------------------------------------------
//
// Item 3: a slow stream (q < DRAPE_FULL_Q, sink weight 1 - drape_weight(q))
// 1 m or wider lies sunk in a carved bed: its surface SINK_FREEBOARD_M below
// the lower of its never-rising level and its banks (at hw + SINK_BANK_MM),
// its bed sink_depth_m(w) below the surface out to max(hw, SINK_FLOOR_FRAC s)
// from the centre line, then banks of 1:1 (world) up to the ground. The
// strip runs level to its banks (the ground's own contour); the bed is
// painted silt; the shader reads its colour and opacity from the real depth
// (5.2's river) by the sink weight, passed in the fraction of CUSTOM0.w
// (kind 4 + SINK_KIND_SPAN sigma; 5 + ... stained).
inline constexpr float SINK_FREEBOARD_M = 0.15f;
inline constexpr std::int64_t SINK_BANK_MM = 1500;
inline constexpr float SINK_FLOOR_FRAC = 0.6f;
inline constexpr float SINK_KIND_SPAN = 0.4f;
// r14 (item 3): the mud weight's smoothing length (m, each way), and its
// span in a ribbon vertex's UV2.x (the LOD flag + MUD_UV_SPAN mud).
inline constexpr float MUD_SMOOTH_M = 14.0f;
inline constexpr float MUD_UV_SPAN = 0.4f;
inline constexpr float SINK_END_M = 8.0f;  // a stream into other water rises out of its bed over this much
[[nodiscard]] float sink_depth_m(std::int64_t w_mm) noexcept;  // clamp(0.3 + 0.075 (w - 1 m), 0.3, 0.6)
// Item 1: q carried upstream under a pool falls this much a metre; under
// other water the sheet's weight is smoothstep(SHEET_UNDER_Q0, SHEET_UNDER_Q1, q).
inline constexpr float SHEET_UP_DECAY_PER_M = 0.12f;
inline constexpr float SHEET_UNDER_Q0 = 0.05f;
inline constexpr float SHEET_UNDER_Q1 = 0.5f;
// r4: the depth of a stream of width w (mm) at its centre (m).
[[nodiscard]] float ribbon_depth_m(std::int64_t w_mm) noexcept;
// r4 (finding 4): a source's strip grows from nothing over SPRING_M.
inline constexpr float SPRING_M = 3.0f;
// r4 (finding 4): the spring's stones, keyed by the source's cell. r6.4:
// six to nine of 0.2 to 0.6 m, two of them in the line of the trickle.
[[nodiscard]] std::vector<SpringStone> spring_stones(const WaterModel& m, const GroundField& field, std::uint64_t seed);
inline constexpr std::int64_t SPRING_WET_MM = 2500;
// r3 F: a piece is narrow (four vertices across) below 1 m (band 0).
[[nodiscard]] bool ribbon_narrow(const Piece& p) noexcept;
// r3 B: Terrain3D's LOD k surface (k >= 1) at (X, Z) as the terrain checks
// estimate it: bilinear over every 2^k-th vertex of the drawn field.
[[nodiscard]] float lod_surface(const GroundField& field, float X, float Z, int k);
[[nodiscard]] float ribbon_speed(int cls, float dh, float dl) noexcept;

// --- r6: rapids and rocks --------------------------------------------------------------

// 6.1: the white share of a drawn gradient g (fall per metre, relief applied).
[[nodiscard]] float white_share_ribbon(float g) noexcept;  // smoothstep(0.05, 0.22, g)
[[nodiscard]] float white_share_channel(float g) noexcept; // 0.5 smoothstep(0.03, 0.12, g)
// The gradient is taken over at least this much path downstream (or up,
// at a path's end): sections are often centimetres apart.
inline constexpr float WHITE_RUN_M = 2.0f;
inline constexpr float WHITE_DECAY_PER_M = 0.15f;
// Weights 1, 2, 1 twice along a path (the ends keep their weight on themselves).
void white_smooth(std::vector<float>& q);
// Below a section with q >= 0.5, q decays by WHITE_DECAY_PER_M a metre
// instead of falling at once. dist: metres along the path; carry: the
// decaying value at the path's first point (from upstream), or < 0 none.
// Returns the carry at the path's last point.
float white_decay(std::span<float> q, std::span<const float> dist, float carry);
// 6.2: a section is draped from q 0.2 (weight 0) to q 0.5 (weight 1).
inline constexpr float DRAPE_LIFT_M = 0.06f;
inline constexpr float DRAPE_FROM_Q = 0.2f;
inline constexpr float DRAPE_FULL_Q = 0.5f;
[[nodiscard]] float drape_weight(float q) noexcept;
// --- r21 (r18 B decided by Paul, 2026-12-12: carve a bed) -------------------------------
//
// A strip WIDE_BED_MM or wider lies in a carved bed whatever its q (r10's
// sinking, which before held for slow streams only): its surface
// SINK_FREEBOARD_M under the lower of its never-rising level and its banks,
// its bed under that by r10's depth, so its water stands at or under the
// ground at its banks and its edge is where water meets ground. The weight
// rises from WIDE_BED_FROM_MM to WIDE_BED_MM of width and falls with the
// stream's drawn fall per metre (over BED_FALL_RUN_M of path) from
// BED_FALL_FROM to BED_FALL_TO: on a steep fall the bed is shallow (r10's
// depth and the surface's lowering scaled by the weight), its floor wider
// and its banks gentler (1:1 at weight 1 to 1:CUT_SIDE_RUN at 0), and a
// cascade steeper than BED_FALL_TO keeps r6's drape on its own rock. A
// sunk white section keeps its foam and its sheet; the sheet lies level on
// the sunk surface out to the bed's banks (its half width the wet half) and
// is clipped at its soft edge (no vertex past it stands over the ground, so
// no ring cell past it is drawn).
inline constexpr std::int64_t WIDE_BED_MM = 2000;
inline constexpr std::int64_t WIDE_BED_FROM_MM = 1500;
inline constexpr float BED_FALL_FROM = 0.15f;
inline constexpr float BED_FALL_TO = 0.35f;
inline constexpr float BED_FALL_RUN_M = 16.0f;
// The bed weight of a strip w mm wide falling `fall` (drawn m per m).
[[nodiscard]] float wide_bed_weight(std::int64_t w_mm, float fall) noexcept;
// The draped share of a section's form: drape_weight(q) less its sink
// weight (a sunk section lies level on its sunk surface).
[[nodiscard]] float drape_form(float q, float sigma) noexcept;
// 6.3: the soft edge widens by this much times q.
inline constexpr std::int64_t WHITE_EDGE_MM = 350;
// 6.2: the draped form of a section, blended by wd into the level form
// `level` (same vertex layout): each vertex on its own ground + lift (+ the
// fill e = surface - (ground at the centre + lift) where the never-rising
// surface stands above it), at most 1:2 above the centre; the soft edge at
// hw + 150 + 350 q mm with alpha 0. The centre lies at `surface` when wd > 0.
[[nodiscard]] RibbonSection ribbon_drape(const RibbonSection& level, PointMm c, std::array<float, 2> normal, std::int64_t hw,
                                         float opacity, const GroundFn& ground, int lod, bool narrow, float q, float wd, float surface,
                                         float s_along = 0.0f, float sunk = 0.0f);
// r21: with sunk > 0 (a white section in its carved bed) each side vertex
// rises toward `surface` by the sink weight (never under its own ground +
// lift) and the soft edges move out toward the level form's (the bed's
// banks), so the strip lies level on its sunk surface out to its banks.
// r8: a draped side's half width varies along the stream (s, m) by up to
// DRAPE_WIDTH_VARY times the drape weight, each side on its own, so white
// water has no straight edge (side -1 left, +1 right).
inline constexpr float DRAPE_WIDTH_VARY = 0.25f;
[[nodiscard]] float drape_width_factor(float s_along, int side) noexcept;
// 6.3: foam = smoothstep(1 - q, 1 - 0.6 q, f) (the shader's rule).
[[nodiscard]] float foam_amount(float q, float f) noexcept;
// 6.3: 256 x 256 R8, periodic, streaks stretched 1:4 along v (the flow).
inline constexpr int WATER_FOAM_SIZE = 256;
[[nodiscard]] std::vector<std::uint8_t> water_foam_texture();

// 6.4: stones along water.
inline constexpr std::size_t STONE_CAP = 60000;
// V3D-12 r18 (2048 headset run: 60000 of 138871 kept): the cap is per area,
// STONE_CAP for a map of 1024 cells a side and in proportion to the map's
// area otherwise (240000 at 2048), so the density along water is a world's
// own and not thinned by its size. The cost per frame stays bounded by the
// stone nodes' visibility range, not by the count.
inline constexpr int STONE_CAP_REF_MAP = 1024;
[[nodiscard]] std::size_t stone_cap_for(int map_n) noexcept;
// r9 (headset feedback 5, item 5): wider and lower, bedded boulders: drawn
// 0.5 to 0.6 of their width high (r8: 0.9, read as spikes up close), sunk
// by a third of their height on banks and in scatter, 0.4 in the stream and
// at pools; sizes skewed to the small end with a few large ones.
inline constexpr float STONE_HEIGHT = 0.55f;  // drawn height per metre across (+-0.05 per stone)
inline constexpr float STONE_EDGE_M = 0.7f;   // a bank stone within this of the water's edge
inline constexpr float SCATTER_M = 30.0f;     // r9: the scatter thins out to nothing over this from the water's edge
inline constexpr float STONE_RANGE_VR_M = 150.0f;
inline constexpr float STONE_RANGE_FLAT_M = 300.0f;
inline constexpr float POOL_CORNER_DEG = 20.0f;
inline constexpr float POOL_ROCK_STEP_M = 3.0f;
using RockyFn = std::function<bool(float, float)>;
// One point of a line of water for the stones: the centre, the left normal,
// the half width to the water's edge, q and the distance along (m).
struct StonePoint {
    float x = 0.0f;
    float z = 0.0f;
    std::array<float, 2> left{};
    float half = 0.0f;
    float q = 0.0f;
    float s = 0.0f;
};
// The table's counts per metre of path (each bank; in the stream).
[[nodiscard]] float bank_stone_rate(bool rocky, float q) noexcept;   // r9: (0.15 + 0.90 q) or (0.03 + 0.50 q)
[[nodiscard]] float stream_stone_rate(float q, float width_m) noexcept;  // r9: 0.45 q where q >= 0.3 and w >= 1 m
// r9: the scatter on rocky ground, per metre of path and side: 0.8 + 0.8 q,
// at a distance x past the edge with density (1 - x / SCATTER_M)^2.
[[nodiscard]] float scatter_stone_rate(float q) noexcept;
// r9: a size between lo and hi skewed to the small end (u^2) by the keyed value u.
[[nodiscard]] float stone_size(float lo, float hi, float u) noexcept;
// How a stone of size d at (x, z) rests: its base plane fitted to the
// ground under it (centre and eight points at 0.4 d, least squares, the
// slope at most STONE_TILT_MAX), sunk by `sink` (m) at its centre and never
// above the ground at any of the nine points.
inline constexpr float STONE_TILT_MAX = 0.40f;
struct StoneRest {
    float y = 0.0f;
    float gx = 0.0f;
    float gz = 0.0f;
};
[[nodiscard]] StoneRest stone_rest(const GroundFn& ground, float x, float z, float d, float sink);
[[nodiscard]] float stone_base(const GroundFn& ground, float x, float z, float d, float sink);
// 6.2: the height of a draped vertex at offset o: its own ground (the
// highest of three points 0.5 m apart along the path, and high enough that
// the line from the centre clears the ground half way) + lift + fill, at
// most 1:2 above the centre. tangent: along the path.
[[nodiscard]] float drape_side_y(const GroundFn& ground, float cx, float cz, std::array<float, 2> normal, float o, float surface, float lift,
                                 float fill);
// The stones along a line (downstream order): both banks and, when
// in_stream, the stones in the stream; keyed by `key` and the index. An
// in-stream stone's foam: `foam` receives (s from, s to, offset across,
// half its size) for each.
struct StoneFoam {
    float s0 = 0.0f;
    float s1 = 0.0f;
    float off = 0.0f;
    float r = 0.0f;
};
void stones_along(std::span<const StonePoint> line, std::uint64_t key, bool in_stream, const GroundFn& ground, const RockyFn& rocky,
                  std::vector<WaterStone>& out, std::vector<StoneFoam>* foam = nullptr);
// The line of a channel piece (every metre along P_0 to P_4).
[[nodiscard]] std::vector<StonePoint> channel_stone_line(const WaterModel& m, std::uint32_t piece);
// The channel stones of the pieces given (banks and in-stream), keyed by the world seed.
void channel_stones(const WaterModel& m, const GroundField& field, std::span<const std::uint32_t> pieces, std::vector<WaterStone>& out);
// The channel and entry pieces per 512 m tile (by C_k), in piece order.
[[nodiscard]] std::vector<std::vector<std::uint32_t>> channel_buckets(const WaterModel& m);
// The shore of the pools on the drawn triangulation (where the ground
// meets the pool's level): its crossing points with two neighbours, the
// turn there (degrees) and whether it lies at a stream (an outlet or an
// inflow: no stone), and its segments (x0, z0, x1, z1).
struct ShoreCorner {
    float x = 0.0f;
    float z = 0.0f;
    float turn_deg = 0.0f;
    bool stream = false;
};
struct PoolShore {
    std::vector<ShoreCorner> points;
    std::vector<std::array<float, 4>> segments;
    std::vector<std::uint8_t> segment_stream;
};
[[nodiscard]] PoolShore pool_shore(const WaterModel& m, const GroundField& field);
void pool_stones(const WaterModel& m, const PoolShore& shore, const GroundField& field, std::vector<WaterStone>& out);
// r14 (headset feedback 10, item 2b): a cluster of stones round every joint
// of white and clear water (JOINT_STONES of them, keyed), bedded in the bank
// and standing in the water, so the white edge there is broken up.
inline constexpr float JOINT_FOAM_M = 6.0f;
inline constexpr float JOINT_MERGE_M = 3.0f;
// r15 (headset feedback 11, item 4): over other water the white sheet fades
// over this much path and between these depths of that water, and stays
// this far under its surface.
inline constexpr float JOINT_FADE_M = 4.0f;
inline constexpr float SHEET_FADE_DEPTH0_M = 0.30f;
inline constexpr float SHEET_FADE_DEPTH1_M = 1.20f;
inline constexpr float SHEET_UNDER_TOP_M = 0.02f;
inline constexpr int JOINT_STONES = 7;
void joint_stones(const WaterModel& m, const GroundField& field, std::vector<WaterStone>& out);
// The cap: the share of stones kept (each keeps when its `keep` is below it).
[[nodiscard]] float stone_cap_scale(std::size_t wanted, std::size_t cap) noexcept;
// Plants give way to the stones: a grid index of their footprints.
class StoneIndex {
public:
    void build(std::span<const WaterStone> stones);
    // (X, Z) within a stone's radius (0.5 d) widened by margin.
    [[nodiscard]] bool covers(float X, float Z, float margin) const;
    [[nodiscard]] bool empty() const noexcept { return xs_.empty(); }

private:
    static constexpr float CELL_M = 8.0f;
    std::vector<float> xs_, zs_, rs_;
    std::vector<std::uint32_t> first_;
    std::vector<std::uint32_t> ids_;
    float ox_ = 0.0f, oz_ = 0.0f;
    int w_ = 0, h_ = 0;
};

// --- r9 (headset feedback 5): the white sheet ------------------------------------------
//
// Where a strip 1 m or wider is white, LOD 0 no longer drapes the strip's
// five vertices across over 4 m ground triangles (a flap over a falling
// bank, ground poking through between them, creases where strips overlap):
// the white part is a sheet laid on the drawn ground's own triangles,
// subdivided n x n (n = round(spacing / WHITE_SUB_M)) so that every sheet
// triangle lies in one ground triangle, at SHEET_LIFT_M over it inside the
// white water's width and passing under the ground beyond it (its edge
// vertices SHEET_DIVE_M under), so no side gap can show. One sheet per tile
// for every strip: where strips overlap, each vertex takes the strongest.
// A strip fades out where its sheet fades in (drape weight SHEET_FROM_WD to
// SHEET_FULL_WD) and draws no section where the sheet is full. LOD 1 (the
// far strips) is unchanged.
inline constexpr float WHITE_SUB_M = 1.0f;
inline constexpr float SHEET_LIFT_M = 0.06f;
inline constexpr float SHEET_DIVE_M = 0.12f;
inline constexpr float SHEET_MEET = 0.35f;  // meets the ground at hw + this share of the soft edge
inline constexpr float SHEET_FALL_IN_M = 0.4f;  // the fall to the ground starts this far inside hw
inline constexpr float SHEET_REACH_M = 2.5f;    // vertices sampled this far past the soft edge
inline constexpr float SHEET_FROM_WD = 0.6f;
inline constexpr float SHEET_FULL_WD = 0.9f;
inline constexpr float SHEET_STONE_RIM_M = 0.7f;  // foam round a stone in the stream, beyond its radius
[[nodiscard]] float sheet_weight(float drape) noexcept;
// V3D-14 r10 (6.15): the foam an in-stream stone leaves on a ribbon, at a
// vertex da metres downstream of the stone's centre (negative: upstream) and
// dc across from it, for a stone of radius r in a strip of half width hw: a
// soft oval, 1 to STONE_WAKE_FULL of its size and 0 from its outline, which
// reaches r + STONE_WAKE_HEAD_M upstream, r + STONE_WAKE_ACROSS_HW x hw +
// STONE_WAKE_PAD_M across and 2 r + STONE_WAKE_TAIL_M downstream. The shader
// cuts the interpolated value with world-anchored noise, so the outline is
// ragged and never follows the strip's triangles.
inline constexpr float STONE_WAKE_HEAD_M = 0.15f;
inline constexpr float STONE_WAKE_ACROSS_HW = 0.25f;
inline constexpr float STONE_WAKE_PAD_M = 0.25f;
inline constexpr float STONE_WAKE_TAIL_M = 0.9f;
inline constexpr float STONE_WAKE_FULL = 0.3f;
[[nodiscard]] float stone_wake(float da, float dc, float r, float hw) noexcept;
// The sheet's height over its ground at distance a from the centre line (m),
// half width h and soft edge e: SHEET_LIFT_M out to h - SHEET_FALL_IN_M,
// falling linearly to meet the ground at h + SHEET_MEET e, then on down to
// -SHEET_DIVE_M.
[[nodiscard]] float sheet_offset(float a, float h, float e) noexcept;
// A point's place against one segment (sections k, k + 1): the coverage
// (1 inside the half width, 0 at the soft edge's end), the signed offset
// (negative to the left side's half width hl), the edge value (0 centre,
// 0.5 at the half width, 1 at the soft edge's end), the half width and
// soft edge there, and the section values interpolated.
struct SheetSample {
    float cov = 0.0f;
    float off = 0.0f;
    float a = 0.0f;
    float h = 1.0f;
    float e = 0.5f;
    float edge = 1.0f;
    float q = 0.0f;
    float w = 0.0f;
    float s = 0.0f;
    float speed = 0.0f;
    std::uint32_t sec = 0;  // the segment's first section
    // r11: the centre point, the unit left normal and both half widths at t.
    float cx = 0.0f;
    float cz = 0.0f;
    float nx = 0.0f;
    float nz = 0.0f;
    float hl = 0.0f;
    float hr = 0.0f;
    bool hit = false;
    bool cap = false;  // between no two cross lines: measured from the nearer end (shape only, never marks a cell)
    // r12: the level at t, the hang over the ground at this side's half
    // width, and past a run's end how far beyond its cross line (else 0)
    // with the end's depth over its low point.
    float lv = -1.0e30f;
    float hang = 0.0f;
    float past = 0.0f;
    float end_d = 0.0f;
    float top = 1.0e30f;  // r15: the other water's surface (the lower of the segment's two)
    bool clip = false;    // r21: no vertex past the soft edge (or past a run's end by more than it) stands over its ground
    float sunk = 0.0f;    // r21: the sink weight (interpolated)
};
[[nodiscard]] SheetSample sheet_sample(std::span<const WhiteSec> secs, std::uint32_t k, float X, float Z);
// r12 (headset feedback 8; r11 item 2 filled each cross line level on its
// own, so along a steep, rugged path the stretches stood as shelves with the
// bed showing between them, and the level edge stood out of uneven banks).
// The level of each white section (white_sheet_levels): over the bed's low
// point gmin by the r11 fill d (the lower bank, at most 0.3 of the width and
// 1 m), raised to cover the highest ground of the middle half of the width
// by SHEET_COVER_M, but not more than SHEET_HANG_MAX_M over the lower bank;
// at most SHEET_DEPTH_MAX_SHARE of the width and SHEET_DEPTH_MAX_M over
// gmin. The depth over gmin is smoothed along each run (a maximum over three
// sections, then 1-2-1), so it is never less than the section's own; the
// sections where one piece's run meets the next take the higher level of the
// two; a level more than SHEET_HUMP_M over the mean of its neighbours is
// lowered to that (twice). Between cross lines the level is interpolated, so
// the surface slopes with the path and never forms a step.
inline constexpr float SHEET_FILL_SHARE = 0.3f;
inline constexpr float SHEET_FILL_MAX_M = 1.0f;
inline constexpr float SHEET_FILL_STEP_M = 0.25f;
inline constexpr float SHEET_COVER_M = 0.12f;
inline constexpr float SHEET_HANG_MAX_M = 0.45f;
inline constexpr float SHEET_DEPTH_MAX_SHARE = 0.6f;
inline constexpr float SHEET_DEPTH_MAX_M = 1.6f;
inline constexpr float SHEET_FALL_SLOPE = 1.5f;  // past the width the sheet falls to the ground at 1:this over its hang
inline constexpr float SHEET_FLOOR_OUT_M = 0.75f;  // the floor reaches this far past the middle half (a cell's reach), then falls to the dive over 0.5 m
inline constexpr float SHEET_HUMP_M = 0.12f;      // a level at most this over the mean of its neighbours along the run
inline constexpr float SHEET_BRIDGE_M = 24.0f;   // a clear stretch this long or shorter between two white ones is sheet
inline constexpr float SHEET_BRIDGE_Q = 0.7f;    // the bridged stretch's white share: this times the lower of the two
void white_sheet_levels(const GroundField& field, std::span<WhiteSec> secs);
// The sheet vertex at (X, Z) for its sample: its height and edge value. With
// u = level - ground: where u >= 0 the surface is the level (+ the lift);
// where the ground stands over the level the sheet goes under it at 1:2, so
// the water's edge follows the ground's contour, except in the middle half
// of the width and SHEET_FLOOR_OUT_M beyond, where it never lies under its
// ground + the lift (the floor then falls off to the dive over 0.5 m). From h -
// SHEET_FALL_IN_M it comes down to its ground linearly, reaching it at h +
// SHEET_MEET e or, where the level hangs over the bank, SHEET_FALL_SLOPE
// times the hang further in, and on down to -SHEET_DIVE_M; past a run's end
// it comes down the same way along the path. fill: how far the vertex
// stands over its ground beyond the lift.
struct SheetVertex {
    float y = 0.0f;
    float edge = 0.0f;
    float fill = 0.0f;
};
[[nodiscard]] SheetVertex sheet_vertex(const GroundField& field, const SheetSample& sm, float X, float Z);
// The strongest sample over the segments given (cov * w; ties: the nearer by a / h).
[[nodiscard]] SheetSample sheet_best(std::span<const WhiteSec> secs, std::span<const std::uint32_t> segs, float X, float Z);
// The segments (first sections) reaching into each 512 m surface tile.
[[nodiscard]] std::vector<std::vector<std::uint32_t>> white_sheet_buckets(std::span<const WhiteSec> secs, float origin, int tiles);
// The sheet of 512 m tile (tx, tz): its cells are the sub-cells whose
// lower-left vertex lies in the tile and that touch a covered vertex.
// stones: the stones in the stream (foam round them, COLOR.b).
[[nodiscard]] WaterMeshData white_sheet_tile(const GroundField& field, std::span<const WhiteSec> secs, std::span<const std::uint32_t> segs,
                                             std::span<const WaterStone> stones, int tx, int tz, float origin);

// r12 (T136): the white sheet along its runs. Along the centre line of every
// segment where the weight is 0.5 or more, every 0.5 m: a point no sheet cell
// covers (a hole), a step (the surface changes by more than the ground does
// plus SHEET_STEP_TOL_M between two such points), and across the middle half
// of the width every 0.25 m, a point whose ground stands over the surface
// (where that half width is 1 m or more: the sheet is a 1 m mesh). T136
// gates holes and bare points at 0 and reports the steps.
// sheets: the meshes of every surface tile (white_sheet_tile).
inline constexpr float SHEET_STEP_TOL_M = 0.25f;
struct SheetJoinReport {
    std::int64_t points = 0;
    std::int64_t holes = 0;
    std::int64_t steps = 0;
    std::int64_t mid_points = 0;
    std::int64_t bare = 0;
    float worst_step = 0.0f;
    float worst_bare = 0.0f;
    float hole_x = 0.0f, hole_z = 0.0f, step_x = 0.0f, step_z = 0.0f, bare_x = 0.0f, bare_z = 0.0f;
};
[[nodiscard]] SheetJoinReport sheet_join_report(const GroundField& field, std::span<const WhiteSec> secs, std::span<const WaterMeshData> sheets);

// --- What stays out of the water (4.3) -----------------------------------------------------

enum class FilterKind : std::uint8_t { tree, cover, reed, boulder };
struct WaterFilter {
    const WaterModel* model = nullptr;
    const GroundField* field = nullptr;
    const StoneIndex* stones = nullptr;  // r6.4: plants give way to the stones along water
    [[nodiscard]] bool on() const noexcept { return model != nullptr && field != nullptr; }
    // True when an instance of `kind` at (X, Z) is kept.
    [[nodiscard]] bool keep(FilterKind kind, float X, float Z) const;
    // r9 (headset feedback 5, item 6): the bank band of a slow stream (a
    // strip 6 m wide or less, q under 0.15) across open, gentle ground (not
    // rocky): 1 up to BANK_BAND_FULL_M past the water's edge, falling
    // smoothly to 0 at BANK_BAND_END_M; 0 elsewhere. Reeds and tall grass
    // thicken there by this share (cover.cpp).
    [[nodiscard]] float bank_band(float X, float Z) const;
    // V3D-14 6.12 (bog plants): the nearest channel (channels true) or
    // ribbon piece within the model's index of (X, Z): the distance (m) past
    // its wet edge (a ribbon's wet half width, a channel's hc; 0 or less in
    // it), its white share q there and that wet half width (m). nullopt: none.
    [[nodiscard]] std::optional<std::array<float, 3>> piece_edge(float X, float Z, bool channels) const;
};
inline constexpr float BANK_BAND_FULL_M = 1.5f;
inline constexpr float BANK_BAND_END_M = 13.0f;
inline constexpr std::uint32_t BANK_REED_Q8 = 256;  // 1 reed clump per 2 m tile at full band
inline constexpr std::uint32_t BANK_TALL_Q8 = 230;  // 0.9 tall grass per tile
// r9: cover (not reeds) stays this far out of a strip past its half width
// (a plant stood in the visible water on flat ground, shot 8).
inline constexpr std::int64_t COVER_RIBBON_CLEAR_MM = 900;
// r9: a reed clump's centre this far past a strip's half width (its leaves
// reached into the stream).
inline constexpr std::int64_t REED_RIBBON_CLEAR_MM = 400;
// The pure rule: depth (level - drawn, m; nullopt dry) and the distances
// (mm) to the nearest channel (with its hc) and ribbon (with its hw).
struct FilterPoint {
    std::optional<float> depth;
    bool on_sea = false;
    std::optional<std::array<std::int64_t, 2>> channel;  // r, hc
    std::optional<std::array<std::int64_t, 2>> ribbon;   // r, hw
    // r18: the nearest ribbon's drawn surface (rl_surf at the hit) less the
    // drawn ground at the point (m); nullopt where the piece has no levels.
    std::optional<float> ribbon_rise;
};
// r18 (V3D-13 r17, the 2048 headset run: a birch in a stream): a ribbon's
// surface runs level past +-hw until the ground reaches it, up to
// RIBBON_REACH_MM out (r6 A), so a tree hw + 600 mm out on a low bank stood
// in drawn water. Within hw + RIBBON_REACH_MM + this margin a tree is also
// dropped when the strip's surface stands within 0.5 m under its ground or
// above it (the depth rule of inland water), and cover (not reeds) when the
// surface stands above its ground.
inline constexpr std::int64_t RIBBON_REACH_CLEAR_MM = 600;
[[nodiscard]] bool filter_keeps(FilterKind kind, const FilterPoint& p) noexcept;

// --- Cameras (7) ------------------------------------------------------------------

inline constexpr float EYE_ABOVE_WATER_M = 0.3f;
inline constexpr float WADE_DEPTH_M = 1.4f;
// The ground a flying camera's floor reads: max(ground, level + 0.3 - margin).
[[nodiscard]] float fly_floor_ground(float ground, std::optional<float> level, float margin) noexcept;
// What the VR rig stands on: max(ground_drawn, level - 1.4).
[[nodiscard]] float wade_support(float ground, std::optional<float> level) noexcept;
// r5 (finding 7): on foot the eye stays SWIM_EYE_M above the surface where
// the water is deeper than standing depth: the support is also at least
// level + SWIM_EYE_M - eye (eye: the eye's height above the support).
inline constexpr float SWIM_EYE_M = 0.25f;
[[nodiscard]] float swim_support(float ground, std::optional<float> level, float eye) noexcept;
// Markers stand at max(field, level).
[[nodiscard]] float marker_ground(float ground, std::optional<float> level) noexcept;

// --- The look (5.2, 5.3) ------------------------------------------------------------

enum class WaterLook : std::uint8_t { sea = 0, lake = 1, river = 2, stained = 3 };
struct WaterColours {
    std::uint32_t shallow;
    std::uint32_t deep;  // sea: 0 means the sea colour of the ocean record
    float length_m;
};
extern const std::array<WaterColours, 4> WATER_COLOURS;
// a(t) = 1 - exp(-t / L_k).
[[nodiscard]] float water_absorb(WaterLook k, float t) noexcept;
// Schlick Fresnel, F0 0.02.
[[nodiscard]] float water_fresnel(float cos_theta) noexcept;
[[nodiscard]] float smoothstep01(float e0, float e1, float x) noexcept;
// ALPHA of 5.2: clamp(a + 0.6 F smoothstep(0, 0.4, t), 0, 1) COLOR.a.
[[nodiscard]] float water_alpha(WaterLook k, float t, float fresnel, float colour_a) noexcept;
// Ribbons: clamp(0.30 + 0.6 F, 0, 1) COLOR.a.
[[nodiscard]] float ribbon_alpha(float fresnel, float colour_a) noexcept;
// The colour mix(shallow, deep, a) as linear-free sRGB bytes interpolation (C++ mirror).
[[nodiscard]] std::array<float, 3> water_colour(WaterLook k, float t, std::uint32_t sea_rgb) noexcept;
// Far sea: the weight of the unshaded deep colour, 0 to 4 km, 1 from 8 km.
[[nodiscard]] float far_sea_weight(float distance_m) noexcept;
// Ribbon roughness: 0.10 at v(c) rising to 0.22 at 3 m/s.
[[nodiscard]] float ribbon_roughness(float speed, float base_speed) noexcept;

inline constexpr int WATER_NORMAL_SIZE = 256;
// Part 2: the one shader of 5.1 (sea plane, inland meshes and ribbons). Its
// uniforms: sea (bool), colours as sRGB vec3 (sea_shallow, sea_deep, ...),
// wind (vec2 toward), fade_end, rough_floor, time_fixed (< 0: TIME),
// ribbon_lod0 (m), normal_tex; the global unmapped_camera. r3: no depth
// texture; sea_tex (SeaTexture), sea_rect (origin X, Z and 1 / side),
// sea_depth_max, ground_spacing (Terrain3D's vertex spacing, for the
// ribbons' LOD lift).
[[nodiscard]] std::string water_shader_code();
// The level 6.2 values: the normal fade end (m) and the roughness floor.
struct WaterQuality {
    float fade_end = 1500.0f;
    float rough_floor = 0.0f;
};
[[nodiscard]] WaterQuality water_quality(int fade_end_m, bool glint_soft) noexcept;
// The wind (toward) as a unit XZ vector of a D8 code (x east, z south).
[[nodiscard]] std::array<float, 2> wind_vector(std::uint32_t code) noexcept;
// r20: stream_low_stats (T176, the status line's `r20 low line`).
struct StreamLowStats {
    std::int64_t sections = 0;      // ribbon sections measured
    std::int64_t off_low = 0;       // off the valley's low line (STREAM_LOW_TOL_M)
    std::int64_t off_low_wide = 0;  // of those, strips 1 m or wider
    std::int64_t over_50 = 0;       // off it by more than 0.5 m
    float worst_m = 0.0f;
    float worst_x = 0.0f;
    float worst_z = 0.0f;
    std::vector<std::array<float, 5>> off;  // each section off the low line: X, Z, over (m), the low's offset (m), the piece
};
[[nodiscard]] StreamLowStats stream_low_stats(const WaterModel& m, const GroundField& field);
// r21 (r18 B's measure): the LOD 0 ribbon section sides (five vertices
// across) whose soft edge lies at least 2 m from the centre line, and of
// those how many have their +-hw vertex more than 0.2 m and 0.4 m over the
// drawn ground there. Added to `out`.
struct RibbonSideStats {
    std::int64_t sides = 0;
    std::int64_t over20 = 0;
    std::int64_t over40 = 0;
    // The fault itself: the +-hw vertex more than 0.2 m and 0.4 m over the
    // land just past the soft edge (0.5 m further out): water standing over
    // its surroundings. A stream in its bed stands under its banks.
    std::int64_t stand20 = 0;
    std::int64_t stand40 = 0;
};
void ribbon_side_stats(const WaterMeshData& d, const GroundField& field, RibbonSideStats& out);
// r21 (T178): the white sheet's sections (with a level, weight over 0.5,
// not over other water), each side's level against the land just past its
// soft edge (0.5 m further out): `sides` measured, `stand20` and `stand40`
// standing more than 0.2 m and 0.4 m over it (water over its surroundings).
[[nodiscard]] RibbonSideStats sheet_stand_stats(const GroundField& field, std::span<const WhiteSec> secs);

// The HUD's "<sea|lake|river class c>" at (X, Z) and the depth there, and
// the width of a ribbon within hw of (X, Z) (8.3).
struct WaterHere {
    std::optional<float> depth;
    std::string what;
    std::optional<float> ribbon_width;
};
[[nodiscard]] WaterHere water_here(const WaterModel& m, const GroundField& field, float X, float Z);
// 5.3: 256 x 256 RGBA8, periodic.
[[nodiscard]] std::vector<std::uint8_t> water_normal_texture();

// --- Options and texts (8) ----------------------------------------------------------------

enum class AtWater : std::uint8_t { beach, river, lake, mouth, stream, join };
[[nodiscard]] std::optional<AtWater> parse_at_water(std::string_view v);
[[nodiscard]] const char* at_water_name(AtWater a) noexcept;
[[nodiscard]] bool parse_look_v3d11(std::string_view v);  // true for "water"
[[nodiscard]] std::optional<float> parse_water_time(std::string_view v);
[[nodiscard]] std::optional<float> parse_water_fade(std::string_view v);
[[nodiscard]] std::optional<bool> parse_water_glint_soft(std::string_view v);  // sharp false, soft true
[[nodiscard]] std::string look_v3d11_refusal(std::string_view v);
[[nodiscard]] std::string at_water_refusal(std::string_view v);
[[nodiscard]] std::string water_time_refusal(std::string_view v);
[[nodiscard]] std::string water_fade_refusal(std::string_view v);
[[nodiscard]] std::string water_glint_refusal(std::string_view v);
inline constexpr const char* AT_WATER_CONFLICT =
    "--at-water cannot be combined with --at, --at-forest, --at-peak, --at-marker, --at-wood or --at-corruption";

struct WaterPlace {
    int x = 0;
    int y = 0;
    float cam_x = 0.0f;  // metres
    float cam_z = 0.0f;
    float heading_deg = 0.0f;  // the preview's heading: 0 looks toward -Z
};
// 8.2; nullopt when the world has none.
[[nodiscard]] std::optional<WaterPlace> at_water_place(AtWater a, const WaterInputs& in, const WaterModel& m);
[[nodiscard]] std::string at_water_line(AtWater a, const std::optional<WaterPlace>& p);

[[nodiscard]] std::string water_status_text(const WaterModel& m);
inline constexpr const char* WATER_STATUS_V3D11 = "water: v3d11 look";
inline constexpr const char* WATER_STATUS_PAINTED = "water: rivers painted (ground detail off)";
// The HUD's addition of 8.3 ("" when none).
[[nodiscard]] std::string water_hud_text(std::optional<float> depth_m, std::string_view what,
                                         std::optional<float> ribbon_width_m);

}  // namespace unmapped::terrain
