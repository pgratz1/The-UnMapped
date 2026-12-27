#pragma once

// The one place of the FA-04 tests' names and values (docs/specs/fa-04-knightly-orders.md r2) and the switch that turns
// the cases needing the 0.39.0 engine on. r2 adds the sixth charge, 6 `hunt` (2.1; the role `monster` of kind 136, the
// tuning fields found_permille.hunt, founders.hunt and emblems.hunt, a seventh word in both `charge` choices); the
// shipped values below are 11.3 r2's (the r1 calibration plus the hunt fields).
//
// The FA-04 tests are written from the spec before the implementation (on 0.38.0). Every name the spec adds goes
// through this header or through fa_04_api_impl.hpp, which is the only file that calls new library API:
//   - here: the spec's constants (generator 0.39.0, schema 19, streams 153 to 158, kinds 136 to 141, the report header
//     v20, the stats keys of 14.1 item 7, faction kind 3, site kind 9, the status and ending codes, glyph 26), the
//     tuning of 11.3 (bounds, shipped values, code defaults), the culture forms and emblems of 11.4 and 11.5, the
//     templates (12.2 and the reference's reading R-T4), the fixture tunings of worldgen/tests/data/orders/ (written by
//     worldgen/tests/reference/fa_04_orders_reference.py fixtures), contents and generated worlds (tags `fa04-*`);
//   - in fa_04_api_impl.hpp (compiled only with UNMAPPED_FA04_API): the integration contract below.
//
// INTEGRATION: what the implementation must provide (the calls in fa_04_api_impl.hpp, with the spec's names; the list
// is also in docs/reviews/fa-04-tests-notes.md, "API names"):
//   1. game/data/history/orders.toml (`[history.orders]`, 11.3) and the culture fields naming.order_forms,
//      order_holy_forms and order_seat_forms (11.4, 11.5); fixture contents are built from them by orders_content();
//   2. worldgen::history::Timeline::orders_at, order_charge_of, order_seat_at, order_serves_at, order_master_at,
//      order_chapters_at, orders_in (14.2); worldgen::history::order_charge_word, order_state_word (14.2, assumed in
//      timeline.hpp as guild_side_word);
//   3. worldgen::inspect::BrowserIndex::faction_block(history, faction) returning the display lines (14.3);
//   4. world_without_orders: the history stage with OrdersSubsystem not installed (I0, 16 item 14): the test stage
//      wiring of fa_01_api_impl.hpp gains `bool orders = true;` in impl::Config (as `guilds`);
//   5. hrtest::fixture_names() (history_report_fixture.hpp) gains "h29-v20" (19.2 item 13);
//   6. seam_problems: 19.2 item 10's seams (found_order, add_faction_seam kind 3, order_state_seam, open_site and
//      end_site_seam for kind 9, artifact_class, figure_death_event), "not testable: ..." until the engineer names a
//      test entry (reading R-T19).
// Then define UNMAPPED_FA04_API (the commented line below) and fix the impl file where a signature differs from the
// spec (a difference is a finding to report, not a test to adjust silently). Until then INTEGRATED is false and every
// case that needs 0.39.0 starts with FA04_REQUIRE_INTEGRATED(), which returns with a MESSAGE; the cases that check the
// spec's arithmetic against the reference's vectors (fa_04_checks.hpp's fa04_f) run either way.

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "fa_03_api.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_FA04_API 1

