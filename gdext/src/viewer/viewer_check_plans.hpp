#pragma once

// The plans part of the headless check (spec P6-08 22, checks U0 to U3).
// Called by run_viewer_check on every world whose file holds plans; with
// --expect-plans a world without them fails. The check reads the plans
// through its own PlanIndex (with its own reader and history).

#include "viewer/viewer_check.hpp"
#include "viewer/viewer_check_browser.hpp"

namespace unmapped {

class ViewerScreen;

// U0: the viewer lists a plan for every settlement that ever stood, and the
// part counts of each plan equal its own PlanIndex's; the map view draws
// them with the Plans box on.
// U1: the main capital (the capital of the smallest-id civilization standing
// at E whose plan has a seat plot): hovering a cell whose centre lies on
// the seat plot names "; seat: <civilization name>".
// U2: a ruin plan: hovering a cell inside its footprint names its decay
// word.
// U3: a plan whose districts name two races: its hover lists two races
// after "quarters: " (fails only with --expect-mixed-plan, else reported).
void check_plans(ViewerScreen& screen, const ViewerCheckOptions& options, const CheckExpect& expect);

}  // namespace unmapped
