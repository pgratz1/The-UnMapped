#pragma once

// The one place of the FA-04a tests' names and values (docs/specs/fa-04a-orders-in-battle.md r1) and the switch that
// turns the cases needing the 0.41.0 engine on.
//
// The FA-04a tests are written from the spec before the implementation (on 0.40.0). Every name the spec adds goes
// through this header or through fa_04a_api_impl.hpp, which is the only file that calls new library API:
//   - here: the spec's constants (generator 0.41.0, schema 20 unchanged, 158 streams, 141 kinds, report v22,
//     SUMMARY_ORDER_PINNED 12, the four fields of 7.1 with their bounds, shipped values and code defaults, the
//     catalogue additions of 7.2, the templates of 7.3 with their structure, the stats keys of 8 item 5), the contents
//     (FA-04's fixtures over the shipped data: orders-small and orders-forced take the shipped battle fields, 7.1) and
//     generated worlds (tags `fa04a-*`);
//   - in fa_04a_api_impl.hpp (compiled only with UNMAPPED_FA04A_API): the integration contract below.
//
// INTEGRATION: what the implementation must provide (the list is also in docs/reviews/fa-04a-tests-notes.md):
//   1. game/data at 0.41.0 (7.1's four fields in history/orders.toml after chapter_max, 7.3's report rows), the
//      mirrors worldgen/tests/data/geo{,-small}/history/orders.toml and report.toml and p3_01_history_data.hpp's
//      ORDERS_TOML and report rows;
//   2. fa_01_api_impl.hpp's impl::Config gains `bool order_view = true;` and its stage wiring calls
//      `conflict.set_orders(cfg.order_view ? &orders : nullptr)` after constructing the orders (1.8, as
//      stages/history.cpp); world_without_order_view() below uses it (6 item 1, item 12);
//   3. the test seam of 5 (`OrdersSubsystem(PeoplesSubsystem&, OrdersTuning, std::vector<OrderCultureForms>)`):
//      hunt_seam_message() returns the fatal text it gives for founders.hunt = ["ruler"] (bind it in the impl file);
//   4. hrtest::fixture_names() gains "h30-v21" (14.2 item 13);
//   5. the FA-04 adapter and checks at 0.41.0: fa04api::GENERATOR_SPEC "0.41.0", REPORT_HEADER_SPEC v21,
//      SUMMARY_ORDER_PINNED 12, kind_defs() with 7.2's values and role, templates() of 7.3 (or point them here),
//      int_fields() with the four fields, stats_keys() with 8 item 5's four (fa_04_checks.hpp's stats() then reads
//      fa04a_check::stats_041; its summary_pins reads 3.2's rule).
// Then define UNMAPPED_FA04A_API (the commented line below). Until then INTEGRATED is false and every case that needs
// 0.41.0 starts with FA04A_REQUIRE_INTEGRATED(), which returns with a MESSAGE; the cases that check the spec's
// arithmetic against the reference's vectors (fa_04a_checks.hpp's fa04a_f) and the hand-made rows run either way.

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "fa_04_api.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_FA04A_API 1

