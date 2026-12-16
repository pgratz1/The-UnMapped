#pragma once

// P6-03 integration (docs/specs/p6-03-road-network.md r1): the only file of the P6-03 tests that calls the new library
// API. Compiled only with UNMAPPED_P603_API (p6_03_api.hpp). Mapped to the real API at integration
// (docs/reviews/p6-03-integration-notes.md): worldgen/derive/routes.hpp, worldgen/inspect/route_index.hpp and
// draw_routes of worldgen/inspect/markers.hpp; RoadIndex::from_rows is the canvas seam of 24.2 item 11.

#include <algorithm>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "../p3_01_history_support.hpp"
#include "worldgen/derive/routes.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/markers.hpp"
#include "worldgen/inspect/route_index.hpp"      // spec 14

namespace p603api {

namespace wr = worldgen::derive;
namespace wi = worldgen::inspect;

inline wr::RoutesTuning to_tuning(const p603_f::Tuning& t) {
    wr::RoutesTuning r;
    r.grade_ref_permille = t.at("grade_ref_permille");
    r.grade_cap_permille = t.at("grade_cap_permille");
    r.grade_max_permille = t.at("grade_max_permille");
    r.shore_permille = t.at("shore_permille");
    r.ford_cost = t.at("ford_cost");
    r.bridge_cost = t.at("bridge_cost");
    r.wander_cells = t.at("wander_cells");
    r.wander_permille = t.at("wander_permille");
    r.shared_permille = t.at("shared_permille");
    r.steep_factor = t.at("steep_factor");
    r.cut_radius = t.at("cut_radius");
    r.end_radius = t.at("end_radius");
    r.tier3_margin = t.at("tier3_margin");
    r.sea_shore_permille = t.at("sea_shore_permille");
    r.trail_max_cells = t.at("trail_max_cells");
    r.trails_max = t.at("trails_max");
    r.trail_margin = t.at("trail_margin");
    r.max_settled = t.at("max_settled");
    r.bridge_cells = t.at("bridge_cells");
    r.smooth_cells = t.at("smooth_cells");
    r.smooth_pull_cells = t.at("smooth_pull_cells");
    r.smooth_pull_permille = t.at("smooth_pull_permille");
    r.smooth_offset_permille = t.at("smooth_offset_permille");
    r.smooth_trail_permille = t.at("smooth_trail_permille");
    r.smooth_cost_permille = t.at("smooth_cost_permille");
    r.near_cells = t.at("near_cells");
    r.shared_wander_permille = t.at("shared_wander_permille");
    r.shared_walk = t.at("shared_walk");
    r.shared_ground = t.at("shared_ground");
    return r;
}

// RoutesTuning{} (the library's defaults) as the port's tuning.
inline p603_f::Tuning engine_default_tuning() {
    const wr::RoutesTuning r{};
    return {{"grade_ref_permille", r.grade_ref_permille}, {"grade_cap_permille", r.grade_cap_permille},
            {"grade_max_permille", r.grade_max_permille}, {"shore_permille", r.shore_permille}, {"ford_cost", r.ford_cost},
            {"bridge_cost", r.bridge_cost}, {"wander_cells", r.wander_cells}, {"wander_permille", r.wander_permille},
            {"shared_permille", r.shared_permille}, {"steep_factor", r.steep_factor}, {"cut_radius", r.cut_radius},
            {"end_radius", r.end_radius}, {"tier3_margin", r.tier3_margin}, {"sea_shore_permille", r.sea_shore_permille},
            {"trail_max_cells", r.trail_max_cells}, {"trails_max", r.trails_max}, {"trail_margin", r.trail_margin},
            {"max_settled", r.max_settled}, {"bridge_cells", r.bridge_cells}, {"smooth_cells", r.smooth_cells},
            {"smooth_pull_cells", r.smooth_pull_cells}, {"smooth_pull_permille", r.smooth_pull_permille},
            {"smooth_offset_permille", r.smooth_offset_permille}, {"smooth_trail_permille", r.smooth_trail_permille},
            {"smooth_cost_permille", r.smooth_cost_permille}, {"near_cells", r.near_cells},
            {"shared_wander_permille", r.shared_wander_permille}, {"shared_walk", r.shared_walk}, {"shared_ground", r.shared_ground}};
}

inline p603_f::Tuning routes_tuning(const wd::ContentSet& content) {
    p603_f::Tuning t = p603_f::interim();
    for (const wd::KindContent& k : content.kinds) {
        if (k.kind != "derive") continue;
        for (const wd::Definition& def : k.definitions) {
            if (def.id != "routes") continue;
            for (const p603_f::Field& f : p603_f::fields()) {
                if (const wd::Value* v = def.record.find(f.name); v != nullptr) t[f.name] = v->as_int();
            }
            for (const p603_f::Field& f : p603_f::optional_fields()) {
                if (const wd::Value* v = def.record.find(f.name); v != nullptr) t[f.name] = v->as_int();
            }
        }
    }
    return t;
}

inline std::vector<std::string> data_messages(const std::string& root) {
    const history_test::Load l = history_test::load_disk(std::filesystem::path(root));
    std::vector<std::string> out;
    if (!l.ok()) {
        for (const auto& e : l.errors) out.push_back(e.message);
        return out;
    }
    // The `routes_costs` check is a named check of the kind's schema (kinds_roads.cpp), so the loader reports it.
    return out;
}

inline std::vector<std::uint8_t> engine_encode_points(const std::vector<std::int32_t>& cells, std::int32_t n) {
    return wr::encode_points(cells, n);
}
inline std::optional<std::vector<std::int32_t>> engine_decode_points(const std::vector<std::uint8_t>& blob, std::int32_t n) {
    auto r = wr::decode_points(blob, n);
    if (!r.ok()) return std::nullopt;
    return r.value();
}
inline I64 engine_wander_at(std::uint64_t key, std::int32_t x, std::int32_t y, const p603_f::Tuning& t) {
    return wr::wander_at(key, x, y, to_tuning(t));
}

// The library's CostGrid from the port's layers (stored units), the port's wander key and tuning.
inline wr::CostGrid cost_grid(const p603_f::Grid& g) {
    return wr::build_cost_grid(static_cast<std::int32_t>(g.N), g.elev, g.water, g.river, g.walk, g.region, g.key, to_tuning(g.t));
}
inline I64 engine_step_cost(const p603_f::Grid& g, std::int32_t u, std::int32_t v, bool shared, bool steep) {
    return wr::step_cost(cost_grid(g), u, v, shared, steep, to_tuning(g.t));
}
// The port's land bodies as the library wants them (kept alive per grid).
inline const std::vector<std::uint32_t>& bodies_u32(const p603_f::Grid& g) {
    static std::map<const p603_f::Grid*, std::vector<std::uint32_t>> cache;
    std::vector<std::uint32_t>& v = cache[&g];
    const auto& b = g.bodies();
    v.assign(b.begin(), b.end());
    return v;
}
// LandRule: idx[region] = position in P (-1 elsewhere), the box, works and end cells ascending, the bridge with the
// bodies, the realm land by region id and the ground mask (the port's 0/1 vector; SHARED_ROAD is bit 1).
inline wr::LandRule land_rule(const p603_f::LandRule& r, const p603_f::Grid* g = nullptr, bool trail = false) {
    wr::LandRule out;
    out.trail = trail;
    out.tier = static_cast<int>(r.tier);
    I64 top = -1;
    for (const I64 x : r.P) top = std::max(top, x);
    out.idx.assign(static_cast<std::size_t>(top + 1), -1);
    for (std::size_t k = 0; k < r.P.size(); ++k) out.idx[static_cast<std::size_t>(r.P[k])] = static_cast<std::int32_t>(k);
    for (const I64 c : r.works) out.works.push_back(static_cast<std::int32_t>(c));
    for (const I64 c : r.ends) out.ends.push_back(static_cast<std::int32_t>(c));
    if (r.box) {
        out.boxed = true;
        out.x0 = static_cast<std::int32_t>((*r.box)[0]);
        out.y0 = static_cast<std::int32_t>((*r.box)[1]);
        out.x1 = static_cast<std::int32_t>((*r.box)[2]);
        out.y1 = static_cast<std::int32_t>((*r.box)[3]);
    }
    out.bridge = r.bridge;
    if (g != nullptr && r.bridge > 0) out.body = &bodies_u32(*g);
    if (!r.realm.empty()) {
        out.realm.assign(static_cast<std::size_t>(*r.realm.rbegin() + 1), 0);
        for (const I64 x : r.realm) out.realm[static_cast<std::size_t>(x)] = 1;
    }
    out.ground = r.ground;
    return out;
}
// The port's shared vector holds 0 or 1 per cell; every bit counts.
inline wr::SharedCells shared_cells(const std::vector<std::uint8_t>& s) { return wr::SharedCells{&s, 0xFF}; }
inline p603_f::Trace from_trace(const wr::TraceResult& r) {
    p603_f::Trace t;
    t.tier = r.tier;
    t.cells = r.cells;
    t.cost = r.cost;
    return t;
}
inline p603_f::Trace engine_trace_land(const p603_f::Grid& g, const p603_f::LandRule& rule, std::int32_t from, std::int32_t to,
                                       const std::vector<std::uint8_t>& shared) {
    return from_trace(wr::trace_land(cost_grid(g), land_rule(rule, &g), from, to, shared_cells(shared), to_tuning(g.t)));
}
// `near` the port's near field (roads; capped by the library at near_cells + 1, which reads the same for <= R), `trail`
// the trail flag of look round two.
inline std::vector<std::int32_t> engine_smooth(const p603_f::Grid& g, const p603_f::LandRule& rule, const std::vector<std::int32_t>& cells,
                                               const std::vector<std::uint8_t>& shared, const std::vector<std::uint8_t>* near,
                                               bool trail) {
    wr::SharedCells sc = shared_cells(shared);
    sc.near = trail ? nullptr : near;
    return wr::smooth_land(cost_grid(g), land_rule(rule, &g, trail), cells, sc, to_tuning(g.t), g.key);
}
inline p603_f::Trace engine_trace_sea(const p603_f::Grid& g, std::int32_t from, std::int32_t to, const std::vector<std::uint8_t>& shared) {
    return from_trace(wr::trace_sea(cost_grid(g), from, to, shared_cells(shared), to_tuning(g.t)));
}
// RouteInputs from the port's Inputs: the settlements, the borders with walk_pairs > 0 and the ends of the rows of
// kinds 1 and 2 (min first, ascending, as the library wants them).
inline std::vector<p603_f::Candidate> engine_trail_candidates(const p603_f::Inputs& w, const std::vector<p603_f::Row>& road_rows) {
    wr::RouteInputs in;
    in.end_year = w.E;
    for (const auto& [id, s] : w.settlements) in.settlements.push_back({id, s.x, s.y, s.region, s.founded, s.ruined, s.ruin_event});
    for (const auto& [k, b] : w.borders) {
        if (b.walk_pairs > 0) in.walk_borders.emplace_back(std::min(k.first, k.second), std::max(k.first, k.second));
    }
    std::sort(in.walk_borders.begin(), in.walk_borders.end());
    in.walk_borders.erase(std::unique(in.walk_borders.begin(), in.walk_borders.end()), in.walk_borders.end());
    for (const p603_f::Row& r : road_rows) {
        if (r.kind != 1 && r.kind != 2) continue;
        in.road_ends.emplace_back(std::min(r.from_settlement, r.to_settlement), std::max(r.from_settlement, r.to_settlement));
    }
    std::sort(in.road_ends.begin(), in.road_ends.end());
    in.road_ends.erase(std::unique(in.road_ends.begin(), in.road_ends.end()), in.road_ends.end());
    std::vector<p603_f::Candidate> out;
    for (const wr::TrailPair& p : wr::trail_candidates(in, to_tuning(w.grid.t))) out.push_back({p.o, p.s, p.t});
    return out;
}

// --- L-N7: realm land -----------------------------------------------------------------------------------------------
inline std::vector<I64> engine_realm_rows(const p603_f::Inputs& w, I64 builder, I64 year) {
    std::vector<worldgen::db::RegionControlRow> control;
    for (const auto& c : w.control) {
        worldgen::db::RegionControlRow x;
        x.region = c.region;
        x.from_year = c.from;
        x.to_year = c.to;
        x.civ = c.civ;
        control.push_back(x);
    }
    std::vector<worldgen::db::RelationRow> rels;
    for (const auto& r : w.rels) {
        worldgen::db::RelationRow x;
        x.a_type = 3;
        x.a_id = r.a;
        x.b_type = 3;
        x.b_id = r.b;
        x.kind = r.kind;
        x.since = r.since;
        x.until = r.until;
        rels.push_back(x);
    }
    return wr::realm_regions(control, rels, builder, year);
}
inline std::vector<I64> engine_realm(const std::string& path, I64 builder, I64 year) {
    const p603_f::Inputs w = p603_f::load_world(path, p603_f::interim());
    return engine_realm_rows(w, builder, year);
}

// --- RoadIndex (14) ------------------------------------------------------------------------------------------------
struct Loaded {
    std::string error;
    std::optional<wi::RoadIndex> index;
};
inline Loaded load_index(const std::string& path) {
    const worldgen::db::WorldReader r = chrono_test::open_world(path);
    auto h = worldgen::history::load_history(r);
    if (!h.ok()) return {"history: " + h.error().message, std::nullopt};
    auto idx = wi::RoadIndex::load(r, &h.value());
    if (!idx.ok()) return {idx.error().message, std::nullopt};
    return {"", std::move(idx.value())};
}
inline std::string index_problem(const std::string& path) { return load_index(path).error; }
// The queries below load the index once per file state (path, size, write time): loading it for every call made
// one test case take 90 s in a release build and pass the 3600 s timeout on windows-msvc-debug (CI run 49149150790).
inline const Loaded& cached_index(const std::string& path) {
    struct Entry {
        std::string path;
        std::uintmax_t size = 0;
        std::filesystem::file_time_type time{};
        Loaded loaded;
    };
    static Entry entry;
    const std::uintmax_t size = std::filesystem::file_size(path);
    const std::filesystem::file_time_type time = std::filesystem::last_write_time(path);
    if (entry.path != path || entry.size != size || entry.time != time || !entry.loaded.index) {
        entry = Entry{path, size, time, load_index(path)};
    }
    return entry.loaded;
}

inline std::vector<p603_f::Row> index_rows(const std::string& path) {
    const Loaded l = load_index(path);
    REQUIRE_MESSAGE(l.index.has_value(), l.error);
    const worldgen::db::WorldReader r = chrono_test::open_world(path);
    const auto n = static_cast<std::int32_t>(r.map_size());
    std::vector<p603_f::Row> out;
    for (const wi::RoadRow& x : l.index->rows()) {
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
        y.cells = static_cast<I64>(x.cells.size());
        y.points = p603_f::encode_points(x.cells, n);
        out.push_back(y);
    }
    return out;
}
inline std::vector<I64> index_in_force(const std::string& path, I64 year) { return cached_index(path).index->in_force(year); }
inline std::vector<I64> index_old_roads(const std::string& path, I64 year) { return cached_index(path).index->old_roads(year); }
inline std::vector<I64> index_at_cell(const std::string& path, std::int32_t cell) { return cached_index(path).index->at_cell(cell); }
inline std::vector<I64> index_of_settlement(const std::string& path, I64 s) { return cached_index(path).index->of_settlement(s); }
inline int index_width_at(const std::string& path, std::int32_t cell) { return cached_index(path).index->width_at(cell); }
inline int index_crossing(const std::string& path, std::int32_t cell) {
    return static_cast<int>(cached_index(path).index->crossing(cell));
}

inline wi::MarkerOptions marker_options(const p603_f::DrawOptions& o) {
    wi::MarkerOptions m;
    m.roads = o.roads;
    m.trails = o.trails;
    m.sea_routes = o.sea_routes;
    m.old_roads = o.old_roads;
    return m;
}
inline bool engine_draw(std::vector<std::uint8_t>& rgb, const std::string& path, std::uint32_t scale, I64 year,
                        const p603_f::DrawOptions& o) {
    const Loaded l = load_index(path);
    REQUIRE_MESSAGE(l.index.has_value(), l.error);
    const worldgen::db::WorldReader r = chrono_test::open_world(path);
    const auto water = r.read_layer("water");
    REQUIRE(water.ok());
    const auto* w = water.value().grid.get_if<std::uint8_t>();
    REQUIRE(w != nullptr);
    try {
        wi::draw_routes(rgb, r.map_size(), r.map_size(), scale, *l.index, *w, year, marker_options(o));
    } catch (const worldgen::FatalError&) {
        return false;
    }
    return true;
}
inline bool engine_draw_rows(std::vector<std::uint8_t>& rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                             const std::vector<p603_f::Row>& rows, const std::vector<std::uint8_t>& water, I64 year,
                             const p603_f::DrawOptions& o) {
    std::vector<wi::RoadRow> rs;
    for (const p603_f::Row& x : rows) {
        wi::RoadRow y;
        y.id = x.id;
        y.kind = static_cast<int>(x.kind);
        y.width = static_cast<int>(x.width);
        y.from_settlement = x.from_settlement;
        y.to_settlement = x.to_settlement;
        y.built_year = x.built_year;
        y.built_event = x.built_event;
        y.ended_year = x.ended_year;
        y.trace = static_cast<int>(x.trace);
        y.cells = p603_f::decode_points(x.points, static_cast<I64>(width)).value_or(std::vector<std::int32_t>{});
        rs.push_back(y);
    }
    const wi::RoadIndex index = wi::RoadIndex::from_rows(std::move(rs), static_cast<std::int32_t>(width));
    try {
        wi::draw_routes(rgb, width, height, scale, index, water, year, marker_options(o));
    } catch (const worldgen::FatalError&) {
        return false;
    }
    return true;
}

}  // namespace p603api
