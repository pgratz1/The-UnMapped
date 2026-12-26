// P6-08a creatures of place and land moods (docs/specs/p6-08a-creatures-of-place.md r2), 23.1
// `worldgen-tests-creatures`: the data (10, 11), the meta keys (13.3) and the reader checks (15).
//
// Run now: the golden file's constant, code, field and meta lines against the spec's values in p6_08a_checks.hpp and
// the adapter; the fixture tunings of worldgen/tests/data/creatures within the field bounds; the grid names of the
// golden against grids.txt. After integration: the shipped tunings and MoodsTuning{}/CreaturesTuning{} against the
// field lines, the fixture and shipped data roots load clean, a bad creature file is refused, and corrupt copies of a
// creatures-small world give the readers' first errors of 15.

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <doctest/doctest.h>
#include <sqlite3.h>

#include "p6_08a_api.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/history/draw.hpp"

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
                                           "constant glyph wary " + d(p608aapi::GLYPH_WARY),
                                           "constant glyph friendly " + d(p608aapi::GLYPH_FRIENDLY),
                                           "constant tables land_mood creature_kind creature_rule creature_place"};
    CHECK(golden_with("constant ") == want);
}

TEST_CASE("P6-08a 4.1, 9, 10.1 [r2]: the golden's mood, source, quest, nature, temper, anchor and role codes are the spec's words") {
    std::vector<std::string> want;
    for (int i = 1; i <= 3; ++i) want.push_back("code mood " + d(i) + " " + mood_words()[static_cast<std::size_t>(i)]);
    for (int s = 1; s <= SOURCES; ++s)
        want.push_back("code source " + d(s) + " " + d(source_mood(s)) + " " + source_keys()[static_cast<std::size_t>(s)] + " " +
                       source_words()[static_cast<std::size_t>(s)]);
    for (int i = 0; i <= 4; ++i) want.push_back("code quest " + d(i) + " " + quest_words()[static_cast<std::size_t>(i)]);
    for (int i = 1; i <= 8; ++i) want.push_back("code nature " + d(i) + " " + nature_words()[static_cast<std::size_t>(i)]);
    for (int i = 1; i <= 3; ++i) want.push_back("code temper " + d(i) + " " + temper_words()[static_cast<std::size_t>(i)]);
    for (int i = 1; i <= 15; ++i) want.push_back("code anchor " + d(i) + " " + anchor_words()[static_cast<std::size_t>(i)]);
    for (int i = 1; i <= 6; ++i) want.push_back("code role " + d(i) + " " + role_words()[static_cast<std::size_t>(i)]);
    const std::vector<std::string> got = golden_with("code ");
    REQUIRE(got.size() >= want.size());
    CHECK(std::vector<std::string>(got.begin(), got.begin() + static_cast<std::ptrdiff_t>(want.size())) == want);
}

TEST_CASE("P6-08a 11.2, 11.3, 13.3 [r2, L-1]: 31 moods and 30 creatures fields, and their 37 and 35 meta keys in key order") {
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
    CHECK(moods_fields().size() == 31U);
    CHECK(creatures_fields().size() == 30U);
    CHECK(moods_meta_keys().size() == 37U);
    CHECK(creatures_meta_keys().size() == 35U);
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
    REQUIRE(names.size() == 30U);   // r1's 13, the r2 grids (dark sources, corrupted floor, hearts, friendly, L-7) and [r4] six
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
    // P6-09a 4.3: the shipped file also holds `kin` (pairs, read by the P6-09a suite); the control root's copy is the file without it
    CHECK(read_ints((chrono_test::control_dir() / "derive" / "creatures.toml").string()) == golden_values("creatures"));
}

