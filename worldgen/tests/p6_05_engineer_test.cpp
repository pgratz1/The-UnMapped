// The generator engineer's smoke checks of P6-05 (the independent tests are
// the test writer's): the shipped tuning, the radius rule, the group glyph,
// the burial offset, and invariants 1 to 7 of spec 17 on one 512 world
// (seed 0), counted here from the history rows without the stage's code.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "timeline_support.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/derive/marks.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/inspect/hashes.hpp"
#include "worldgen/inspect/land_mark_index.hpp"
#include "worldgen/inspect/markers.hpp"
#include "worldgen/inspect/route_index.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace wdr = worldgen::derive;
namespace wi = worldgen::inspect;
namespace wdb = worldgen::db;

TEST_CASE("p6-05 engineer: the shipped tuning is the spec's") {
    CHECK(wdr::marks_tuning_from(tltest::shipped()) == wdr::MarksTuning{});
}

TEST_CASE("p6-05 engineer: the radius rule and the worked example of 6") {
    CHECK(wdr::mark_radius(1, 50, 12, 1000) == 5);
    CHECK(wdr::mark_radius(1, 50, 12, 9000) == 12);
    CHECK(wdr::mark_radius(1, 50, 12, 0) == 1);
    CHECK(wdr::mark_radius(4, 100, 20, 7000) == 12);
    CHECK(wdr::isqrt_i64(0) == 0);
    CHECK(wdr::isqrt_i64(INT64_MAX) == 3037000499);
}

TEST_CASE("p6-05 engineer: the group glyph and the burial offset") {
    const wi::Glyph g = wi::marker_glyph(wi::GlyphKey{wi::GLYPH_SITE_GROUP, false, false});
    CHECK(g.radius == 4);
    CHECK(wi::burial_clear() >= 5);
    const std::int64_t c = wi::burial_clear();
    CHECK(wi::burial_glyph_offset({10, 10}, {10, 10}) == std::array<std::int64_t, 2>{10 - c, 10 + c});
    CHECK(wi::burial_glyph_offset({10 + c, 10}, {10, 10}) == std::array<std::int64_t, 2>{10 + c, 10});
    CHECK(wi::burial_glyph_offset({11, 10}, {10, 10}) == std::array<std::int64_t, 2>{10 + c, 10});
    CHECK(wi::burial_glyph_offset({8, 9}, {10, 10}) == std::array<std::int64_t, 2>{10 - c, 10 - (c + 1) / 2});
}

