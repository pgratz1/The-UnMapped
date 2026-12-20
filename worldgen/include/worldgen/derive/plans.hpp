#pragma once

// P6-08 settlement plans (spec docs/specs/p6-08-settlement-plans.md): the pure
// rules of the derivation stage `plans`. One plan per settlement that ever
// stood: a footprint of 16 rays (7), walls and gates (8), streets and bridges
// (9), a raster of 2 m points (10), the square and the landmark plots (11),
// districts (12), quays and landing stages (13), stored as outlines in integer
// plan units of one metre from the anchor cell's centre (4, 16).
//
// Determinism (19): integers only; floor division, rounding half up and the
// non-negative remainder written out; draws are history::draw of the two keys
// K_shape (stream 169) and K_lay (stream 170) with stored ids only; every
// choice is a total order ending in an index or an id; no unordered
// container; plans read only the pre-pass and their own raster, so they may be
// built on any number of threads and written in id order.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/data/content.hpp"
#include "worldgen/db/writer.hpp"

namespace worldgen::derive {

// --- 2: arithmetic ------------------------------------------------------------------------
[[nodiscard]] constexpr std::int64_t plan_div(std::int64_t a, std::int64_t b) noexcept {
    const std::int64_t q = a / b;
    return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q;
}
[[nodiscard]] constexpr std::int64_t plan_mod(std::int64_t a, std::int64_t b) noexcept {
    return a - plan_div(a, b) * b;
}
// rnd(a, n) = (2a + n) div (2n), n > 0: round half up.
[[nodiscard]] constexpr std::int64_t plan_rnd(std::int64_t a, std::int64_t n) noexcept {
    return plan_div(2 * a + n, 2 * n);
}
[[nodiscard]] std::int64_t plan_isqrt(std::int64_t v) noexcept;  // floor, 0 for v <= 0

struct PlanVec {
    std::int64_t x = 0, y = 0;
    friend bool operator==(const PlanVec&, const PlanVec&) = default;
};
[[nodiscard]] constexpr PlanVec operator+(PlanVec a, PlanVec b) noexcept { return {a.x + b.x, a.y + b.y}; }
[[nodiscard]] constexpr PlanVec operator-(PlanVec a, PlanVec b) noexcept { return {a.x - b.x, a.y - b.y}; }
[[nodiscard]] constexpr std::int64_t plan_cross(PlanVec a, PlanVec b) noexcept { return a.x * b.y - a.y * b.x; }
[[nodiscard]] constexpr std::int64_t plan_len2(PlanVec a) noexcept { return a.x * a.x + a.y * a.y; }

// D16: 16 directions, k = 0 north (-y), clockwise; unit vectors x 1024.
inline constexpr std::array<std::int64_t, 16> D16_DX = {0,     392,  724,  946,  1024, 946,  724,  392,
                                                        0,     -392, -724, -946, -1024, -946, -724, -392};
inline constexpr std::array<std::int64_t, 16> D16_DY = {-1024, -946, -724, -392, 0,    392,  724,  946,
                                                        1024,  946,  724,  392,  0,    -392, -724, -946};
// k mod 16 in 0..15.
[[nodiscard]] constexpr std::size_t plan_dir(std::int64_t k) noexcept {
    return static_cast<std::size_t>(plan_mod(k, 16));
}
// off(r, k) = (rnd(r dx_k, 1024), rnd(r dy_k, 1024)), k taken mod 16.
[[nodiscard]] PlanVec plan_off(std::int64_t r, std::int64_t k) noexcept;
// bearing(V), V != 0: the k maximising V.x dx_k + V.y dy_k, ties to the smaller
// k. The zero vector gives 0 (readings, impl notes).
[[nodiscard]] int plan_bearing(PlanVec v) noexcept;

// --- 14: the data kind plan_kit -------------------------------------------------------------
inline constexpr std::string_view PLAN_KIT_KIND = "plan_kit";
inline constexpr std::string_view PLAN_KIT_DIRECTORY = "plan_kits";
struct PlanKit {
    std::int64_t race = 0;  // race id (0 in a kit read from the data, before it is matched)
    std::string key;        // the race key
    std::int64_t size = 1000;
    std::array<std::int64_t, 16> ray{1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000,
                                     1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000};
    std::int64_t jitter = 0, max_grade = 400, above = 1000, weave = 0, ring = 0, grid = 0, street = 6;
    std::int64_t wall_kind = 0, walled = 0, wall_inset = 0, core = 350, home_use = 2, clear = 1000, thin = 32;
    std::int64_t square = 1000;
    std::int64_t lanes = 0;  // r3 (9.4): 0 none, else every n-th ray from the axis
    // P6-08b 12 (optional fields; the defaults are the absent values, which
    // give the 0.54.0 rule): house lots, civic uses, tunnels to halls below.
    std::int64_t lot_w = 0, lot_d = 12;
    std::array<std::int64_t, 6> civic{0, 0, 0, 0, 0, 0};
    std::int64_t tunnel = 0;
    // P6-08c 12 (optional fields; the defaults are the absent values, which
    // give the 0.55.0 rule).
    std::int64_t terrace_mm = 0, gate_only_mm = 0, gate_only_m = 8, court_m2k = 0, court_max = 950, galleries = 0,
                 arc = 0, arc_2 = 0, tunnel_loops = 0, trunk_gap_m = 0, trunk_m = 2, tower_every = 0, tower_m = 6,
                 grid_main = 0, veil_m = 0, veil_welcome_m = 0, lot_vary = 0, great = 0, great_m = 16;
    // P6-08c r4 12: the governing house's side, local guild halls, shop rows.
    std::int64_t gov_m = 12, guild_halls = 0, shops = 0;
    friend bool operator==(const PlanKit&, const PlanKit&) = default;
};
// The kit fields in file order (size, ray_0 .. ray_15, jitter, ..., square)
// with the loader's ranges. P6-08b: a field may be optional; its absent value
// is `absent`, which lies in the range, or (off) is a sentinel outside it that
// the meta reader also accepts.
struct PlanFieldSpec {
    std::string name;
    std::int64_t min = 0, max = 0;
    bool optional = false;
    std::int64_t absent = 0;
    bool off = false;
};
// The 33 fields of P6-08, then the 9 of P6-08b 12: lot_w, lot_d, civic_1 ..
// civic_6, tunnel; then the 19 of P6-08c 12 (terrace_mm .. great_m); then
// the 3 of P6-08c r4 (gov_m, guild_halls, shops).
inline constexpr std::size_t PLAN_KIT_FIELD_COUNT = 64;
[[nodiscard]] const std::array<PlanFieldSpec, PLAN_KIT_FIELD_COUNT>& plan_kit_fields();
[[nodiscard]] std::int64_t plan_kit_field(const PlanKit& k, std::size_t i) noexcept;
void set_plan_kit_field(PlanKit& k, std::size_t i, std::int64_t v) noexcept;
// The per-definition check plan_kit_values (grid 0 or 12 to 64; home_use 2, 6, 7
// or 8); nullopt when it passes.
[[nodiscard]] std::optional<std::string> plan_kit_values_problem(const PlanKit& k);
// The kits of the content, ascending race key (key set, race 0).
[[nodiscard]] std::vector<PlanKit> plan_kits_from(const data::ContentSet& content);
// The data check plan_kits_races: "plan_kit: no kit for race '<key>'" for every
// race definition (ascending key) without a kit.
[[nodiscard]] std::vector<std::string> plan_kits_races_problems(const data::ContentSet& content);

// --- 15: tuning derive.plans ------------------------------------------------------------------
inline constexpr int PLAN_KINDS = 5;  // hamlet, village, town, city, fortress
struct PlansTuning {
    std::array<std::int64_t, PLAN_KINDS> r_min{16, 25, 50, 90, 30}, r_max{28, 46, 92, 140, 56};
    std::int64_t area_m2 = 8, ray_cap = 1080, gap_m = 4, step_m = 8;
    std::array<std::int64_t, PLAN_KINDS> sectors{0, 4, 4, 8, 4};
    std::array<std::int64_t, PLAN_KINDS> square{0, 12, 20, 30, 16}, seat{12, 16, 24, 32, 24};
    std::int64_t temple_m = 16, guild_m = 12, order_m = 16, library_m = 12;
    std::array<std::int64_t, 3> slot{250, 450, 650};
    std::int64_t wall_m = 3, ring_min_m = 30, grid_min_run = 4, reach_m = 64;
    std::array<std::int64_t, 11> river_hw{1400, 2000, 2850, 4000, 5650, 8000, 11300, 16000, 22650, 32000, 32000};
    std::array<std::int64_t, 3> decay_years{100, 500, 1500};
    std::array<std::int64_t, 4> decay_inner{1000, 500, 0, 0}, decay_outer{1000, 700, 300, 0};
    std::int64_t floor_walled = 1;
    // r3 (L-P5 to L-P10): 8.1, 9.1, 7.3, 9.2, 11.2.
    std::array<std::int64_t, PLAN_KINDS> gates_min{0, 2, 3, 4, 2};
    std::int64_t river_step_mm = 5000, turn_mm = 300, straight_m = 24, spike = 1350, grid_river_stop = 1,
                 landmark_search = 1;
    // P6-08b 13 (optional fields; the defaults are the absent values, which
    // give the 0.54.0 rule). gate_shore_m absent is 16 (4.2: the 0.54.0 point
    // test at 16 m alone; integration R-8).
    std::int64_t frontage = 0, front_m = 3, front_step_m = 4, access_max_m = 0;
    std::array<std::int64_t, PLAN_KINDS> square_floor{0, 0, 0, 0, 0}, civic{0, 0, 0, 0, 0};
    // market_m, hall_m, inn_m, well_m, smithy_m, granary_m, wayshrine_m (uses 17 to 23)
    std::array<std::int64_t, 7> civic_m{6, 6, 6, 6, 6, 6, 6};
    std::int64_t sliver_permille = 0, centre_step_m = 16, centre_max_m = 48, gate_shore_m = 16, lot_run_max = 8;
    // P6-08c 13 (optional; absent gives the 0.55.0 rule).
    std::int64_t terrace_max = 0, trunk_keep = 0;
    // shrine_m, sanctum_m, harbour_m, mine_m, chapter_m (uses 24, 25, 26, 28, 29)
    std::array<std::int64_t, 5> more_m{6, 6, 6, 6, 6};
    std::int64_t chapter_max = 0;
    std::array<std::int64_t, PLAN_KINDS> great{0, 0, 0, 0, 0};
    std::int64_t seat_near_permille = 0, needle_permille = 0, needle_floor_m = 16, dwelling_floor = 0;
    // P6-08c r4 13: governing houses, local guild halls, shop rows.
    std::array<std::int64_t, PLAN_KINDS> gov{0, 0, 0, 0, 0}, guild_halls{0, 0, 0, 0, 0},
        guild_halls_max{0, 0, 0, 0, 0};
    std::int64_t guild_hall_pop = 3000, guild_hall_m = 6, shop_m = 0;
    std::array<std::int64_t, PLAN_KINDS> shops{0, 0, 0, 0, 0};
    // P6-08c r5 13 (10.16): the sliver test and its ladder; absent (0) gives the r4 plan.
    std::int64_t sliver_fill_permille = 0;
    std::array<std::int64_t, PLAN_KINDS> sliver_across{0, 0, 0, 0, 0};
    std::int64_t sliver_move_max_m = 0, sliver_grade_max = 0, sliver_old_ruins = 0, sliver_floor_permille = 0;
    friend bool operator==(const PlansTuning&, const PlansTuning&) = default;
};
// 15: the fields in the table's order (r_min_<kind>, r_max_<kind> per kind,
// area_m2, ray_cap, gap_m, step_m, sectors_<kind>, square_<kind>,
// seat_<kind>, temple_m .. library_m, slot_1 .. slot_3, wall_m, ring_min_m,
// grid_min_run, reach_m, river_hw_1 .. _11, decay_years_1 .. _3,
// decay_inner_1 .. _4, decay_outer_1 .. _4, floor_walled, then the r3 fields
// gates_min_<kind>, river_step_mm, turn_mm, straight_m, spike,
// grid_river_stop, landmark_search): 74 fields; then P6-08b 13: frontage,
// front_m, front_step_m, access_max_m, square_floor_<kind>, civic_<kind>,
// market_m .. wayshrine_m, sliver_permille, centre_step_m, centre_max_m,
// gate_shore_m, lot_run_max: 100 fields; then P6-08c 13: terrace_max,
// trunk_keep, shrine_m, sanctum_m, harbour_m, mine_m, chapter_m, chapter_max,
// great_<kind>, seat_near_permille, needle_permille, needle_floor_m,
// dwelling_floor: 117 fields; then P6-08c r4 13: gov_<kind>,
// guild_halls_<kind>, guild_halls_max_<kind>, guild_hall_pop, guild_hall_m,
// shop_m, shops_<kind>: 140 fields; then P6-08c r5 13: sliver_fill_permille,
// sliver_across_<kind>, sliver_move_max_m, sliver_grade_max, sliver_old_ruins,
// sliver_floor_permille: 150 fields.
inline constexpr std::size_t PLANS_FIELD_COUNT = 150;
[[nodiscard]] const std::array<PlanFieldSpec, PLANS_FIELD_COUNT>& plans_fields();
[[nodiscard]] std::int64_t plans_field(const PlansTuning& t, std::size_t k) noexcept;
void set_plans_field(PlansTuning& t, std::size_t k, std::int64_t v) noexcept;
// 15: the data check plans_order (every failing message joined by "; ") and the
// value check of sectors_<kind> (0, 4 or 8).
[[nodiscard]] std::optional<std::string> plans_order_problem(const PlansTuning& t);
[[nodiscard]] std::optional<std::string> plans_values_problem(const PlansTuning& t);
// The definition derive.plans of the content; FatalError when absent.
[[nodiscard]] PlansTuning plans_tuning_from(const data::ContentSet& content);

// 16: meta keys "plans.<field>" and the four counters.
inline constexpr std::string_view PLANS_META_PREFIX = "plans.";
inline constexpr std::string_view PLANS_META_EMPTY = "plans.empty";
inline constexpr std::string_view PLANS_META_UNPLACED = "plans.landmarks_unplaced";
inline constexpr std::string_view PLANS_META_FLOOR = "plans.floor_applied";
inline constexpr std::string_view PLANS_META_RAYS_CUT = "plans.rays_cut";
// P6-08b 13: the five new counters.
inline constexpr std::string_view PLANS_META_RECENTRED = "plans.recentred";
inline constexpr std::string_view PLANS_META_BY_ACCESS = "plans.landmarks_by_access";
inline constexpr std::string_view PLANS_META_UNREACHED = "plans.landmarks_unreached";
inline constexpr std::string_view PLANS_META_CIVIC_UNPLACED = "plans.civic_unplaced";
inline constexpr std::string_view PLANS_META_FLOOR_MISSED = "plans.floor_missed";
// P6-08c 13: the four new counters.
inline constexpr std::string_view PLANS_META_GATE_ONLY = "plans.gate_only";
inline constexpr std::string_view PLANS_META_NEEDLE_CAPPED = "plans.needle_capped";
inline constexpr std::string_view PLANS_META_GREAT_MISSED = "plans.great_missed";
inline constexpr std::string_view PLANS_META_DWELLING_MISSED = "plans.dwelling_missed";
// P6-08c r4 13: three more counters; and lead ruling L-C9: plans whose needle
// cap was undone because it put the anchor outside the footprint.
inline constexpr std::string_view PLANS_META_GOV_MISSED = "plans.gov_missed";
inline constexpr std::string_view PLANS_META_GUILD_HALL_UNPLACED = "plans.guild_hall_unplaced";
inline constexpr std::string_view PLANS_META_SHOP_MISSED = "plans.shop_missed";
inline constexpr std::string_view PLANS_META_NEEDLE_UNDONE = "plans.needle_undone";
// P6-08c r5 10.16.6: the plans per value of site_plan.sliver 1 to 5.
inline constexpr std::string_view PLANS_META_SLIVER_MOVED = "plans.sliver_moved";
inline constexpr std::string_view PLANS_META_SLIVER_STEEP = "plans.sliver_steep";
inline constexpr std::string_view PLANS_META_SLIVER_RUIN = "plans.sliver_ruin";
inline constexpr std::string_view PLANS_META_SLIVER_FORCED = "plans.sliver_forced";
inline constexpr std::string_view PLANS_META_SLIVER_FAILED = "plans.sliver_failed";
inline constexpr std::size_t PLANS_COUNTER_COUNT = 22;
[[nodiscard]] std::string plans_meta_key(std::size_t k);
struct PlansCounters {
    std::int64_t empty = 0, landmarks_unplaced = 0, floor_applied = 0, rays_cut = 0;
    std::int64_t recentred = 0, landmarks_by_access = 0, landmarks_unreached = 0, civic_unplaced = 0,
                 floor_missed = 0;
    std::int64_t gate_only = 0, needle_capped = 0, great_missed = 0, dwelling_missed = 0;  // P6-08c
    std::int64_t gov_missed = 0, guild_hall_unplaced = 0, shop_missed = 0, needle_undone = 0;  // r4, L-C9
    std::array<std::int64_t, 5> sliver{};  // r5: plans with site_plan.sliver 1 .. 5 (moved, steep, ruin, forced, failed)
    friend bool operator==(const PlansCounters&, const PlansCounters&) = default;
};
struct PlansMeta {
    PlansTuning tuning;
    PlansCounters counters;
    std::optional<std::string> bad_key;  // first missing or invalid key
    // P6-08b 9 (A1): the tuning read from meta fails plans_order or
    // plans_values; PL6 then gives "meta differs" before PL7 runs.
    bool tuning_bad = false;
    // P6-08c 17 (integration): a counter key missing or not valid; PL6 gives "meta differs" (a tuning key missing or
    // not valid sets tuning_bad, PL0's "meta differs").
    bool counters_bad = false;
};
// meta(key) gives the text, nullopt when absent.
template <class MetaFn>
[[nodiscard]] PlansMeta plans_tuning_from_meta(const MetaFn& meta);

// --- 16: codes ------------------------------------------------------------------------------
inline constexpr std::int64_t PLAN_OWNER_SETTLEMENT = 4;
inline constexpr std::int64_t PLAN_UNIT_MM = 1000;
inline constexpr int PART_FOOTPRINT = 1, PART_SURFACE = 2, PART_WALL = 3, PART_GATE = 4, PART_STREET = 5,
                     PART_BRIDGE = 6, PART_PLOT = 7, PART_DISTRICT = 8, PART_QUAY = 9, PART_LANDING = 10;
inline constexpr int STREET_MAIN = 1, STREET_RING = 2, STREET_GRID = 3, STREET_QUAY = 4, STREET_LANE = 5;
inline constexpr int GATE_TRAIL = 1, GATE_ROAD = 2, GATE_FIELD = 3;
inline constexpr int PLOT_SQUARE = 10, PLOT_SEAT = 11, PLOT_TEMPLE = 12, PLOT_GUILD = 13, PLOT_ORDER = 14,
                     PLOT_LIBRARY = 15, PLOT_BURIAL = 16;
// P6-08b 14: street use 6 access lane; plot uses 17 to 23 (civic); part kinds
// 11 tunnel (use 1 hall tunnel) and 12 lot row (use = the number of lots).
inline constexpr int STREET_ACCESS = 6;
inline constexpr int PLOT_MARKET = 17, PLOT_HALL = 18, PLOT_INN = 19, PLOT_WELL = 20, PLOT_SMITHY = 21,
                     PLOT_GRANARY = 22, PLOT_WAYSHRINE = 23;
inline constexpr int PART_TUNNEL = 11, PART_LOT_ROW = 12;
inline constexpr int TUNNEL_HALL = 1;
// P6-08c 14: street use 7 arc; plot uses 24 to 30; tunnel uses 2 loop and 3
// gallery; part kinds 13 terrace, 14 trunk ring, 15 tower (uses 1 wall tower,
// 2 gate tower).
inline constexpr int STREET_ARC = 7;
inline constexpr int PLOT_SHRINE = 24, PLOT_SANCTUM = 25, PLOT_HARBOUR = 26, PLOT_OLD_SEAT = 27, PLOT_MINE = 28,
                     PLOT_CHAPTER = 29, PLOT_GREAT = 30;
// P6-08c r4 14: plot uses 31 governing house and 32 guild hall; a lot row of
// width 1 is a shop row; site_plan.form 0 none, 1 hill, 2 mountain.
inline constexpr int PLOT_GOV = 31, PLOT_GUILD_HALL = 32;
// P6-08c r5 10.16: street use 8 link (and bridge use 8); site_plan.sliver values.
inline constexpr int STREET_LINK = 8;
inline constexpr int SLIVER_NONE = 0, SLIVER_MOVED = 1, SLIVER_STEEP = 2, SLIVER_RUIN = 3, SLIVER_FORCED = 4,
                     SLIVER_FAILED = 5;
inline constexpr int FORM_NONE = 0, FORM_HILL = 1, FORM_MOUNTAIN = 2;
inline constexpr int TUNNEL_LOOP = 2, TUNNEL_GALLERY = 3;
inline constexpr int PART_TERRACE = 13, PART_TRUNK = 14, PART_TOWER = 15;
inline constexpr int TOWER_WALL = 1, TOWER_GATE = 2;
inline constexpr int DISTRICT_OLD_TOWN = 1, DISTRICT_HOMES = 2, DISTRICT_CRAFT = 3, DISTRICT_KEEP = 5,
                     DISTRICT_BELOW = 6, DISTRICT_GROVE = 7, DISTRICT_WARREN = 8;
// True when use is valid for the part kind (16's table, with P6-08b 14; a lot
// row's use is checked against plans.lot_run_max by PL3, here only >= 1).
[[nodiscard]] bool plan_use_valid(int kind, int use) noexcept;

// --- P6-08b 2 and 3: fill, within, fronting --------------------------------------------------
// fill(C) of a 16-point footprint v about c with nominal radius r_s, per
// mille of the disc (a full 16-gon 974); 1000 when r_s = 0.
[[nodiscard]] std::int64_t plan_fill(PlanVec c, std::span<const PlanVec> v, std::int64_t r_s) noexcept;
// P6-08c r5 10.16.1: the sliver test of a 16-point footprint v about c: fill(C), across = the narrowest width
// min over k = 0..7 of isqrt(|V_k - V_{k+8}|^2), need = min(across_kind, r_s); passes when fill >= fill_min and
// across >= need.
struct PlanSliverMeasure {
    std::int64_t fill = 0, across = 0, need = 0;
    bool passes = false;
};
[[nodiscard]] PlanSliverMeasure plan_sliver_test(std::span<const PlanVec, 16> v, PlanVec c, std::int64_t r_s,
                                                 std::int64_t across_kind, std::int64_t fill_min) noexcept;
// P within D of the segment (A, B), 2D = n.
[[nodiscard]] bool plan_within(PlanVec p, PlanVec a, PlanVec b, std::int64_t n) noexcept;
// P within D of the closed polygon `poly` (some side).
[[nodiscard]] bool plan_within_polygon(PlanVec p, std::span<const PlanVec> poly, std::int64_t n) noexcept;
// The closed test of P6-08 10 (3) for a quadrilateral, orientation from its
// first three corners.
[[nodiscard]] bool plan_in_quad(std::span<const PlanVec> q, PlanVec p) noexcept;
// Strictly inside (2): in the closed quadrilateral and not within 1.5 of its boundary.
[[nodiscard]] bool plan_strictly_inside(std::span<const PlanVec> q, PlanVec p) noexcept;
// 3: some sample of a line of width `width` within (width + 2 front_m)/2 of
// the quadrilateral's boundary. The street-clear half of fronting (no sample
// of any street piece strictly inside the quadrilateral) is the caller's.
[[nodiscard]] bool plan_fronts_line(std::span<const PlanVec> quad, std::span<const PlanVec> samples,
                                    std::int64_t width, std::int64_t front_m) noexcept;
// 3: the quadrilateral and the square within front_m of each other.
[[nodiscard]] bool plan_fronts_square(std::span<const PlanVec> quad, std::span<const PlanVec> square,
                                      std::int64_t front_m) noexcept;
// 2 (P6-08 8): the samples of a polyline.
[[nodiscard]] std::vector<PlanVec> plan_samples(std::span<const PlanVec> points);
// One part of a plan as the fronting test of 3 reads it (parts in seq order,
// index = seq - 1); `below` for a plot whose corners are not all built.
struct PlanShape {
    int kind = 0, use = 0;
    std::int64_t width = 0, ref = 0;
    std::vector<PlanVec> points;
    bool below = false;
};
enum class PlanReach { none, direct, access, tunnel };
// 3: how the plot parts[plot] fronts: direct (a street of its class or the
// square), by an access lane, by a tunnel chain to C, or not at all. The
// square and the burial ground are exempt and give direct.
[[nodiscard]] PlanReach plan_plot_reach(std::span<const PlanShape> parts, std::size_t plot, PlanVec c,
                                        std::int64_t front_m);
// 8 and 9.3 (P6-08b 9 A2): the runs of a line with every sample bad removed,
// as the stage splits walls and streets; a test seam. all_bad false: no sample
// is bad, so the points come back unchanged.
[[nodiscard]] std::vector<std::vector<PlanVec>> plan_split_runs(const std::vector<PlanVec>& points, bool closed,
                                                                bool all_bad);
// 9 (A4): the history's end year E from the meta key history_end_year (P6-05
// L-K3); nullopt when missing or not canonical. The one reader of E for the
// stage and PlanIndex::load.
template <class MetaFn>
[[nodiscard]] std::optional<std::int64_t> plans_end_year(const MetaFn& meta);

// --- 4: point blobs -------------------------------------------------------------------------
[[nodiscard]] std::vector<std::uint8_t> encode_plan_points(std::span<const PlanVec> points);
// nullopt for a blob that is not canonical (non-minimal varint, trailing
// bytes, truncated, or a value outside int32); n = 0 gives an empty list.
[[nodiscard]] std::optional<std::vector<PlanVec>> decode_plan_points(std::span<const std::uint8_t> blob);

// --- 6: ground at sub-cell points -------------------------------------------------------------
struct PlanGround {
    std::int64_t n = 0;
    std::span<const std::int16_t> elevation;
    std::span<const std::uint8_t> water, river, flow_dir;
    std::array<std::int64_t, 11> river_hw{};
};
[[nodiscard]] std::int64_t plan_height_mm(const PlanGround& g, std::int64_t x, std::int64_t y) noexcept;
[[nodiscard]] bool plan_open_water(const PlanGround& g, std::int64_t x, std::int64_t y) noexcept;
// A channel of spec 6: a river cell's centre a, its downstream neighbour's
// centre b and the half width hw (mm).
struct PlanChannel {
    PlanVec a;
    PlanVec b;
    std::int64_t hw = 0;
};
// The channels of the 7 x 7 cells around cell (cx, cy), in (y, x) order.
void plan_river_channels(const PlanGround& g, std::int64_t cx, std::int64_t cy, std::vector<PlanChannel>& out);
[[nodiscard]] bool plan_on_channel(const PlanChannel& ch, std::int64_t x, std::int64_t y) noexcept;
[[nodiscard]] bool plan_river(const PlanGround& g, std::int64_t x, std::int64_t y) noexcept;
[[nodiscard]] bool plan_wet(const PlanGround& g, std::int64_t x, std::int64_t y) noexcept;

// --- inputs of every plan -------------------------------------------------------------------
// A road of RoadIndex, the fields the plans read (P6-03 10, P6-06a 2.7).
struct PlanRoad {
    std::int64_t id = 0;
    int kind = 0, width = 0, trace = 0;
    std::int64_t from_settlement = 0, to_settlement = 0, built_year = 0;
    std::optional<std::int64_t> ended_year;
    std::vector<std::int32_t> cells;                      // cell indices, from the from-end
    std::optional<std::array<std::int32_t, 4>> ferry;     // landing_a, first_water, last_water, landing_b
};
// The roads of table road as the plans read them, through RoadIndex (one
// reader of chains and ferries). FatalError on a bad chain.
[[nodiscard]] std::vector<PlanRoad> plan_roads_from(std::span<const db::RoadTableRow> rows, std::int64_t n,
                                                    std::span<const std::uint8_t> water);
struct PlanInputs {
    std::uint64_t seed = 0;
    std::int64_t n = 0;
    std::int64_t end_year = 0;  // E
    PlanGround ground;
    PlansTuning tuning;
    std::vector<PlanKit> kits;  // by race id, ascending (race set)
    std::span<const db::RaceRow> races;
    std::span<const db::SettlementRow> settlements;            // ascending id
    std::span<const db::SettlementCensusRow> census;           // (settlement, year) ascending
    std::span<const db::SettlementRaceRow> settlement_races;   // key order
    std::span<const db::CivilizationRow> civilizations;        // ascending id
    std::span<const db::SiteRow> sites;                        // history's table site, ascending id
    std::span<const db::DerivedSiteRow> derived_sites;         // ascending id
    std::vector<PlanRoad> roads;                               // ascending id
    std::span<const std::uint16_t> rock_layer;                 // n * n
    std::vector<std::int64_t> rock_type;                       // by district id - 1
    // (settlement, first tomb of its burial ground), ascending settlement
    // (P6-04 6.5: the ruler tombs whose settlement is s, the smallest id).
    std::vector<std::pair<std::int64_t, std::int64_t>> burial_first;
    // P6-08c 10.7: the relation and faction rows (chapter houses), key order.
    std::span<const db::RelationRow> relations;
    std::span<const db::FactionRow> factions;  // ascending id
    // P6-08c r5 10.16.2: the region layer (P1-06), n * n; empty with no regions (every cell region 0).
    std::span<const std::uint16_t> region_layer;
};

// The settlement facts of 2 and the pre-pass of 5 for one plan.
struct PlanSettlement {
    std::int64_t id = 0, plan = 0;            // settlement id, plan id
    std::int64_t x = 0, y = 0;                // anchor cell
    std::int64_t year = 0, kind = 0, population = 0, owner = 0;
    std::int64_t founder_race = 0, owner_race = 0;  // F_s, W_s
    bool standing = false;
    std::vector<std::pair<std::int64_t, std::int64_t>> shares;  // (race, share), share order
    std::int64_t r = 0, rcap = 0;  // R_s, Rcap_s
    bool walled = false;
    // P6-08c r5 10.16.2: the settlement's founding and ruin years (old ruins).
    std::int64_t founded_year = 0;
    std::optional<std::int64_t> ruined_year;
};
struct PlanPrepass {
    std::vector<PlanSettlement> plans;  // ascending id; plan id = index + 1
    std::int64_t floor_applied = 0;  // the counter plans.floor_applied (5.3)
    // (cell, settlement) of every site but battlefields, ascending.
    std::vector<std::pair<std::int64_t, std::int64_t>> reserved;
};
[[nodiscard]] PlanPrepass plans_prepass(const PlanInputs& in);

struct PlanResult {
    db::SitePlanRow row;
    std::vector<db::PlanPartRow> parts;  // seq order
    bool empty = false;
    std::int64_t rays_cut = 0, unplaced = 0;
    // P6-08b counters of this plan (13).
    std::int64_t recentred = 0, by_access = 0, unreached = 0, civic_unplaced = 0, floor_missed = 0;
    // P6-08c counters of this plan (13).
    std::int64_t gate_only = 0, needle_capped = 0, great_missed = 0, dwelling_missed = 0;
    std::int64_t gov_missed = 0, guild_hall_unplaced = 0, shop_missed = 0, needle_undone = 0;  // r4, L-C9
    // r5 10.16: the plan's sliver value (also row.sliver), 0 to 5.
    std::int64_t sliver = 0;
    // r3 diagnostics (25 PN13), not stored: lanes started and kept or dropped
    // (short: the length rule; blind: a ring kit's lane that met no street),
    // grid runs ended by a river (L-P7), a plan emptied by spikes (L-P9).
    std::int64_t lanes_kept = 0, lanes_short = 0, lanes_blind = 0, grid_river_stops = 0;
    bool spike_emptied = false;
};
// The diagnostics of PlanResult summed by kit (in.kits order), not stored.
struct PlansStats {
    std::vector<std::int64_t> kit_race, lanes_kept, lanes_short, lanes_blind;
    std::int64_t grid_river_stops = 0, spike_emptied = 0, plans_with_cut = 0;
};
// 7 to 13: plan k of the pre-pass (index into pre.plans).
[[nodiscard]] PlanResult plan_for(const PlanInputs& in, const PlanPrepass& pre, std::size_t k);

struct PlansOutput {
    std::vector<db::PlanKitRow> kits;  // one per race row with a kit, ascending race id
    std::vector<PlanResult> plans;     // ascending id
    PlansCounters counters;
    PlansStats stats;
};
// Every plan, on up to `threads` threads; the output does not depend on it.
[[nodiscard]] PlansOutput derive_plans(const PlanInputs& in, std::uint32_t threads = 1);
// The kit echo rows (16) of the kits matched to race rows.
[[nodiscard]] std::vector<db::PlanKitRow> plan_kit_rows(std::span<const PlanKit> kits,
                                                        std::span<const db::RaceRow> races);
// Kits back from kit rows (PL7); nullopt when a rays blob is not 32 bytes.
[[nodiscard]] std::optional<std::vector<PlanKit>> plan_kits_from_rows(std::span<const db::PlanKitRow> rows);
// Kits of the data matched to race rows by key (race set), ascending race id.
[[nodiscard]] std::vector<PlanKit> plan_kits_for_races(std::span<const PlanKit> kits,
                                                       std::span<const db::RaceRow> races);

// --- 18: reader checks PL0 to PL7 -------------------------------------------------------------
struct PlanCheckWorld {
    bool plans_ran = false;
    PlansMeta meta;              // when plans_ran
    const PlanInputs* inputs = nullptr;  // when plans_ran (PL2, PL5, PL7)
    // P6-08b PL0 (A4): the history tables' end year; when set it must equal
    // inputs->end_year (read through plans_end_year).
    std::optional<std::int64_t> history_end_year;
    // P6-08c 17 (L-B14): PL7, the recomputation, runs only when set
    // (PlanIndex::verify); PlanIndex::load runs PL0 to PL6.
    bool recompute = true;
};
[[nodiscard]] std::optional<std::string> plan_tables_problem(std::span<const db::PlanKitRow> kits,
                                                             std::span<const db::SitePlanRow> plans,
                                                             std::span<const db::PlanPartRow> parts,
                                                             const PlanCheckWorld& world,
                                                             PlansStats* stats = nullptr);  // PL7's diagnostics

// --- P6-08c 16: the grid seam (a test seam; the stage does not call it) ------------------------
// The one plan of a hand grid: the facts of the reference's grid format,
// owned. settlement names the settlement whose plan is built; every other
// settlement row is a neighbour for the pre-pass.
struct PlanGrid {
    std::uint64_t seed = 0;
    std::int64_t n = 0;
    std::int64_t end_year = 0;
    std::vector<std::int16_t> elevation;
    std::vector<std::uint8_t> water, river, flow_dir;
    PlansTuning tuning;
    std::vector<PlanKit> kits;  // matched to races (race set), ascending race id
    std::vector<db::RaceRow> races;
    std::vector<db::SettlementRow> settlements;
    std::vector<db::SettlementCensusRow> census;
    std::vector<db::SettlementRaceRow> settlement_races;
    std::vector<db::CivilizationRow> civilizations;
    std::vector<db::SiteRow> sites;
    std::vector<db::DerivedSiteRow> derived_sites;
    std::vector<PlanRoad> roads;
    std::vector<std::uint16_t> rock_layer;  // empty: no districts
    std::vector<std::int64_t> rock_type;
    std::vector<std::pair<std::int64_t, std::int64_t>> burial_first;
    std::vector<db::RelationRow> relations;
    std::vector<db::FactionRow> factions;
    std::int64_t settlement = 0;
    std::vector<std::uint16_t> region_layer;  // r5: empty, every cell region 0
};
struct PlanGridResult {
    bool found = false;  // the settlement has a plan (it ever stood)
    db::SitePlanRow row;
    std::vector<db::PlanPartRow> parts;
    PlansCounters counters;  // of this plan alone (floor_applied of the pre-pass)
};
[[nodiscard]] PlanGridResult derive_plan_on_grid(const PlanGrid& grid);

// --- template definition ----------------------------------------------------------------------
namespace plans_detail {
[[nodiscard]] std::optional<std::int64_t> parse_canonical_i64(const std::optional<std::string>& text);
}

template <class MetaFn>
PlansMeta plans_tuning_from_meta(const MetaFn& meta) {
    PlansMeta r;
    for (std::size_t k = 0; k < PLANS_FIELD_COUNT; ++k) {
        const std::string key = plans_meta_key(k);
        const std::optional<std::int64_t> v = plans_detail::parse_canonical_i64(meta(key));
        const PlanFieldSpec& f = plans_fields()[k];
        if (!v) {
            if (!r.bad_key) {
                r.bad_key = key;
            }
            r.tuning_bad = true;   // P6-08c 17: PL0 "meta differs" (integration)
            continue;
        }
        if ((*v < f.min || *v > f.max) && !(f.off && *v == f.absent)) {
            r.tuning_bad = true;   // P6-08b PL6: a value out of range is `meta differs`
        }
        set_plans_field(r.tuning, k, *v);
    }
    const std::string keys[PLANS_COUNTER_COUNT] = {
        std::string(PLANS_META_EMPTY),       std::string(PLANS_META_UNPLACED),   std::string(PLANS_META_FLOOR),
        std::string(PLANS_META_RAYS_CUT),    std::string(PLANS_META_RECENTRED),  std::string(PLANS_META_BY_ACCESS),
        std::string(PLANS_META_UNREACHED),   std::string(PLANS_META_CIVIC_UNPLACED),
        std::string(PLANS_META_FLOOR_MISSED), std::string(PLANS_META_GATE_ONLY),
        std::string(PLANS_META_NEEDLE_CAPPED), std::string(PLANS_META_GREAT_MISSED),
        std::string(PLANS_META_DWELLING_MISSED), std::string(PLANS_META_GOV_MISSED),
        std::string(PLANS_META_GUILD_HALL_UNPLACED), std::string(PLANS_META_SHOP_MISSED),
        std::string(PLANS_META_NEEDLE_UNDONE), std::string(PLANS_META_SLIVER_MOVED),
        std::string(PLANS_META_SLIVER_STEEP), std::string(PLANS_META_SLIVER_RUIN),
        std::string(PLANS_META_SLIVER_FORCED), std::string(PLANS_META_SLIVER_FAILED)};
    std::int64_t* out[PLANS_COUNTER_COUNT] = {
        &r.counters.empty,     &r.counters.landmarks_unplaced,  &r.counters.floor_applied,
        &r.counters.rays_cut,  &r.counters.recentred,           &r.counters.landmarks_by_access,
        &r.counters.landmarks_unreached, &r.counters.civic_unplaced, &r.counters.floor_missed,
        &r.counters.gate_only, &r.counters.needle_capped, &r.counters.great_missed, &r.counters.dwelling_missed,
        &r.counters.gov_missed, &r.counters.guild_hall_unplaced, &r.counters.shop_missed,
        &r.counters.needle_undone, &r.counters.sliver[0], &r.counters.sliver[1], &r.counters.sliver[2],
        &r.counters.sliver[3], &r.counters.sliver[4]};
    for (std::size_t i = 0; i < PLANS_COUNTER_COUNT; ++i) {
        const std::optional<std::int64_t> v = plans_detail::parse_canonical_i64(meta(keys[i]));
        if (!v || *v < 0 || (i == 2 && *v > 1)) {
            if (!r.bad_key) {
                r.bad_key = keys[i];
            }
            r.counters_bad = true;   // P6-08c 17: PL6 "meta differs" (integration)
            continue;
        }
        *out[i] = *v;
    }
    r.tuning_bad = r.tuning_bad || plans_order_problem(r.tuning).has_value() || plans_values_problem(r.tuning).has_value();
    return r;
}

template <class MetaFn>
std::optional<std::int64_t> plans_end_year(const MetaFn& meta) {
    return plans_detail::parse_canonical_i64(meta(std::string("history_end_year")));
}

}  // namespace worldgen::derive
