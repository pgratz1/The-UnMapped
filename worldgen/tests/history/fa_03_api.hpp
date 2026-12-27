#pragma once

// The one place of the FA-03 tests' names and values (docs/specs/fa-03-guilds.md r1) that the 0.36.0 library does not
// have yet, and the switch that turns the cases needing the 0.37.0 engine on.
//
// The FA-03 tests are written from the spec before the implementation (on 0.36.0). Every name the spec adds goes
// through this header or through fa_03_api_impl.hpp, which is the only file that calls new library API:
//   - here: the spec's constants (generator, schema, streams 143 to 150, kinds 132 to 135, the report header, stats
//     keys, site kind 8, figure role 9, glyph 25), the tuning of 10.4 (bounds, shipped values, code defaults), the six
//     definitions of 10.2, the fixture tunings of worldgen/tests/data/guilds/ (written by
//     worldgen/tests/reference/fa_03_guilds_reference.py), and generated worlds (existing test helpers; tags `fa03-*`);
//   - in fa_03_api_impl.hpp (compiled only with UNMAPPED_FA03_API): the integration contract below.
//
// INTEGRATION: what the implementation must provide (the calls in fa_03_api_impl.hpp, with the spec's names):
//   1. the shipped data: game/data/guilds/*.toml (data kind `guild`, 10.2) and game/data/history/guilds.toml
//      (`history.guilds`, 10.4); fixture contents are built from them by guild_content() below;
//   2. worldgen::history::Timeline::guilds_at(year), guild_kind_of(faction), chapters_at(settlement, year),
//      chapter_places_at(guild, year), guild_house_at(guild, year)                                        (13.2)
//   3. worldgen::history::guild_side_word(side) (13.2; the engineer chooses the header: timeline.hpp is assumed)
//   4. BrowserIndex's block of a guild returning its [guilds] line with its chapter lines (13.3; assumed
//      `guild_block(history, faction)`, as `cult_block`)
//   5. worldgen::inspect::site_glyph_base / site_glyph_offset for a kind 8 SiteMarker (glyph 25 at (+7, -7)) and
//      draw_markers' order of 9 item 1 (no new API: these tests call the existing functions)
//   6. world_without_guilds: the history stage with GuildsSubsystem not installed (I0, 15 item 12), as
//      fa_01_api_impl.hpp's world_without_vassalage
//   7. seam_problems: 18.2 item 11's seams (raise_founder fatal on a wrong id, add_faction_seam fatal on kind 1 or a
//      wrong id, open_site and end_site_seam for kind 8, living_figures and standing): a test-only check where the
//      engineer gives one, else "not testable: ..." (see the notes)
// Then define UNMAPPED_FA03_API (the commented line below) and fix the impl file where a signature differs from the
// spec (a difference is a finding to report, not a test to adjust silently). Until then INTEGRATED is false and every
// case that needs 0.37.0 starts with FA03_REQUIRE_INTEGRATED(), which returns with a MESSAGE; the cases that check the
// spec's arithmetic against the reference's vectors (fa_03_checks.hpp's fa03_f) run either way.

#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "../p3_01_history_support.hpp"
#include "fa_01_api.hpp"
#include "fa_02_api.hpp"
#include "p5_08_api.hpp"
#include "p5_11a_api.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_FA03_API 1

