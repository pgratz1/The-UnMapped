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
    friend bool operator==(const PlanKit&, const PlanKit&) = default;
};
// The kit fields in file order (size, ray_0 .. ray_15, jitter, ..., square)
// with the loader's ranges.
struct PlanFieldSpec {
    std::string name;
    std::int64_t min = 0, max = 0;
};
inline constexpr std::size_t PLAN_KIT_FIELD_COUNT = 33;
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
    friend bool operator==(const PlansTuning&, const PlansTuning&) = default;
};
// 15: the fields in the table's order (r_min_<kind>, r_max_<kind> per kind,
// area_m2, ray_cap, gap_m, step_m, sectors_<kind>, square_<kind>,
// seat_<kind>, temple_m .. library_m, slot_1 .. slot_3, wall_m, ring_min_m,
// grid_min_run, reach_m, river_hw_1 .. _11, decay_years_1 .. _3,
// decay_inner_1 .. _4, decay_outer_1 .. _4, floor_walled, then the r3 fields
// gates_min_<kind>, river_step_mm, turn_mm, straight_m, spike,
// grid_river_stop, landmark_search): 74 fields.
inline constexpr std::size_t PLANS_FIELD_COUNT = 74;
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
[[nodiscard]] std::string plans_meta_key(std::size_t k);
struct PlansCounters {
    std::int64_t empty = 0, landmarks_unplaced = 0, floor_applied = 0, rays_cut = 0;
    friend bool operator==(const PlansCounters&, const PlansCounters&) = default;
};
struct PlansMeta {
    PlansTuning tuning;
    PlansCounters counters;
    std::optional<std::string> bad_key;  // first missing or invalid key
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
inline constexpr int DISTRICT_OLD_TOWN = 1, DISTRICT_HOMES = 2, DISTRICT_CRAFT = 3, DISTRICT_KEEP = 5,
                     DISTRICT_BELOW = 6, DISTRICT_GROVE = 7, DISTRICT_WARREN = 8;
// True when use is valid for the part kind (16's table).
[[nodiscard]] bool plan_use_valid(int kind, int use) noexcept;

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
};
[[nodiscard]] std::optional<std::string> plan_tables_problem(std::span<const db::PlanKitRow> kits,
                                                             std::span<const db::SitePlanRow> plans,
                                                             std::span<const db::PlanPartRow> parts,
                                                             const PlanCheckWorld& world,
                                                             PlansStats* stats = nullptr);  // PL7's diagnostics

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
        if (!v || *v < plans_fields()[k].min || *v > plans_fields()[k].max) {
            r.bad_key = key;
            return r;
        }
        set_plans_field(r.tuning, k, *v);
    }
    const std::string keys[4] = {std::string(PLANS_META_EMPTY), std::string(PLANS_META_UNPLACED),
                                 std::string(PLANS_META_FLOOR), std::string(PLANS_META_RAYS_CUT)};
    std::int64_t* out[4] = {&r.counters.empty, &r.counters.landmarks_unplaced, &r.counters.floor_applied,
                            &r.counters.rays_cut};
    for (int i = 0; i < 4; ++i) {
        const std::optional<std::int64_t> v = plans_detail::parse_canonical_i64(meta(keys[i]));
        if (!v || *v < 0 || (i == 2 && *v > 1)) {
            r.bad_key = keys[i];
            return r;
        }
        *out[i] = *v;
    }
    return r;
}

}  // namespace worldgen::derive
