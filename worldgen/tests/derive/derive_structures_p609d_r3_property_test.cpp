// P6-09d richer holds, revision r3 (docs/specs/p6-09d-richer-holds.md r3), 19.1 `worldgen-tests-structures-p609d-property-b`
// (lead ruling L-40): the invariants 10 to 16 of section 17 on whole worlds, by the scan of p6_09d_r3_checks.hpp, which is
// written from the spec and reads the rows alone (joins from the hub, one way down, the wear floor, what may collapse,
// the items of 9.2, the strongroom): shipped seeds 0 to 9 at 512 and the fixtures; two runs and threads 1 and 4 give the
// same bytes; the same worlds with the thirteen r3 fields absent and hold_wear 1 (fixture holds-r2) against the r2 table
// hashes the golden keeps; the floors of RH12 to RH17 for the poorest world, each as a WARN that names the world.
//
// Every case needs generator 0.60.0 at r3. Written without a compiler at hand (tests notes, section "P6-09d r3").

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

// The r3 scan alone, with the kept books and chronicles of the world (invariant 15).
void check_r3(const std::string& path, const Map& t, const std::string& name) {
    CAPTURE(name);
    const HoldWorld h = load_hold_world(path);
    REQUIRE(h.w.ran());
    const HoldKeep keep = load_hold_keep(path);
    const auto bad = hold_invariants_r3(h, t, &keep);
    CHECK_MESSAGE(bad.empty(), (bad.empty() ? std::string() : bad[0] + " (" + d(static_cast<I64>(bad.size())) + " problems)"));
    CHECK(p609api::index_problem(path).empty());    // ST0 to ST13 as amended (13 r3)
    CHECK(p609api::verify_problem(path).empty());   // ST14: the reader's own recomputation
}

// What the rows of one world say for the counters of 12 (r3) and the floors of 18.1.
struct Census {
    I64 holds = 0, fallen = 0, marked = 0, broken = 0, one_level_fallen = 0, one_level_broken = 0;
    I64 pop_levels = 0, reach700 = 0, over1500 = 0, full_reach_holds = 0, alike_holds = 0, two_level_holds = 0;
    I64 single_room_deepest = 0, strongrooms = 0, vault_rooms = 0, with_item = 0, with_kept = 0, joined_heads = 0, sunk_heads_on_hubbed = 0;
    I64 plan_rooms = 0, plan_collapsed = 0, hall_collapsed = 0;
};
Census census_of(const HoldWorld& h, const Map& t) {
    using namespace col;
    Census c;
    const auto lkind = level_kinds_of(h.w);
    const auto facts = hold3_facts(h);
    for (const auto& [sid, H] : hold_rows(h.w)) {
        ++c.holds;
        const Hold3& m = facts.at(sid);
        const bool fallen = (*H.s)[S_DECAY] >= 2;
        std::map<I64, I64> per;            // used level -> rooms
        std::map<I64, I64> hub_of;         // level -> the seq of its hub (an added room of role 5 on a level of kind 8)
        I64 deepest = -1;
        for (const IRow* rp : H.rm) {
            const IRow& r = *rp;
            const auto k = lkind.find({sid, r[R_LEVEL]});
            const I64 kind = k == lkind.end() ? 0 : k->second;
            if (kind != 7 && kind != 8) continue;
            ++per[r[R_LEVEL]];
            deepest = std::min(deepest, r[R_LEVEL]);
            if (r[R_PART] == 0 && r[R_SEQ] != 1 && r[R_ROLE] == 5 && kind == 8 && !hub_of.count(r[R_LEVEL])) hub_of[r[R_LEVEL]] = r[R_SEQ];
            c.vault_rooms += r[R_PART] == 0 && r[R_ROLE] == 8 && kind == 8 ? 1 : 0;
            if (r[R_PART] > 0) {
                ++c.plan_rooms;
                c.plan_collapsed += r[R_STATE] == 2 ? 1 : 0;
                c.hall_collapsed += r[R_STATE] == 2 && r[R_ROLE] != 6 && r[R_ROLE] != 16 ? 1 : 0;
            }
        }
        // 8.1, invariant 10: a sunk plan room whose tree link is a join (kind 3) from its level's hub
        for (const IRow* rp : H.rm) {
            const IRow& r = *rp;
            if (r[R_PART] == 0 || r[R_LEVEL] >= -1) continue;
            const IRow* x = H.tree(r[R_SEQ]);
            if (x == nullptr) continue;
            const auto hub = hub_of.find(r[R_LEVEL]);
            const bool head = (*x)[L_KIND] != 7;   // a head of a sunk group: not hung by a plan tunnel from a room of its group
            if (head && hub != hub_of.end()) ++c.sunk_heads_on_hubbed;
            // (r4, 8.2) with hold_join_chain 1 a join's `a` is the hub or any room connected before it
            const bool chain = t.count("hold_join_chain") != 0U && t.at("hold_join_chain") == 1 && t.at("hold_cellars") == 1;
            if ((*x)[L_KIND] == 3 && hub != hub_of.end() && (chain || (*x)[L_A] == hub->second)) ++c.joined_heads;
        }
        c.single_room_deepest += deepest < -1 && per[deepest] == 1 ? 1 : 0;
        c.strongrooms += m.strongroom;
        c.with_item += m.items > 0 ? 1 : 0;
        for (const IRow* it : H.it) {
            const I64 k = (*it)[icol::I_KIND];
            if (k == 3 || k == 4 || k == 5) {
                ++c.with_kept;
                break;
            }
        }
        if (fallen) {
            ++c.fallen;
            c.marked += m.marked;
            c.broken += m.broken;
            if (per.size() == 1U) {
                ++c.one_level_fallen;
                c.one_level_broken += m.broken;
            }
        }
        // RH12: the population levels -2 .. -Q_P (the hubbed levels down to quarter_levels_max that hold quarter rooms)
        I64 levels = 0, reached = 0;
        std::vector<I64> pop;
        for (const auto& [lv, L] : m.levels) {
            if (lv < -t.at("quarter_levels_max") || !hub_of.count(lv) || L.quarters == 0) continue;
            ++levels;
            pop.push_back(lv);
            const bool ok = m.span1 > 0 && L.span * 1000 >= m.span1 * 700;
            reached += ok ? 1 : 0;
            c.over1500 += m.span1 > 0 && L.span * 1000 > m.span1 * 1500 ? 1 : 0;
        }
        c.pop_levels += levels;
        c.reach700 += reached;
        c.full_reach_holds += levels >= 2 && reached == levels ? 1 : 0;
        if (pop.size() >= 2U) {
            ++c.two_level_holds;
            bool alike = false;
            for (std::size_t i = 0; i < pop.size(); ++i) {
                for (std::size_t j = i + 1; j < pop.size(); ++j) alike = alike || levels_alike(H, pop[i], pop[j]);
            }
            c.alike_holds += alike ? 1 : 0;
        }
    }
    return c;
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-09d 17 invariants 10 to 16 (r3): shipped seeds 0 to 4 at 512, by the scan and both readers") {
    P609D_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed) check_r3(shipped_512(seed), shipped_tuning(), name_512(seed));
}

