// P6-09d richer holds, revision r4 (docs/specs/p6-09d-richer-holds.md r4), 19.2 `worldgen-tests-structures-p609d-property-b`:
// invariants 17 to 19 of section 17 on whole worlds, by the scan of p6_09d_r4_checks.hpp (and the den check of the r3
// scan), which are written from the spec and read the rows alone: every join has two or three axis-parallel points, a
// room of its level placed before it as its `a`, ends at an end of its head and starts at its `a`; a sunk head is
// reached from its hub; no den of a rough hold is under two steps on a side. Shipped seeds 0 to 9 at 512 and the
// fixtures; the same worlds with hold_join_chain 0, hold_den_deep_min 1 and hold_row_deep_max 6 (fixture holds-r3, r3's
// shipped file) against the r3 table hashes the golden keeps; what RH13 and RH15 (r4) count, the floors as WARNs that
// name the world.
//
// This file shares its entry, and so its worlds, with derive_structures_p609d_r3_property_test.cpp (19.2: no new entry;
// should the entry pass the others in time, this file is the one to move to a `-property-c`).
//
// Every case needs generator 0.60.0 at r4. Written without a compiler at hand (tests notes, section "P6-09d r4").

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "../db_test_support.hpp"
#include "p6_09d_api.hpp"

namespace {

using namespace p609dapi;

std::string shipped_512(std::uint64_t seed) {
    if (seed < 5) return world_of(cases_512().at(static_cast<std::size_t>(seed)));
    return p609api::generated(seed, 512, p609api::shipped(), "shipped-" + std::to_string(seed) + "-512");
}
std::string name_512(std::uint64_t seed) { return "shipped-" + std::to_string(seed) + "-512"; }

// The r4 scan and the r3 scan (which holds invariant 19 and the amended 12) of one world, and both readers.
JoinStats check_r4(const std::string& path, const Map& t, const std::string& name) {
    CAPTURE(name);
    const HoldWorld h = load_hold_world(path);
    REQUIRE(h.w.ran());
    JoinStats js;
    const auto bad = hold_invariants_r4(h, t, &js);
    CHECK_MESSAGE(bad.empty(), (bad.empty() ? std::string() : bad[0] + " (" + d(static_cast<I64>(bad.size())) + " problems)"));
    const HoldKeep keep = load_hold_keep(path);
    const auto bad3 = hold_invariants_r3(h, t, &keep);
    CHECK_MESSAGE(bad3.empty(), (bad3.empty() ? std::string() : bad3[0] + " (" + d(static_cast<I64>(bad3.size())) + " problems)"));
    CHECK(p609api::index_problem(path).empty());    // ST0 and ST7 as amended (13 r4)
    CHECK(p609api::verify_problem(path).empty());   // ST14: the reader's own rounds of 8.2 (invariant 18 for every join)
    // 12, 15 (r4): no new counter; hold_joined still counts each joined head once; the third count of hold_joins
    if (chain_on(t) && t.at("hold_rich") == 1) {
        CHECK(js.joins == h.w.meta_int("structures.hold_joined"));
        CHECK(js.from_hub + js.not_hub == js.joins);
        CHECK(js.two_points + js.three_points == js.joins);
    } else {
        CHECK(js.joins == 0);
    }
    const auto counts = p608d_f::ints_of(hold_report_lines_r3(h).at(6).substr(13));
    REQUIRE(counts.size() == 3U);
    CHECK(counts[2] == js.not_hub);
    return js;
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-09d 17 invariants 17 to 19 (r4): shipped seeds 0 to 4 at 512, by the scan and both readers; the joins the golden counts") {
    P609D_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const JoinStats js = check_r4(shipped_512(seed), shipped_tuning(), name_512(seed));
        CAPTURE(seed);
        const auto want = golden_joins4(name_512(seed));   // the reference's count of the same world
        CHECK(js.joins == want.at("joins"));
        CHECK(js.from_hub == want.at("from_hub"));
        CHECK(js.passing == want.at("passing"));
        CHECK(js.passing_hewn == want.at("passing_hewn"));
        CHECK(js.joins_hewn == want.at("joins_hewn"));
        CHECK(js.longest == want.at("longest"));
        CHECK(js.hub_most == want.at("hub_most"));
        CHECK(js.passing <= want.at("forced"));              // invariant 18: only a forced join passes a room
        const DenStats dn = den_stats(load_hold_world(shipped_512(seed)));
        CHECK(dn.dens == want.at("dens"));
        CHECK(dn.shallow == want.at("dens_two_steps_or_less"));
        CHECK(dn.strip == 0);
    }
}

