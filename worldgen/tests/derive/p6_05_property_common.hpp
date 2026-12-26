#pragma once

// P6-05 property tests' shared steps (docs/specs/p6-05-land-marks.md r1, 17, 20.2 item 8). Each world is generated once
// per process (p605api::generated caches it).
//
// Before integration the port runs on the current engine's worlds (0.46.0, whose rows are the stage's exact input) and
// invariants 1 to 4 and 7 are checked on its own rows; after integration the stored rows must equal the port's
// (invariant 4), the reader must accept them, the meta keys must echo the tuning (9.3), every table of 0.46.0 but `meta`
// must equal the --until sites run's (invariant 5), and a run with four threads must give the same bytes (invariant 6).

#include <array>
#include <cstdlib>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_05_api.hpp"
#include "worldgen/inspect/hashes.hpp"

namespace p605prop {

using namespace p605_f;

// `hash --detail` lines of a world without `file`, `schema`, `table meta` `table land_mark` and (P6-06) `table spellbook`.
inline std::vector<std::string> identity_lines(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto det = worldgen::inspect::detail_hashes(opened.value());
    REQUIRE(det.ok());
    std::istringstream in(worldgen::inspect::format_detail(worldgen::Sha256Digest{}, det.value()));
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) {
        // P6-09b (0.62.0): the stage matter runs last, so the eight matter tables are left out with the other later stages' tables
        if (l.rfind("file ", 0) == 0 || l.rfind("schema ", 0) == 0 || l.rfind("table meta ", 0) == 0 || l.rfind("table layer ", 0) == 0 || l.rfind("table rock_district ", 0) == 0 || l.rfind("table plan_kit ", 0) == 0 || l.rfind("table plan_part ", 0) == 0 || l.rfind("table land_mood ", 0) == 0 || l.rfind("table creature_kind ", 0) == 0 || l.rfind("table creature_rule ", 0) == 0 || (l.rfind("table creature_place ", 0) == 0 || (l.rfind("table sky_", 0) == 0 || l.rfind("table structure", 0) == 0)) || l.rfind("table site_plan ", 0) == 0 || (l.rfind("layer rock_district ", 0) == 0 || l.rfind("table matter", 0) == 0) || l.rfind("table land_mark ", 0) == 0 ||
            l.rfind("table spellbook ", 0) == 0 || l.rfind("table chronicle ", 0) == 0 || l.rfind("table quest_", 0) == 0) continue;   // P6-06: the stage spellbooks after marks
        out.push_back(l);
    }
    return out;
}

// The derived sites of kinds 11 to 14 of a world (for 15.1's groups), as the port's rows.
inline std::vector<GRow> derived_sites(const std::string& path) {
    namespace dt = p603_f::detail;
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    std::vector<GRow> out;
    if (!dt::has_table(opened.value(), "derived_site")) return out;
    for (const auto& c : dt::rows(opened.value(), "derived_site")) {
        if (dt::I(c, 1) >= 11 && dt::I(c, 1) <= 14) out.push_back(GRow{dt::I(c, 0), dt::I(c, 1), dt::I(c, 3), dt::I(c, 4), dt::I(c, 7), {}});
    }
    return out;
}

struct Stats {
    I64 worlds = 0, rows = 0, region_marks = 0, groups = 0, grouped = 0;
    std::array<I64, 9> kinds{};
    std::array<I64, 16> sources{};
    std::array<I64, 9> worlds_with{};
};

