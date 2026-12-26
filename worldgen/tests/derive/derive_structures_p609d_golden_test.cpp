// P6-09d richer holds (docs/specs/p6-09d-richer-holds.md r1), 19 `worldgen-tests-structures-p609d-golden`: the world
// cases of the golden worldgen/tests/golden/p6-09d-holds.txt, written by the independent reference
// worldgen/tests/reference/p6_09_structures_reference.py (`holds-golden`) and never from the engine: the six tables
// that move, the eight echoed fields and the counters, the report lines of holds and rooms, and one line of facts for
// every hold. Shipped seeds 0 to 4, holds-off seeds 0 and 1, holds-nowear seed 0 and holds-tight seeds 0 and 1 at 512;
// in the slow suite shipped seeds 0 to 2 at 1024, the witness of RH4 and the identity golden p6-09d-identity.txt.
//
// Runs now: the form of the golden and what its lines say about each other (invariant 8 between holds-off and the P6-09
// golden, H6 between holds-nowear and shipped). Needs generator 0.60.0: every world.
// Written without a compiler at hand (tests notes, section "P6-09d").
//
// r3: 21 world cases (the eight `holds-r2-*` keep r2's rows: the thirteen r3 fields absent, hold_wear 1), thirty meta
// lines and fourteen report lines a case, a `hold3` line of facts for every hold (what RH12 to RH17 count), and in the
// slow suite the witnesses of RH16 (seed 42 settlement 55) and RH14 (seed 25 settlement 7) at 1024.

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_09d_api.hpp"
#include "worldgen/core/sha256.hpp"
#include "../p6_09a_identity.hpp"
#include "worldgen/inspect/hashes.hpp"
#include "worldgen/inspect/history_report.hpp"

namespace {

using namespace p609dapi;

const std::vector<std::string>& moved_tables() {   // 12: the tables whose rows a hold owns
    static const std::vector<std::string> t = {"structure", "structure_site", "structure_level", "structure_room", "structure_link", "structure_item"};
    return t;
}
std::vector<Case> all_cases() { return all_world_cases(); }   // (r3) with the eight `holds-r2-*` cases
I64 fact(const std::map<std::string, std::string>& f, const char* key) { return std::stoll(f.at(key)); }

void check_golden_case(const Case& c) {
    CAPTURE(c.name);
    const std::string path = world_of(c);
    const auto tables = hcase_lines(c.name, "table"), meta = hcase_lines(c.name, "meta"), report = hcase_lines(c.name, "report");
    REQUIRE(tables.size() == 6U);
    const auto got = table_lines(path);   // the nine tables, in new_tables() order
    for (const std::string& l : tables) CHECK_MESSAGE(std::find(got.begin(), got.end(), l) != got.end(), l);
    const HoldWorld h = load_hold_world(path);
    REQUIRE(meta.size() == 32U);   // (r4) 23 fields, eight counters, rooms_dropped
    for (const std::string& l : meta) {
        const auto kv = words(l);
        CAPTURE(l);
        CHECK(h.w.meta_int(kv.at(0)) == std::stoll(kv.at(1)));
    }
    // (r3) what RH12 to RH17 count for every hold: the reference's `hold3` line against the rows
    for (const std::string& p : hold3_problems(h, c.name)) FAIL_CHECK(p);
    {   // (r4) the reference's `joins4` line against the scan of the rows; the forced joins are the reference's alone
        const Map t = case_tuning(c);
        const auto want4 = golden_joins4(c.name);
        JoinStats js;
        for (const std::string& p : hold_invariants_r4(h, t, &js)) FAIL_CHECK(p);
        CHECK(js.joins == want4.at("joins"));
        CHECK(js.from_hub == want4.at("from_hub"));
        CHECK(js.passing == want4.at("passing"));
        CHECK(js.joins_hewn == want4.at("joins_hewn"));
        CHECK(js.longest == want4.at("longest"));
        CHECK(js.hub_most == want4.at("hub_most"));
        if (t.at("hold_rich") == 1 && t.at("hold_forms") == 1) {   // the reference counts dens where the forms of r3 lay them
            const DenStats dn = den_stats(h);
            CHECK(dn.dens == want4.at("dens"));
            CHECK(dn.shallow == want4.at("dens_two_steps_or_less"));
            CHECK(dn.strip == want4.at("dens_under_two"));
        }
    }
    CHECK(kept_report_lines(structures_block(p609api::world_report(path))) == report);
    // one line for every hold: the reference's count of its rows
    const auto want = golden_hold_facts(c.name);
    const auto have = hold_facts(h);
    REQUIRE(have.size() == want.size());
    for (const auto& [id, f] : want) {
        CAPTURE(id);
        const auto it = have.find(id);
        REQUIRE(it != have.end());
        for (const auto& [k, v] : it->second) CHECK_MESSAGE(f.at(k) == v, k << ": the golden has " << f.at(k) << ", the rows " << v);
    }
    CHECK(p609api::index_problem(path).empty());
    CHECK(p609api::verify_problem(path).empty());
}

std::string history_text(const worldgen::db::WorldReader& r, worldgen::inspect::HistoryLevel level) {
    auto t = worldgen::inspect::build_history_report(r, level);
    REQUIRE(t.ok());
    std::string out;   // the reference's form: the report without the generator_version line
    std::size_t start = 0;
    const std::string& text = t.value();
    while (start < text.size()) {
        std::size_t end = text.find('\n', start);
        end = end == std::string::npos ? text.size() : end + 1;
        if (text.compare(start, 17, "generator_version") != 0) out.append(text, start, end - start);
        start = end;
    }
    return out;
}

}  // namespace

