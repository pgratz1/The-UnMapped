#pragma once

// Stage P6-07a rock (spec docs/specs/p6-07a-rock-character.md 3): the rock
// districts, after hooks, the last stage. It reads the layers elevation,
// water and ore of the same run and the tuning derive.rock, and writes only
// the layer rock_district, the table rock_district, its meta.stages entry
// and the meta keys of 9.3. The cell pass runs in row blocks on the run's
// threads; the rows on one thread in ascending id.

#include <string_view>

#include "worldgen/stages/stage.hpp"

namespace worldgen::stages {

// The stage name recorded in meta.stages (P6-07a 3).
inline constexpr std::string_view ROCK_STAGE = "rock";
// 9.2: the layer (u16, layer id 20).
inline constexpr std::string_view ROCK_DISTRICT_LAYER = "rock_district";

// The stage entry point (P1-00 3). FatalError "rock: ..." when an input
// layer is absent or has the wrong type or size.
void run_rock(StageContext& context);

}  // namespace worldgen::stages
