#pragma once

// Stage P6-05 marks (spec docs/specs/p6-05-land-marks.md 3): the land marks
// derived from the frozen history after sites. It reads the layer region,
// the rows of table region, the history rows of 2 and the derived sites
// (battlefields) exactly as written in the same run, and writes only the
// table land_mark, its meta.stages entry and the meta keys marks.<field>.
// One thread; no random draw; rows in the order of 5.

#include <string_view>

#include "worldgen/stages/stage.hpp"

namespace worldgen::stages {

// The stage name recorded in meta.stages (P6-05 3).
inline constexpr std::string_view MARKS_STAGE = "marks";

// The stage entry point (P1-00 3). FatalError "marks: input precondition:
// ..." when the history, routes or sites of the same run are absent.
void run_marks(StageContext& context);

}  // namespace worldgen::stages
