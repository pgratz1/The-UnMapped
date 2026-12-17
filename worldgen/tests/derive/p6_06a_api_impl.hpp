#pragma once

// P6-06a integration (docs/specs/p6-06a-ferries-and-mark-sizes.md r1): the only file of the P6-06a tests that calls
// new library API. Compiled only with UNMAPPED_P606A_API (p6_06a_api.hpp). The names the spec spells are used as
// spelled (RoutesTuning::ferry_permille, Crossing::ferry, FerryCrossing, RoadIndex::ferry, from_rows with a water span);
// the hand-grid network goes through stages::derive_routes and the search through derive::trace_ferry.

#include <array>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/db/schema.hpp"
#include "worldgen/derive/routes.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/inspect/route_index.hpp"
#include "worldgen/stages/routes.hpp"

namespace p606aapi {

namespace wr = worldgen::derive;
namespace wi = worldgen::inspect;

inline I64 routes_ferry_permille(const wd::ContentSet& content) {
    for (const wd::KindContent& k : content.kinds) {
        if (k.kind != "derive") continue;
        for (const wd::Definition& def : k.definitions) {
            if (def.id != "routes") continue;
            if (const wd::Value* v = def.record.find("ferry_permille"); v != nullptr) return v->as_int();
        }
    }
    return 0;
}
inline I64 engine_default_ferry() { return wr::RoutesTuning{}.ferry_permille; }   // 2.6
inline I64 engine_schema_version() { return worldgen::db::SCHEMA_VERSION; }
// P6-03's RoutesTuning mapping with the field of 2.6 (absent in the port's tuning = 0).
inline wr::RoutesTuning to_tuning(const p603_f::Tuning& t) {
    wr::RoutesTuning r = p603api::to_tuning(t);
    r.ferry_permille = p603_f::ferry_of(t);
    return r;
}

namespace detail {
inline std::vector<wi::RoadRow> road_rows(const std::vector<p603_f::Row>& rows, I32 n) {
    std::vector<wi::RoadRow> out;
    for (const p603_f::Row& x : rows) {
        wi::RoadRow y;
        y.id = x.id;
        y.kind = static_cast<int>(x.kind);
        y.width = static_cast<int>(x.width);
        y.from_settlement = x.from_settlement;
        y.to_settlement = x.to_settlement;
        y.from_site = x.from_site;
        y.to_site = x.to_site;
        y.builder = x.builder;
        y.partner = x.partner;
        y.built_year = x.built_year;
        y.built_event = x.built_event;
        y.ended_year = x.ended_year;
        y.ending_event = x.ending_event;
        y.trace = static_cast<int>(x.trace);
        y.cells = p603_f::decode_points(x.points, n).value_or(std::vector<I32>{});
        out.push_back(std::move(y));
    }
    return out;
}
inline std::optional<std::array<I32, 4>> ferry_of(const std::optional<wi::FerryCrossing>& f) {
    if (!f) return std::nullopt;
    return std::array<I32, 4>{f->landing_a, f->first_water, f->last_water, f->landing_b};
}
}  // namespace detail

// 2.7: RoadIndex::from_rows(rows, n, water) (the test seam gains an optional water span).
inline wi::RoadIndex rows_index(const std::vector<p603_f::Row>& rows, I32 n, const std::vector<I64>& water) {
    return wi::RoadIndex::from_rows(detail::road_rows(rows, n), n, std::span<const std::int64_t>(water));
}
inline std::optional<std::array<I32, 4>> rows_ferry(const std::vector<p603_f::Row>& rows, I32 n, const std::vector<I64>& water, I64 id) {
    return detail::ferry_of(rows_index(rows, n, water).ferry(id));
}
inline int rows_crossing(const std::vector<p603_f::Row>& rows, I32 n, const std::vector<I64>& water, I32 cell) {
    return static_cast<int>(rows_index(rows, n, water).crossing(cell));
}
inline int rows_width_at(const std::vector<p603_f::Row>& rows, I32 n, const std::vector<I64>& water, I32 cell) {
    return rows_index(rows, n, water).width_at(cell);
}
inline std::optional<std::array<I32, 4>> index_ferry(const std::string& path, I64 id) {
    const auto& l = p603api::cached_index(path);
    REQUIRE_MESSAGE(l.index.has_value(), l.error);
    return detail::ferry_of(l.index->ferry(id));
}

// The stage's network on a hand grid: the port's Inputs turned into the stage's RoutesWorld (table rows as stored:
// region bounds, borders, passes, settlements, sites, the road and alliance relations, region control and the 142
// and 147 events with their participants and motive value by the compiled catalogue), then
// stages::derive_routes (2.1 to 2.5 with P6-03 5 to 10), its rows as the port's rows.
namespace detail {
struct GridWorld {
    std::vector<worldgen::db::RegionRow> regions;
    std::vector<worldgen::db::RegionBorderRow> borders;
    std::vector<worldgen::db::PassRow> passes;
    std::vector<worldgen::db::SettlementRow> settlements;
    std::vector<worldgen::db::SiteRow> sites;
    std::vector<worldgen::db::RelationRow> relations;
    std::vector<worldgen::db::RegionControlRow> control;
    std::vector<worldgen::db::EventRow> events;
    std::vector<worldgen::db::EventParticipantRow> participants;
    std::vector<worldgen::db::EventValueRow> values;
};
inline GridWorld grid_world(const p603_f::Inputs& w) {
    namespace db = worldgen::db;
    const auto& cat = worldgen::history::compiled_event_catalogue();
    const worldgen::history::KindDef* road = cat.find("road_built");
    const worldgen::history::KindDef* sea = cat.find("sea_route_opened");
    REQUIRE(road != nullptr);
    REQUIRE(sea != nullptr);
    GridWorld g;
    for (const auto& [id, b] : w.bounds) {
        db::RegionRow r;
        r.id = id;
        r.x_min = b[0];
        r.y_min = b[1];
        r.x_max = b[2];
        r.y_max = b[3];
        g.regions.push_back(r);
    }
    for (const auto& [ab, b] : w.borders) {
        db::RegionBorderRow r;
        r.a = ab.first;
        r.b = ab.second;
        r.walk_pairs = b.walk_pairs;
        r.pass_id = b.pass_id;
        r.low_x = b.low_x;
        r.low_y = b.low_y;
        g.borders.push_back(r);
    }
    for (const auto& [id, cells] : w.passes) {
        db::PassRow p;
        p.id = id;
        for (const I64 c : cells) {
            const auto v = static_cast<std::uint32_t>(c);
            for (unsigned k = 0; k < 4U; ++k) p.path.push_back(static_cast<std::uint8_t>((v >> (8U * k)) & 0xFFU));
        }
        g.passes.push_back(p);
    }
    for (const auto& [id, s] : w.settlements) {
        db::SettlementRow r;
        r.id = id;
        r.x = s.x;
        r.y = s.y;
        r.region = s.region;
        r.founded_year = s.founded;
        r.ruined_year = s.ruined;
        r.ruin_event = s.ruin_event;
        g.settlements.push_back(r);
    }
    for (const auto& [id, s] : w.sites) {
        db::SiteRow r;
        r.id = id;
        r.kind = s.kind;
        r.x = s.x;
        r.y = s.y;
        r.settlement = s.settlement;
        g.sites.push_back(r);
    }
    for (const auto& [key, v] : w.relations) {
        db::RelationRow r;
        r.kind = key.first;
        r.since_event = key.second;
        r.until = v.first;
        r.until_event = v.second;
        g.relations.push_back(r);
    }
    for (const p603_f::Inputs::Rel& x : w.rels) {
        db::RelationRow r;
        r.a_type = 1;
        r.a_id = x.a;
        r.b_type = 1;
        r.b_id = x.b;
        r.kind = x.kind;
        r.since = x.since;
        r.until = x.until;
        g.relations.push_back(r);
    }
    for (const p603_f::Inputs::Control& c : w.control) {
        db::RegionControlRow r;
        r.region = c.region;
        r.from_year = c.from;
        r.to_year = c.to;
        r.civ = c.civ;
        g.control.push_back(r);
    }
    const auto role_seq = [](const worldgen::history::KindDef& k, std::string_view name) {
        const worldgen::history::RoleDef* r = k.find_role(name);
        REQUIRE(r != nullptr);
        return r->seq;
    };
    for (const p603_f::Event& e : w.events) {
        const bool is_road = e.kind == p603_f::EV_ROAD;
        const worldgen::history::KindDef& k = is_road ? *road : *sea;
        db::EventRow row;
        row.id = e.id;
        row.year = e.year;
        row.end_year = e.year;
        row.kind = k.id;
        g.events.push_back(row);
        I64 seq = 0;
        const auto add = [&](std::string_view role, I64 id) {
            if (id == 0) return;
            db::EventParticipantRow p;
            p.event = e.id;
            p.seq = ++seq;
            p.role = role_seq(k, role);
            p.entity_id = id;
            g.participants.push_back(p);
        };
        add("builder", e.builder);
        add("partner", e.partner);
        add("from", e.from);
        add("to", e.to);
        if (is_road) {
            for (const I64 r : e.regions) add("region", r);
            const I64 vs = k.value_seq("motive");
            for (I64 s = 1; s <= vs; ++s) g.values.push_back(db::EventValueRow{e.id, s, s == vs ? e.motive : 0});
        } else {
            for (const I64 s : e.sites) add("site", s);
        }
    }
    return g;
}
}  // namespace detail

inline std::vector<p603_f::Row> engine_grid_rows(const p603_f::Inputs& w) {
    const detail::GridWorld g = detail::grid_world(w);
    worldgen::stages::RoutesWorld rw;
    rw.seed = w.seed;
    rw.n = static_cast<std::int32_t>(w.N);
    rw.end_year = w.E;
    rw.elevation = w.grid.elev;
    rw.water = w.grid.water;
    rw.river = w.grid.river;
    rw.walk_area = w.grid.walk;
    rw.region = w.grid.region;
    rw.regions = g.regions;
    rw.region_borders = g.borders;
    rw.passes = g.passes;
    rw.settlements = g.settlements;
    rw.sites = g.sites;
    rw.relations = g.relations;
    rw.region_control = g.control;
    rw.events = g.events;
    rw.event_participants = g.participants;
    rw.event_values = g.values;
    std::vector<p603_f::Row> out;
    for (const worldgen::db::RoadTableRow& x : worldgen::stages::derive_routes(rw, to_tuning(w.grid.t))) {
        p603_f::Row y;
        y.id = x.id;
        y.kind = x.kind;
        y.width = x.width;
        y.from_settlement = x.from_settlement;
        y.to_settlement = x.to_settlement;
        y.from_site = x.from_site;
        y.to_site = x.to_site;
        y.builder = x.builder;
        y.partner = x.partner;
        y.built_year = x.built_year;
        y.built_event = x.built_event;
        y.ended_year = x.ended_year;
        y.ending_event = x.ending_event;
        y.trace = x.trace;
        y.cells = x.cells;
        y.points = x.points;
        out.push_back(y);
    }
    return out;
}

// The search of 2.2 alone (wr::trace_ferry); SHARED_FERRY is bit 8 of the shared mask (2.4).
inline std::optional<std::pair<std::vector<I32>, I64>> engine_ferry_search(const p603_f::Inputs& w, const p603_f::Event& ev,
                                                                            const std::vector<std::uint8_t>& ferry_shared) {
    const wr::CostGrid grid = p603api::cost_grid(w.grid);
    std::vector<std::uint8_t> mask(ferry_shared.size(), 0);
    for (std::size_t i = 0; i < mask.size(); ++i) mask[i] = ferry_shared[i] != 0U ? static_cast<std::uint8_t>(SHARED_FERRY) : 0U;
    p603_f::LandRule rule{1, ev.regions, {}, {}, std::nullopt, 0, w.realm(ev.builder, ev.year), nullptr};
    const wr::TraceResult r =
        wr::trace_ferry(grid, p603api::land_rule(rule, &w.grid), p603api::bodies_u32(w.grid), static_cast<I32>(w.cell(ev.from)),
                        static_cast<I32>(w.cell(ev.to)), wr::SharedCells{&mask, static_cast<std::uint8_t>(SHARED_FERRY)},
                        to_tuning(w.grid.t));
    if (r.tier == 0) return std::nullopt;
    return std::make_pair(r.cells, r.cost);
}

}  // namespace p606aapi
