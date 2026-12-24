// P6-09d richer holds (docs/specs/p6-09d-richer-holds.md r1), 19 `worldgen-tests-structures-p609d-property`: the
// invariants of section 17 on whole worlds, by the scan of p6_09d_checks.hpp (covers of 2 from `plan_part`, groups from
// the kind-7 links), beside the P6-09 scan, both readers and the five report lines counted from the rows: shipped seeds
// 0 to 9 at 512 and the fixtures holds-off, holds-nowear and holds-tight; hold_wear changes states alone; two runs and
// threads 1 and 4 give the same bytes; the floor of RH7 as a WARN that names the world.
//
// Every case needs generator 0.60.0. Written without a compiler at hand (tests notes, section "P6-09d").
//
// r3: this file is the entry `-property-a` (invariants 1 to 9; `check_hold_world` also runs the r3 scan). The entry
// `-property-b` is derive_structures_p609d_r3_property_test.cpp (invariants 10 to 16, the floors of RH12 to RH17, the
// holds-r2 worlds). H6 below compares the two r2 fixtures holds-nowear and holds-r2, which differ in hold_wear alone.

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
I64 fact(const std::map<std::string, std::string>& f, const char* key) { return std::stoll(f.at(key)); }

// RH7, the floor for the poorest world: a hold with two levels of six or more rooms each and twenty rooms in all.
bool has_floor_hold(const HoldWorld& h) {
    for (const auto& [id, f] : hold_facts(h)) {
        I64 good = 0;
        for (const I64 n : p608d_f::ints_of(f.at("per_level"))) good += n >= 6 ? 1 : 0;
        if (good >= 2 && fact(f, "rooms") >= 20) return true;
    }
    return false;
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-09d 17, 18 RH1: shipped seeds 0 to 4 at 512 meet the invariants, both readers and the report lines") {
    P609D_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed) check_hold_world(shipped_512(seed), shipped_tuning(), "shipped-" + std::to_string(seed) + "-512");
}

TEST_CASE("P6-09d 17, 18 RH1: shipped seeds 5 to 9 at 512 meet the invariants, both readers and the report lines") {
    P609D_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 5; seed < 10; ++seed) check_hold_world(shipped_512(seed), shipped_tuning(), "shipped-" + std::to_string(seed) + "-512");
}

TEST_CASE("P6-09d 17: holds-off, holds-nowear and holds-tight at 512 meet the invariants; what each fixture forces is seen") {
    P609D_REQUIRE_INTEGRATED();
    using namespace col;
    using namespace hcol;
    for (const Case& c : cases_512()) {
        if (c.fixture.empty()) continue;
        const std::string path = world_of(c);
        const Map t = case_tuning(c);
        check_hold_world(path, t, c.name);
        const HoldWorld h = load_hold_world(path);
        std::map<I64, const IRow*> hold;
        for (const IRow& s : h.w.st) {
            if (s[S_OWNER_TYPE] == 4) hold[s[S_ID]] = &s;
        }
        REQUIRE(!hold.empty());
        CAPTURE(c.name);
        if (c.fixture == "holds-off") {
            // the rooms of 0.59.0: a plot hall (kind 7) or a gallery (kind 11) is a room, no lot row is one, no hub,
            // every plan room and room 1 intact (L-32: galleries were rooms of role 6 at 0.59.0, P6-09 10.3)
            for (const IRow& r : h.w.rooms) {
                const auto it = hold.find(r[0]);
                if (it == hold.end()) continue;
                const I64 kind = h.kind_of((*it->second)[S_PLAN], r[R_PART]);
                CHECK((r[R_PART] == 0 || kind == 7 || kind == 11));
                if (r[R_PART] > 0 || r[R_SEQ] == 1) CHECK(r[R_STATE] == 0);
            }
            for (const IRow& l : h.w.links) {
                if (hold.count(l[0]) && l[L_PART] > 0) CHECK(h.kind_of((*hold.at(l[0]))[S_PLAN], l[L_PART]) == 11);
            }
        } else if (c.fixture == "holds-nowear") {
            for (const IRow& r : h.w.rooms) {
                if (hold.count(r[0]) && (r[R_PART] > 0 || r[R_SEQ] == 1)) CHECK(r[R_STATE] == 0);   // invariant 6
            }
        } else {
            // holds-tight: hub search 0 and a hub as large as room 1, a second level for every hold
            CHECK(h.w.meta_int("structures.hold_bare") > 0);
            CHECK(h.w.meta_int("structures.hold_floored") == 0);
            for (const auto& [id, f] : hold_facts(h)) CHECK_MESSAGE(fact(f, "levels") >= 2, "x" << id);
            // 7.3: with hold_hub_search 0 the one candidate is (0, 0): a hub lies under the centre of room 1
            for (const auto& [id, s] : hold) {
                std::set<I64> seen;
                const IRow* one = nullptr;
                for (const IRow& r : h.w.rooms) {
                    if (r[0] != id) continue;
                    if (r[R_SEQ] == 1) one = &r;
                    if (r[R_PART] != 0 || r[R_SEQ] == 1 || r[R_ROLE] != 5 || !seen.insert(r[R_LEVEL]).second) continue;
                    bool used = false;
                    for (const IRow& lv : h.w.levels) used = used || (lv[0] == id && lv[LV_LEVEL] == r[R_LEVEL] && lv[LV_KIND] == 8);
                    if (!used) continue;
                    REQUIRE(one != nullptr);
                    CHECK_MESSAGE((r[R_U0] + r[R_U1] == (*one)[R_U0] + (*one)[R_U1] && r[R_V0] + r[R_V1] == (*one)[R_V0] + (*one)[R_V1]),
                                  "x" << id << " room " << r[R_SEQ]);
                }
            }
        }
    }
}

