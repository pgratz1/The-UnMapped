#pragma once

// Stage P6-04 sites (spec docs/specs/p6-04-sites-dungeon-records.md 3): the
// derived sites, layout seeds, dungeon records and event links derived from
// the stored world after routes. It reads the layers water, walk_area, region
// and elevation, the rows of tables region and pass, the history rows of 2 and
// the road rows exactly as written in the same run (reading S-R9), and writes
// only the tables derived_site, site_layout, dungeon and event_site, its
// meta.stages entry and the meta keys sites.barrow_min_dead and
// sites.fallbacks. One thread; rows in the orders of 5 and 12.1.

#include <string_view>

#include "worldgen/derive/sites.hpp"
#include "worldgen/stages/stage.hpp"

namespace worldgen::stages {

// The stage name recorded in meta.stages (P6-04 3).
inline constexpr std::string_view SITES_STAGE = "sites";

// The SitesInput of the rows of the same run, as the stages sites and
// spellbooks read it (P6-06 audit A3: one place): the seed, map size, end
// year (history_params().span), the region, pass and road rows and the history
// rows of P6-04 2. The four grids (water, walk_area, region, elevation) are
// left empty: a caller that needs them owns the layer values and sets them.
[[nodiscard]] derive::SitesInput sites_input_from(StageContext& context);

// The stage entry point (P1-00 3). FatalError "sites: input precondition: ..."
// when the history or routes of the same run are absent.
void run_sites(StageContext& context);

}  // namespace worldgen::stages