namespace fa03api {

namespace wd = worldgen::data;
using p503api::V;

inline constexpr const char* GENERATOR_SPEC = "0.37.0";
inline constexpr std::int64_t SCHEMA_SPEC = 18;                              // 12.1
inline constexpr std::int64_t STREAMS_SPEC = 150;                            // 10.1
inline constexpr std::int64_t KINDS_SPEC = 135;                              // 11.1
inline constexpr std::int64_t TABLES_SPEC = 38;                              // 12.1
inline constexpr const char* REPORT_HEADER_SPEC = "# worldgen history v18";  // 13.1 item 1
inline constexpr std::int64_t K_FOUNDED = 132, K_OPENED = 133, K_DRIVEN = 134, K_MOVED = 135;
inline constexpr std::int64_t FACTION_GUILD = 2, SITE_HOUSE = 8, ROLE_FOUNDER = 9, ENDING_ABANDONED = 7;
inline constexpr std::int64_t GLYPH_HOUSE = 25;                              // 13.4
inline constexpr std::int64_t GROUP_FACTIONS = 11, ALL_GROUPS = 0x1FFF;       // 11.1 (P4-05 4.4)
inline constexpr std::int64_t SUMMARY_LINES_MAX = 770;                       // 13.1 item 8
inline constexpr std::int64_t GUILD_EVENTS_MAX = 400;                        // 15 item 10

#if defined(UNMAPPED_FA03_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
// FA-03a integration: FA-03's cases also run at 0.38.0 (fa_03_checks.hpp takes the 0.38.0 branches).
inline bool engine_is_037() {
    return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC) ||
           worldgen::GENERATOR_VERSION == std::string_view("0.38.0") ||
           worldgen::GENERATOR_VERSION == std::string_view("0.39.0") ||   // FA-04 integration part 2
           worldgen::GENERATOR_VERSION == std::string_view("0.40.0") ||   // P1-07: no history change
           worldgen::GENERATOR_VERSION == std::string_view("0.41.0") ||   // FA-04a
           worldgen::GENERATOR_VERSION == std::string_view("0.44.0") ||   // FA-05 (0.42.0) and P6-01 (0.43.0, no history change)
           worldgen::GENERATOR_VERSION == std::string_view("0.46.0") ||
           worldgen::GENERATOR_VERSION == std::string_view("0.47.0") ||
           (worldgen::GENERATOR_VERSION == std::string_view("0.48.0") || worldgen::GENERATOR_VERSION == std::string_view("0.49.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.50.0") || worldgen::GENERATOR_VERSION == std::string_view("0.51.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.55.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.56.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.57.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.58.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.59.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0")))))))))));   // P6-04, P6-05, P6-04a: no history change (P6-03: 0.45.0)
}

inline const std::vector<std::string>& streams() {   // 10.1: 143 to 150, in this order
    static const std::vector<std::string> v = {"hist.guilds.found", "hist.guilds.place",      "hist.guilds.name",
                                               "hist.guilds.house_name", "hist.guilds.grow", "hist.guilds.spread",
                                               "hist.guilds.word",  "hist.guilds.drive"};
    return v;
}
inline const std::vector<std::pair<std::int64_t, std::string>>& new_kinds() {   // 11.1
    static const std::vector<std::pair<std::int64_t, std::string>> v = {
        {132, "guild_founded"}, {133, "chapter_opened"}, {134, "guild_driven_out"}, {135, "guild_house_moved"}};
    return v;
}
inline const std::vector<std::string>& stats_keys() {   // 13.1 item 7, in order
    static const std::vector<std::string> v = {
        "guilds_founded",        "guilds_by_fit",       "guilds_renegade",       "guild_founding_last_500",
        "guild_chapters_opened", "chapters_by_how",     "guild_chapters_at_end", "guild_realms_at_end",
        "guild_capitals_held",   "guilds_driven_out",   "guild_houses_moved",    "guild_events"};
    return v;
}
inline const std::vector<std::string>& fit_keys() {   // 2
    static const std::vector<std::string> v = {"general", "hero",    "tower_caster", "exiled_claimant", "exile",
                                               "forsworn", "butcher", "deed_exile",   "recorded"};
    return v;
}
inline const std::vector<std::string>& fit_words() {   // 13.1 item 2
    static const std::vector<std::string> v = {"a general",          "a hero",          "a caster of a tower",
                                               "a claimant in exile", "an exile",        "a forsworn hero",
                                               "a butcher",          "an exile of a dark deed", "a founder of record"};
    return v;
}
inline const std::vector<std::string>& motive_keys() {   // 10.4 drive_motive_permille {just, dark, war}
    static const std::vector<std::string> v = {"just", "dark", "war"};
    return v;
}