TEST_CASE("P6-09d 17 invariants 10 to 16 (r3): shipped seeds 5 to 9 at 512, by the scan and both readers") {
    P609D_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 5; seed < 10; ++seed) check_r3(shipped_512(seed), shipped_tuning(), name_512(seed));
}

TEST_CASE("P6-09d 17 invariants 10 to 16 (r3): the fixtures holds-off, holds-nowear, holds-tight and holds-r2 (the r3 rules off) pass the scan too") {
    P609D_REQUIRE_INTEGRATED();
    std::vector<Case> cs;
    for (const Case& c : cases_512()) {
        if (!c.fixture.empty()) cs.push_back(c);
    }
    cs.push_back(cases_r2_512().at(0));
    for (const Case& c : cs) {
        const Map t = case_tuning(c);
        const std::string path = world_of(c);
        check_r3(path, t, c.name);
        // absent = r2: no r3 counter counts, no join, no strongroom, no collapsed plan room, no turn
        const HoldWorld h = load_hold_world(path);
        CAPTURE(c.name);
        for (const char* k : {"hold_joined", "hold_cellar_levels", "hold_wear_floor", "hold_strongrooms"}) CHECK_MESSAGE(h.w.meta_int(std::string("structures.") + k) == 0, k);
        const Census n = census_of(h, t);
        CHECK(n.joined_heads == 0);
        CHECK(n.vault_rooms == 0);
        CHECK(n.plan_collapsed == 0);
        for (const auto& [id, m] : hold3_facts(h)) {
            for (const auto& [lv, L] : m.levels) CHECK_MESSAGE(L.turn == 0, "x" << id << " level " << lv);
        }
    }
}

