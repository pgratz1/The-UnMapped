#pragma once

// The window-fit part of the headless check (P6-06a viewer follow-up, checks
// W0 to W2). Called by run_viewer_check last, on every world with a history.
//
// The headless display server has no window, so the check lays the screen
// out at each size with Control::set_size, as run_check_deferred does at the
// project's size; a screen whose minimum size is larger than the size it is
// given grows past it (Control clamps a size to its minimum), which is the
// fault these checks catch.

#include "viewer/viewer_check.hpp"
#include "viewer/viewer_check_browser.hpp"

namespace unmapped {

class ViewerScreen;

// W0: at 1600 x 900 and 1280 x 720, with the Markers toggle and every box on
// (the longest key list), and the right pane on each of its tabs: the screen
// keeps the window's size, and the left pane, the right pane, the year bar
// and each of its controls, the hover line and the status line lie inside
// the window rectangle.
// W1: at each size a ruin's hover (the first ruin marker at E, else the
// first marker) set through hover_cell shows on the hover line: the line is
// visible, inside the window, shows at least one line, and holds the text.
// W2: at 1280 x 720 the left pane is a ScrollContainer whose content is
// taller than it; a mouse-wheel event pushed through the viewport over the
// pane scrolls it and leaves the map's zoom alone, and the same event over
// the map starts a zoom (so the event reaches controls in headless mode).
void check_window_fit(ViewerScreen& screen, const CheckExpect& expect);

}  // namespace unmapped
