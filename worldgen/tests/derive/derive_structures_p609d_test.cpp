// P6-09d richer holds (docs/specs/p6-09d-richer-holds.md r1), 19 `worldgen-tests-structures-p609d`: the data (the eight
// optional fields of 10 with their ranges, shipped and absent values, the new order message, the three fixtures of
// worldgen/tests/data/holds/, the 65 meta keys of 12), the reader checks of 13 (ST0, ST5, ST6, ST7 and ST14 on the
// golden's corrupt copies, the first error from both readers) and report v19 (15).
//
// Runs now: everything that reads the golden worldgen/tests/golden/p6-09d-holds.txt, the fixture files and the port.
// Needs generator 0.60.0 (P609D_REQUIRE_INTEGRATED): the engine's data checks, the worlds, both readers, the report.
// Written without a compiler at hand (tests notes, section "P6-09d").

// r3: 63 fields (21 optional), hold_wear 0 to 2, two more order messages (`order3` lines), 82 meta keys, eight hold
// counters, 22 reader cases, nine hold lines in the report (header v19, lead ruling L-38), 21 world cases, the
// fixture holds-r2. Written without a compiler at hand (tests notes, section "P6-09d r3").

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
const std::vector<std::string>& hold_fields() {   // the eight of r2 and the thirteen of r3, in the file's order
    static const std::vector<std::string> f = {"hold_rich", "hold_floor", "hold_room_people", "hold_rooms_min", "hold_rooms_max", "hold_hub_permille", "hold_hub_search", "hold_wear",
                                               "hold_forms", "hold_reach_permille", "hold_leg_max", "hold_hub_shift_min", "hold_hub_shift_max", "hold_rough_loops",
                                               "hold_rough_loop_permille", "hold_row_long_max", "hold_row_deep_max", "hold_cellars", "hold_cellar_rooms",
                                               "hold_sink_levels", "hold_items", "hold_join_chain", "hold_den_deep_min"};   // and the two of r4
    return f;
}
// A tuning with the thirteen r3 fields at their absent values: r2's rules (hold_wear is the caller's).
Map r2_of(Map t) {
    for (std::size_t i = FIELDS_060; i < fields().size(); ++i) t[fields()[i].name] = absent_060().at(fields()[i].name);
    return t;
}

}  // namespace

