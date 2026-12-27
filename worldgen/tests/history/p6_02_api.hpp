#pragma once

// The one place of the P6-02 tests' names and values (docs/specs/p6-02-roads-passes-sea.md r2) and the switch that turns
// the cases needing the 0.44.0 engine on.
//
// The P6-02 tests are written from the spec before the implementation (on 0.43.0). Every name the spec adds goes
// through this header or through p6_02_api_impl.hpp, which is the only file that calls new library API:
//   - here: the spec's constants (generator 0.44.0, schema 21, 161 streams, 148 kinds, report v23, SUMMARY_ROADS_PINNED
//     6, SUMMARY_ROADS_MAX 8, the road event budget 250, site kind 10, glyph 27, browser group 12), the catalogue of
//     11.1, the templates and structure of 11.2, the tuning fields of 10.3 and race fields of 10.2, the stats keys of
//     14.1 item 6, the fixture contents of 19.4 (edits over the shipped content, reading T-2) and generated worlds
//     (tags `p602-*`);
//   - in p6_02_api_impl.hpp (compiled only with UNMAPPED_P602_API): the integration contract below.
//
// INTEGRATION: what the implementation must provide (also in docs/reviews/p6-02-tests-notes.md):
//   1. game/data at 0.44.0: history/roads.toml (10.3, fields in order), the race fields of 10.2 in races/*.toml, the
//      templates of 11.2 in history/report.toml; the mirrors in worldgen/tests/data/geo{,-small}/history/ (roads.toml
//      with the shipped values; race fields absent, so those roots build nothing) and p3_01_history_data.hpp;
//   2. hrtest::fixture_names() gains "h32-v23" (19.2 item 11; the fixture is owed, see the notes);
//   3. the functions of p6_02_api_impl.hpp compile against the real API (each name there is a guess, marked GUESS);
//      adapt that file only;
//   4. the older adapters at 0.44.0 (GENERATOR_SPEC, SCHEMA_SPEC, STREAMS_SPEC, KINDS_SPEC, REPORT_HEADER_SPEC; the
//      battle kinds' value lists of older checks admit `landing` and `gate`; the list is in the notes).
// Then define UNMAPPED_P602_API (the commented line below). Until then INTEGRATED is false and every case that needs
// 0.44.0 starts with P602_REQUIRE_INTEGRATED(), which returns with a MESSAGE; the cases that check the reference's
// vectors (p6_02_checks.hpp's p602_f) and the golden file's own lines run either way.

#include <cstdint>
#include <fstream>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "fa_05_api.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P602_API 1