TEST_CASE("P6-09d 12 (r3): the four counters are what the rows show: joins from a hub, strongrooms, and never a collapsed hall") {
    P609D_REQUIRE_INTEGRATED();
    const Map t = shipped_tuning();
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        CAPTURE(seed);
        const HoldWorld h = load_hold_world(shipped_512(seed));
        const Census n = census_of(h, t);
        REQUIRE(n.holds > 0);
        // invariant 10, RH15 (hard): hold_joined counts the sunk heads that hang from their level's hub by a join
        CHECK(h.w.meta_int("structures.hold_joined") == n.joined_heads);
        CHECK(n.sunk_heads_on_hubbed == n.joined_heads);   // every sunk head on a hubbed level is joined, none hangs from room 1
        CHECK(h.w.meta_int("structures.hold_joined") <= h.w.meta_int("structures.hold_sunk"));
        if (h.w.meta_int("structures.hold_bare") == 0) CHECK(h.w.meta_int("structures.hold_joined") == h.w.meta_int("structures.hold_sunk"));
        // 9.2: a strongroom is one added room of role 8 on a hold's level, at most one a hold
        CHECK(h.w.meta_int("structures.hold_strongrooms") == n.strongrooms);
        CHECK(n.vault_rooms == n.strongrooms);
        // 9.1: a plan hall is never collapsed (ST5); a plan row or gallery may be
        CHECK(n.hall_collapsed == 0);
        CHECK(h.w.meta_int("structures.hold_wear_floor") <= n.fallen);
        CHECK(h.w.meta_int("structures.hold_cellar_levels") >= 0);
        // 5 (r3): with the sink bound above quarter_levels_max a world may use levels below -3 for sunk groups
        for (const IRow& lv : h.w.levels) {
            if (lv[hcol::LV_KIND] == 8) CHECK(lv[hcol::LV_LEVEL] >= -t.at("hold_sink_levels"));
        }
    }
}

TEST_CASE("P6-09d 17 invariant 13, 18.1 RH16 (r3): every fallen hold shows wear; a collapsed room or a blocked way in nearly all (reported)") {
    P609D_REQUIRE_INTEGRATED();
    const Map t = shipped_tuning();
    I64 fallen = 0, broken = 0, one = 0, one_broken = 0, floor = 0, plan = 0, plan_collapsed = 0;
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const HoldWorld h = load_hold_world(shipped_512(seed));
        const Census n = census_of(h, t);
        CAPTURE(seed);
        CHECK(n.marked == n.fallen);   // hard: a room of state 1 or 2 in every hold of decay 2 or more
        // the floor of RH16: in every world with a fallen hold, each shows a collapsed room or a blocked way, but those
        // invariant 13 excepts (nothing may collapse: the scan above holds the exception); reported
        WARN_MESSAGE(n.broken == n.fallen, name_512(seed) << ": " << n.broken << " of " << n.fallen << " fallen holds show a collapsed room or a blocked way");
        fallen += n.fallen;
        broken += n.broken;
        one += n.one_level_fallen;
        one_broken += n.one_level_broken;
        floor += h.w.meta_int("structures.hold_wear_floor");
        plan += n.plan_rooms;
        plan_collapsed += n.plan_collapsed;
    }
    REQUIRE(fallen > 0);
    CHECK(broken * 2 >= fallen);   // far below the target, far above r2 (8 of 13): the rule acts
    WARN_MESSAGE(one_broken * 100 >= one * 95, one_broken << " of " << one << " fallen one-level holds are broken (RH16: at least 95%)");
    WARN_MESSAGE(floor * 100 <= fallen * 40, "hold_wear_floor in " << floor << " of " << fallen << " fallen holds (RH16: at most 40%)");
    CHECK(plan_collapsed > 0);     // H9: plan rows and galleries do collapse
    CHECK(plan_collapsed < plan);
}