TEST_SUITE("derive") {

// --- 10, 12: data ------------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-09d 10, 12 (r3): 21 optional fields after great_count, eight counters and 82 meta keys, as the golden has them") {
    REQUIRE(fields().size() == 65U);   // r4: hold_join_chain and hold_den_deep_min after hold_items
    REQUIRE(FIELDS_059 == 42U);
    REQUIRE(FIELDS_060 == 50U);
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
    CHECK(absent_060().size() == 23U);
    // 10: the switches ship as 1 (hold_wear as 2, hold_sink_levels as 5) and are 0 when absent; the numbers are the same either way
    const Map t = shipped_tuning();
    for (const char* sw : {"hold_rich", "hold_floor", "hold_forms", "hold_cellars", "hold_items"}) {
        CHECK(t.at(sw) == 1);
        CHECK(absent_060().at(sw) == 0);
    }
    CHECK(t.at("hold_wear") == 2);          // r3 9.1; r2 shipped 1
    CHECK(absent_060().at("hold_wear") == 0);
    CHECK(t.at("hold_sink_levels") == 5);   // r3 5: the sink bound S; absent 0 = quarter_levels_max
    CHECK(absent_060().at("hold_sink_levels") == 0);
    for (const char* n : {"hold_room_people", "hold_rooms_min", "hold_rooms_max", "hold_hub_permille", "hold_hub_search", "hold_reach_permille", "hold_leg_max",
                          "hold_hub_shift_min", "hold_hub_shift_max", "hold_rough_loops", "hold_rough_loop_permille", "hold_row_long_max",
                          "hold_cellar_rooms"})
        CHECK_MESSAGE(t.at(n) == absent_060().at(n), n);
    CHECK(t.at("hold_reach_permille") == 1000);
    CHECK(t.at("hold_leg_max") == 40);
    CHECK(t.at("hold_hub_shift_min") == 5);
    CHECK(t.at("hold_hub_shift_max") == 10);
    CHECK(t.at("hold_rough_loops") == 3);
    CHECK(t.at("hold_rough_loop_permille") == 600);
    CHECK(t.at("hold_row_long_max") == 16);
    CHECK(t.at("hold_row_deep_max") == 7);              // r4 10: shipped 7, absent 6 (r3's value)
    CHECK(absent_060().at("hold_row_deep_max") == 6);
    CHECK(t.at("hold_join_chain") == 1);                // r4 8.2: absent 0 = r3's joins from the hub
    CHECK(absent_060().at("hold_join_chain") == 0);
    CHECK(t.at("hold_den_deep_min") == 2);              // r4 7.4: absent 1 = no bound
    CHECK(absent_060().at("hold_den_deep_min") == 1);
    CHECK(fields()[63].name == "hold_join_chain");
    CHECK(fields()[64].name == "hold_den_deep_min");
    CHECK(std::vector<I64>{fields()[63].lo, fields()[63].hi, fields()[64].lo, fields()[64].hi} == std::vector<I64>{0, 1, 1, 4});
    CHECK(t.at("hold_cellar_rooms") == 3);
    CHECK(t.at("hold_room_people") == 1000);
    CHECK(t.at("hold_rooms_min") == 4);
    CHECK(t.at("hold_rooms_max") == 10);
    CHECK(t.at("hold_hub_permille") == 600);
    CHECK(t.at("hold_hub_search") == 16);
    // 12: eight counters after the eleven of 0.59.0 (four of r2, four of r3); 65 + 19 = 84 keys in key order (r4: no new counter)
    REQUIRE(counters().size() == 19U);
    const std::vector<std::string> added(counters().begin() + static_cast<std::ptrdiff_t>(COUNTERS_059), counters().end());
    CHECK(added == std::vector<std::string>{"hold_sunk", "hold_unroomed", "hold_bare", "hold_floored", "hold_joined", "hold_cellar_levels", "hold_wear_floor",
                                            "hold_strongrooms"});
    CHECK(hgolden_with("counters ") ==
          std::vector<std::string>{"counters hold_sunk hold_unroomed hold_bare hold_floored hold_joined hold_cellar_levels hold_wear_floor hold_strongrooms"});
    const auto mk = hgolden_with("meta_keys ");
    REQUIRE(mk.size() == 1U);
    const auto w = words(mk[0]);
    CHECK(std::stoll(w.at(1)) == 84);
    CHECK(std::vector<std::string>(w.begin() + 2, w.end()) == meta_keys());
    CHECK(meta_keys().size() == 84U);
    // the constants of the stage: 0.60.0, schema 35 unchanged (lead ruling), report v19, no new stream (11)
    CHECK(hgolden_with("constant ") == std::vector<std::string>{std::string("constant generator_version ") + VERSION, "constant schema " + d(SCHEMA),
                                                                std::string("constant report_header ") + REPORT_HEADER, "constant streams " + d(STREAM_COUNT),
                                                                "constant hold_lot_steps " + d(HOLD_LOT_STEPS), "constant fields 65"});
    CHECK(std::string(VERSION) == "0.61.0");
    CHECK(SCHEMA == 36); /* P6-09a (L-A2): schema 36 */
    CHECK(std::string(REPORT_HEADER) == "# worldgen report v21");
    CHECK(STREAM_COUNT == 184);
}

