#pragma once

// Stage P6-03 routes (spec docs/specs/p6-03-road-network.md 3): the road
// network derived from the stored world after history. It reads the layers
// elevation, water, river, walk_area and region and the rows of tables
// region, region_border, pass, settlement, site, relation, region_control, event,
// event_participant and event_value exactly as written, and writes only the
// table road, its meta.stages entry and meta.routes.trails_untraced (lead
// ruling L-N2), meta.routes.bridge_cells (L-N8), meta.routes.shared_ground (L-N9) and
// meta.routes.ferry_permille (P6-06a 2.7). One thread; rows traced in the fixed order of 9.

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "worldgen/db/writer.hpp"
#include "worldgen/derive/routes.hpp"
#include "worldgen/stages/stage.hpp"

namespace worldgen::stages {

// The stage name recorded in meta.stages (P6-03 3).
inline constexpr std::string_view ROUTES_STAGE = "routes";

// Everything the stage reads (3), as stored. Layers are n * n cells.
struct RoutesWorld {
    std::uint64_t seed = 0;
    std::int32_t n = 0;
    std::int64_t end_year = 0;  // E
    std::span<const std::int64_t> elevation, water, river, walk_area, region;
    std::span<const db::RegionRow> regions;
    std::span<const db::RegionBorderRow> region_borders;
    std::span<const db::PassRow> passes;
    std::span<const db::SettlementRow> settlements;
    std::span<const db::SiteRow> sites;
    std::span<const db::RelationRow> relations;
    std::span<const db::RegionControlRow> region_control;  // L-N7: realm land
    std::span<const db::EventRow> events;
    std::span<const db::EventParticipantRow> event_participants;
    std::span<const db::EventValueRow> event_values;
};

// Counts the stage reports on its progress line (22.2); nothing here is stored.
struct RoutesStats {
    std::int64_t roads = 0, sea_routes = 0, trails = 0, trails_untraced = 0;
    std::int64_t by_tier[5] = {0, 0, 0, 0, 0};  // road rows (kinds 1, 2) by trace (4: ferry, P6-06a)
    std::int64_t roads_whole_map = 0;           // of by_tier[3]: found only at tier 4 (whole map)
    std::int64_t ferries = 0;                   // P6-06a: rows of trace 4
    std::int64_t ferry_cells = 0;               // P6-06a: their crossing cells
    std::int64_t roads_bridged = 0;          // L-N5, L-N8: road rows with at least one bridge water cell
    std::int64_t bridge_cells = 0;           // L-N5, L-N8: water cells (lake or sea) over all road rows
    derive::SmoothStats smooth;              // L-N6: smoothing of roads and trails
};

// Sections 6 to 10: the rows of table road in id order. FatalError on a
// contract violation of the inputs (a 142 or 147 whose roles cannot be
// read, a settlement or site that does not exist).
[[nodiscard]] std::vector<db::RoadTableRow> derive_routes(const RoutesWorld& world, const derive::RoutesTuning& t,
                                                          RoutesStats* stats = nullptr);

// The stage entry point (P1-00 3): derive_routes on the context's inputs,
// then the rows written in id order. FatalError "routes: input precondition:
// no region rows" when history's inputs are absent.
void run_routes(StageContext& context);

}  // namespace worldgen::stages