TEST_CASE("P6-09d 17 invariants 17 to 19 (r4): shipped seeds 5 to 9 at 512, by the scan and both readers") {
    P609D_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 5; seed < 10; ++seed) check_r4(shipped_512(seed), shipped_tuning(), name_512(seed));
}

TEST_CASE("P6-09d 17 invariants 8, 17 to 19 (r4): the fixtures: with hold_join_chain absent every join leaves its hub in a straight line, as at r3") {
    P609D_REQUIRE_INTEGRATED();
    std::vector<Case> cs;
    for (const Case& c : cases_512()) {
        if (!c.fixture.empty()) cs.push_back(c);
    }
    cs.push_back(cases_r2_512().at(0));
    cs.push_back(cases_r3_512().at(0));
    cs.push_back(cases_r3_512().at(1));
    for (const Case& c : cs) {
        const Map t = case_tuning(c);
        REQUIRE_FALSE(chain_on(t));
        REQUIRE(den_deep_min(t) == 1);
        const std::string path = world_of(c);
        const JoinStats js = check_r4(path, t, c.name);   // the r3 scan holds r3's joins: from the hub, two points
        CHECK(js.not_hub == 0);
        CAPTURE(c.name);
        const HoldWorld h = load_hold_world(path);
        CHECK(h.w.meta_int("structures.hold_join_chain") == 0);
        CHECK(h.w.meta_int("structures.hold_den_deep_min") == 1);
        CHECK(h.w.meta_int("structures.hold_row_deep_max") == 6);
        if (c.fixture != "holds-r3") continue;
        // r3's joins: every kind-3 link into a plan room has two points (a straight join), whatever its direction
        const auto holds = hold_rows(h.w);
        for (const auto& [sid, H] : holds) {
            for (std::size_t i = 0; i < H.lk.size(); ++i) {
                const IRow& l = *H.lk[i];
                const auto b = H.by.find(l[col::L_B]);
                if (l[col::L_KIND] != 3 || b == H.by.end() || (*b->second)[col::R_PART] <= 0) continue;
                const auto dec = decode_points(h.w.points.at(H.lk_at[i]));
                REQUIRE(dec.has_value());
                CHECK_MESSAGE(dec->size() == 2U, "x" << sid << " link " << l[col::L_SEQ]);
            }
        }
    }
}

TEST_CASE("P6-09d 17 invariant 8 (r4), 19.2: hold_join_chain 0, hold_den_deep_min 1 and hold_row_deep_max 6 give the r3 table hashes the golden keeps, seeds 0 to 4 at 512") {
    P609D_REQUIRE_INTEGRATED();
    for (const Case& c : cases_r3_512()) {
        CAPTURE(c.name);
        const std::string path = world_of(c);
        const auto want = hcase_lines(c.name, "table");   // the r3 golden's lines of `shipped-<seed>-512` (the reference's gate)
        REQUIRE(want.size() == 6U);
        std::map<std::string, std::string> by;
        for (const std::string& l : table_lines(path)) by[words(l).at(0)] = l;
        for (const std::string& l : want) {
            const auto it = by.find(words(l).at(0));
            REQUIRE(it != by.end());
            CHECK(it->second == l);
        }
        // the same world under the shipped tuning: the same structures and sites, other rooms and links
        std::map<std::string, std::string> sby;
        for (const std::string& l : table_lines(shipped_512(c.seed))) sby[words(l).at(0)] = l;
        CHECK(sby.at("structure_site") == by.at("structure_site"));
        CHECK(sby.at("structure_room") != by.at("structure_room"));
        CHECK(sby.at("structure_link") != by.at("structure_link"));
    }
    // two runs with threads 1 and 4 give the same bytes with the r4 fields absent
    const Case c = cases_r3_512().at(3);
    CHECK(dbtest::read_file(world_of(c)) ==
          dbtest::read_file(p609api::generated(c.seed, 512, p609api::structures_content("holds-r3"), "p609d-holds-r3-3-512-threads4", 4)));
}

