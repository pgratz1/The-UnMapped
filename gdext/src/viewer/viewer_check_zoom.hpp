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
// is drawn with the case and core widths (pixels) of route_widths at zoom 4
// and 12 (wider at 12),
// its drawn core passes within half a cell of its middle cell's centre,
// and two of its cells spread apart in proportion to the zoom. Z2: a
// standing settlement's glyph has the same size on screen at zoom 12 and 24
// and is hit at its centre at both. Z3: at zoom 12 the pointer on the road
// line names the road, and on a trail cell between two dots names the
// trail. Z8 (P6-05b round 2): at zoom 16 the road's core is at least 3 px
// in a case at least 2 px wider, other routes at least 2 px.
void check_lines_by_zoom(ViewerScreen& screen, const CheckExpect& expect);

// P6-05b, the smooth map by zoom, on the territory view (called by
// check_lines_by_zoom). Z4: no river line below VECTOR_ZOOM; at zoom 4 and
// MAX_ZOOM a line on a river stroke's middle point, of river_width_px at
// each zoom (twice the class's base width at MAX_ZOOM). Z5: the tiles are smooth tiles, the shader shows the raster below
// VECTOR_ZOOM and the smooth map at 4 and MAX_ZOOM, and the smooth image
// keeps none of the raster's black border cells on land. Z6: at MAX_ZOOM a
// cell is at least a quarter of the view's height and the hover names the
// cell under the pointer at its centre and near two corners. Z7:
// set_screen_space_routes(false) gives per-cell tiles and no lines; true
// brings the smooth map back.
void check_smooth_map(ViewerScreen& screen, const CheckExpect& expect);

}  // namespace unmapped