TEST_CASE("P6-09d H6, 17 invariant 6: hold_wear changes the state of plan rooms and room 1 of worn holds, and nothing else") {
    P609D_REQUIRE_INTEGRATED();
    using namespace col;
    const Case nowear = cases_512().at(7);
    REQUIRE(nowear.fixture == "holds-nowear");
    const Case r2 = cases_r2_512().at(0);   // (r3) hold_wear 1 with r2's rules: the same world, seed 0
    REQUIRE(r2.seed == nowear.seed);
    Map worn_t = fixture_tuning("holds-nowear");
    worn_t["hold_wear"] = 1;
    REQUIRE(fixture_tuning("holds-r2") == worn_t);
    const std::string a = world_of(nowear), b = world_of(r2);
    const auto ta = table_lines(a), tb = table_lines(b);
    REQUIRE(ta.size() == tb.size());
    for (std::size_t i = 0; i < ta.size(); ++i) {
        if (words(ta[i]).at(0) == "structure_room") {
            CHECK(ta[i] != tb[i]);
        } else {
            CHECK(ta[i] == tb[i]);
        }
    }
    const World wa = load_world(a), wb = load_world(b);
    REQUIRE(wa.rooms.size() == wb.rooms.size());
    CHECK(wa.outlines == wb.outlines);
    std::map<I64, const IRow*> st;
    for (const IRow& s : wb.st) st[s[S_ID]] = &s;
    I64 differ = 0, worn = 0, marked = 0;
    std::set<I64> shows;
    for (std::size_t i = 0; i < wa.rooms.size(); ++i) {
        const IRow& ra = wa.rooms[i];
        const IRow& rb = wb.rooms[i];
        const IRow& s = *st.at(rb[0]);
        if (s[S_OWNER_TYPE] == 4 && s[S_DECAY] >= 2 && rb[R_STATE] != 0) shows.insert(rb[0]);
        if (ra == rb) continue;
        ++differ;
        CAPTURE(rb[0]);
        CAPTURE(rb[R_SEQ]);
        IRow x = ra, y = rb;
        x[R_STATE] = 0;
        y[R_STATE] = 0;
        CHECK(x == y);                                       // the state alone
        CHECK(ra[R_STATE] == 0);
        CHECK(rb[R_STATE] == 1);                             // damaged, never collapsed
        CHECK(s[S_OWNER_TYPE] == 4);                         // a hold's room
        CHECK(s[S_DECAY] >= 2);                              // of a worn hold (9)
        CHECK((rb[R_PART] > 0 || rb[R_SEQ] == 1));           // a plan room or room 1 (reading T-7)
    }
    CHECK(differ > 0);
    for (const auto& [id, s] : st) {
        if ((*s)[S_OWNER_TYPE] != 4 || (*s)[S_DECAY] < 2) continue;
        ++worn;
        marked += shows.count(id) ? 1 : 0;
    }
    REQUIRE(worn > 0);
    // RH8 is a pooled target (at least 80% of worn holds show wear); one world is reported, not failed
    WARN_MESSAGE(marked * 10 >= worn * 8, "seed 0 at 512: " << marked << " of " << worn << " worn holds show a damaged or collapsed room");
    CHECK(marked > 0);
}

TEST_CASE("P6-09d 17 invariant 9: two runs and threads 1 and 4 give the same bytes") {
    P609D_REQUIRE_INTEGRATED();
    const std::string a = shipped_512(2);
    const std::string again = p609api::generated(2, 512, p609api::shipped(), "p609d-shipped-2-512-again");
    const std::string four = p609api::generated(2, 512, p609api::shipped(), "p609d-shipped-2-512-threads4", 4);
    const auto bytes = dbtest::read_file(a);
    CHECK(bytes == dbtest::read_file(again));
    CHECK(bytes == dbtest::read_file(four));
    // the floor decision of 7.1 is a pre-pass over the settlements: a fixture where it fires nowhere and threads 4
    const Case tight = cases_512().at(8);
    REQUIRE(tight.fixture == "holds-tight");
    CHECK(dbtest::read_file(world_of(tight)) ==
          dbtest::read_file(p609api::generated(tight.seed, 512, p609api::structures_content("holds-tight"), "p609d-holds-tight-0-512-threads4", 4)));
}

TEST_CASE("P6-09d 18 RH7: the floor for the poorest world: a hold of two levels of six rooms and twenty rooms in all (reported)") {
    P609D_REQUIRE_INTEGRATED();
    I64 with = 0;
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string name = "shipped-" + std::to_string(seed) + "-512";
        const HoldWorld h = load_hold_world(shipped_512(seed));
        const bool ok = has_floor_hold(h);
        with += ok ? 1 : 0;
        // RH7 is stated for 1024 defaults and measured by validation; at 512 a miss names the world and does not fail
        WARN_MESSAGE(ok, name << ": no hold with two levels of six or more rooms and twenty rooms in all");
        // 7.1: what the floor guarantees when a world has a hold at all: one with two levels
        I64 holds = 0, two = 0;
        for (const auto& [id, f] : hold_facts(h)) {
            ++holds;
            two += fact(f, "levels") >= 2 ? 1 : 0;
        }
        if (holds > 0) CHECK_MESSAGE(two >= 1, name << ": no hold has a second level though hold_floor is 1");
        CHECK(h.w.meta_int("structures.hold_floored") <= 1);
    }
    CHECK(with >= 5);
}

}  // TEST_SUITE