// 11.2: the templates (the structure is normative; the words are taste) and the salience.
inline const std::map<std::int64_t, std::string>& templates() {
    static const std::map<std::int64_t, std::string> v = {
        {132, "{telling?In|At|Within} {settlement} of {civilization}{civilization:under}, {founder} founded {guild}"
              "{fit?, gathering the veterans of its campaigns|, gathering the hunters of monsters|, from among the "
              "students of its tower|, in the bitterness of exile|, far from home|, an outlaw with blood on its hands|, "
              "with the butchers of its wars|, cast out by a dark ruler|}{renegade?, a renegade among its own people|}."},
        {133, "{guild} {how?opened a further house|came|was heard of by word and came|followed the court and opened a "
              "house|had a house by the end of the age} in {settlement} of {civilization}{@causes:trade_opened=the "
              "roads of trade,alliance_formed=the bonds of alliance,vassal_submitted=the bonds of fealty| along |}."},
        {134, "{motive?Under a just ruler|Its ruler's heart darkened|At war with the realm that founded it}, "
              "{civilization}{civilization:under} {telling?drove out|banished|closed the houses of} {guild}."},
        {135, "{guild} {how?left the ruins of|left|was driven from} {from_settlement} and {telling?raised a new house|"
              "moved its house|made its seat} in {settlement} of {civilization}."}};
    return v;
}
inline const std::map<std::int64_t, std::int64_t>& salience() {
    static const std::map<std::int64_t, std::int64_t> v = {{132, 60}, {133, 10}, {134, 55}, {135, 45}};
    return v;
}

// --- The data of 10.2 ----------------------------------------------------------------------------------------------

struct GuildDef {
    std::int64_t order = 0;
    std::string key, title, noun, side, work;
    std::int64_t hidden = 0;
    std::vector<std::string> founders;
    std::string founder_ages;
    std::int64_t min_kind = 0, open_permille = 0, late_permille = 0;
    std::vector<std::string> forms, house_forms, emblems;
};
inline const std::vector<GuildDef>& guild_defs() {   // 10.2 shipped (interim)
    static const std::vector<GuildDef> v = {
        {1, "company", "Company of arms", "company", "bright", "Fighting for hire, guarding, hunting monsters", 0,
         {"general", "hero"}, "general", 3, 200, 650,
         {"The Company of the {emblem}", "The {emblem} Company", "The Free Company of {place}"},
         {"The Hall of the {emblem}", "The {emblem} Hall"},
         {"Grey Shield", "Iron Banner", "Red Lance", "Silver Spur", "Broken Spear", "White Hart", "Black Boar",
          "Golden Helm"}},
        {2, "college", "College of mages", "college", "bright", "Study and teaching of magic, spell research", 0,
         {"tower_caster"}, "caster", 4, 250, 700,
         {"The College of the {emblem}", "The {emblem} College", "The Collegium of {place}"},
         {"The House of the {emblem}", "The {emblem} Schola"},
         {"Seventh Star", "Silver Key", "Open Eye", "Azure Flame", "Quiet Lamp", "Ninefold Ring", "White Quill",
          "Moon Gate"}},
        {3, "warband", "War band", "band", "dark", "Fighting for hire, raiding, hunting monsters", 0, {"general", "hero"},
         "general", 3, 200, 650, {"The {emblem} Band", "The Horde of the {emblem}", "The {emblem} Warband"},
         {"The {emblem} Pit", "The Camp of the {emblem}"},
         {"Red Fang", "Broken Skull", "Black Hand", "Bloody Axe", "Iron Tusk", "Burning Eye", "Crow Banner",
          "Gnawed Bone"}},
        {4, "coven", "Dark college", "coven", "dark", "Study of dark magic, curses and binding", 0, {"tower_caster"},
         "caster", 4, 250, 700, {"The Coven of the {emblem}", "The {emblem} Circle", "The Black School of {place}"},
         {"The {emblem} Hollow", "The Den of the {emblem}"},
         {"Withered Hand", "Green Flame", "Hollow Moon", "Bone Crown", "Weeping Eye", "Seventh Curse",
          "Smoking Mirror", "Grey Rot"}},
        {5, "thieves", "Thieves' guild", "guild", "both", "Theft, smuggling, information", 1,
         {"exiled_claimant", "exile"}, "hero", 3, 300, 750,
         {"The {emblem}", "The Brotherhood of the {emblem}", "The {emblem} of {place}"},
         {"The {emblem} Cellar", "The Back Room of the {emblem}"},
         {"Velvet Glove", "Quiet Feet", "Open Door", "Grey Cloak", "Silent Key", "Crooked Coin", "Night Market",
          "Soft Step"}},
        {6, "assassins", "Assassins' guild", "guild", "both", "Killing for pay", 1, {"forsworn", "butcher", "deed_exile"},
         "hero", 4, 350, 800, {"The {emblem}", "The House of the {emblem}", "The {emblem} Brotherhood"},
         {"The {emblem} Hall", "The Quiet House of the {emblem}"},
         {"Black Lily", "Silent Blade", "Last Breath", "Red Thread", "Pale Hand", "Hidden Thorn", "Cold Kiss",
          "Long Night"}}};
    return v;
}
inline std::int64_t side_code(const std::string& side) { return side == "bright" ? 1 : side == "dark" ? 2 : 0; }
// 10.3 shipped: the culture forms (dwarven company, elven college).
inline const std::map<std::string, std::map<std::string, std::vector<std::string>>>& culture_forms() {
    static const std::map<std::string, std::map<std::string, std::vector<std::string>>> v = {
        {"dwarven", {{"company", {"The {emblem} Hammers", "The Company of the {emblem}"}}}},
        {"elven", {{"college", {"The {emblem} Conclave", "The College of the {emblem}"}}}}};
    return v;
}