TEST_CASE("P6-08a 10, 11.1 [r2]: the shipped root loads clean, the shipped roster has the golden's 29 keys in key order") {
    P608A_REQUIRE_INTEGRATED();
    CHECK(p608aapi::data_messages(source_path("game/data")).empty());
    const std::string w = p608aapi::generated(0, 512, p608aapi::shipped(), "shipped");
    std::vector<std::string> want;
    for (const std::string& l : golden_with("roster kind ")) want.push_back(words(l)[3]);
    CHECK(want.size() == 29U);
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

TEST_CASE("P6-08a 9, 10.4, 11.3 [r2]: the quest, noun and sources checks and creatures_friendly refuse a bad file naming it") {
    P608A_REQUIRE_INTEGRATED();
    const fs::path root = fs::temp_directory_path() / ("unmapped-p608a-data-r2-" + std::to_string(dbtest::process_id()));
    const auto edited = [](const std::string& file, const std::string& from, const std::string& to) {
        std::ifstream in(source_path("worldgen/tests/data/creatures/creatures/" + file), std::ios::binary);
        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        const std::size_t at = text.find(from);
        REQUIRE_MESSAGE(at != std::string::npos, file << ": " << from);
        text.replace(at, from.size(), to);
        return text;
    };
    const struct {
        const char* tag;
        std::string file, from, to, want;
    } cases[] = {
        {"quest-missing", "stone_gaze.toml", "quest = \"token\"", "", "a friendly kind needs a quest"},
        {"quest-hostile", "ash_wraith.toml", "temper = \"hostile\"", "temper = \"hostile\"\nquest = \"cure\"", "quest needs temper friendly"},
        // integration r2: the field type of `noun` (the monster noun grammar, spec 9) already refuses a noun without
        // `a ` or `an `, before the kind check runs (a lead point: the grammar also refuses `the `)
        {"noun", "ash_wraith.toml", "noun = \"", "noun = \"x", "starting with 'a ' or 'an '"},
        {"sources-anchor", "ash_wraith.toml", "anchor = \"barrow\"", "anchor = \"barrow\", sources = [\"curse\"]", "sources needs the heart anchor"},
        {"source-key", "ash_wraith.toml", "\"dark_court\"", "\"castle\"", "source castle is not a source"},
    };
    for (const auto& c : cases) {
        CAPTURE(c.tag);
        fs::remove_all(root);
        fs::copy(fs::path(source_path("game/data")), root, fs::copy_options::recursive);
        fs::remove_all(root / "creatures");
        fs::copy(fs::path(source_path("worldgen/tests/data/creatures/creatures")), root / "creatures", fs::copy_options::recursive);
        std::ofstream(root / "creatures" / c.file, std::ios::binary) << edited(c.file, c.from, c.to);
        const std::vector<std::string> msgs = p608aapi::data_messages(root.string());
        REQUIRE_FALSE(msgs.empty());
        const std::string key = c.file.substr(0, c.file.size() - 5);
        const std::string tag(c.tag), first = msgs.front();
        CAPTURE(tag);
        CAPTURE(first);
        CHECK(msgs.front().find(key) != std::string::npos);
        CHECK(msgs.front().find(c.want) != std::string::npos);
    }
    // creatures_friendly (11.3): friendly_min above friendly_max
    fs::remove_all(root);
    fs::copy(fs::path(source_path("game/data")), root, fs::copy_options::recursive);
    {
        std::ifstream in(root / "derive" / "creatures.toml", std::ios::binary);
        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        in.close();
        const std::size_t at = text.find("friendly_min = 1");
        REQUIRE(at != std::string::npos);
        text.replace(at, 16, "friendly_min = 3");
        std::ofstream(root / "derive" / "creatures.toml", std::ios::binary) << text;
    }
    const std::vector<std::string> msgs = p608aapi::data_messages(root.string());
    REQUIRE_FALSE(msgs.empty());
    CHECK(msgs.front().find("friendly_min 3 is above friendly_max 2") != std::string::npos);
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
        {"ld2b", "UPDATE land_mood SET source = 27 WHERE id = 1;", "land_mood: md1 has a bad value"},
        {"ld6", "UPDATE meta SET value = '7' WHERE key = 'moods.bless_unplaced';", "meta: moods.bless_unplaced is 7 and does not fit the moods"},
        {"cp3", "UPDATE creature_place SET role = 9 WHERE id = 1;", "creature: place p1 has a bad value"},
        {"cp3b", "UPDATE creature_place SET role = 7 WHERE id = 1;", "creature: place p1 has a bad value"},
        {"cp1q", "UPDATE creature_kind SET quest = 5 WHERE id = 1;", "creature: kind k1 has a bad value"},
        {"ld6c", "UPDATE meta SET value = '9' WHERE key = 'moods.corrupt_floor_added';",
         "meta: moods.corrupt_floor_added is 9 and does not fit the moods"},
        {"ld6s", "UPDATE meta SET value = '9' WHERE key = 'moods.corrupt_floor_short';",
         "meta: moods.corrupt_floor_short is 9 and does not fit the moods"},
        {"cp8f", "UPDATE meta SET value = '9' WHERE key = 'creatures.friendly_short';",
         "creature: meta: creatures.friendly_short is 9 and does not fit the places"},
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

TEST_CASE("P6-08a 15.2 [r2] CP9: a hostile kind turned friendly gives `<n> friendly creatures` before CP7") {
    P608A_REQUIRE_INTEGRATED();
    const std::string base = p608aapi::generated(0, 512, p608aapi::creatures_small(), "small");
    const World w = load_world(base);
    std::map<I64, I64> temper, placed;
    for (const Cells& k : w.kinds) temper[k[0].integer] = k[6].integer;
    I64 friendly = 0;
    for (const Cells& p : w.places) {
        ++placed[p[1].integer];
        friendly += temper[p[1].integer] == 3 ? 1 : 0;
    }
    I64 pick = 0, most = 0;
    for (const auto& [k, n] : placed) {
        if (temper[k] != 3 && n > most) {
            pick = k;
            most = n;
        }
    }
    REQUIRE(pick != 0);
    const I64 now = friendly + most;
    REQUIRE(now > 2);   // above friendly_max 2 of the fixture
    const std::string copy = corrupt_copy(base, "cp9", "UPDATE creature_kind SET temper = 3, quest = 1 WHERE id = " + d(pick) + ";");
    const std::string got = p608aapi::index_problem(copy);
    CAPTURE(got);
    CHECK(got.find("creature: " + d(now) + " friendly creatures") != std::string::npos);
    fs::remove(copy);
}

TEST_CASE("P6-08a 15.1 [r2] LD7 (T-23): the stored rows of creatures-small meet the corrupted floor; a copy short of it is refused") {
    P608A_REQUIRE_INTEGRATED();
    const std::string base = p608aapi::generated(0, 512, p608aapi::creatures_small(), "small");
    const World w = load_world(base);
    CHECK(corrupt_floor_problem(w) == "");
    // T-23: LD5 and LD6 recompute the floor, so a copy that ends the corrupted rows early fails one of LD5 to LD7;
    // the message must carry the `land_mood: ` prefix and name moods.
    const std::string copy = corrupt_copy(base, "ld7", "UPDATE land_mood SET to_year = from_year + 1 WHERE mood = 1;");
    const std::string got = p608aapi::index_problem(copy);
    CAPTURE(got);
    CHECK(got.find("land_mood: ") != std::string::npos);
    fs::remove(copy);
}

TEST_CASE("P6-08a 17.1 [r2]: report --creatures text from the library is `# worldgen creatures v1` and one line per place") {
    P608A_REQUIRE_INTEGRATED();
    const std::string base = p608aapi::generated(0, 512, p608aapi::creatures_small(), "small");
    const World w = load_world(base);
    const std::vector<std::string> lines = p608aapi::creatures_lines(base);
    REQUIRE(lines.size() == w.places.size() + 1U);
    CHECK(lines[0] == "# worldgen creatures v1");
    for (std::size_t i = 0; i < w.places.size(); ++i) {
        const Cells& p = w.places[i];
        const std::string head = "p" + d(p[0].integer) + " " + d(p[8].integer) + "," + d(p[9].integer) + " ";
        CAPTURE(lines[i + 1]);
        CHECK(lines[i + 1].rfind(head, 0) == 0);
        CHECK(lines[i + 1].substr(head.size()) == p608aapi::index_why(base, p[0].integer));
        CHECK(lines[i + 1].find(" k") == std::string::npos);   // 14.3 [r2]: no tags
    }
}

}  // TEST_SUITE

// Lead ruling L-10 (integration r2): one keyed permutation of the friendly kinds per world (stream 175
// `derive.creatures.kind`, keys (5, kind, 0, 0), ascending draw, ties by kind id); walking it, each kind is placed once
// at its best eligible anchor, before pass S, until friendly_max are placed. So the friendly places are the first rows,
// are no floor places, follow the permutation, and the walk with friendly_max m is a prefix of the walk with m + 1.
TEST_CASE("P6-08a L-10: friendly kinds placed first, once each, in the keyed order of stream 175, a prefix in friendly_max") {
    P608A_REQUIRE_INTEGRATED();
    const auto friendly_rows = [](const std::string& path) {
        const World w = load_world(path);
        std::map<I64, I64> temper;
        for (const Cells& k : w.kinds) temper[k[0].integer] = k[6].integer;
        std::vector<std::pair<I64, std::pair<I64, std::pair<I64, I64>>>> out;   // (id, (kind, (x, y)))
        for (const Cells& p : w.places) {
            if (temper[p[1].integer] == 3) out.push_back({p[0].integer, {p[1].integer, {p[8].integer, p[9].integer}}});
        }
        return std::make_pair(w, out);
    };
    const std::string base = p608aapi::generated(0, 512, p608aapi::creatures_small(), "small");
    const auto [w, rows] = friendly_rows(base);
    REQUIRE_FALSE(rows.empty());
    CHECK(rows.size() <= 2U);
    // the permutation
    const auto seed = static_cast<std::uint64_t>(w.meta_int("seed"));
    std::vector<std::pair<std::uint64_t, I64>> order;
    for (const Cells& k : w.kinds) {
        if (k[6].integer == 3) {
            order.push_back({worldgen::history::draw(worldgen::stream_key(seed, "derive.creatures.kind"), 5U,
                                                     static_cast<std::uint64_t>(k[0].integer), 0U, 0U),
                             k[0].integer});
        }
    }
    std::sort(order.begin(), order.end());
    std::map<I64, std::size_t> rank;
    for (std::size_t i = 0; i < order.size(); ++i) rank[order[i].second] = i;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        CHECK(rows[i].first == static_cast<I64>(i) + 1);   // the first rows
        if (i > 0) CHECK(rank.at(rows[i - 1].second.first) < rank.at(rows[i].second.first));   // permutation order, once each
    }
    for (const Cells& p : w.places) {
        if (p[0].integer <= static_cast<I64>(rows.size())) CHECK(p[13].integer == 0);   // not floor places
    }
    // friendly_max 1 and 3: the walk is a prefix
    for (const I64 m : {I64{1}, I64{3}}) {
        CAPTURE(m);
        const auto c = p608aapi::with_derive(p608aapi::creatures_small(), "creatures", {{"friendly_max", m}});
        const auto [wm, rm] = friendly_rows(p608aapi::generated(0, 512, c, "small-fmax" + d(m)));
        const std::size_t common = std::min(rows.size(), rm.size());
        for (std::size_t i = 0; i < common; ++i) CHECK(rm[i] == rows[i]);
        if (m == 1) CHECK(rm.size() == 1U);
        if (m == 3) CHECK(rm.size() >= rows.size());
    }
}

