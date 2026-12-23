// P6-09 site plans (docs/specs/p6-09-site-plans.md r2), 27.1 `worldgen-tests-structures-property-a`: shipped seeds 0 to 4
// at 512 meet the invariants of 25 by an independent scan of the rows (coverage, levels, no overlap, reachability,
// outlines, the passable way to every item, guards as cut vertices with burrows, item coverage from the earlier tables,
// built floors tiled, burrow ends), both readers accept them (ST0 to ST14), the floor SS11 of 26 holds for the poorest of
// them, and two runs and threads 1 and 4 give the same bytes. Seeds 5 to 9 and the fixtures: the -b file.
//
// Runs now: the scan on the reference's own rows cannot run in C++ (the rows are the engine's), so every case needs
// generator 0.59.0 but the last, which checks the golden's floor lines.

#include <cstdint>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_09_property_common.hpp"

using namespace p609prop;

TEST_SUITE("derive") {

TEST_CASE("P6-09 25, 26 SS1, SS11: shipped seeds 0 to 4 at 512 meet the invariants, the readers and the floor") {
    P609_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const std::string name = "structures-small-" + std::to_string(seed) + "-512";
        check_world(p609api::generated(seed, 512, p609api::structures_content("structures-small"), name), shipped_tuning(), name, true);
    }
}

TEST_CASE("P6-09 25 invariant 5: no item lies in or behind a collapsed room, in ruined structures most of all") {
    P609_REQUIRE_INTEGRATED();
    using namespace col;
    I64 ruined_items = 0;
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const std::string name = "structures-small-" + std::to_string(seed) + "-512";
        const World w = load_world(p609api::generated(seed, 512, p609api::structures_content("structures-small"), name));
        std::map<std::pair<I64, I64>, const IRow*> room;
        std::map<I64, I64> decay;
        for (const IRow& r : w.rooms) room[{r[0], r[R_SEQ]}] = &r;
        for (const IRow& s : w.st) decay[s[S_ID]] = s[S_DECAY];
        for (const IRow& it : w.items) {
            const auto r = room.find({it[0], it[2]});
            REQUIRE(r != room.end());
            CHECK((*r->second)[R_STATE] != 2);
            ruined_items += decay[it[0]] >= 2 ? 1 : 0;
        }
        // every link at a collapsed room is collapsed, and with decay below 2 every room is intact (12.3)
        for (const IRow& l : w.links) {
            for (const I64 e : {l[L_A], l[L_B]}) {
                const auto r = room.find({l[0], e});
                if (e != 0 && r != room.end() && (*r->second)[R_STATE] == 2) CHECK(l[L_STATE] == 3);
            }
        }
        for (const IRow& r : w.rooms) {
            if (decay[r[0]] < 2 || r[R_PART] > 0) CHECK(r[R_STATE] == 0);
        }
    }
    CHECK(ruined_items > 0);   // the invariant was exercised
}

TEST_CASE("P6-09 25 invariant 11: two runs and threads 1 and 4 give the same bytes") {
    P609_REQUIRE_INTEGRATED();
    const std::string a = p609api::generated(2, 512, p609api::shipped(), "shipped-2-512");
    same_bytes(a, p609api::generated(2, 512, p609api::shipped(), "shipped-2-512-threads4", 4));
    same_bytes(a, p609api::generated(2, 512, p609api::shipped(), "shipped-2-512-again"));
}

TEST_CASE("P6-09 26 SS11: the golden's floor lines; the reference's poorest world still has its great dungeon") {
    // runs now: the lines are the reference's measurement on 0.58.0 worlds (the stage reads earlier tables only)
    std::size_t n = 0;
    for (const std::string& l : golden_with("case ")) {
        const auto w = words(l);
        if (w.size() != 15U || w[2] != "floor") continue;
        ++n;
        CAPTURE(l);
        std::map<std::string, I64> f;
        for (std::size_t i = 3; i + 1 < w.size(); i += 2) f[w[i]] = std::stoll(w[i + 1]);
        const bool deep = w[1].find("structures-deep") == 0;   // floor_great 0: no great dungeon
        CHECK(f.at("great_rooms") >= (deep ? 0 : 12));
        CHECK(f.at("structures") >= 10);
        CHECK(f.at("types") >= 5);
        CHECK(f.at("families") >= 3);
        CHECK(f.at("levels") >= 3);
        CHECK(f.at("vault_items") >= 1);
    }
    CHECK(n == 9U);
}

}  // TEST_SUITE
