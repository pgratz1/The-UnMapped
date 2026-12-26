#pragma once

// The one place of the FA-03a tests' names and values (docs/specs/fa-03a-guild-followups.md r1) and the switch that
// turns the cases needing the 0.38.0 engine on.
//
// The FA-03a tests are written from the spec before the implementation (on 0.37.0). Every name the spec adds goes
// through this header:
//   - the spec's constants: generator 0.38.0, schema 18 (unchanged), streams 151 and 152, the 0.38.0 catalogue changes
//     (132 values occasion and band, 133 how 0-5, 134 role settlement), the v19 templates and salience, the report
//     header v19, the stats keys of 4.5, SUMMARY_GUILD_PINNED, the tuning of 3.1, the shipped guild data of 3.2;
//   - the fixture contents (worldgen/tests/data/guilds/*.toml at 0.38.0, written by
//     worldgen/tests/reference/fa_03_guilds_reference.py fixtures) through fa_03_api.hpp's helpers;
//   - the integration contract below (INTEGRATION), the only calls of library API that may not exist at 0.37.0.
//
// INTEGRATION: what the implementation must provide, and what to do here:
//   1. game/data at 0.38.0 (3.1, 3.2, 3.3); then define UNMAPPED_FA03A_API (the commented line below).
//   2. GuildsSubsystem's test-seam constructor refusing more than six definitions (1.8): six_definitions_problem()
//      below returns "not testable" until the engineer names the seam; bind it then.
//   3. world_without_guilds (I0) is FA-03's (fa03api::world_without_guilds), unchanged.
//   4. hrtest::fixture_names() (history_report_fixture.hpp) gains "h27-v19" and "h28-v19" (spec 7.2 item 10).
// Until UNMAPPED_FA03A_API is defined (and the generator is 0.38.0) INTEGRATED is false and every case that needs
// 0.38.0 starts with FA03A_REQUIRE_INTEGRATED(), which returns with a MESSAGE; the cases that check the spec's
// arithmetic against the reference's vectors (fa_03a_checks.hpp's fa03a_f) run either way.

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "fa_03_api.hpp"
#include "p3_04_engine_support.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/history/guilds.hpp"
#include "worldgen/history/peoples.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_FA03A_API 1

