#pragma once

// Stage P6-09b matter (spec docs/specs/p6-09b-great-matter.md 3): the
// twentieth and last stage, after hooks. It reads the committed history and
// derived rows through the StageContext, takes no random draw and no seed,
// and writes the tables matter_kind, matter, matter_place, matter_actor,
// matter_event, matter_key, matter_dungeon, matter_hook and (P6-09e, schema
// 38) matter_side, matter_ending, matter_link and matter_rumour, and the 72
// meta keys matter.* of P6-09e 15.3. FatalError "matter: input precondition: no region
// rows" when the world has no region.

#include <string_view>

#include "worldgen/derive/matter.hpp"
#include "worldgen/stages/stage.hpp"

namespace worldgen::stages {

inline constexpr std::string_view MATTER_STAGE = "matter";

void run_matter(StageContext& context);

}  // namespace worldgen::stages