namespace p602api {

namespace wd = worldgen::data;
using p503api::V;

inline constexpr const char* GENERATOR_SPEC = "0.63.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)  // P6-08c (no history change; P6-08b: 0.55.0); P6-08 (no history change; P6-07a: 0.53.0); P6-07b (no history change; P6-07: 0.51.0); P6-06a (no history change; P6-06: 0.49.0; P6-04a: 0.48.0; P6-05: 0.47.0; P6-04: 0.46.0; P6-03: 0.45.0)
inline constexpr std::int64_t SCHEMA_SPEC = 38; /* P6-09a (L-A2): schema 36 */   // P6-09 17 (P6-08d: 34)   // P6-08d 11 (P6-08a: 33)  // P6-08c 32 (31 at 0.55.0)  // P6-06a 2.7;  // P6-06 8.1;  // P6-04a 12.1;  // P6-05 9.1;  // P6-04 12.1;  // P6-03 13.1                              // 13.1
inline constexpr std::int64_t STREAMS_SPEC = 165;  // P6-04a 11;  // P6-04 11;  // P6-03 12                            // 10.1
inline constexpr std::int64_t KINDS_SPEC = 149; /* P6-09a 8.1: kind 149 monster_moved */                              // 11.1
inline constexpr const char* REPORT_HEADER_SPEC = "# worldgen history v24";  // 14.1 item 1
inline constexpr std::int64_t SUMMARY_ROADS_PINNED = 8;                      // 11.2 (L-R13: was 6)
inline constexpr std::int64_t SUMMARY_FIRST_ROADS_PINNED = 4;                // L-R13
inline constexpr std::int64_t SUMMARY_ROADS_MAX = 8;                         // 14.1 item 2
inline constexpr std::int64_t SUMMARY_LINES_MAX = 800;                       // 14.1 item 7
inline constexpr std::int64_t ROAD_EVENTS_MAX = 250;                         // 16 item 8
inline constexpr std::int64_t EMPTY_WORLD_PAGES = 112;   // P6-09e (108 at P6-09b)   // P6-09 17 (schema 35: nine structure tables, two indexes, one more schema page);   // P6-08d 11 (schema 34: five sky tables);   // P6-08a 13.1 (schema 33: four tables);   // P6-07 9.1 (schema 28: five hook tables)   // P6-06 8.1 (schema 26: spellbook); P6-04a 12.1 (schema 25: dungeon_prize); P6-05 9.1 (schema 24: land_mark); P6-04 12.1 (schema 23: four tables); P6-03 13.1 (schema 22: road);                        // 13.1
inline constexpr std::int64_t SITE_HARBOUR = 10, SITE_ENDING_LOST = 4, SITE_ENDING_FELL = 5;   // 13.1
inline constexpr std::int64_t GLYPH_HARBOUR = 27, GROUP_ROADS = 12, ALL_GROUPS = 0x1FFF;      // 14.4, 11.1
inline constexpr std::int64_t GATE_FLOOR = 200;                              // 10.3: fixed, not calibrated
inline constexpr std::int64_t CIV = 3, SETTLEMENT = 4, REGION = 5, SITE = 9;

#if defined(UNMAPPED_P602_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_044() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }

inline const std::vector<std::string>& streams() {   // 10.1: 159 to 161
    static const std::vector<std::string> v = {"hist.roads.build", "hist.roads.harbour", "hist.roads.voyage"};
    return v;
}

// 11.1
struct RoleDef {
    std::string role;
    std::int64_t type = 0, lo = 0, hi = 0;
};
struct ValueDef {
    std::string key;
    std::int64_t lo = 0, hi = 0;
};
struct KindDef {
    std::int64_t id = 0;
    std::string key;
    std::int64_t region_use = 0, settlement_use = 0;
    std::vector<RoleDef> roles;
    std::vector<ValueDef> values;
};
inline constexpr std::int64_t P31 = std::int64_t{1} << 31;
inline const std::vector<KindDef>& kind_defs() {
    static const std::vector<KindDef> v = {
        {142, "road_built", 1, 1,
         {{"builder", CIV, 1, 1}, {"partner", CIV, 0, 1}, {"from", SETTLEMENT, 1, 1}, {"to", SETTLEMENT, 1, 1},
          {"region", REGION, 2, 16}},
         {{"motive", 1, 4}, {"borders", 1, 15}, {"bridges", 0, 15}, {"passes", 0, 15}, {"cuts", 0, 15}, {"works", 0, 3},
          {"telling", 0, 2}, {"opener", 0, 10}}},   // L-R12: opener seq 8
        {143, "pass_improved", 1, 0, {{"builder", CIV, 1, 1}, {"region", REGION, 2, 2}},
         {{"pass", 1, P31}, {"capped", 0, 1}, {"telling", 0, 2}}},
        {144, "harbour_built", 1, 1, {{"civilization", CIV, 1, 1}, {"settlement", SETTLEMENT, 1, 1}, {"site", SITE, 1, 1}},
         {{"motive", 1, 3}, {"telling", 0, 2}}},
        {145, "voyage", 1, 0,
         {{"civilization", CIV, 1, 1}, {"site", SITE, 1, 1}, {"settlement", SETTLEMENT, 1, 1}, {"met", CIV, 0, 4}},
         {{"landmass", 1, P31}, {"distance", 1, 4096}, {"peopled", 0, 1}, {"telling", 0, 2}}},
        {146, "landfall", 1, 1, {{"civilization", CIV, 1, 1}, {"settlement", SETTLEMENT, 1, 1}, {"site", SITE, 1, 1}},
         {{"landmass", 1, P31}, {"peopled", 0, 1}, {"telling", 0, 2}}},
        {147, "sea_route_opened", 1, 1,
         {{"builder", CIV, 1, 1}, {"partner", CIV, 1, 1}, {"from", SETTLEMENT, 1, 1}, {"to", SETTLEMENT, 1, 1},
          {"site", SITE, 2, 2}},
         {{"distance", 1, 4096}, {"telling", 0, 2}}},
        {148, "road_abandoned", 1, 1,
         {{"builder", CIV, 1, 1}, {"partner", CIV, 0, 1}, {"from", SETTLEMENT, 1, 1}, {"to", SETTLEMENT, 1, 1}},
         {{"reason", 0, 3}, {"way", 1, 2}, {"years", 0, P31}, {"telling", 0, 2}}},
    };
    return v;
}
struct Appended {
    std::int64_t kind = 0;
    std::string kind_key;
    std::int64_t seq = 0;
    std::string key;
    std::int64_t lo = 0, hi = 0;
};
inline const std::vector<Appended>& appended() {   // 11.1: landing then gate after the existing values
    static const std::vector<Appended> v = {{22, "battle", 4, "landing", 0, 1},       {71, "allied_battle", 5, "landing", 0, 1},
                                            {85, "battle_led", 5, "landing", 0, 1},   {22, "battle", 5, "gate", 0, 6},
                                            {71, "allied_battle", 6, "gate", 0, 6}, {85, "battle_led", 6, "gate", 0, 6}};
    return v;
}
inline const std::map<std::int64_t, std::int64_t>& salience() {
    static const std::map<std::int64_t, std::int64_t> m = {{142, 30}, {143, 35}, {144, 30}, {145, 40},
                                                           {146, 55}, {147, 30}, {148, 15}};
    return m;
}
inline const std::map<std::int64_t, bool>& summary_flag() {
    static const std::map<std::int64_t, bool> m = {{142, true}, {143, true}, {144, true}, {145, true},
                                                   {146, true}, {147, true}, {148, false}};
    return m;
}
// 11.2 (normative text as the spec prints it; reading T-4: "words are taste", so a change of words by the engineer
// changes this table and the golden's template lines together, never the structure)
inline const std::map<std::int64_t, std::string>& templates() {
    static const std::map<std::int64_t, std::string> m = {
        // L-R10 (the partner clause after the builder), L-R11 (both regions), L-R12 (two eleven-word choices by opener)
        {142, "{opener?for the trade between them, |as goods began to pass between them, |that its merchants might travel "
              "in safety, |for the trade between them, |to carry the wares of its forges to market, |seeking trade beyond "
              "the heights, |to open its hold to the world beyond, |to bind its realm together, |to join its halls beneath "
              "the mountains, |to master the pass, |to hold the high pass, }{builder}{partner:with} {opener?built a road|"
              "laid a road|raised a road|hewed a road of cut stone|laid a way of fitted stone|built a road|delved a way|"
              "built a road|cut a road of stone|raised a road|hewed a road of cut stone} from {from} to {to}{works?|, "
              "bridging the rivers on its way|, over the pass|, cutting a way through the heights}."},
        {143, "{builder} {telling?made a road over|widened the way over|paved the way over} the pass between "
              "{region:all}{capped?, high among the peaks|}."},
        {144, "{motive?|alone on its shores, |for its trade across the water, |looking to the sea, }{civilization} "
              "{telling?built|raised|founded} {site} at {settlement}."},
        {145, "{telling?ships|sailors|a fleet} of {civilization} sailed from {site} to {@region}{peopled?, and met |, and "
              "found an empty shore}{met:all}."},
        {146, "{telling?landing from |coming ashore from |crossing the sea from }{site}, {civilization} founded "
              "{settlement}{peopled? on a shore where others dwelt|, the first of its people in those lands}."},
        {147, "{builder} and {partner} opened a sea route between {from} and {to}{telling?, their ships plying the water| "
              "for their trade|}."},
        {148, "{way?the road|the sea route} between {from} and {to} {reason?was abandoned when its town fell|was given up "
              "when its town was lost|fell out of use when its realm ended|fell into disuse}."}};
    return m;
}
inline constexpr std::string_view LANDING_CLAUSE = "{landing?, having crossed the sea|}";
inline constexpr std::string_view GATE_CLAUSE =
    "{gate?|, holding the gates of the hold|, and the delved gates stood|, forcing the gates of the hold|, and the delved "
    "gates were broken||}";
inline constexpr std::string_view PROMO_OPENER = "{@causes:road_built=trade on its road,sea_route_opened=trade by sea|With |, }";
// 11.2: the 0.43.0 template of 22, 71 or 85 with the two clauses before the final full stop; 7, 8, 9 with the opener.
inline std::string battle_template_044(const std::string& t) {
    if (t.find(LANDING_CLAUSE) != std::string::npos || t.empty() || t.back() != '.') return t;
    return t.substr(0, t.size() - 1) + std::string(LANDING_CLAUSE) + std::string(GATE_CLAUSE) + ".";
}
inline std::string promotion_template_044(const std::string& t) {
    return t.rfind(PROMO_OPENER, 0) == 0 ? t : std::string(PROMO_OPENER) + t;
}
struct Choice {
    std::int64_t kind = 0;
    std::string key;
    std::int64_t words = 0;
};
inline const std::vector<Choice>& structure() {
    static const std::vector<Choice> v = {{142, "opener", 11}, {142, "works", 4},  {143, "telling", 3},
                                          {143, "capped", 2}, {144, "motive", 4},  {144, "telling", 3}, {145, "telling", 3},
                                          {145, "peopled", 2}, {146, "telling", 3}, {146, "peopled", 2}, {147, "telling", 3},
                                          {148, "way", 2},    {148, "reason", 4}};
    return v;
}

// 10.3 (start values; only `enabled` and `gate_floor_permille` are asserted on the shipped root, reading T-7)
struct Field {
    std::string name;
    std::int64_t lo = 0, hi = 0, start = 0;
};
inline const std::vector<Field>& fields() {
    static const std::vector<Field> v = {
        {"enabled", 0, 1, 1},          {"road_cost", 1, 10, 1},          {"bridge_build", 1, 100, 3},
        {"pass_build", 1, 100, 4},     {"cut_build", 1, 100, 8},         {"cut_max_height", 0, 1000000, 12500},
        {"cuts_max", 0, 15, 2},        {"road_max_borders", 1, 15, 6},   {"road_max_cost", 1, 1000, 24},
        {"road_min_disposition", -2000, 2000, -100},                     {"road_full_disposition", -2000, 2000, 150},
        {"road_after_war_years", 0, 100000, 50},                         {"trade_road_permille", 0, 1000, 30},
        {"opening_permille", 0, 1000, 10},                               {"realm_road_permille", 0, 1000, 4},
        {"pass_road_permille", 0, 1000, 10},                             {"realm_road_hops", 1, 16, 3},
        {"realm_roads_max", 0, 16, 2}, {"roads_max", 0, 16, 6},          {"idle_years", 1, 100000, 300},
        {"road_memory", 0, 1000, 20},  {"rich_permille", 0, 1000, 150},  {"rich_max_permille", 0, 1000, 300},
        {"coast_min_cells", 1, 100000000, 32},                           {"sail_cells", 1, 4096, 160},
        {"sea_cost", 1, 100, 3},       {"harbour_permille", 0, 1000, 8}, {"harbour_alone_permille", 0, 10000, 3000},
        {"harbour_trade_permille", 0, 10000, 2000},                      {"harbour_kind_min", 1, 5, 2},
        {"harbour_min_years", 0, 100000, 100},   // L-R14
        {"harbours_max", 0, 8, 2},     {"voyages_first", 0, 8, 2},       {"voyage_permille", 0, 1000, 20},
        {"landing_defense", 0, 10000, 600},                              {"gate_floor_permille", 0, 500, 200}};
    return v;
}
inline const std::vector<std::string>& harbour_forms() {
    static const std::vector<std::string> v = {"{settlement} Harbour", "The Quays of {settlement}", "{settlement} Haven"};
    return v;
}
inline std::map<std::string, std::int64_t> start_tuning() {
    std::map<std::string, std::int64_t> t;
    for (const Field& f : fields()) t[f.name] = f.start;
    return t;
}
struct RaceField {
    std::string name;
    std::int64_t lo = 0, hi = 0;
    std::vector<std::int64_t> start;   // dwarf human elf orc goblin faerie
};
inline const std::vector<std::string>& race_order() {
    static const std::vector<std::string> v = {"dwarf", "human", "elf", "orc", "goblin", "faerie"};
    return v;
}
inline const std::vector<RaceField>& race_fields() {   // 10.2, appended after magic_permille, gate last
    static const std::vector<RaceField> v = {{"road_permille", 0, 1000, {1000, 600, 300, 300, 150, 50}},
                                             {"sea_permille", 0, 1000, {50, 700, 500, 300, 150, 100}},
                                             {"gate_defense_permille", 0, 1000, {350, 0, 0, 0, 0, 0}}};
    return v;
}
inline constexpr std::int64_t GATE_DWARF_LO = 200, GATE_DWARF_HI = 600;   // 17.3
inline const std::vector<std::string>& stats_keys() {   // 14.1 item 6, in order, after FA-05's
    static const std::vector<std::string> v = {
        "roads_built", "roads_open_at_end", "roads_abandoned", "passes_improved", "cuts", "bridges", "roads_by_race",
        "routes_working_at_end", "harbours_built", "harbours_at_end", "voyages", "landfalls", "sea_routes", "landings",
        "battles_citing_roads", "gate_battles", "gate_battles_won_by_attacker", "built_way_battles_other",
        "built_way_battles_other_won_by_attacker", "gate_sieges", "gate_sacks", "promotions_by_trade",
        "enriched_settlements_at_end", "landmasses_peopled_at_end", "road_events", "road_summary_pinned"};
    return v;
}

// 19.4: the fixture files (edits over game/data/history/roads.toml), read as `key = int` lines.
inline std::map<std::string, std::int64_t> fixture(const std::string& name) {
    std::ifstream in(history_test::source_root() / "worldgen" / "tests" / "data" / "roads" / (name + ".toml"),
                     std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing fixture roads/" << name);
    std::map<std::string, std::int64_t> t;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        const std::size_t eq = line.find(" = ");
        REQUIRE(eq != std::string::npos);
        t[line.substr(0, eq)] = std::stoll(line.substr(eq + 3));
    }
    return t;
}
inline std::map<std::string, std::int64_t> tuning_named(const std::string& name) {
    std::map<std::string, std::int64_t> t = start_tuning();
    if (name == "shipped") return t;
    for (const auto& [k, v] : fixture(name)) t[k] = v;
    return t;
}

// The history.roads integers of a content set (the start values for a field it does not hold).
inline std::map<std::string, std::int64_t> tuning_of(const wd::ContentSet& c) {
    std::map<std::string, std::int64_t> t = start_tuning();
    for (const wd::KindContent& k : c.kinds) {
        if (k.kind != "history") continue;
        for (const wd::Definition& d : k.definitions) {
            if (d.id != "roads") continue;
            for (const Field& f : fields()) {
                if (const wd::Value* v = d.record.find(f.name); v != nullptr) t[f.name] = v->as_int();
            }
        }
    }
    return t;
}

// Contents: the shipped content (0.44.0 game/data) with a fixture's history.roads edits. Only after integration (a
// 0.43.0 root has no history.roads to edit).
inline wd::ContentSet roads_content_of(const std::string& name) {
    std::map<std::string, wd::Value> e;
    for (const auto& [k, v] : fixture(name)) e[k] = V(v);
    return p503api::with_history(fa05api::shipped(), "roads", e);
}
inline const wd::ContentSet& shipped() { return fa05api::shipped(); }
inline const wd::ContentSet& small_content() {
    static const wd::ContentSet c = roads_content_of("roads-small");
    return c;
}
inline const wd::ContentSet& sea_content() {
    static const wd::ContentSet c = roads_content_of("roads-sea");
    return c;
}
inline const wd::ContentSet& zero_content() {
    static const wd::ContentSet c = roads_content_of("zero");
    return c;
}

// Generated worlds (FA-04's helpers; UNMAPPED_FA03_KEEP_WORLDS keeps them for the reference:
// p6_02_roads_reference.py check-world DB --tuning NAME --data game/data).
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return fa04api::generated(seed, size, content, "p602-" + tag, threads);
}
inline std::string generated_civs4(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                   const std::string& tag) {
    return fa04api::generated_civs4(seed, size, content, "p602-" + tag);
}
inline std::string generated_races(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                   const std::string& tag, const std::string& races) {
    return fa04api::generated_races(seed, size, content, "p602-" + tag, races);
}
inline std::string resumed(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                           std::int64_t at) {
    return fa04api::resumed(seed, size, content, "p602-" + tag, at);
}

