// P6-09d richer holds (docs/specs/p6-09d-richer-holds.md r1), 19 `worldgen-tests-structures-p609d`: the data (the eight
// optional fields of 10 with their ranges, shipped and absent values, the new order message, the three fixtures of
// worldgen/tests/data/holds/, the 65 meta keys of 12), the reader checks of 13 (ST0, ST5, ST6, ST7 and ST14 on the
// golden's corrupt copies, the first error from both readers) and report v19 (15).
//
// Runs now: everything that reads the golden worldgen/tests/golden/p6-09d-holds.txt, the fixture files and the port.
// Needs generator 0.60.0 (P609D_REQUIRE_INTEGRATED): the engine's data checks, the worlds, both readers, the report.
// Written without a compiler at hand (tests notes, section "P6-09d").

#include <algorithm>
#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "../db_test_support.hpp"
#include "p6_09d_api.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/db/testing.hpp"

namespace {

using namespace p609dapi;

const std::string& base_path() {   // the world the golden's reader_sql lines were written for: shipped seed 0 at 512
    static const std::string path = world_of(cases_512().at(0));
    return path;
}
std::string copy_of(const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("p609d-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(base_path()));
    if (!sql.empty()) REQUIRE_MESSAGE(worldgen::db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}
Map with(Map m, const std::string& edits) {   // "a=1 b=2" or "-"
    for (const std::string& e : words(edits)) {
        const auto eq = e.find('=');
        if (eq != std::string::npos) m[e.substr(0, eq)] = std::stoll(e.substr(eq + 1));
    }
    return m;
}
// `<prefix><edits> : <message>` lines of the golden, as (edits, message).
std::vector<std::pair<std::string, std::string>> check_lines(const std::string& prefix) {
    std::vector<std::pair<std::string, std::string>> out;
    for (const std::string& l : hgolden_after(prefix)) {
        const auto at = l.find(" : ");
        REQUIRE(at != std::string::npos);
        out.emplace_back(l.substr(0, at), l.substr(at + 3));
    }
    return out;
}
std::string file_sha256(const std::string& path) {
    std::string text;
    for (const std::string& l : file_lines(path, true)) text += l + "\n";
    return worldgen::sha256_hex(std::string_view(text));
}
const std::vector<std::string>& hold_fields() {
    static const std::vector<std::string> f = {"hold_rich", "hold_floor", "hold_room_people", "hold_rooms_min", "hold_rooms_max", "hold_hub_permille", "hold_hub_search", "hold_wear"};
    return f;
}

}  // namespace

TEST_SUITE("derive") {

// --- 10, 12: data ------------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-09d 10, 12: eight optional fields after great_count, four counters and 65 meta keys, as the golden has them") {
    REQUIRE(fields().size() == 50U);
    REQUIRE(FIELDS_059 == 42U);
    std::vector<std::string> names, lines;
    for (std::size_t i = FIELDS_059; i < fields().size(); ++i) {
        const Field& f = fields()[i];
        names.push_back(f.name);
        REQUIRE(absent_060().count(f.name) == 1U);
        lines.push_back("field " + f.name + " " + d(f.lo) + " " + d(f.hi) + " " + d(f.shipped) + " absent " + d(absent_060().at(f.name)));
        // an absent value is a value the field may hold
        CHECK(absent_060().at(f.name) >= f.lo);
        CHECK(absent_060().at(f.name) <= f.hi);
    }
    CHECK(names == hold_fields());           // the order of the file, after great_count
    CHECK(hgolden_with("field ") == lines);
    CHECK(absent_060().size() == 8U);
    // 10: the three switches ship as 1 and are 0 when absent; the five numbers are the same either way
    const Map t = shipped_tuning();
    for (const char* sw : {"hold_rich", "hold_floor", "hold_wear"}) {
        CHECK(t.at(sw) == 1);
        CHECK(absent_060().at(sw) == 0);
    }
    for (const char* n : {"hold_room_people", "hold_rooms_min", "hold_rooms_max", "hold_hub_permille", "hold_hub_search"}) CHECK(t.at(n) == absent_060().at(n));
    CHECK(t.at("hold_room_people") == 1000);
    CHECK(t.at("hold_rooms_min") == 4);
    CHECK(t.at("hold_rooms_max") == 10);
    CHECK(t.at("hold_hub_permille") == 600);
    CHECK(t.at("hold_hub_search") == 16);
    // 12: four counters after the eleven of 0.59.0; 50 + 15 = 65 keys in key order
    REQUIRE(counters().size() == 15U);
    const std::vector<std::string> added(counters().begin() + static_cast<std::ptrdiff_t>(COUNTERS_059), counters().end());
    CHECK(added == std::vector<std::string>{"hold_sunk", "hold_unroomed", "hold_bare", "hold_floored"});
    CHECK(hgolden_with("counters ") == std::vector<std::string>{"counters hold_sunk hold_unroomed hold_bare hold_floored"});
    const auto mk = hgolden_with("meta_keys ");
    REQUIRE(mk.size() == 1U);
    const auto w = words(mk[0]);
    CHECK(std::stoll(w.at(1)) == 65);
    CHECK(std::vector<std::string>(w.begin() + 2, w.end()) == meta_keys());
    CHECK(meta_keys().size() == 65U);
    // the constants of the stage: 0.60.0, schema 35 unchanged (lead ruling), report v19, no new stream (11)
    CHECK(hgolden_with("constant ") == std::vector<std::string>{std::string("constant generator_version ") + VERSION, "constant schema " + d(SCHEMA),
                                                                std::string("constant report_header ") + REPORT_HEADER, "constant streams " + d(STREAM_COUNT),
                                                                "constant hold_lot_steps " + d(HOLD_LOT_STEPS), "constant fields 50"});
    CHECK(std::string(VERSION) == "0.60.0");
    CHECK(SCHEMA == 35);
    CHECK(std::string(REPORT_HEADER) == "# worldgen report v19");
    CHECK(STREAM_COUNT == 184);
}

TEST_CASE("P6-09d 10: the ranges of the eight fields (the port)") {
    const Map t = shipped_tuning();
    REQUIRE(in_range(fields(), t));
    const std::vector<std::pair<std::string, std::pair<I64, I64>>> ranges = {
        {"hold_rich", {0, 1}}, {"hold_floor", {0, 1}}, {"hold_room_people", {1, 1000000}}, {"hold_rooms_min", {0, 16}},
        {"hold_rooms_max", {0, 16}}, {"hold_hub_permille", {250, 1000}}, {"hold_hub_search", {0, 32}}, {"hold_wear", {0, 1}}};
    for (const auto& [name, r] : ranges) {
        CAPTURE(name);
        CHECK(in_range(fields(), with(t, name + "=" + d(r.first))));
        CHECK(in_range(fields(), with(t, name + "=" + d(r.second))));
        CHECK_FALSE(in_range(fields(), with(t, name + "=" + d(r.first - 1))));
        CHECK_FALSE(in_range(fields(), with(t, name + "=" + d(r.second + 1))));
    }
}

TEST_CASE("P6-09d 10: structures_order ends with `hold_rooms_min is above hold_rooms_max` (the port against the golden)") {
    const auto first = check_lines("order "), last = check_lines("order_last ");
    REQUIRE(first.size() == 7U);
    REQUIRE(last.size() == first.size());
    for (std::size_t i = 0; i < first.size(); ++i) {
        CAPTURE(first[i].first);
        REQUIRE(last[i].first == first[i].first);
        const auto m = structures_order(with(shipped_tuning(), first[i].first));
        CHECK((m.empty() ? std::string("ok") : m.front()) == first[i].second);
        CHECK((m.empty() ? std::string("ok") : m.back()) == last[i].second);
    }
    const Map t = shipped_tuning();
    const std::string msg = "structures: hold_rooms_min is above hold_rooms_max";
    CHECK(structures_order(with(t, "hold_rooms_min=10")).empty());                                      // equal is allowed
    CHECK(structures_order(with(t, "hold_rooms_min=11")) == std::vector<std::string>{msg});
    CHECK(structures_order(with(t, "hold_rooms_min=0 hold_rooms_max=0")).empty());                      // no quarter rooms at all
    CHECK(structures_order(with(t, "hold_rich=0 hold_rooms_min=16")) == std::vector<std::string>{msg});   // checked whatever hold_rich is
    // it is the last message: after burrow_mouth_min above burrow_mouth_max
    const auto both = structures_order(with(t, "burrow_mouth_min=9 burrow_mouth_max=8 hold_rooms_min=16"));
    REQUIRE(both.size() == 2U);
    CHECK(both[0] == "structures: burrow_mouth_min is above burrow_mouth_max");
    CHECK(both[1] == msg);
}

TEST_CASE("P6-09d 19: the fixture files (holds-off, holds-nowear, holds-tight; structures-small with 50 lines, the other three with 42)") {
    for (const std::string name : {"holds-off", "holds-nowear", "holds-tight", "structures-small"}) {
        CAPTURE(name);
        std::vector<std::string> order, want;
        for (const auto& [k, v] : read_fields(tuning_path(name))) order.push_back(k);
        for (const Field& f : fields()) want.push_back(f.name);
        CHECK(order == want);
        const Map t = fixture_tuning(name);
        CHECK(in_range(fields(), t));
        CHECK(structures_order(t).empty());
        // the thirteen kits are the shipped ones
        for (std::size_t ty = 1; ty <= 13; ++ty) CHECK(fixture_kit(name, type_words()[ty]) == shipped_kit(type_words()[ty]));
        CHECK(fixture_digs(name) == "shipped");
    }
    for (const std::string name : {"structures-deep", "structures-dug", "structures-flat"}) {
        CAPTURE(name);
        const auto file = read_fields(tuning_path(name));
        CHECK(file.size() == FIELDS_059);                        // 19: they keep their 42 lines ...
        for (const auto& [k, v] : file) CHECK(k.rfind("hold_", 0) != 0);
        const Map t = fixture_tuning(name);
        for (const auto& [k, v] : absent_060()) CHECK_MESSAGE(t.at(k) == v, k);   // ... so the eight fields are absent
    }
    // every fixture's file and its eight values are the golden's
    for (const std::string name : {"holds-off", "holds-nowear", "holds-tight", "structures-small", "structures-deep", "structures-dug", "structures-flat"}) {
        CAPTURE(name);
        const Map t = fixture_tuning(name);
        std::string values;
        for (const std::string& f : hold_fields()) values += " " + f + "=" + d(t.at(f));
        CHECK(hgolden_with("fixture_tuning " + name + " ") == std::vector<std::string>{"fixture_tuning " + name + values});
        const auto file = read_fields(tuning_path(name));
        CHECK(hgolden_with("fixture " + name + " ") ==
              std::vector<std::string>{"fixture " + name + " derive/structures.toml " + d(static_cast<I64>(file.size())) + " " + file_sha256(tuning_path(name))});
    }
    // what each fixture is for
    const Map shipped = shipped_tuning();
    CHECK(fixture_tuning("holds-off") == with(shipped, "hold_rich=0 hold_floor=0 hold_wear=0"));   // invariant 8: the rows of 0.59.0
    CHECK(fixture_tuning("holds-nowear") == with(shipped, "hold_wear=0"));                          // H6 off alone
    const Map tight = fixture_tuning("holds-tight");
    CHECK(tight.at("hold_hub_search") == 0);        // the hub at the centre or a bare level
    CHECK(tight.at("hold_hub_permille") == 1000);   // a hub as large as room 1
    CHECK(tight.at("quarter_pop_2") == 0);          // a second level for every hold
    CHECK(tight.at("quarter_levels_max") == 2);
    CHECK(tight.at("hold_rooms_min") == 12);
    CHECK(tight.at("hold_rooms_max") == 16);
    CHECK(tight.at("hold_floor") == 0);
    CHECK(tight.at("attempts") == 2);
}

TEST_CASE("P6-09d 10: the engine's tuning: the shipped data, the order message, the fixtures and the absent values") {
    P609D_REQUIRE_INTEGRATED();
    CHECK(p609api::structures_tuning(p609api::shipped()) == shipped_tuning());   // game/data/derive/structures.toml is structures-small
    const auto shipped_file = read_fields(source_path("game/data/derive/structures.toml"));
    REQUIRE(shipped_file.size() == 50U);
    for (std::size_t i = 0; i < 50; ++i) {
        CHECK(shipped_file[i].first == fields()[i].name);
        CHECK(shipped_file[i].second == fields()[i].shipped);
    }
    for (const auto& [edits, want] : check_lines("order ")) {
        CAPTURE(edits);
        const auto m = p609api::engine_order(with(shipped_tuning(), edits));   // the first failing message, or none
        CHECK((m.empty() ? std::string("ok") : m[0]) == want);
    }
    for (const char* name : {"holds-off", "holds-nowear", "holds-tight", "structures-deep", "structures-dug", "structures-flat"}) {
        CAPTURE(name);
        CHECK(p609api::structures_tuning(p609api::structures_content(name)) == fixture_tuning(name));
    }
}

// --- 12: meta ------------------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-09d 12: a world holds the 65 meta keys, the eight fields echoed and the four counters as the golden has them") {
    P609D_REQUIRE_INTEGRATED();
    const World w = load_world(base_path());
    CHECK(w.meta.at("generator_version") == VERSION);
    CHECK(w.meta.at("schema_version") == "35");
    std::size_t n = 0;
    for (const auto& [k, v] : w.meta) {
        if (k.rfind("structures.", 0) != 0) continue;
        ++n;
        CAPTURE(k);
        CHECK(std::to_string(std::stoll(v)) == v);   // canonical
    }
    CHECK(n == 65U);
    for (const std::string& k : meta_keys()) CHECK_MESSAGE(w.meta.count(k) == 1U, k);
    const auto lines = hcase_lines("shipped-0-512", "meta");
    REQUIRE(lines.size() == 13U);   // eight fields, four counters and rooms_dropped
    for (const std::string& l : lines) {
        const auto kv = words(l);
        CAPTURE(l);
        CHECK(w.meta_int(kv.at(0)) == std::stoll(kv.at(1)));
    }
}

// --- 13: reader checks on corrupt copies ---------------------------------------------------------------------------------------------

TEST_CASE("P6-09d 13: the golden's corrupt copies name ST0, ST5, ST6, ST7 and ST14 (runs now)") {
    const auto sql = hgolden_after("reader_sql "), msg = hgolden_after("reader ");
    REQUIRE(sql.size() == msg.size());
    REQUIRE(sql.size() >= 14U);
    std::set<std::string> checks, names;
    for (std::size_t i = 0; i < sql.size(); ++i) {
        const auto w = words(sql[i]);
        REQUIRE(w.size() >= 4U);
        CHECK(w[0].rfind("d_st", 0) == 0);
        CHECK(w[1] == "small");
        CHECK(msg[i].rfind(w[0] + " : ", 0) == 0);
        CHECK(names.insert(w[0]).second);
        checks.insert(w[0].substr(2, w[0].find('_', 2) - 2));
    }
    for (const char* c : {"st0", "st5", "st6", "st7", "st14"}) CHECK_MESSAGE(checks.count(c) == 1U, c);
    // the cases the spec's amendments ask for
    for (const char* c : {"d_st0_meta_order", "d_st0_meta_range", "d_st0_meta_missing", "d_st14_counter", "d_st5_row_role", "d_st5_gallery_role",
                          "d_st5_plan_collapsed", "d_st6_added_overlap", "d_st6_cover_overlap", "d_st7_row_from_room1", "d_st14_lots"})
        CHECK_MESSAGE(names.count(c) == 1U, c);
}

TEST_CASE("P6-09d 13: ST0, ST5, ST6, ST7 and ST14 give each check's exact first error on the golden's corrupt copies, in both readers") {
    P609D_REQUIRE_INTEGRATED();
    // the rows the SQL was made for
    const auto tables = table_lines(base_path());
    for (const std::string& l : hcase_lines("shipped-0-512", "table")) REQUIRE_MESSAGE(std::find(tables.begin(), tables.end(), l) != tables.end(), l);
    CHECK(p609api::index_problem(base_path()).empty());
    CHECK(p609api::verify_problem(base_path()).empty());
    CHECK(p609api::report_problem(base_path()).empty());
    const auto sql = hgolden_after("reader_sql "), msg = hgolden_after("reader ");
    REQUIRE(sql.size() == msg.size());
    for (std::size_t i = 0; i < sql.size(); ++i) {
        const auto w = words(sql[i]);
        const std::string name = w.at(0), world = w.at(1);
        const std::string statement = sql[i].substr(name.size() + world.size() + 2);
        REQUIRE(msg[i].rfind(name + " : ", 0) == 0);
        const std::string want = msg[i].substr(name.size() + 3);
        CAPTURE(name);
        CAPTURE(statement);
        const std::string path = copy_of(name, statement);
        if (want.rfind("code ", 0) == 0) {
            CHECK_FALSE(p609api::index_problem(path).empty());
            CHECK(p609api::index_code(path) == want.substr(5));
        } else if (name.rfind("d_st14_", 0) == 0) {
            CHECK(p609api::index_problem(path).empty());   // ST0 to ST13 pass: only the recomputation sees it
            CHECK(p609api::verify_problem(path) == want);
            CHECK(p609api::report_problem(path) == want);  // report runs verify (P6-09 18)
        } else {
            CHECK(p609api::index_problem(path) == want);
            CHECK(p609api::report_problem(path) == want);
        }
    }
}

TEST_CASE("P6-09d 13 ST5, H6: a plan room's state by hold_wear: damage is refused where the rules give none, a collapse always") {
    P609D_REQUIRE_INTEGRATED();
    using namespace col;
    // with hold_wear 0 (holds-nowear) a damaged plan room of any hold is malformed, a worn hold's too (ST5)
    const Case nowear = cases_512().at(7);
    REQUIRE(nowear.name == "holds-nowear-0-512");
    const std::string base = world_of(nowear);
    const World w = load_world(base);
    std::map<I64, I64> decay;
    for (const IRow& s : w.st) {
        if (s[S_TYPE] == 13) decay[s[S_ID]] = s[S_DECAY];
    }
    I64 sid = 0, seq = 0;
    for (const IRow& r : w.rooms) {
        const auto it = decay.find(r[0]);
        if (it == decay.end()) continue;
        if (r[R_PART] > 0 || r[R_SEQ] == 1) CHECK(r[R_STATE] == 0);   // invariant 6
        if (sid == 0 && r[R_PART] > 0 && it->second >= 2) {
            sid = r[0];
            seq = r[R_SEQ];
        }
    }
    REQUIRE_MESSAGE(sid != 0, "seed 0 at 512 has a hold of decay 2 or more with a plan room");
    static dbtest::TempDir dir("p609d-nowear");
    const std::string path = dir.file("damaged.db");
    dbtest::write_file(path, dbtest::read_file(base));
    REQUIRE(worldgen::db::testing::execute_on_file(path, "UPDATE structure_room SET state = 1 WHERE structure = " + d(sid) + " AND seq = " + d(seq)).ok());
    CHECK(p609api::index_problem(path) == "structure: x" + d(sid) + " room " + d(seq) + " is malformed");
}

// --- 15: report v19 ------------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-09d 15: the golden's report lines: five hold lines after child_mines, in every world case (runs now)") {
    std::vector<Case> all = cases_512();
    for (const Case& c : cases_1024()) all.push_back(c);
    REQUIRE(all.size() == 13U);
    for (const Case& c : all) {
        CAPTURE(c.name);
        const auto lines = hcase_lines(c.name, "report");
        REQUIRE(lines.size() == 10U);
        const std::vector<std::string> heads = {"holds = ", "child_mines = ", "hold_rooms = ", "hold_levels = ", "hold_fit = ", "hold_rooms_p50 = ", "hold_wear = ",
                                                "rooms = ", "room_states = ", "rooms_dropped = "};
        for (std::size_t i = 0; i < heads.size(); ++i) CHECK(lines[i].rfind(heads[i], 0) == 0);
        const auto value = [&lines](std::size_t i) { return p608d_f::ints_of(lines[i].substr(lines[i].find(" = ") + 3)); };
        const auto rooms = value(2), levels = value(3), fit = value(4), p50 = value(5), wear = value(6);
        REQUIRE(rooms.size() == 5U);    // plan rooms / of them lot rows / hubs / added galleries / added quarter rooms
        REQUIRE(levels.size() == 3U);   // used levels / with five or more rooms / bare
        REQUIRE(fit.size() == 3U);      // hold_sunk / hold_unroomed / hold_floored
        REQUIRE(p50.size() == 3U);      // rooms per hold: median / least / most
        REQUIRE(wear.size() == 2U);     // damaged plan rooms / collapsed added rooms
        CHECK(rooms[1] <= rooms[0]);
        CHECK(levels[1] <= levels[0]);
        CHECK(p50[1] <= p50[0]);
        CHECK(p50[0] <= p50[2]);
        // the counters of the same case
        std::map<std::string, I64> meta;
        for (const std::string& l : hcase_lines(c.name, "meta")) meta[words(l).at(0)] = std::stoll(words(l).at(1));
        CHECK(levels[2] == meta.at("structures.hold_bare"));
        CHECK(fit == std::vector<I64>{meta.at("structures.hold_sunk"), meta.at("structures.hold_unroomed"), meta.at("structures.hold_floored")});
        if (meta.at("structures.hold_rich") == 0) {
            CHECK(rooms[1] == 0);   // no lot row is a room
            CHECK(rooms[2] == 0);   // no hub
            CHECK(rooms[3] == 0);
            CHECK(fit == std::vector<I64>{0, 0, 0});
        } else {
            CHECK(rooms[1] > 0);
            CHECK(rooms[2] > 0);
        }
        if (meta.at("structures.hold_wear") == 0) CHECK(wear[0] == 0);
        // the hold lines of the case add up to the report's
        I64 plan = 0, rows = 0, hubs = 0, gals = 0, qs = 0, n = 0;
        for (const auto& [id, f] : golden_hold_facts(c.name)) {
            ++n;
            plan += std::stoll(f.at("plan"));
            rows += std::stoll(f.at("rows"));
            hubs += std::stoll(f.at("hubs"));
            gals += std::stoll(f.at("galleries"));
            qs += std::stoll(f.at("quarters"));
        }
        CHECK(n == p608d_f::ints_of(lines[0].substr(8)).at(0));   // holds = <count>/...
        CHECK(rooms == std::vector<I64>{plan, rows, hubs, gals, qs});
    }
}

