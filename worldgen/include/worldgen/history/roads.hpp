#pragma once

// Roads, passes and the sea (spec docs/specs/p6-02-roads-passes-sea.md): a
// realm builds a road between its towns and a trading partner's (or a met
// realm's out of trade reach, its own far town, or across a pass it holds),
// improving the passes, bridging the rivers and cutting through the steep
// borders on its way; a road joins its two ends as open-graph neighbours. A
// coastal realm builds a harbour (a site of kind 10), sends voyages to the
// coasts of other land masses in sailing range (lanes), founds colonies
// there (landfalls) and opens sea routes with trading partners. Trade that
// runs over a road or a sea route enriches both end towns.
//
// RoadsSubsystem runs in steps T2, T6 (the last year only) and Q4 between
// peoples and conflict (3.1). Keyed draws only (streams hist.roads.*);
// integer arithmetic only; members hold ids. It changes State only through
// open_relation and close_relation (kinds road and sea_route); harbours are
// opened and ended through the monsters' site seams; the open graph is
// swapped through PeoplesSubsystem::replace_graph.

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/data/content.hpp"
#include "worldgen/history/engine.hpp"
#include "worldgen/history/peoples.hpp"

namespace worldgen::history {

class ConflictSubsystem;
class MonstersSubsystem;
class RelationsSubsystem;

// 3.3: what peoples, conflict and relations read of the roads. With no view
// set every reader behaves as at 0.43.0 (I0).
class RoadsView {
public:
    virtual ~RoadsView() = default;
    // Edge kinds of the open graph (5.1): 0 border, 1 road, 2 sea route, 3 lane.
    struct Edge {
        std::int64_t kind = 0;
        std::int64_t event = 0;  // 5.3: the event that built it, 0 for a plain border
    };
    // 9.2: e(s) as the last roads pass left it; the opening event (142 or
    // 147) of the oldest working route at s, 0 none.
    [[nodiscard]] virtual std::int64_t enrich_permille(std::int64_t settlement) const = 0;
    [[nodiscard]] virtual std::int64_t enrich_cause(std::int64_t settlement) const = 0;
    // 5.2: the kind and event of the open-graph edge (u, v); {0, 0} when
    // none is recorded (a plain border, or before the first rebuild).
    [[nodiscard]] virtual Edge edge(std::int64_t u, std::int64_t v) const = 0;
    [[nodiscard]] virtual std::int64_t landing_defense() const = 0;
    [[nodiscard]] virtual std::int64_t gate_floor() const = 0;
    // 9.5: the voyage cause of a meeting across water between regions
    // region_a and region_b, 0 none.
    [[nodiscard]] virtual std::int64_t crossing_voyage(std::int64_t region_a, std::int64_t region_b) const = 0;
};

// Definition history.roads (10.3), field for field. The defaults are the
// code default of a hand-made tuning: nothing happens (I0).
struct RoadsTuning {
    std::int64_t enabled = 0;
    std::int64_t road_cost = 1, bridge_build = 3, pass_build = 4, cut_build = 8, cut_max_height = 0;
    std::int64_t cuts_max = 0, road_max_borders = 1, road_max_cost = 1;
    std::int64_t road_min_disposition = 0, road_full_disposition = 1, road_after_war_years = 0;
    std::int64_t trade_road_permille = 0, opening_permille = 0, realm_road_permille = 0, pass_road_permille = 0;
    std::int64_t realm_road_hops = 1, realm_roads_max = 0, roads_max = 0, idle_years = 1, road_memory = 0;
    std::int64_t rich_permille = 0, rich_max_permille = 0;
    std::int64_t coast_min_cells = 1, sail_cells = 1, sea_cost = 1;
    std::int64_t harbour_permille = 0, harbour_alone_permille = 0, harbour_trade_permille = 0;
    std::int64_t harbour_kind_min = 2, harbour_min_years = 0, harbours_max = 0, voyages_first = 0, voyage_permille = 0;
    std::int64_t landing_defense = 0, gate_floor_permille = 0;
    std::vector<std::string> harbour_forms{"{settlement} Harbour"};