// --- Integration: the functions p6_02_api_impl.hpp defines --------------------------------------------------------
//
// generated_span: a shipped-pipeline world with --history-span `span` (fa05api::generated_span).
// world_without_roads: a generated world whose history ran with RoadsSubsystem not installed (I0, 19.2 item 14).
// Engine seams for the unit tests (19.2 items 2, 5, 8, 9a), each the library's own function on the same inputs as
// the port's vectors (p6_02_checks.hpp):
//   engine_search: 6.4's land path (Search in, Path out; refused as the port's words);
//   engine_quay, engine_lanes: 7.1's quay and lane list on a hand-made map;
//   engine_merge: 5.2's rebuild of a hand-made edge list;
//   engine_gate_battle, engine_gate_siege, engine_gate_sack, engine_gate_value: 9.7;
// timeline_*: Timeline's reads of 14.2; browser_group_of_kind: P4-05 4.4's group of an event kind;
// seam_problems: 3.3's seams (empty: none; "not testable: ..." when a seam is absent).
struct Border {
    std::int64_t a = 0, b = 0, length_m = 0, low_dm = 0, walk_pairs = 0, river_pairs = 0, pass_id = 0;
};
struct Search {
    std::vector<Border> borders;
    std::map<std::int64_t, std::int64_t> owner;
    std::vector<std::int64_t> allowed, S, T;
    std::vector<std::pair<std::int64_t, std::int64_t>> built;
    std::map<std::string, std::int64_t> tuning;
    std::int64_t river_share = 500;
};
struct Path {
    std::string refused;   // "", "none", "zero", "borders", "cost", "cuts"
    std::vector<std::int64_t> regions;
    std::int64_t cost = 0, borders = 0, bridges = 0, passes = 0, cuts = 0, works = 0;
};
struct Edge {
    std::int64_t u = 0, v = 0, cost = 0, kind = 0, event = 0;
};
inline std::string generated_span(std::uint64_t seed, std::int64_t size, std::int64_t span, const wd::ContentSet& content,
                                  const std::string& tag) {
    return fa05api::generated_span(seed, size, span, content, "p602-" + tag);
}
inline std::string world_without_roads(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                       const std::string& tag);
inline Path engine_search(const Search& s);
inline std::int64_t engine_quay(std::int64_t N, const std::vector<std::uint8_t>& water, std::int64_t cell,
                                std::int64_t port_radius);
