#pragma once

// P6-03 integration (docs/specs/p6-03-road-network.md r1): the only file of the P6-03 tests that calls the new library
// API. Compiled only with UNMAPPED_P603_API (p6_03_api.hpp). Every library name below is the test writer's guess from
// the spec (13.3, 14, 17.2), marked GUESS; the integrator maps them to the real names. The spec fixes the functions'
// parameters; the helper types (CostGrid, LandRule, SharedCells, RouteInputs, TrailPair) are "the engineer's".

#include <filesystem>
#include <string>
#include <vector>

#include "../p3_01_history_support.hpp"
#include "worldgen/derive/routes.hpp"            // GUESS (spec 3, 13.3)
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/markers.hpp"
#include "worldgen/inspect/route_index.hpp"      // spec 14

namespace p603api {

namespace wr = worldgen::derive;                 // GUESS
namespace wi = worldgen::inspect;

inline wr::RoutesTuning to_tuning(const p603_f::Tuning& t) {   // GUESS: one member per field of 11, same names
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
    return r;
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
    for (const auto& e : wr::check_routes_data(*l.content)) out.push_back(e.message);   // GUESS: the `routes_costs` check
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

// GUESS: a CostGrid built from the layers, the seed's wander key and the tuning.
inline wr::CostGrid cost_grid(const p603_f::Grid& g) {
    const auto as = [](const std::vector<I64>& v, auto zero) {
        std::vector<decltype(zero)> out;
        for (const I64 x : v) out.push_back(static_cast<decltype(zero)>(x));
        return out;
    };
    return wr::CostGrid::build(static_cast<std::int32_t>(g.N), as(g.elev, std::int16_t{0}), as(g.water, std::uint8_t{0}),
                               as(g.river, std::uint8_t{0}), as(g.walk, std::uint16_t{0}), as(g.region, std::uint16_t{0}), g.key,
                               to_tuning(g.t));
}
inline I64 engine_step_cost(const p603_f::Grid& g, std::int32_t u, std::int32_t v, bool shared, bool steep) {
    return wr::step_cost(cost_grid(g), u, v, shared, steep, to_tuning(g.t));
}
// GUESS: LandRule{tier, path regions in order, works and end cells as sorted cell lists, the box or none}.
inline wr::LandRule land_rule(const p603_f::LandRule& r) {
    wr::LandRule out;
    out.tier = static_cast<int>(r.tier);
    for (const I64 x : r.P) out.regions.push_back(static_cast<std::int32_t>(x));
    for (const I64 c : r.works) out.works.push_back(static_cast<std::int32_t>(c));
    for (const I64 c : r.ends) out.ends.push_back(static_cast<std::int32_t>(c));
    if (r.box) out.box = wr::Box{(*r.box)[0], (*r.box)[1], (*r.box)[2], (*r.box)[3]};
    return out;
}
inline wr::SharedCells shared_cells(const std::vector<std::uint8_t>& s) { return wr::SharedCells{s}; }   // GUESS
inline p603_f::Trace from_trace(const wr::TraceResult& r) {
    p603_f::Trace t;
    t.tier = r.tier;
    t.cells = r.cells;
    t.cost = r.cost;
    return t;
}
inline p603_f::Trace engine_trace_land(const p603_f::Grid& g, const p603_f::LandRule& rule, std::int32_t from, std::int32_t to,
                                       const std::vector<std::uint8_t>& shared) {
    return from_trace(wr::trace_land(cost_grid(g), land_rule(rule), from, to, shared_cells(shared), to_tuning(g.t)));
}
inline p603_f::Trace engine_trace_sea(const p603_f::Grid& g, std::int32_t from, std::int32_t to, const std::vector<std::uint8_t>& shared) {
    return from_trace(wr::trace_sea(cost_grid(g), from, to, shared_cells(shared), to_tuning(g.t)));
}
// GUESS: RouteInputs from the port's Inputs (settlements, region borders, the road rows' ends, E).
inline std::vector<p603_f::Candidate> engine_trail_candidates(const p603_f::Inputs& w, const std::vector<p603_f::Row>& road_rows) {
    wr::RouteInputs in;
    in.map_size = static_cast<std::int32_t>(w.N);
    in.end_year = w.E;
    for (const auto& [id, s] : w.settlements) in.settlements.push_back({id, s.x, s.y, s.region, s.founded, s.ruined, s.ruin_event});
    for (const auto& [k, b] : w.borders) in.borders.push_back({k.first, k.second, b.walk_pairs});
    for (const p603_f::Row& r : road_rows) in.road_ends.push_back({r.from_settlement, r.to_settlement});
    std::vector<p603_f::Candidate> out;
    for (const wr::TrailPair& p : wr::trail_candidates(in, to_tuning(w.grid.t))) out.push_back({p.o, p.s, p.t});
    return out;
}

// --- RoadIndex (14) ------------------------------------------------------------------------------------------------
struct Loaded {
    std::string error;
    std::optional<wi::RoadIndex> index;
};
inline Loaded load_index(const std::string& path) {
    const worldgen::db::WorldReader r = chrono_test::open_world(path);
    auto h = worldgen::history::load_history(r);   // GUESS: the LoadedHistory of P4-01's timeline
    if (!h.ok()) return {"history: " + h.error().message, std::nullopt};
    auto idx = wi::RoadIndex::load(r, &h.value());
    if (!idx.ok()) return {idx.error().message, std::nullopt};
    return {"", std::move(idx.value())};
}
inline std::string index_problem(const std::string& path) { return load_index(path).error; }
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
inline std::vector<I64> index_in_force(const std::string& path, I64 year) { return load_index(path).index->in_force(year); }
inline std::vector<I64> index_old_roads(const std::string& path, I64 year) { return load_index(path).index->old_roads(year); }
inline std::vector<I64> index_at_cell(const std::string& path, std::int32_t cell) { return load_index(path).index->at_cell(cell); }
inline std::vector<I64> index_of_settlement(const std::string& path, I64 s) { return load_index(path).index->of_settlement(s); }
inline int index_width_at(const std::string& path, std::int32_t cell) { return load_index(path).index->width_at(cell); }
inline int index_crossing(const std::string& path, std::int32_t cell) {
    return static_cast<int>(load_index(path).index->crossing(cell));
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
    const wi::RoadIndex index = wi::RoadIndex::from_rows(std::move(rs), width);   // GUESS: a test seam
    try {
        wi::draw_routes(rgb, width, height, scale, index, water, year, marker_options(o));
    } catch (const worldgen::FatalError&) {
        return false;
    }
    return true;
}

}  // namespace p603api
