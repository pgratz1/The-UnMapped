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
// P6-08b 20: U4 (--expect-lots: must find a standing town with lots) the lot
// count in a standing town's hover equals PlanIndex::lots, and a lot row's
// hover names "; lots: <n> (<race key>)"; U5 a standing town's hover names
// a civic plot; U6 a plot below ground draws no fill, only its outline; U7
// a walled ruin of decay 3 or 4 draws less wall than the same plan drawn at
// decay 0 (plan_part_shapes). U5 to U7 report a missing witness as a note
// (U5 fails with --expect-lots).
void check_plans(ViewerScreen& screen, const ViewerCheckOptions& options, const CheckExpect& expect);

}  // namespace unmapped
