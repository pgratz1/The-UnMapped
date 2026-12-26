#pragma once

// The one place of the FA-05 tests' names and values (docs/specs/fa-05-stage-close.md r1) and the switch that turns
// the cases needing the 0.42.0 engine on.
//
// The FA-05 tests are written from the spec before the implementation (on 0.41.0). Every name the spec adds goes
// through this header or through fa_05_api_impl.hpp, which is the only file that calls new library API:
//   - here: the spec's constants (generator 0.42.0, schema 20 unchanged, 158 streams, 141 kinds, report v22,
//     SUMMARY_ORDER_PINNED 12, SUMMARY_FAITH_PINNED 4, OCCASION_LATE_YEARS 100, the summary bound 800, the two fields
//     of 10 and 11 with their bounds, shipped values and code defaults (lead ruling L-C1: both built, shipped 1), the
//     catalogue additions of 12, the normative template text of 2.2 and 5), the contents (FA-04's fixtures over the
//     shipped data; orders-late of 10) and generated worlds (tags `fa05-*`);
//   - in fa_05_api_impl.hpp (compiled only with UNMAPPED_FA05_API): the integration contract below.
//
// INTEGRATION: what the implementation must provide (the list is also in docs/reviews/fa-05-tests-notes.md):
//   1. game/data at 0.42.0 (10's and 11's fields after side_battle_max, the templates of 2.2 and 5, the calibrated
//      allied_strain_permille of 3) and its mirrors worldgen/tests/data/geo{,-small}/history/{orders,report}.toml and
//      p3_01_history_data.hpp's ORDERS_TOML (hand-made default 0 for both fields) and report rows;
//   2. hrtest::fixture_names() gains "h31-v22" (16.2 item 5);
//   3. the seams of fa_05_api_impl.hpp compile against the real API (7 items 2, 4, 8: `DivineView::hidden_in` by
//      value, `FiguresSubsystem::figure_name` returning std::string, `vacancy_of(kind)` in orders.hpp); adapt that file
//      only;
//   4. the older adapters at 0.42.0 (fa04aapi::GENERATOR_SPEC and REPORT_HEADER_SPEC, the 137 value lists, the
//      battle kinds' role and value lists of older checks; FA-04a's I-9 rule keeps older fixtures' checks).
// Then define UNMAPPED_FA05_API (the commented line below). Until then INTEGRATED is false and every case that needs
// 0.42.0 starts with FA05_REQUIRE_INTEGRATED(), which returns with a MESSAGE; the cases that check the reference's
// vectors (fa_05_checks.hpp's fa05_f) and the reference's own fixture lines run either way.

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "fa_04a_api.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_FA05_API 1

