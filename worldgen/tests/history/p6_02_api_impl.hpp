#pragma once

// P6-02 integration (docs/specs/p6-02-roads-passes-sea.md r2): the only file of the P6-02 tests that calls the new
// library API. Compiled only with UNMAPPED_P602_API (p6_02_api.hpp). Every name of the library below is the test
// writer's guess from the spec, marked GUESS; the engineer adapts this file to the real names and nothing else.

#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "fa_04_api_impl.hpp"
#include "worldgen/history/conflict.hpp"
#include "worldgen/history/roads.hpp"            // GUESS: the subsystem's public header (3.3)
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
    cfg.roads = false;   // GUESS: a Config flag beside `orders`
    const std::string path = fa01api::impl::generate_with(seed, size, content, "p602-off-" + key + ".db", cfg, "");
    cache[key] = path;
    return path;
}

inline Path engine_search(const Search& s) {
    // GUESS: wh::RoadSearchInput / wh::road_path (6.4) as a free function of the roads subsystem.
    wh::RoadSearchInput in;
    for (const Border& b : s.borders) {
        in.borders.push_back(wh::RoadBorder{b.a, b.b, b.length_m, b.low_dm, b.walk_pairs, b.river_pairs, b.pass_id});
    }
    in.owner = s.owner;
    in.allowed = s.allowed;
    in.sources = s.S;
    in.targets = s.T;
    in.built = s.built;
    in.river_share_permille = s.river_share;
    const wh::RoadsTuning t = wh::roads_tuning_from(s.tuning);   // GUESS
    const wh::RoadPath r = wh::road_path(in, t);
    Path p;
    p.refused = std::string(wh::road_refusal_word(r.refused));   // GUESS: "", "none", "zero", "borders", "cost", "cuts"
    p.regions = r.regions;
    p.cost = r.cost;
    p.borders = r.borders;
    p.bridges = r.bridges;
    p.passes = r.passes;
    p.cuts = r.cuts;
    p.works = r.works;
    return p;
}
inline std::int64_t engine_quay(std::int64_t N, const std::vector<std::uint8_t>& water, std::int64_t cell,
                                std::int64_t port_radius) {
    return wh::harbour_quay(N, water, cell, port_radius);   // GUESS (7.1), -1 when none
}
inline std::vector<std::pair<std::int64_t, std::int64_t>> engine_lanes(std::int64_t N, const std::vector<std::uint8_t>& water,
                                                                       const std::vector<std::uint16_t>& region,
                                                                       std::int64_t quay, std::int64_t sail,
                                                                       const std::vector<std::int64_t>& coastal) {
    return wh::lane_list(N, water, region, quay, sail, coastal);   // GUESS (7.1)
}
inline std::map<std::int64_t, std::vector<Edge>> engine_merge(const std::vector<Edge>& edges) {
    std::vector<wh::RoadEdge> in;   // GUESS (5.2)
    for (const Edge& e : edges) in.push_back(wh::RoadEdge{e.u, e.v, e.cost, e.kind, e.event});
    std::map<std::int64_t, std::vector<Edge>> out;
    for (const auto& [u, list] : wh::merge_open_graph(in)) {
        for (const wh::RoadEdge& e : list) out[u].push_back(Edge{u, e.v, e.cost, e.kind, e.event});
    }
    return out;
}
inline std::int64_t engine_gate_battle(std::int64_t A, std::int64_t D, std::int64_t def, std::int64_t G, std::int64_t mx,
                                       std::int64_t my, std::int64_t floor) {
    return wh::gate_battle_permille(A, D, def, G, mx, my, floor);   // GUESS (9.7, F)
}
inline std::int64_t engine_gate_siege(std::int64_t left, std::int64_t garrison, std::int64_t G, std::int64_t floor) {
    return wh::gate_siege_permille(left, garrison, G, floor);   // GUESS (9.7, ps)
}
inline std::int64_t engine_gate_sack(std::int64_t sack_pm, std::int64_t G, std::int64_t floor) {
    return wh::gate_sack_permille(sack_pm, G, floor);   // GUESS (9.7)
}
inline std::int64_t engine_gate_value(bool over, std::int64_t G, bool y_won, std::int64_t region, std::int64_t year) {
    return wh::gate_value_of(over, G, y_won, region, year);   // GUESS (9.7's table)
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
    return static_cast<std::int64_t>(worldgen::inspect::event_kind_group(kind));   // GUESS (P4-05 4.4)
}
inline std::vector<std::string> seam_problems() {
    // 3.3: replace_graph, graph_version, RoadsView and base_graph are engine members with no test entry in the spec;
    // the port's checks R1 to R13 and the invariants on generated worlds stand in (as FA-04's reading R-T19).
    return {"not testable: the seams of 3.3 have no test entry (19.2 item 8 is covered by the rows checks)"};
}

}  // namespace p602api