TEST_CASE("P6-09d 15: report v19 holds the five hold lines after child_mines, as the golden has them and as the rows count") {
    P609D_REQUIRE_INTEGRATED();
    const std::string report = p609api::world_report(base_path());
    CHECK(report.rfind(std::string(REPORT_HEADER) + "\n", 0) == 0);
    const auto block = structures_block(report);
    REQUIRE(block.size() == 37U);   // the 32 lines of v18 and the five of 15
    CHECK(kept_report_lines(block) == hcase_lines("shipped-0-512", "report"));
    std::size_t at = 0;
    while (at < block.size() && block[at].rfind("child_mines = ", 0) != 0) ++at;
    REQUIRE(at + 5 < block.size());
    REQUIRE(at > 0U);
    CHECK(block[at - 1].rfind("holds = ", 0) == 0);
    const std::vector<std::string> heads = {"hold_rooms = ", "hold_levels = ", "hold_fit = ", "hold_rooms_p50 = ", "hold_wear = "};
    for (std::size_t i = 0; i < 5; ++i) CHECK(block[at + 1 + i].rfind(heads[i], 0) == 0);
    const HoldWorld h = load_hold_world(base_path());
    const auto want = hold_report_lines(h);
    for (std::size_t i = 0; i < 5; ++i) CHECK(block[at + 1 + i] == want[i]);
    // the whole block is the P6-09 golden's (re-recorded at 0.60.0)
    CHECK(block == case_lines("structures-small-0-512", "report"));
}

}  // TEST_SUITE