namespace fa05api {

namespace wd = worldgen::data;
using p503api::V;

inline constexpr const char* GENERATOR_SPEC = "0.62.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)  // P6-08c (no history change; P6-08b: 0.55.0); P6-08 (no history change; P6-07a: 0.53.0); P6-07b (no history change; P6-07: 0.51.0); P6-06a (no history change; P6-06: 0.49.0; P6-04a: 0.48.0; P6-05: 0.47.0; P6-04: 0.46.0; P6-03: 0.45.0)
inline constexpr std::int64_t SCHEMA_SPEC = 37; /* P6-09a (L-A2): schema 36 */   // P6-09 17 (P6-08d: 34)   // P6-08d 11 (P6-08a: 33)  // P6-08c 32 (31 at 0.55.0)  // P6-06a 2.7;  // P6-06 8.1;  // P6-04a 12.1;  // P6-05 9.1;  // P6-04 12.1;  // P6-03 13.1                              // no schema change (12)
inline constexpr std::int64_t STREAMS_SPEC = 165;  // P6-04a 11;  // P6-04 11;  // P6-03 12                            // no new stream
inline constexpr std::int64_t KINDS_SPEC = 149; /* P6-09a 8.1: kind 149 monster_moved */                              // no kind added
inline constexpr const char* REPORT_HEADER_SPEC = "# worldgen history v24";  // 6 item 1
inline constexpr std::int64_t SUMMARY_ORDER_PINNED = 12;                     // 6 item 3
inline constexpr std::int64_t SUMMARY_FAITH_PINNED = 4;                      // 6 item 4
inline constexpr std::int64_t OCCASION_LATE_YEARS = 100;                     // 5.3
inline constexpr std::int64_t SUMMARY_LINES_MAX = 800;                       // 6 item 9
inline constexpr std::int64_t ORDER_EVENTS_MAX = 150;                        // 14 item 8
inline constexpr std::int64_t FACTION = 7;

#if defined(UNMAPPED_FA05_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_042() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }

// 10, 11: the two fields, appended after side_battle_max (C1 first): name, lo, hi, shipped, hand-made default.
struct Field {
    std::string name;
    std::int64_t lo = 0, hi = 0, shipped = 0, code_default = 0;
};
inline const std::vector<Field>& close_fields() {
    static const std::vector<Field> v = {{"late_window", 0, 1, 1, 0}, {"hunt_seat_only", 0, 1, 1, 0}};
    return v;
}
// The fields a content set holds (the shipped values when it has none, as before integration).
struct CloseTuning {
    std::int64_t late_window = 1, hunt_seat_only = 1, open_permille = 200, close_permille = 800;
};
inline CloseTuning close_of(const wd::ContentSet& c) {
    CloseTuning t;
    for (const wd::KindContent& k : c.kinds) {
        if (k.kind != "history") continue;
        for (const wd::Definition& d : k.definitions) {
            if (d.id != "orders") continue;
            const auto get = [&](const char* f, std::int64_t& out) {
                if (const wd::Value* v = d.record.find(f); v != nullptr) out = v->as_int();
            };
            get("late_window", t.late_window);
            get("hunt_seat_only", t.hunt_seat_only);
            get("open_permille", t.open_permille);
            get("close_permille", t.close_permille);
        }
    }
    return t;
}

// 12: the catalogue additions, each appended after the kind's last role or value.
struct BattleKind {
    std::int64_t id = 0;
    std::string key;
};
inline const std::vector<BattleKind>& battle_kinds() {
    static const std::vector<BattleKind> v = {{22, "battle"}, {23, "battle_at_pass"}, {71, "allied_battle"},
                                              {85, "battle_led"}};
    return v;
}
struct RoleAdd {
    std::string role;
    std::int64_t type = 0, lo = 0, hi = 0;
};
struct ValueAdd {
    std::string key;
    std::int64_t lo = 0, hi = 0;
};
inline const RoleAdd& order_role() {
    static const RoleAdd r{"order", FACTION, 0, 12};
    return r;
}
inline const ValueAdd& ordered_value() {
    static const ValueAdd v{"ordered", 0, 1};
    return v;
}
inline const ValueAdd& opener_value() {
    static const ValueAdd v{"opener", 0, 16};
    return v;
}
inline const ValueAdd& clause_value() {
    static const ValueAdd v{"clause", 0, 3};
    return v;
}

// 2.2: the order clause, inserted immediately before the `; ` that opens the casualty clause.
inline constexpr std::string_view ORDER_CLAUSE = "{ordered?, with |}{order:all}{ordered? at its side|}";
// P6-01 1 (0.43.0): kinds 71 and 85, which name allies with the form `with`, take this clause instead.
inline constexpr std::string_view ORDER_CLAUSE_ALLIED = "{ordered?, and |}{order:all}{ordered? fought on the winning side|}";
inline constexpr std::string_view order_clause_of(std::int64_t kind) {
    return kind == 71 || kind == 85 ? ORDER_CLAUSE_ALLIED : ORDER_CLAUSE;
}
inline constexpr std::string_view CASUALTY_OPEN = "; {loser_dead?";
inline const std::map<std::int64_t, std::string>& battle_templates_041() {   // game/data at 0.41.0
    static const std::map<std::int64_t, std::string> m = {
        {22, "{@causes:arms_sold=new-bought arms|With |, }{winner} defeated {loser} in {@region}; {loser_dead?none|one|#} "
             "of the defeated{winner_dead? fell, and none of the victors| and one of the victors fell| and # of the "
             "victors fell}."},
        {23, "{@causes:arms_sold=new-bought arms|With |, }{winner} defeated {loser} at the pass into {@region}; "
             "{loser_dead?none|one|#} of the defeated{winner_dead? fell, and none of the victors| and one of the "
             "victors fell| and # of the victors fell}."},
        {71, "{@causes:arms_sold=new-bought arms|With |, }{winner}{winner_ally:with} defeated {loser}{loser_ally:with} "
             "{pass?in|at the pass into|at the pass into} {@region}; {loser_dead?none|one|#} of the "
             "defeated{winner_dead? fell, and none of the victors| and one of the victors fell| and # of the victors "
             "fell}."},
        {85, "{@causes:arms_sold=new-bought arms|With |, }{winner}{winner_general:under}{winner_ally:with} defeated "
             "{loser}{loser_general:under}{loser_ally:with} {pass?in|at the pass into|at the pass into} "
             "{@region}{@causes:bearer_corrupted=gave no quarter| and |}; {loser_dead?none|one|#} of the "
             "defeated{winner_dead? fell, and none of the victors| and one of the victors fell| and # of the victors "
             "fell}."}};
    return m;
}
inline std::string battle_template_042(const std::string& t) {
    if (t.find(ORDER_CLAUSE) != std::string::npos) return t;
    const std::size_t i = t.find(CASUALTY_OPEN);
    return i == std::string::npos ? t : t.substr(0, i) + std::string(ORDER_CLAUSE) + t.substr(i);
}
// FA-05 2.2 (0.42.0): every battle template with ORDER_CLAUSE. P6-01 1 (0.43.0) amends kinds 71 and 85 only
// (battle_templates_043 below; 22 and 23 keep ORDER_CLAUSE, lead ruling L-3).
inline const std::map<std::int64_t, std::string>& battle_templates_042() {
    static const std::map<std::int64_t, std::string> m = [] {
        std::map<std::int64_t, std::string> x;
        for (const auto& [k, t] : battle_templates_041()) x[k] = battle_template_042(t);
        return x;
    }();
    return m;
}
// P6-01 1: the templates as shipped from 0.43.0 (71 and 85 with ORDER_CLAUSE_ALLIED).
inline const std::map<std::int64_t, std::string>& battle_templates_043() {
    static const std::map<std::int64_t, std::string> m = [] {
        std::map<std::int64_t, std::string> x;
        for (const auto& [k, t] : battle_templates_042()) {
            std::string u = t;
            const std::size_t i = u.find(ORDER_CLAUSE);
            if (i != std::string::npos) u.replace(i, ORDER_CLAUSE.size(), order_clause_of(k));
            x[k] = u;
        }
        return x;
    }();
    return m;
}
// 5.1: kind 137 (normative text).
inline const std::string& template_137() {
    static const std::string t =
        "{order} {won?fought beside|stood in vain with} {civilization} against {enemy}{master:under}{clause?|, beneath "
        "the walls of its seat|, in defence of its own hall|, before the gates it was sworn to keep}{decisive?, and its "
        "charge turned the day|}.";
    return t;
}
// 5.2: (kind, the 0.41.0 words that go, the 0.42.0 words that stand in their place).
struct Reword {
    std::int64_t kind = 0;
    std::string was, becomes;
};
inline const std::vector<Reword>& rewords() {
    static const std::vector<Reword> v = {
        {138, "{outcome?, and was disbanded|, and raised a new seat at }", "{outcome?, and disbanded|, and raised a new seat at }"},
        {139, "{outcome?kept its watch at|left|was disbanded at}", "{outcome?kept its watch at|left|disbanded at}"},
        {135, "{how?left the ruins of|left|was driven from}", "{how?left the ruins of|left|fled}"},
        {133, "|was heard of by word and came to|", "|came by word to|"}};
    return v;
}
// 5.3: the seventeen words of 132's opener (words 0 to 8 as at 0.41.0, then 9 to 16).
inline const std::vector<std::string>& opener_words() {
    static const std::vector<std::string> v = {"",
                                               "When the war was done, ",
                                               "After a city fell, ",
                                               "As plague and hunger walked the land, ",
                                               "With monsters preying on the land, ",
                                               "As a cult was put down, ",
                                               "On the new roads of trade, ",
                                               "Under a darkened reign, ",
                                               "While the throne stood in dispute, ",
                                               "In the years after the war, ",
                                               "In the years after a city fell, ",
                                               "In the years after plague and hunger, ",
                                               "In the years after the monsters' raids, ",
                                               "In the years after a cult was put down, ",
                                               "In the years after the new roads of trade, ",
                                               "In the years after a darkened reign, ",
                                               "In the years after the throne was disputed, "};
    return v;
}
inline std::string opener_choice() {
    std::string s = "{opener?";
    for (std::size_t i = 0; i < opener_words().size(); ++i) s += (i == 0 ? "" : "|") + opener_words()[i];
    return s + "}";
}
inline const std::vector<std::string>& new_stats_keys() {   // 6 item 8, appended after order_seats_lost_by_ruin
    static const std::vector<std::string> v = {"faith_summary_pinned"};
    return v;
}

// Contents (cached): FA-04a's (the fixtures hold edits over the shipped values, so they take 10's and 11's shipped 1).
inline const wd::ContentSet& shipped() { return fa04aapi::shipped(); }
inline const wd::ContentSet& small_content() { return fa04aapi::small_content(); }
inline const wd::ContentSet& forced_content() { return fa04aapi::forced_content(); }
inline const wd::ContentSet& zero_content() { return fa04aapi::zero_content(); }
// 10: orders-late, orders-small with late_window 1 (a 512 world with humans whose window is open).
inline const wd::ContentSet& late_content() {
    static const wd::ContentSet c = fa04api::small_with({{"late_window", 1}});
    return c;
}
// orders-small with both fields at 0 (the 0.41.0 rules of 1.2 and FA-04 4.1, 4.2), not cached.
inline wd::ContentSet small_fields_zero() { return fa04api::small_with({{"late_window", 0}, {"hunt_seat_only", 0}}); }

// Generated worlds: FA-04's helpers under the tag prefix fa05- (UNMAPPED_FA03_KEEP_WORLDS keeps them for the
// reference: fa_04_orders_reference.py check-world DB --tuning NAME --replay, which switches to 0.42.0 by the world's
// generator_version).
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return fa04api::generated(seed, size, content, "fa05-" + tag, threads);
}
inline std::string generated_civs4(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                   const std::string& tag) {
    return fa04api::generated_civs4(seed, size, content, "fa05-" + tag);
}
inline std::string generated_turbulent(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                       const std::string& tag) {
    return fa01api::generated(seed, size, content, "fa05-" + tag, 1, "", "turbulent");
}
inline std::string resumed(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                           std::int64_t at) {
    return fa04api::resumed(seed, size, content, "fa05-" + tag, at);
}