TEST_SUITE("structures-golden") {

TEST_CASE("P6-09d 19 (r3): the golden holds 21 world cases, each with six tables, thirty meta lines, fourteen report lines and its holds") {
    REQUIRE(all_cases().size() == 29U);   // (r4) with the eight `holds-r3-*` cases
    for (const Case& c : all_cases()) {
        CAPTURE(c.name);
        const auto tables = hcase_lines(c.name, "table");
        REQUIRE(tables.size() == 6U);
        for (std::size_t i = 0; i < 6; ++i) CHECK(words(tables[i]).at(0) == moved_tables()[i]);
        std::vector<std::string> keys, want_keys;
        for (const std::string& l : hcase_lines(c.name, "meta")) keys.push_back(words(l).at(0));
        want_keys = kept_meta_keys();   // the 21 fields, the eight hold counters, rooms_dropped
        REQUIRE(want_keys.size() == 32U);   // (r4) 23 fields
        CHECK(keys == want_keys);
        // the echoed fields are the case's tuning
        const Map t = case_tuning(c);
        for (const std::string& l : hcase_lines(c.name, "meta")) {
            const auto kv = words(l);
            const std::string f = kv.at(0).substr(11);
            if (t.count(f)) CHECK_MESSAGE(std::stoll(kv.at(1)) == t.at(f), l);
        }
        CHECK(hcase_lines(c.name, "report").size() == 14U);
        const I64 sink = t.at("hold_sink_levels") > 0 ? t.at("hold_sink_levels") : t.at("quarter_levels_max");   // 5 (r3): S
        const auto holds3 = golden_hold3(c.name);
        // every hold: its level and room counts agree with themselves
        const auto holds = golden_hold_facts(c.name);
        REQUIRE(!holds.empty());
        REQUIRE(holds3.size() == holds.size());
        std::set<I64> settlements;
        for (const auto& [id, f] : holds) {
            CAPTURE(id);
            const auto f3 = holds3.find(id);
            REQUIRE(f3 != holds3.end());
            CHECK(f3->second.at("settlement") == f.at("settlement"));
            const auto levels3 = golden_levels3(f3->second.at("levels"));
            CHECK(static_cast<I64>(levels3.size()) <= fact(f, "levels"));   // the population levels are used levels below -1
            for (const Level3& L : levels3) {
                CHECK(L.level <= -2);
                CHECK(L.level >= -t.at("quarter_levels_max"));
                CHECK(L.legs <= 12);                             // invariant 5 (r3)
                CHECK(L.quarters <= t.at("hold_rooms_max"));
                CHECK(L.lots >= L.quarters);                     // 7.4: a dwelling at least for every added quarter room
                if (t.at("hold_forms") == 0) CHECK(L.turn == 0);
            }
            if (t.at("hold_cellars") == 1 && t.at("hold_rich") == 1) CHECK(f3->second.at("thin") == "0");   // RH15 on the golden's worlds
            if (t.at("hold_items") == 0) CHECK(f3->second.at("strongroom") == "0");
            CHECK(settlements.insert(fact(f, "settlement")).second);   // one hold a settlement
            const auto per = p608d_f::ints_of(f.at("per_level"));
            CHECK(static_cast<I64>(per.size()) == fact(f, "levels"));
            I64 on_used = 0;
            for (const I64 n : per) on_used += n;
            CHECK(on_used <= fact(f, "rooms"));   // a delving's rooms are not on a used level
            CHECK(fact(f, "rows") <= fact(f, "plan"));
            CHECK(fact(f, "plan") + fact(f, "hubs") + fact(f, "galleries") + fact(f, "quarters") < fact(f, "rooms") + 1);
            CHECK(fact(f, "great") >= 1);
            CHECK(fact(f, "damaged") + fact(f, "collapsed") <= fact(f, "rooms"));
            if (t.at("hold_rich") == 1) {
                CHECK(fact(f, "levels") >= 1);
                CHECK(fact(f, "levels") <= std::max<I64>(3, sink));                   // 5 (r3): the hall level and the levels down to -S
                CHECK(fact(f, "hubs") <= fact(f, "levels") - 1);                      // 7.3: a hub for an added level, or a bare one
                CHECK(fact(f, "galleries") <= (t.at("hold_forms") == 1 || t.at("hold_cellars") == 1 ? 12 : 4) * fact(f, "hubs"));   // invariant 5 (r3: 12 legs)
                CHECK(fact(f, "quarters") <= t.at("hold_rooms_max") * fact(f, "hubs"));
                if (fact(f, "hubs") == 0) CHECK(fact(f, "galleries") + fact(f, "quarters") == 0);
            } else {
                CHECK(fact(f, "rows") + fact(f, "hubs") == 0);
            }
        }
    }
}

TEST_CASE("P6-09d 17 invariant 8: the holds-off lines (the 0.59.0 rows) against the shipped lines of the same seeds") {
    // The six `table` lines of holds-off seeds 0 and 1 are, byte for byte, the lines the P6-09 golden held for
    // structures-small seeds 0 and 1 at 0.59.0 (compared when the golden was recorded: tests notes, "P6-09d"), so the
    // engine case below that reproduces them proves invariant 8 on two worlds. That golden is re-recorded at 0.60.0, so
    // what can run here is the difference between the two tunings.
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{1}}) {
        const std::string off = "holds-off-" + std::to_string(seed) + "-512", on = "shipped-" + std::to_string(seed) + "-512";
        CAPTURE(off);
        const auto a = hcase_lines(off, "table"), b = hcase_lines(on, "table");
        REQUIRE(a.size() == 6U);
        REQUIRE(b.size() == 6U);
        CHECK(a[1] == b[1]);   // structure_site: which site has a structure does not depend on the hold's rooms
        CHECK(a[3] != b[3]);   // structure_room
        CHECK(a[4] != b[4]);   // structure_link
        CHECK(std::stoll(words(a[3]).at(1)) < std::stoll(words(b[3]).at(1)));
        CHECK(words(a[0]).at(1) == words(b[0]).at(1));   // as many structures
        const auto r = hcase_lines(off, "report");
        CHECK(r.at(4) == "hold_fit = 0/0/0");
        CHECK(r.at(6).rfind("hold_wear = 0/0/0/", 0) == 0);   // the fourth count is P6-09's caved-in ways
        CHECK(r.at(7) == "hold_shape = 0/0/0");
        CHECK(r.at(8).rfind("hold_joins = 0/", 0) == 0);      // no join; the sunk halls of 0.59.0 hang from room 1
        CHECK(r.at(10).rfind("hold_items = ", 0) == 0);
        CHECK(r.at(10).substr(r.at(10).rfind('/')) == "/0");   // no strongroom
        // the shipped lines are the P6-09 golden's structures-small lines (one world, two goldens)
        const auto old = case_lines("structures-small-" + std::to_string(seed) + "-512", "table");
        for (const std::string& l : b) CHECK_MESSAGE(std::find(old.begin(), old.end(), l) != old.end(), l);
    }
}

