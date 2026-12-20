#pragma once

// P6-08a 3: the stage `creatures`, after `moods`. It writes the tables
// creature_kind, creature_rule and creature_place and the meta keys of 13.3
// from the rows committed in the same run.

#include <string_view>

#include "worldgen/derive/creatures.hpp"
#include "worldgen/stages/stage.hpp"

namespace worldgen::stages {

inline constexpr std::string_view CREATURES_STAGE = "creatures";

void run_creatures(StageContext& context);

}  // namespace worldgen::stages