namespace fa03aapi {

namespace wd = worldgen::data;

inline constexpr const char* GENERATOR_SPEC = "0.62.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)  // P6-08c (no history change; P6-08b: 0.55.0); P6-08 (no history change; P6-07a: 0.53.0); P6-07b (no history change; P6-07: 0.51.0); P6-06a (no history change; P6-06: 0.49.0; P6-04a: 0.48.0; P6-05: 0.47.0; P6-04: 0.46.0; P6-03: 0.45.0)
inline constexpr std::int64_t SCHEMA_SPEC = 18;                              // no schema change
inline constexpr std::int64_t STREAMS_SPEC = 152;                            // 2.2
inline constexpr std::int64_t KINDS_SPEC = 135;                              // no kind added
inline constexpr const char* REPORT_HEADER_SPEC = "# worldgen history v24";  // 4
inline constexpr std::int64_t SUMMARY_GUILD_PINNED = 12;                     // 4.2
inline constexpr std::int64_t SUMMARY_LINES_MAX = 770;                       // 4.6
inline constexpr std::int64_t HOW_RETURNED = 5;                              // 133 how 5
inline constexpr std::int64_t ROLE_134_SETTLEMENT = 3;                       // 134 role 3 (R-g7, lead ruling)

#if defined(UNMAPPED_FA03A_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_038() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }

inline const std::vector<std::string>& new_streams() {   // 2.2: 151, 152
    static const std::vector<std::string> v = {"hist.guilds.record_year", "hist.guilds.return"};
    return v;
}
inline const std::vector<std::string>& stats_keys_added() {   // 4.5, after guild_events, in order
    static const std::vector<std::string> v = {"guild_occasions", "guild_returns", "guild_returns_by_other",
                                               "guilds_driven_by_motive", "guild_summary_pinned"};
    return v;
}
inline const std::vector<std::string>& occasion_words() {   // 1.1: classes 1 to 8
    static const std::vector<std::string> v = {"war_end", "fallen_city",   "pestilence", "monsters",
                                               "cult_put_down", "trade", "dark_reign", "throne_disputed"};
    return v;
}

// 3.3: the v19 templates (normative structure) and the salience.
inline const std::map<std::int64_t, std::string>& templates() {
    static const std::map<std::int64_t, std::string> v = {
        {132, "{occasion?|When the war was done, |After a city fell, |As plague and hunger walked the land, |With "
              "monsters preying on the land, |As a cult was put down, |On the new roads of trade, |Under a darkened "
              "reign, |While the throne stood in dispute, }{telling?in|at|within} {settlement} of {civilization}"
              "{civilization:under}, {founder} founded {guild}{fit?|, gathering the hunters of monsters|, from among the "
              "students of its tower|, in the bitterness of exile|, far from home|, an outlaw with blood on its hands|, "
              "with the butchers of its wars|, cast out by a dark ruler|}{band?|, gathering the veterans of its "
              "campaigns|, gathering the reavers of its war-host|, gathering sellswords and wardens of the roads|, "
              "gathering scholars of the art|, gathering raiders who would follow no chief|, gathering those who "
              "dabbled in curses|, gathering cutpurses and fences|, gathering knives for hire}{renegade?, a renegade "
              "among its own people|}."},   // reading R-T13: 3.3's {renegade?|, ...} would print the clause for 0
        {133, "{guild} {how?opened a further house in|came to|was heard of by word and came to|followed the court and "
              "opened a house in|had a house by the end of the age in|returned to} {settlement} of {civilization}"
              "{@causes:trade_opened=the roads of trade,alliance_formed=the bonds of alliance,vassal_submitted=the "
              "bonds of fealty| along |}{how?|||||, long after it was driven out}."},
        {134, "{motive?Under a just ruler|Its ruler's heart darkened|At war with the realm that founded it}, "
              "{civilization}{civilization:under} {telling?drove out|banished|closed the houses of} {guild} "
              "{telling?from|from|in} {settlement:all}."},
        {135, fa03api::templates().at(135)}};
    return v;
}
inline const std::map<std::int64_t, std::int64_t>& salience() {
    static const std::map<std::int64_t, std::int64_t> v = {{132, 60}, {133, 10}, {134, 65}, {135, 45}};
    return v;
}

// 3.1: the new fields (bounds, shipped interim, code default) and the changed values.
struct NewField {
    std::string name;
    std::int64_t lo = 0, hi = 0, shipped = 0, code_default = 0;
};
inline const std::vector<NewField>& new_fields() {
    static const std::vector<NewField> v = {{"drive_ppm", 0, 1000000, 1000, 0},
                                            {"record_span_permille", 0, 1000, 300, 0},
                                            {"record_margin_years", 0, 1000, 50, 0},
                                            {"occasion_years", 0, 1000, 100, 0},
                                            {"return_permille", 0, 1000, 100, 0}};
    return v;
}
inline const std::array<std::int64_t, 3>& shipped_motives() {   // drive_motive_permille {just, dark, war}
    static const std::array<std::int64_t, 3> v = {30, 2000, 600};
    return v;
}
inline constexpr const char* DRIVE_PERMILLE_REFUSED = "history.guilds: drive_permille is replaced by drive_ppm";

// 3.2: the shipped guild data at 0.38.0 (founders under option B for company and war band; the others as shipped).
struct GuildDef038 {
    std::int64_t order = 0;
    std::string key;
    std::vector<std::string> forms, house_forms, emblems, occasions, founders;
    std::int64_t open_permille = 0, late_permille = 0;   // r1's transcription (10.2) for the vectors only
};
inline const std::vector<GuildDef038>& guild_defs_038() {
    static const std::vector<GuildDef038> v = [] {
        const std::map<std::string, std::vector<std::string>> more = {
            {"company", {"Oaken Shield", "Blue Pennon", "Steel Gauntlet", "Hunting Horn", "Red Lion", "Crossed Swords",
                         "Green Mantle", "Bronze Bell", "Swift Arrow", "Stone Tower", "Morning Star", "Wolf's Head"}},
            {"college", {"Hidden Sun", "Crystal Sphere", "Golden Compass", "Endless Scroll", "Starry Veil",
                         "Iron Astrolabe", "Second Sight", "Silver Thread", "Burning Glass", "Pale Comet", "Twelve Keys",
                         "Green Lantern"}},
            {"warband", {"Split Tongue", "Rusted Blade", "Howling Wolf", "Spiked Club", "Severed Ear", "Torn Hide",
                         "Blood Moon", "Cracked Shield", "Red Maw", "Bone Drum", "Black Spear", "Iron Jaw"}},
            {"coven", {"Black Candle", "Thorned Heart", "Drowned Bell", "Ashen Veil", "Nailed Tongue", "Silent Raven",
                       "Seven Knots", "Ninth Shadow", "Bleeding Star", "Rotting Rose", "Cold Cauldron", "Hanged Man"}},
            {"thieves", {"Loaded Dice", "Empty Purse", "Hooded Lantern", "Painted Mask", "Black Cat", "Lifted Latch",
                         "Golden Sparrow", "Narrow Stair", "Whispering Wall", "Sly Fox", "Copper Ring",
                         "Shuttered Window"}},
            {"assassins", {"Velvet Noose", "Final Hour", "Silver Needle", "Nightshade", "Grey Widow", "Still Water",
                           "Bitter Cup", "Folded Knife", "Quiet Mercy", "Black Feather", "Crimson Silk", "Hollow Bell"}}};
        const std::map<std::string, std::pair<std::vector<std::string>, std::vector<std::string>>> forms = {
            {"company", {{"The Company of the {emblem}", "The {emblem} Company", "The Free Company of the {emblem}",
                          "The Sworn Swords of the {emblem}"},
                         {"The Hall of the {emblem}", "The {emblem} Hall", "The {emblem} Barracks",
                          "The Mustering Yard of the {emblem}"}}},
            {"college", {{"The College of the {emblem}", "The {emblem} College", "The Collegium of the {emblem}",
                          "The {emblem} Academy"},
                         {"The Library of the {emblem}", "The {emblem} Schola", "The Reading Hall of the {emblem}",
                          "The {emblem} Lyceum"}}},
            {"warband", {{"The {emblem} Band", "The Horde of the {emblem}", "The {emblem} Warband",
                          "The Reavers of the {emblem}"},
                         {"The {emblem} Pit", "The Camp of the {emblem}", "The {emblem} Stockade",
                          "The Fighting Ring of the {emblem}"}}},
            {"coven", {{"The Coven of the {emblem}", "The {emblem} Circle", "The Black School of the {emblem}",
                        "The Covenant of the {emblem}"},
                       {"The {emblem} Hollow", "The Den of the {emblem}", "The {emblem} Crypt",
                        "The Undercroft of the {emblem}"}}},
            {"thieves", {{"The {emblem}", "The Brotherhood of the {emblem}", "The {emblem} of {place}",
                          "The Fellowship of the {emblem}"},
                         {"The {emblem} Cellar", "The Back Room of the {emblem}", "The {emblem} Tavern",
                          "The Counting Room of the {emblem}"}}},
            {"assassins", {{"The {emblem}", "The Brethren of the {emblem}", "The {emblem} Brotherhood",
                            "The Hand of the {emblem}"},
                           {"The {emblem} Hall", "The Quiet House of the {emblem}", "The {emblem} Garden",
                            "The Shuttered House of the {emblem}"}}}};
        const std::map<std::string, std::vector<std::string>> occ = {
            {"company", {"war_end", "fallen_city", "monsters", "trade"}},
            {"college", {"pestilence", "trade", "war_end", "monsters"}},
            {"warband", {"fallen_city", "war_end", "monsters", "dark_reign"}},
            {"coven", {"cult_put_down", "pestilence", "dark_reign", "fallen_city"}},
            {"thieves", {"trade", "fallen_city", "pestilence", "throne_disputed"}},
            {"assassins", {"throne_disputed", "dark_reign", "war_end", "cult_put_down"}}};
        std::vector<GuildDef038> out;
        for (const fa03api::GuildDef& g : fa03api::guild_defs()) {
            GuildDef038 x;
            x.order = g.order;
            x.key = g.key;
            x.forms = forms.at(g.key).first;
            x.house_forms = forms.at(g.key).second;
            x.emblems = g.emblems;
            for (const std::string& e : more.at(g.key)) x.emblems.push_back(e);
            x.occasions = occ.at(g.key);
            x.founders = (g.key == "company" || g.key == "warband") ? std::vector<std::string>{"general", "hero"} : g.founders;
            x.open_permille = g.open_permille;
            x.late_permille = g.late_permille;
            out.push_back(x);
        }
        return out;
    }();
    return v;
}

// Contents at 0.38.0: FA-03's helpers over the 0.38.0 fixture files (the shipped content is game/data's).
inline const wd::ContentSet& shipped() { return fa03api::shipped(); }
inline const wd::ContentSet& small_content() { return fa03api::small_content(); }
inline const wd::ContentSet& forced_content() { return fa03api::forced_content(); }
inline const wd::ContentSet& zero_content() { return fa03api::zero_content(); }
// guilds-small with history.guilds edits (a scenario of 7.2), not cached.
inline wd::ContentSet small_with(const std::map<std::string, std::int64_t>& more) { return fa03api::small_with(more); }

// Generated worlds: FA-03's helpers under the tag prefix fa03a- (UNMAPPED_FA03_KEEP_WORLDS keeps them for the
// reference: fa_03_guilds_reference.py check-world DB --tuning NAME --replay).
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return fa03api::generated(seed, size, content, "fa03a-" + tag, threads);
}
inline std::string generated_civs4(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                   const std::string& tag) {
    return fa03api::generated_civs4(seed, size, content, "fa03a-" + tag);
}
inline std::string resumed(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                           std::int64_t at) {
    return fa03api::resumed(seed, size, content, "fa03a-" + tag, at);
}

