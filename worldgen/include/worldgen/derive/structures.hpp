#pragma once

// P6-09 site plans (spec docs/specs/p6-09-site-plans.md; generator 0.59.0,
// schema 35) with P6-09d richer holds (docs/specs/p6-09d-richer-holds.md;
// generator 0.60.0): the pure rules of the derivation stage `structures`. A
// structure is the stored plan of a built place that is not a settlement:
// its entrance on real ground, its levels, rooms, links and the room of every
// inhabitant, prize, book, chronicle, seal and burial of the earlier tables.
//
// Integers only. Keyed draws only (streams 181 to 184); no sequential
// generator, no unordered container. Everything here is a function of
// StructureInputs, which the stage fills from the run and the reader fills
// from a world file, so both give the same rows (check ST14).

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
#include "worldgen/derive/plans.hpp"
#include "worldgen/history/draw.hpp"

namespace worldgen::derive {

// --- constants and codes (17.2) -----------------------------------------------------------
inline constexpr std::int64_t STRUCTURE_STEP_M = 2;
inline constexpr std::int64_t STRUCTURE_UNIT = 1000;
inline constexpr std::int64_t STRUCTURE_LEVELS_MAX = 4;     // main levels (P6-04's LEVELS_MAX)
inline constexpr std::int64_t STRUCTURE_STOREYS_MAX = 6;
inline constexpr std::int64_t STRUCTURE_GALLERIES_MAX = 9;
inline constexpr std::int64_t STRUCTURE_LAMBDA_OFFSET = 64;  // lambda = level index + 64
inline constexpr std::int64_t STRUCTURE_WIND_POINTS = 16;    // inner points of a winding passage
inline constexpr std::int64_t STRUCTURE_RANGE_M = 4096;      // room coordinates within +-4096 m
inline constexpr std::int64_t STRUCTURE_TYPES = 13;
inline constexpr std::int64_t STRUCTURE_WAY_SITE = 1;        // w of a site-owned structure
inline constexpr std::int64_t STRUCTURE_WAY_HOLD = 101;      // w of a hold

inline constexpr std::string_view STRUCTURE_KIT_KIND = "structure_kit";
inline constexpr std::string_view STRUCTURE_KIT_DIRECTORY = "structure_kits";
inline constexpr std::string_view STRUCTURE_STYLE_KIND = "structure_style";
inline constexpr std::string_view STRUCTURE_STYLE_DIRECTORY = "structure_styles";

enum : int {
    ST_TOWER = 1, ST_SHRINE, ST_TEMPLE, ST_SANCTUM, ST_SEAT, ST_OUTPOST, ST_LAIR, ST_MINE, ST_UNDERCROFT, ST_TOMB,
    ST_NECROPOLIS, ST_BARROW, ST_HOLD,
};
enum : int { FAMILY_BUILT = 1, FAMILY_MINE, FAMILY_CAVERN, FAMILY_CRYPT, FAMILY_HOLD };
enum : int { SITE_ROLE_OWNER = 1, SITE_ROLE_MEMBER, SITE_ROLE_PLOT, SITE_ROLE_PLAN, SITE_ROLE_NONE };
enum : int {
    LEVEL_GROUND = 1, LEVEL_STOREY, LEVEL_CELLAR, LEVEL_CAVE, LEVEL_ADIT, LEVEL_WORKING, LEVEL_HALL, LEVEL_QUARTER,
    LEVEL_DELVING, LEVEL_MOUND, LEVEL_CRYPT,
};
enum : int {
    ROOM_ENTRY = 1, ROOM_CHAMBER, ROOM_GREAT_HALL, ROOM_SEAT_HALL, ROOM_CIVIC_HALL, ROOM_QUARTER, ROOM_INHABITANT,
    ROOM_VAULT, ROOM_BURIAL, ROOM_GATE, ROOM_ALTAR, ROOM_BOOK, ROOM_WORKING, ROOM_KEEP, ROOM_JUNCTION, ROOM_GALLERY,
    ROOM_NICHE,
};
enum : int { ROOM_INTACT = 0, ROOM_DAMAGED, ROOM_COLLAPSED, ROOM_OPEN };
enum : int {
    LINK_ENTRANCE = 1, LINK_DOOR, LINK_PASSAGE, LINK_STAIR, LINK_SHAFT, LINK_RAMP, LINK_TUNNEL, LINK_BURROW,
};
enum : int { LINK_OPEN = 0, LINK_LOCKED, LINK_SEALED, LINK_COLLAPSED, LINK_HIDDEN };
enum : int {
    ITEM_INHABITANT = 1, ITEM_CREATURE, ITEM_PRIZE, ITEM_BOOK, ITEM_CHRONICLE, ITEM_SEAL, ITEM_BURIAL, ITEM_KEY,
};
enum : int { STATE_IN_USE = 1, STATE_ABANDONED, STATE_FALLEN, STATE_SEALED, STATE_TAKEN };
enum : int { ENTRY_DOOR = 1, ENTRY_MOUTH, ENTRY_STAIR, ENTRY_PLOT, ENTRY_BELOW_PLOT, ENTRY_PARENT, ENTRY_GATE };
enum : int { SHAPE_MASONRY = 1, SHAPE_CAVE, SHAPE_HEWN, SHAPE_BURROW, SHAPE_MOUND, SHAPE_WOOD };
inline constexpr std::int64_t STRUCTURE_OWNER_SETTLEMENT = 4;
inline constexpr std::int64_t STRUCTURE_OWNER_SITE = 9;

// The word of a type (13's file ids): "tower" ... "hold"; "" otherwise.
[[nodiscard]] std::string_view structure_type_key(int type) noexcept;

// --- 13: the kit ----------------------------------------------------------------------------
// X(name, min, max): the 30 fields in the table's column order.
#define WORLDGEN_STRUCTURE_KIT_FIELDS(X)                                                                        \
    X(family, 1, 5) X(top, -1, 0) X(up_min, 0, 6) X(up_max, 0, 6) X(core, 0, 2) X(cellar, 0, 1) X(yard, 0, 32)  \
    X(count_min, 0, 12) X(count_max, 0, 12) X(span_min, 0, 60) X(span_max, 0, 60) X(sub_min, 0, 8)              \
    X(sub_max, 0, 8) X(gap_min, 0, 30) X(gap_max, 0, 30) X(room_min, 1, 8) X(room_max, 1, 12)                   \
    X(main_min, 1, 12) X(main_max, 1, 16) X(vault, 1, 4) X(branch, 0, 1000) X(extent, 0, 64)                    \
    X(loops_max, 0, 4) X(loop_permille, 0, 1000) X(shape, 1, 5) X(descent, 0, 3) X(inhabitant_last, 0, 1)       \
    X(hidden, 0, 1) X(sealed_door, 0, 1) X(burrows, 0, 1)

inline constexpr std::size_t STRUCTURE_KIT_FIELD_COUNT = 30;
struct StructureKit {
    std::int64_t type = 0;
    std::string key;
#define WORLDGEN_X(name, lo, hi) std::int64_t name = 0;
    WORLDGEN_STRUCTURE_KIT_FIELDS(WORLDGEN_X)
#undef WORLDGEN_X
    friend bool operator==(const StructureKit&, const StructureKit&) = default;
};
struct StructureFieldSpec {
    std::string_view name;
    std::int64_t min = 0, max = 0;
    // P6-09d 10: an optional tuning field and the value a file without the
    // line takes (the 0.59.0 rule). Kit and style fields are all required.
    bool optional = false;
    std::int64_t absent = 0;
};
[[nodiscard]] const std::array<StructureFieldSpec, STRUCTURE_KIT_FIELD_COUNT>& structure_kit_fields() noexcept;
[[nodiscard]] std::int64_t structure_kit_field(const StructureKit& k, std::size_t i) noexcept;
void set_structure_kit_field(StructureKit& k, std::size_t i, std::int64_t v) noexcept;
// The check structure_kit_values (13): the messages joined by "; " after
// "structure_kit <word>: ", none when the kit passes. `hold` says whether the
// kit is the hold's.
[[nodiscard]] std::optional<std::string> structure_kit_values_problem(const StructureKit& k);
// The thirteen kits in type order from the content; a missing one is left out
// (structure_kits_types_problems names it).
[[nodiscard]] std::vector<StructureKit> structure_kits_from(const data::ContentSet& content);
[[nodiscard]] std::vector<std::string> structure_kits_types_problems(const data::ContentSet& content);
[[nodiscard]] std::vector<db::StructureKitRow> structure_kit_rows(std::span<const StructureKit> kits);
// nullopt when the rows are not the 13 types in order with their keys, or a
// field is out of range or fails structure_kit_values; `bad` gets the type.
[[nodiscard]] std::optional<std::vector<StructureKit>> structure_kits_from_rows(
    std::span<const db::StructureKitRow> rows, std::int64_t* bad = nullptr);

// --- 14: the style ----------------------------------------------------------------------------
#define WORLDGEN_STRUCTURE_STYLE_FIELDS(X)                                                                      \
    X(scale, 400, 1500) X(built, 1, 6) X(descent, 1, 3) X(storeys_add, -2, 2) X(storey_dm, 20, 60) X(hall_m, 2, 32)
inline constexpr std::size_t STRUCTURE_STYLE_FIELD_COUNT = 6;
struct StructureStyle {
    std::int64_t race = 0;
    std::string key;
    std::int64_t scale = 1000, built = 1, descent = 1, storeys_add = 0, storey_dm = 35, hall_m = 10;  // race 0
    friend bool operator==(const StructureStyle&, const StructureStyle&) = default;
};
[[nodiscard]] const std::array<StructureFieldSpec, STRUCTURE_STYLE_FIELD_COUNT>& structure_style_fields() noexcept;
[[nodiscard]] std::int64_t structure_style_field(const StructureStyle& s, std::size_t i) noexcept;
void set_structure_style_field(StructureStyle& s, std::size_t i, std::int64_t v) noexcept;
// "structure_style <key>: built outside {1, 3, 4, 6}" or none.
[[nodiscard]] std::optional<std::string> structure_style_values_problem(const StructureStyle& s);
// Race 0 (the constants), then one style per race row in ascending id. A race
// with no definition gets no entry (structure_styles_races_problems names it).
[[nodiscard]] std::vector<StructureStyle> structure_styles_from(const data::ContentSet& content,
                                                                std::span<const db::RaceRow> races);
[[nodiscard]] std::vector<std::string> structure_styles_races_problems(const data::ContentSet& content);
[[nodiscard]] std::vector<db::StructureStyleRow> structure_style_rows(std::span<const StructureStyle> styles);
[[nodiscard]] std::optional<std::vector<StructureStyle>> structure_styles_from_rows(
    std::span<const db::StructureStyleRow> rows, std::span<const db::RaceRow> races, std::int64_t* bad = nullptr);

// --- 13.1: diggers ------------------------------------------------------------------------------
// One row per monster_kind (class 1), beast (class 2) and creature_kind
// (class 3) row whose definition has digs 1, ascending (class, ref).
[[nodiscard]] std::vector<db::StructureDiggerRow> structure_digger_rows(
    const data::ContentSet& content, std::span<const db::MonsterKindRow> monster_kinds,
    std::span<const db::BeastRow> beasts, std::span<const db::CreatureKindTableRow> creature_kinds);

// --- 15: tuning ----------------------------------------------------------------------------------
#define WORLDGEN_STRUCTURES_FIELDS(X)                                                                           \
    X(entry_search, 0, 64, 64) X(road_reach_cells, 0, 8, 3) X(threshold_m, 2, 16, 4) X(attempts, 1, 8, 8)       \
    X(split_permille, 0, 1000, 350) X(split_depth, 1, 5, 4) X(niche_permille, 0, 1000, 400)                     \
    X(ore_sample_m, 16, 256, 64) X(quarter_pop_2, 0, 1000000, 1000) X(quarter_pop_3, 0, 1000000, 3000)          \
    X(quarter_levels_max, 1, 3, 3) X(necropolis_spine, 1, 16, 4) X(catacomb_tombs, 2, 64, 12)                   \
    X(catacomb_pop, 0, 1000000, 15000) X(catacomb_years, 0, 12000, 12000) X(catacomb_levels, 2, 4, 2)           \
    X(catacomb_galleries, 0, 4, 2) X(collapse_2, 0, 1000, 150) X(collapse_3, 0, 1000, 350)                      \
    X(collapse_4, 0, 1000, 600) X(damage_2, 0, 1000, 200) X(damage_3, 0, 1000, 400) X(damage_4, 0, 1000, 600)   \
    X(cavein_2, 0, 1000, 100) X(cavein_3, 0, 1000, 250) X(cavein_4, 0, 1000, 450) X(storeys_lost_2, 0, 6, 1)    \
    X(storeys_lost_3, 0, 6, 2) X(storeys_lost_4, 0, 6, 6) X(burrow_reach, 0, 16, 8) X(burrow_joins, 0, 4, 2)    \
    X(burrow_vault_permille, 0, 1000, 500) X(burrow_cross, 0, 1, 1) X(burrow_mouth_min, 1, 32, 4)               \
    X(burrow_mouth_max, 1, 32, 16) X(fallen_site_endings, 0, 65535, 816) X(veil, 0, 1, 1)                       \
    X(floor_great, 0, 1, 1) X(great_add, 0, 8, 4) X(great_min, 0, 64, 12) X(great_rank, 0, 1, 1)   \
    X(great_count, 1, 8, 3)
// P6-09d 10: the optional fields, after great_count in this order: the eight
// of r2, the thirteen of r3 (hold_forms on; hold_wear gains the value 2) and
// the two of r4 (hold_join_chain, hold_den_deep_min; hold_row_deep_max ships 7).
// Y(name, min, max, shipped, absent): a file without the line takes `absent`.
// The absent values, with hold_wear 1, give r2 as built; the two r4 fields
// absent and hold_row_deep_max 6 give r3 as built.
#define WORLDGEN_STRUCTURES_HOLD_FIELDS(Y)                                                                      \
    Y(hold_rich, 0, 1, 1, 0) Y(hold_floor, 0, 1, 1, 0) Y(hold_room_people, 1, 1000000, 1000, 1000)              \
    Y(hold_rooms_min, 0, 16, 4, 4) Y(hold_rooms_max, 0, 16, 10, 10) Y(hold_hub_permille, 250, 1000, 600, 600)   \
    Y(hold_hub_search, 0, 32, 16, 16) Y(hold_wear, 0, 2, 2, 0) Y(hold_forms, 0, 1, 1, 0)                        \
    Y(hold_reach_permille, 500, 1500, 1000, 1000) Y(hold_leg_max, 8, 64, 40, 40)                                \
    Y(hold_hub_shift_min, 0, 16, 5, 5) Y(hold_hub_shift_max, 0, 16, 10, 10) Y(hold_rough_loops, 0, 4, 3, 3)     \
    Y(hold_rough_loop_permille, 0, 1000, 600, 600) Y(hold_row_long_max, 2, 32, 16, 16)                          \
    Y(hold_row_deep_max, 1, 16, 7, 6) Y(hold_cellars, 0, 1, 1, 0) Y(hold_cellar_rooms, 0, 16, 3, 3)             \
    Y(hold_sink_levels, 0, 6, 5, 0) Y(hold_items, 0, 1, 1, 0) Y(hold_join_chain, 0, 1, 1, 0)                    \
    Y(hold_den_deep_min, 1, 4, 2, 1)

inline constexpr std::size_t STRUCTURES_FIELD_COUNT = 65;
inline constexpr std::int64_t HOLD_LOT_STEPS = 4;  // P6-09d 7.3: one dwelling per 4 square steps (16 m2)
struct StructuresTuning {  // StructuresTuning{} equals the shipped file
#define WORLDGEN_X(name, lo, hi, shipped) std::int64_t name = shipped;
#define WORLDGEN_Y(name, lo, hi, shipped, absent) std::int64_t name = shipped;
    WORLDGEN_STRUCTURES_FIELDS(WORLDGEN_X)
    WORLDGEN_STRUCTURES_HOLD_FIELDS(WORLDGEN_Y)
#undef WORLDGEN_Y
#undef WORLDGEN_X
    friend bool operator==(const StructuresTuning&, const StructuresTuning&) = default;
};
[[nodiscard]] const std::array<StructureFieldSpec, STRUCTURES_FIELD_COUNT>& structures_fields() noexcept;
[[nodiscard]] std::int64_t structures_field(const StructuresTuning& t, std::size_t k) noexcept;
void set_structures_field(StructuresTuning& t, std::size_t k, std::int64_t v) noexcept;
// The check structures_order (15): "structures: <first failing message>".
[[nodiscard]] std::optional<std::string> structures_order_problem(const StructuresTuning& t);
[[nodiscard]] StructuresTuning structures_tuning_from(const data::ContentSet& content);
[[nodiscard]] std::string structures_meta_key(std::size_t k);  // "structures.<field>"

// 17.3: the eleven counters, the four of P6-09d 12 and the four of its r3
// (84 meta keys in all with the two fields of r4).
struct StructuresCounters {
    std::int64_t count = 0, unplanned = 0, entry_unplaced = 0, threshold_wet = 0, ground_relaxed = 0,
                 rooms_dropped = 0, frontier = 0, great = 0, catacombs = 0, burrows = 0, burrow_unplaced = 0,
                 hold_sunk = 0, hold_unroomed = 0, hold_bare = 0, hold_floored = 0, hold_joined = 0,
                 hold_cellar_levels = 0, hold_wear_floor = 0, hold_strongrooms = 0;
    friend bool operator==(const StructuresCounters&, const StructuresCounters&) = default;
};
inline constexpr std::size_t STRUCTURES_COUNTER_COUNT = 19;
[[nodiscard]] const std::array<std::string_view, STRUCTURES_COUNTER_COUNT>& structures_counter_keys() noexcept;
[[nodiscard]] std::int64_t structures_counter(const StructuresCounters& c, std::size_t k) noexcept;
void set_structures_counter(StructuresCounters& c, std::size_t k, std::int64_t v) noexcept;

struct StructuresMeta {
    StructuresTuning tuning;
    StructuresCounters counters;
    std::optional<std::string> bad_key;  // the first missing or non-canonical key (a negative counter too)
    bool out_of_range = false;           // a tuning key present and canonical, outside its range (ST0: meta differs)
};
namespace structures_detail {
[[nodiscard]] std::optional<std::int64_t> parse_canonical_i64(const std::optional<std::string>& text);
}
template <class MetaFn>
[[nodiscard]] StructuresMeta structures_tuning_from_meta(const MetaFn& meta) {
    StructuresMeta r;
    for (std::size_t k = 0; k < STRUCTURES_FIELD_COUNT; ++k) {
        const std::string key = structures_meta_key(k);
        const std::optional<std::int64_t> v = structures_detail::parse_canonical_i64(meta(key));
        if (!v) {
            if (!r.bad_key) r.bad_key = key;
            continue;
        }
        if (*v < structures_fields()[k].min || *v > structures_fields()[k].max) {
            r.out_of_range = true;
            continue;
        }
        set_structures_field(r.tuning, k, *v);
    }
    for (std::size_t k = 0; k < STRUCTURES_COUNTER_COUNT; ++k) {
        const std::string key = "structures." + std::string(structures_counter_keys()[k]);
        const std::optional<std::int64_t> v = structures_detail::parse_canonical_i64(meta(key));
        if (!v || *v < 0) {
            if (!r.bad_key) r.bad_key = key;
            continue;
        }
        set_structures_counter(r.counters, k, *v);
    }
    return r;
}

// --- 2: small pure rules --------------------------------------------------------------------------
// card(V): |x| > |y| gives 1 (east) when x > 0 else 3; otherwise 2 when y > 0, else 0.
[[nodiscard]] constexpr int structure_card(PlanVec v) noexcept {
    const std::int64_t ax = v.x < 0 ? -v.x : v.x, ay = v.y < 0 ? -v.y : v.y;
    if (ax > ay) {
        return v.x > 0 ? 1 : 3;
    }
    return v.y > 0 ? 2 : 0;
}
// V_0 north (0, -1), V_1 east, V_2 south, V_3 west; d taken mod 4.
[[nodiscard]] constexpr PlanVec structure_cardinal(int d) noexcept {
    switch (((d % 4) + 4) % 4) {
        case 0: return PlanVec{0, -1};
        case 1: return PlanVec{1, 0};
        case 2: return PlanVec{0, 1};
        default: return PlanVec{-1, 0};
    }
}
// Local metres (a, b) of a frame with entrance `en` (plan units) and `facing`
// d: En + a F + b R, F = V_phi, R = V_(phi + 1), phi = (d + 2) mod 4.
[[nodiscard]] constexpr PlanVec structure_local_to_plan(PlanVec en, int facing, std::int64_t a,
                                                        std::int64_t b) noexcept {
    const PlanVec f = structure_cardinal(facing + 2), r = structure_cardinal(facing + 3);
    return PlanVec{en.x + a * f.x + b * r.x, en.y + a * f.y + b * r.y};
}
// A room in steps, half-open [f0, f1) x [r0, r1).
struct StructureRect {
    std::int64_t f0 = 0, r0 = 0, f1 = 0, r1 = 0;
    [[nodiscard]] constexpr std::int64_t wf() const noexcept { return f1 - f0; }
    [[nodiscard]] constexpr std::int64_t wr() const noexcept { return r1 - r0; }
    friend bool operator==(const StructureRect&, const StructureRect&) = default;
};
// The stored rectangle (u0, v0, u1, v1) of a room: the image of its corners.
[[nodiscard]] std::array<std::int64_t, 4> structure_room_rect(PlanVec en, int facing, const StructureRect& r) noexcept;
// sc(x) = max(1, rnd(x * scale, 1000)); sc0(x) = rnd(x * scale, 1000).
[[nodiscard]] constexpr std::int64_t structure_sc(std::int64_t x, std::int64_t scale) noexcept {
    const std::int64_t v = plan_rnd(x * scale, 1000);
    return v < 1 ? 1 : v;
}
[[nodiscard]] constexpr std::int64_t structure_sc0(std::int64_t x, std::int64_t scale) noexcept {
    return plan_rnd(x * scale, 1000);
}
// 7.8: the outline of a rough room from its rectangle in local metres and its
// eight cuts (cf_0, cr_0, cf_1, cr_1, ...): up to eight points, duplicates
// stored once.
[[nodiscard]] std::vector<PlanVec> structure_outline(std::int64_t f0, std::int64_t r0, std::int64_t f1,
                                                     std::int64_t r1, const std::array<std::int64_t, 8>& cuts);
// 7.8: the spacing q and the number of inner points of a winding passage of gap g.
[[nodiscard]] constexpr std::int64_t structure_winding_spacing(std::int64_t gap) noexcept {
    const std::int64_t q = (gap + 15) / 16;
    return q < 1 ? 1 : q;
}
[[nodiscard]] constexpr std::int64_t structure_winding_points(std::int64_t gap) noexcept {
    return gap < 1 ? 0 : (gap - 1) / structure_winding_spacing(gap);
}
// --- P6-09d: the small rules of a richer hold ----------------------------------------------------
// 7.1: Q_P without the floor: min(L, 1 + [P >= quarter_pop_2] + [P >= quarter_pop_3]).
[[nodiscard]] constexpr std::int64_t structure_hold_levels(const StructuresTuning& t, std::int64_t p) noexcept {
    const std::int64_t q = 1 + (p >= t.quarter_pop_2 ? 1 : 0) + (p >= t.quarter_pop_3 ? 1 : 0);
    return q < t.quarter_levels_max ? q : t.quarter_levels_max;
}
// 7.2: n_r = min(hold_rooms_max, hold_rooms_min + P div hold_room_people).
[[nodiscard]] constexpr std::int64_t structure_hold_rooms(const StructuresTuning& t, std::int64_t p) noexcept {
    const std::int64_t people = t.hold_room_people < 1 ? 1 : t.hold_room_people;
    const std::int64_t n = t.hold_rooms_min + (p < 0 ? 0 : p) / people;
    return n < t.hold_rooms_max ? n : t.hold_rooms_max;
}
// 7.2: n_g = min(4, max(2, (n_r + 2) div 3)); 0 when n_r = 0.
[[nodiscard]] constexpr std::int64_t structure_hold_galleries(std::int64_t n_r) noexcept {
    if (n_r <= 0) {
        return 0;
    }
    const std::int64_t g = (n_r + 2) / 3;
    return g < 2 ? 2 : (g > 4 ? 4 : g);
}
// 7.3 step 1: hs = max(1, (a * hold_hub_permille) div 2000) steps.
[[nodiscard]] constexpr std::int64_t structure_hold_hub_steps(std::int64_t a, std::int64_t permille) noexcept {
    const std::int64_t hs = (a * permille) / 2000;
    return hs < 1 ? 1 : hs;
}
// 2: the cover of a room: a set of metre cells (x, y) = [x, x + 1) x [y, y + 1)
// of the plan. `full`: every cell of the box [x0, x1) x [y0, y1); else `cells`
// row-major over the box, 1 covered. A cover may be empty.
struct StructureCover {
    std::int64_t x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool full = false;
    std::vector<std::uint8_t> cells;
    [[nodiscard]] bool at(std::int64_t x, std::int64_t y) const noexcept {
        if (x < x0 || x >= x1 || y < y0 || y >= y1) {
            return false;
        }
        return full || cells[static_cast<std::size_t>((y - y0) * (x1 - x0) + (x - x0))] != 0;
    }
};
// The cells of the rectangle [u0, u1) x [v0, v1) (a room with part 0).
[[nodiscard]] StructureCover structure_cover_rect(std::int64_t u0, std::int64_t v0, std::int64_t u1,
                                                  std::int64_t v1);
// A plot or lot row: the cells whose centre is strictly inside the polygon
// (even-odd, doubled coordinates; a centre on an edge is outside).
[[nodiscard]] StructureCover structure_cover_polygon(std::span<const PlanVec> points);
// A gallery from a to b of width wd metres: the cells whose centre lies
// nearer than wd doubled units (wd / 2 metres) to the segment.
[[nodiscard]] StructureCover structure_cover_gallery(PlanVec a, PlanVec b, std::int64_t wd);
// Two covers share a cell.
[[nodiscard]] bool structure_covers_overlap(const StructureCover& a, const StructureCover& b) noexcept;

// 9.3: the catacomb rule: nullopt when the burial ground is no major catacomb,
// else T_c. n tombs, population p, age a, t the largest levels of its rows (>= 1).
[[nodiscard]] std::optional<std::int64_t> structure_catacomb(const StructuresTuning& tuning, std::int64_t n,
                                                             std::int64_t p, std::int64_t a, std::int64_t t) noexcept;
// 7.5: the leaves of a floor rectangle, sorted by (f0, r0). `draw(node, k)`
// gives the draw of K_S at key b = 4096 lambda + node (k = 4 the chance, 5
// the cut); `force` cuts a single leaf once (step 3).
struct StructureSplitRule {
    std::int64_t room_min = 1, room_max = 1;  // already scaled (m and M)
    std::int64_t split_permille = 0, split_depth = 1;
};
template <class Draw>
void structure_split_into(const StructureRect& rect, std::int64_t node, std::int64_t depth,
                          const StructureSplitRule& rule, const Draw& draw, std::vector<StructureRect>& out);
[[nodiscard]] std::vector<StructureRect> structure_split_sorted(std::vector<StructureRect> leaves, bool force,
                                                               const StructureRect& rect);

// --- inputs -----------------------------------------------------------------------------------------
// Every span is in its table's key order. The stage fills it from the run,
// the reader from the world file.
struct StructureInputs {
    std::uint64_t seed = 0;
    std::int64_t n = 0;         // map side in cells
    std::int64_t end_year = 0;  // E
    PlanGround ground;
    std::span<const std::uint8_t> ore;
    std::span<const std::uint16_t> rock_layer;
    std::vector<std::int64_t> rock_type;          // by district id - 1
    std::array<std::int64_t, 3> decay_years{};    // plans.decay_years_*
    StructuresTuning tuning;
    std::vector<StructureKit> kits;               // the 13 types in order
    std::vector<StructureStyle> styles;           // race 0, then ascending race
    std::vector<db::StructureDiggerRow> diggers;  // ascending (class, ref)
    std::span<const db::RaceRow> races;
    std::span<const db::CivilizationRow> civilizations;
    std::span<const db::SettlementRow> settlements;
    std::span<const db::SettlementCensusRow> census;
    std::span<const db::FigureRow> figures;
    std::span<const db::MonsterRow> monsters;
    std::span<const db::SiteRow> sites;
    std::span<const db::DerivedSiteRow> derived_sites;
    std::span<const db::DungeonTableRow> dungeons;
    std::span<const db::DungeonPrizeRow> prizes;
    std::span<const db::SpellbookTableRow> spellbooks;
    std::span<const db::ChronicleRow> chronicles;
    std::span<const db::CreaturePlaceTableRow> creature_places;
    std::span<const db::EventRow> events;
    std::span<const db::EventParticipantRow> event_participants;
    std::span<const db::EventValueRow> event_values;
    std::span<const db::SitePlanRow> site_plans;
    std::span<const db::PlanPartRow> plan_parts;
    std::span<const db::PlanKitRow> plan_kits;
    std::vector<PlanRoad> roads;
    std::vector<std::pair<std::int64_t, std::int64_t>> resting;  // (figure, rest(f)), ascending figure
    std::vector<std::int64_t> derived_keys;                      // P6-04's key of each derived row
    // (site, site_layout.layout_seed), ascending site. Empty (the stage and
    // the reader): the seed of each owner site is layout_seed(seed, site),
    // which is what P6-04 stored in site_layout.
    std::vector<std::pair<std::int64_t, std::int64_t>> layout_seeds;
};

struct StructureResult {
    db::StructureTableRow row;
    std::vector<db::StructureLevelTableRow> levels;  // ascending level
    std::vector<db::StructureRoomTableRow> rooms;
    std::vector<db::StructureLinkTableRow> links;
    std::vector<db::StructureItemTableRow> items;
    friend bool operator==(const StructureResult&, const StructureResult&) = default;
};
struct StructuresOutput {
    std::vector<StructureResult> structures;        // ascending id
    std::vector<db::StructureSiteTableRow> sites;   // ascending site
    StructuresCounters counters;
};
// 4 to 12: every structure of the world. FatalError "structures: ..." on an
// input the rules cannot read (a level outside -32 .. 31, a room outside the
// range of 20).
[[nodiscard]] StructuresOutput derive_structures(const StructureInputs& in);
// One structure from the pre-pass, without the burrows into neighbours (9.6
// step 4); nullopt for an id the world does not have.
[[nodiscard]] std::optional<StructureResult> structure_for(const StructureInputs& in, std::int64_t id);
// 4.2: the structure_site rows alone (the classes), ascending site.
[[nodiscard]] std::vector<db::StructureSiteTableRow> structure_classes(const StructureInputs& in);

// --- 19: the reader checks ST0 to ST14 ----------------------------------------------------------
struct StructureTables {
    std::span<const db::StructureKitRow> kits;
    std::span<const db::StructureStyleRow> styles;
    std::span<const db::StructureDiggerRow> diggers;
    std::span<const db::StructureTableRow> structures;
    std::span<const db::StructureSiteTableRow> sites;
    std::span<const db::StructureLevelTableRow> levels;
    std::span<const db::StructureRoomTableRow> rooms;
    std::span<const db::StructureLinkTableRow> links;
    std::span<const db::StructureItemTableRow> items;
};
struct StructureCheckWorld {
    bool ran = false;                       // `structures` is in meta.stages
    bool meta_ok = false;                   // the 82 keys present, canonical and in range
    StructuresCounters counters;
    const StructureInputs* inputs = nullptr;  // the earlier tables (kits, styles and diggers from the rows)
    std::span<const db::MonsterKindRow> monster_kinds;
    std::span<const db::BeastRow> beasts;
    std::span<const db::CreatureKindTableRow> creature_kinds;
    bool recompute = false;                 // ST14 (needs the layers in `inputs`)
};
// ST0 to ST13 (and ST14 when recompute): the first failure, prefixed
// "structure: ", or none.
[[nodiscard]] std::optional<std::string> structure_tables_problem(const StructureTables& tables,
                                                                  const StructureCheckWorld& world);

// --- templates ----------------------------------------------------------------------------------------
template <class Draw>
void structure_split_into(const StructureRect& rect, std::int64_t node, std::int64_t depth,
                          const StructureSplitRule& rule, const Draw& draw, std::vector<StructureRect>& out) {
    const std::int64_t m = rule.room_min;
    const std::int64_t big = rule.room_max < m ? m : rule.room_max;
    const bool along_f = rect.wf() >= rect.wr();
    const std::int64_t len = along_f ? rect.wf() : rect.wr();
    bool leaf = len < 2 * m || depth >= rule.split_depth;
    if (!leaf && len <= big) {
        leaf = !(static_cast<std::int64_t>(history::pick(draw(node, 4), 1000)) < rule.split_permille);
    }
    if (leaf) {
        out.push_back(rect);
        return;
    }
    const std::int64_t lo = along_f ? rect.f0 : rect.r0;
    const std::int64_t c =
        lo + m + static_cast<std::int64_t>(history::pick(draw(node, 5), static_cast<std::uint64_t>(len - 2 * m + 1)));
    StructureRect low = rect, high = rect;
    if (along_f) {
        low.f1 = c;
        high.f0 = c;
    } else {
        low.r1 = c;
        high.r0 = c;
    }
    structure_split_into(low, 2 * node, depth + 1, rule, draw, out);
    structure_split_into(high, 2 * node + 1, depth + 1, rule, draw, out);
}

}  // namespace worldgen::derive