TEST_CASE("p6-05 engineer: invariants 1 to 7 on seed 0 at 512") {
    tltest::WorldSpec full = tltest::property_world(0, 512);
    tltest::WorldSpec again = full;
    again.name = "p605-seed-0-512-again";
    tltest::WorldSpec sites_only = full;
    sites_only.name = "p605-seed-0-512-sites";
    sites_only.until = "sites";
    const wdb::WorldReader r = tltest::open_reader(tltest::world(full));
    const worldgen::history::LoadedHistory h = tltest::load(r);
    auto si = wi::SiteIndex::load(r, &h);
    REQUIRE(si.ok());
    auto li = wi::LandMarkIndex::load(r, &h, &si.value());
    REQUIRE_MESSAGE(li.ok(), (li.ok() ? "" : li.error().message));
    const wi::LandMarkIndex& ix = li.value();
    REQUIRE(ix.has_marks());
    REQUIRE(!ix.rows().empty());
    auto layer = wi::read_layer_values(r, "region");
    REQUIRE(layer.ok());
    auto regions = wdb::read_region_rows(r);
    REQUIRE(regions.ok());
    const std::int64_t n = r.map_size();

    const auto& cat = worldgen::history::compiled_event_catalogue();
    const auto kind = [&cat](const char* key) { return cat.find(key)->id; };
    const auto value = [&cat](const worldgen::history::HistoryView::Event& e, const char* key) -> std::int64_t {
        const std::int64_t seq = cat.find_id(e.row.kind)->value_seq(key);
        return seq >= 1 && static_cast<std::size_t>(seq) <= e.values.size() ? e.values[static_cast<std::size_t>(seq - 1)]
                                                                           : 0;
    };
    // Invariant 1: the expected (event, kind) count of each cause.
    std::map<std::pair<std::int64_t, std::int64_t>, int> want;
    for (const auto& e : h.view.events()) {
        const std::int64_t k = e.row.kind;
        if (k == kind("battle") || k == kind("battle_at_pass") || k == kind("allied_battle") || k == kind("battle_led")) {
            ++want[{e.row.id, 1}];
        } else if ((k == kind("plague") || k == kind("plague_spread") || k == kind("plague_outbreak")) &&
                   value(e, "dead") > 0) {
            ++want[{e.row.id, 2}];
        } else if (k == kind("famine") && value(e, "dead") > 0) {
            ++want[{e.row.id, 3}];
        } else if (k == kind("sacked")) {
            ++want[{e.row.id, 4}];
        } else if (k == kind("monster_raid") && value(e, "dead") >= 1) {
            ++want[{e.row.id, 6}];
        } else if (k == kind("settlement_overrun")) {
            ++want[{e.row.id, 6}];
        } else if (k == kind("region_renamed") && (value(e, "rule") == 7 || value(e, "rule") == 8)) {
            ++want[{e.row.id, value(e, "rule") == 7 ? 6 : 8}];
        } else if (k == kind("refuge_hidden")) {
            ++want[{e.row.id, 7}];
        } else if (k == kind("blight") || k == kind("hold_lost")) {
            ++want[{e.row.id, 8}];
        }
    }
    for (const auto& s : h.tables.settlements) {
        if (s.ruined_year) ++want[{s.ruin_event, 5}];
    }
    for (const auto& s : h.tables.sites) {
        if (s.kind != 7) continue;
        const bool any = std::any_of(ix.rows().begin(), ix.rows().end(), [&s](const wi::LandMarkRow& m) {
            return m.event == s.origin_event && (m.kind == 7 || m.kind == 8) && m.x == s.x && m.y == s.y;
        });
        CHECK_MESSAGE(any, "sanctum s" << s.id << " has no mark");
        std::int64_t camp = 0;
        for (const auto& e : h.view.events()) {
            if (e.row.id != s.origin_event) continue;
            for (const auto& p : e.participants) {
                if (p.entity_type == 2) {
                    for (const auto& g : h.tables.gods) camp = g.id == p.entity_id ? g.camp : camp;
                    break;
                }
            }
        }
        ++want[{s.origin_event, camp == 2 ? 8 : 7}];
    }
    for (const auto& hd : h.tables.artifact_holdings) {
        if (hd.to_year || hd.state != 4 || hd.x < 0 || hd.y < 0 || hd.x >= n || hd.y >= n) continue;
        for (const auto& a : h.tables.artifacts) {
            if (a.id != hd.artifact || a.god == 0) continue;
            for (const auto& g : h.tables.gods) {
                if (g.id == a.god && g.camp == 2) ++want[{hd.event, 8}];
            }
        }
    }
    std::map<std::pair<std::int64_t, std::int64_t>, int> have;
    for (const wi::LandMarkRow& m : ix.rows()) ++have[{m.event, m.kind}];
    CHECK(have == want);

    // Invariant 2 and 3: place; battlefields on P6-04's cells.
    std::int64_t id = 0;
    for (const wi::LandMarkRow& m : ix.rows()) {
        CHECK(m.id == ++id);
        CHECK(m.source >= 1);
        if (m.radius == 0) {
            const auto g = std::find_if(regions.value().begin(), regions.value().end(),
                                        [&m](const wdb::RegionRow& rr) { return rr.id == m.region; });
            REQUIRE(g != regions.value().end());
            CHECK((g->seed_x == m.x && g->seed_y == m.y));
        } else {
            CHECK(m.radius <= wdr::MARK_RADIUS_MAX);
            REQUIRE((m.x >= 0 && m.y >= 0 && m.x < n && m.y < n));
            CHECK(layer.value()[static_cast<std::size_t>(m.y * n + m.x)] == m.region);
        }
        if (m.kind == 1) {
            const wi::SiteRow* f = si.value().row(si.value().battlefield_of(m.event));
            REQUIRE(f != nullptr);
            CHECK((f->x == m.x && f->y == m.y));
        }
    }

    // Invariant 5: identity against --until sites; invariant 6: two runs.
    const wdb::WorldReader rs = tltest::open_reader(tltest::world(sites_only));
    const wdb::WorldReader ra = tltest::open_reader(tltest::world(again));
    auto dfull = wi::detail_hashes(r), dsites = wi::detail_hashes(rs), dagain = wi::detail_hashes(ra);
    REQUIRE((dfull.ok() && dsites.ok() && dagain.ok()));
    for (const auto& t : dsites.value().tables) {
        if (t.name == "meta" || t.name == "layer" || t.name == "rock_district" || t.name == "land_mark" || t.name == "spellbook" || t.name == "plan_kit" || t.name == "plan_part" || t.name == "land_mood" || t.name == "creature_kind" || t.name == "creature_rule" || t.name == "creature_place" || (t.name.rfind("sky_", 0) == 0 || t.name.rfind("structure", 0) == 0) || t.name == "site_plan" || t.name == "chronicle" || t.name.rfind("quest_", 0) == 0 || t.name.rfind("matter", 0) == 0) continue;   // land_mark is empty until marks runs, spellbook until spellbooks (P6-06)
        const auto it = std::find_if(dfull.value().tables.begin(), dfull.value().tables.end(),
                                     [&t](const wi::NamedHash& x) { return x.name == t.name; });
        REQUIRE(it != dfull.value().tables.end());
        CHECK_MESSAGE(it->digest == t.digest, "table " << t.name << " moved");
    }
    for (std::size_t k = 0; k < dfull.value().tables.size(); ++k) {
        CHECK(dfull.value().tables[k].digest == dagain.value().tables[k].digest);
    }

    // Invariant 7: groups.
    for (const std::int64_t year : {h.tables.end_year / 2, h.tables.end_year}) {
        const std::vector<wi::SiteGroup> groups = wi::site_groups(si.value(), year, wi::MarkerOptions{});
        std::set<std::int64_t> seen;
        for (const wi::SiteGroup& g : groups) {
            CHECK(static_cast<std::int64_t>(g.members.size()) >= wi::SITE_GROUP_MIN);
            const wi::SiteRow* seed = si.value().row(g.seed);
            REQUIRE(seed != nullptr);
            for (const std::int64_t mid : g.members) {
                CHECK(seen.insert(mid).second);
                const wi::SiteRow* s = si.value().row(mid);
                REQUIRE(s != nullptr);
                CHECK(std::max(std::abs(s->x - seed->x), std::abs(s->y - seed->y)) <= wi::SITE_GROUP_RADIUS);
            }
        }
    }
}
