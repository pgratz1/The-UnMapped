#pragma once

// P6-09 site plans: what the two property files and the slow suite share (27.1 `-property-a`, `-b`, `-slow-structures`):
// one world checked against the invariants of 25 by the independent scan of p6_09_checks.hpp, against the readers
// (ST0 to ST13 in load, ST14 in verify: invariant 11) and against the floor SS11 of 26.

#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "../db_test_support.hpp"
#include "p6_09_api.hpp"

namespace p609prop {

using namespace p609_f;

// The floor for the poorest world (26 SS11). The great dungeon is its guaranteed part (9.5: with `floor_great` 1 a world
// that has a dungeon row of type 7, 8, 9, 3, 4 or 11 has one, of at least 12 rooms); the other parts are measured, so a
// miss of them is a WARN that names the world, not a failure (spec 26, closing section).
inline void check_floor(const World& w, const Map& t, const std::string& name) {
    using namespace col;
    const Floor f = floor_of(w);
    CAPTURE(name);
    INFO("floor: ", f.text());
    I64 great = 0;
    bool candidate = false;
    for (const IRow& s : w.st) {
        great += s[S_GREAT];
        const I64 ty = s[S_TYPE];
        candidate = candidate || (s[S_OWNER_TYPE] == 9 && w.dungeon.count(s[S_OWNER]) && (ty == 7 || ty == 8 || ty == 9 || ty == 3 || ty == 4 || ty == 11));
    }
    CHECK(great <= 1);
    if (t.at("floor_great") == 1) {
        CHECK(great == (candidate ? 1 : 0));
        if (great == 1) CHECK(f.great_rooms >= 12);
        CHECK(candidate);   // P6-04 and P6-07b leave every default world a dungeon that qualifies
    } else {
        CHECK(great == 0);
    }
    CHECK(f.structures >= 1);
    WARN_MESSAGE(f.structures >= 10, name << ": fewer than 10 structures with rooms");
    WARN_MESSAGE(f.types >= 5, name << ": fewer than 5 types");
    WARN_MESSAGE(f.families >= 3, name << ": fewer than 3 of the families 1 to 4");
    WARN_MESSAGE(f.levels >= 3, name << ": no structure of 3 or more levels");
    WARN_MESSAGE(f.vault_items >= 1, name << ": no prize or book in a vault");
}

// Invariants 1 and 3 to 11 on one world; `name` the golden case when the golden holds its floor line.
inline void check_world(const std::string& path, const Map& t, const std::string& name, bool in_golden) {
    CAPTURE(path);
    const World w = load_world(path);
    REQUIRE(w.ran());
    const auto bad = invariants(w, t);
    CHECK_MESSAGE(bad.empty(), (bad.empty() ? std::string() : bad[0] + " (" + d(static_cast<I64>(bad.size())) + " problems)"));
    CHECK(p609api::index_problem(path).empty());    // ST0 to ST13
    CHECK(p609api::verify_problem(path).empty());   // ST14: every row equals the recomputation (invariant 11)
    // the way to every item stays passable (invariant 5, ST11), stated on its own: no item in a collapsed room, and
    // every item's room reached from the entrance over rooms and links that are not collapsed
    for (const std::string& p : bad) CHECK_MESSAGE(p.rfind("5: ", 0) != 0, p);
    // 7 ground: counters within the structure count
    for (const char* c : {"entry_unplaced", "threshold_wet", "ground_relaxed", "burrow_unplaced", "unplanned"}) {
        CHECK(w.meta_int(std::string("structures.") + c) >= 0);
        CHECK(w.meta_int(std::string("structures.") + c) <= static_cast<I64>(w.st.size() + w.links.size()));
    }
    // 17.2 ranges the scan does not need
    for (const IRow& r : w.rooms) {
        for (const std::size_t k : {col::R_U0, col::R_V0, col::R_U1, col::R_V1}) CHECK((r[k] >= -COORD_MAX && r[k] <= COORD_MAX));
    }
    check_floor(w, t, name);
    if (in_golden) {
        const auto g = case_lines(name, "floor");
        REQUIRE(g.size() == 1U);
        CHECK(floor_of(w).text() == g[0]);
    }
}
inline void same_bytes(const std::string& a, const std::string& b) { CHECK(dbtest::file_sha256(a) == dbtest::file_sha256(b)); }

}  // namespace p609prop
