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
// P6-08c 20: U8 a veiled faerie plan's hover names its veil and draws two
// veil rings; U9 a dwarf plan's hover counts its lots below, a below lot
// row's hover names "; lots below:" and it draws only a light tone and a
// dashed outline; U10 a standing city's hover names its seat, old seat or
// great building; U11 a faerie plan names its trunks; U15 a town without a
// seat names its governing house, guild halls and shops; U16 hill and
// mountain dwarf plans name their form. P6-08b 8.5 [D]: U12 a decay-1 street
// at 10/16; U13 one ruin mark per ruin at C in its ending's colour; U14
// tunnels 2 screen pixels wide at zoom 12 and 48. P6-08c r5: U16 also wants
// the hold's footprint edge in its form's colour; U17 a moved plan with a
// link names ", moved <d> m" and "; link" at its marker cell, draws the link
// as a road (PLAN_LINK_CORE at PLAN_LINK_WIDTH_M with PLAN_LINK_DASH dashes) and its box frames the anchor
// (fails with --expect-link); a steep plan draws its contour rings.
void check_plans(ViewerScreen& screen, const ViewerCheckOptions& options, const CheckExpect& expect);

}  // namespace unmapped