TEST_CASE("P6-09d 10 (r3): the ranges of the 21 fields (the port); hold_wear is 0 to 2") {
    const Map t = shipped_tuning();
    REQUIRE(in_range(fields(), t));
    const std::vector<std::pair<std::string, std::pair<I64, I64>>> ranges = {
        {"hold_rich", {0, 1}}, {"hold_floor", {0, 1}}, {"hold_room_people", {1, 1000000}}, {"hold_rooms_min", {0, 16}},
        {"hold_rooms_max", {0, 16}}, {"hold_hub_permille", {250, 1000}}, {"hold_hub_search", {0, 32}}, {"hold_wear", {0, 2}},
        {"hold_forms", {0, 1}}, {"hold_reach_permille", {500, 1500}}, {"hold_leg_max", {8, 64}}, {"hold_hub_shift_min", {0, 16}},
        {"hold_hub_shift_max", {0, 16}}, {"hold_rough_loops", {0, 4}}, {"hold_rough_loop_permille", {0, 1000}}, {"hold_row_long_max", {2, 32}},
        {"hold_row_deep_max", {1, 16}}, {"hold_cellars", {0, 1}}, {"hold_cellar_rooms", {0, 16}}, {"hold_sink_levels", {0, 6}}, {"hold_items", {0, 1}},
        {"hold_join_chain", {0, 1}}, {"hold_den_deep_min", {1, 4}}};   // r4
    REQUIRE(ranges.size() == hold_fields().size());
    for (const auto& [name, r] : ranges) {
        CAPTURE(name);
        // the range is the field's alone: a value at either end is in range whatever structures_order then says of it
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

TEST_CASE("P6-09d 10 (r3): the two new order messages come after hold_rooms_min, in the spec's order; the sink bound only when it is not 0") {
    const Map t = shipped_tuning();
    const std::string rooms = "structures: hold_rooms_min is above hold_rooms_max", shift = "structures: hold_hub_shift_min is above hold_hub_shift_max",
                      sink = "structures: hold_sink_levels is below quarter_levels_max";
    // by hand
    CHECK(structures_order(t).empty());
    CHECK(structures_order(with(t, "hold_hub_shift_min=10")).empty());                                   // equal is allowed
    CHECK(structures_order(with(t, "hold_hub_shift_min=11")) == std::vector<std::string>{shift});
    CHECK(structures_order(with(t, "hold_hub_shift_min=0 hold_hub_shift_max=0")).empty());               // no shift at all
    CHECK(structures_order(with(t, "hold_sink_levels=3")).empty());                                      // equal to quarter_levels_max 3
    CHECK(structures_order(with(t, "hold_sink_levels=2")) == std::vector<std::string>{sink});
    CHECK(structures_order(with(t, "hold_sink_levels=0")).empty());                                      // 0 = quarter_levels_max: never tested
    CHECK(structures_order(with(t, "hold_sink_levels=1 quarter_levels_max=1")).empty());
    CHECK(structures_order(with(t, "hold_rich=0 hold_hub_shift_min=16 hold_hub_shift_max=0")) == std::vector<std::string>{shift});   // whatever the switches say
    CHECK(structures_order(with(t, "hold_rooms_min=11 hold_hub_shift_min=11 hold_sink_levels=1")) == std::vector<std::string>{rooms, shift, sink});
    // the golden's lines: every message, joined by " | "
    const auto lines = check_lines("order3 ");
    REQUIRE(lines.size() == 9U);
    for (const auto& [edits, want] : lines) {
        CAPTURE(edits);
        std::string got;
        for (const std::string& m : structures_order(with(t, edits))) got += (got.empty() ? "" : " | ") + m;
        CHECK((got.empty() ? std::string("ok") : got) == want);
    }
}

TEST_CASE("P6-09d 19 (r3): the fixture files (holds-off, holds-nowear, holds-tight and holds-r2 keep 50 lines; structures-small has 63; three keep 42)") {
    for (const std::string name : {"holds-off", "holds-nowear", "holds-tight", "holds-r2", "holds-r3", "structures-small"}) {
        CAPTURE(name);
        std::vector<std::string> order, want;
        for (const auto& [k, v] : read_fields(tuning_path(name))) order.push_back(k);
        // 19.1: the hold fixtures' 50-line files stay as they are on purpose; the shipped copy gains the thirteen lines;
        // 19.2 (r4): holds-r3 is r3's shipped file, 63 lines, so the two r4 fields are absent and hold_row_deep_max is 6
        const std::size_t n = name == "structures-small" ? fields().size() : name == "holds-r3" ? FIELDS_060_R3 : FIELDS_060;
        for (std::size_t i = 0; i < n; ++i) want.push_back(fields()[i].name);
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
        for (const auto& [k, v] : absent_060()) CHECK_MESSAGE(t.at(k) == v, k);   // ... so the 21 fields are absent
    }
    // a 50-line file leaves the thirteen r3 fields absent
    for (const std::string name : {"holds-off", "holds-nowear", "holds-tight", "holds-r2"}) {
        CAPTURE(name);
        const Map t = fixture_tuning(name);
        for (std::size_t i = FIELDS_060; i < fields().size(); ++i) CHECK_MESSAGE(t.at(fields()[i].name) == absent_060().at(fields()[i].name), fields()[i].name);
    }
    {   // (r4) holds-r3: r3's shipped values, the r4 rules off
        const Map t = fixture_tuning("holds-r3");
        CHECK(std::vector<I64>{t.at("hold_join_chain"), t.at("hold_den_deep_min"), t.at("hold_row_deep_max")} == std::vector<I64>{0, 1, 6});
        Map r3 = shipped_tuning();
        r3["hold_join_chain"] = 0;
        r3["hold_den_deep_min"] = 1;
        r3["hold_row_deep_max"] = 6;
        CHECK(t == r3);
    }
    // every fixture's file and its 23 values are the golden's
    for (const std::string name : {"holds-off", "holds-nowear", "holds-tight", "holds-r2", "holds-r3", "structures-small", "structures-deep", "structures-dug", "structures-flat"}) {
        CAPTURE(name);
        const Map t = fixture_tuning(name);
        std::string values;
        for (const std::string& f : hold_fields()) values += " " + f + "=" + d(t.at(f));
        CHECK(hgolden_with("fixture_tuning " + name + " ") == std::vector<std::string>{"fixture_tuning " + name + values});
        const auto file = read_fields(tuning_path(name));
        CHECK(hgolden_with("fixture " + name + " ") ==
              std::vector<std::string>{"fixture " + name + " derive/structures.toml " + d(static_cast<I64>(file.size())) + " " + file_sha256(tuning_path(name))});
    }
    // what each fixture is for: all four run r2's rules (the r3 fields absent)
    const Map r2 = r2_of(shipped_tuning());
    CHECK(fixture_tuning("holds-r2") == with(r2, "hold_wear=1"));                              // invariant 8 (r3): the rows of r2 as built
    CHECK(fixture_tuning("holds-off") == with(r2, "hold_rich=0 hold_floor=0 hold_wear=0"));   // invariant 8: the rows of 0.59.0
    CHECK(fixture_tuning("holds-nowear") == with(r2, "hold_wear=0"));                          // H6 off alone
    CHECK(fixture_tuning("holds-tight").at("hold_wear") == 1);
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
    REQUIRE(shipped_file.size() == 65U);
    for (std::size_t i = 0; i < 65; ++i) {
        CHECK(shipped_file[i].first == fields()[i].name);
        CHECK(shipped_file[i].second == fields()[i].shipped);
    }
    for (const auto& [edits, want] : check_lines("order ")) {
        CAPTURE(edits);
        const auto m = p609api::engine_order(with(shipped_tuning(), edits));   // the first failing message, or none
        CHECK((m.empty() ? std::string("ok") : m[0]) == want);
    }
    for (const auto& [edits, want] : check_lines("order3 ")) {   // (r3) the first of the golden's messages
        CAPTURE(edits);
        const auto m = p609api::engine_order(with(shipped_tuning(), edits));
        CHECK((m.empty() ? std::string("ok") : m[0]) == want.substr(0, want.find(" | ")));
    }
    for (const char* name : {"holds-off", "holds-nowear", "holds-tight", "holds-r2", "holds-r3", "structures-deep", "structures-dug", "structures-flat"}) {
        CAPTURE(name);
        CHECK(p609api::structures_tuning(p609api::structures_content(name)) == fixture_tuning(name));
    }
}

// --- 12: meta ------------------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-09d 12 (r3): a world holds the 82 meta keys, the 21 fields echoed and the eight counters as the golden has them") {
    P609D_REQUIRE_INTEGRATED();
    const World w = load_world(base_path());
    CHECK(w.meta.at("generator_version") == VERSION);
    CHECK(w.meta.at("schema_version") == "36"); /* P6-09a (L-A2): schema 36 */
    std::size_t n = 0;
    for (const auto& [k, v] : w.meta) {
        if (k.rfind("structures.", 0) != 0) continue;
        ++n;
        CAPTURE(k);
        CHECK(std::to_string(std::stoll(v)) == v);   // canonical
    }
    CHECK(n == 84U);
    for (const std::string& k : meta_keys()) CHECK_MESSAGE(w.meta.count(k) == 1U, k);
    const auto lines = hcase_lines("shipped-0-512", "meta");
    REQUIRE(lines.size() == 32U);   // 23 fields, eight counters and rooms_dropped
    for (const std::string& l : lines) {
        const auto kv = words(l);
        CAPTURE(l);
        CHECK(w.meta_int(kv.at(0)) == std::stoll(kv.at(1)));
    }
}

// --- 13: reader checks on corrupt copies ---------------------------------------------------------------------------------------------

TEST_CASE("P6-09d 13 (r3): the golden's 22 corrupt copies name ST0, ST5, ST6, ST7, ST8 and ST14 (runs now)") {
    const auto sql = hgolden_after("reader_sql "), msg = hgolden_after("reader ");
    REQUIRE(sql.size() == msg.size());
    REQUIRE(sql.size() == 23U);   // the 19 of r2, the three of spec 13 (r3) and d_st7_join_diagonal (r4)
    CHECK(hgolden_with("reader_count ") == std::vector<std::string>{"reader_count 23"});
    CHECK(words(sql.back()).at(0) == "d_st7_join_diagonal");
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
    for (const char* c : {"st0", "st5", "st6", "st7", "st8", "st14"}) CHECK_MESSAGE(checks.count(c) == 1U, c);
    // (r3) a plan hall is never collapsed (ST5), a join starts at the hub (ST7), a kept chronicle is an item (ST8)
    for (const char* c : {"d_st5_hall_collapsed", "d_st7_join_from_room", "d_st8_annals_missing"}) CHECK_MESSAGE(names.count(c) == 1U, c);
    for (std::size_t i = 0; i < sql.size(); ++i) {
        const std::string name = words(sql[i]).at(0);
        if (name == "d_st5_hall_collapsed" || name == "d_st5_plan_collapsed") {
            CHECK(sql[i].find("UPDATE structure_room SET state = 2 WHERE structure = ") != std::string::npos);
            CHECK(msg[i].find(" is malformed") != std::string::npos);
        }
        if (name == "d_st7_join_from_room") {
            CHECK(sql[i].find("UPDATE structure_link SET a = ") != std::string::npos);
            CHECK(msg[i].find(" is malformed") != std::string::npos);
        }
        if (name == "d_st8_annals_missing") {
            CHECK(sql[i].find("DELETE FROM structure_item WHERE structure = ") != std::string::npos);
            CHECK(msg[i].find(" lacks an item of kind 5") != std::string::npos);
        }
    }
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

TEST_CASE("P6-09d 15 (r3): the golden's report lines: nine hold lines after child_mines, in every world case (runs now)") {
    const std::vector<Case> all = all_world_cases();
    REQUIRE(all.size() == 29U);   // the thirteen names of r2, the eight `holds-r2-*` and (r4) the eight `holds-r3-*`
    for (const Case& c : all) {
        CAPTURE(c.name);
        const auto lines = hcase_lines(c.name, "report");
        REQUIRE(lines.size() == 14U);
        std::vector<std::string> heads = {"holds = ", "child_mines = "};
        heads.insert(heads.end(), hold_line_heads().begin(), hold_line_heads().end());
        for (const char* tail : {"rooms = ", "room_states = ", "rooms_dropped = "}) heads.emplace_back(tail);
        REQUIRE(heads.size() == lines.size());
        for (std::size_t i = 0; i < heads.size(); ++i) CHECK(lines[i].rfind(heads[i], 0) == 0);
        const auto value = [&lines](std::size_t i) { return p608d_f::ints_of(lines[i].substr(lines[i].find(" = ") + 3)); };
        const auto rooms = value(2), levels = value(3), fit = value(4), p50 = value(5), wear = value(6), shape = value(7), joins = value(8), breaks = value(9),
                   items = value(10);
        REQUIRE(rooms.size() == 5U);    // plan rooms / of them lot rows / hubs / added legs / added rooms of roles 6, 2 and 8
        REQUIRE(levels.size() == 3U);   // used levels / with five or more rooms / bare
        REQUIRE(fit.size() == 3U);      // hold_sunk / hold_unroomed / hold_floored
        REQUIRE(p50.size() == 3U);      // rooms per hold: median / least / most
        REQUIRE(wear.size() == 4U);     // damaged plan rooms / collapsed added rooms / collapsed plan rooms / blocked ways
        REQUIRE(shape.size() == 3U);    // hubbed quarter levels / of them with a turn / hold_cellar_levels
        REQUIRE(joins.size() == 3U);    // hold_joined / sunk plan rooms hung from room 1 / (r4) joined heads whose join's a is not a hub
        REQUIRE(breaks.size() == 3U);   // holds of decay 2 or more / of them with a collapsed room or a blocked way / hold_wear_floor
        REQUIRE(items.size() == 3U);    // holds with an item / copies and chronicles / hold_strongrooms
        CHECK(rooms[1] <= rooms[0]);
        CHECK(levels[1] <= levels[0]);
        CHECK(p50[1] <= p50[0]);
        CHECK(p50[0] <= p50[2]);
        CHECK(shape[1] <= shape[0]);
        CHECK(shape[0] == rooms[2]);    // a hub for each hubbed level
        CHECK(breaks[1] <= breaks[0]);
        CHECK(breaks[2] <= breaks[0]);
        CHECK(wear[2] <= rooms[0]);
        // the counters of the same case
        std::map<std::string, I64> meta;
        const auto meta_lines = hcase_lines(c.name, "meta");
        REQUIRE(meta_lines.size() == 32U);
        for (const std::string& l : meta_lines) meta[words(l).at(0)] = std::stoll(words(l).at(1));
        CHECK(levels[2] == meta.at("structures.hold_bare"));
        CHECK(fit == std::vector<I64>{meta.at("structures.hold_sunk"), meta.at("structures.hold_unroomed"), meta.at("structures.hold_floored")});
        CHECK(shape[2] == meta.at("structures.hold_cellar_levels"));
        CHECK(joins[0] == meta.at("structures.hold_joined"));
        CHECK(joins[2] <= joins[0]);
        if (meta.count("structures.hold_join_chain") && meta.at("structures.hold_join_chain") == 0) CHECK(joins[2] == 0);   // r3: every join leaves the hub
        CHECK(breaks[2] == meta.at("structures.hold_wear_floor"));
        CHECK(items[2] == meta.at("structures.hold_strongrooms"));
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
        if (meta.at("structures.hold_wear") < 2) {
            CHECK(wear[2] == 0);     // a plan room collapses only at hold_wear 2
            CHECK(breaks[2] == 0);   // and so does the wear floor
        }
        if (meta.at("structures.hold_forms") == 0) CHECK(shape[1] == 0);   // r2's legs all leave the hub: no turn
        if (meta.at("structures.hold_cellars") == 0) {
            CHECK(joins[0] == 0);   // every sunk head hangs from room 1 as at r2
            CHECK(shape[2] == 0);
        } else if (meta.at("structures.hold_bare") == 0 && meta.at("structures.hold_rich") == 1) {
            CHECK(joins[0] == meta.at("structures.hold_sunk"));   // every sunk group's head hangs from its level's hub
        }
        if (meta.at("structures.hold_items") == 0) CHECK(items[2] == 0);
        // the hold and hold3 lines of the case add up to the report's
        I64 plan = 0, rows = 0, hubs = 0, gals = 0, qs = 0, n = 0, fallen = 0;
        std::set<I64> worn;
        for (const auto& [id, f] : golden_hold_facts(c.name)) {
            ++n;
            plan += std::stoll(f.at("plan"));
            rows += std::stoll(f.at("rows"));
            hubs += std::stoll(f.at("hubs"));
            gals += std::stoll(f.at("galleries"));
            qs += std::stoll(f.at("quarters"));
            if (std::stoll(f.at("decay")) >= 2) {
                ++fallen;
                worn.insert(id);
            }
        }
        CHECK(n == p608d_f::ints_of(lines[0].substr(8)).at(0));   // holds = <count>/...
        CHECK(std::vector<I64>(rooms.begin(), rooms.begin() + 4) == std::vector<I64>{plan, rows, hubs, gals});
        CHECK(rooms[4] >= qs);   // the quarter rooms, and the chambers and strongrooms beside them
        CHECK(breaks[0] == fallen);
        I64 broken = 0, plan_collapsed = 0, with_item = 0, strong = 0, m = 0;
        for (const auto& [id, f] : golden_hold3(c.name)) {
            ++m;
            broken += worn.count(id) && f.at("broken") == "1" ? 1 : 0;
            plan_collapsed += std::stoll(f.at("plan_collapsed"));
            with_item += f.at("items") != "0" ? 1 : 0;
            strong += std::stoll(f.at("strongroom"));
            if (worn.count(id) && meta.at("structures.hold_wear") == 2) CHECK_MESSAGE(f.at("marked") == "1", "x" << id << ": invariant 13, a fallen hold shows a damaged or collapsed room");
            if (!worn.count(id)) CHECK_MESSAGE(f.at("marked") == "0", "x" << id << ": a hold of decay below 2 is not worn");
            CHECK(std::stoll(f.at("thin")) >= 0);
        }
        CHECK(m == n);
        CHECK(breaks[1] == broken);
        CHECK(wear[2] == plan_collapsed);
        CHECK(items[0] == with_item);
        CHECK(items[2] == strong);
    }
}

TEST_CASE("P6-09d 17 invariant 8 (r3): the `holds-r2-*` cases are the r2 rows of the shipped worlds: no r3 counter, no turn, no join, no strongroom (runs now)") {
    std::vector<Case> r2 = cases_r2_512();
    for (const Case& c : cases_r2_1024()) r2.push_back(c);
    REQUIRE(r2.size() == 8U);
    for (const Case& c : r2) {
        CAPTURE(c.name);
        const std::string twin = "shipped-" + c.name.substr(9);   // the same world under the shipped (r3) tuning
        const auto a = hcase_lines(c.name, "table"), b = hcase_lines(twin, "table");
        REQUIRE(a.size() == 6U);
        REQUIRE(b.size() == 6U);
        CHECK(a[1] == b[1]);   // structure_site: which site has a structure does not depend on the hold's rooms
        CHECK(a[3] != b[3]);   // structure_room
        CHECK(a[4] != b[4]);   // structure_link
        CHECK(words(a[0]).at(1) == words(b[0]).at(1));   // as many structures
        std::map<std::string, I64> meta;
        for (const std::string& l : hcase_lines(c.name, "meta")) meta[words(l).at(0)] = std::stoll(words(l).at(1));
        CHECK(meta.at("structures.hold_wear") == 1);
        for (const char* k : {"hold_forms", "hold_cellars", "hold_sink_levels", "hold_items", "hold_joined", "hold_cellar_levels", "hold_wear_floor", "hold_strongrooms"})
            CHECK_MESSAGE(meta.at(std::string("structures.") + k) == 0, k);
        for (const auto& [id, f] : golden_hold3(c.name)) {
            CAPTURE(id);
            CHECK(f.at("strongroom") == "0");
            CHECK(f.at("plan_collapsed") == "0");
            for (const Level3& L : golden_levels3(f.at("levels"))) {
                CHECK(L.turn == 0);
                CHECK(L.legs <= 4);   // r2: at most four galleries, all off the hub
            }
        }
        // the same holds, hold for hold, in both tunings
        const auto h2 = golden_hold_facts(c.name), h3 = golden_hold_facts(twin);
        REQUIRE(h2.size() == h3.size());
        for (const auto& [id, f] : h2) {
            const auto g = h3.find(id);
            REQUIRE(g != h3.end());
            CHECK(f.at("settlement") == g->second.at("settlement"));
            CHECK(f.at("pop") == g->second.at("pop"));
            CHECK(f.at("decay") == g->second.at("decay"));
            CHECK(std::stoll(f.at("plan")) <= std::stoll(g->second.at("plan")));   // 5 (r3): the sink bound rooms more groups, never fewer
        }
    }
}

TEST_CASE("P6-09d 15 (r3): report v19 holds the nine hold lines after child_mines, as the golden has them and as the rows count") {
    P609D_REQUIRE_INTEGRATED();
    const std::string report = p609api::world_report(base_path());
    CHECK(report.rfind(std::string(REPORT_HEADER) + "\n", 0) == 0);   // lead ruling L-38: the header stays v19
    const auto block = structures_block(report);
    REQUIRE(block.size() == 41U);   // the 32 lines of v18, the five of r2 and the four of r3
    CHECK(kept_report_lines(block) == hcase_lines("shipped-0-512", "report"));
    std::size_t at = 0;
    while (at < block.size() && block[at].rfind("child_mines = ", 0) != 0) ++at;
    REQUIRE(at + 9 < block.size());
    REQUIRE(at > 0U);
    CHECK(block[at - 1].rfind("holds = ", 0) == 0);
    const auto& heads = hold_line_heads();
    for (std::size_t i = 0; i < heads.size(); ++i) CHECK(block[at + 1 + i].rfind(heads[i], 0) == 0);
    const HoldWorld h = load_hold_world(base_path());
    const auto want = hold_report_lines_r3(h);
    REQUIRE(want.size() == heads.size());
    for (std::size_t i = 0; i < want.size(); ++i) CHECK(block[at + 1 + i] == want[i]);
    // the whole block is the P6-09 golden's (re-recorded at 0.60.0 r3)
    CHECK(block == case_lines("structures-small-0-512", "report"));
}

}  // TEST_SUITE
