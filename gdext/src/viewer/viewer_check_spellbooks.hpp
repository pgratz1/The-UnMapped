#pragma once

// The spellbooks part of the headless check (spec P6-06 12, checks C0 to
// C3). Called by run_viewer_check after the prize checks on a world with a
// history. The check reads the world's copies through its own
// SpellbookIndex and SiteIndex and builds the expected texts itself; only
// the words of the codes come from worldgen (copy_place_word,
// copy_state_word).

#include "viewer/viewer_check.hpp"
#include "viewer/viewer_check_browser.hpp"

namespace unmapped {

class ViewerScreen;

// C0: for every figure with a book, its browser entry ends with the book and
// copy lines built from SpellbookIndex (texts and the copies' cell links),
// and the event detail of each book_written gives "copies: <n>".
// C1: the hover of the first written copy (place 1) whose tower or library
// has a glyph at E ends with "; books: <title> (<state word>), ...".
// C2: a tomb whose dungeon goal_type is 3: its hover names the book in the
// dungeon line ("holds <title>") and in the books line ("<title>
// (entombed)").
// C3: a plundered copy in its capital's hover ("<title> (plundered from
// <site name>)"); with --expect-plundered a world without one fails,
// without it the check is reported.
// C4: the first copy left (state 2) at a site of a ruin drawn at E: the
// ruin's hover ends with "; books: <title> (left at <site name>), ...";
// with --expect-ruin-books a world without one fails, without it the check
// is reported.
void check_spellbooks(ViewerScreen& screen, const ViewerCheckOptions& options, const CheckExpect& expect);

}  // namespace unmapped
