// Spec P6-01 (docs/specs/p6-01-carried-followups.md r1, lead rulings L-1 to L-3) 12, entry
// `worldgen-tests-followups-p601`: 1's templates against the golden p6-01-followups.txt (11.3) and the identity golden
// (11.2), in the shipped root and the test roots; 4's bound (13 refused, 12 accepted); 5's reader cases (one corrupt
// copy per check of Checks::run before relations, each alone and with a bad relation row; a --until regions world and
// a P0 empty world); 6's gate; 9's height boundaries; 10's texts against 11.3's vector.
//
// 1's render vector (hand-built events) is the reference's only: HistoryView::load is the one way to render, and at
// 0.43.0 it runs the digest reader first (5), which refuses a hand-built battle that no war, phase or civilization
// backs; the C++ renderer is checked on the real 71 and 85 of geo-seed-42-512 against 11.3's world case instead (the
// property file; reading T-2 of docs/reviews/p6-01-tests-notes.md).

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

#include "../db_test_support.hpp"
#include "../history_report_fixture.hpp"
#include "../p3_01_history_support.hpp"
#include "p3_03_chronology_support.hpp"
#include "p6_01_api.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/history/data_checks.hpp"
#include "worldgen/history/digest.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/inspect/geography.hpp"
#include "worldgen/inspect/layer_catalogue.hpp"
#include "worldgen/stages/elevation.hpp"

namespace {

namespace fs = std::filesystem;
namespace db = worldgen::db;
namespace wd = worldgen::data;
namespace wh = worldgen::history;

fs::path golden_dir() { return history_test::source_root() / "worldgen" / "tests" / "golden"; }
std::vector<std::string> lines_of(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing " << p.string());
    std::vector<std::string> out;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line[0] != '#') out.push_back(line);
    }
    return out;
}
// `<tag> <rest>` lines of the stage golden: the rest of the first line whose first word(s) are `tag`.
std::string golden(const std::string& tag) {
    for (const std::string& l : lines_of(golden_dir() / "p6-01-followups.txt")) {
        if (l.rfind(tag + " ", 0) == 0) return l.substr(tag.size() + 1);
    }
    return "<none>";
}
std::map<std::int64_t, std::string> identity_templates() {
    std::map<std::int64_t, std::string> m;
    for (const std::string& l : lines_of(golden_dir() / "p6-01-identity.txt")) {
        if (l.rfind("template ", 0) != 0) continue;
        std::istringstream s(l.substr(9));
        std::int64_t id = 0;
        std::string h;
        s >> id >> h;
        m[id] = h;
    }
    return m;
}
std::string sha(const std::string& s) { return worldgen::sha256_hex(std::vector<std::uint8_t>(s.begin(), s.end())); }
std::string lines_hash(const std::vector<std::string>& xs) {
    std::string s;
    for (const std::string& x : xs) s += x + "\n";
    return sha(s);
}

// Recorded from 0.42.0 code on this test's first run (linux-gcc-release; tests notes T-4 and T-5).
const std::string LOAD_REGIONS_042 = "ok";
const std::string LOAD_EMPTY_042 = "ok";
const std::string TAN4_TOP_042 = "163.8400";

const char* const CLAUSE_042 = "{ordered?, with |}{order:all}{ordered? at its side|}";
const char* const CLAUSE_043 = "{ordered?, and |}{order:all}{ordered? fought on the winning side|}";

// --- 1: the templates ------------------------------------------------------------------------------------------------