// --- The tuning of 10.4 --------------------------------------------------------------------------------------------

struct Field {
    std::string name;
    bool record = false;
    std::int64_t lo = 0, hi = 0;
    std::vector<std::int64_t> shipped, code_default;   // one value, or three for the motive record
};
inline const std::vector<Field>& fields() {
    static const std::vector<Field> v = {
        {"enabled", false, 0, 1, {1}, {0}},
        {"found_permille", false, 0, 1000, {4}, {0}},
        {"founder_skill_min", false, 0, 1000000, {780}, {0}},
        {"founder_battles_min", false, 0, 1000, {3}, {0}},
        {"founder_slain_min", false, 0, 1000, {1}, {0}},
        {"grow_permille", false, 0, 1000, {8}, {0}},
        {"realm_chapters_max", false, 1, 16, {3}, {1}},
        {"reopen_years", false, 0, 10000, {100}, {0}},
        {"spread_permille", false, 0, 1000, {12}, {0}},
        {"spread_step_max", false, 1, 16, {2}, {1}},
        {"word_permille", false, 0, 1000, {2}, {0}},
        {"word_years", false, 0, 10000, {300}, {0}},
        {"drive_permille", false, 0, 1000, {2}, {0}},   // 0.37.0 only (FA-03a 3.1: replaced by drive_ppm)
        {"drive_motive_permille", true, 0, 4000, {1000, 2000, 1500}, {1000, 1000, 1000}},
        {"return_years", false, 0, 10000, {300}, {0}}};
    return v;
}