    friend bool operator==(const RoadsTuning&, const RoadsTuning&) = default;
};

// The loaded tuning. FatalError "history: tuning: the content has no
// definition history.roads" when absent.
[[nodiscard]] RoadsTuning roads_tuning_from(const data::ContentSet& content);

// Lead ruling L-R12: the value `opener` of a 142 from its motive (1 to 4), its
// telling (0 to 2) and whether the builder's race has gate_defense_permille > 0
// (hewn). A pure function (test seam).
[[nodiscard]] std::int64_t road_opener(std::int64_t motive, std::int64_t telling, bool hewn) noexcept;

// 7.1: the lane list of a quay (q_x, q_y) on an N x N map with the given
// region and water layers (index y N + x) and the coastal flag per region
// (index id - 1): (C, reach(C)) ascending C, C != the quay's region. A pure
// function (test seam).
[[nodiscard]] std::vector<std::pair<std::int64_t, std::int64_t>> lane_list(
    std::int64_t n, std::span<const std::uint16_t> region_layer, std::span<const std::uint8_t> water_layer,
    std::span<const std::uint8_t> coastal, std::int64_t qx, std::int64_t qy, std::int64_t sail_cells);

// 7.1: the quay of a settlement at `cell` (index y N + x) on an N x N map:
// among land cells (water 0) with an ocean cell among their 8 neighbours,
// within Chebyshev distance port_radius + 1, the one of smallest (distance,
// cell index); -1 when none. A pure function (test seam; quay_of uses it).
[[nodiscard]] std::int64_t harbour_quay(std::int64_t n, std::span<const std::uint8_t> water_layer, std::int64_t cell,
                                        std::int64_t port_radius);

// 5.1, 5.2: one edge (u, v, cost, kind, event) and the merge of step 11:
// every edge in both directions, one per ordered pair, the smallest (cost,
// kind, event); the lists index u - 1, ascending v. Edges with u = v or an
// id outside 1 to region_count are dropped. A pure function (test seam;
// rebuild uses it).
struct OpenEdge {
    std::int64_t u = 0, v = 0, cost = 0, kind = 0, event = 0;
    friend bool operator==(const OpenEdge&, const OpenEdge&) = default;
};
[[nodiscard]] std::vector<std::vector<OpenEdge>> merge_open_graph(std::size_t region_count,
                                                                  std::span<const OpenEdge> edges);

// 6.4: the land path search on hand-made rows (test seam). `enterable`
// (index region id - 1, 1 may be entered), `built` (index into borders, 1
// in B), sources and targets ascending region ids. The path's regions in
// order and the border row of each step, or none when refused.
struct RoadPath {
    std::vector<std::int64_t> regions;
    std::vector<std::size_t> borders;  // index into the border rows, one per step
    std::int64_t cost = 0;
    std::int64_t bridges = 0, passes = 0, cuts = 0;  // works on borders not in B
};
[[nodiscard]] std::optional<RoadPath> road_path(const RoadsTuning& tuning, const PeoplesTuning& peoples,
                                                std::span<const db::RegionBorderRow> borders,
                                                std::int64_t region_count, std::span<const std::uint8_t> enterable,
                                                std::span<const std::uint8_t> built,
                                                std::span<const std::int64_t> sources,
                                                std::span<const std::int64_t> targets);

// 6.4 with the refusal named (test seam): the path found without the limits
// (none when no target is reached); `refused` "" when it stands, else "none",
// "zero", "borders", "cost" or "cuts", tested in that order.
struct RoadSearch {
    std::optional<RoadPath> path;
    std::string_view refused;
};
[[nodiscard]] RoadSearch road_search(const RoadsTuning& tuning, const PeoplesTuning& peoples,
                                     std::span<const db::RegionBorderRow> borders, std::int64_t region_count,
                                     std::span<const std::uint8_t> enterable, std::span<const std::uint8_t> built,
                                     std::span<const std::int64_t> sources, std::span<const std::int64_t> targets);

// Counts for the calibration sweep and the report: not stored in the world.
struct RoadsStats {
    std::array<std::int64_t, 4> roads_by_motive{};  // index motive - 1
    std::int64_t passes_improved = 0, cuts = 0, bridges = 0;
    std::int64_t harbours = 0, voyages = 0, landfalls = 0, sea_routes = 0;
    std::array<std::int64_t, 4> abandoned_by_reason{};
    std::int64_t draws = 0, refused = 0, graph_rebuilds = 0;
};

class RoadsSubsystem final : public Subsystem, public RoadsView {
public:
    RoadsSubsystem(PeoplesSubsystem& peoples, const data::ContentSet& content);
    // Test seam: a hand-made tuning.
    RoadsSubsystem(PeoplesSubsystem& peoples, RoadsTuning tuning);
    RoadsSubsystem(const RoadsSubsystem&) = delete;
    RoadsSubsystem& operator=(const RoadsSubsystem&) = delete;