void check_root_templates(const wh::EventCatalogue& c, const std::string& what) {
    CAPTURE(what);
    const std::map<std::int64_t, std::string> ident = identity_templates();
    REQUIRE(ident.size() == 141U);   // 0.42.0's kinds (P6-02 adds 142 to 148, checked by its own tests)
    REQUIRE(c.kinds.size() == 149U)  /* P6-09a 8.1: kind 149 monster_moved */;
    for (const wh::KindDef& k : c.kinds) {
        CAPTURE(k.key);
        if (k.id == 71 || k.id == 85) {
            // P6-02 11.2 (0.44.0) appends the landing and gate clauses, so the whole template no longer has P6-01's
            // hash; the P6-01 clause is checked here and the template with P6-02's clauses taken out below
            CHECK(k.templ.find(CLAUSE_043) != std::string::npos);
            CHECK(k.templ.find(CLAUSE_042) == std::string::npos);
            CHECK(k.templ.find(" at its side") == std::string::npos);
        } else if (k.id <= 141) {   // P6-02 (0.44.0): 7, 8, 9, 22, 71 and 85 change again, 142 to 148 are new
            if (k.id != 7 && k.id != 8 && k.id != 9 && k.id != 22) CHECK(sha(p609a_identity::without_clauses(k.templ)) == ident.at(k.id));   // P6-09a 8.2, 20.2 step 9: 48 and 51 without their new clause;   // every other kind as at 0.42.0 (22 and 23 keep FA-05's clause, L-3)
        }
    }
    // the clause is the only change: the old template, put back, is 0.42.0's
    for (const std::int64_t id : {71, 85}) {
        std::string t = c.find_id(id)->templ;
        t.replace(t.find(CLAUSE_043), std::string(CLAUSE_043).size(), CLAUSE_042);
        // P6-02 11.2 (0.44.0): take out the landing and gate clauses first
        const std::size_t g = t.find("{landing?");
        if (g != std::string::npos) t.erase(g, t.find("||}", g) + 3U - g);
        CHECK(sha(t) == ident.at(id));
    }
    const std::string t85 = c.find_id(85)->templ;
    CHECK(t85.find(std::string("gave no quarter| and |}") + CLAUSE_043) != std::string::npos);   // 1: after the Butcher's
    for (const std::int64_t id : {22, 23}) CHECK(c.find_id(id)->templ.find(CLAUSE_042) != std::string::npos);
}

TEST_CASE("P6-01 1, 11.3: the shipped root's templates of 71 and 85 hold the new clause; every other kind is 0.42.0's") {
    CHECK(golden("template 71").size() == 64U);
    check_root_templates(wh::event_catalogue(chrono_test::shipped()), "game/data");
}

TEST_CASE("P6-01 1: the test data roots that copy the shipped report.toml (geo, geo-small) take the same two edits") {
    for (const char* root : {"geo", "geo-small"}) {
        const history_test::Load l = history_test::load_disk(history_test::source_root() / "worldgen" / "tests" / "data" / root);
        REQUIRE_MESSAGE(l.ok(), root);
        check_root_templates(wh::event_catalogue(*l.content), root);
    }
}

TEST_CASE("P6-01 1: H22 to H31 keep the templates they store (hand-built fixtures, not edited)") {
    for (const char* name : {"h30-v21", "h31-v22"}) {
        CAPTURE(name);
        const db::WorldReader r = chrono_test::open_world(hrtest::fixture_world(name));
        const wh::EventCatalogue c = wh::read_event_catalogue(r);
        const wh::KindDef* k = c.find_id(71);
        REQUIRE(k != nullptr);
        CHECK(k->templ.find(CLAUSE_043) == std::string::npos);
    }
}

// --- 10: the water_depth text without a cell ------------------------------------------------------------------------

