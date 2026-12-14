#pragma once

// The lines-by-zoom part of the headless check (P6-05a, checks Z0 to Z3).
// Called by run_viewer_check after the route checks on a world whose
// present has a road, a trail and a standing settlement.

#include "viewer/viewer_check_browser.hpp"

namespace unmapped {

class ViewerScreen;

// Z0: below VECTOR_ZOOM the tiles show the route overlay and nothing is
// drawn in screen space; at or above it the tiles leave out exactly the
// overlay's cells, screen-space strokes are drawn, and get_shown_image is
// the same raster at both zooms. Z1: the first longest road at the present
// is drawn with the same case and core widths (pixels) at zoom 4 and 12,
// its drawn core passes within half a cell of its middle cell's centre,
// and two of its cells spread apart in proportion to the zoom. Z2: a
// standing settlement's glyph has the same size on screen at zoom 12 and 24
// and is hit at its centre at both. Z3: at zoom 12 the pointer on the road
// line names the road, and on a trail cell between two dots names the
// trail.
void check_lines_by_zoom(ViewerScreen& screen, const CheckExpect& expect);

}  // namespace unmapped