namespace fa04api {

namespace wd = worldgen::data;
using p503api::V;

inline constexpr const char* GENERATOR_SPEC = "0.63.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)  // P6-08c (no history change; P6-08b: 0.55.0); P6-08 (no history change; P6-07a: 0.53.0); P6-07b (no history change; P6-07: 0.51.0); P6-06a (no history change; P6-06: 0.49.0; P6-04a: 0.48.0; P6-05: 0.47.0; P6-04: 0.46.0; P6-03: 0.45.0)
inline constexpr std::int64_t SCHEMA_SPEC = 38; /* P6-09a (L-A2): schema 36 */   // P6-09 17 (P6-08d: 34)   // P6-08d 11 (P6-08a: 33)  // P6-08c 32 (31 at 0.55.0)  // P6-06a 2.7;  // P6-06 8.1;  // P6-04a 12.1;  // P6-05 9.1;  // P6-04 12.1;  // P6-03 13.1                              // 13.1
inline constexpr std::int64_t STREAMS_SPEC = 165;  // P6-04a 11;  // P6-04 11;  // P6-03 12                            // 11.1
inline constexpr std::int64_t KINDS_SPEC = 149; /* P6-09a 8.1: kind 149 monster_moved */                              // 12.1
inline constexpr const char* REPORT_HEADER_SPEC = "# worldgen history v24";  // 14.1 item 1
inline constexpr std::int64_t K_FOUNDED = 136, K_FOUGHT = 137, K_SEAT_LOST = 138, K_BEREFT = 139, K_MASTER = 140,
                              K_CHAPTER = 141;
inline constexpr std::int64_t FACTION_ORDER = 3, SITE_SEAT = 9;              // 13.1
inline constexpr std::int64_t SERVING = 1, DISBANDED = 3, EXILE = 4, WATCH = 5, ENDING_DISBANDED = 3;
inline constexpr std::int64_t SITE_ABANDONED = 7, SITE_TAKEN = 9;
inline constexpr std::int64_t GLYPH_SEAT = 26;                               // 14.4
inline constexpr std::int64_t GROUP_FACTIONS = 11, ALL_GROUPS = 0x1FFF;       // 12.1
inline constexpr std::int64_t SUMMARY_ORDER_PINNED = 6;                      // 12.2 (FA-04's formula vectors; 0.41.0 pins 12 by FA-04a 3.2, fa04aapi)
inline constexpr std::int64_t SUMMARY_LINES_MAX = 770;                       // 14.1 item 8
inline constexpr std::int64_t ORDER_EVENTS_MAX = 150;                        // 16 item 13
inline constexpr std::int64_t EMPTY_WORLD_PAGES = 112;   // P6-09e (108 at P6-09b)   // P6-09 17 (schema 35: nine structure tables, two indexes, one more schema page);   // P6-08d 11 (schema 34: five sky tables);   // P6-08a 13.1 (schema 33: four tables);   // P6-07 9.1 (schema 28: five hook tables)   // P6-06 8.1 (schema 26: spellbook); P6-04a 12.1 (schema 25: dungeon_prize); P6-05 9.1 (schema 24: land_mark); P6-04 12.1 (schema 23: four tables); P6-03 13.1 (schema 22: road);                        // 13.1

#if defined(UNMAPPED_FA04_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_039() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }

inline const std::vector<std::string>& streams() {   // 11.1: 153 to 158, in this order
    static const std::vector<std::string> v = {"hist.orders.found", "hist.orders.name",   "hist.orders.seat_name",
                                               "hist.orders.fate",  "hist.orders.master", "hist.orders.chapter"};
    return v;
}
inline const std::vector<std::pair<std::int64_t, std::string>>& new_kinds() {   // 12.1
    static const std::vector<std::pair<std::int64_t, std::string>> v = {
        {136, "order_founded"}, {137, "order_fought"}, {138, "order_seat_lost"},
        {139, "order_bereft"},  {140, "order_master"}, {141, "order_chapter"}};
    return v;
}
inline constexpr std::int64_t HUNT = 6;   // 2.1 r2
inline const std::vector<std::string>& charges() {   // 2.1: ch 1 to 6 (6 hunt from r2)
    static const std::vector<std::string> v = {"border", "pass", "holy", "horror", "relic", "hunt"};
    return v;
}
inline const std::vector<std::string>& fits() {   // 2.2: fit 0 to 2
    static const std::vector<std::string> v = {"ruler", "hero", "champion"};
    return v;
}
inline const std::vector<std::string>& stats_keys() {   // 14.1 item 7, in order
    static const std::vector<std::string> v = {
        "orders_founded", "orders_by_charge", "orders_by_fit",         "orders_record",         "orders_at_end",
        "order_fates",    "order_seats_lost", "orders_fought",         "order_masters",         "order_chapters_opened",
        "order_chapters_at_end", "order_events", "order_summary_pinned"};
    return v;
}

// 12.1: the catalogue rows (role, type, min, max; value key, range).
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
inline const std::vector<KindDef>& kind_defs() {
    static const std::vector<KindDef> v = {
        {136, "order_founded", 1, 2,
         {{"order", 7, 1, 1}, {"founder", 6, 1, 1}, {"civilization", 3, 1, 1}, {"site", 9, 1, 1}, {"god", 2, 0, 1},
          {"guarded", 9, 0, 1}, {"artifact", 10, 0, 1}, {"foe", 3, 0, 1}, {"monster", 8, 0, 1}},
         {{"charge", 1, 6}, {"fit", 0, 2}, {"record", 0, 1}, {"telling", 0, 2}}},
        {137, "order_fought", 1, 0,
         {{"order", 7, 1, 1}, {"civilization", 3, 1, 1}, {"enemy", 3, 1, 1}, {"master", 6, 0, 1}},
         {{"won", 0, 1}, {"at_seat", 0, 1}, {"telling", 0, 2}}},
        {138, "order_seat_lost", 1, 2,
         {{"order", 7, 1, 1}, {"civilization", 3, 1, 1}, {"former", 9, 1, 1}, {"site", 9, 0, 1}, {"taker", 3, 0, 1}},
         {{"how", 0, 2}, {"outcome", 0, 1}, {"telling", 0, 2}}},
        {139, "order_bereft", 1, 2,
         {{"order", 7, 1, 1}, {"civilization", 3, 1, 1}, {"former", 9, 1, 1}, {"host", 3, 0, 1}, {"site", 9, 0, 1}},
         {{"outcome", 0, 2}, {"telling", 0, 2}}},
        {140, "order_master", 0, 0, {{"order", 7, 1, 1}, {"figure", 6, 1, 1}, {"civilization", 3, 1, 1}},
         {{"fit", 1, 2}, {"telling", 0, 2}}},
        {141, "order_chapter", 1, 1,
         {{"order", 7, 1, 1}, {"civilization", 3, 1, 1}, {"settlement", 4, 1, 1}, {"god", 2, 1, 1}},
         {{"telling", 0, 2}}}};
    return v;
}

// 12.2: the templates as the spec prints them, and the reference's reading R-T4 (O-R7's fallback: P3-04 8.4's
// renderer refuses a placeholder inside a choice word, so 136, 138 and 139 move the role out of the choice). The words
// are taste; the structure (choice counts and placeholders) is normative and checked by the template test.
inline const std::map<std::int64_t, std::string>& templates_spec() {
    static const std::map<std::int64_t, std::string> v = {
        // r2: 12.2 prints 136 as built (L-O4) with charge 6
        {136, "{record?At the close of an age of wars, |}{charge?||where its people had held the pass, |hallowed by the favour of its god, |above the sealed deep, |to keep a treasure of the realm, |}{founder} of {civilization} founded {order}{charge?|, sworn to the realm|, sworn to hold the pass|, sworn to |, sworn to keep the horror bound|, sworn to guard |, sworn to hunt what preys on the realm, having slain }{god:all}{artifact:all}{monster:all}{foe:against}, {telling?with its seat at|raising its hall at|and raised} {site}."},
        {137, "{order} {won?fought beside|stood in vain with} {civilization} against {enemy}{master:all}{at_seat?, "
              "beneath the walls of its seat|}."},
        {138, "{order} lost {former}{how? to ruin| to the enemy| with its land}{taker:all}{outcome?, and was "
              "disbanded|, and raised a new seat at {site:all}}."},
        {139, "When {civilization} fell, {order} {outcome?kept its watch at {former}|went into exile with "
              "{host:all}|was disbanded}."},
        {140, "{@causes:figure_died=the death of its master,fell_in_battle=the fall of its master,hero_slain=the fall "
              "of its master|After |, }{figure} {fit?the hero|the champion} took up the mastery of {order}."},
        {141, "{order} {telling?opened a chapter house in|was welcomed in|came to} {settlement} of {civilization}, "
              "where {god} was worshipped."}};
    return v;
}
inline const std::map<std::int64_t, std::string>& templates() {   // reading R-T4
    static const std::map<std::int64_t, std::string> v = [] {
        std::map<std::int64_t, std::string> m = templates_spec();
        // lead ruling L-O4: roles outside choice words, no glued names, one opener, 139's watch names the seat
        m[136] = "{record?At the close of an age of wars, |}{charge?||where its people had held the pass, |hallowed by the favour of its god, |above the sealed deep, |to keep a treasure of the realm, |}{founder} of {civilization} founded {order}{charge?|, sworn to the realm|, sworn to hold the pass|, sworn to |, sworn to keep the horror bound|, sworn to guard |, sworn to hunt what preys on the realm, having slain }{god:all}{artifact:all}{monster:all}{foe:against}, {telling?with its seat at|raising its hall at|and raised} {site}.";   // r2: a seventh word in both charge choices, {monster:all}
        m[137] = "{order} {won?fought beside|stood in vain with} {civilization} against {enemy}{master:under}{at_seat?, beneath the walls of its seat|}.";
        m[138] = "{order} lost {former}{how? to ruin| to the enemy| with its land}{outcome?, and was disbanded|, and raised a new seat at }{site:all}.";
        m[139] = "When {civilization} fell, {order} {outcome?kept its watch at|left|was disbanded at} {former}{outcome?| for exile with |}{host:all}.";
        return m;
    }();
    return v;
}
inline const std::map<std::int64_t, std::int64_t>& salience() {
    static const std::map<std::int64_t, std::int64_t> v = {{136, 60}, {137, 15}, {138, 45},
                                                           {139, 55}, {140, 25}, {141, 20}};
    return v;
}
// 12.2: the choices (value key, number of words) and placeholders each template must hold.
inline const std::map<std::int64_t, std::vector<std::pair<std::string, std::int64_t>>>& structure() {
    static const std::map<std::int64_t, std::vector<std::pair<std::string, std::int64_t>>> v = {
        {136, {{"record", 2}, {"charge", 7}, {"telling", 3}}}, {137, {{"won", 2}, {"at_seat", 2}}},
        {138, {{"how", 3}, {"outcome", 2}}}, {139, {{"outcome", 3}}}, {140, {{"fit", 2}}}, {141, {{"telling", 3}}}};
    return v;
}
inline const std::map<std::int64_t, std::vector<std::string>>& placeholders() {
    static const std::map<std::int64_t, std::vector<std::string>> v = {
        {136, {"{founder}", "{civilization}", "{order}", "{site}", "god", "artifact", "monster"}},
        {137, {"{order}", "{civilization}", "{enemy}", "master"}},
        {138, {"{order}", "{former}", "site"}},
        {139, {"{civilization}", "{order}", "{former}", "host"}},
        {140, {"{figure}", "{order}", "{@causes:"}},
        {141, {"{order}", "{settlement}", "{civilization}", "{god}"}}};
    return v;
}

// --- The data of 11.3 to 11.5 --------------------------------------------------------------------------------------

inline const std::map<std::string, std::vector<std::string>>& emblems() {   // 11.5, twelve each
    static const std::map<std::string, std::vector<std::string>> v = {
        {"border", {"Grey Tower", "Iron Gate", "Long Wall", "Red Rampart", "Watchfire", "Shield Wall", "Broken Lance",
                    "Silver Bastion", "Last Stand", "Stone March", "High Beacon", "Sable Hound"}},
        {"pass", {"Cold Col", "High Road", "Narrow Way", "Eagle Gate", "Snow Crown", "Stone Stair", "Windward Path",
                  "Hidden Saddle", "Grey Notch", "Iron Pass", "White Ridge", "Mountain Door"}},
        {"holy", {"Sacred Flame", "White Lamp", "Golden Bell", "Seventh Seal", "Open Hand", "Holy Spring",
                  "Silver Chalice", "Morning Hymn", "Blessed Shield", "Bright Altar", "Kneeling Knight",
                  "Pilgrim Staff"}},
        {"horror", {"Sealed Gate", "Deep Watch", "Iron Seal", "Last Door", "Black Chain", "Unsleeping Eye",
                    "Buried Dark", "Stone Ward", "Barred Deep", "Silent Lock", "Ninth Bolt", "Long Vigil"}},
        {"relic", {"Kept Flame", "Golden Key", "Hidden Crown", "Silver Casket", "Holy Relic", "Ancient Oath",
                   "Sleeping King", "Guarded Hoard", "Bright Gem", "First Blade", "Old Charter", "Faithful Hand"}},
        {"hunt", {"Hunting Horn", "Black Arrow", "Slain Wyrm", "Broken Fang", "Red Spear", "Silver Boar", "Grey Falcon",
                  "Long Bow", "Watchful Hound", "Iron Snare", "Burning Lair", "Wolfsbane"}}};
    return v;
}
struct CultureForms {
    std::vector<std::string> order_forms, order_holy_forms, order_seat_forms;
};
inline const std::map<std::string, CultureForms>& culture_forms() {   // 11.5
    static const std::map<std::string, CultureForms> v = {
        {"human", {{"The Order of the {emblem}", "The Knights of the {emblem}", "The Brotherhood of the {emblem}"},
                   {"The Knights of {god}", "The Order of {god}"},
                   {"The Commandery of the {emblem}", "{emblem} Keep"}}},
        {"elven", {{"The {emblem} Wardens", "The Wardens of the {emblem}"}, {"The Wardens of {god}"},
                   {"The {emblem} Watch", "The Bower of the {emblem}"}}},
        {"dwarven", {{"The Oath-Guard of the {emblem}", "The {emblem} Oathguard"}, {"The Oath-Guard of {god}"},
                     {"The {emblem} Gatehall", "The Oathhall of the {emblem}"}}},
        {"faerie", {{"The Thorn Wardens of the {emblem}", "The {emblem} Briarguard"}, {"The Thorn Wardens of {god}"},
                    {"The {emblem} Thicket", "The Hollow of the {emblem}"}}},
        {"goblin", {{"The Sworn Band of the {emblem}", "The {emblem} Sworn"}, {"The Sworn of {god}"},
                    {"The {emblem} Redoubt", "The Den of the {emblem}"}}},
        {"orcish", {{"The Sworn Band of the {emblem}", "The Chief's Blades of the {emblem}"}, {"The Blades of {god}"},
                    {"The {emblem} Stockade", "The War Hall of the {emblem}"}}}};
    return v;
}
inline const std::vector<std::string>& default_forms() {
    static const std::vector<std::string> v = {"The Order of the {emblem}", "The Sworn of the {emblem}"};
    return v;
}
inline const std::vector<std::string>& default_holy_forms() {
    static const std::vector<std::string> v = {"The Order of {god}"};
    return v;
}
inline const std::vector<std::string>& default_seat_forms() {
    static const std::vector<std::string> v = {"The Hall of the {emblem}", "{emblem} Keep"};
    return v;
}

// 11.3: the integer fields and records (bounds, shipped interim value, code default).
struct IntField {
    std::string name;
    std::int64_t lo = 0, hi = 0, shipped = 0, code_default = 0;
};
inline const std::vector<IntField>& int_fields() {
    static const std::vector<IntField> v = {
        {"enabled", 0, 1, 1, 0},           {"open_permille", 0, 1000, 200, 0}, {"close_permille", 0, 1000, 800, 1000},
        {"great_war_battles", 1, 1000, 3, 1}, {"great_war_years", 1, 10000, 40, 1}, {"realm_orders_max", 1, 8, 2, 1},
        {"world_orders_max", 1, 12, 12, 1}, /* P6-01 4: 1 to 64 -> 1 to 12 */ {"seat_spacing", 0, 200, 30, 0}, {"master_permille", 0, 1000, 100, 0},
        {"chapter_permille", 0, 1000, 5, 0}, {"chapter_max", 0, 16, 3, 0}};
    return v;
}
inline const std::map<std::string, std::int64_t>& found_permille_shipped() {
    static const std::map<std::string, std::int64_t> v = {
        {"border", 250}, {"pass", 1000}, {"holy", 400}, {"horror", 1000}, {"relic", 600}, {"hunt", 1000}};
    return v;
}
inline const std::vector<std::string>& fate_keys() {
    static const std::vector<std::string> v = {"watch", "exile", "end"};
    return v;
}
inline const std::array<std::int64_t, 3>& fate_shipped() {
    static const std::array<std::int64_t, 3> v = {600, 300, 100};
    return v;
}
inline const std::map<std::string, std::vector<std::string>>& founders_shipped() {   // 2.1
    static const std::map<std::string, std::vector<std::string>> v = {{"border", {"hero", "champion", "ruler"}},
                                                                      {"pass", {"hero", "ruler"}},
                                                                      {"holy", {"champion", "hero", "ruler"}},
                                                                      {"horror", {"hero", "ruler"}},
                                                                      {"relic", {"hero", "champion", "ruler"}},
                                                                      {"hunt", {"hero", "champion"}}};
    return v;
}

// A fixture file (worldgen/tests/data/orders/<name>.toml): `key = int` lines and records `key = { a = 1, ... }`.
struct Tuning {
    std::map<std::string, std::int64_t> i;
    std::map<std::string, std::vector<std::pair<std::string, std::int64_t>>> r;   // in the file's order
    [[nodiscard]] std::int64_t at(const std::string& k) const {
        const auto it = i.find(k);
        REQUIRE_MESSAGE(it != i.end(), "no field " << k);
        return it->second;
    }
    [[nodiscard]] std::int64_t rec(const std::string& k, const std::string& sub) const {
        const auto it = r.find(k);
        REQUIRE_MESSAGE(it != r.end(), "no record " << k);
        for (const auto& [a, b] : it->second) {
            if (a == sub) return b;
        }
        FAIL("record " << k << " has no " << sub);
        return 0;
    }
};
inline std::filesystem::path orders_dir() {
    return history_test::source_root() / "worldgen" / "tests" / "data" / "orders";
}
inline std::vector<std::pair<std::string, std::int64_t>> parse_record(const std::string& v) {
    std::vector<std::pair<std::string, std::int64_t>> out;
    std::size_t p = v.find('{') + 1;
    while (p < v.size()) {
        const std::size_t eq = v.find(" = ", p);
        if (eq == std::string::npos) break;
        std::size_t b = p;
        while (b < eq && (v[b] == ' ' || v[b] == ',')) ++b;
        const std::string k = v.substr(b, eq - b);
        std::size_t e = eq + 3;
        std::size_t f = e;
        while (f < v.size() && (v[f] == '-' || (v[f] >= '0' && v[f] <= '9'))) ++f;
        out.emplace_back(k, std::stoll(v.substr(e, f - e)));
        p = f;
        if (v.find(',', p) == std::string::npos) break;
        p = v.find(',', p) + 1;
    }
    return out;
}
inline Tuning fixture(const std::string& name) {
    std::ifstream in(orders_dir() / (name + ".toml"), std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing fixture " << name);
    Tuning t;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        const std::size_t eq = line.find(" = ");
        REQUIRE(eq != std::string::npos);
        const std::string k = line.substr(0, eq);
        const std::string v = line.substr(eq + 3);
        if (!v.empty() && v[0] == '{') {
            t.r[k] = parse_record(v);
        } else {
            t.i[k] = std::stoll(v);
        }
    }
    return t;
}
// The shipped values of 11.3 as a Tuning (ints and the two records).
inline Tuning shipped_tuning() {
    Tuning t;
    for (const IntField& f : int_fields()) t.i[f.name] = f.shipped;
    // FA-05 10, 11 (generator 0.42.0, integration): C1's and C2's fields, shipped 1, so that FA-04's invariant 3 reads
    // the realm's window (reading T-14); they are not FA-04's fields of 11.3, so int_fields() keeps its eleven.
    t.i["late_window"] = 1;
    t.i["hunt_seat_only"] = 1;
    for (const std::string& c : charges()) t.r["found_permille"].emplace_back(c, found_permille_shipped().at(c));
    for (std::size_t j = 0; j < 3U; ++j) t.r["fate"].emplace_back(fate_keys()[j], fate_shipped()[j]);
    return t;
}
// A fixture over the shipped values (the file holds the edits only).
inline Tuning full_tuning(const std::string& name) {
    Tuning t = shipped_tuning();
    if (name == "shipped") return t;
    const Tuning f = fixture(name);
    for (const auto& [k, v] : f.i) t.i[k] = v;
    for (const auto& [k, v] : f.r) t.r[k] = v;
    return t;
}
// The history.orders values of a content set (ints; records by key), shipped when the content has none.
inline Tuning tuning_of(const wd::ContentSet& c) {
    Tuning t = shipped_tuning();
    for (const wd::KindContent& k : c.kinds) {
        if (k.kind != "history") continue;
        for (const wd::Definition& d : k.definitions) {
            if (d.id != "orders") continue;
            for (const IntField& f : int_fields()) {
                if (const wd::Value* v = d.record.find(f.name); v != nullptr) t.i[f.name] = v->as_int();
            }
            for (const char* fk : {"late_window", "hunt_seat_only"}) {   // FA-05 10, 11
                if (const wd::Value* v = d.record.find(fk); v != nullptr) t.i[fk] = v->as_int();
            }
            for (const char* rk : {"found_permille", "fate"}) {
                const wd::Value* v = d.record.find(rk);
                if (v == nullptr) continue;
                std::vector<std::pair<std::string, std::int64_t>> xs;
                const std::vector<std::string>& keys = std::string(rk) == "fate" ? fate_keys() : charges();
                for (const std::string& x : keys) xs.emplace_back(x, v->as_record().get_int(x));
                t.r[rk] = xs;
            }
        }
    }
    return t;
}
// The history.orders edits of a fixture as data values.
inline std::map<std::string, wd::Value> edits_of(const Tuning& t) {
    std::map<std::string, wd::Value> e;
    for (const auto& [k, v] : t.i) e[k] = V(v);
    for (const auto& [k, xs] : t.r) e[k] = p511aapi::rec(xs);
    return e;
}
inline wd::ContentSet orders_content(const wd::ContentSet& base, const Tuning& t) {
    return p503api::with_history(base, "orders", edits_of(t));
}

// Contents (cached): the shipped content (0.39.0 game/data), orders-small, orders-forced and zero over it.
inline const wd::ContentSet& shipped() { return fa03api::shipped(); }
inline const wd::ContentSet& small_content() {
    static const wd::ContentSet c = orders_content(shipped(), fixture("orders-small"));
    return c;
}
inline const wd::ContentSet& forced_content() {
    static const wd::ContentSet c = orders_content(shipped(), fixture("orders-forced"));
    return c;
}
inline const wd::ContentSet& zero_content() {
    static const wd::ContentSet c = orders_content(shipped(), fixture("zero"));
    return c;
}
// orders-small with further history.orders edits (ints), not cached.
inline wd::ContentSet small_with(const std::map<std::string, std::int64_t>& more) {
    Tuning t = fixture("orders-small");
    for (const auto& [k, v] : more) t.i[k] = v;
    return orders_content(shipped(), t);
}

// Generated worlds: FA-03's helpers under the tag prefix fa04- (UNMAPPED_FA03_KEEP_WORLDS keeps them for the
// reference: fa_04_orders_reference.py check-world DB --tuning NAME --replay).
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return fa03api::generated(seed, size, content, "fa04-" + tag, threads);
}
inline std::string generated_civs4(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                   const std::string& tag) {
    return fa03api::generated_civs4(seed, size, content, "fa04-" + tag);
}
inline std::string generated_races(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                   const std::string& tag, const std::string& races) {
    return fa03api::generated_races(seed, size, content, "fa04-" + tag, races);
}
inline std::string resumed(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                           std::int64_t at) {
    return fa03api::resumed(seed, size, content, "fa04-" + tag, at);
}