TEST_CASE("P6-09d H6: holds-nowear seed 0 differs from holds-r2 seed 0 (hold_wear 1, r2's rules) in structure_room alone, and no plan room of it is damaged") {
    const auto a = hcase_lines("holds-nowear-0-512", "table"), b = hcase_lines("holds-r2-0-512", "table");
    REQUIRE(a.size() == 6U);
    REQUIRE(b.size() == 6U);
    for (std::size_t i = 0; i < 6; ++i) {
        if (i == 3) {
            CHECK(a[i] != b[i]);
            CHECK(words(a[i]).at(1) == words(b[i]).at(1));   // as many rooms
        } else {
            CHECK(a[i] == b[i]);
        }
    }
    const auto ra = hcase_lines("holds-nowear-0-512", "report"), rb = hcase_lines("holds-r2-0-512", "report");
    for (std::size_t i = 0; i < 6; ++i) CHECK(ra.at(i) == rb.at(i));   // holds, child_mines and the four count lines
    const auto wa = p608d_f::ints_of(ra.at(6).substr(12)), wb = p608d_f::ints_of(rb.at(6).substr(12));
    CHECK(wa.at(0) == 0);
    CHECK(wb.at(0) > 0);
    CHECK(wa.at(1) == wb.at(1));   // hold_wear 1 collapses nothing
    CHECK(wa.at(2) == 0);          // (r3) a plan room collapses only at hold_wear 2
    CHECK(wb.at(2) == 0);
    CHECK(wa.at(3) == wb.at(3));   // the blocked ways are P6-09's cave-ins: hold_wear 1 adds none
    const auto ha = golden_hold_facts("holds-nowear-0-512"), hb = golden_hold_facts("holds-r2-0-512");
    REQUIRE(ha.size() == hb.size());
    for (const auto& [id, f] : ha) {
        const auto& g = hb.at(id);
        CHECK(f.at("collapsed") == g.at("collapsed"));
        CHECK(fact(f, "damaged") <= fact(g, "damaged"));
        if (fact(f, "decay") < 2) CHECK(f == g);   // a hold that is not worn is the same hold
    }
}