    // 3.3: set once by the stage. Conflict and relations are required when
    // the roads are enabled (fatal at the first pass without them); without
    // sites no harbour is built.
    void set_conflict(const ConflictSubsystem* conflict) noexcept { conflict_ = conflict; }
    void set_relations(RelationsSubsystem* relations) noexcept { relations_ = relations; }
    void set_sites(MonstersSubsystem* monsters) noexcept { sites_ = monsters; }

    [[nodiscard]] std::span<const Step> steps() const override;  // T2, T6, Q4
    void run(StepContext& context) override;

    // RoadsView (3.3).
    [[nodiscard]] std::int64_t enrich_permille(std::int64_t settlement) const override;
    [[nodiscard]] std::int64_t enrich_cause(std::int64_t settlement) const override;
    [[nodiscard]] Edge edge(std::int64_t u, std::int64_t v) const override;
    [[nodiscard]] std::int64_t landing_defense() const override { return tuning_.landing_defense; }
    [[nodiscard]] std::int64_t gate_floor() const override { return tuning_.gate_floor_permille; }
    [[nodiscard]] std::int64_t crossing_voyage(std::int64_t region_a, std::int64_t region_b) const override;

    [[nodiscard]] const RoadsTuning& tuning() const noexcept { return tuning_; }
    [[nodiscard]] const RoadsStats& stats() const noexcept { return stats_; }
    // Inspection (tests): the built borders (index into the border rows ->
    // the event that first put each in B), the open routes by opening event.
    [[nodiscard]] const std::map<std::size_t, std::int64_t>& built() const noexcept { return built_; }

    // An open road or sea route (6.4 item 5, 7.4).
    struct Route {
        std::int64_t opened = 0, year = 0;
        std::int64_t way = 1;     // 1 road, 2 sea route
        std::int64_t motive = 0;  // 1 to 4 for a road, 0 for a sea route
        std::int64_t builder = 0, partner = 0, from = 0, to = 0;
        std::int64_t from_site = 0, to_site = 0;  // sea route harbours
        std::vector<std::int64_t> path;           // road regions
        std::int64_t idle_year = -1, idle_event = 0;  // 9.1: the idle spell, -1 working
    };
    [[nodiscard]] const std::map<std::int64_t, Route>& routes() const noexcept { return routes_; }

private:
    struct Harbour {
        std::int64_t site = 0, civ = 0, town = 0, region = 0, x = 0, y = 0, event = 0;
        std::vector<std::pair<std::int64_t, std::int64_t>> lanes;  // Λ(q)
        bool fresh = false;  // opened in this pass
    };
    struct Voyage {
        std::int64_t event = 0, site = 0, civ = 0, from_landmass = 0, landmass = 0;
    };
    struct Candidate {
        std::int64_t motive = 0, builder = 0, partner = 0, cause = 0;
    };

