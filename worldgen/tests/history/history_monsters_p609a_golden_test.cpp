// Spec P6-09a (docs/specs/p6-09a-named-monsters.md r1) 20.3 `worldgen-tests-named-monsters-golden`: the golden file
// worldgen/tests/golden/p6-09a-history.txt (from p6_09a_named_monsters_reference.py; never from C++ output).
//   fixture lines: the named-monsters root on the synthetic geographies of the engine test seam (as the fixtures of
//       p5-02-monsters.txt): the three monster tables by the P0-04 8 hash, the event counts, the kinds and stats;
//   world lines: shipped and named-root worlds at 512 (and 1024 in the suite `named-monsters-slow`). They are
//       `pending` until validation records them (the reference needs a world file of each geography); a pending
//       line is reported with a MESSAGE and is not a failure.
// The slow suite also holds the witnesses of NM5 to NM8 at 1024 (spec 19, 20.3).
// Not compiled by the test writer; see p6_09a_api.hpp.

#include "p3_06_conflict_support.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../history_report_checks.hpp"
#include "p6_09a_property_common.hpp"

namespace {

using namespace conflict_test;

struct MCase {
    std::string head, name, root;   // head: fixture or world
    std::uint64_t seed = 0;
    std::int64_t size = 0, span = 6000;
    std::string races = "all", civs = "auto", intensity = "normal";
    std::map<std::string, std::pair<std::int64_t, std::string>> tables;   // table -> (rows, P0-04 hash)
    std::string events, kinds, reader;
    std::map<std::string, std::string> stat;
    std::map<std::string, std::string> report;   // level -> sha256 of the history report (world cases, 20.4)
};
const std::vector<MCase>& cases() {
    static const std::vector<MCase> v = [] {
        std::vector<MCase> out;
        for (const std::string& l : p609aapi::golden_lines()) {
            const auto w = p609aapi::split(l, ' ');
            if (w[0] == "fixture") {
                REQUIRE(w.size() == 8U);
                MCase c;
                c.head = "fixture";
                c.name = w[1];
                c.seed = std::stoull(w[2]);
                c.span = std::stoll(w[3]);
                c.races = w[4];
                c.civs = w[5];
                c.intensity = w[6];
                c.root = w[7];
                out.push_back(c);
            } else if (w[0] == "world") {
                REQUIRE(w.size() == 5U);
                MCase c;
                c.head = "world";
                c.name = w[1];
                c.seed = std::stoull(w[2]);
                c.size = std::stoll(w[3]);
                c.root = w[4];
                out.push_back(c);
            } else if (!out.empty() && w[0] == out.back().name) {
                MCase& c = out.back();
                if (w.at(1) == "table") c.tables[w.at(2)] = {std::stoll(w.at(3)), w.at(4)};
                if (w.at(1) == "events") c.events = l.substr(c.name.size() + 1);
                if (w.at(1) == "kinds") c.kinds = w.at(2);
                if (w.at(1) == "stat") c.stat[w.at(2)] = w.at(3);
                if (w.at(1) == "reader") c.reader = w.at(2);
                if (w.at(1) == "report") c.report[w.at(2)] = w.at(3);
            }
        }
        return out;
    }();
    return v;
}

std::int64_t count_kind(const Tables& t, std::int64_t kind) {
    std::int64_t n = 0;
    for (const Row& e : t.event) n += at(e, 3) == kind ? 1 : 0;   // event: id, year, end_year, kind
    return n;
}
// Events of `kind` with a non-zero value row at `seq`.
std::int64_t count_value(const Tables& t, std::int64_t kind, std::int64_t seq) {
    std::set<std::int64_t> of_kind;
    for (const Row& e : t.event) {
        if (at(e, 3) == kind) of_kind.insert(at(e, 0));
    }
    std::int64_t n = 0;
    for (const Row& v : t.event_value) n += of_kind.count(at(v, 0)) != 0U && at(v, 1) == seq && at(v, 2) != 0 ? 1 : 0;
    return n;
}
std::string events_line(const Tables& t) {
    const auto d = [](std::int64_t x) { return std::to_string(x); };
    return "events " + d(static_cast<std::int64_t>(t.event.size())) + " appeared " + d(count_kind(t, 44)) + " raid " + d(count_kind(t, 48)) +
           " driven_off " + d(count_kind(t, 51)) + " moved " + d(count_kind(t, 149)) + " floor " + d(count_value(t, 44, 1)) +
           " curse " + d(count_value(t, 48, 3)) + " maimed " + d(count_value(t, 51, 1)) +
           " left " + d(count_value(t, 51, 2));   // critic round 10.5: the driving-offs with moved = 1
}
std::string kinds_line(const Tables& t) {
    std::map<std::string, std::int64_t> id;
    for (const Row& k : t.monster_kind) id[k.at(1).bytes] = at(k, 0);
    std::string s;
    for (const std::string& key : p609aapi::new_kind_keys()) {
        std::int64_t n = 0;
        for (const Row& m : t.monster) n += id.count(key) != 0U && at(m, 2) == id.at(key) ? 1 : 0;
        s += (s.empty() ? "" : "/") + std::to_string(n);
    }
    return s;
}
void check_against(const MCase& g, const Tables& t) {
    CAPTURE(g.name);
    for (const auto& [name, rows] : std::vector<std::pair<std::string, const std::vector<Row>*>>{
             {"beast_population", &t.beast_population}, {"monster", &t.monster}, {"site", &t.site}}) {
        CAPTURE(name);
        REQUIRE(g.tables.count(name) == 1U);
        CHECK(static_cast<std::int64_t>(rows->size()) == g.tables.at(name).first);
        const std::size_t cols = name == "beast_population" ? 4U : name == "monster" ? 11U : 14U;
        CHECK(table_hash(cols, *rows) == g.tables.at(name).second);
    }
    CHECK(events_line(t) == g.events);
    CHECK(kinds_line(t) == g.kinds);
    CHECK(g.stat.at("monsters_moved") == std::to_string(count_kind(t, 149)));
    CHECK(g.stat.at("monsters_maimed") == std::to_string(count_value(t, 51, 1)));
    CHECK(g.stat.at("wastings_laid") == std::to_string(count_value(t, 48, 3)));
    CHECK(g.stat.at("monster_floor") == std::to_string(count_value(t, 44, 1) != 0 ? 1 : 0));
    CHECK(g.stat.at("monsters_new_kinds") == kinds_line(t));
    CHECK(g.reader == "-");
    CHECK(count_value(t, 51, 2) == count_kind(t, 149));   // critic round 10.5: one moved = 1 per monster_moved
}
Tables fixture_run(const MCase& g) {
    CCase c;
    c.kind = "stress";
    c.name = g.name;
    c.seed = g.seed;
    c.span = g.span;
    c.races = g.races;
    c.civs = g.civs;
    c.intensity = g.intensity;
    const worldgen::data::ContentSet& content = p609aapi::named_content();
    // Spec 2: the monsters read the layer `biome`. The synthetic seam has none, and the reference reads a geography
    // without one as "no cell of any biome" (reading T-6); the engine refuses a missing layer, so the test hands it
    // a layer of zeros (no biome has id 0), which is the same statement.
    eng::HistoryInputs in = inputs_of(make_synthetic(g.seed), g.seed, settings_of(c), content);
    if (in.biome_layer.cell_count() == 0U) {
        in.biome_layer = worldgen::db::make_layer_grid(worldgen::db::ElementType::u8, in.water_layer.width, in.water_layer.height);
    }
    return eng::history_stage(content, in);
}
const worldgen::data::ContentSet& content_of_root(const std::string& root) {
    return root == "game/data" ? p609aapi::shipped() : p609aapi::named_content();
}
void check_world(const MCase& g) {
    const worldgen::data::ContentSet& content = content_of_root(g.root);
    const std::string path = p609aapi::generated(g.seed, g.size, content, g.name);
    const db::WorldReader r = open_world(path);
    check_against(g, tables_of_world(r));
    p609a_prop::scan(path, content, g.root == "game/data");
    p609a_prop::stats_match(path, content, hrtest::report_of(path, hrtest::HistoryLevel::full));
    // 20.4: both history reports (the reference's text from the stored tables, recorded after the replay gate)
    REQUIRE(g.report.count("full") == 1U);
    REQUIRE(g.report.count("summary") == 1U);
    CHECK(worldgen::sha256_hex(hrtest::report_of(path, hrtest::HistoryLevel::full)) == g.report.at("full"));
    CHECK(worldgen::sha256_hex(hrtest::report_of(path, hrtest::HistoryLevel::summary)) == g.report.at("summary"));
}
void report_pending() {
    std::int64_t n = 0;
    for (const std::string& l : p609aapi::with_tag("pending")) {
        ++n;
        MESSAGE("p6-09a-history.txt: pending " << l);
    }
    if (n != 0) MESSAGE("P6-09a: " << n << " golden lines are owed by validation (spec 20.2 step 6)");
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("P6-09a 20.3: the golden file holds its synthetic fixtures, and every rule but the maimed hunt fires in one") {
    std::int64_t fixtures = 0, moved = 0, kinds_seen = 0;
    std::set<std::size_t> kinds;
    for (const MCase& g : cases()) {
        if (g.head != "fixture") continue;
        ++fixtures;
        CHECK(g.root == "named-monsters");
        CHECK(g.tables.size() == 3U);
        CHECK(g.reader == "-");
        moved += std::stoll(g.stat.at("monsters_moved"));
        const auto ks = p609aapi::split(g.kinds, '/');
        REQUIRE(ks.size() == 4U);
        for (std::size_t i = 0; i < 4U; ++i) {
            if (ks[i] != "0") kinds.insert(i);
        }
    }
    kinds_seen = static_cast<std::int64_t>(kinds.size());
    CHECK(fixtures >= 5);
    CHECK(moved > 0);
    CHECK(kinds_seen == 4);
}

TEST_CASE("P6-09a 20.3: the fixture root's histories on synthetic geographies against the reference") {
    P609A_REQUIRE_INTEGRATED();
    for (const MCase& g : cases()) {
        if (g.head == "fixture") check_against(g, fixture_run(g));
    }
}

TEST_CASE("P6-09a 20.3: the fixture root's history does not depend on the thread count or on a second run") {
    P609A_REQUIRE_INTEGRATED();
    for (const MCase& g : cases()) {
        if (g.head != "fixture" || g.seed != 6U) continue;
        const Tables a = fixture_run(g), b = fixture_run(g);
        CHECK(table_hashes(a) == table_hashes(b));
    }
}

TEST_CASE("P6-09a 20.3: the 512 world cases against the reference") {
    P609A_REQUIRE_INTEGRATED();
    report_pending();
    for (const MCase& g : cases()) {
        if (g.head == "world" && g.size == 512) check_world(g);
    }
}

}  // TEST_SUITE

TEST_SUITE("named-monsters-slow" * doctest::skip()) {

TEST_CASE("P6-09a 20.3: the 1024 world cases against the reference") {
    P609A_REQUIRE_INTEGRATED();
    for (const MCase& g : cases()) {
        if (g.head == "world" && g.size == 1024) check_world(g);
    }
}

// Spec 19 NM5 to NM8 are shares of worlds, measured by validation; the suite holds one witness of each rule at 1024
// in the named-monsters root (raised rates, so that each fires within a few seeds). A seed list that holds no
// witness is reported as a failure: the fixture root exists to make these fire.
TEST_CASE("P6-09a 19 NM5 to NM8: a maimed hydra, a moved griffin, a wasting and a serpent's shore raid at 1024") {
    P609A_REQUIRE_INTEGRATED();
    const worldgen::data::ContentSet& content = p609aapi::named_content();
    std::int64_t maimed = 0, moved = 0, wastings = 0, shore_raids = 0;
    for (const std::uint64_t seed : {0U, 1U, 2U, 3U}) {
        const std::string path = p609aapi::generated(seed, 1024, content, "named");
        p609a_prop::scan(path, content, false);   // invariants 4 and 5 are NM8's and NM5's hard parts
        const p602_check::World W = p602_check::rows_of(path);
        const p609a_check::Kinds K = p609a_check::kinds_of(path, content);
        for (const std::int64_t e : W.of("monster_driven_off")) maimed += W.val(e, "maimed").value_or(0) != 0 ? 1 : 0;
        moved += static_cast<std::int64_t>(W.of("monster_moved").size());
        for (const std::int64_t e : W.of("monster_raid")) {
            wastings += W.val(e, "curse").value_or(0) != 0 ? 1 : 0;
            const auto m = W.w().monster.find(W.one(e, "monster"));
            shore_raids += m != W.w().monster.end() && K.of(p508_check::I(*m->second, 2)).prey == "shore" ? 1 : 0;
        }
    }
    CHECK_MESSAGE(maimed > 0, "NM5: no maimed hydra in the four named-root worlds");
    CHECK_MESSAGE(moved > 0, "NM6: no monster_moved");
    CHECK_MESSAGE(wastings > 0, "NM7: no wasting laid");
    CHECK_MESSAGE(shore_raids > 0, "NM8: no raid by a lake serpent");
}

}  // TEST_SUITE
