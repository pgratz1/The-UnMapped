#pragma once

// P6-04a property checks (docs/specs/p6-04a-dungeon-prizes.md r1, 17 invariants 1 to 8) shared by the two property
// files. Every check needs generator 0.48.0 (P604A_REQUIRE_INTEGRATED in the callers).

#include <sstream>
#include <string>
#include <vector>

#include "p6_04a_api.hpp"
#include "../db_test_support.hpp"
#include "worldgen/inspect/hashes.hpp"

namespace p604a_prop {

// `hash --detail` lines of a world without `file`, `schema`, `table meta` and the tables of `sites` and later stages.
inline std::vector<std::string> history_and_geography(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto det = worldgen::inspect::detail_hashes(opened.value());
    REQUIRE(det.ok());
    std::istringstream in(worldgen::inspect::format_detail(worldgen::Sha256Digest{}, det.value()));
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) {
        // P6-09b (0.62.0): the stage matter runs last, so the eight matter tables are left out with the other later stages' tables
        if (l.rfind("file ", 0) == 0 || l.rfind("schema ", 0) == 0 || l.rfind("table meta ", 0) == 0 || l.rfind("table layer ", 0) == 0 || l.rfind("table rock_district ", 0) == 0 || l.rfind("table plan_kit ", 0) == 0 || l.rfind("table plan_part ", 0) == 0 || l.rfind("table land_mood ", 0) == 0 || l.rfind("table creature_kind ", 0) == 0 || l.rfind("table creature_rule ", 0) == 0 || (l.rfind("table creature_place ", 0) == 0 || (l.rfind("table sky_", 0) == 0 || l.rfind("table structure", 0) == 0)) || l.rfind("table site_plan ", 0) == 0 || (l.rfind("layer rock_district ", 0) == 0 || l.rfind("table matter", 0) == 0)) continue;
        bool later = false;
        for (const char* t : {"derived_site", "site_layout", "dungeon", "dungeon_prize", "event_site", "land_mark", "spellbook", "quest_template", "quest_template_param", "chronicle", "quest_hook", "quest_hook_param"}) {
            later = later || l.rfind("table " + std::string(t) + " ", 0) == 0;
        }
        if (!later) out.push_back(l);
    }
    return out;
}

// Invariants 1 to 7 on one world: the history and every earlier table equal to the `--until routes` run (1, the
// stage writes no earlier byte), P6-04's rows as P6-04's port replays them (2), and the stored-table invariants (3, 5,
// 6, 7 and the reader's P1, P2, P3, P5, S1, S4, S5); SiteIndex loads it.
inline void check_world(const std::string& path, const std::string& until_routes, const p604_f::Tuning& ts, const p604a_f::Tuning& tp) {
    CAPTURE(path);
    CHECK(history_and_geography(path) == history_and_geography(until_routes));
    const auto p2 = p604a_f::p604_identity_problems(path, ts);
    for (const auto& b : p2) FAIL_CHECK(b);
    const p604a_f::WorldRows w = p604a_f::read_world(path);
    const auto bad = p604a_f::stored_problems(w, tp);
    for (const auto& b : bad) FAIL_CHECK(b);
    CHECK(p604api::index_problem(path).empty());
}

// Invariant 8: two runs identical, and the earlier stages' thread count changes nothing.
inline void check_determinism(const std::string& a, const std::string& b) {
    CHECK(dbtest::read_file(a) == dbtest::read_file(b));
}

}  // namespace p604a_prop