    void prepare(const StepContext& context);
    void require_seams() const;
    void scan_events(const StepContext& context);
    [[nodiscard]] bool live(const StepContext& context, std::int64_t civ) const;      // alive and visible
    [[nodiscard]] bool free_civ(const StepContext& context, std::int64_t civ) const;  // and not lying low
    // In Q4: quiet_events_left(civ) >= events; always true in T steps.
    [[nodiscard]] bool budget(const StepContext& context, std::int64_t civ, std::int64_t events) const;
    [[nodiscard]] std::int64_t over_step(const StepContext& context, std::int64_t p) const;
    [[nodiscard]] std::int64_t race_road(const StepContext& context, std::int64_t civ) const;
    [[nodiscard]] std::int64_t race_sea(const StepContext& context, std::int64_t civ) const;
    [[nodiscard]] bool race_hewn(const StepContext& context, std::int64_t civ) const;
    [[nodiscard]] std::int64_t landmass(std::int64_t region) const;
    [[nodiscard]] std::int64_t home_landmass(const StepContext& context, std::int64_t civ) const;
    [[nodiscard]] std::vector<std::int64_t> realms_on(const StepContext& context, std::int64_t mass,
                                                      std::int64_t except) const;
    [[nodiscard]] std::int64_t warmth(const StepContext& context, std::int64_t x, std::int64_t y) const;
    [[nodiscard]] std::int64_t band_of(const StepContext& context, std::int64_t x, std::int64_t y) const;
    [[nodiscard]] bool met_pair(const StepContext& context, std::int64_t x, std::int64_t y) const;
    [[nodiscard]] bool lately_at_war(const StepContext& context, std::int64_t x, std::int64_t y) const;
    [[nodiscard]] std::int64_t trade_event(const StepContext& context, std::int64_t x, std::int64_t y) const;
    [[nodiscard]] std::int64_t war_event(const StepContext& context, std::int64_t x, std::int64_t y) const;
    [[nodiscard]] bool has_route(std::int64_t x, std::int64_t y) const;  // an open route with a partner
    [[nodiscard]] std::int64_t open_roads(std::int64_t civ) const;
    [[nodiscard]] std::int64_t open_realm_roads(std::int64_t civ) const;
    [[nodiscard]] std::int64_t open_harbours(std::int64_t civ) const;
    [[nodiscard]] const std::vector<std::uint8_t>& trade_reach(const StepContext& context, std::int64_t x);
    [[nodiscard]] bool in_trade_reach(const StepContext& context, std::int64_t x, std::int64_t y);
    [[nodiscard]] std::vector<std::int64_t> presence(const StepContext& context, std::int64_t civ) const;
    [[nodiscard]] std::int64_t largest_town(const StepContext& context, std::int64_t civ, std::int64_t region) const;
    void key_closed(std::int64_t x, std::int64_t y);
    [[nodiscard]] bool closed_now(std::int64_t x, std::int64_t y) const;

    // 6.
    [[nodiscard]] std::optional<RoadPath> search(const StepContext& context, std::int64_t builder,
                                                 std::int64_t partner, std::span<const std::int64_t> sources,
                                                 std::span<const std::int64_t> targets) const;
    [[nodiscard]] std::int64_t new_passes(const StepContext& context, const RoadPath& path) const;
    bool build(StepContext& context, const Candidate& c, const RoadPath& path, std::int64_t from, std::int64_t to);
    [[nodiscard]] std::int64_t opening_cause(const StepContext& context, std::int64_t x, std::int64_t y) const;
    bool try_land(StepContext& context, const Candidate& c);
    void trade_roads(StepContext& context);
    void opening_roads(StepContext& context);
    void realm_roads(StepContext& context);
    void pass_roads(StepContext& context);
    // 7 (roads_sea.cpp).
    [[nodiscard]] std::optional<std::pair<std::int64_t, std::int64_t>> quay_of(const StepContext& context,
                                                                               std::int64_t settlement) const;
    [[nodiscard]] const std::vector<std::pair<std::int64_t, std::int64_t>>& lanes_of(std::int64_t qx,
                                                                                   std::int64_t qy);
    struct HarbourMotive {
        std::int64_t motive = 0, factor = 0, cause = 0;
    };
    [[nodiscard]] HarbourMotive harbour_motive(const StepContext& context, std::int64_t c, std::int64_t t,
                                               const std::vector<std::pair<std::int64_t, std::int64_t>>& lanes,
                                               bool alone) const;
    void harbour_closings(StepContext& context);
    void harbours(StepContext& context);
    void voyages(StepContext& context);
    void landfalls(StepContext& context);
    bool try_sea(StepContext& context, const Candidate& c);
    // 8, 9, 5.
    void endings(StepContext& context);
    void close_route(StepContext& context, std::int64_t opened, std::int64_t reason, std::int64_t breaking);
    void working(StepContext& context);
    void rebuild(StepContext& context);