// A fixture file (worldgen/tests/data/guilds/<name>.toml: lines `key = int` and `key = { just = .., ... }`;
// guild_open_permille and guild_late_permille are the windows of every guild definition).
struct Tuning {
    std::map<std::string, std::int64_t> i;
    std::map<std::string, std::vector<std::int64_t>> r;   // the motive record, three values in motive_keys() order
    [[nodiscard]] std::int64_t at(const std::string& k) const {
        const auto it = i.find(k);
        REQUIRE_MESSAGE(it != i.end(), "no field " << k);
        return it->second;
    }
    [[nodiscard]] std::int64_t motive(std::int64_t m) const {
        const auto it = r.find("drive_motive_permille");
        REQUIRE(it != r.end());
        return it->second.at(static_cast<std::size_t>(m));
    }
};
inline std::filesystem::path guilds_dir() {
    return history_test::source_root() / "worldgen" / "tests" / "data" / "guilds";
}
inline Tuning fixture(const std::string& name) {
    std::ifstream in(guilds_dir() / (name + ".toml"), std::ios::binary);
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
            std::vector<std::int64_t> xs;
            for (const std::string& mk : motive_keys()) {
                const std::string key = mk + " = ";
                const std::size_t at = v.find(key);
                REQUIRE_MESSAGE(at != std::string::npos, k << " lacks " << mk);
                xs.push_back(std::stoll(v.substr(at + key.size())));
            }
            t.r[k] = xs;
        } else {
            t.i[k] = std::stoll(v);
        }
    }
    return t;
}
inline Tuning shipped_tuning() {
    Tuning t;
    for (const Field& f : fields()) {
        if (f.record) {
            t.r[f.name] = f.shipped;
        } else {
            t.i[f.name] = f.shipped[0];
        }
    }
    return t;
}
// The history.guilds edits of a fixture (without the windows) as data values.
inline std::map<std::string, wd::Value> edits_of(const Tuning& t) {
    std::map<std::string, wd::Value> e;
    for (const auto& [k, v] : t.i) {
        if (k != "guild_open_permille" && k != "guild_late_permille") e[k] = V(v);
    }
    for (const auto& [k, xs] : t.r) {
        std::vector<std::pair<std::string, std::int64_t>> rs;
        for (std::size_t j = 0; j < 3U; ++j) rs.emplace_back(motive_keys()[j], xs[j]);
        e[k] = p511aapi::rec(rs);
    }
    return e;
}
// Every definition of data kind `kind` with the named int fields replaced (a field absent from a definition: fatal).
inline wd::ContentSet with_kind_fields(const wd::ContentSet& base, const std::string& kind,
                                       const std::map<std::string, std::int64_t>& edits) {
    wd::ContentSet c = base;
    bool any = false;
    for (wd::KindContent& k : c.kinds) {
        if (k.kind != kind) continue;
        for (wd::Definition& d : k.definitions) {
            wd::Record r;
            std::size_t used = 0;
            for (std::size_t i = 0; i < d.record.size(); ++i) {
                const auto it = edits.find(d.record.name_at(i));
                used += it != edits.end() ? 1U : 0U;
                r.add(d.record.name_at(i), it != edits.end() ? V(it->second) : d.record.value_at(i));
            }
            REQUIRE_MESSAGE(used == edits.size(), kind << "." << d.id << ": an edited field is not in the data");
            d.record = std::move(r);
            any = true;
        }
    }
    REQUIRE_MESSAGE(any, "no definitions of kind " << kind);
    return c;
}
// A content set with a fixture's history.guilds edits and windows.
inline wd::ContentSet guild_content(const wd::ContentSet& base, const Tuning& t) {
    wd::ContentSet c = p503api::with_history(base, "guilds", edits_of(t));
    if (t.i.count("guild_open_permille") != 0U) {
        c = with_kind_fields(c, "guild", {{"open_permille", t.at("guild_open_permille")},
                                          {"late_permille", t.at("guild_late_permille")}});
    }
    return c;
}
// The 10.4 values of a content set's history.guilds (absent: the code default; a 0.36.0 content set has none).
inline Tuning tuning_of(const wd::ContentSet& c) {
    Tuning t;
    for (const Field& f : fields()) {
        if (!f.record) {
            t.i[f.name] = p508api::tuning_or(c, "guilds", f.name, f.code_default[0]);
            continue;
        }
        std::vector<std::int64_t> xs = f.code_default;
        for (const wd::KindContent& k : c.kinds) {
            if (k.kind != "history") continue;
            for (const wd::Definition& d : k.definitions) {
                if (d.id != "guilds") continue;
                const wd::Value* v = d.record.find(f.name);
                if (v == nullptr) continue;
                for (std::size_t j = 0; j < 3U; ++j) xs[j] = v->as_record().get_int(motive_keys()[j]);
            }
        }
        t.r[f.name] = xs;
    }
    return t;
}
// The windows of a content set's guild definitions (order -> (open, late)); empty when the kind is absent.
inline std::map<std::int64_t, std::pair<std::int64_t, std::int64_t>> windows_of(const wd::ContentSet& c) {
    std::map<std::int64_t, std::pair<std::int64_t, std::int64_t>> out;
    for (const wd::KindContent& k : c.kinds) {
        if (k.kind != "guild") continue;
        for (const wd::Definition& d : k.definitions) {
            out[d.record.get_int("order")] = {d.record.get_int("open_permille"), d.record.get_int("late_permille")};
        }
    }
    return out;
}