TEST_CASE("P6-09d 19: holds-tight shows what it forces: a second level for every hold, bare levels, more quarter rooms") {
    for (const char* name : {"holds-tight-0-512", "holds-tight-1-512"}) {
        CAPTURE(name);
        std::map<std::string, I64> meta;
        for (const std::string& l : hcase_lines(name, "meta")) meta[words(l).at(0)] = std::stoll(words(l).at(1));
        CHECK(meta.at("structures.hold_bare") > 0);       // hold_hub_search 0: no hub off the centre
        CHECK(meta.at("structures.hold_floored") == 0);   // hold_floor 0
        I64 two = 0, n = 0;
        for (const auto& [id, f] : golden_hold_facts(name)) {
            ++n;
            two += fact(f, "levels") >= 2 ? 1 : 0;
            CHECK(fact(f, "levels") <= 3);
        }
        CHECK(two == n);   // quarter_pop_2 = 0
    }
}

TEST_CASE("P6-09d 17 invariant 8 (r3), 19.1: holds-r2 seeds 0 to 4 at 512 (the thirteen fields absent, hold_wear 1) give the r2 table hashes the golden keeps") {
    P609D_REQUIRE_INTEGRATED();
    for (const Case& c : cases_r2_512()) check_golden_case(c);
}

TEST_CASE("P6-09d 17 invariant 8 (r4), 19.2: holds-r3 seeds 0 to 4 at 512 (hold_join_chain 0, hold_den_deep_min 1, hold_row_deep_max 6) give the r3 table hashes the golden keeps") {
    P609D_REQUIRE_INTEGRATED();
    for (const Case& c : cases_r3_512()) check_golden_case(c);
}

TEST_CASE("P6-09d 19: shipped seeds 0 to 4 at 512 give the golden's tables, counters, report lines and holds") {
    P609D_REQUIRE_INTEGRATED();
    const auto cs = cases_512();
    for (std::size_t i = 0; i < 5; ++i) check_golden_case(cs.at(i));
}

TEST_CASE("P6-09d 19: holds-off, holds-nowear and holds-tight at 512 give the golden's tables, counters, report lines and holds") {
    P609D_REQUIRE_INTEGRATED();
    const auto cs = cases_512();
    for (std::size_t i = 5; i < cs.size(); ++i) check_golden_case(cs.at(i));
}

}  // TEST_SUITE