// One world: the port's computation and the invariants of 17 (1 to 4 and 7 on the port's rows; 4 to 6 after integration).
inline void check_world(const std::string& name, const std::string& path, const Tuning& t, Stats& st, const std::string& sites_path = "",
                        const std::string& threads_path = "") {
    CAPTURE(name);
    World w = load_world(path);
    if (!w.has_stage("marks")) w.stages.push_back("marks");
    const Derived dd = derive(w, t);
    REQUIRE_MESSAGE(dd.fatal.empty(), dd.fatal);
    for (const std::string& b : invariants(w, t, dd.rows)) FAIL_CHECK(b);
    // invariant 7 on the world's derived sites at E (the CLI's form)
    const std::vector<GRow> ds = derived_sites(path);
    std::set<I64> seen;
    for (const Group& g : site_groups(ds, w.E)) {
        CHECK(static_cast<I64>(g.members.size()) >= SITE_GROUP_MIN);
        const GRow* s = nullptr;
        for (const GRow& r : ds) s = r.id == g.seed ? &r : s;
        REQUIRE(s != nullptr);
        for (const I64 m : g.members) {
            CHECK(seen.insert(m).second);
            for (const GRow& r : ds) {
                if (r.id == m) CHECK(std::max(std::abs(r.x - s->x), std::abs(r.y - s->y)) <= SITE_GROUP_RADIUS);
            }
        }
        ++st.groups;
        st.grouped += static_cast<I64>(g.members.size());
    }
    ++st.worlds;
    st.rows += static_cast<I64>(dd.rows.size());
    std::array<bool, 9> any{};
    for (std::size_t i = 0; i < dd.rows.size(); ++i) {
        ++st.kinds[sz(dd.rows[i][1])];
        ++st.sources[sz(dd.intents[i].source)];
        st.region_marks += dd.rows[i][5] == 0 ? 1 : 0;
        any[sz(dd.rows[i][1])] = true;
    }
    for (std::size_t k = 1; k < 9; ++k) st.worlds_with[k] += any[k] ? 1 : 0;
    if (!p605api::live()) return;
    // after integration: the stored rows are the port's (invariant 4), the reader accepts them, the meta keys
    REQUIRE(w.stored.has_value());
    CHECK(*w.stored == dd.rows);
    CHECK(tuning_from_meta(w) == t);
    CHECK(land_mark_tables_problem(w, *w.stored, t).empty());
    CHECK(p605api::index_problem(path).empty());
    // the library's groups are the port's
    const auto eg = p605api::engine_site_groups(ds, w.N, w.E, true, true);
    const auto pg = site_groups(ds, w.E);
    REQUIRE(eg.size() == pg.size());
    for (std::size_t i = 0; i < eg.size(); ++i) CHECK(eg[i].members == pg[i].members);
    // invariant 5: every table of 0.46.0 but meta and every layer as the --until sites run
    if (!sites_path.empty()) CHECK(identity_lines(path) == identity_lines(sites_path));
    // invariant 6: the thread count of earlier stages changes nothing
    if (!threads_path.empty()) {
        auto a = worldgen::db::WorldReader::open(path);
        auto b = worldgen::db::WorldReader::open(threads_path);
        REQUIRE(a.ok());
        REQUIRE(b.ok());
        auto da = worldgen::inspect::detail_hashes(a.value());
        auto db_ = worldgen::inspect::detail_hashes(b.value());
        REQUIRE(da.ok());
        REQUIRE(db_.ok());
        CHECK(worldgen::inspect::format_detail(worldgen::Sha256Digest{}, da.value()) == worldgen::inspect::format_detail(worldgen::Sha256Digest{}, db_.value()));
    }
}

inline void report(const std::string& set, const Stats& s) {
    std::string kinds, with, src;
    for (std::size_t k = 1; k < 9; ++k) {
        kinds += (k > 1 ? "/" : "") + d(s.kinds[k]);
        with += (k > 1 ? "/" : "") + d(s.worlds_with[k]);
    }
    for (std::size_t k = 1; k < 16; ++k) src += (k > 1 ? "/" : "") + d(s.sources[k]);
    MESSAGE(set << ": " << s.worlds << " worlds, marks " << s.rows << " by kind " << kinds << " (worlds with each kind " << with << "), by source " << src
                << ", region marks " << s.region_marks << ", site groups at E " << s.groups << " holding " << s.grouped << " sites");
}

}  // namespace p605prop