TEST_CASE("P6-01 10, 11.3: format_layer_value(\"water_depth\", v) without a cell (vector water_depth_text)") {
    P601_REQUIRE_INTEGRATED();
    std::vector<std::string> got;
    for (const std::int64_t v : {0, 1, 15, 25, 1731, 32768, 65535, -5}) {
        got.push_back(std::to_string(v) + " " + worldgen::inspect::format_layer_value("water_depth", v));
    }
    CHECK(golden("vector water_depth_text") == std::to_string(got.size()) + " " + lines_hash(got));
    CHECK(worldgen::inspect::format_layer_value("water_depth", 25) == "1.00 m deep in a lake, 2.5 m at sea");
    CHECK(worldgen::inspect::format_layer_value("water_depth", 1731) == "69.24 m deep in a lake, 173.1 m at sea");
    CHECK(worldgen::inspect::format_layer_value("water_depth", 0) == "0 m (no standing water)");
    CHECK(worldgen::inspect::format_layer_value("water_depth", -5) == "-0.5 m deep");
    // the three-argument form is unchanged (P1-07 8.2)
    CHECK(worldgen::inspect::format_layer_value("water_depth", 25, std::uint8_t{2}) == "1.00 m deep");
    CHECK(worldgen::inspect::format_layer_value("water_depth", 25, std::uint8_t{3}) == "2.5 m deep");
}

// --- 4: world_orders_max 1 to 12 -------------------------------------------------------------------------------------

std::string file_text(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}
// The messages of loading a copy of game/data whose history/orders.toml has `world_orders_max = v`.
std::vector<std::string> orders_max_messages(std::int64_t v) {
    static dbtest::TempDir dir("p601-data");
    static const fs::path root = [] {
        const fs::path r = dir.path() / "root";
        fs::copy(history_test::source_root() / "game" / "data", r, fs::copy_options::recursive);
        return r;
    }();
    const fs::path f = root / "history" / "orders.toml";
    const std::string orig = file_text(history_test::source_root() / "game" / "data" / "history" / "orders.toml");
    std::istringstream in(orig);
    std::string out, l;
    bool done = false;
    while (std::getline(in, l)) {
        if (l.rfind("world_orders_max =", 0) == 0) {
            out += "world_orders_max = " + std::to_string(v) + "\n";
            done = true;
            continue;
        }
        out += l + "\n";
    }
    REQUIRE(done);
    {
        std::ofstream o(f, std::ios::binary | std::ios::trunc);
        o << out;
    }
    const history_test::Load ld = history_test::load_disk(root);
    std::vector<std::string> ms;
    for (const auto& e : ld.ok() ? wh::check_history_data(*ld.content) : ld.errors) ms.push_back(e.message);
    {
        std::ofstream o(f, std::ios::binary | std::ios::trunc);
        o << orig;
    }
    return ms;
}

TEST_CASE("P6-01 4, 11.3: world_orders_max is 1 to 12 (bound line); 13 is refused, 12 and 1 accepted, 0 refused") {
    CHECK(golden("bound world_orders_max") == "1 12");
    CHECK(orders_max_messages(12).empty());
    CHECK(orders_max_messages(1).empty());
    CHECK_FALSE(orders_max_messages(0).empty());
    P601_REQUIRE_INTEGRATED();
    const std::vector<std::string> m = orders_max_messages(13);
    REQUIRE_FALSE(m.empty());
    CHECK_MESSAGE(m[0].find("world_orders_max") != std::string::npos, m[0]);
    CHECK_FALSE(orders_max_messages(64).empty());
}

// --- 5: one first error for both readers -----------------------------------------------------------------------------

