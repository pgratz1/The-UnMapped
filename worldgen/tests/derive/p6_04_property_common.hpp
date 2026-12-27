#pragma once

// P6-04 property tests' shared steps (docs/specs/p6-04-sites-dungeon-records.md r3, 20, 23.2 item 11). Each world is
// generated once per process (p604api::generated caches it).
//
// Before integration the port runs on the current engine's worlds (whose history is the stage's input) and the
// invariants of 20 that concern the computation itself (1 to 7 and, r3, 10 to 13) are checked on its own rows; after integration the
// stored rows must equal the port's (invariant 5, the placement replay), the reader must accept them, every table of
// 0.45.0 but `meta` must equal the --until routes run's (invariant 8), and a run with four threads must give the same
// bytes (invariant 9).
//
// Lead rulings (docs/reviews/p6-04-integration-notes.md): L-S2 (a figure buried with an artifact that no 116 names gets
// a resting place, so `resting_artifacts` has equal parts: a hard check) and L-S3 (invariant 2's "cell in its region"
// applies to derived sites only; a history site outside its region row is reported with MESSAGE).

#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_04_api.hpp"
#include "worldgen/inspect/hashes.hpp"

namespace p604prop {

using namespace p604_f;

// `hash --detail` lines of a world without `file`, `schema`, `table meta` and the four tables of 12.1.
inline std::vector<std::string> identity_lines(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto det = worldgen::inspect::detail_hashes(opened.value());
    REQUIRE(det.ok());
    std::istringstream in(worldgen::inspect::format_detail(worldgen::Sha256Digest{}, det.value()));
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) {
        if (l.rfind("file ", 0) == 0 || l.rfind("schema ", 0) == 0 || l.rfind("table meta ", 0) == 0 || l.rfind("table layer ", 0) == 0 || l.rfind("table rock_district ", 0) == 0 || l.rfind("layer rock_district ", 0) == 0) continue;
        bool fresh = false;
        for (const char* t : {"derived_site", "site_layout", "dungeon", "dungeon_prize", "event_site", "land_mark", "spellbook", "quest_template", "quest_template_param", "chronicle", "quest_hook", "quest_hook_param", "plan_kit", "plan_part", "site_plan", "land_mood", "creature_kind", "creature_rule", "creature_place", "sky_day", "sky_tide", "sky_constellation", "sky_star", "sky_line", "structure_kit", "structure_style", "structure_digger", "structure", "structure_site", "structure_level", "structure_room", "structure_link", "structure_item", "matter", "matter_actor", "matter_dungeon", "matter_event", "matter_hook", "matter_key", "matter_kind", "matter_place", "matter_side", "matter_ending", "matter_link", "matter_rumour"}) fresh = fresh || l.rfind("table " + std::string(t) + " ", 0) == 0;
        if (!fresh) out.push_back(l);
    }
    return out;
}

struct Stats {
    I64 worlds = 0, rows = 0, fallbacks = 0, dungeons = 0, links = 0, content = 0, restless = 0, grounds = 0;
    std::array<I64, 6> kinds{};    // 11..15 at 1..5
    std::array<I64, 6> origins{};  // 1..5
    std::array<I64, 4> levels{};   // 0..3
};

