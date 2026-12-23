#pragma once

// P6-07 property checks (docs/specs/p6-07-quest-hooks.md r2, 15 invariants 1 to 8) shared by the property files. Every
// check needs generator 0.51.0 (P607_REQUIRE_INTEGRATED in the callers).

#include <sstream>
#include <string>
#include <vector>

#include "../db_test_support.hpp"
#include "p6_07_api.hpp"
#include "worldgen/inspect/hashes.hpp"

namespace p607_prop {

// `hash --detail` lines without `file`, `schema`, `table meta` and the five new tables (9.4).
inline std::vector<std::string> earlier_tables(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto det = worldgen::inspect::detail_hashes(opened.value());
    REQUIRE(det.ok());
    std::istringstream in(worldgen::inspect::format_detail(worldgen::Sha256Digest{}, det.value()));
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) {
        if (l.rfind("file ", 0) == 0 || l.rfind("schema ", 0) == 0 || l.rfind("table meta ", 0) == 0 || l.rfind("table layer ", 0) == 0 || l.rfind("table rock_district ", 0) == 0 || l.rfind("table plan_kit ", 0) == 0 || l.rfind("table plan_part ", 0) == 0 || l.rfind("table land_mood ", 0) == 0 || l.rfind("table creature_kind ", 0) == 0 || l.rfind("table creature_rule ", 0) == 0 || (l.rfind("table creature_place ", 0) == 0 || (l.rfind("table sky_", 0) == 0 || l.rfind("table structure", 0) == 0)) || l.rfind("table site_plan ", 0) == 0 || l.rfind("layer rock_district ", 0) == 0 || p607_f::new_table_line(l)) continue;
        out.push_back(l);
    }
    return out;
}

// Invariant 1 against the --until spellbooks run of the same seed (no earlier byte moves; the blocks [routes] to
// [spellbooks] are that run's), 2 to 7 on the stored rows, both blocks and the reader (C0 to C6, H0 to H9).
inline void check_world(const std::string& path, const std::string& until_spellbooks, const p607_f::Tuning& t) {
    CAPTURE(path);
    CHECK(earlier_tables(path) == earlier_tables(until_spellbooks));
    const std::string a = p607_f::report_of(path), b = p607_f::report_of(until_spellbooks);
    for (const char* blk : {"routes", "derived_sites", "land_marks", "spellbooks"}) CHECK(p607_f::report_block(a, blk) == p607_f::report_block(b, blk));
    const p607_f::WorldRows w = p607_f::read_world(path);
    CHECK(w.has_stage(p607_f::STAGE));
    for (const auto& bad : p607_f::stored_problems(w, t)) FAIL_CHECK(bad);
    CHECK(p607_f::report_block(a, "chronicles") == p607_f::chronicle_block(w));
    CHECK(p607_f::report_block(a, "quest_hooks") == p607_f::hooks_block(w));
    CHECK(p607api::index_problem(path).empty());
}

// Invariant 8: two runs identical, and the earlier stages' thread count changes nothing.
inline void check_determinism(const std::string& a, const std::string& b) { CHECK(dbtest::read_file(a) == dbtest::read_file(b)); }

}  // namespace p607_prop
