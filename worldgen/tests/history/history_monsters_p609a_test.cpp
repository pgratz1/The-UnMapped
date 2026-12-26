// Spec P6-09a (docs/specs/p6-09a-named-monsters.md r1) 20.3 `worldgen-tests-named-monsters`: the data (4), the
// catalogue (8, 9), the reader checks N1 to N8 by corruption of fixture H33 (11), report v24 on H33 (12) and the
// timeline and index reads (13; the spec's item T-5). Written from the spec before the implementation and NOT
// compiled by the test writer; see p6_09a_api.hpp for the switch and the assumptions.
//
// The cases above the line "integrated" need no 0.61.0 engine: they hold the golden file, the adapter and the port
// together. Every other case starts with P609A_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "../history_report_checks.hpp"
#include "../history_report_fixture.hpp"
#include "../timeline_support.hpp"
#include "p6_09a_checks.hpp"
#include "worldgen/history/data_checks.hpp"

namespace {

namespace fs = std::filesystem;
namespace db = worldgen::db;
namespace wd = worldgen::data;
namespace wh = worldgen::history;
using I64 = std::int64_t;
using p609aapi::arrow;
using p609aapi::split;
using p609aapi::with_tag;

std::string d(I64 x) { return std::to_string(x); }
fs::path named_dir() { return history_test::source_root() / "worldgen" / "tests" / "data" / "named-monsters"; }

// --- data roots in memory -----------------------------------------------------------------------------------------------
wd::MemoryDataRoot memory_root(const fs::path& base) {
    wd::MemoryDataRoot root;
    std::vector<fs::path> dirs;
    for (const auto& e : fs::directory_iterator(base)) {
        if (e.is_directory()) dirs.push_back(e.path());
    }
    std::sort(dirs.begin(), dirs.end());
    for (const fs::path& dir : dirs) {
        wd::MemoryDirectory md{dir.filename().string(), {}};
        std::vector<fs::path> files;
        for (const auto& e : fs::directory_iterator(dir)) files.push_back(e.path());
        std::sort(files.begin(), files.end());
        for (const fs::path& f : files) {
            const std::vector<std::uint8_t> raw = dbtest::read_file(f.string());
            md.entries.push_back({f.filename().string(), std::string(raw.begin(), raw.end()), false});
        }
        root.directories.push_back(std::move(md));
    }
    return root;
}
// `key = ...` replaced in <dir>/<file> (the first line that starts with it), or the line appended; an empty line
// removes the key.
void set_line(wd::MemoryDataRoot& root, const std::string& dir, const std::string& file, const std::string& key,
              const std::string& line) {
    for (wd::MemoryDirectory& md : root.directories) {
        if (md.name != dir) continue;
        for (wd::MemoryEntry& f : md.entries) {
            if (f.name != file) continue;
            std::string out;
            bool done = false;
            for (const std::string& l : split(f.bytes, '\n')) {
                if (!done && l.rfind(key + " =", 0) == 0) {
                    if (!line.empty()) out += line + "\n";
                    done = true;
                } else if (!l.empty()) {
                    out += l + "\n";
                }
            }
            if (!done && !line.empty()) out += line + "\n";
            f.bytes = out;
            return;
        }
    }
    FAIL("no file " << dir << "/" << file);
}
// The messages of the loader, or of the history data checks when the loader accepts.
std::vector<std::string> messages(const wd::MemoryDataRoot& root) {
    auto r = wd::load_content_from_memory(wd::builtin_kinds(), root);
    std::vector<std::string> out;
    const std::vector<wd::LoadError> errs = r.ok() ? wh::check_history_data(*r.value) : r.errors;
    for (const wd::LoadError& e : errs) out.push_back(e.message);
    return out;
}
std::string all(const std::vector<std::string>& ms) {
    std::string s;
    for (const std::string& m : ms) s += "\n  " + m;
    return s;
}
bool any_has(const std::vector<std::string>& ms, const std::string& word) {
    return std::any_of(ms.begin(), ms.end(), [&](const std::string& m) { return m.find(word) != std::string::npos; });
}
struct DataCase {
    const char* name;      // the golden file's `check <name>`
    const char* file;      // monsters/<file>.toml of the named-monsters root
    std::vector<std::pair<std::string, std::string>> lines;   // key, new line
    const char* word;      // a word every refusal must hold (the field); "" = accepted
};
const std::vector<DataCase>& data_cases() {
    static const std::vector<DataCase> v = {
        {"lair-biomes-without-ground", "griffin", {{"lair_biomes", "lair_biomes = [\"fen\"]"}}, "lair_biomes"},
        {"lair-ground-biome-empty", "hag", {{"lair_biomes", "lair_biomes = []"}}, "lair_biomes"},
        {"lair-biomes-unknown", "hag", {{"lair_biomes", "lair_biomes = [\"fen\", \"no_such_biome\"]"}}, "no_such_biome"},
        {"lair-biomes-repeat", "hag", {{"lair_biomes", "lair_biomes = [\"fen\", \"fen\"]"}}, "lair_biomes"},
        {"curse-permille-without-years", "hag", {{"curse_years", "curse_years = 0"}}, "curse_"},
        {"curse-years-without-permille", "hag", {{"curse_permille", "curse_permille = 0"}}, "curse_"},
        {"myth-not-wild-roams", "undead", {{"roams", "roams = 1"}}, "roams"},
        {"myth-not-wild-hero-only", "ymrach", {{"hero_only", "hero_only = true"}}, ""},   // 4.1 check 4 does not name hero_only
        {"myth-not-wild-floor", "undead", {{"floor_rank", "floor_rank = 1"}}, "floor_rank"},
        {"myth-not-wild-lair-ground", "ymrach", {{"lair_ground", "lair_ground = \"high\""}}, "lair_ground"},
        {"roams-with-overruns", "griffin", {{"overruns", "overruns = [\"hamlet\"]"}, {"overrun_permille", "overrun_permille = 500"}}, "roam"},
        {"wild-no-habitat", "lake_serpent", {{"shore_weight", "shore_weight = 0"}}, "biome"},
        {"wild-shore-only", "lake_serpent", {}, ""},
        {"range-id-rank", "griffin", {{"id_rank", "id_rank = 101"}}, "id_rank"},
        {"range-roams", "griffin", {{"roams", "roams = 5"}}, "roams"},
        {"range-curse", "hag", {{"curse_permille", "curse_permille = 501"}}, "curse_permille"},
        {"enum-lair-ground", "griffin", {{"lair_ground", "lair_ground = \"cave\""}}, "lair_ground"},
        {"enum-prey", "griffin", {{"prey", "prey = \"lake\""}}, "prey"},
        // critic round (impl notes 10.1): near_people closes the chain of monster_myth_wild; monster_own_water follows it
        {"myth-not-wild-near-people", "undead", {{"near_people", "near_people = true"}}, "near_people needs wake 'wild'"},
        {"myth-not-wild-chain-floor-before-near", "ymrach", {{"floor_rank", "floor_rank = 1"}, {"near_people", "near_people = true"}},
         "floor_rank needs wake 'wild'"},
        {"near-people-wild", "griffin", {{"near_people", "near_people = true"}}, ""},
        {"own-water-prey-any", "griffin", {{"own_water", "own_water = true"}}, "own_water needs prey 'shore'"},
        {"own-water-prey-shore", "griffin", {{"own_water", "own_water = true"}, {"prey", "prey = \"shore\""}}, ""},
        {"own-water-off-prey-shore", "lake_serpent", {{"own_water", "own_water = false"}}, ""},
        {"near-people-and-own-water-not-wild", "ymrach", {{"near_people", "near_people = true"}, {"own_water", "own_water = true"}},
         "own_water needs prey 'shore'"},
        {"own-water-with-roams-and-overruns", "griffin",
         {{"own_water", "own_water = true"}, {"overruns", "overruns = [\"hamlet\"]"}, {"overrun_permille", "overrun_permille = 500"}},
         "own_water needs prey 'shore'"},
    };
    return v;
}

// --- H33 -----------------------------------------------------------------------------------------------------------------
const std::string& h33_path() {
    static const std::string p = hrtest::fixture_world("h33-v24");
    return p;
}
std::string corrupt_of(const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("p609a-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(h33_path()));
    REQUIRE_MESSAGE(db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}
struct ReaderCase {
    const char* name;   // the golden file's `reader <name>`; the reference's READER_CASES makes the same edit
    const char* sql;
    const char* check;  // the check's mark in the message
};
const std::vector<ReaderCase>& reader_cases() {
    static const std::vector<ReaderCase> v = {
        // on the ended lair 111: on an open site the older check "end columns disagree" fires first
        {"n1-ending-11", "UPDATE site SET ending = 11 WHERE id = 111;", "outside 0 to 10"},
        {"n2-origin-year", "UPDATE site SET origin_year = 9998 WHERE id = 112;", "is not an event of its year naming this site"},
        {"n3-ending-event", "UPDATE site SET ending_event = 2090 WHERE id = 111;", "is not this lair's leaving"},
        {"n4-lair-of-another-monster", "UPDATE site SET monster = 36 WHERE id = 112;", "does not join two lairs of its monster"},
        {"n5-lair-site", "UPDATE monster SET lair_site = 111 WHERE id = 37;", "is not this monster's last lair"},
        {"n6-overlap", "UPDATE site SET ended_year = 4115 WHERE id = 22;", "lair overlaps the next lair"},
        // the engine's reading E-10 (lead ruling L-A20): a stored 0 reads as the absent row, so there is no curse-0 case
        {"n7-curse-1001", "UPDATE event_value SET value = 1001 WHERE event = 2093 AND seq = 3;", "value curse 1001 outside 0 to 1000"},
        {"n7-maimed-2", "UPDATE event_value SET value = 2 WHERE event = 2087 AND seq = 1;", "value maimed 2 outside 0 to 1"},
        // critic round 10.5: `moved` on the griffin's driving off (2090, the cause of the move 2091) is bounded 0 to 1
        {"n7-moved-2", "UPDATE event_value SET value = 2 WHERE event = 2090 AND seq = 2;", "value moved 2 outside 0 to 1"},
        {"n7-floor-2", "UPDATE event_value SET value = 2 WHERE event = 2085 AND seq = 1;", "value floor 2 outside 0 to 1"},
        {"n8-second-floor", "INSERT INTO event_value VALUES (2088, 1, 1);", "a second floor appearance"},
        {"n4-cause", "UPDATE event_cause SET cause = 2089 WHERE event = 2091 AND cause = 2090;", "is not caused by its driving off"},
    };
    return v;
}
std::map<std::string, std::string> golden_reader() {
    std::map<std::string, std::string> out;
    for (const std::string& l : with_tag("reader")) {
        const auto [name, msg] = arrow(l);
        out[name] = msg;
    }
    return out;
}

}  // namespace

TEST_SUITE("history") {

// --- the golden file against the adapter (run before integration) ------------------------------------------------------

TEST_CASE("P6-09a 4, 8, 9, 12: the golden file's absent values, catalogue rows and texts match the adapter") {
    std::map<std::string, std::string> absent;
    for (const std::string& l : with_tag("absent")) absent[split(l, ' ').at(0)] = l.substr(l.find(' ') + 1);
    const p609aapi::Myth none;
    CHECK(absent.at("monster.id_rank") == d(none.id_rank));
    CHECK(absent.at("monster.habitat_min") == d(none.habitat_min));
    CHECK(absent.at("monster.shore_weight") == d(none.shore_weight));
    CHECK(absent.at("monster.lair_ground") == none.lair_ground);
    CHECK(absent.at("monster.lair_biomes") == "[]");
    CHECK(absent.at("monster.prey") == none.prey);
    CHECK(absent.at("monster.hero_only") == "false");
    CHECK(absent.at("monster.roams") == d(none.roams));
    CHECK(absent.at("monster.curse_permille") == d(none.curse_permille));
    CHECK(absent.at("monster.curse_years") == d(none.curse_years));
    CHECK(absent.at("monster.floor_rank") == d(none.floor_rank));
    CHECK(absent.at("monster.near_people") == "false");   // critic round 10.1
    CHECK(absent.at("monster.own_water") == "false");
    CHECK_FALSE(none.near_people);
    CHECK_FALSE(none.own_water);
    CHECK(absent.size() == p609aapi::myth_fields().size() + p609aapi::tuning_fields().size() + 1U);   // and derive.creatures.kin
    for (const p609aapi::TuningField& f : p609aapi::tuning_fields()) {
        CHECK(absent.at(std::string("history.monsters.") + f.name) == d(f.absent));
    }
    const std::set<std::string> cat = [] {
        const auto v = with_tag("catalogue");
        return std::set<std::string>(v.begin(), v.end());
    }();
    CHECK(cat.count("counts kinds " + d(p609aapi::KINDS_SPEC) + " streams " + d(p609aapi::STREAMS_SPEC)) == 1U);
    CHECK(cat.count(std::string("versions generator ") + p609aapi::GENERATOR_SPEC + " schema " + d(p609aapi::SCHEMA_SPEC) +
                    " history_report 24 world_report 21") == 1U);
    CHECK(cat.count(std::string("stream 185 ") + p609aapi::ROAM_STREAM) == 1U);
    CHECK(cat.count("kind 149 monster_moved caused 1 region_use 1 settlement_use 0 salience 35") == 1U);
    CHECK(cat.count("role 149 1 monster 8 1 1") == 1U);
    CHECK(cat.count("role 149 2 lair 9 1 1") == 1U);
    CHECK(cat.count("role 149 3 former 9 1 1") == 1U);
    CHECK(cat.count("value 44 1 floor 1 1 sparse") == 1U);
    CHECK(cat.count("value 48 3 curse 1 1000 sparse") == 1U);
    CHECK(cat.count("value 51 1 maimed 1 1 sparse") == 1U);
    CHECK(cat.count("value 51 2 moved 1 1 sparse") == 1U);   // critic round 10.5 (L-A62)
    CHECK(cat.count(std::string("choice 51 ") + p609aapi::CHOICE_51) == 1U);
    CHECK(cat.count(std::string("template 48 ") + p609aapi::TEMPLATE_48) == 1U);
    CHECK(cat.count(std::string("template 51 ") + p609aapi::TEMPLATE_51) == 1U);
    {   // 10.6: the wasting clause stands before the literal `; ` of the dead; 51 holds the choice and its clause
        const std::string t48 = p609aapi::TEMPLATE_48, t51 = p609aapi::TEMPLATE_51;
        CHECK(t48.find(p609aapi::CLAUSE_48) != std::string::npos);
        CHECK(t48.find(p609aapi::CLAUSE_48) < t48.find("; {dead?"));
        CHECK(t51.find(p609aapi::CHOICE_51) != std::string::npos);
        CHECK(t51.find(p609aapi::CHOICE_51) < t51.find(p609aapi::CLAUSE_51));
        CHECK(t51.find(" back to {monster:its}") == std::string::npos);
    }
    CHECK(cat.count(std::string("template 149 ") + p609aapi::TEMPLATE_149) == 1U);
    CHECK(cat.count(std::string("clause 48 ") + p609aapi::CLAUSE_48) == 1U);
    CHECK(cat.count(std::string("clause 51 ") + p609aapi::CLAUSE_51) == 1U);
    CHECK(cat.count("site_ending 10 moved on") == 1U);
    std::string stats = "stats ";
    for (const std::string& s : p609aapi::stats_keys()) stats += (stats.size() == 6U ? "" : ",") + s;
    CHECK(cat.count(stats) == 1U);
}

TEST_CASE("P6-09a 20.3: the reader cases of the test and of the golden file are the same list") {
    const auto g = golden_reader();
    CHECK(g.at("clean") == "-");
    CHECK(g.size() == reader_cases().size() + 1U);
    for (const ReaderCase& c : reader_cases()) {
        CAPTURE(c.name);
        REQUIRE(g.count(c.name) == 1U);
        CHECK_MESSAGE(g.at(c.name).find(c.check) != std::string::npos, g.at(c.name));
    }
    std::set<std::string> checks;   // every check N1 to N8 has a case
    for (const ReaderCase& c : reader_cases()) checks.insert(std::string(c.name).substr(0, 2));
    CHECK(checks == std::set<std::string>{"n1", "n2", "n3", "n4", "n5", "n6", "n7", "n8"});
}

// --- integrated ---------------------------------------------------------------------------------------------------------

TEST_CASE("P6-09a 4.1, 4.2: the shipped monster kinds, their order and the eleven fields") {
    P609A_REQUIRE_INTEGRATED();
    const wd::ContentSet& c = p609aapi::shipped();
    const auto myths = p609aapi::myths_of(c);
    REQUIRE(myths.size() == 13U);
    for (const auto& [key, want] : p609aapi::shipped_myth()) {
        CAPTURE(key);
        REQUIRE(myths.count(key) == 1U);
        CHECK(myths.at(key) == want);
    }
    for (const std::string& key : p609aapi::old_kind_keys()) {   // 4.1: an absent field reads as its absent value
        CAPTURE(key);
        CHECK(myths.at(key) == p609aapi::Myth{});
    }
    // the eleven fields and the critic round's two close the record, after `digs`, in the spec's order (impl notes
    // 10.1: near_people and own_water follow floor_rank)
    const wd::Definition* hag = p609aapi::definition(c, "monster", "hag");
    REQUIRE(hag != nullptr);
    const std::size_t n = hag->record.size();
    const std::size_t nf = p609aapi::myth_fields().size();
    REQUIRE(nf == 13U);
    REQUIRE(n > nf + 1U);
    CHECK(hag->record.name_at(n - nf - 1U) == "digs");
    for (std::size_t i = 0; i < nf; ++i) CHECK(hag->record.name_at(n - nf + i) == p609aapi::myth_fields()[i]);
    // 10.1: the loader writes the default of an absent field into the record (an old kind holds both as false)
    const wd::Definition* troll = p609aapi::definition(c, "monster", "troll");
    REQUIRE(troll != nullptr);
    REQUIRE(p609aapi::field(*troll, "near_people") != nullptr);
    REQUIRE(p609aapi::field(*troll, "own_water") != nullptr);
    CHECK_FALSE(p609aapi::field(*troll, "near_people")->as_bool());
    CHECK_FALSE(p609aapi::field(*troll, "own_water")->as_bool());
    // the shipped values of the critic round (L-A58, L-A59, L-A62)
    CHECK(p609aapi::int_field(*hag, "wake_rate", -1) == 55);
    REQUIRE(p609aapi::field(*hag, "raid_phrases") != nullptr);
    CHECK(p609aapi::field(*hag, "raid_phrases")->as_array().at(0).as_string() == "came hungry to the doors of");
    // 4.2: the rows the spec fixes for the four kinds
    const auto w = p609aapi::biome_weights(*p609aapi::definition(c, "monster", "hydra"));
    CHECK(w == std::map<std::string, I64>{{"fen", 900}, {"marsh", 700}});
    CHECK(p609aapi::biome_weights(*p609aapi::definition(c, "monster", "lake_serpent")).empty());
    CHECK(p609aapi::int_field(*p609aapi::definition(c, "monster", "griffin"), "overrun_permille", -1) == 0);
    // 4.3
    const auto t = p609aapi::monsters_tuning(c);
    for (const p609aapi::TuningField& f : p609aapi::tuning_fields()) CHECK(t.at(f.name) == f.shipped);
    CHECK(wh::check_history_data(c).empty());
}

TEST_CASE("P6-09a 4.1: the named-monsters root loads, and its four kinds pass the five checks") {
    P609A_REQUIRE_INTEGRATED();
    const std::vector<std::string> ms = messages(memory_root(named_dir()));
    CHECK_MESSAGE(ms.empty(), all(ms));
    const auto myths = p609aapi::myths_of(p609aapi::named_content());
    for (const std::string& k : p609aapi::new_kind_keys()) CHECK(myths.count(k) == 1U);
    CHECK(myths.at("griffin").roams == 2);
    CHECK(myths.at("hydra").hero_only);
}

TEST_CASE("P6-09a 4.1: checks 1 to 5, the ranges and the enums refuse one edit each") {
    P609A_REQUIRE_INTEGRATED();
    std::map<std::string, std::string> want;
    for (const std::string& l : with_tag("check")) want[arrow(l).first] = arrow(l).second;
    for (const DataCase& c : data_cases()) {
        CAPTURE(c.name);
        REQUIRE(want.count(c.name) == 1U);
        wd::MemoryDataRoot root = memory_root(named_dir());
        for (const auto& [key, line] : c.lines) set_line(root, "monsters", std::string(c.file) + ".toml", key, line);
        const std::vector<std::string> ms = messages(root);
        if (std::string(c.word).empty()) {
            CHECK(want.at(c.name) == "-");
            CHECK_MESSAGE(ms.empty(), all(ms));
        } else {
            CHECK(want.at(c.name) != "-");
            CHECK_FALSE(ms.empty());
            CHECK_MESSAGE(any_has(ms, c.word), all(ms));
        }
        // critic round: the impl notes (10.1) give the two new messages word for word, so every message the
        // reference lists for these cases must be among the loader's
        const std::string nm = c.name;
        if (nm.find("near-people") != std::string::npos || nm.find("own-water") != std::string::npos || nm.find("before-near") != std::string::npos) {
            if (want.at(c.name) != "-") {
                std::string rest = want.at(c.name);
                for (;;) {
                    const std::size_t bar = rest.find(" | ");
                    const std::string one = rest.substr(0, bar);
                    CHECK_MESSAGE(any_has(ms, one), one << all(ms));
                    if (bar == std::string::npos) break;
                    rest = rest.substr(bar + 3U);
                }
            }
            // a kind that is not wild and sets near_people is refused for near_people only when no earlier field of
            // the chain is set (the chain names its first field)
            if (nm == "myth-not-wild-chain-floor-before-near") CHECK_FALSE(any_has(ms, "near_people needs wake"));
        }
    }
    // the edges inside the ranges are accepted
    for (const auto& [file, key, line] : std::vector<std::tuple<std::string, std::string, std::string>>{
             {"griffin", "id_rank", "id_rank = 100"}, {"griffin", "roams", "roams = 4"},
             {"hag", "curse_permille", "curse_permille = 500"}, {"hag", "curse_years", "curse_years = 1000"},
             {"hydra", "habitat_min", "habitat_min = 10000000"}, {"lake_serpent", "shore_weight", "shore_weight = 1000"},
             {"griffin", "floor_rank", "floor_rank = 100"}}) {
        CAPTURE(line);
        wd::MemoryDataRoot root = memory_root(named_dir());
        set_line(root, "monsters", file + ".toml", key, line);
        const std::vector<std::string> ms = messages(root);
        CHECK_MESSAGE(ms.empty(), all(ms));
    }
}

TEST_CASE("P6-09a 4.3: the three tuning fields, their ranges and their absent values") {
    P609A_REQUIRE_INTEGRATED();
    for (const p609aapi::TuningField& f : p609aapi::tuning_fields()) {
        CAPTURE(f.name);
        for (const I64 v : {f.lo - 1, f.hi + 1}) {
            wd::MemoryDataRoot root = memory_root(named_dir());
            set_line(root, "history", "monsters.toml", f.name, std::string(f.name) + " = " + d(v));
            const std::vector<std::string> ms = messages(root);
            CHECK_MESSAGE(any_has(ms, f.name), all(ms));
        }
        for (const I64 v : {f.lo, f.hi}) {
            wd::MemoryDataRoot root = memory_root(named_dir());
            set_line(root, "history", "monsters.toml", f.name, std::string(f.name) + " = " + d(v));
            CHECK_MESSAGE(messages(root).empty(), all(messages(root)));
        }
        wd::MemoryDataRoot root = memory_root(named_dir());
        set_line(root, "history", "monsters.toml", f.name, "");
        auto r = wd::load_content_from_memory(wd::builtin_kinds(), root);
        REQUIRE_MESSAGE(r.ok(), chrono_test::errors_text(r.errors));
        CHECK(p609aapi::monsters_tuning(*r.value).at(f.name) == f.absent);
    }
}

TEST_CASE("P6-09a 4.3, 14: derive.creatures.kin as shipped; an unknown key, a repeated creature and 17 rows refused") {
    P609A_REQUIRE_INTEGRATED();
    const auto with_kin = [](const std::string& text) {
        wd::MemoryDataRoot root = chrono_test::shipped_memory_root();
        for (wd::MemoryDirectory& md : root.directories) {
            if (md.name != "derive") continue;
            for (wd::MemoryEntry& f : md.entries) {
                if (f.name != "creatures.toml") continue;
                p609aapi::replace_kin(f.bytes, text);
            }
        }
        return root;
    };
    const auto row = [](const std::string& c, const std::string& m) { return "{ creature = \"" + c + "\", monster = \"" + m + "\" }"; };
    std::string shipped = "kin = [";
    for (const auto& [c, m] : p609aapi::shipped_kin()) shipped += (shipped.size() == 7U ? "" : ", ") + row(c, m);
    CHECK_MESSAGE(messages(with_kin(shipped + "]")).empty(), all(messages(with_kin(shipped + "]"))));
    CHECK_MESSAGE(messages(with_kin("kin = []")).empty(), "an empty kin is accepted");
    CHECK(any_has(messages(with_kin("kin = [" + row("marsh_hag", "hag") + "]")), "marsh_hag"));
    CHECK(any_has(messages(with_kin("kin = [" + row("fen_hag", "crone") + "]")), "crone"));
    CHECK_FALSE(messages(with_kin("kin = [" + row("griffin", "griffin") + ", " + row("griffin", "hag") + "]")).empty());
    std::string many = "kin = [";
    for (int i = 0; i < 17; ++i) many += (i == 0 ? "" : ", ") + row("great_bat", "troll");
    CHECK_FALSE(messages(with_kin(many + "]")).empty());
}

TEST_CASE("P6-09a 8, 9: a generated world's catalogue holds kind 149, its roles and the three appended values") {
    P609A_REQUIRE_INTEGRATED();
    const p602_check::World W = p602_check::rows_of(p609aapi::generated(0, 512, p609aapi::named_content(), "named"));
    const auto& w = W.w();
    CHECK(static_cast<I64>(w.rows("event_kind").size()) == p609aapi::KINDS_SPEC);
    REQUIRE(w.kid.count("monster_moved") == 1U);
    CHECK(w.kid.at("monster_moved") == p609aapi::KIND_MOVED);
    const auto& roles = w.role_seq.at(p609aapi::KIND_MOVED);
    CHECK(roles.at("monster") == 1);
    CHECK(roles.at("lair") == 2);
    CHECK(roles.at("former") == 3);
    CHECK(roles.size() == 3U);
    CHECK(w.value_seq.count(p609aapi::KIND_MOVED) == 0U);
    CHECK(w.value_seq.at(w.kid.at("monster_appeared")).at("floor") == 1);
    CHECK(w.value_seq.at(w.kid.at("monster_raid")).at("curse") == 3);
    CHECK(w.value_seq.at(w.kid.at("monster_driven_off")).at("maimed") == 1);
    CHECK(w.value_seq.at(w.kid.at("monster_driven_off")).at("moved") == 2);   // critic round 10.5
    CHECK(w.value_seq.at(w.kid.at("monster_driven_off")).size() == 2U);
    for (const p508_check::Row& r : w.rows("event_kind")) {   // 8.2 and the critic round's 10.6: the stored templates
        if (p508_check::I(r, 0) == p609aapi::KIND_MOVED) CHECK(p508_check::S(r, r.size() - 1U) == p609aapi::TEMPLATE_149);
        if (p508_check::I(r, 0) == 48) CHECK(p508_check::S(r, r.size() - 1U) == p609aapi::TEMPLATE_48);
        if (p508_check::I(r, 0) == 51) CHECK(p508_check::S(r, r.size() - 1U) == p609aapi::TEMPLATE_51);
    }
    // 10.6: the hag's first raid phrase as stored in monster_kind.raid_phrases (joined by `|`)
    for (const p508_check::Row& r : p609a_check::table_rows(p609aapi::generated(0, 512, p609aapi::named_content(), "named"), "monster_kind")) {
        if (p508_check::S(r, 1) == "hag") CHECK(p508_check::S(r, r.size() - 1U).rfind("came hungry to the doors of|", 0) == 0);
    }
    const std::string path = p609aapi::generated(0, 512, p609aapi::named_content(), "named");
    CHECK(p609a_check::meta_of(path, "schema_version") == d(p609aapi::SCHEMA_SPEC));
    CHECK(p609a_check::meta_of(path, "generator_version") == p609aapi::GENERATOR_SPEC);
}

TEST_CASE("P6-09a 11: H33 is read by both readers, and the port finds nothing") {
    P609A_REQUIRE_INTEGRATED();
    const db::WorldReader r = chrono_test::open_world(h33_path());
    const auto e = eng::view_error(r);
    CHECK_MESSAGE(!e.has_value(), (e ? e->message : std::string()));
    CHECK(wh::read_history_tables(r).ok());
    const auto port = p609a_check::reader_problems(p602_check::rows_of(h33_path()));
    CHECK_MESSAGE(port.empty(), all(port));
}

TEST_CASE("P6-09a 11: N1 to N8, each by one corruption of H33; both readers give the same first error") {
    P609A_REQUIRE_INTEGRATED();
    const auto g = golden_reader();
    for (const ReaderCase& c : reader_cases()) {
        const std::string case_name = c.name;
        CAPTURE(case_name);
        const std::string path = corrupt_of(c.name, c.sql);
        const db::WorldReader r = chrono_test::open_world(path);
        const auto e = eng::view_error(r);
        REQUIRE_MESSAGE(e.has_value(), "HistoryView::load accepted " << c.name);
        CHECK(e->code == db::ErrorCode::corrupt_layer);
        const auto t = wh::read_history_tables(r);
        REQUIRE_FALSE(t.ok());
        CHECK(t.error().message == e->message);
        // An older reader check may fire first on the same edit (tests notes, "Reader cases"); when the first error
        // is one of N1 to N8 it is the reference's.
        // Lead ruling L-A15: on these two edits an older check of the site and monster rows fires before N4 and N6
        // (the readers run one pass per table); the port alone is compared then.
        const bool is_n = e->message.find(c.check) != std::string::npos;
        const bool older_first = case_name == "n4-lair-of-another-monster" || case_name == "n6-overlap";
        if (older_first && !is_n) {
            MESSAGE(case_name << ": an older check fires first: " << e->message);
        } else {
            CHECK_MESSAGE(is_n, e->message);
        }
        if (is_n) CHECK(e->message == g.at(c.name));
        const auto port = p609a_check::reader_problems(p602_check::rows_of(path));
        REQUIRE_FALSE(port.empty());
        CHECK(port.front() == g.at(c.name));
    }
}

TEST_CASE("P6-09a 12: report v24 on H33, both levels, against the reference's hashes and lines") {
    P609A_REQUIRE_INTEGRATED();
    for (const std::string& l : with_tag("h33-v24")) {
        const auto w = split(l, ' ');
        if (w.at(0) == "full" || w.at(0) == "summary") {
            const std::string text =
                hrtest::report_of(h33_path(), w[0] == "full" ? hrtest::HistoryLevel::full : hrtest::HistoryLevel::summary);
            CHECK(text.rfind(std::string(p609aapi::REPORT_HEADER_SPEC) + "\n", 0) == 0);
            if (worldgen::sha256_hex(text) != w.at(1)) {   // the engine's text, to compare with the reference's
                const fs::path out = fs::temp_directory_path() / ("p609a-h33-" + w[0] + ".engine.txt");
                std::ofstream(out, std::ios::binary) << text;
                MESSAGE("the engine's report is written to " << out.string());
            }
            CHECK_MESSAGE(worldgen::sha256_hex(text) == w.at(1), "h33-v24 " << w[0]);
        } else if (w.at(0) == "line" && w.at(1) == "full") {
            const std::string line = l.substr(10);
            const std::string text = hrtest::report_of(h33_path(), hrtest::HistoryLevel::full);
            CHECK_MESSAGE(("\n" + text).find("\n" + line + "\n") != std::string::npos, line);
        }
    }
    // the committed expected lines (worldgen/tests/data/history-report/h33-v24.expected.txt)
    const std::string full = hrtest::report_of(h33_path(), hrtest::HistoryLevel::full);
    CHECK(full.find("moved on") != std::string::npos);                     // site ending 10
    CHECK(full.find("; lairs 2") != std::string::npos);                    // a monster that moved
    CHECK(full.find("; maimed 1") != std::string::npos);
    CHECK(full.find("took a new lair at") != std::string::npos);           // kind 149's template
    CHECK(full.find("and a wasting lay on the land for 40 years") != std::string::npos);
    CHECK(full.find("its wounds closed, and it was not slain") != std::string::npos);
    // critic round 10.6 (L-A55, L-A62): the wasting clause stands before the dead; a driving off that the move
    // follows reads "from its lair", one that no move follows "back to its lair"
    CHECK(full.find(", and a wasting lay on the land for 40 years; 12 died.") != std::string::npos);
    CHECK(full.find("died, and a wasting lay") == std::string::npos);
    CHECK(full.find("drove Aruth Goldwing from its lair") != std::string::npos);
    CHECK(full.find("drove Zog the Many-Headed back to its lair") != std::string::npos);
    CHECK(full.find("laid a wasting on") == std::string::npos);   // the hag's old first phrase is gone
    // 10.5: the stored rows: moved = 1 on 2090 only; the maimed hydra's 2087 holds maimed alone
    const p602_check::World W = p602_check::rows_of(h33_path());
    CHECK(W.val(2090, "moved").value_or(0) == 1);
    CHECK_FALSE(W.val(2090, "maimed").has_value());
    CHECK(W.val(2087, "maimed").value_or(0) == 1);
    CHECK_FALSE(W.val(2087, "moved").has_value());
    CHECK(W.causes(2091) == std::vector<I64>{2090});
    // the full report's value list leaves a 0 of the sparse values out
    for (const std::string& line : split(full, '\n')) {
        if (line.find(" e2087 ") != std::string::npos) CHECK(line.find("moved=") == std::string::npos);
        if (line.find(" e2090 ") != std::string::npos) {
            CHECK(line.find("moved=1") != std::string::npos);
            CHECK(line.find("maimed=") == std::string::npos);
        }
    }
}

TEST_CASE("P6-09a 13 (T-5): the timeline follows a moved monster's lair, and the old lair ends with code 10") {
    P609A_REQUIRE_INTEGRATED();
    const db::WorldReader r = tltest::open_reader(h33_path());
    const wh::LoadedHistory h = tltest::load(r);
    const wh::Timeline& t = h.timeline;
    // m37 the griffin: lair si111 (region 14) from its appearance, si112 (region 5) from the move, all in 9999
    const wh::MonsterState before = t.monster_at(37, 9998);
    CHECK_FALSE(before.alive);
    const wh::MonsterState after = t.monster_at(37, 9999);
    CHECK(after.alive);
    CHECK(after.lair_site == 112);
    CHECK(after.region == 5);
    CHECK_FALSE(after.awake);   // driven off: asleep
    const wh::SiteState old = t.site_at(111, 9999);
    CHECK_FALSE(old.open);
    CHECK(old.ending == p609aapi::SITE_ENDING_MOVED_ON);
    CHECK(old.monster == 37);
    const wh::SiteState now = t.site_at(112, 9999);
    CHECK(now.open);
    CHECK(now.kind == p609aapi::LAIR);
    CHECK(now.monster == 37);
    CHECK(now.region == 5);
    // the hydra, maimed and driven off, keeps its lair
    CHECK(t.monster_at(36, 9999).lair_site == 110);
    CHECK(t.site_at(110, 9999).open);
    const auto ex = t.sites_existing(9999);
    for (const I64 s : {110, 111, 112, 113}) CHECK(std::find(ex.begin(), ex.end(), s) != ex.end());
}

}  // TEST_SUITE