// --- Integration: the functions fa_04_api_impl.hpp defines --------------------------------------------------------
//
// timeline_*: Timeline's reads of 14.2 on a world file (load_history, then the read).
// charge_word, state_word: order_charge_word(ch), order_state_word(status).
// faction_block: the browser's block of faction f (display text joined by LF).
// world_without_orders: a generated world whose history ran with OrdersSubsystem not installed (I0).
// seam_problems: 19.2 item 10 (empty: no problem; "not testable: ..." when no seam exists).
// browser_groups, factions: as fa03api's.
inline std::vector<std::int64_t> timeline_orders_at(const std::string& path, std::int64_t year);
inline std::int64_t timeline_order_charge_of(const std::string& path, std::int64_t faction);
inline std::int64_t timeline_order_seat_at(const std::string& path, std::int64_t order, std::int64_t year);
inline std::int64_t timeline_order_serves_at(const std::string& path, std::int64_t order, std::int64_t year);
inline std::int64_t timeline_order_master_at(const std::string& path, std::int64_t order, std::int64_t year);
inline std::vector<std::int64_t> timeline_order_chapters_at(const std::string& path, std::int64_t order,
                                                            std::int64_t year);
inline std::vector<std::int64_t> timeline_orders_in(const std::string& path, std::int64_t settlement, std::int64_t year);
inline std::string charge_word(std::int64_t charge);
inline std::string state_word(std::int64_t status);
inline std::string faction_block(const std::string& path, std::int64_t faction);
inline std::string world_without_orders(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                        const std::string& tag);
inline std::vector<std::string> seam_problems(const wd::ContentSet& content);

}  // namespace fa04api

