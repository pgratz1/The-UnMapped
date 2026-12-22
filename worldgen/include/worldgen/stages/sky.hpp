#pragma once

// Stage P6-08d sky (spec docs/specs/p6-08d-sky-table.md 3): the season table,
// the order of the tides and the constellations, after creatures and before
// hooks. It reads only the god and race rows of chronology from the same run,
// the tuning derive.sky and the data kind asterism, and writes the tables
// sky_day, sky_tide, sky_constellation, sky_star and sky_line, its
// meta.stages entry and the meta keys of 11.3. One thread.

#include <string_view>

#include "worldgen/derive/sky.hpp"
#include "worldgen/stages/stage.hpp"

namespace worldgen::stages {

// The stage name recorded in meta.stages (P6-08d 3).
inline constexpr std::string_view SKY_STAGE = "sky";

// The stage entry point (P1-00 3). FatalError "sky: ..." when chronology did
// not run in this run, on a missing asterism (6.1) or a separation failure (7).
void run_sky(StageContext& context);

}  // namespace worldgen::stages
