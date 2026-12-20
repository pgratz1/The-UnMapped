#pragma once

// P6-08a 3: the stage `moods`, after `plans`. It writes table land_mood and
// the meta keys of 13.3 from the rows committed in the same run.

#include <string_view>

#include "worldgen/derive/moods.hpp"
#include "worldgen/stages/stage.hpp"

namespace worldgen::stages {

inline constexpr std::string_view MOODS_STAGE = "moods";

// The stages that must have run before moods (3).
inline constexpr std::string_view MOODS_PREREQUISITES[6] = {"history", "routes", "sites", "marks", "rock", "plans"};

void run_moods(StageContext& context);

}  // namespace worldgen::stages
