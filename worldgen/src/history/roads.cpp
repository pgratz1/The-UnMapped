// Roads, passes and the sea (spec docs/specs/p6-02-roads-passes-sea.md):
// the subsystem's pass (3.2), the roads (6), their endings (8), working and
// enrichment (9.1, 9.2) and the open graph (5). The sea (7) is in
// roads_sea.cpp.
//
// Determinism: keyed draws only (streams hist.roads.*), every loop over ids
// copied before it or over ordered maps, integer arithmetic only.

#include "worldgen/history/roads.hpp"

#include <algorithm>
#include <limits>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

#include "chance.hpp"
#include "conflict_internal.hpp"
#include "roads_internal.hpp"
#include "worldgen/core/checked.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/data/schema.hpp"
#include "worldgen/history/alliances.hpp"
#include "worldgen/history/conflict.hpp"
#include "worldgen/history/draw.hpp"
#include "worldgen/history/monsters.hpp"
#include "worldgen/history/relations.hpp"

namespace worldgen::history {

using namespace conflict_detail;
using namespace roads_detail;

namespace {

constexpr std::array<Step, 3> STEPS = {Step::t2, Step::t6, Step::q4};
constexpr std::array<std::string_view, 3> STREAM_NAMES = {streams::hist_roads_build, streams::hist_roads_harbour,
                                                          streams::hist_roads_voyage};

constexpr std::int64_t NONE = std::numeric_limits<std::int64_t>::max();

bool river_of(const db::RegionBorderRow& b, const PeoplesTuning& t) {
    return b.length_m > 0 &&
           checked_mul(checked_mul(b.river_pairs, 16), 1000) >= checked_mul(t.river_border_share_permille, b.length_m);
}

// 6.4's arc of border row b: (w, work) with work 0 none, 1 bridge, 2 pass,
// 3 cut; none when there is no arc.
std::optional<std::pair<std::int64_t, int>> arc_of(const db::RegionBorderRow& b, bool in_b, const RoadsTuning& t,
                                                   const PeoplesTuning& pt) {
    if (in_b) {
        return std::pair<std::int64_t, int>{t.road_cost, 0};
    }
    if (b.walk_pairs > 0) {
        return river_of(b, pt) ? std::pair<std::int64_t, int>{t.bridge_build, 1}
                               : std::pair<std::int64_t, int>{t.road_cost, 0};
    }
    if (b.pass_id > 0) {
        return std::pair<std::int64_t, int>{t.pass_build, 2};
    }
    if (b.low_dm <= t.cut_max_height) {
        return std::pair<std::int64_t, int>{t.cut_build, 3};
    }
    return std::nullopt;
}

using Adjacency = std::vector<std::vector<std::pair<std::int64_t, std::size_t>>>;  // index region - 1: (v, row)

Adjacency adjacency_of(std::span<const db::RegionBorderRow> borders, std::int64_t region_count) {
    Adjacency adj(static_cast<std::size_t>(region_count));
    for (std::size_t i = 0; i < borders.size(); ++i) {
        const db::RegionBorderRow& b = borders[i];
        if (b.a < 1 || b.b < 1 || b.a > region_count || b.b > region_count || b.a == b.b) {
            continue;
        }
        adj[static_cast<std::size_t>(b.a - 1)].emplace_back(b.b, i);
        adj[static_cast<std::size_t>(b.b - 1)].emplace_back(b.a, i);
    }
    for (auto& list : adj) {
        std::stable_sort(list.begin(), list.end());
    }
    return adj;
}

// 6.4's refusals, in order; "" when the path stands.
std::string_view refusal_of(const RoadsTuning& t, const RoadPath& path) {
    const std::int64_t nb = static_cast<std::int64_t>(path.borders.size());
    if (nb == 0) {
        return "zero";
    }
    if (nb > t.road_max_borders) {
        return "borders";
    }
    if (path.cost > t.road_max_cost) {
        return "cost";
    }
    if (path.cuts > t.cuts_max) {
        return "cuts";
    }
    return "";
}

// 6.4's search on an adjacency.
std::optional<RoadPath> search_on(const RoadsTuning& t, const PeoplesTuning& pt,
                                  std::span<const db::RegionBorderRow> borders, const Adjacency& adj,
                                  std::span<const std::uint8_t> enterable, std::span<const std::uint8_t> built,
                                  std::span<const std::int64_t> sources, std::span<const std::int64_t> targets,
                                  bool refuse = true) {
    const std::size_t n = adj.size();
    std::vector<std::int64_t> cost(n, NONE), hops(n, NONE), pred(n, NONE);
    std::vector<std::size_t> via(n, 0);
    std::vector<std::uint8_t> settled(n, 0), target(n, 0);
    for (const std::int64_t r : targets) {
        if (r >= 1 && static_cast<std::size_t>(r) <= n) {
            target[static_cast<std::size_t>(r - 1)] = 1;
        }
    }
    std::set<std::tuple<std::int64_t, std::int64_t, std::int64_t>> open;
    for (const std::int64_t s : sources) {
        if (s < 1 || static_cast<std::size_t>(s) > n) {
            continue;
        }
        const std::size_t i = static_cast<std::size_t>(s - 1);
        if (cost[i] != 0) {
            cost[i] = 0;
            hops[i] = 0;
            pred[i] = 0;
            open.emplace(0, 0, s);
        }
    }
    std::int64_t end = 0;
    while (!open.empty()) {
        const auto [cu, bu, u] = *open.begin();
        open.erase(open.begin());
        const std::size_t ui = static_cast<std::size_t>(u - 1);
        if (settled[ui] != 0) {
            continue;
        }
        settled[ui] = 1;
        if (cu > t.road_max_cost) {
            return std::nullopt;  // every later node costs more: refused
        }
        if (target[ui] != 0) {
            end = u;
            break;
        }
        for (const auto& [v, row] : adj[ui]) {
            const std::size_t vi = static_cast<std::size_t>(v - 1);
            if (settled[vi] != 0 || enterable[vi] == 0) {
                continue;
            }
            const auto arc = arc_of(borders[row], built[row] != 0, t, pt);
            if (!arc) {
                continue;
            }
            const std::int64_t cv = checked_add(cu, arc->first);
            const std::int64_t bv = bu + 1;
            if (std::make_tuple(cv, bv, u) < std::make_tuple(cost[vi], hops[vi], pred[vi])) {
                if (cost[vi] != NONE) {
                    open.erase(std::make_tuple(cost[vi], hops[vi], v));
                }
                cost[vi] = cv;
                hops[vi] = bv;
                pred[vi] = u;
                via[vi] = row;
                open.emplace(cv, bv, v);
            }
        }
    }
    if (end == 0) {
        return std::nullopt;
    }
    RoadPath path;
    path.cost = cost[static_cast<std::size_t>(end - 1)];
    for (std::int64_t r = end; r != 0; r = pred[static_cast<std::size_t>(r - 1)]) {
        path.regions.push_back(r);
        if (pred[static_cast<std::size_t>(r - 1)] != 0) {
            path.borders.push_back(via[static_cast<std::size_t>(r - 1)]);
        }
    }
    std::reverse(path.regions.begin(), path.regions.end());
    std::reverse(path.borders.begin(), path.borders.end());
    for (const std::size_t row : path.borders) {
        const auto arc = arc_of(borders[row], built[row] != 0, t, pt);
        switch (arc ? arc->second : 0) {
            case 1: ++path.bridges; break;
            case 2: ++path.passes; break;
            case 3: ++path.cuts; break;
            default: break;
        }
    }
    if (refuse && !refusal_of(t, path).empty()) {
        return std::nullopt;
    }
    return path;
}

std::int64_t floor_pm(std::int64_t a, std::int64_t b) {
    return floor_div(checked_mul(a, b), 1000);
}

}  // namespace

namespace roads_detail {

std::vector<std::int64_t> towns_of(const StepContext& ctx, std::int64_t civ) {
    std::vector<std::int64_t> out;
    const State& state = ctx.state();
    const std::int64_t ns = settlement_count(state);
    for (std::int64_t id = 1; id <= ns; ++id) {
        const Settlement& s = state.settlement(id);
        if (s.owner_civ == civ && standing(s) && ctx.visible(s)) {
            out.push_back(id);
        }
    }
    return out;
}

}  // namespace roads_detail

// --- Data (10.3) -----------------------------------------------------------------------------------

RoadsTuning roads_tuning_from(const data::ContentSet& content) {
    const data::Definition* d = content.find(data::HISTORY_KIND, data::HISTORY_ROADS_ID);
    if (d == nullptr) {
        fail("history: tuning: the content has no definition history.roads");
    }
    const data::Record& r = d->record;
    RoadsTuning t;
    t.enabled = r.get_int("enabled");
    t.road_cost = r.get_int("road_cost");
    t.bridge_build = r.get_int("bridge_build");
    t.pass_build = r.get_int("pass_build");
    t.cut_build = r.get_int("cut_build");
    t.cut_max_height = r.get_int("cut_max_height");
    t.cuts_max = r.get_int("cuts_max");
    t.road_max_borders = r.get_int("road_max_borders");
    t.road_max_cost = r.get_int("road_max_cost");
    t.road_min_disposition = r.get_int("road_min_disposition");
    t.road_full_disposition = r.get_int("road_full_disposition");
    t.road_after_war_years = r.get_int("road_after_war_years");
    t.trade_road_permille = r.get_int("trade_road_permille");
    t.opening_permille = r.get_int("opening_permille");
    t.realm_road_permille = r.get_int("realm_road_permille");
    t.pass_road_permille = r.get_int("pass_road_permille");
    t.realm_road_hops = r.get_int("realm_road_hops");
    t.realm_roads_max = r.get_int("realm_roads_max");
    t.roads_max = r.get_int("roads_max");
    t.idle_years = r.get_int("idle_years");
    t.road_memory = r.get_int("road_memory");
    t.rich_permille = r.get_int("rich_permille");
    t.rich_max_permille = r.get_int("rich_max_permille");
    t.coast_min_cells = r.get_int("coast_min_cells");
    t.sail_cells = r.get_int("sail_cells");
    t.sea_cost = r.get_int("sea_cost");
    t.harbour_permille = r.get_int("harbour_permille");
    t.harbour_alone_permille = r.get_int("harbour_alone_permille");
    t.harbour_trade_permille = r.get_int("harbour_trade_permille");
    t.harbour_kind_min = r.get_int("harbour_kind_min");
    t.harbour_min_years = r.get_int("harbour_min_years");  // L-R14
    t.harbours_max = r.get_int("harbours_max");
    t.voyages_first = r.get_int("voyages_first");
    t.voyage_permille = r.get_int("voyage_permille");
    t.landing_defense = r.get_int("landing_defense");
    t.gate_floor_permille = r.get_int("gate_floor_permille");
    t.harbour_forms.clear();
    for (const data::Value& v : r.get_array("harbour_forms")) {
        t.harbour_forms.push_back(v.as_string());
    }
    return t;
}

std::optional<RoadPath> road_path(const RoadsTuning& tuning, const PeoplesTuning& peoples,
                                  std::span<const db::RegionBorderRow> borders, std::int64_t region_count,
                                  std::span<const std::uint8_t> enterable, std::span<const std::uint8_t> built,
                                  std::span<const std::int64_t> sources, std::span<const std::int64_t> targets) {
    if (static_cast<std::int64_t>(enterable.size()) != region_count || built.size() != borders.size()) {
        fail("history: roads: road_path: enterable or built of the wrong size");
    }
    const Adjacency adj = adjacency_of(borders, region_count);
    return search_on(tuning, peoples, borders, adj, enterable, built, sources, targets);
}

RoadSearch road_search(const RoadsTuning& tuning, const PeoplesTuning& peoples,
                       std::span<const db::RegionBorderRow> borders, std::int64_t region_count,
                       std::span<const std::uint8_t> enterable, std::span<const std::uint8_t> built,
                       std::span<const std::int64_t> sources, std::span<const std::int64_t> targets) {
    if (static_cast<std::int64_t>(enterable.size()) != region_count || built.size() != borders.size()) {
        fail("history: roads: road_search: enterable or built of the wrong size");
    }
    // The search without the limits finds the same first target (the cost
    // bound only stops it early), so the refusal can be named.
    RoadsTuning open = tuning;
    open.road_max_cost = std::numeric_limits<std::int64_t>::max();
    open.road_max_borders = std::numeric_limits<std::int64_t>::max();
    open.cuts_max = std::numeric_limits<std::int64_t>::max();
    const Adjacency adj = adjacency_of(borders, region_count);
    RoadSearch out;
    std::optional<RoadPath> raw = search_on(open, peoples, borders, adj, enterable, built, sources, targets, false);
    if (!raw) {
        out.refused = "none";
        return out;
    }
    out.refused = refusal_of(tuning, *raw);
    out.path = std::move(raw);
    return out;
}

std::vector<std::vector<OpenEdge>> merge_open_graph(std::size_t region_count, std::span<const OpenEdge> edges) {
    // (u - 1) -> v -> (cost, kind, event)
    std::vector<std::map<std::int64_t, std::tuple<std::int64_t, std::int64_t, std::int64_t>>> best(region_count);
    const std::int64_t nr = static_cast<std::int64_t>(region_count);
    for (const OpenEdge& e : edges) {
        if (e.u == e.v || e.u < 1 || e.v < 1 || e.u > nr || e.v > nr) {
            continue;
        }
        for (const auto& [a, b] : {std::pair<std::int64_t, std::int64_t>{e.u, e.v}, {e.v, e.u}}) {
            auto& m = best[static_cast<std::size_t>(a - 1)];
            const std::tuple<std::int64_t, std::int64_t, std::int64_t> k{e.cost, e.kind, e.event};
            const auto it = m.find(b);
            if (it == m.end() || k < it->second) {
                m[b] = k;
            }
        }
    }
    std::vector<std::vector<OpenEdge>> out(region_count);
    for (std::size_t u = 0; u < region_count; ++u) {
        for (const auto& [v, k] : best[u]) {  // ascending v
            out[u].push_back(OpenEdge{static_cast<std::int64_t>(u) + 1, v, std::get<0>(k), std::get<1>(k),
                                      std::get<2>(k)});
        }
    }
    return out;
}

// --- The subsystem ---------------------------------------------------------------------------------

RoadsSubsystem::RoadsSubsystem(PeoplesSubsystem& peoples, const data::ContentSet& content)
    : RoadsSubsystem(peoples, roads_tuning_from(content)) {}

RoadsSubsystem::RoadsSubsystem(PeoplesSubsystem& peoples, RoadsTuning tuning)
    : peoples_(peoples), tuning_(std::move(tuning)) {
    if (tuning_.harbour_forms.empty()) {
        fail("history: roads: harbour_forms is empty");
    }
}

std::span<const Step> RoadsSubsystem::steps() const {
    return STEPS;
}

void RoadsSubsystem::require_seams() const {
    if (conflict_ == nullptr || relations_ == nullptr) {
        fail("history: roads: the conflict and relations seams are not set");
    }
}

void RoadsSubsystem::prepare(const StepContext& ctx) {
    if (prepared_) {
        return;
    }
    prepared_ = true;
    require_seams();
    const HistoryInputs& in = ctx.inputs();
    for (std::size_t i = 0; i < STREAM_NAMES.size(); ++i) {
        keys_[i] = stream_key(in.seed, STREAM_NAMES[i]);
    }
    end_year_ = in.params.span;
    peoples_tuning_ = peoples_.tuning();
    if (ctx.content().find(data::HISTORY_KIND, data::HISTORY_ALLIANCES_ID) != nullptr) {
        trade_hops_ = alliances_tuning_from(ctx.content()).trade_hops;
    }
    for (const db::RaceRow& row : in.races) {
        const data::Definition* d = ctx.content().find(data::RACE_KIND, row.key);
        if (d == nullptr) {
            fail("history: roads: race '" + row.key + "' is not in the content");
        }
        const data::Value* road = d->record.find("road_permille");
        const data::Value* sea = d->record.find("sea_permille");
        race_fields_[row.id] = {road != nullptr ? road->as_int() : 0, sea != nullptr ? sea->as_int() : 0};
        // L-R12: a people whose homes are in the ground (9.7's G > 0) builds dwarven roads in the chronicle.
        const data::Value* gate = d->record.find("gate_defense_permille");
        race_hewn_[row.id] = gate != nullptr && gate->as_int() > 0;
    }
    const std::int64_t nr = static_cast<std::int64_t>(in.regions.size());
    landmass_.assign(static_cast<std::size_t>(nr), 0);
    coastal_.assign(static_cast<std::size_t>(nr), 0);
    for (std::int64_t r = 1; r <= nr; ++r) {
        const db::RegionRow& row = in.regions[static_cast<std::size_t>(r - 1)];
        landmass_[static_cast<std::size_t>(r - 1)] = row.landmass;
        coastal_[static_cast<std::size_t>(r - 1)] =
            row.coast_cells >= tuning_.coast_min_cells && !ctx.geo().region(r).islet ? 1 : 0;
    }
    const PeoplesGeo& g = peoples_.geo();
    n_ = g.map_size();
    region_layer_.assign(g.region_layer().begin(), g.region_layer().end());
    water_layer_.assign(g.water_layer().begin(), g.water_layer().end());
    for (std::size_t i = 0; i < in.region_borders.size(); ++i) {
        const db::RegionBorderRow& b = in.region_borders[i];
        border_of_.emplace(pair_key(b.a, b.b), i);
    }
    for (std::size_t i = 0; i < in.passes.size(); ++i) {
        pass_row_.emplace(in.passes[i].id, i);
    }
    adjacency_ = adjacency_of(in.region_borders, nr);
}

void RoadsSubsystem::run(StepContext& ctx) {
    if (tuning_.enabled == 0) {
        return;  // I0: no road, no harbour, the open graph of 0.43.0
    }
    prepare(ctx);
    // Reading I-12: conflict's reads (dispositions, lying low, wars) need its first step; until then no pass.
    if (!conflict_->prepared()) {
        return;
    }
    scan_events(ctx);
    if (ctx.step() == Step::t6) {
        if (ctx.year() == end_year_ - 1) {  // 3.2: steps 1, 2, 4, 11 of the last year
            harbour_closings(ctx);
            endings(ctx);
            working(ctx);
            rebuild(ctx);
        }
        return;
    }
    closed_pairs_.clear();
    built_this_pass_.clear();
    for (auto& [site, h] : harbours_) {
        (void)site;
        h.fresh = false;
    }
    harbour_closings(ctx);
    endings(ctx);
    landfalls(ctx);
    working(ctx);
    harbours(ctx);
    voyages(ctx);
    trade_roads(ctx);
    opening_roads(ctx);
    realm_roads(ctx);
    pass_roads(ctx);
    rebuild(ctx);
}

// The pair's latest trade_broken (9.1's breaking event), from the events
// appended since the last pass.
void RoadsSubsystem::scan_events(const StepContext& ctx) {
    const std::int64_t last = ctx.last_event_id();
    for (std::int64_t e = event_cursor_ + 1; e <= last; ++e) {
        if (ctx.event_kind(e) == "trade_broken") {
            const std::int64_t a = ctx.event_participant(e, "partner_a");
            const std::int64_t b = ctx.event_participant(e, "partner_b");
            trade_broken_[pair_key(a, b)] = e;
        }
    }
    event_cursor_ = last;
}

// --- Reads -----------------------------------------------------------------------------------------

bool RoadsSubsystem::live(const StepContext& ctx, std::int64_t civ) const {
    if (civ < 1 || civ > civ_count(ctx.state())) {
        return false;
    }
    const Civilization& c = ctx.state().civ(civ);
    return !c.ended_year && ctx.visible(c);
}

bool RoadsSubsystem::free_civ(const StepContext& ctx, std::int64_t civ) const {
    return live(ctx, civ) && !conflict_->lying_low(ctx, civ);
}

bool RoadsSubsystem::budget(const StepContext& ctx, std::int64_t civ, std::int64_t events) const {
    return ctx.step() != Step::q4 || ctx.quiet_events_left(civ) >= events;
}

std::int64_t RoadsSubsystem::over_step(const StepContext& ctx, std::int64_t p) const {
    return ctx.step() == Step::q4 ? std::min<std::int64_t>(1000, checked_mul(p, ctx.years())) : p;
}

std::int64_t RoadsSubsystem::race_road(const StepContext& ctx, std::int64_t civ) const {
    const auto it = race_fields_.find(ctx.state().civ(civ).race);
    return it == race_fields_.end() ? 0 : it->second.first;
}

std::int64_t RoadsSubsystem::race_sea(const StepContext& ctx, std::int64_t civ) const {
    const auto it = race_fields_.find(ctx.state().civ(civ).race);
    return it == race_fields_.end() ? 0 : it->second.second;
}

bool RoadsSubsystem::race_hewn(const StepContext& ctx, std::int64_t civ) const {
    const auto it = race_hewn_.find(ctx.state().civ(civ).race);
    return it != race_hewn_.end() && it->second;
}

// Lead ruling L-R12: the 142's value `opener` (0 to 10), which picks the sentence's opener and verb. Motive 1
// (trade): telling 0, 1, 2, or 3 + telling mod 2 for a hewn builder; motive 2: 5, hewn 6; motive 3: 7, hewn 8;
// motive 4: 9, hewn 10.
std::int64_t road_opener(std::int64_t motive, std::int64_t telling, bool hewn) noexcept {
    if (motive == 1) {
        return hewn ? 3 + telling % 2 : telling;
    }
    return 2 * motive + 1 + (hewn ? 1 : 0);
}

std::int64_t RoadsSubsystem::landmass(std::int64_t region) const {
    if (region < 1 || static_cast<std::size_t>(region) > landmass_.size()) {
        return 0;
    }
    return landmass_[static_cast<std::size_t>(region - 1)];
}

// 2: H(c), the landmass of the capital's region (reading I-6: the home
// region when the realm has no capital).
std::int64_t RoadsSubsystem::home_landmass(const StepContext& ctx, std::int64_t civ) const {
    const Civilization& c = ctx.state().civ(civ);
    const std::int64_t r = c.capital != 0 ? ctx.state().settlement(c.capital).region : c.home_region;
    return landmass(r);
}

// The realms other than `except`, alive and visible, that hold a region on
// `mass`, ascending.
std::vector<std::int64_t> RoadsSubsystem::realms_on(const StepContext& ctx, std::int64_t mass,
                                                    std::int64_t except) const {
    std::set<std::int64_t> out;
    const std::int64_t nr = static_cast<std::int64_t>(landmass_.size());
    for (std::int64_t r = 1; r <= nr; ++r) {
        if (landmass_[static_cast<std::size_t>(r - 1)] != mass) {
            continue;
        }
        const std::int64_t o = ctx.state().region(r).owner;
        if (o != 0 && o != except && live(ctx, o)) {
            out.insert(o);
        }
    }
    return {out.begin(), out.end()};
}

std::int64_t RoadsSubsystem::warmth(const StepContext& ctx, std::int64_t x, std::int64_t y) const {
    const std::int64_t d = conflict_->disposition_of(ctx, x, y);
    const std::int64_t span = tuning_.road_full_disposition - tuning_.road_min_disposition;
    if (span <= 0) {
        return d >= tuning_.road_full_disposition ? 1000 : 0;
    }
    return std::clamp<std::int64_t>(floor_div(checked_mul(d - tuning_.road_min_disposition, 1000), span), 0, 1000);
}

std::int64_t RoadsSubsystem::band_of(const StepContext& ctx, std::int64_t x, std::int64_t y) const {
    const std::int64_t rx = ctx.state().civ(x).race;
    const std::int64_t ry = ctx.state().civ(y).race;
    return rx == ry ? 2 : relations_->band(rx, ry);
}

bool RoadsSubsystem::met_pair(const StepContext& ctx, std::int64_t x, std::int64_t y) const {
    const std::int64_t rx = ctx.state().civ(x).race;
    const std::int64_t ry = ctx.state().civ(y).race;
    return rx == ry || relations_->met(rx, ry);
}

bool RoadsSubsystem::lately_at_war(const StepContext& ctx, std::int64_t x, std::int64_t y) const {
    if (conflict_->at_war(x, y)) {
        return true;
    }
    const auto lp = conflict_->last_peace(x, y);
    return lp && lp->first > ctx.year() - tuning_.road_after_war_years;
}

std::int64_t RoadsSubsystem::trade_event(const StepContext& ctx, std::int64_t x, std::int64_t y) const {
    const auto& rel = ctx.state().relations();
    const auto it = rel.find(symmetric_relation(x, y, "trade"));
    return it == rel.end() ? 0 : it->second.event;
}

// The event of an open war relation between x and y (either way), 0 none.
std::int64_t RoadsSubsystem::war_event(const StepContext& ctx, std::int64_t x, std::int64_t y) const {
    const auto& rel = ctx.state().relations();
    std::int64_t best = 0;
    for (const auto& key : {civ_relation(x, y, "war"), civ_relation(y, x, "war")}) {
        const auto it = rel.find(key);
        if (it != rel.end() && (best == 0 || it->second.event < best)) {
            best = it->second.event;
        }
    }
    return best;
}

bool RoadsSubsystem::has_route(std::int64_t x, std::int64_t y) const {
    for (const auto& [e, r] : routes_) {
        (void)e;
        if (r.partner != 0 && pair_key(r.builder, r.partner) == pair_key(x, y)) {
            return true;
        }
    }
    return false;
}

std::int64_t RoadsSubsystem::open_roads(std::int64_t civ) const {
    std::int64_t n = 0;
    for (const auto& [e, r] : routes_) {
        (void)e;
        n += r.way == 1 && (r.builder == civ || r.partner == civ) ? 1 : 0;
    }
    return n;
}

std::int64_t RoadsSubsystem::open_realm_roads(std::int64_t civ) const {
    std::int64_t n = 0;
    for (const auto& [e, r] : routes_) {
        (void)e;
        n += r.way == 1 && r.motive == 3 && r.builder == civ ? 1 : 0;
    }
    return n;
}

std::int64_t RoadsSubsystem::open_harbours(std::int64_t civ) const {
    std::int64_t n = 0;
    for (const auto& [site, h] : harbours_) {
        (void)site;
        n += h.civ == civ ? 1 : 0;
    }
    return n;
}

// P5-04 6.2's presence: regions owned and regions of standing visible settlements, ascending.
std::vector<std::int64_t> RoadsSubsystem::presence(const StepContext& ctx, std::int64_t civ) const {
    std::set<std::int64_t> out;
    const std::int64_t nr = static_cast<std::int64_t>(landmass_.size());
    for (std::int64_t r = 1; r <= nr; ++r) {
        if (ctx.state().region(r).owner == civ) {
            out.insert(r);
        }
    }
    for (const std::int64_t s : towns_of(ctx, civ)) {
        out.insert(ctx.state().settlement(s).region);
    }
    return {out.begin(), out.end()};
}

// 6.3: the regions within trade_hops of x's presence over the open graph.
const std::vector<std::uint8_t>& RoadsSubsystem::trade_reach(const StepContext& ctx, std::int64_t x) {
    auto it = reach_cache_.find(x);
    if (it != reach_cache_.end()) {
        return it->second;
    }
    const PeoplesGeo& g = peoples_.geo();
    const std::size_t nr = landmass_.size();
    std::vector<std::int64_t> dist(nr, -1);
    std::vector<std::int64_t> queue;
    for (const std::int64_t r : presence(ctx, x)) {
        dist[static_cast<std::size_t>(r - 1)] = 0;
        queue.push_back(r);
    }
    for (std::size_t head = 0; head < queue.size(); ++head) {
        const std::int64_t u = queue[head];
        const std::int64_t du = dist[static_cast<std::size_t>(u - 1)];
        if (du >= trade_hops_) {
            continue;
        }
        for (const PeoplesNeighbour& v : g.neighbours(u)) {
            std::int64_t& dv = dist[static_cast<std::size_t>(v.region - 1)];
            if (dv < 0) {
                dv = du + 1;
                queue.push_back(v.region);
            }
        }
    }
    std::vector<std::uint8_t> in(nr, 0);
    for (std::size_t i = 0; i < nr; ++i) {
        in[i] = dist[i] >= 0 ? 1 : 0;
    }
    return reach_cache_.emplace(x, std::move(in)).first->second;
}

bool RoadsSubsystem::in_trade_reach(const StepContext& ctx, std::int64_t x, std::int64_t y) {
    if (trade_hops_ < 0) {
        return false;
    }
    const std::vector<std::uint8_t>& in = trade_reach(ctx, x);
    for (const std::int64_t r : presence(ctx, y)) {
        if (in[static_cast<std::size_t>(r - 1)] != 0) {
            return true;
        }
    }
    return false;
}

// 6.4 Ends: c's standing visible settlement in `region` with the largest
// population, then the smaller id; 0 none.
std::int64_t RoadsSubsystem::largest_town(const StepContext& ctx, std::int64_t civ, std::int64_t region) const {
    std::int64_t best = 0;
    for (const std::int64_t s : towns_of(ctx, civ)) {
        const Settlement& t = ctx.state().settlement(s);
        if (t.region == region && (best == 0 || t.population > ctx.state().settlement(best).population)) {
            best = s;
        }
    }
    return best;
}

void RoadsSubsystem::key_closed(std::int64_t x, std::int64_t y) {
    if (x != 0 && y != 0) {
        closed_pairs_.insert(pair_key(x, y));
    }
}

bool RoadsSubsystem::closed_now(std::int64_t x, std::int64_t y) const {
    return closed_pairs_.count(pair_key(x, y)) != 0;
}

// --- RoadsView -------------------------------------------------------------------------------------

std::int64_t RoadsSubsystem::enrich_permille(std::int64_t settlement) const {
    const auto it = enrich_.find(settlement);
    return it == enrich_.end() ? 0 : it->second;
}

std::int64_t RoadsSubsystem::enrich_cause(std::int64_t settlement) const {
    const auto it = enrich_cause_.find(settlement);
    return it == enrich_cause_.end() ? 0 : it->second;
}

RoadsView::Edge RoadsSubsystem::edge(std::int64_t u, std::int64_t v) const {
    if (u < 1 || static_cast<std::size_t>(u) > edges_.size()) {
        return {};
    }
    const auto& list = edges_[static_cast<std::size_t>(u - 1)];
    const auto it = std::lower_bound(list.begin(), list.end(), v,
                                     [](const std::pair<std::int64_t, Edge>& a, std::int64_t b) { return a.first < b; });
    return it != list.end() && it->first == v ? it->second : Edge{};
}

std::int64_t RoadsSubsystem::crossing_voyage(std::int64_t region_a, std::int64_t region_b) const {
    const std::int64_t la = landmass(region_a);
    const std::int64_t lb = landmass(region_b);
    for (const Voyage& v : voyages_) {  // ascending event id
        if ((v.from_landmass == la && v.landmass == lb) || (v.from_landmass == lb && v.landmass == la)) {
            return v.event;
        }
    }
    for (const Voyage& v : voyages_) {
        if (v.landmass == la || v.landmass == lb) {
            return v.event;
        }
    }
    return 0;
}

// --- 6.4 the land path and the building ------------------------------------------------------------

std::optional<RoadPath> RoadsSubsystem::search(const StepContext& ctx, std::int64_t builder, std::int64_t partner,
                                               std::span<const std::int64_t> sources,
                                               std::span<const std::int64_t> targets) const {
    const std::size_t nr = landmass_.size();
    std::vector<std::uint8_t> enter(nr, 0);
    for (std::size_t i = 0; i < nr; ++i) {
        const std::int64_t o = ctx.state().region(static_cast<std::int64_t>(i) + 1).owner;
        enter[i] = o == 0 || o == builder || (partner != 0 && o == partner) ? 1 : 0;
    }
    const std::vector<db::RegionBorderRow>& rows = ctx.inputs().region_borders;
    std::vector<std::uint8_t> in_b(rows.size(), 0);
    for (const auto& [row, e] : built_) {
        (void)e;
        in_b[row] = 1;
    }
    return search_on(tuning_, peoples_tuning_, rows, adjacency_, enter, in_b, sources, targets);
}

// The number of 143s a path writes.
std::int64_t RoadsSubsystem::new_passes(const StepContext& ctx, const RoadPath& path) const {
    std::int64_t n = 0;
    for (const std::size_t row : path.borders) {
        const db::RegionBorderRow& b = ctx.inputs().region_borders[row];
        n += built_.count(row) == 0 && b.walk_pairs == 0 && b.pass_id > 0 ? 1 : 0;
    }
    return n;
}

bool RoadsSubsystem::build(StepContext& ctx, const Candidate& c, const RoadPath& path, std::int64_t from,
                           std::int64_t to) {
    State& state = ctx.state();
    const RelationKey key{static_cast<std::int64_t>(EntityType::settlement), from,
                          static_cast<std::int64_t>(EntityType::settlement), to, "road"};
    if (from == 0 || to == 0 || from == to || state.relations().count(key) != 0 ||
        !budget(ctx, c.builder, new_passes(ctx, path) + 1)) {
        ++stats_.refused;
        return false;
    }
    const std::int64_t y = ctx.year();
    const std::vector<db::RegionBorderRow>& rows = ctx.inputs().region_borders;
    // 1. the 143s.
    std::vector<std::int64_t> passes;
    std::vector<std::pair<std::size_t, std::int64_t>> pass_events;
    for (const std::size_t row : path.borders) {
        const db::RegionBorderRow& b = rows[row];
        if (built_.count(row) != 0 || b.walk_pairs != 0 || b.pass_id <= 0) {
            continue;
        }
        std::int64_t capped = 0;
        std::int64_t region = std::min(b.a, b.b);
        if (const auto it = pass_row_.find(b.pass_id); it != pass_row_.end()) {
            const db::PassRow& p = ctx.inputs().passes[it->second];
            capped = p.capped;
            if (p.col_x >= 0 && p.col_y >= 0 && p.col_x < n_ && p.col_y < n_) {
                const std::int64_t at = region_layer_[static_cast<std::size_t>(p.col_y * n_ + p.col_x)];
                if (at == b.a || at == b.b) {
                    region = at;
                }
            }
        }
        EventSpec e = point_event(ctx, "pass_improved", region, 0);
        e.participants = {civ_role("builder", c.builder),
                          Participant{"region", EntityType::region, std::min(b.a, b.b)},
                          Participant{"region", EntityType::region, std::max(b.a, b.b)}};
        e.values = {b.pass_id, capped, (b.pass_id + y) % 3};
        e.causes = {c.cause};
        const std::int64_t ev = ctx.append(e);
        passes.push_back(ev);
        pass_events.emplace_back(row, ev);
        ++stats_.passes_improved;
    }
    // 2. the 142.
    const Settlement& town = state.settlement(from);
    EventSpec e = point_event(ctx, "road_built", town.region, from);
    e.participants.push_back(civ_role("builder", c.builder));
    if (c.motive <= 2) {
        e.participants.push_back(civ_role("partner", c.partner));
    }
    e.participants.push_back(Participant{"from", EntityType::settlement, from});
    e.participants.push_back(Participant{"to", EntityType::settlement, to});
    for (const std::int64_t r : path.regions) {
        e.participants.push_back(Participant{"region", EntityType::region, r});
    }
    const std::int64_t works = path.cuts > 0 ? 3 : path.passes > 0 ? 2 : path.bridges > 0 ? 1 : 0;
    const std::int64_t telling = (from + y) % 3;
    e.values = {c.motive, static_cast<std::int64_t>(path.borders.size()), path.bridges, path.passes, path.cuts, works,
                telling, road_opener(c.motive, telling, race_hewn(ctx, c.builder))};
    std::vector<std::int64_t> causes = passes;
    causes.push_back(c.cause);
    std::stable_sort(causes.begin(), causes.end());
    causes.erase(std::unique(causes.begin(), causes.end()), causes.end());
    e.causes = causes;
    const std::int64_t ev = ctx.append(e);
    // 3. B.
    for (const std::size_t row : path.borders) {
        if (built_.count(row) != 0) {
            continue;
        }
        std::int64_t by = ev;
        for (const auto& [r, pe] : pass_events) {
            if (r == row) {
                by = pe;
            }
        }
        built_.emplace(row, by);
    }
    stats_.cuts += path.cuts;
    stats_.bridges += path.bridges;
    // 4, 5.
    state.open_relation(key, ev);
    Route route;
    route.opened = ev;
    route.year = y;
    route.way = 1;
    route.motive = c.motive;
    route.builder = c.builder;
    route.partner = c.motive <= 2 ? c.partner : 0;
    route.from = from;
    route.to = to;
    route.path = path.regions;
    if (c.motive == 2 && trade_event(ctx, c.builder, c.partner) == 0) {
        route.idle_year = y;  // 6.4 item 5: idle from the 142 until trade opens
        route.idle_event = ev;
    }
    routes_.emplace(ev, std::move(route));
    built_this_pass_.insert(c.builder);
    ++stats_.roads_by_motive[static_cast<std::size_t>(c.motive - 1)];
    // 6.
    if (c.motive <= 2) {
        relations_->credit(state.civ(c.builder).race, state.civ(c.partner).race, tuning_.road_memory, ev);
    }
    return true;
}

bool RoadsSubsystem::try_land(StepContext& ctx, const Candidate& c) {
    const std::vector<std::int64_t> mine = towns_of(ctx, c.builder);
    const std::vector<std::int64_t> theirs = towns_of(ctx, c.partner);
    std::set<std::int64_t> s, t;
    for (const std::int64_t id : mine) {
        s.insert(ctx.state().settlement(id).region);
    }
    for (const std::int64_t id : theirs) {
        t.insert(ctx.state().settlement(id).region);
    }
    const std::vector<std::int64_t> sources(s.begin(), s.end());
    const std::vector<std::int64_t> targets(t.begin(), t.end());
    const std::optional<RoadPath> path = search(ctx, c.builder, c.partner, sources, targets);
    if (!path) {
        ++stats_.refused;
        return false;
    }
    const std::int64_t from = largest_town(ctx, c.builder, path->regions.front());
    const std::int64_t to = largest_town(ctx, c.partner, path->regions.back());
    return build(ctx, c, *path, from, to);
}

// 6.1: the cause of an opening road.
std::int64_t RoadsSubsystem::opening_cause(const StepContext& ctx, std::int64_t x, std::int64_t y) const {
    const Civilization& cx = ctx.state().civ(x);
    const Civilization& cy = ctx.state().civ(y);
    if (cx.race != cy.race) {
        return relations_->met_event(cx.race, cy.race);
    }
    const bool x_younger = std::make_pair(cx.founded_year, x) > std::make_pair(cy.founded_year, y);
    return x_younger ? cx.founding_event : cy.founding_event;
}

// 6.2 (and 7.4 through try_sea).
void RoadsSubsystem::trade_roads(StepContext& ctx) {
    std::vector<std::pair<std::int64_t, std::int64_t>> pairs;
    const auto civ_type = static_cast<std::int64_t>(EntityType::civilization);
    for (const auto& [key, rel] : ctx.state().relations()) {
        (void)rel;
        if (key.kind == "trade" && key.a_type == civ_type && key.b_type == civ_type) {
            pairs.push_back(pair_key(key.a_id, key.b_id));
        }
    }
    std::stable_sort(pairs.begin(), pairs.end());
    pairs.erase(std::unique(pairs.begin(), pairs.end()), pairs.end());
    for (const auto& [x, y] : pairs) {
        if (!free_civ(ctx, x) || !free_civ(ctx, y) ||
            conflict_->disposition_of(ctx, x, y) < tuning_.road_min_disposition || band_of(ctx, x, y) < 1 ||
            conflict_->at_war(x, y) || has_route(x, y) || closed_now(x, y)) {
            continue;
        }
        const std::int64_t rx = race_road(ctx, x);
        const std::int64_t ry = race_road(ctx, y);
        const std::int64_t b = ry > rx ? y : x;  // the keener: larger road_permille, then the smaller id
        const std::int64_t p_ = b == x ? y : x;
        if (built_this_pass_.count(b) != 0 || open_roads(b) >= tuning_.roads_max ||
            open_roads(p_) >= tuning_.roads_max) {
            continue;
        }
        const std::int64_t p =
            over_step(ctx, floor_pm(floor_pm(tuning_.trade_road_permille, race_road(ctx, b)), warmth(ctx, x, y)));
        if (p <= 0 || !budget(ctx, b, 1)) {
            continue;
        }
        ++stats_.draws;
        if (!chance_pm(ctx.draw(keys_[BUILD], word(x), word(y), 1), p)) {
            continue;
        }
        const Candidate c{1, b, p_, trade_event(ctx, x, y)};
        if (!try_land(ctx, c)) {
            (void)try_sea(ctx, c);
        }
    }
}

// 6.3.
void RoadsSubsystem::opening_roads(StepContext& ctx) {
    const std::int64_t nc = civ_count(ctx.state());
    reach_cache_.clear();
    for (std::int64_t x = 1; x <= nc; ++x) {
        if (!free_civ(ctx, x) || race_road(ctx, x) <= 0 || built_this_pass_.count(x) != 0 ||
            open_roads(x) >= tuning_.roads_max) {
            continue;
        }
        for (std::int64_t y = 1; y <= nc; ++y) {
            if (y == x || !free_civ(ctx, y) || open_roads(y) >= tuning_.roads_max) {
                continue;
            }
            if (!met_pair(ctx, x, y) || conflict_->disposition_of(ctx, x, y) < tuning_.road_min_disposition ||
                band_of(ctx, x, y) < 1 || lately_at_war(ctx, x, y) || trade_event(ctx, x, y) != 0 ||
                has_route(x, y) || closed_now(x, y) || in_trade_reach(ctx, x, y)) {
                continue;
            }
            const std::int64_t cause = opening_cause(ctx, x, y);
            const std::int64_t p =
                over_step(ctx, floor_pm(floor_pm(tuning_.opening_permille, race_road(ctx, x)), warmth(ctx, x, y)));
            if (p <= 0 || cause == 0 || !budget(ctx, x, 1)) {
                continue;
            }
            ++stats_.draws;
            if (!chance_pm(ctx.draw(keys_[BUILD], word(x), word(y), 2), p)) {
                continue;
            }
            if (try_land(ctx, Candidate{2, x, y, cause})) {
                break;
            }
        }
    }
}

// 6.5.
void RoadsSubsystem::realm_roads(StepContext& ctx) {
    const std::int64_t nc = civ_count(ctx.state());
    for (std::int64_t c = 1; c <= nc; ++c) {
        if (!free_civ(ctx, c) || race_road(ctx, c) <= 0 || built_this_pass_.count(c) != 0 ||
            open_roads(c) >= tuning_.roads_max || open_realm_roads(c) >= tuning_.realm_roads_max) {
            continue;
        }
        const std::int64_t cap = ctx.state().civ(c).capital;
        if (cap == 0) {
            continue;
        }
        const std::int64_t cap_region = ctx.state().settlement(cap).region;
        std::set<std::int64_t> served;
        for (const auto& [e, r] : routes_) {
            (void)e;
            if (r.way == 1 && r.builder == c) {
                served.insert(r.to);
            }
        }
        const std::vector<std::int64_t> hops = peoples_.geo().hops(cap_region);  // a copy (6.9)
        std::int64_t u = 0;
        std::tuple<std::int64_t, std::int64_t, std::int64_t> best{-1, -1, 0};
        for (const std::int64_t s : towns_of(ctx, c)) {
            if (s == cap || served.count(s) != 0) {
                continue;
            }
            const Settlement& t = ctx.state().settlement(s);
            const std::int64_t h = hops[static_cast<std::size_t>(t.region - 1)];
            const std::tuple<std::int64_t, std::int64_t, std::int64_t> k{h < 0 ? NONE : h, t.population, -s};
            if (u == 0 || k > best) {
                best = k;
                u = s;
            }
        }
        if (u == 0 || !(std::get<0>(best) == NONE || std::get<0>(best) > tuning_.realm_road_hops)) {
            continue;
        }
        const Settlement& far = ctx.state().settlement(u);
        const std::int64_t cause = std::max(far.founding_event, ctx.state().region(far.region).owner_event);
        const std::int64_t p = over_step(ctx, floor_pm(tuning_.realm_road_permille, race_road(ctx, c)));
        if (p <= 0 || cause == 0 || !budget(ctx, c, 1)) {
            continue;
        }
        ++stats_.draws;
        if (!chance_pm(ctx.draw(keys_[BUILD], word(c), word(u), 3), p)) {
            continue;
        }
        const std::vector<std::int64_t> sources{cap_region};
        const std::vector<std::int64_t> targets{far.region};
        const std::optional<RoadPath> path = search(ctx, c, 0, sources, targets);
        if (!path) {
            ++stats_.refused;
            continue;
        }
        (void)build(ctx, Candidate{3, c, 0, cause}, *path, cap, u);
    }
}

// 6.6.
void RoadsSubsystem::pass_roads(StepContext& ctx) {
    const std::int64_t nc = civ_count(ctx.state());
    const std::vector<db::RegionBorderRow>& rows = ctx.inputs().region_borders;
    for (std::int64_t c = 1; c <= nc; ++c) {
        if (!free_civ(ctx, c) || race_road(ctx, c) <= 0 || built_this_pass_.count(c) != 0 ||
            open_roads(c) >= tuning_.roads_max) {
            continue;
        }
        std::optional<std::size_t> found;
        std::int64_t from = 0, to = 0;
        for (const auto& [ab, row] : border_of_) {  // (a, b) order
            const db::RegionBorderRow& b = rows[row];
            if (b.walk_pairs != 0 || b.pass_id <= 0 || built_.count(row) != 0) {
                continue;
            }
            if (ctx.state().region(ab.first).owner != c || ctx.state().region(ab.second).owner != c) {
                continue;
            }
            const std::int64_t f = largest_town(ctx, c, ab.first);
            const std::int64_t t = largest_town(ctx, c, ab.second);
            if (f != 0 && t != 0) {
                found = row;
                from = f;
                to = t;
                break;
            }
        }
        if (!found) {
            continue;
        }
        const db::RegionBorderRow& b = rows[*found];
        const std::int64_t cause =
            std::max(ctx.state().region(b.a).owner_event, ctx.state().region(b.b).owner_event);
        const std::int64_t p = over_step(ctx, floor_pm(tuning_.pass_road_permille, race_road(ctx, c)));
        if (p <= 0 || cause == 0 || !budget(ctx, c, 1)) {
            continue;
        }
        ++stats_.draws;
        if (!chance_pm(ctx.draw(keys_[BUILD], word(c), word(b.pass_id), 4), p)) {
            continue;
        }
        RoadPath path;
        path.regions = {std::min(b.a, b.b), std::max(b.a, b.b)};
        path.borders = {*found};
        path.cost = tuning_.pass_build;
        path.passes = 1;
        (void)build(ctx, Candidate{4, c, 0, cause}, path, from, to);
    }
}

// --- 8 endings --------------------------------------------------------------------------------------

void RoadsSubsystem::endings(StepContext& ctx) {
    std::vector<std::int64_t> ids;
    for (const auto& [e, r] : routes_) {
        (void)r;
        ids.push_back(e);
    }
    const State& state = ctx.state();
    for (const std::int64_t id : ids) {
        const Route& r = routes_.at(id);
        std::int64_t reason = -1, breaking = 0;
        const Civilization& cb = state.civ(r.builder);
        if (cb.ended_year) {
            reason = 2;
            breaking = cb.ending_event;
        } else if (r.partner != 0 && state.civ(r.partner).ended_year) {
            reason = 2;
            breaking = state.civ(r.partner).ending_event;
        }
        if (reason < 0) {
            for (const std::int64_t s : {r.from, r.to}) {
                if (!standing(state.settlement(s))) {
                    reason = 0;
                    breaking = state.settlement(s).ruin_event;
                    break;
                }
            }
        }
        if (reason < 0 && r.way == 2) {
            for (const std::int64_t site : {r.from_site, r.to_site}) {
                if (const auto it = harbour_ended_.find(site); it != harbour_ended_.end()) {
                    reason = 0;
                    breaking = it->second;
                    break;
                }
            }
        }
        if (reason < 0) {
            const std::int64_t to_owner = r.partner != 0 ? r.partner : r.builder;
            if (state.settlement(r.from).owner_civ != r.builder) {
                reason = 1;
                breaking = state.settlement(r.from).owner_event;
            } else if (state.settlement(r.to).owner_civ != to_owner) {
                reason = 1;
                breaking = state.settlement(r.to).owner_event;
            }
        }
        if (reason < 0 && (r.way == 2 || r.motive <= 2) && r.idle_year >= 0 &&
            ctx.year() - r.idle_year >= tuning_.idle_years) {
            reason = 3;
            breaking = r.idle_event;
        }
        if (reason < 0) {
            continue;
        }
        // Reading I-7: the engine charges the first civilization participant, the builder.
        if (!budget(ctx, r.builder, 1)) {
            continue;  // waits (the route has stopped working already, 9.1)
        }
        close_route(ctx, id, reason, breaking);
    }
}

void RoadsSubsystem::close_route(StepContext& ctx, std::int64_t opened, std::int64_t reason, std::int64_t breaking) {
    const Route r = routes_.at(opened);
    const Settlement& town = ctx.state().settlement(r.from);
    EventSpec e = point_event(ctx, "road_abandoned", town.region, r.from);
    e.participants.push_back(civ_role("builder", r.builder));
    if (r.partner != 0) {
        e.participants.push_back(civ_role("partner", r.partner));
    }
    e.participants.push_back(Participant{"from", EntityType::settlement, r.from});
    e.participants.push_back(Participant{"to", EntityType::settlement, r.to});
    e.values = {reason, r.way, ctx.year() - r.year, (r.from + ctx.year()) % 3};
    const std::int64_t next = ctx.last_event_id() + 1;
    e.causes = {r.opened};
    if (breaking > 0 && breaking != r.opened && breaking < next) {
        e.causes.push_back(breaking);
        std::stable_sort(e.causes.begin(), e.causes.end());
    }
    const std::int64_t ev = ctx.append(e);
    const RelationKey key = r.way == 1
                                ? RelationKey{static_cast<std::int64_t>(EntityType::settlement), r.from,
                                              static_cast<std::int64_t>(EntityType::settlement), r.to, "road"}
                                : RelationKey{static_cast<std::int64_t>(EntityType::site), r.from_site,
                                              static_cast<std::int64_t>(EntityType::site), r.to_site, "sea_route"};
    ctx.state().close_relation(key, ev);
    key_closed(r.builder, r.partner);
    routes_.erase(opened);
    ++stats_.abandoned_by_reason[static_cast<std::size_t>(reason)];
}

// --- 9.1, 9.2 working and enrichment ---------------------------------------------------------------

void RoadsSubsystem::working(StepContext& ctx) {
    const State& state = ctx.state();
    std::map<std::int64_t, std::int64_t> count;
    enrich_cause_.clear();
    for (auto& [id, r] : routes_) {
        if (r.way == 1 && r.motive > 2) {
            continue;
        }
        const std::int64_t x = r.builder, y = r.partner;
        std::int64_t breaking = 0;
        bool works = true;
        if (trade_event(ctx, x, y) == 0) {
            works = false;
            const auto it = trade_broken_.find(pair_key(x, y));
            breaking = r.motive == 2 && (it == trade_broken_.end() || it->second < r.opened) ? r.opened
                       : it != trade_broken_.end()                                           ? it->second
                                                                                             : r.opened;
        } else if (conflict_->at_war(x, y)) {
            works = false;
            breaking = war_event(ctx, x, y);
        } else {
            for (const std::int64_t reg : r.path) {
                const std::int64_t o = state.region(reg).owner;
                if (o != 0 && o != x && o != y && (conflict_->at_war(o, x) || conflict_->at_war(o, y))) {
                    works = false;
                    breaking = state.region(reg).owner_event;
                    break;
                }
            }
        }
        if (works) {
            const Settlement& f = state.settlement(r.from);
            const Settlement& t = state.settlement(r.to);
            if (!standing(f) || !standing(t) || f.owner_civ != x || t.owner_civ != y) {
                works = false;
                breaking = !standing(f) ? f.ruin_event : !standing(t) ? t.ruin_event
                           : f.owner_civ != x                       ? f.owner_event
                                                                    : t.owner_event;
            } else if (r.way == 2 && (harbours_.count(r.from_site) == 0 || harbours_.count(r.to_site) == 0)) {
                works = false;
                breaking = r.opened;
            }
        }
        if (works) {
            r.idle_year = -1;
            r.idle_event = 0;
            for (const std::int64_t s : {r.from, r.to}) {
                ++count[s];
                const auto it = enrich_cause_.find(s);
                if (it == enrich_cause_.end() || id < it->second) {
                    enrich_cause_[s] = id;
                }
            }
        } else if (r.idle_year < 0) {
            r.idle_year = ctx.year();
            r.idle_event = breaking != 0 ? breaking : r.opened;
        }
    }
    enrich_.clear();
    for (const auto& [s, w] : count) {
        enrich_[s] = std::min(tuning_.rich_max_permille, checked_mul(tuning_.rich_permille, w));
    }
}

// --- 5.2 the open graph ----------------------------------------------------------------------------

void RoadsSubsystem::rebuild(StepContext& ctx) {
    const std::size_t nr = landmass_.size();
    std::vector<OpenEdge> offered;
    const auto offer = [&](std::int64_t u, std::int64_t v, std::int64_t cost, std::int64_t kind, std::int64_t event) {
        offered.push_back(OpenEdge{u, v, cost, kind, event});
    };
    const std::vector<db::RegionBorderRow>& rows = ctx.inputs().region_borders;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const db::RegionBorderRow& b = rows[i];
        if (const auto it = built_.find(i); it != built_.end()) {
            offer(b.a, b.b, tuning_.road_cost, 0, it->second);
        } else if (const std::optional<std::int64_t> c = border_cost(b, peoples_tuning_)) {
            offer(b.a, b.b, *c, 0, 0);
        }
    }
    for (const auto& [id, r] : routes_) {
        if (r.way == 1) {
            offer(r.path.front(), r.path.back(), tuning_.road_cost, 1, id);
        } else {
            offer(harbours_.count(r.from_site) != 0 ? harbours_.at(r.from_site).region : 0,
                  harbours_.count(r.to_site) != 0 ? harbours_.at(r.to_site).region : 0, tuning_.sea_cost, 2, id);
        }
    }
    for (const auto& [site, h] : harbours_) {
        (void)site;
        const std::int64_t home = landmass(h.region);
        for (const auto& [c, reach] : h.lanes) {
            (void)reach;
            const std::int64_t l = landmass(c);
            if (l == home) {
                continue;
            }
            if (const auto it = voyaged_.find({h.civ, l}); it != voyaged_.end()) {
                offer(h.region, c, tuning_.sea_cost, 3, it->second.event);
            }
        }
    }
    const std::vector<std::vector<OpenEdge>> merged = merge_open_graph(nr, offered);
    std::vector<std::vector<PeoplesNeighbour>> graph(nr);
    edges_.assign(nr, {});
    for (std::size_t u = 0; u < nr; ++u) {
        for (const OpenEdge& e : merged[u]) {
            graph[u].push_back(PeoplesNeighbour{e.v, e.cost});
            edges_[u].emplace_back(e.v, Edge{e.kind, e.event});
        }
    }
    const std::vector<std::vector<PeoplesNeighbour>>& now = peoples_.geo().open_graph();
    bool same = now.size() == graph.size();
    for (std::size_t u = 0; same && u < nr; ++u) {
        const auto& a = now[u];
        const auto& b = graph[u];
        same = a.size() == b.size() &&
               std::equal(a.begin(), a.end(), b.begin(), [](const PeoplesNeighbour& p, const PeoplesNeighbour& q) {
                   return p.region == q.region && p.cost == q.cost;
               });
    }
    if (!same) {
        peoples_.replace_graph(std::move(graph));
        ++stats_.graph_rebuilds;
    }
}

}  // namespace worldgen::history