// --- Integration: the functions fa_05_api_impl.hpp defines --------------------------------------------------------
//
// generated_span: a world of the shipped pipeline (worldgen::generate_world) with --history-span `span`.
// seam_checks: the compile-time and run-time checks of 7 items 2, 4 and 8 ("not testable: ..." until bound): each
//   entry (item, problem) with an empty problem when it holds.
// vacancy_of: orders.hpp's `vacancy_of(kind)` (7 item 8), -1 until bound.
inline std::string generated_span(std::uint64_t seed, std::int64_t size, std::int64_t span, const wd::ContentSet& content,
                                  const std::string& tag);
inline std::vector<std::pair<std::string, std::string>> seam_checks();
inline std::int64_t vacancy_of(std::string_view kind);

}  // namespace fa05api

#if defined(UNMAPPED_FA05_API)
#include "fa_05_api_impl.hpp"
#else
namespace fa05api {
inline std::string generated_span(std::uint64_t, std::int64_t, std::int64_t, const wd::ContentSet&, const std::string&) {
    return {};
}
inline std::vector<std::pair<std::string, std::string>> seam_checks() {
    return {{"7 items 2, 4, 8", "not testable: FA-05 not integrated"}};
}
inline std::int64_t vacancy_of(std::string_view) { return -1; }
}  // namespace fa05api
#endif

// Every test case that needs the 0.42.0 engine starts with this: before integration it returns (a MESSAGE, no check).
#define FA05_REQUIRE_INTEGRATED()                                                                         \
    do {                                                                                                  \
        if (!fa05api::INTEGRATED || !fa05api::engine_is_042()) {                                          \
            MESSAGE("FA-05 not integrated (define UNMAPPED_FA05_API, generator 0.42.0): case not run"); \
            return;                                                                                       \
        }                                                                                                 \
    } while (false)
