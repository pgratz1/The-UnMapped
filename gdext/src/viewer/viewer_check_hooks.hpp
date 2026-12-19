#pragma once

// The quest-hooks part of the headless check (spec P6-07 14, checks Q0 to
// Q4). Called by run_viewer_check on a world with a history when the viewer
// is given --expect-hook or --expect-history loaded. The check reads the
// world's hooks through its own HookIndex (with its own SiteIndex, RoadIndex
// and SpellbookIndex) and compares the viewer's texts and links with it.

#include "viewer/viewer_check.hpp"
#include "viewer/viewer_check_browser.hpp"

namespace unmapped {

class ViewerScreen;

// Q0: key H brings the Hooks tab forward; get_hook_lines lists exactly the
// index's rows, a heading per template with rows in template order, the
// hooks in ascending id, each "<giver> -> <target> at <place> (<year>)"
// (" [floor]" for a floor row); every link resolves (giver and target to
// their entity, the place to its cell), the first hook of each template's
// giver and target followed select their entity and leave the tab in front;
// %HookList shows every line; the tab fills in under 250 ms.
// Q1: the first faction with a hook: its entry ends with "hooks:" and one
// line per hook of HookIndex::of_entity(7, id) in the tab's form.
// Q2: the first hook place that is a site with a glyph at E: its hover holds
// "; hooks: " with the title; a year before E the hover names no hook.
// Q3: the first chronicle of state 2 at a site with a glyph at E: its hover
// holds "; chronicles: <kind word> of <subject> (left)"; the first annals of
// state 1: its settlement's hover holds "(kept)" and its civilization's
// entry ends with "annals: <place> (<x>, <y>), kept" (a cell link); the
// first roll of battles: its order's entry gives "roll of battles: <n> ...".
// Q4: each --expect-hook key has a row.
void check_hooks(ViewerScreen& screen, const ViewerCheckOptions& options, const CheckExpect& expect);

}  // namespace unmapped