// --- Integration: 1.8 (audit A3 of FA-03) -------------------------------------------------------------------------
// The test seam of GuildsSubsystem's constructor with seven definitions: the fatal message, or "not testable: ..." while
// no seam is named. Expected: "history: guilds: more than six guild definitions".
#if defined(UNMAPPED_FA03A_API)
// Bound at integration: the seam constructor with seven definitions and the guilds enabled, run alone by the engine
// on P3-04's two-region inputs; prepare() (the first T4) is fatal.
inline std::string six_definitions_problem() {
    worldgen::history::PeoplesSubsystem peoples;
    worldgen::history::GuildsTuning t;
    t.enabled = 1;
    std::vector<worldgen::history::GuildDef> defs(7);
    for (std::size_t i = 0; i < defs.size(); ++i) {
        defs[i].key = "g" + std::to_string(i + 1);
        defs[i].order = static_cast<std::int64_t>(i) + 1;
    }
    worldgen::history::GuildsSubsystem g(peoples, t, defs);
    const eng::HistoryInputs in = engine_test::inputs_for({0, 2074}, 6000);
    engine_test::Config cfg;
    cfg.subsystems = {&g};
    try {
        (void)eng::run_engine(engine_test::shipped(), in, cfg.get());
    } catch (const worldgen::FatalError& e) {
        return e.what();
    }
    return "<no error>";
}
#else
inline std::string six_definitions_problem() {
    return "not testable: GuildsSubsystem's test-seam constructor is not bound in fa_03a_api.hpp (1.8)";
}
#endif

}  // namespace fa03aapi

// Every test case that needs the 0.38.0 engine starts with this: before integration it returns (a MESSAGE, no check).
#define FA03A_REQUIRE_INTEGRATED()                                                                          \
    do {                                                                                                    \
        if (!fa03aapi::INTEGRATED || !fa03aapi::engine_is_038()) {                                          \
            MESSAGE("FA-03a not integrated (define UNMAPPED_FA03A_API, generator 0.38.0): case not run");  \
            return;                                                                                         \
        }                                                                                                   \
    } while (false)