inline std::vector<std::pair<std::int64_t, std::int64_t>> engine_lanes(std::int64_t N, const std::vector<std::uint8_t>& water,
                                                                       const std::vector<std::uint16_t>& region,
                                                                       std::int64_t quay, std::int64_t sail,
                                                                       const std::vector<std::int64_t>& coastal);
inline std::map<std::int64_t, std::vector<Edge>> engine_merge(const std::vector<Edge>& edges);
inline std::int64_t engine_gate_battle(std::int64_t A, std::int64_t D, std::int64_t def, std::int64_t G, std::int64_t mx,
                                       std::int64_t my, std::int64_t floor);
inline std::int64_t engine_gate_siege(std::int64_t left, std::int64_t garrison, std::int64_t G, std::int64_t floor);
inline std::int64_t engine_gate_sack(std::int64_t sack_pm, std::int64_t G, std::int64_t floor);
inline std::int64_t engine_gate_value(bool over, std::int64_t G, bool y_won, std::int64_t region, std::int64_t year);
inline std::vector<std::int64_t> timeline_roads_at(const std::string& path, std::int64_t year);   // opening ids
inline bool timeline_border_built_at(const std::string& path, std::int64_t a, std::int64_t b, std::int64_t year);
inline std::vector<std::int64_t> timeline_landmasses_voyaged(const std::string& path, std::int64_t civ, std::int64_t year);
inline std::int64_t browser_group_of_kind(std::int64_t kind);
inline std::vector<std::string> seam_problems();

}  // namespace p602api