// The founder words of a content set's guild definitions (order -> words); integration part 3: calibration changed
// the founder lists after 10.2's transcription (guild_defs), so the checks read the content's own.
inline std::map<std::int64_t, std::vector<std::string>> founders_of(const wd::ContentSet& c) {
    std::map<std::int64_t, std::vector<std::string>> out;
    for (const wd::KindContent& k : c.kinds) {
        if (k.kind != "guild") continue;
        for (const wd::Definition& d : k.definitions) {
            std::vector<std::string> ws;
            const wd::Value* v = d.record.find("founders");
            if (v != nullptr) {
                for (const wd::Value& x : v->as_array()) ws.push_back(x.as_string());
            }
            out[d.record.get_int("order")] = ws;
        }
    }
    return out;
}

// Contents (cached): the shipped content (0.37.0 game/data), guilds-small, guilds-forced and zero over it.
inline const wd::ContentSet& shipped() { return chrono_test::shipped_guilds(); }   // guilds on (integration part 2)
inline const wd::ContentSet& small_content() {
    static const wd::ContentSet c = guild_content(shipped(), fixture("guilds-small"));
    return c;
}
inline const wd::ContentSet& forced_content() {
    static const wd::ContentSet c = guild_content(shipped(), fixture("guilds-forced"));
    return c;
}
inline const wd::ContentSet& zero_content() {
    static const wd::ContentSet c = guild_content(shipped(), fixture("zero"));
    return c;
}
// guilds-small with further history.guilds edits (a scenario of 18.2), not cached.
inline wd::ContentSet small_with(const std::map<std::string, std::int64_t>& more) {
    Tuning t = fixture("guilds-small");
    for (const auto& [k, v] : more) t.i[k] = v;
    return guild_content(shipped(), t);
}

// A generated world (cached per process). With the environment variable UNMAPPED_FA03_KEEP_WORLDS set to a
// directory, each world is also copied there as <tag>-<seed>-<size>[-t<threads>].db, for the reference's
// check-world (fa_03_guilds_reference.py check-world DB --tuning NAME --replay).
inline std::string keep_worlds_dir() {
#if defined(_MSC_VER)
    char* value = nullptr;
    std::size_t len = 0;
    if (_dupenv_s(&value, &len, "UNMAPPED_FA03_KEEP_WORLDS") != 0 || value == nullptr) return {};
    std::string out(value);
    std::free(value);
    return out;
#else
    const char* value = std::getenv("UNMAPPED_FA03_KEEP_WORLDS");
    return value == nullptr ? std::string() : std::string(value);
#endif
}
inline std::string kept(const std::string& path, const std::string& name) {
    const std::string dir = keep_worlds_dir();
    if (!dir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        std::filesystem::copy_file(path, std::filesystem::path(dir) / (name + ".db"),
                                   std::filesystem::copy_options::overwrite_existing, ec);
    }
    return path;
}
inline std::string generated(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return kept(p508api::generated(seed, size, content, "fa03-" + tag, threads),
                tag + "-" + std::to_string(seed) + "-" + std::to_string(size) +
                    (threads == 1 ? std::string() : "-t" + std::to_string(threads)));
}
inline std::string generated_civs4(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                   const std::string& tag) {
    return kept(fa01api::generated_civs4(seed, size, content, "fa03-" + tag),
                tag + "-" + std::to_string(seed) + "-" + std::to_string(size));
}
// A world with --races `races` (16.4's variants and 18.3's `renegade`), cached per process.
inline std::string generated_races(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                   const std::string& tag, const std::string& races) {
    static std::map<std::string, std::string> cache;
    const std::string key = tag + "-" + std::to_string(seed) + "-" + std::to_string(size);
    if (const auto it = cache.find(key); it != cache.end()) return it->second;
    const chrono_api::Params p = chrono_test::params_with(6000, chrono_test::races_of_text(races));
    const std::string path = chrono_test::world_dir().file("fa03-" + key + ".db");
    const worldgen::WorldParams wp = chrono_test::world_params(seed, size, p, content, std::nullopt, 1);
    REQUIRE(worldgen::generate_world(wp, content, path, worldgen::db::Overwrite::refuse).ok());
    cache[key] = path;
    return kept(path, key);
}
// A world resumed from chronology (P3-04 16.3; FA-01's integration helper).
inline std::string resumed(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content, const std::string& tag,
                           std::int64_t at) {
    return fa01api::resumed(seed, size, content, "fa03-" + tag, at);
}