#if defined(UNMAPPED_P608A_R4)
// [r4] Lead ruling L-18 on Paul's P-4 (2026-12-21): the two friendly places of a world lie in different regions. In the
// friendly pass, a candidate instance of a later kind whose place lies in a region that already holds a friendly place is
// not eligible; no fallback into the same region (one friendly place is allowed); the keyed order, the instance order and
// every draw are unchanged. The hand grids `friendly-region-skip`, `-one-region`, `-floor-region`, `-first-two-regions`
// and `t26-second-giver`, `t26-one-town` are the reference's (T-21); here the same rule on generated worlds.
TEST_CASE("P6-08a r4 L-18 (a): creatures-small seed 2 keeps its first friendly place and moves the second out of its region") {
    P608A_REQUIRE_INTEGRATED();
    // From the reference (r4): r3 placed kind 5 at the heart (266, 113) in region 3, beside kind 4's heart at (266, 112);
    // r4 refuses that instance and takes kind 5's heart in region 2 at (342, 181). Kind 4's place is unchanged.
    const World w = load_world(p608aapi::generated(2, 512, p608aapi::creatures_small(), "small"));
    std::map<I64, I64> temper;
    for (const Cells& k : w.kinds) temper[k[0].integer] = k[6].integer;
    std::vector<const Cells*> fr;
    for (const Cells& p : w.places) {
        if (temper[p[1].integer] == 3) fr.push_back(&p);
    }
    REQUIRE(fr.size() == 2U);
    CHECK((*fr[0])[0].integer == 1);
    CHECK((*fr[0])[1].integer == 4);
    CHECK((*fr[0])[7].integer == 3);
    CHECK((*fr[0])[8].integer == 266);
    CHECK((*fr[0])[9].integer == 112);
    CHECK((*fr[1])[0].integer == 2);
    CHECK((*fr[1])[1].integer == 5);
    CHECK((*fr[1])[7].integer == 2);
    CHECK((*fr[1])[8].integer == 342);
    CHECK((*fr[1])[9].integer == 181);
    CHECK(friendly_region_problems(w).empty());
    // L-18 (c): the second T26 row takes giver 14, not the first row's 2
    const std::vector<T26Row> t = stored_t26(w);
    REQUIRE(t.size() == 2U);
    CHECK(t[0].row[2] == 2);
    CHECK(t[1].row[2] == 14);
    CHECK(t26_text(t) == t26_text(t26_rows(w)));
}