// One world: the port's computation and the invariants of 20 (1 to 7 on the port's rows; 5, 6, 8, 9 after integration).
inline void check_world(const std::string& name, const std::string& path, const Tuning& t, Stats& st, const std::string& routes_path = "",
                        const std::string& threads_path = "") {
    CAPTURE(name);
    World w = load_world(path);
    if (!w.has_stage("sites")) w.stages.push_back("sites");
    const Derived dd = derive(w, t);
    REQUIRE_MESSAGE(dd.fatal.empty(), dd.fatal);
    const InvariantReport rep = invariants(w, t, dd);
    for (const auto& b : rep.bad) FAIL_CHECK(b);
    for (const auto& n : rep.notes) MESSAGE("note: " << n);
    // invariant 2, second half, for history sites: reported only (L-S3)
    for (const auto& [id, s] : w.sites) {
        if (w.region[sz(w.cell(s.x, s.y))] != s.region) MESSAGE("L-S3: history site s" << id << " lies outside its region row " << s.region);
        if (s.origin_event != 0 && w.events.count(s.origin_event) == 0U) FAIL_CHECK("history site s" << id << " names a missing origin event");
    }
    // invariant 6 and 7 on the port's own rows
    CHECK(site_tables_problem(w, stored_of(dd), t).empty());
    ++st.worlds;
    st.rows += static_cast<I64>(dd.rows.size());
    st.fallbacks += dd.fallbacks;
    st.dungeons += static_cast<I64>(dd.dungeons.size());
    st.links += static_cast<I64>(dd.links.size());
    for (const DRow& r : dd.rows) ++st.kinds[sz(r[1] - 10)];
    for (const GRow& g : dd.dungeons) {
        ++st.origins[sz(g[1])];
        st.restless += g[2] == 5 ? 1 : 0;
        st.content += g[2] != 0 || g[4] != 0 ? 1 : 0;
    }
    for (const std::string& l : content_lines(w, dd)) st.grounds += l.rfind("ground ", 0) == 0 ? 1 : 0;
    for (const auto& [id, lv] : dd.level) {
        if (lv) ++st.levels[sz(*lv)];
    }
    if (!p604api::INTEGRATED || !p604api::engine_is_046()) return;
    // after integration: the stored rows are the port's (invariants 5 and 6), the reader accepts them, the meta keys
    REQUIRE(w.stored.has_value());
    if (p604api::engine_has_prizes()) {   // P6-04a integration (L-P6): the rows of invariant 2; dungeons are P6-04a's
        const Stored s = p604_rows(*w.stored);
        CHECK(s.derived == dd.rows);
        CHECK(s.layout == dd.layout);
        CHECK(s.links == dd.links);
    } else {
        CHECK(w.stored->derived == dd.rows);
        CHECK(w.stored->layout == dd.layout);
        CHECK(w.stored->dungeon == dd.dungeons);
        CHECK(w.stored->links == dd.links);
    }
    CHECK(w.meta.at(META_BARROW) == d(t.at("barrow_min_dead")));
    CHECK(w.meta.at(META_FALLBACKS) == d(dd.fallbacks));
    CHECK(p604api::index_problem(path).empty());
    // invariant 8: every table of 0.45.0 but meta (site and road included) and every layer as the --until routes run
    if (!routes_path.empty()) CHECK(identity_lines(path) == identity_lines(routes_path));
    // invariant 9: the thread count of earlier stages changes nothing
    if (!threads_path.empty()) {
        auto a = worldgen::db::WorldReader::open(path);
        auto b = worldgen::db::WorldReader::open(threads_path);
        REQUIRE(a.ok());
        REQUIRE(b.ok());
        auto da = worldgen::inspect::detail_hashes(a.value());
        auto db_ = worldgen::inspect::detail_hashes(b.value());
        REQUIRE(da.ok());
        REQUIRE(db_.ok());
        CHECK(worldgen::inspect::format_detail(worldgen::Sha256Digest{}, da.value()) ==
              worldgen::inspect::format_detail(worldgen::Sha256Digest{}, db_.value()));
    }
}

inline void report(const std::string& set, const Stats& s) {
    MESSAGE(set << ": " << s.worlds << " worlds, derived rows " << s.rows << " (battlefields " << s.kinds[1] << ", barrows " << s.kinds[2]
                << ", tombs " << s.kinds[3] << ", graves " << s.kinds[4] << ", ruins " << s.kinds[5] << "), fallbacks " << s.fallbacks
                << ", levels 0/1/2/3 " << s.levels[0] << "/" << s.levels[1] << "/" << s.levels[2] << "/" << s.levels[3] << ", dungeons " << s.dungeons
                << " (by origin " << s.origins[1] << "/" << s.origins[2] << "/" << s.origins[3] << "/" << s.origins[4] << "/" << s.origins[5]
                << "), links " << s.links << "; r3: with content " << s.content << ", restless dead " << s.restless
                << ", later tombs on a burial ground " << s.grounds);
}

}  // namespace p604prop
