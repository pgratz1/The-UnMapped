#pragma once

// P6-06 property checks (docs/specs/p6-06-spellbooks.md r1, 13 invariants 1 to 7) shared by the property and golden
// files. Every check needs generator 0.49.0 (P606_REQUIRE_INTEGRATED in the callers).

#include <sstream>
#include <string>
#include <vector>

#include "../db_test_support.hpp"
#include "p6_06_api.hpp"
#include "worldgen/inspect/hashes.hpp"

namespace p606_prop {

// `hash --detail` lines without `file`, `schema`, `table meta` and `table spellbook`.
inline std::vector<std::string> earlier_tables(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto det = worldgen::inspect::detail_hashes(opened.value());
    REQUIRE(det.ok());
    std::istringstream in(worldgen::inspect::format_detail(worldgen::Sha256Digest{}, det.value()));
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) {
        // P6-09b (0.62.0): the stage matter runs last, so the eight matter tables are left out with the other later stages' tables
        if (l.rfind("file ", 0) == 0 || l.rfind("schema ", 0) == 0 || l.rfind("table meta ", 0) == 0 || l.rfind("table layer ", 0) == 0 || l.rfind("table rock_district ", 0) == 0 || l.rfind("table plan_kit ", 0) == 0 || l.rfind("table plan_part ", 0) == 0 || l.rfind("table land_mood ", 0) == 0 || l.rfind("table creature_kind ", 0) == 0 || l.rfind("table creature_rule ", 0) == 0 || (l.rfind("table creature_place ", 0) == 0 || (l.rfind("table sky_", 0) == 0 || l.rfind("table structure", 0) == 0)) || l.rfind("table site_plan ", 0) == 0 || (l.rfind("layer rock_district ", 0) == 0 || l.rfind("table matter", 0) == 0) || l.rfind("table spellbook ", 0) == 0 || l.rfind("table chronicle ", 0) == 0 || l.rfind("table quest_", 0) == 0) continue;
        out.push_back(l);
    }
    return out;
}

// Invariants 1 (against the --until marks run of the same seed: the stage writes no earlier byte; the report blocks of
// the earlier stages are those of that run), 2 to 6 on the stored rows, and the reader (SP0 to SP8, SP7's recomputation).
inline void check_world(const std::string& path, const std::string& until_marks, const p606_f::Tuning& t) {
    CAPTURE(path);
    CHECK(earlier_tables(path) == earlier_tables(until_marks));
    const std::string a = p606_f::report_of(path), b = p606_f::report_of(until_marks);
    for (const char* blk : {"routes", "derived_sites", "land_marks"}) CHECK(p606_f::report_block(a, blk) == p606_f::report_block(b, blk));
    const p606_f::WorldRows w = p606_f::read_world(path);
    CHECK(w.has_stage(p606_f::STAGE));
    for (const auto& bad : p606_f::stored_problems(w, t)) FAIL_CHECK(bad);
    CHECK(p606_f::report_block(a, "spellbooks") == p606_f::block_of(w));
    CHECK(p606api::index_problem(path).empty());
}

// Invariant 7: two runs identical, and the earlier stages' thread count changes nothing.
inline void check_determinism(const std::string& a, const std::string& b) { CHECK(dbtest::read_file(a) == dbtest::read_file(b)); }

}  // namespace p606_prop