TEST_CASE("P6-08a r4 L-18 (a), (b): at friendly_max 1, 2 and 3 the friendly places of creatures-small seed 0 lie in distinct regions, a prefix") {
    P608A_REQUIRE_INTEGRATED();
    // The fixture has three friendly kinds, so friendly_max 3 lets the walk try all of them: every place it makes lies
    // in a region of its own (or the kind is passed over), and the walk at m is a prefix of the walk at m + 1.
    std::vector<std::vector<std::pair<I64, I64>>> walks;   // (kind, region) per m
    for (const I64 m : {I64{1}, I64{2}, I64{3}}) {
        CAPTURE(m);
        const std::string path = m == 2 ? p608aapi::generated(0, 512, p608aapi::creatures_small(), "small")
                                        : p608aapi::generated(0, 512, p608aapi::with_derive(p608aapi::creatures_small(), "creatures", {{"friendly_max", m}}),
                                                              "small-fmax" + d(m));
        const World w = load_world(path);
        for (const std::string& b : friendly_region_problems(w)) FAIL_CHECK(b);
        for (const std::string& b : t26_giver_problems(w)) FAIL_CHECK(b);
        std::map<I64, I64> temper;
        for (const Cells& k : w.kinds) temper[k[0].integer] = k[6].integer;
        std::vector<std::pair<I64, I64>> walk;
        for (const Cells& p : w.places) {
            if (temper[p[1].integer] == 3) walk.push_back({p[1].integer, p[7].integer});
        }
        CHECK(walk.size() >= 1U);
        CHECK(static_cast<I64>(walk.size()) <= m);
        CHECK(w.meta_int("creatures.friendly_short") == 0);
        walks.push_back(walk);
    }
    for (std::size_t i = 0; i + 1 < walks.size(); ++i) {
        for (std::size_t j = 0; j < walks[i].size() && j < walks[i + 1].size(); ++j) CHECK(walks[i][j] == walks[i + 1][j]);
    }
}