namespace fa04aapi {

namespace wd = worldgen::data;
using p503api::V;

inline constexpr const char* GENERATOR_SPEC = "0.63.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)  // P6-08c (no history change; P6-08b: 0.55.0); P6-08 (no history change; P6-07a: 0.53.0); P6-07b (no history change; P6-07: 0.51.0); P6-06a (no history change; P6-06: 0.49.0; P6-04a: 0.48.0; P6-05: 0.47.0; P6-04: 0.46.0; P6-03: 0.45.0)
inline constexpr std::int64_t SCHEMA_SPEC = 38; /* P6-09a (L-A2): schema 36 */   // P6-09 17 (P6-08d: 34)   // P6-08d 11 (P6-08a: 33)  // P6-08c 32 (31 at 0.55.0)  // P6-06a 2.7;  // P6-06 8.1;  // P6-04a 12.1;  // P6-05 9.1;  // P6-04 12.1;  // P6-03 13.1                              // no schema change
inline constexpr std::int64_t STREAMS_SPEC = 165;  // P6-04a 11;  // P6-04 11;  // P6-03 12                            // no new stream
inline constexpr std::int64_t KINDS_SPEC = 149; /* P6-09a 8.1: kind 149 monster_moved */                              // no kind added
inline constexpr const char* REPORT_HEADER_SPEC = "# worldgen history v24";  // 8 item 1
inline constexpr std::int64_t SUMMARY_ORDER_PINNED = 12;                     // 3.2
inline constexpr std::int64_t SUMMARY_LINES_MAX = 770;                       // 8 item 6
inline constexpr std::int64_t ORDER_EVENTS_MAX = 150;                        // 6 item 10
inline constexpr std::int64_t STRENGTH_MAX = 1500;                           // 7.2: 137 strength 0-1500

#if defined(UNMAPPED_FA04A_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_041() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }

// 7.1: the four fields, appended after chapter_max (name, lo, hi, shipped, code default)
struct BattleField {
    std::string name;
    std::int64_t lo = 0, hi = 0, shipped = 0, code_default = 0;
};
inline const std::vector<BattleField>& battle_fields() {
    static const std::vector<BattleField> v = {{"battle_permille", 0, 500, 108, 0},
                                               {"seat_battle_permille", 0, 500, 95, 0},
                                               {"master_battle_permille", 0, 500, 67, 0},
                                               {"side_battle_max", 0, 1000, 270, 0}};
    return v;
}
// The battle fields of a content set (shipped values when the content has none, as before integration).
struct BattleTuning {
    std::int64_t battle = 80, seat = 70, master = 50, side_max = 200, enabled = 1;
};
inline BattleTuning battle_of(const wd::ContentSet& c) {
    BattleTuning t;
    for (const wd::KindContent& k : c.kinds) {
        if (k.kind != "history") continue;
        for (const wd::Definition& d : k.definitions) {
            if (d.id != "orders") continue;
            const auto get = [&](const char* f, std::int64_t& out) {
                if (const wd::Value* v = d.record.find(f); v != nullptr) out = v->as_int();
            };
            get("battle_permille", t.battle);
            get("seat_battle_permille", t.seat);
            get("master_battle_permille", t.master);
            get("side_battle_max", t.side_max);
            get("enabled", t.enabled);
        }
    }
    return t;
}

// 7.2: the catalogue additions (kind, appended values in order with their ranges, appended roles).
struct Added {
    std::int64_t kind = 0;
    std::vector<fa04api::ValueDef> values;
    std::vector<fa04api::RoleDef> roles;
};
inline const std::vector<Added>& added() {
    static const std::vector<Added> v = {
        {136, {{"war", 0, 3}}, {}},
        {137, {{"decisive", 0, 1}, {"strength", 0, 1500}}, {}},
        {138, {{"ruin", 0, 6}}, {}},
        {140, {{"vacancy", 0, 3}}, {{"former", 6, 1, 1}}}};
    return v;
}
// The full value and role lists of 136 to 141 at 0.41.0 (FA-04's rows with 7.2's appended).
inline std::vector<fa04api::KindDef> kind_defs() {
    std::vector<fa04api::KindDef> out = fa04api::kind_defs();
    for (fa04api::KindDef& k : out) {
        for (const Added& a : added()) {
            if (a.kind != k.id) continue;
            for (const auto& x : a.values) k.values.push_back(x);
            for (const auto& x : a.roles) k.roles.push_back(x);
        }
    }
    return out;
}

// 7.3: the templates (the words are taste; the structure, choice counts and placeholders, is normative).
inline const std::map<std::int64_t, std::string>& templates() {
    static const std::map<std::int64_t, std::string> v = [] {
        std::map<std::int64_t, std::string> m = fa04api::templates();
        const std::string rec = "{record?At the close of an age of wars, |}";
        m[136].replace(m[136].find(rec), rec.size(),
                       rec + "{war?|victorious in a long war, |embittered by a long war lost, |when a long war ended "
                             "with no victor, }");
        m[137] = "{order} {won?fought beside|stood in vain with} {civilization} against {enemy}{master:under}{at_seat?, "
                 "beneath the walls of its seat|}{decisive?, and its charge turned the day|}.";
        m[138] = "{order} lost {former}{how?| to the enemy| with its land}{ruin?| when its town was sacked| when its "
                 "town was overrun| when plague emptied its town| when famine emptied its town| when its town was left| "
                 "when its people fled}{outcome?, and was disbanded|, and raised a new seat at }{site:all}.";
        m[139] = "When {civilization} fell, {order} {outcome?kept its watch at|left|was disbanded at} {former}{outcome?| "
                 "for exile with |}{host:all}{outcome?, where its oath is kept still|| and its oath was broken with its "
                 "realm}.";
        m[140] = "{vacancy?After the death of |After the fall of |After the exile of |When the mastery passed from }"
                 "{former}, {figure}, {fit?a hero|a champion} of {civilization}, {telling?took up the mastery of|was "
                 "raised to the mastery of|swore the oath as master of} {order}.";
        m[141] = "{order} {telling?opened a chapter house in|found welcome in|came to} {settlement} of {civilization}, "
                 "where {god} was worshipped.";
        return m;
    }();
    return v;
}
inline const std::map<std::int64_t, std::vector<std::pair<std::string, std::int64_t>>>& structure() {
    static const std::map<std::int64_t, std::vector<std::pair<std::string, std::int64_t>>> v = {
        {136, {{"record", 2}, {"war", 4}, {"charge", 7}, {"telling", 3}}},
        {137, {{"won", 2}, {"at_seat", 2}, {"decisive", 2}}},
        {138, {{"how", 3}, {"ruin", 7}, {"outcome", 2}}},
        {139, {{"outcome", 3}}},
        {140, {{"vacancy", 4}, {"fit", 2}, {"telling", 3}}},
        {141, {{"telling", 3}}}};
    return v;
}
inline const std::map<std::int64_t, std::vector<std::string>>& placeholders() {
    static const std::map<std::int64_t, std::vector<std::string>> v = [] {
        std::map<std::int64_t, std::vector<std::string>> m = fa04api::placeholders();
        m[140] = {"{former}", "{figure}", "{civilization}", "{order}"};
        return m;
    }();
    return v;
}
// Forbidden in 3.6 and 3.7: a verb agreeing with a plural name (141) and an appositive after a figure's name (140).
inline const std::vector<std::pair<std::int64_t, std::string>>& forbidden() {
    static const std::vector<std::pair<std::int64_t, std::string>> v = {
        {141, "was welcomed"}, {140, "{figure} {fit?the hero"}, {140, "{@causes:"}};
    return v;
}
inline const std::vector<std::string>& new_stats_keys() {   // 8 item 5, appended after order_summary_pinned
    static const std::vector<std::string> v = {"orders_fought_at_seat", "orders_fought_decisive",
                                               "battles_citing_orders", "order_seats_lost_by_ruin"};
    return v;
}
inline std::vector<std::string> stats_keys() {
    std::vector<std::string> v = fa04api::stats_keys();
    for (const std::string& k : new_stats_keys()) v.push_back(k);
    return v;
}

// Contents (cached): FA-04's (the fixtures hold edits over the shipped values, so they take 7.1's shipped fields).
inline const wd::ContentSet& shipped() { return fa04api::shipped(); }
inline const wd::ContentSet& small_content() { return fa04api::small_content(); }
inline const wd::ContentSet& forced_content() { return fa04api::forced_content(); }
inline const wd::ContentSet& zero_content() { return fa04api::zero_content(); }
// orders-small with the four fields of 7.1 at 0 (6 item 1: equals the world without the view), not cached.
inline wd::ContentSet small_fields_zero() {
    return fa04api::small_with({{"battle_permille", 0}, {"seat_battle_permille", 0}, {"master_battle_permille", 0},
                                {"side_battle_max", 0}});
}

// Generated worlds: FA-04's helpers under the tag prefix fa04a- (UNMAPPED_FA03_KEEP_WORLDS keeps them for the
// reference: fa_04_orders_reference.py check-world DB --tuning NAME --replay, which switches to 0.41.0 by the world's
// generator_version).
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return fa04api::generated(seed, size, content, "fa04a-" + tag, threads);
}
inline std::string generated_civs4(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                   const std::string& tag) {
    return fa04api::generated_civs4(seed, size, content, "fa04a-" + tag);
}
inline std::string generated_turbulent(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                       const std::string& tag) {
    return fa01api::generated(seed, size, content, "fa04a-" + tag, 1, "", "turbulent");
}
inline std::string resumed(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                           std::int64_t at) {
    return fa04api::resumed(seed, size, content, "fa04a-" + tag, at);
}

