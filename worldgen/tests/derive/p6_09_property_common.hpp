#pragma once

// P6-09 site plans: what the two property files and the slow suite share (27.1 `-property-a`, `-b`, `-slow-structures`):
// one world checked against the invariants of 25 by the independent scan of p6_09_checks.hpp, against the readers
// (ST0 to ST13 in load, ST14 in verify: invariant 11) and against the floor SS11 of 26.

#include <algorithm>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "../db_test_support.hpp"
#include "p6_09_api.hpp"

namespace p609prop {

using namespace p609_f;

// The floor for the poorest world (26 SS11). The great dungeon is its guaranteed part (9.5: with `floor_great` 1 a world
// that has a dungeon row of type 7, 8, 9, 3, 4 or 11 has one); the other parts are measured, so a miss of them is a WARN
// that names the world, not a failure (spec 26, closing section).
// Ruling R2-1: the great dungeon stores at least `great_min` rooms that are not collapsed, or no candidate does when it
// is built with great = 1. The second half cannot be read from the stored rows (a candidate that was not chosen is
// stored as an ordinary structure), so a great dungeon below `great_min` is a WARN that names the world here; what
// proves it is the reader's recomputation of the choice (ST14, `verify_problem`, which check_world requires empty) and,
// for the golden's cases, the reference's `greatrule` line (check_great_rule below).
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
    // R4-2 (ST3): great = 1 on at most great_count rows, and on the row structures.great names
    CHECK(great <= t.at("great_count"));
    const I64 first = w.meta_int("structures.great");
    const std::vector<I64> ids = great_ids(w);
    CHECK((first != 0) == !ids.empty());
    if (first != 0) CHECK(std::find(ids.begin(), ids.end(), first) != ids.end());
    if (t.at("floor_great") == 1) {
        CHECK((great >= 1) == candidate);
        if (great >= 1 && t.at("great_min") > 0) {
            // a further great dungeon is always fit (R4-2: no fallback); only the first may be below great_min
            for (const I64 id : ids) {
                if (id != first) CHECK_MESSAGE(uncollapsed_of(w, id) >= t.at("great_min"), name << ": the further great dungeon x" << id << " is unfit");
            }
            if (great > 1) CHECK(uncollapsed_of(w, first) >= t.at("great_min"));   // a first one chosen by the fallback has no further ones
            const I64 kept = great_uncollapsed(w);
            WARN_MESSAGE(kept >= t.at("great_min"), name << ": the great dungeon stores " << kept << " rooms that are not collapsed, below great_min "
                                                         << t.at("great_min") << " (allowed only when no candidate is fit: R2-1)");
        }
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

// R2-1 on a world the golden holds: the stored great dungeon is the reference's choice and stores the rooms the
// reference counted; it is fit, or every candidate was tried and none stores more (the earlier on a tie).
inline void check_great_rule(const World& w, const Map& t, const std::string& name) {
    CAPTURE(name);
    bool found = false;
    for (const GreatRule& g : great_rules()) {
        if (g.kind != "case" || g.name != name) continue;
        found = true;
        CHECK(w.meta_int("structures.great") == g.chosen);
        CHECK(great_uncollapsed(w) == g.stored);
        // R3-1: a worthy candidate beats every unworthy one
        if (g.chosen != 0 && !g.worthy.empty()) CHECK(std::find(g.worthy.begin(), g.worthy.end(), g.chosen) != g.worthy.end());
        // R4-2: the stored great dungeons are the reference's set, and each further one stores what its trial stored
        std::vector<I64> all = g.all();
        CHECK(static_cast<I64>(all.size()) <= t.at("great_count"));
        for (const I64 id : g.also) {
            CHECK(std::find(g.worthy.begin(), g.worthy.end(), id) != g.worthy.end());
            if (g.tried_rooms(id) >= 0) CHECK(uncollapsed_of(w, id) == g.tried_rooms(id));
        }
        std::sort(all.begin(), all.end());
        CHECK(great_ids(w) == all);
        if (g.chosen == 0 || t.at("great_min") == 0) continue;
        if (g.stored >= t.at("great_min")) continue;
        CHECK(g.tried.size() == g.pass().size());   // R3-1: every candidate of the pass (the worthy ones, else all) was tried
        for (const std::pair<I64, I64>& tr : g.tried) CHECK_MESSAGE(tr.second <= g.stored, "candidate x" << tr.first << " stores more rooms than the great dungeon");
    }
    CHECK(found);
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
        check_great_rule(w, t, name);
    }
}
inline void same_bytes(const std::string& a, const std::string& b) { CHECK(dbtest::file_sha256(a) == dbtest::file_sha256(b)); }

}  // namespace p609prop