TEST_CASE("P6-08a r4 15.2 CP10: a copy with two friendly places in one region fails CP10, before CP7 and not as CP9") {
    P608A_REQUIRE_INTEGRATED();
    // Turn a non-friendly kind with a place in the region of a friendly place into a friendly kind (with a quest, so CP1
    // holds), and raise the meta friendly_max to 64 so that CP9 holds: the rows stay valid one by one (CP0 to CP6), the
    // friendly places now share a region. Reading T-35: CP10 runs after CP9 and before CP7, as CP9 does, so the first
    // error names it. The spec gives no message: guarded loosely (`CP10` or `region`, never CP9's or CP7's text).
    std::string base;
    I64 pick = 0;
    for (std::uint64_t seed = 0; seed <= 4 && pick == 0; ++seed) {
        base = p608aapi::generated(seed, 512, p608aapi::creatures_small(), "small");
        const World w = load_world(base);
        std::map<I64, I64> temper, count;
        for (const Cells& k : w.kinds) temper[k[0].integer] = k[6].integer;
        std::set<I64> fregions;
        for (const Cells& p : w.places) {
            ++count[p[1].integer];
            if (temper[p[1].integer] == 3) fregions.insert(p[7].integer);
        }
        I64 fewest = 0;
        for (const Cells& p : w.places) {
            const I64 k = p[1].integer;
            if (temper[k] == 3 || fregions.count(p[7].integer) == 0U) continue;
            if (pick == 0 || count[k] < fewest) {
                pick = k;
                fewest = count[k];
            }
        }
    }
    REQUIRE(pick != 0);
    const std::string copy = corrupt_copy(base, "cp10",
                                          "UPDATE creature_kind SET temper = 3, quest = 1 WHERE id = " + d(pick) +
                                              "; UPDATE meta SET value = '64' WHERE key = 'creatures.friendly_max';");
    const std::string got = p608aapi::index_problem(copy);
    CAPTURE(got);
    CHECK(got.find("creature: ") != std::string::npos);
    CHECK(got.find("friendly creatures") == std::string::npos);   // not CP9
    CHECK(got.find("places disagree") == std::string::npos);      // not CP7
    CHECK((got.find("CP10") != std::string::npos || got.find("region") != std::string::npos));
    fs::remove(copy);
}
#endif