TEST_SUITE("structures-p609d-slow" * doctest::skip()) {

TEST_CASE("P6-09d 19 (slow): shipped seeds 0 to 2 at 1024 give the golden's tables, counters, report lines and holds") {
    P609D_REQUIRE_INTEGRATED();
    for (const Case& c : cases_1024()) check_golden_case(c);
}

TEST_CASE("P6-09d 17 invariant 8 (r4) (slow): holds-r3 seeds 0 to 2 at 1024 give the r3 table hashes the golden keeps") {
    P609D_REQUIRE_INTEGRATED();
    for (const Case& c : cases_r3_1024()) check_golden_case(c);
}

TEST_CASE("P6-09d 17 invariant 8 (r3) (slow): holds-r2 seeds 0 to 2 at 1024 give the r2 table hashes the golden keeps") {
    P609D_REQUIRE_INTEGRATED();
    for (const Case& c : cases_r2_1024()) check_golden_case(c);
}

// The two witnesses of spec 19.1. The reference had no world of seed 42 or 25 at 1024 at hand when these were written
// (tests notes, "P6-09d r3"), so they assert what the spec says of each hold, from the rows alone.
TEST_CASE("P6-09d 18.2 RH16 (slow, r4): the witness, seed 42 settlement 55 at 1024: damaged and collapsed rooms (no great-hall requirement)") {
    P609D_REQUIRE_INTEGRATED();
    using namespace col;
    const Case c{"shipped-42-1024", "", 42, 1024};
    const HoldWorld h = load_hold_world(world_of(c));
    bool seen = false;
    for (const auto& [sid, H] : hold_rows(h.w)) {
        if ((*H.s)[S_OWNER] != 55) continue;
        seen = true;
        CHECK((*H.s)[S_DECAY] >= 2);
        I64 damaged = 0, collapsed = 0;
        for (const IRow* r : H.rm) {
            damaged += (*r)[R_STATE] == 1 ? 1 : 0;
            collapsed += (*r)[R_STATE] == 2 ? 1 : 0;
        }
        // 18.2 (r4, L-45): the wording is "damaged and collapsed rooms"; the counts differ from r3's, since the wear
        // draws are keyed by room and link seq, which move. Should this fail, validation names another fallen hold of
        // the world (18.2) and this case follows it.
        CHECK(damaged >= 1);
        CHECK(collapsed >= 1);
    }
    CHECK(seen);
    check_hold_world(world_of(c), shipped_tuning(), c.name);
}

TEST_CASE("P6-09d 19.2 (slow, r4): seed 18 settlement 23 at 1024 (the critic's fan of seven joins): no diagonal leg, every a before its b, invariant 18") {
    P609D_REQUIRE_INTEGRATED();
    using namespace col;
    const Case c{"shipped-18-1024", "", 18, 1024};
    const std::string path = world_of(c);
    const HoldWorld h = load_hold_world(path);
    JoinStats js;
    for (const std::string& p : hold_invariants_r4(h, shipped_tuning(), &js)) FAIL_CHECK(p);   // 17: axis-parallel legs, a before b
    CHECK(p609api::verify_problem(path).empty());   // 18 for every join: ST14 replays the rounds of 8.2
    const auto lkind = level_kinds_of(h.w);
    bool seen = false;
    for (const auto& [sid, H] : hold_rows(h.w)) {
        if ((*H.s)[S_OWNER] != 23) continue;
        seen = true;
        I64 hub = 0, joins = 0, from_hub = 0;   // on level -2
        for (const IRow* r : H.rm) {
            const auto k = lkind.find({sid, (*r)[R_LEVEL]});
            if ((*r)[R_LEVEL] == -2 && (*r)[R_PART] == 0 && (*r)[R_ROLE] == 5 && k != lkind.end() && k->second == 8) hub = (*r)[R_SEQ];
        }
        for (const IRow* r : H.rm) {
            if ((*r)[R_LEVEL] != -2 || (*r)[R_PART] <= 0) continue;
            const IRow* x = H.tree((*r)[R_SEQ]);
            if (x == nullptr || (*x)[L_KIND] != 3) continue;
            ++joins;
            from_hub += (*x)[L_A] == hub ? 1 : 0;
            CHECK((*x)[L_A] < (*r)[R_SEQ]);
        }
        CHECK(joins >= 1);
        // reported, not asserted (19.2): at most two of its joins with the hub as a on level -2
        WARN_MESSAGE(from_hub <= 2, "seed 18 settlement 23: " << from_hub << " of " << joins << " joins of level -2 leave the hub");
    }
    CHECK(seen);
    WARN_MESSAGE(js.passing == 0, "seed 18 at 1024: " << js.passing << " joins pass a room");
}

TEST_CASE("P6-09d 18.1 RH14 (slow): the witness, seed 25 settlement 7 at 1024: two population levels that are not alike") {
    P609D_REQUIRE_INTEGRATED();
    using namespace col;
    const Case c{"shipped-25-1024", "", 25, 1024};
    const HoldWorld h = load_hold_world(world_of(c));
    const auto lkind = level_kinds_of(h.w);
    bool seen = false;
    for (const auto& [sid, H] : hold_rows(h.w)) {
        if ((*H.s)[S_OWNER] != 7) continue;
        seen = true;
        std::set<I64> hubbed;
        for (const IRow* r : H.rm) {
            const auto k = lkind.find({sid, (*r)[R_LEVEL]});
            if ((*r)[R_PART] == 0 && (*r)[R_ROLE] == 5 && (*r)[R_SEQ] != 1 && k != lkind.end() && k->second == 8) hubbed.insert((*r)[R_LEVEL]);
        }
        REQUIRE(hubbed.count(-2) == 1U);
        REQUIRE(hubbed.count(-3) == 1U);
        CHECK_FALSE(levels_alike(H, -2, -3));   // RH14: different forms, hubs apart
    }
    CHECK(seen);
    check_hold_world(world_of(c), shipped_tuning(), c.name);
}

TEST_CASE("P6-09d 18 RH4 (slow): the witness, seed 2 settlement 12 at 1024: three levels, six rooms on each, thirty in all") {
    // the golden's line first (runs now): the reference's hold
    const std::map<std::string, std::string>* line = nullptr;
    const auto holds = golden_hold_facts("shipped-2-1024");
    for (const auto& [id, f] : holds) {
        if (f.at("settlement") == "12") line = &f;
    }
    REQUIRE(line != nullptr);
    CHECK(line->at("pop") == "4959");
    CHECK(fact(*line, "levels") == 3);
    for (const I64 n : p608d_f::ints_of(line->at("per_level"))) CHECK(n >= 6);
    CHECK(fact(*line, "rooms") >= 30);
    P609D_REQUIRE_INTEGRATED();
    const HoldWorld h = load_hold_world(world_of(cases_1024().at(2)));
    bool seen = false;
    for (const auto& [id, f] : hold_facts(h)) {
        if (f.at("settlement") != "12") continue;
        seen = true;
        CHECK(fact(f, "levels") == 3);
        for (const I64 n : p608d_f::ints_of(f.at("per_level"))) CHECK(n >= 6);
        CHECK(fact(f, "rooms") >= 30);
    }
    CHECK(seen);
}

TEST_CASE("P6-09d 17 invariant 1 (slow): seeds 0 and 1 at 1024 keep every layer, table and history report of 0.59.0 but the six tables and meta") {
    P609D_REQUIRE_INTEGRATED();
    for (std::size_t i = 0; i < 2; ++i) {
        const Case c = cases_1024().at(i);
        CAPTURE(c.name);
        const std::string path = world_of(c);
        auto opened = worldgen::db::WorldReader::open(path);
        REQUIRE(opened.ok());
        auto file = worldgen::inspect::hash_file(path);
        REQUIRE(file.ok());
        auto det = worldgen::inspect::detail_hashes(opened.value());
        REQUIRE(det.ok());
        std::vector<std::string> got;
        std::istringstream in(worldgen::inspect::format_detail(file.value(), det.value()));
        for (std::string l; std::getline(in, l);) {
            bool drop = l.rfind("file ", 0) == 0 || l.rfind("table meta ", 0) == 0;   // schema stays 35: its line is kept
            for (const char* t : {"structure", "structure_level", "structure_room", "structure_link", "structure_item"}) drop = drop || l.rfind(std::string("table ") + t + " ", 0) == 0;
            if (!drop) got.push_back(c.name + " " + l);
        }
        for (const auto level : {worldgen::inspect::HistoryLevel::summary, worldgen::inspect::HistoryLevel::full}) {
            got.push_back(c.name + " history " + (level == worldgen::inspect::HistoryLevel::summary ? "summary " : "full ") +
                          worldgen::sha256_hex(std::string_view(history_text(opened.value(), level))));
        }
        std::vector<std::string> want;
        for (const std::string& l : holds_identity_lines()) {
            if (l.rfind(c.name + " ", 0) == 0) want.push_back(l);
        }
        REQUIRE(want.size() > 80U);
        CHECK(p609a_identity::narrowed(got) == p609a_identity::narrowed(want));   // P6-09a 20.2 step 9: without the catalogue lines and the report hashes
    }
}

}  // TEST_SUITE