#if defined(UNMAPPED_FA04_API)
#include "fa_04_api_impl.hpp"
#else
namespace fa04api {
// Stubs until integration (never called: every caller starts with FA04_REQUIRE_INTEGRATED()).
inline std::vector<std::int64_t> timeline_orders_at(const std::string&, std::int64_t) { return {}; }
inline std::int64_t timeline_order_charge_of(const std::string&, std::int64_t) { return 0; }
inline std::int64_t timeline_order_seat_at(const std::string&, std::int64_t, std::int64_t) { return 0; }
inline std::int64_t timeline_order_serves_at(const std::string&, std::int64_t, std::int64_t) { return 0; }
inline std::int64_t timeline_order_master_at(const std::string&, std::int64_t, std::int64_t) { return 0; }
inline std::vector<std::int64_t> timeline_order_chapters_at(const std::string&, std::int64_t, std::int64_t) {
    return {};
}
inline std::vector<std::int64_t> timeline_orders_in(const std::string&, std::int64_t, std::int64_t) { return {}; }
inline std::string charge_word(std::int64_t) { return {}; }
inline std::string state_word(std::int64_t) { return {}; }
inline std::string faction_block(const std::string&, std::int64_t) { return {}; }
inline std::string world_without_orders(std::uint64_t, std::int64_t, const wd::ContentSet&, const std::string&) {
    return {};
}
inline std::vector<std::string> seam_problems(const wd::ContentSet&) { return {}; }
}  // namespace fa04api
#endif

// Every test case that needs the 0.39.0 engine starts with this: before integration it returns (a MESSAGE, no check).
#define FA04_REQUIRE_INTEGRATED()                                                                          \
    do {                                                                                                   \
        if (!fa04api::INTEGRATED || !fa04api::engine_is_039()) {                                           \
            MESSAGE("FA-04 not integrated (define UNMAPPED_FA04_API, generator 0.39.0): case not run");   \
            return;                                                                                        \
        }                                                                                                  \
    } while (false)