// --- Integration: the functions fa_03_api_impl.hpp defines --------------------------------------------------------
//
// timeline_*: Timeline's reads of 13.2 on a world file (load_history, then the read).
// side_word: guild_side_word(side).
// guild_block: the browser's block of guild g (its [guilds] line and chapter lines, display text joined by LF).
// world_without_guilds: a generated world whose history ran with GuildsSubsystem not installed (I0).
// seam_problems: 18.2 item 11 (empty: no problem; "not testable: ..." when no seam exists).
inline std::vector<std::int64_t> timeline_guilds_at(const std::string& path, std::int64_t year);
inline std::int64_t timeline_guild_kind_of(const std::string& path, std::int64_t faction);
inline std::vector<std::int64_t> timeline_chapters_at(const std::string& path, std::int64_t settlement,
                                                      std::int64_t year);
inline std::vector<std::int64_t> timeline_chapter_places_at(const std::string& path, std::int64_t guild,
                                                            std::int64_t year);
inline std::int64_t timeline_guild_house_at(const std::string& path, std::int64_t guild, std::int64_t year);
inline std::string side_word(std::int64_t side);
inline std::string guild_block(const std::string& path, std::int64_t guild);
inline std::string world_without_guilds(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                        const std::string& tag);
inline std::vector<std::string> seam_problems(const wd::ContentSet& content);
// Added at integration (13.3, P4-05 4.4): (event, kind, group) per browser entry, a group's word, the browser's
// search as (type, id), and (id, kind, name) per faction row.
inline std::vector<std::array<std::int64_t, 3>> browser_groups(const std::string& path);
inline std::string group_word(std::int64_t group);
inline std::vector<std::pair<std::int64_t, std::int64_t>> search(const std::string& path, const std::string& query);
inline std::vector<std::pair<std::pair<std::int64_t, std::int64_t>, std::string>> factions(const std::string& path);

}  // namespace fa03api

#if defined(UNMAPPED_FA03_API)
#include "fa_03_api_impl.hpp"
#else
namespace fa03api {
// Stubs until integration (never called: every caller starts with FA03_REQUIRE_INTEGRATED()).
inline std::vector<std::int64_t> timeline_guilds_at(const std::string&, std::int64_t) { return {}; }
inline std::int64_t timeline_guild_kind_of(const std::string&, std::int64_t) { return 0; }
inline std::vector<std::int64_t> timeline_chapters_at(const std::string&, std::int64_t, std::int64_t) { return {}; }
inline std::vector<std::int64_t> timeline_chapter_places_at(const std::string&, std::int64_t, std::int64_t) { return {}; }
inline std::int64_t timeline_guild_house_at(const std::string&, std::int64_t, std::int64_t) { return 0; }
inline std::string side_word(std::int64_t) { return {}; }
inline std::string guild_block(const std::string&, std::int64_t) { return {}; }
inline std::string world_without_guilds(std::uint64_t, std::int64_t, const wd::ContentSet&, const std::string&) {
    return {};
}
inline std::vector<std::string> seam_problems(const wd::ContentSet&) { return {}; }
inline std::vector<std::array<std::int64_t, 3>> browser_groups(const std::string&) { return {}; }
inline std::string group_word(std::int64_t) { return {}; }
inline std::vector<std::pair<std::int64_t, std::int64_t>> search(const std::string&, const std::string&) { return {}; }
inline std::vector<std::pair<std::pair<std::int64_t, std::int64_t>, std::string>> factions(const std::string&) {
    return {};
}
}  // namespace fa03api
#endif

// Every test case that needs the 0.37.0 engine starts with this: before integration it returns (a MESSAGE, no check).
#define FA03_REQUIRE_INTEGRATED()                                                                            \
    do {                                                                                                     \
        if (!fa03api::INTEGRATED || !fa03api::engine_is_037()) {                                             \
            MESSAGE("FA-03 not integrated (define UNMAPPED_FA03_API, generator 0.37.0): case not run");     \
            return;                                                                                          \
        }                                                                                                    \
    } while (false)
