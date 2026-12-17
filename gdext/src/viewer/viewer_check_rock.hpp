#pragma once

// The rock part of the headless check (spec P6-07a 14.3, checks RC0 and
// RC1). Called by run_viewer_check on every world whose file holds rock
// districts; with --expect-rock a world without them fails. The check reads
// the districts through its own RockIndex and the layers through its own
// reader, and draws the expected images itself with the library.

#include "viewer/viewer_check.hpp"
#include "viewer/viewer_check_browser.hpp"

namespace unmapped {

class ViewerScreen;

// RC0: the composites rock and rock_type are listed, each view's image
// equals render_rock_composite of the check's own read pixel for pixel, each
// legend has the six (four) code rows and "district border", and the layer
// rock_district is listed under Terrain.
// RC1: the first rock cell in index order with no marker over it, hovered by
// a mouse motion: its hover ends with
// "; rock: <rock_district_text>" and names its district's character and
// type as RockIndex gives them.
void check_rock(ViewerScreen& screen, const ViewerCheckOptions& options, const CheckExpect& expect);

}  // namespace unmapped
