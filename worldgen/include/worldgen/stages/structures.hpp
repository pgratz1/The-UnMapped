#pragma once

// P6-09 3: the stage `structures`, after `creatures` and before `sky`. It
// writes the nine tables of schema 35 and the 50 meta keys of 17.3 from the
// rows committed in the same run.

#include <string_view>

#include "worldgen/derive/structures.hpp"
#include "worldgen/stages/stage.hpp"

namespace worldgen::stages {

inline constexpr std::string_view STRUCTURES_STAGE = "structures";

void run_structures(StageContext& context);

}  // namespace worldgen::stages
