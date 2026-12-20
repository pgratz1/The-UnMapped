// P6-08a creatures of place and land moods (docs/specs/p6-08a-creatures-of-place.md r1), 23.1
// `worldgen-tests-creatures`: the data (10, 11), the meta keys (13.3) and the reader checks (15).
//
// Run now: the golden file's constant, code, field and meta lines against the spec's values in p6_08a_checks.hpp and
// the adapter; the fixture tunings of worldgen/tests/data/creatures within the field bounds; the grid names of the
// golden against grids.txt. After integration: the shipped tunings and MoodsTuning{}/CreaturesTuning{} against the
// field lines, the fixture and shipped data roots load clean, a bad creature file is refused, and corrupt copies of a
// creatures-small world give the readers' first errors of 15.

#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include <doctest/doctest.h>
#include <sqlite3.h>

#include "p6_08a_api.hpp"

namespace {

using namespace p608a_f;
namespace fs = std::filesystem;

void exec_sql(const std::string& path, const std::string& text) {
    sqlite3* db = nullptr;
    REQUIRE(sqlite3_open_v2(path.c_str(), &db, SQLITE_OPEN_READWRITE, nullptr) == SQLITE_OK);
    char* err = nullptr;
    const int rc = sqlite3_exec(db, text.c_str(), nullptr, nullptr, &err);
    const std::string msg = err != nullptr ? err : "";
    sqlite3_free(err);
    sqlite3_close(db);
    REQUIRE_MESSAGE(rc == SQLITE_OK, msg);
}
std::string corrupt_copy(const std::string& from, const std::string& tag, const std::string& sql) {
    const fs::path to = fs::temp_directory_path() / ("unmapped-p608a-" + std::to_string(dbtest::process_id()) + "-" + tag + ".db");
    fs::remove(to);
    fs::copy_file(fs::path(from), to);
    exec_sql(to.string(), sql);
    return to.string();
}
struct Field {
    std::string table, name;
    I64 lo = 0, hi = 0, value = 0;
};
std::vector<Field> golden_fields() {
    std::vector<Field> out;
    for (const std::string& l : golden_with("field ")) {
        const std::vector<std::string> w = words(l);
        REQUIRE(w.size() == 6);
        out.push_back({w[1], w[2], std::stoll(w[3]), std::stoll(w[4]), std::stoll(w[5])});
    }
    return out;
}
std::map<std::string, I64> golden_values(const std::string& table) {
    std::map<std::string, I64> out;
    for (const Field& f : golden_fields()) {
        if (f.table == table) out[f.name] = f.value;
    }
    return out;
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-08a 23.5: the golden's constants are the spec's and the adapter's") {
    const std::vector<std::string> want = {"constant version " + std::string(p608aapi::GENERATOR_SPEC),
                                           "constant schema " + d(p608aapi::SCHEMA_SPEC),
                                           "constant report_header " + std::string(p608aapi::REPORT_HEADER_SPEC),
                                           "constant streams " + d(p608aapi::STREAMS_SPEC),
                                           "constant stream 173 derive.moods.focus",
                                           "constant stream 174 derive.creatures.fill",
                                           "constant stream 175 derive.creatures.kind",
                                           "constant stream 176 derive.creatures.count",
                                           "constant glyph creature " + d(p608aapi::GLYPH_CREATURE),
                                           "constant glyph focus " + d(p608aapi::GLYPH_FOCUS),
                                           "constant tables land_mood creature_kind creature_rule creature_place"};
    CHECK(golden_with("constant ") == want);
}

TEST_CASE("P6-08a 4.1, 9, 10.1: the golden's mood, source, nature, temper, anchor and role codes are the spec's words") {
    std::vector<std::string> want;
    for (int i = 1; i <= 3; ++i) want.push_back("code mood " + d(i) + " " + mood_words()[static_cast<std::size_t>(i)]);
    for (int s = 1; s <= 18; ++s) want.push_back("code source " + d(s) + " " + d(source_mood(s)) + " " + source_words()[static_cast<std::size_t>(s)]);
    for (int i = 1; i <= 8; ++i) want.push_back("code nature " + d(i) + " " + nature_words()[static_cast<std::size_t>(i)]);
    for (int i = 1; i <= 3; ++i) want.push_back("code temper " + d(i) + " " + temper_words()[static_cast<std::size_t>(i)]);
    for (int i = 1; i <= 14; ++i) want.push_back("code anchor " + d(i) + " " + anchor_words()[static_cast<std::size_t>(i)]);
    for (int i = 1; i <= 5; ++i) want.push_back("code role " + d(i) + " " + role_words()[static_cast<std::size_t>(i)]);
    const std::vector<std::string> got = golden_with("code ");
    REQUIRE(got.size() >= want.size());
    CHECK(std::vector<std::string>(got.begin(), got.begin() + static_cast<std::ptrdiff_t>(want.size())) == want);
}

TEST_CASE("P6-08a 11.2, 11.3, 13.3 (T-1, T-2): 26 moods and 25 creatures fields, and their meta keys in key order") {
    std::vector<std::string> m, c;
    for (const Field& f : golden_fields()) {
        CHECK(f.lo <= f.value);
        CHECK(f.value <= f.hi);
        (f.table == "moods" ? m : c).push_back(f.name);
    }
    CHECK(m == moods_fields());
    CHECK(c == creatures_fields());
    std::string mk = "meta moods", ck = "meta creatures";
    for (const std::string& k : moods_meta_keys()) mk += " " + k;
    for (const std::string& k : creatures_meta_keys()) ck += " " + k;
    CHECK(golden_with("meta ") == std::vector<std::string>{mk, ck});
    CHECK(moods_meta_keys().size() == 28U);
    CHECK(creatures_meta_keys().size() == 29U);
}

TEST_CASE("P6-08a 23.4: the creatures-small fixture tunings hold every field within its bounds") {
    for (const char* t : {"moods", "creatures"}) {
        CAPTURE(t);
        const std::map<std::string, I64> fx = read_ints(source_path(std::string("worldgen/tests/data/creatures/derive/") + t + ".toml"));
        std::size_t n = 0;
        for (const Field& f : golden_fields()) {
            if (f.table != t) continue;
            ++n;
            CAPTURE(f.name);
            REQUIRE(fx.count(f.name) == 1U);
            CHECK(fx.at(f.name) >= f.lo);
            CHECK(fx.at(f.name) <= f.hi);
        }
        CHECK(fx.size() == n);
    }
}

TEST_CASE("P6-08a 23.2: every hand grid of grids.txt has its two golden lines, in file order") {
    std::vector<std::string> names;
    for (const std::string& l : file_lines(source_path("worldgen/tests/data/creatures/grids.txt"))) {
        if (l.rfind("grid ", 0) == 0) names.push_back(words(l)[1]);
    }
    REQUIRE(names.size() == 13U);
    std::vector<std::string> got;
    for (const std::string& l : golden_with("grid ")) {
        const std::vector<std::string> w = words(l);
        REQUIRE(w.size() == 5);
        if (w[2] == "land_mood") got.push_back(w[1]);
    }
    CHECK(got == names);
    CHECK(golden_with("grid ").size() == 2 * names.size());
}

TEST_CASE("P6-08a 11: the shipped tunings, MoodsTuning{} and CreaturesTuning{} are the golden's field values") {
    P608A_REQUIRE_INTEGRATED();
    CHECK(p608aapi::moods_tuning(p608aapi::shipped()) == golden_values("moods"));
    CHECK(p608aapi::creatures_tuning(p608aapi::shipped()) == golden_values("creatures"));
    CHECK(p608aapi::default_moods() == golden_values("moods"));
    CHECK(p608aapi::default_creatures() == golden_values("creatures"));
    CHECK(read_ints(source_path("game/data/derive/moods.toml")) == golden_values("moods"));
    CHECK(read_ints(source_path("game/data/derive/creatures.toml")) == golden_values("creatures"));
}

TEST_CASE("P6-08a 10, 11.1: the shipped root loads clean, the shipped roster has the golden's 27 keys in key order") {
    P608A_REQUIRE_INTEGRATED();
    CHECK(p608aapi::data_messages(source_path("game/data")).empty());
    const std::string w = p608aapi::generated(0, 512, p608aapi::shipped(), "shipped");
    std::vector<std::string> want;
    for (const std::string& l : golden_with("roster kind ")) want.push_back(words(l)[3]);
    CHECK(want.size() == 27U);
    CHECK(p608aapi::index_kind_keys(w) == want);
}

TEST_CASE("P6-08a 10.4: a creature file with group_min above group_max, or a rule of an unknown anchor, is refused naming its key") {
    P608A_REQUIRE_INTEGRATED();
    const fs::path root = fs::temp_directory_path() / ("unmapped-p608a-data-" + std::to_string(dbtest::process_id()));
    for (const auto& [what, edit] : std::vector<std::pair<std::string, std::string>>{{"group", "group_min = 9\ngroup_max = 2\n"},
                                                                                    {"anchor", "group_min = 1\ngroup_max = 2\n"}}) {
        CAPTURE(what);
        fs::remove_all(root);
        fs::copy(fs::path(source_path("game/data")), root, fs::copy_options::recursive);
        std::ifstream in(source_path("worldgen/tests/data/creatures/creatures/ash_wraith.toml"));
        std::string text, line;
        while (std::getline(in, line)) {
            if (line.rfind("group_min", 0) == 0 || line.rfind("group_max", 0) == 0) continue;
            if (what == "anchor") {
                const std::size_t a = line.find("anchor = \"barrow\"");
                if (a != std::string::npos) line.replace(a, 17, "anchor = \"castle\"");
            }
            text += line + "\n";
        }
        // the group fields go before the places list
        const std::size_t at = text.find("places = [");
        REQUIRE(at != std::string::npos);
        text.insert(at, edit);
        std::ofstream(root / "creatures" / "ash_wraith.toml", std::ios::binary) << text;
        const std::vector<std::string> msgs = p608aapi::data_messages(root.string());
        REQUIRE_FALSE(msgs.empty());
        CHECK(msgs.front().find("ash_wraith") != std::string::npos);
    }
    fs::remove_all(root);
}

TEST_CASE("P6-08a 15: corrupt copies of a creatures-small world give the readers' first errors") {
    P608A_REQUIRE_INTEGRATED();
    const std::string base = p608aapi::generated(0, 512, p608aapi::creatures_small(), "small");
    REQUIRE(p608aapi::index_problem(base) == "");
    const World w = load_world(base);
    REQUIRE(w.moods.size() >= 2U);
    REQUIRE(w.places.size() >= 2U);
    const std::string last_place = d(static_cast<I64>(w.places.size()));
    const struct {
        const char* tag;
        std::string sql, want;
    } cases[] = {
        {"ld1", "DELETE FROM land_mood WHERE id = 1;", "land_mood: md2 is out of place"},
        {"ld2", "UPDATE land_mood SET core = radius + 1 WHERE id = 1;", "land_mood: md1 has a bad value"},
        {"ld2b", "UPDATE land_mood SET source = 19 WHERE id = 1;", "land_mood: md1 has a bad value"},
        {"ld6", "UPDATE meta SET value = '7' WHERE key = 'moods.bless_unplaced';", "meta: moods.bless_unplaced is 7 and does not fit the moods"},
        {"cp3", "UPDATE creature_place SET role = 9 WHERE id = 1;", "creature: place p1 has a bad value"},
        {"cp4", "UPDATE creature_place SET x = -1 WHERE id = 1;", "creature: place p1 has a bad place"},
        {"cp7", "DELETE FROM creature_place WHERE id = " + last_place + ";", "creature: places disagree at the end"},
        {"cp8", "UPDATE meta SET value = '99' WHERE key = 'creatures.floor_added';",
         "creature: meta: creatures.floor_added is 99 and does not fit the places"},
        {"cp0", "UPDATE meta SET value = replace(value, ',creatures', '') WHERE key = 'stages';", "creature: rows in a world without creatures"},
    };
    for (const auto& c : cases) {
        CAPTURE(c.tag);
        const std::string copy = corrupt_copy(base, c.tag, c.sql);
        const std::string got = p608aapi::index_problem(copy);
        CAPTURE(got);
        // T-16: the readers' outer prefix (if any) is the engineer's; the message of 15 must be its tail
        CHECK(got.size() >= c.want.size());
        CHECK(got.find(c.want) != std::string::npos);
        fs::remove(copy);
    }
}

}  // TEST_SUITE