TEST_CASE("P6-09d 18.1 RH12, RH14, RH15, RH17 (r3): the floors for the poorest world, each reported with the world's name") {
    P609D_REQUIRE_INTEGRATED();
    const Map t = shipped_tuning();
    I64 levels = 0, reach = 0, over = 0, two = 0, alike = 0, worlds_item = 0, strong = 0;
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string name = name_512(seed);
        const HoldWorld h = load_hold_world(shipped_512(seed));
        const Census n = census_of(h, t);
        // RH12: at least 75% of the population levels reach 700 per mille of the hall level's span, and some hold with
        // two or more levels reaches it on every one (a world with no such hold is named, not failed)
        WARN_MESSAGE(n.reach700 * 4 >= n.pop_levels * 3, name << ": " << n.reach700 << " of " << n.pop_levels << " population levels reach 700 per mille");
        if (n.two_level_holds > 0) WARN_MESSAGE(n.full_reach_holds >= 1, name << ": no hold with two population levels reaches 700 per mille on each");
        // RH14: at most one hold with alike levels
        WARN_MESSAGE(n.alike_holds <= 1, name << ": " << n.alike_holds << " holds have alike population levels");
        // RH15: no hold's deepest used level is a single room
        WARN_MESSAGE(n.single_room_deepest == 0, name << ": " << n.single_room_deepest << " holds end in a level of one room");
        // RH17: a hold with an item of kind 3, 4 or 5
        WARN_MESSAGE(n.with_kept >= 1, name << ": no hold holds an item of kind 3, 4 or 5");
        levels += n.pop_levels;
        reach += n.reach700;
        over += n.over1500;
        two += n.two_level_holds;
        alike += n.alike_holds;
        worlds_item += n.with_kept >= 1 ? 1 : 0;
        strong += n.strongrooms;
    }
    // pooled over the ten worlds: the targets as stated are validation's to measure on 200 worlds; here only that the
    // rules act at all, with wide margins (the reference's census of these worlds: 96.8% reach 700, no alike hold)
    REQUIRE(levels > 0);
    CHECK(reach * 2 >= levels);
    WARN_MESSAGE(reach * 10 >= levels * 9, reach << " of " << levels << " population levels reach 700 per mille (RH12: at least 90%)");
    WARN_MESSAGE(over * 50 <= levels, over << " of " << levels << " population levels are above 1,500 per mille (RH12: at most 2%)");
    WARN_MESSAGE(alike * 50 <= two, alike << " of " << two << " holds with two population levels have alike levels (RH14: at most 2%)");
    CHECK(alike * 4 <= two);
    CHECK(worlds_item >= 5);
    CHECK(strong >= 1);   // 9.2: some hold of ten worlds has a strongroom
}

TEST_CASE("P6-09d 17 invariant 9 (r3): two runs and threads 1 and 4 give the same bytes with the r3 rules on") {
    P609D_REQUIRE_INTEGRATED();
    // seed 3: joins, cellar levels and strongrooms in one world (the golden's counters of shipped-3-512)
    std::map<std::string, I64> meta;
    for (const std::string& l : hcase_lines("shipped-3-512", "meta")) meta[words(l).at(0)] = std::stoll(words(l).at(1));
    REQUIRE(meta.at("structures.hold_joined") > 0);
    REQUIRE(meta.at("structures.hold_cellar_levels") > 0);
    REQUIRE(meta.at("structures.hold_strongrooms") > 0);
    const std::string a = shipped_512(3);
    const std::string again = p609api::generated(3, 512, p609api::structures_content("structures-small"), "p609d-r3-shipped-3-512-again");
    const std::string four = p609api::generated(3, 512, p609api::structures_content("structures-small"), "p609d-r3-shipped-3-512-threads4", 4);
    const auto bytes = dbtest::read_file(a);
    CHECK(bytes == dbtest::read_file(again));
    CHECK(bytes == dbtest::read_file(four));
    // and with the r3 fields absent
    const Case r2 = cases_r2_512().at(3);
    CHECK(dbtest::read_file(world_of(r2)) ==
          dbtest::read_file(p609api::generated(r2.seed, 512, p609api::structures_content("holds-r2"), "p609d-holds-r2-3-512-threads4", 4)));
}

TEST_CASE("P6-09d 17 invariant 8, 19.1 (r3): the thirteen fields absent and hold_wear 1 give the r2 table hashes the golden keeps, seeds 0 to 4 at 512") {
    P609D_REQUIRE_INTEGRATED();
    for (const Case& c : cases_r2_512()) {
        CAPTURE(c.name);
        const std::string path = world_of(c);
        const auto want = hcase_lines(c.name, "table");
        REQUIRE(want.size() == 6U);
        const auto got = table_lines(path);
        std::map<std::string, std::string> by;
        for (const std::string& l : got) by[words(l).at(0)] = l;
        for (const std::string& l : want) {
            const auto it = by.find(words(l).at(0));
            REQUIRE(it != by.end());
            CHECK(it->second == l);
        }
        // the same world under the shipped tuning: the same structures and sites, other rooms and links
        const std::string twin = "shipped-" + c.name.substr(9);
        const auto tw = hcase_lines(twin, "table");
        REQUIRE(tw.size() == 6U);
        const auto shipped_lines = table_lines(shipped_512(c.seed));
        std::map<std::string, std::string> sby;
        for (const std::string& l : shipped_lines) sby[words(l).at(0)] = l;
        CHECK(sby.at("structure_site") == by.at("structure_site"));
        CHECK(sby.at("structure_room") != by.at("structure_room"));
        CHECK(sby.at("structure_link") != by.at("structure_link"));
    }
}

}  // TEST_SUITE