    PeoplesSubsystem& peoples_;
    RoadsTuning tuning_;
    const ConflictSubsystem* conflict_ = nullptr;
    RelationsSubsystem* relations_ = nullptr;
    MonstersSubsystem* sites_ = nullptr;

    bool prepared_ = false;
    std::array<std::uint64_t, 3> keys_{};
    std::int64_t end_year_ = 0;
    std::int64_t n_ = 0;
    std::int64_t trade_hops_ = -1;  // history.alliances.trade_hops
    PeoplesTuning peoples_tuning_;
    std::map<std::int64_t, std::pair<std::int64_t, std::int64_t>> race_fields_;  // race -> (road, sea)
    std::map<std::int64_t, bool> race_hewn_;  // race -> gate_defense_permille > 0 (L-R12)
    std::vector<std::int64_t> landmass_;    // index region - 1
    std::vector<std::uint8_t> coastal_;     // index region - 1
    std::vector<std::uint16_t> region_layer_;
    std::vector<std::uint8_t> water_layer_;
    std::map<std::pair<std::int64_t, std::int64_t>, std::size_t> border_of_;  // (min, max) -> border row
    std::map<std::int64_t, std::size_t> pass_row_;  // pass id -> index into inputs.passes
    std::vector<std::vector<std::pair<std::int64_t, std::size_t>>> adjacency_;  // index region - 1: (v, row)
    std::int64_t event_cursor_ = 0;
    std::map<std::pair<std::int64_t, std::int64_t>, std::int64_t> trade_broken_;  // pair -> latest 73

    std::map<std::size_t, std::int64_t> built_;     // B: border row -> its event
    std::map<std::int64_t, Route> routes_;          // open roads and sea routes, by opening event
    std::map<std::int64_t, Harbour> harbours_;      // open harbours by site
    std::map<std::int64_t, std::int64_t> harbour_ended_;  // ended harbour site -> its breaking event
    std::set<std::int64_t> harbour_towns_;          // every settlement that ever had a harbour
    std::map<std::int64_t, std::vector<std::pair<std::int64_t, std::int64_t>>> lane_cache_;  // quay cell -> lanes
    std::map<std::pair<std::int64_t, std::int64_t>, Voyage> voyaged_;  // (civ, landmass) -> its first voyage
    std::vector<Voyage> voyages_;                    // every 145, by event id
    std::map<std::pair<std::int64_t, std::int64_t>, std::int64_t> founded_on_;  // (civ, landmass) -> settlements
    std::int64_t landfall_cursor_ = 0;
    std::vector<std::int64_t> landfall_waiting_;     // settlements whose landfall waits for budget
    std::set<std::pair<std::int64_t, std::int64_t>> closed_pairs_;  // pairs whose route closed in this pass
    std::set<std::int64_t> built_this_pass_;         // builders of this pass
    std::map<std::int64_t, std::vector<std::uint8_t>> reach_cache_;  // 6.3, per pass
    std::map<std::int64_t, std::int64_t> enrich_;    // settlement -> e(s)
    std::map<std::int64_t, std::int64_t> enrich_cause_;  // settlement -> oldest working route's event
    std::vector<std::vector<std::pair<std::int64_t, Edge>>> edges_;  // index u - 1: (v, edge) ascending v
    RoadsStats stats_;
};

}  // namespace worldgen::history
