#pragma once

// P6-06a integration (docs/specs/p6-06a-ferries-and-mark-sizes.md r1): the only file of the P6-06a tests that calls
// new library API. Compiled only with UNMAPPED_P606A_API (p6_06a_api.hpp). The names the spec spells are used as
// spelled (RoutesTuning::ferry_permille, Crossing::ferry, FerryCrossing, RoadIndex::ferry, from_rows with a water span);
// every other library name is marked GUESS: adapt this file only.

#include <array>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/db/schema.hpp"
#include "worldgen/derive/routes.hpp"
#include "worldgen/inspect/route_index.hpp"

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

// GUESS: the stage's network as a pure function of the port's inputs. The library traces roads inside the `routes`
// stage; the integrator exposes (or wraps) the per-row trace of 2.1 to 2.5 over the hand grid's CostGrid, events,
// settlements, realm land and earlier rows. The form below assumes wr::trace_network(CostGrid, RouteInputs-like
// network inputs, RoutesTuning, wander key) returning wi::RoadRow rows in id order.
inline std::vector<p603_f::Row> engine_grid_rows(const p603_f::Inputs& w) {
    const wr::CostGrid grid = p603api::cost_grid(w.grid);
    wr::NetworkInputs in = wr::network_inputs_for_tests(w);   // GUESS: a test helper built from the port's Inputs
    const std::vector<wi::RoadRow> rows = wr::trace_network(grid, in, to_tuning(w.grid.t), w.grid.key);   // GUESS
    std::vector<p603_f::Row> out;
    for (const wi::RoadRow& x : rows) {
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
        y.points = p603_f::encode_points(x.cells, w.N);
        out.push_back(y);
    }
    return out;
}

// GUESS: the search of 2.2 as wr::ferry_search(CostGrid, LandRule-like home regions, from, to, shared mask, tuning);
// SHARED_FERRY is bit 8 of the shared mask (2.4).
inline std::optional<std::pair<std::vector<I32>, I64>> engine_ferry_search(const p603_f::Inputs& w, const p603_f::Event& ev,
                                                                            const std::vector<std::uint8_t>& ferry_shared) {
    const wr::CostGrid grid = p603api::cost_grid(w.grid);
    std::vector<std::uint8_t> mask(ferry_shared.size(), 0);
    for (std::size_t i = 0; i < mask.size(); ++i) mask[i] = ferry_shared[i] != 0U ? static_cast<std::uint8_t>(SHARED_FERRY) : 0U;
    p603_f::LandRule rule{1, ev.regions, {}, {}, std::nullopt, 0, w.realm(ev.builder, ev.year), nullptr};
    const wr::TraceResult r = wr::ferry_search(grid, p603api::land_rule(rule, &w.grid), static_cast<I32>(w.cell(ev.from)),   // GUESS
                                               static_cast<I32>(w.cell(ev.to)), wr::SharedCells{&mask, static_cast<std::uint8_t>(SHARED_FERRY)},
                                               to_tuning(w.grid.t));
    if (r.tier == 0) return std::nullopt;
    return std::make_pair(r.cells, r.cost);
}

}  // namespace p606aapi
