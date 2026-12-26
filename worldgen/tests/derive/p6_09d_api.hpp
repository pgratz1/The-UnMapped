#pragma once

// P6-09d richer holds (docs/specs/p6-09d-richer-holds.md r3): what the test files share. The stage adds no public
// function the tests need, so the seams are those of P6-09 (p6_09_api.hpp, bound in p6_09_api_impl.hpp): the fixtures by
// name (the P6-09d ones lie under worldgen/tests/data/holds/), the hand-grid seam `engine_grid`, both readers and the
// world report. A case that needs generator 0.60.0 starts with P609D_REQUIRE_INTEGRATED().
//
// Written without a compiler at hand (tests notes, section "P6-09d").

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_09_api.hpp"
#include "p6_09d_checks.hpp"
#include "p6_09d_r3_checks.hpp"
#include "p6_09d_r4_checks.hpp"

namespace p609dapi {

using namespace p609d_f;

#define P609D_REQUIRE_INTEGRATED() P609_REQUIRE_INTEGRATED()

struct Case {
    std::string name;      // the golden's case name
    std::string fixture;   // "" = the shipped data
    std::uint64_t seed = 0;
    std::int64_t size = 512;
};
// The golden's world cases (the reference's HOLDS_WORLD_CASES). At r3 the shipped cases run the r3 rules (the shipped
// switches), and the r2 rows of the same worlds are the cases `holds-r2-*` (cases_r2_512, cases_r2_1024: the fixture
// holds-r2, a 50-line file with hold_wear 1, so the thirteen r3 fields are absent).
inline std::vector<Case> cases_512() {
    std::vector<Case> out;
    for (std::uint64_t s = 0; s < 5; ++s) out.push_back({"shipped-" + std::to_string(s) + "-512", "", s, 512});
    out.push_back({"holds-off-0-512", "holds-off", 0, 512});
    out.push_back({"holds-off-1-512", "holds-off", 1, 512});
    out.push_back({"holds-nowear-0-512", "holds-nowear", 0, 512});
    out.push_back({"holds-tight-0-512", "holds-tight", 0, 512});
    out.push_back({"holds-tight-1-512", "holds-tight", 1, 512});
    return out;
}
inline std::vector<Case> cases_1024() {
    std::vector<Case> out;
    for (std::uint64_t s = 0; s < 3; ++s) out.push_back({"shipped-" + std::to_string(s) + "-1024", "", s, 1024});
    return out;
}
inline std::vector<Case> cases_r2_512() {
    std::vector<Case> out;
    for (std::uint64_t s = 0; s < 5; ++s) out.push_back({"holds-r2-" + std::to_string(s) + "-512", "holds-r2", s, 512});
    return out;
}
inline std::vector<Case> cases_r2_1024() {
    std::vector<Case> out;
    for (std::uint64_t s = 0; s < 3; ++s) out.push_back({"holds-r2-" + std::to_string(s) + "-1024", "holds-r2", s, 1024});
    return out;
}
// (r4) The r3 rows of the shipped worlds: the fixture holds-r3, r3's shipped file of 63 lines (hold_join_chain and
// hold_den_deep_min absent, hold_row_deep_max 6). Their table lines are the r3 golden's lines of `shipped-*`.
inline std::vector<Case> cases_r3_512() {
    std::vector<Case> out;
    for (std::uint64_t s = 0; s < 5; ++s) out.push_back({"holds-r3-" + std::to_string(s) + "-512", "holds-r3", s, 512});
    return out;
}
inline std::vector<Case> cases_r3_1024() {
    std::vector<Case> out;
    for (std::uint64_t s = 0; s < 3; ++s) out.push_back({"holds-r3-" + std::to_string(s) + "-1024", "holds-r3", s, 1024});
    return out;
}
// Every world case of the golden: 13 of r2's names, the eight `holds-r2-*` and (r4) the eight `holds-r3-*`.
inline std::vector<Case> all_world_cases() {
    std::vector<Case> all = cases_512();
    for (const auto& more : {cases_1024(), cases_r2_512(), cases_r2_1024(), cases_r3_512(), cases_r3_1024()}) all.insert(all.end(), more.begin(), more.end());
    return all;
}
// The words that start a case's kept report lines at r3: nine hold lines after child_mines (spec 15 r3).
inline const std::vector<std::string>& hold_line_heads() {
    static const std::vector<std::string> h = {"hold_rooms = ", "hold_levels = ", "hold_fit = ", "hold_rooms_p50 = ", "hold_wear = ",
                                               "hold_shape = ", "hold_joins = ", "hold_breaks = ", "hold_items = "};
    return h;
}
// The meta lines the golden keeps for a case: the 21 echoed fields, the eight hold counters and rooms_dropped.
inline std::vector<std::string> kept_meta_keys() {
    std::vector<std::string> k;
    for (std::size_t i = FIELDS_059; i < fields().size(); ++i) k.push_back("structures." + fields()[i].name);
    for (std::size_t i = COUNTERS_059; i < counters().size(); ++i) k.push_back("structures." + counters()[i]);
    k.emplace_back("structures.rooms_dropped");
    return k;
}
// The tuning of a case: the fixture's file with the absent values filled in, or the shipped tuning.
inline Map case_tuning(const Case& c) { return c.fixture.empty() ? shipped_tuning() : fixture_tuning(c.fixture); }
// The world of a case. A shipped world at 512 carries the tag of the P6-09 tests (shipped = structures-small, 27.4).
inline std::string world_of(const Case& c) {
    if (c.fixture.empty()) {
        const std::string tag = (c.size == 512 ? "structures-small-" : "shipped-") + std::to_string(c.seed) + "-" + std::to_string(c.size);
        return p609api::generated(c.seed, c.size, c.size == 512 ? p609api::structures_content("structures-small") : p609api::shipped(), tag);
    }
    return p609api::generated(c.seed, c.size, p609api::structures_content(c.fixture), c.name);
}

// The report lines the golden keeps for a case (`case <name> report ...`), from a world report's [structures] block.
inline std::vector<std::string> kept_report_lines(const std::vector<std::string>& block) {
    std::vector<std::string> out;
    for (const std::string& l : block) {
        for (const char* p : {"holds = ", "child_mines = ", "hold_", "rooms = ", "room_states = ", "rooms_dropped = "}) {
            if (l.rfind(p, 0) == 0) {
                out.push_back(l);
                break;
            }
        }
    }
    return out;
}

// One world against everything the rows show: the invariants of P6-09 25 and P6-09d 17 (2 to 7 and, r3, 10 and 12 to
// 16) by the scans, both readers (ST0 to ST13 in load, ST14 in verify: invariants 9 and 11), and the nine report lines
// from the rows.
inline void check_hold_world(const std::string& path, const Map& t, const std::string& name) {
    CAPTURE(name);
    CAPTURE(path);
    const HoldWorld h = load_hold_world(path);
    REQUIRE(h.w.ran());
    const auto old = invariants(h.w, t);
    CHECK_MESSAGE(old.empty(), (old.empty() ? std::string() : old[0] + " (" + d(static_cast<I64>(old.size())) + " problems)"));
    const auto bad = hold_invariants(h, t);
    CHECK_MESSAGE(bad.empty(), (bad.empty() ? std::string() : bad[0] + " (" + d(static_cast<I64>(bad.size())) + " problems)"));
    const HoldKeep keep = load_hold_keep(path);
    const auto bad3 = hold_invariants_r3(h, t, &keep);
    CHECK_MESSAGE(bad3.empty(), (bad3.empty() ? std::string() : bad3[0] + " (" + d(static_cast<I64>(bad3.size())) + " problems)"));
    const auto bad4 = hold_invariants_r4(h, t);   // (r4) invariants 10 as amended, 17 and the join part of 18, by the rows
    CHECK_MESSAGE(bad4.empty(), (bad4.empty() ? std::string() : bad4[0] + " (" + d(static_cast<I64>(bad4.size())) + " problems)"));
    CHECK(p609api::index_problem(path).empty());
    CHECK(p609api::verify_problem(path).empty());
    // the echoed fields and the counters' plain bounds
    for (std::size_t i = FIELDS_059; i < fields().size(); ++i) CHECK_MESSAGE(h.w.meta_int("structures." + fields()[i].name) == t.at(fields()[i].name), fields()[i].name);
    I64 holds = 0;
    for (const IRow& s : h.w.st) holds += s[col::S_TYPE] == 13 ? 1 : 0;
    for (std::size_t i = COUNTERS_059; i < counters().size(); ++i) CHECK_MESSAGE(h.w.meta_int("structures." + counters()[i]) >= 0, counters()[i]);
    CHECK(h.w.meta_int("structures.hold_floored") <= 1);                                         // 7.1: one floor hold
    // a bare level is an added level: at most two a hold at r2, at most S - 1 with cellar levels (5 r3: the sink bound)
    const I64 sink = t.at("hold_sink_levels") > 0 ? t.at("hold_sink_levels") : t.at("quarter_levels_max");
    CHECK(h.w.meta_int("structures.hold_bare") <= std::max<I64>(2, sink - 1) * holds);
    if (t.at("hold_rich") == 0) {
        for (std::size_t i = COUNTERS_059; i < counters().size(); ++i) CHECK_MESSAGE(h.w.meta_int("structures." + counters()[i]) == 0, counters()[i]);
    }
    if (t.at("hold_floor") == 0) CHECK(h.w.meta_int("structures.hold_floored") == 0);
    // (r3) 12: a counter of a rule that is switched off is 0
    if (t.at("hold_cellars") == 0) {
        CHECK(h.w.meta_int("structures.hold_joined") == 0);
        CHECK(h.w.meta_int("structures.hold_cellar_levels") == 0);
    }
    if (t.at("hold_wear") < 2) CHECK(h.w.meta_int("structures.hold_wear_floor") == 0);
    if (t.at("hold_items") == 0) CHECK(h.w.meta_int("structures.hold_strongrooms") == 0);
    CHECK(h.w.meta_int("structures.hold_strongrooms") <= holds);
    CHECK(h.w.meta_int("structures.hold_wear_floor") <= holds);
    CHECK(h.w.meta_int("structures.hold_joined") <= h.w.meta_int("structures.hold_sunk"));   // a join is a sunk head's
    // 15 (r3): the nine lines after child_mines, equal to the count from the rows
    const auto block = structures_block(p609api::world_report(path));
    std::size_t at = 0;
    while (at < block.size() && block[at].rfind("child_mines = ", 0) != 0) ++at;
    const auto want = hold_report_lines_r3(h);
    REQUIRE(want.size() == hold_line_heads().size());
    REQUIRE(at + want.size() < block.size());
    for (std::size_t i = 0; i < want.size(); ++i) CHECK(block[at + 1 + i] == want[i]);
}

}  // namespace p609dapi