#if defined(UNMAPPED_P602_API)
#include "p6_02_api_impl.hpp"
#else
namespace p602api {
// Stubs until integration (never called: every caller starts with P602_REQUIRE_INTEGRATED()).
inline std::string world_without_roads(std::uint64_t, std::int64_t, const wd::ContentSet&, const std::string&) { return {}; }
inline Path engine_search(const Search&) { return {}; }
inline std::int64_t engine_quay(std::int64_t, const std::vector<std::uint8_t>&, std::int64_t, std::int64_t) { return -1; }
inline std::vector<std::pair<std::int64_t, std::int64_t>> engine_lanes(std::int64_t, const std::vector<std::uint8_t>&,
                                                                       const std::vector<std::uint16_t>&, std::int64_t,
                                                                       std::int64_t, const std::vector<std::int64_t>&) {
    return {};
}
inline std::map<std::int64_t, std::vector<Edge>> engine_merge(const std::vector<Edge>&) { return {}; }
inline std::int64_t engine_gate_battle(std::int64_t, std::int64_t, std::int64_t, std::int64_t, std::int64_t, std::int64_t,
                                       std::int64_t) {
    return -1;
}
inline std::int64_t engine_gate_siege(std::int64_t, std::int64_t, std::int64_t, std::int64_t) { return -1; }
inline std::int64_t engine_gate_sack(std::int64_t, std::int64_t, std::int64_t) { return -1; }
inline std::int64_t engine_gate_value(bool, std::int64_t, bool, std::int64_t, std::int64_t) { return -1; }
inline std::vector<std::int64_t> timeline_roads_at(const std::string&, std::int64_t) { return {}; }
inline bool timeline_border_built_at(const std::string&, std::int64_t, std::int64_t, std::int64_t) { return false; }
inline std::vector<std::int64_t> timeline_landmasses_voyaged(const std::string&, std::int64_t, std::int64_t) { return {}; }
inline std::int64_t browser_group_of_kind(std::int64_t) { return -1; }
inline std::vector<std::string> seam_problems() { return {"not testable: P6-02 not integrated"}; }
}  // namespace p602api
#endif

// Every test case that needs the 0.44.0 engine starts with this: before integration it returns (a MESSAGE, no check).
#define P602_REQUIRE_INTEGRATED()                                                                          \
    do {                                                                                                   \
        if (!p602api::INTEGRATED || !p602api::engine_is_044()) {                                           \
            MESSAGE("P6-02 not integrated (define UNMAPPED_P602_API, generator 0.44.0): case not run");    \
            return;                                                                                        \
        }                                                                                                  \
    } while (false)