// --- Integration: the functions fa_04a_api_impl.hpp defines -------------------------------------------------------
//
// world_without_order_view: a generated world whose history ran with conflict.set_orders(nullptr) (6 items 1, 12).
// hunt_seam_message: the fatal text of the test seam of 5 for founders.hunt = ["ruler"]; "not testable: ..." until
//   the seam is bound.
inline std::string world_without_order_view(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                            const std::string& tag);
inline std::string hunt_seam_message(const wd::ContentSet& content);

}  // namespace fa04aapi

#if defined(UNMAPPED_FA04A_API)
#include "fa_04a_api_impl.hpp"
#else
namespace fa04aapi {
inline std::string world_without_order_view(std::uint64_t, std::int64_t, const wd::ContentSet&, const std::string&) {
    return {};
}
inline std::string hunt_seam_message(const wd::ContentSet&) { return "not testable: FA-04a not integrated"; }
}  // namespace fa04aapi
#endif

// Every test case that needs the 0.41.0 engine starts with this: before integration it returns (a MESSAGE, no check).
#define FA04A_REQUIRE_INTEGRATED()                                                                         \
    do {                                                                                                   \
        if (!fa04aapi::INTEGRATED || !fa04aapi::engine_is_041()) {                                         \
            MESSAGE("FA-04a not integrated (define UNMAPPED_FA04A_API, generator 0.41.0): case not run"); \
            return;                                                                                        \
        }                                                                                                  \
    } while (false)
