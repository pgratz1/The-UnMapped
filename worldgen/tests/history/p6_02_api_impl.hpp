#pragma once

// P6-02 integration (docs/specs/p6-02-roads-passes-sea.md r2): the only file of the P6-02 tests that calls the new
// library API. Compiled only with UNMAPPED_P602_API (p6_02_api.hpp). Every name of the library below is the test
// writer's guess from the spec, mapped to the real names at integration (docs/reviews/p6-02-integration-notes.md).

#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "fa_04_api_impl.hpp"
#include "worldgen/history/conflict.hpp"
#include "worldgen/history/digest.hpp"
#include "worldgen/history/roads.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/history_browser.hpp"

namespace p602api {

namespace wh = worldgen::history;

inline std::string world_without_roads(std::uint64_t seed, std::int64_t size, const wd::ContentSet& content,
                                       const std::string& tag) {
    // 19.2 item 14: the history stage with RoadsSubsystem not installed, through FA-01's stage wiring.
    static std::map<std::string, std::string> cache;
    const std::string key = tag + "-" + std::to_string(seed) + "-" + std::to_string(size);
    if (const auto it = cache.find(key); it != cache.end()) return it->second;
    fa01api::impl::Config cfg;
    cfg.roads = false;   // RoadsSubsystem built but neither installed nor set as a view (I0)
    const std::string path = fa01api::impl::generate_with(seed, size, content, "p602-off-" + key + ".db", cfg, "");
    cache[key] = path;
    return path;
}

// The roads tuning of the adapter's map (the fields 6.4's search reads; the rest keep the code defaults).
inline wh::RoadsTuning search_tuning(const std::map<std::string, std::int64_t>& m) {
    wh::RoadsTuning t;
    const auto set = [&](const char* name, std::int64_t& field) {
        if (const auto it = m.find(name); it != m.end()) field = it->second;
    };
    set("road_cost", t.road_cost);
    set("bridge_build", t.bridge_build);
    set("pass_build", t.pass_build);
    set("cut_build", t.cut_build);
    set("cut_max_height", t.cut_max_height);
    set("cuts_max", t.cuts_max);
    set("road_max_borders", t.road_max_borders);
    set("road_max_cost", t.road_max_cost);
    return t;
}

inline Path engine_search(const Search& s) {
    // 6.4 through the library's test seam wh::road_search.
    std::vector<worldgen::db::RegionBorderRow> rows;
    std::int64_t n = 0;
    for (const Border& b : s.borders) {
        worldgen::db::RegionBorderRow r;
        r.a = b.a;
        r.b = b.b;
        r.length_m = b.length_m;
        r.low_dm = b.low_dm;
        r.walk_pairs = b.walk_pairs;
        r.river_pairs = b.river_pairs;
        r.pass_id = b.pass_id;
        rows.push_back(r);
        n = std::max({n, b.a, b.b});
    }
    for (const auto& [r, o] : s.owner) n = std::max(n, r);
    for (const std::int64_t r : s.S) n = std::max(n, r);
    for (const std::int64_t r : s.T) n = std::max(n, r);
    std::vector<std::uint8_t> enterable(static_cast<std::size_t>(n), 0);
    for (std::int64_t r = 1; r <= n; ++r) {
        const auto it = s.owner.find(r);
        const std::int64_t o = it == s.owner.end() ? 0 : it->second;
        enterable[static_cast<std::size_t>(r - 1)] =
            std::find(s.allowed.begin(), s.allowed.end(), o) != s.allowed.end() ? 1 : 0;
    }
    std::vector<std::uint8_t> built(rows.size(), 0);
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const std::pair<std::int64_t, std::int64_t> k{std::min(rows[i].a, rows[i].b), std::max(rows[i].a, rows[i].b)};
        for (const auto& [a, b] : s.built) {
            if (std::pair<std::int64_t, std::int64_t>{std::min(a, b), std::max(a, b)} == k) built[i] = 1;
        }
    }
    std::vector<std::int64_t> S(s.S.begin(), s.S.end()), T(s.T.begin(), s.T.end());
    std::sort(S.begin(), S.end());
    std::sort(T.begin(), T.end());
    wh::PeoplesTuning pt;
    pt.river_border_share_permille = s.river_share;
    const wh::RoadSearch r = wh::road_search(search_tuning(s.tuning), pt, rows, n, enterable, built, S, T);
    Path p;
    p.refused = std::string(r.refused);
    if (r.path) {
        p.regions = r.path->regions;
        p.cost = r.path->cost;
        p.borders = static_cast<std::int64_t>(r.path->borders.size());
        p.bridges = r.path->bridges;
        p.passes = r.path->passes;
        p.cuts = r.path->cuts;
        p.works = p.cuts > 0 ? 3 : p.passes > 0 ? 2 : p.bridges > 0 ? 1 : 0;
    }
    return p;
}
inline std::int64_t engine_quay(std::int64_t N, const std::vector<std::uint8_t>& water, std::int64_t cell,
                                std::int64_t port_radius) {
    return wh::harbour_quay(N, water, cell, port_radius);   // 7.1, -1 when none
}
inline std::vector<std::pair<std::int64_t, std::int64_t>> engine_lanes(std::int64_t N, const std::vector<std::uint8_t>& water,
                                                                       const std::vector<std::uint16_t>& region,
                                                                       std::int64_t quay, std::int64_t sail,
                                                                       const std::vector<std::int64_t>& coastal) {
    // 7.1: coastal as region ids; the library takes a flag per region (index id - 1).
    std::int64_t n = 0;
    for (const std::uint16_t r : region) n = std::max<std::int64_t>(n, r);
    std::vector<std::uint8_t> flags(static_cast<std::size_t>(n), 0);
    for (const std::int64_t c : coastal) {
        if (c >= 1 && c <= n) flags[static_cast<std::size_t>(c - 1)] = 1;
    }
    return wh::lane_list(N, region, water, flags, quay % N, quay / N, sail);
}
inline std::map<std::int64_t, std::vector<Edge>> engine_merge(const std::vector<Edge>& edges) {
    std::vector<wh::OpenEdge> in;   // 5.2
    std::int64_t n = 0;
    for (const Edge& e : edges) {
        in.push_back(wh::OpenEdge{e.u, e.v, e.cost, e.kind, e.event});
        n = std::max({n, e.u, e.v});
    }
    std::map<std::int64_t, std::vector<Edge>> out;
    const std::vector<std::vector<wh::OpenEdge>> merged = wh::merge_open_graph(static_cast<std::size_t>(n), in);
    for (const std::vector<wh::OpenEdge>& list : merged) {
        for (const wh::OpenEdge& e : list) out[e.u].push_back(Edge{e.u, e.v, e.cost, e.kind, e.event});
    }
    return out;
}
inline std::int64_t engine_gate_battle(std::int64_t A, std::int64_t D, std::int64_t def, std::int64_t G, std::int64_t mx,
                                       std::int64_t my, std::int64_t floor) {
    return wh::gate_battle_permille(A, D, def, G, mx, my, floor);   // 9.7, F
}
inline std::int64_t engine_road_opener(std::int64_t motive, std::int64_t telling, bool hewn) {
    return wh::road_opener(motive, telling, hewn);   // L-R12
}
inline std::pair<std::int64_t, std::int64_t> engine_summary_road_caps() {   // L-R13: (SUMMARY_ROADS_PINNED, FIRST)
    return {static_cast<std::int64_t>(wh::SUMMARY_ROADS_PINNED), static_cast<std::int64_t>(wh::SUMMARY_FIRST_ROADS_PINNED)};
}
inline std::int64_t engine_gate_siege(std::int64_t left, std::int64_t garrison, std::int64_t G, std::int64_t floor) {
    return wh::gate_siege_permille(left, garrison, G, floor);   // 9.7, ps
}
inline std::int64_t engine_gate_sack(std::int64_t sack_pm, std::int64_t G, std::int64_t floor) {
    return wh::gate_sack_permille(sack_pm, G, floor);   // 9.7
}
inline std::int64_t engine_gate_value(bool over, std::int64_t G, bool y_won, std::int64_t region, std::int64_t year) {
    return wh::gate_value_of(over, G, !y_won, region, year);   // 9.7's table
}
inline std::vector<std::int64_t> timeline_roads_at(const std::string& path, std::int64_t year) {
    std::vector<std::int64_t> out;
    for (const auto& l : fa04api::impl::loaded(path).timeline.roads_at(year)) out.push_back(l.opened);   // 14.2
    return out;
}
inline bool timeline_border_built_at(const std::string& path, std::int64_t a, std::int64_t b, std::int64_t year) {
    return fa04api::impl::loaded(path).timeline.border_built_at(a, b, year);   // 14.2
}
inline std::vector<std::int64_t> timeline_landmasses_voyaged(const std::string& path, std::int64_t civ, std::int64_t year) {
    return fa04api::impl::loaded(path).timeline.landmasses_voyaged(civ, year);   // 14.2
}
inline std::int64_t browser_group_of_kind(std::int64_t kind) {
    static const wh::EventCatalogue cat = wh::event_catalogue(shipped());
    const wh::KindDef* k = cat.find_id(kind);
    return k == nullptr ? -1 : static_cast<std::int64_t>(worldgen::inspect::event_group(k->key));   // P4-05 4.4
}
inline std::vector<std::string> seam_problems() {
    // 3.3: the seams exist with the spec's shapes (checked at compile time); their behaviour is covered by the rows
    // checks R1 to R13 and the invariants on generated worlds (as FA-04's reading R-T19).
    [[maybe_unused]] void (wh::PeoplesSubsystem::*replace)(std::vector<std::vector<wh::PeoplesNeighbour>>) =
        &wh::PeoplesSubsystem::replace_graph;
    [[maybe_unused]] std::int64_t (wh::RoadsView::*enrich)(std::int64_t) const = &wh::RoadsView::enrich_permille;
    [[maybe_unused]] std::int64_t (wh::RoadsView::*cause)(std::int64_t) const = &wh::RoadsView::enrich_cause;
    [[maybe_unused]] wh::RoadsView::Edge (wh::RoadsView::*edge)(std::int64_t, std::int64_t) const = &wh::RoadsView::edge;
    [[maybe_unused]] std::int64_t (wh::RoadsView::*landing)() const = &wh::RoadsView::landing_defense;
    [[maybe_unused]] std::int64_t (wh::RoadsView::*floor)() const = &wh::RoadsView::gate_floor;
    [[maybe_unused]] std::int64_t (wh::RoadsView::*voyage)(std::int64_t, std::int64_t) const =
        &wh::RoadsView::crossing_voyage;
    return {};
}

}  // namespace p602api