TEST_CASE("P6-09d 18.2 RH15 (r4): joins that pass a room, joins from a hub, the longest join: counted from the rows, the floors reported with the world's name") {
    P609D_REQUIRE_INTEGRATED();
    const Map t = shipped_tuning();
    JoinStats all;
    I64 worlds_chained = 0;
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string name = name_512(seed);
        const HoldWorld h = load_hold_world(shipped_512(seed));
        JoinStats js;
        const auto bad = hold_invariants_r4(h, t, &js);
        CAPTURE(name);
        CHECK(bad.empty());   // invariant 17: no diagonal leg in any world (hard)
        // the floor: in every world at most a tenth of the joins pass a room (by construction only forced joins do)
        WARN_MESSAGE(js.passing * 10 <= js.joins, name << ": " << js.passing << " of " << js.joins << " joins pass a room"
                                                       << (js.passing_list.empty() ? std::string() : " (first: " + js.passing_list.front() + ")"));
        // reported: the critic asks for at most two joins on one side of a hub; the count here is per hub, not per side
        WARN_MESSAGE(js.hub_most <= 4, name << ": " << js.hub_most << " joins leave one hub");
        all.joins += js.joins;
        all.joins_hewn += js.joins_hewn;
        all.passing += js.passing;
        all.passing_hewn += js.passing_hewn;
        all.from_hub += js.from_hub;
        all.not_hub += js.not_hub;
        all.two_points += js.two_points;
        all.three_points += js.three_points;
        all.longest = std::max(all.longest, js.longest);
        all.hub_most = std::max(all.hub_most, js.hub_most);
        worlds_chained += js.not_hub > 0 ? 1 : 0;
    }
    REQUIRE(all.joins > 0);
    // RH15 (r4): passing joins at most 10% pooled and at most 10% of the joins of hewn holds taken alone
    CHECK(all.passing * 10 <= all.joins);
    CHECK(all.passing_hewn * 10 <= std::max<I64>(all.joins_hewn, 1));
    // the rule acts: some joins chain (their a is not a hub), some turn a corner, and not every join does either
    CHECK(all.not_hub > 0);
    CHECK(all.from_hub > 0);
    CHECK(all.three_points > 0);
    CHECK(all.two_points > 0);
    CHECK(worlds_chained >= 5);
    MESSAGE("RH15 (r4), ten worlds at 512: " << all.joins << " joins, " << all.from_hub << " from a hub, " << all.passing << " passing (" << all.passing_hewn << " of "
                                              << all.joins_hewn << " in hewn holds), longest " << all.longest << " m, most on one hub " << all.hub_most);
}

TEST_CASE("P6-09d 17 invariant 19, 18.2 RH13 (r4): no den of a rough hold is under two steps on a side; r3's values leave some") {
    P609D_REQUIRE_INTEGRATED();
    I64 dens = 0, shallow = 0;
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const DenStats n = den_stats(load_hold_world(shipped_512(seed)));
        CAPTURE(seed);
        CHECK(n.strip == 0);   // hard (invariant 19, RH13's floor)
        dens += n.dens;
        shallow += n.shallow;
    }
    REQUIRE(dens > 0);
    // reported: the share 4 m deep or less is expected to stay about a quarter (r3: 28%)
    WARN_MESSAGE(shallow * 100 <= dens * 40, shallow << " of " << dens << " dens are 4 m deep or less (RH13: about a quarter expected)");
    MESSAGE("RH13 (r4), ten worlds at 512: " << shallow << " of " << dens << " dens are two steps deep or less, none under two");
    // the same worlds at r3's values (fixture holds-r3): some dens are one step deep, which is what the bound removes
    I64 strips = 0;
    for (const Case& c : cases_r3_512()) strips += den_stats(load_hold_world(world_of(c))).strip;
    CHECK(strips > 0);
}

}  // TEST_SUITE