const std::string& base_world() {
    static const std::string path = chrono_test::world({42, "", 512, 6000, "all", "", 1});
    return path;
}
std::string corrupt_of(const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("p601-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(base_world()));
    REQUIRE_MESSAGE(db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}

struct ReaderCase {
    const char* name;
    const char* table;   // the digest's message names `corrupt table '<table>'`
    const char* sql;
};
// One defect per check of Checks::run before `relations` (5), each robust on any generated world.
const std::vector<ReaderCase>& reader_cases() {
    static const std::vector<ReaderCase> v = {
        {"regions", "region", "UPDATE region SET cells = 0 WHERE id = 1"},
        {"phases", "phase", "UPDATE phase SET age = 99 WHERE id = 1"},
        {"event-phase", "event", "UPDATE event SET phase = 99999 WHERE id = 1"},
        {"civilizations", "civilization", "UPDATE civilization SET race = 99 WHERE id = 1"},
        {"settlements", "settlement", "UPDATE settlement SET kind = 9 WHERE id = 1"},
        {"census", "settlement_census", "UPDATE settlement_census SET population = -1 WHERE settlement = 1"},
        {"region-control", "region_control", "UPDATE region_control SET civ = 99999 WHERE region = (SELECT MIN(region) FROM region_control)"},
    };
    return v;
}
// A relation row naming a civilization that does not exist (refused by the relation checks, which come later).
const char* const BAD_RELATION = "INSERT INTO relation VALUES (3, 99999, 3, 1, 'war', 0, NULL, 0, 0)";

void same_first_error(const std::string& path, const std::string& table) {
    const db::WorldReader r = chrono_test::open_world(path);
    const auto t = wh::read_history_tables(r);
    REQUIRE_FALSE(t.ok());
    CHECK(t.error().code == db::ErrorCode::corrupt_layer);
    CHECK_MESSAGE(t.error().message.find("corrupt table '" + table + "'") != std::string::npos, t.error().message);
    const auto v = wh::HistoryView::load(r);
    REQUIRE_FALSE(v.ok());
    CHECK(v.error().code == t.error().code);
    CHECK(v.error().message == t.error().message);
}

TEST_CASE("P6-01 5: a bad relation row alone is refused by both readers with the same first error (as at 0.42.0)") {
    const db::WorldReader r = chrono_test::open_world(corrupt_of("relation-only", BAD_RELATION));
    const auto t = wh::read_history_tables(r);
    const auto v = wh::HistoryView::load(r);
    REQUIRE_FALSE(t.ok());
    REQUIRE_FALSE(v.ok());
    CHECK(v.error().code == t.error().code);
    CHECK(v.error().message == t.error().message);
}

TEST_CASE("P6-01 5: each check of Checks::run before relations, alone and with a bad relation row: one first error") {
    P601_REQUIRE_INTEGRATED();
    for (const ReaderCase& c : reader_cases()) {
        CAPTURE(c.name);
        same_first_error(corrupt_of(std::string(c.name), c.sql), c.table);
        same_first_error(corrupt_of(std::string(c.name) + "-rel", std::string(c.sql) + "; " + BAD_RELATION), c.table);
    }
}

// The results of HistoryView::load on worlds without a history, recorded from 0.42.0 (tests notes, reading T-4): the
// digest reader gives history_missing there, so 0.43.0's load goes on exactly as at 0.42.0.
std::string load_result(const std::string& path) {
    const db::WorldReader r = chrono_test::open_world(path);
    const auto v = wh::HistoryView::load(r);
    if (v.ok()) return "ok";
    return std::to_string(static_cast<int>(v.error().code)) + " " + v.error().message;
}
std::string digest_result(const std::string& path) {
    const db::WorldReader r = chrono_test::open_world(path);
    const auto t = wh::read_history_tables(r);
    if (t.ok()) return "ok";
    return std::to_string(static_cast<int>(t.error().code)) + " " + t.error().message;
}

TEST_CASE("P6-01 5: HistoryView::load on a --until regions world and a P0 empty world gives 0.42.0's result") {
    const std::string regions = chrono_test::world({42, "", 512, 6000, "all", "regions", 1});
    const std::string empty = chrono_test::world({42, "", 512, 6000, "all", "none", 1});
    CHECK(digest_result(regions).rfind(std::to_string(static_cast<int>(db::ErrorCode::history_missing)) + " ", 0) == 0);
    CHECK(digest_result(empty).rfind(std::to_string(static_cast<int>(db::ErrorCode::history_missing)) + " ", 0) == 0);
    // recorded from 0.42.0 (linux-gcc-release, this test's first run; tests notes T-4)
    CHECK(load_result(regions) == LOAD_REGIONS_042);
    CHECK(load_result(empty) == LOAD_EMPTY_042);
}

// --- 6: the named catalogue-version gate -----------------------------------------------------------------------------

TEST_CASE("P6-01 6: catalogue_from_042 on the compiled catalogue, H31's (true) and H30's (false); unknown names false") {
    P601_REQUIRE_INTEGRATED();
    const wh::EventCatalogue& compiled = wh::compiled_event_catalogue();
    CHECK(p601api::from_042(compiled));
    const db::WorldReader h31 = chrono_test::open_world(hrtest::fixture_world("h31-v22"));
    const db::WorldReader h30 = chrono_test::open_world(hrtest::fixture_world("h30-v21"));
    CHECK(p601api::from_042(wh::read_event_catalogue(h31)));
    CHECK_FALSE(p601api::from_042(wh::read_event_catalogue(h30)));
    CHECK(p601api::holds_value(compiled, "battle", "ordered"));
    CHECK(p601api::holds_role(compiled, "battle", "order"));
    CHECK(p601api::holds_value(compiled, "allied_battle", "pass"));
    CHECK(p601api::holds_role(compiled, "battle_led", "winner_general"));
    CHECK_FALSE(p601api::holds_value(compiled, "no_such_kind", "ordered"));
    CHECK_FALSE(p601api::holds_role(compiled, "no_such_kind", "order"));
    CHECK_FALSE(p601api::holds_value(compiled, "battle", "no_such_value"));
    CHECK_FALSE(p601api::holds_role(compiled, "battle", "no_such_role"));
    CHECK_FALSE(p601api::holds_value(compiled, "battle", "order"));   // a role is not a value
    CHECK_FALSE(p601api::holds_role(compiled, "battle", "ordered"));  // nor the reverse
    CHECK_FALSE(p601api::holds_value(wh::read_event_catalogue(h30), "battle", "ordered"));
    const wh::EventCatalogue none;
    CHECK_FALSE(p601api::from_042(none));
}

// --- 9: the height helpers ---------------------------------------------------------------------------------------------

TEST_CASE("P6-01 9.1: true_tan4 accepts S2 up to 2^34 - 1 and refuses 2^34") {
    const std::int64_t top = (std::int64_t{1} << 34) - 1;
    CHECK_NOTHROW((void)worldgen::inspect::true_tan4(top));
    CHECK(worldgen::inspect::true_tan4(top) == TAN4_TOP_042);
    CHECK_THROWS_AS((void)worldgen::inspect::true_tan4(std::int64_t{1} << 34), worldgen::FatalError);
    CHECK_THROWS_AS((void)worldgen::inspect::true_tan4(-1), worldgen::FatalError);
}

TEST_CASE("P6-01 9.2: height_mm and water_depth_mm at the int32 bounds; the int64 forms are deleted") {
    CHECK(worldgen::height_mm(std::numeric_limits<std::int32_t>::max()) == 40 * std::int64_t{2147483647});
    CHECK(worldgen::height_mm(std::numeric_limits<std::int32_t>::min()) == 100 * std::int64_t{-2147483648LL});
    CHECK(worldgen::water_depth_mm(65535, 2) == 2621400);
    CHECK(worldgen::water_depth_mm(65535, 3) == 6553500);
    P601_REQUIRE_INTEGRATED();
#if defined(UNMAPPED_P601_API)
    static_assert(p601api::height_takes<std::int32_t>);
    static_assert(!p601api::height_takes<std::int64_t>);
    static_assert(p601api::depth_takes<std::int32_t>);
    static_assert(!p601api::depth_takes<std::int64_t>);
    static_assert(std::is_same_v<decltype(worldgen::height_mm(std::int32_t{1})), std::int64_t>);
    static_assert(std::is_same_v<decltype(worldgen::water_depth_mm(std::int32_t{1}, std::uint8_t{2})), std::int64_t>);
#endif
    CHECK(true);
}

}  // namespace
