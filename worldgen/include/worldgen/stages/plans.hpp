#pragma once

// Stage P6-08 plans (spec docs/specs/p6-08-settlement-plans.md 3): the
// settlement plans, after rock, the last stage. It reads the history rows,
// the roads, the derived sites, the rock districts and the layers elevation,
// water, river, flow_dir and rock_district of the same run, the tuning
// derive.plans and the data kind plan_kit, and writes only the tables
// plan_kit, site_plan and plan_part, its meta.stages entry and the meta keys
// of 16. Plans are built on the run's threads and written in id order.

#include <string_view>

#include "worldgen/derive/plans.hpp"
#include "worldgen/stages/stage.hpp"

namespace worldgen::stages {

// The stage name recorded in meta.stages (P6-08 3).
inline constexpr std::string_view PLANS_STAGE = "plans";

// The inputs of the plans over the rows and layers of the same run (the
// owner of the spans is the context, which must outlive the result).
[[nodiscard]] derive::PlanInputs plan_inputs_from(StageContext& context);

// The stage entry point (P1-00 3). FatalError "plans: ..." when an input is
// absent, a race has no kit, or a settlement row is out of range.
void run_plans(StageContext& context);

}  // namespace worldgen::stages
