#pragma once

// The great-matter part of the headless check (spec P6-09b 18, checks GM-V0
// to GM-V3). Run on every world whose viewer read a MatterIndex, and with
// --expect-matter, --expect-lesser-matter or --expect-history loaded. The
// check reads the matters through its own MatterIndex (load_matter_index,
// with its own history, SiteIndex and StructureIndex for the names and the
// owners) and compares the viewer's texts and links with it.

#include "viewer/viewer_check.hpp"
#include "viewer/viewer_check_browser.hpp"

namespace unmapped {

class ViewerScreen;

// GM-V0: key H brings the Hooks tab forward; ViewerModel::get_matter_lines
// is the block of matter 1: "The great matter: <title>", "<label>; <state
// word>", then "actors:", "places:", "keys:" and "great dungeons:" lines
// that list exactly the index's rows in their order, each name a link that
// resolves (an actor to its entry, a place to its cell, an artifact key to
// its entry, a key's place to its cell, its holder to the realm, a great
// dungeon to its owner's cell; a free one reads "<site> (free)"); then one
// "Lesser: <title> (<label>)" line per lesser matter, a link "matter<rank>"
// that shows its block (state, actors, places) and folds it again; %HookList
// shows every line above the hooks; every hook line ends with the tags of
// matter_hook (" [great matter]", " [lesser <rank>]") and no other line has
// one; the first actor of matter 1 with an entry: its entry holds "great
// matter: <actor word> in <title>".
// GM-V1: the heart's hover at E holds "; great matter: heart" and a year
// before E does not; the Great matter box is off at the start with no ring;
// key G turns it on and the map draws one ring per place of matter 1, the
// heart's last with radius 2 round the heart's cell; no ring a year before
// E; key G again turns it off.
// GM-V2: every matter_dungeon row: its owner's hover at E holds "; great
// dungeon: <tie word>".
// GM-V3: each --expect-matter <kind key> is the kind of matter 1, each
// --expect-lesser-matter <kind key> the kind of some lesser matter.
// P6-09e 19 (docs/reviews/p6-09e-viewer-notes.md): the block of GM-V0 is the
// one ViewerModel::get_matter_lines documents (actors with stance and side,
// "uncommitted", the sides, "heard in", the endings, places with their
// side, keys with their reason, great dungeons, "crosses"), compared line by
// line, text and links, with the lines the check builds from its own
// MatterIndex and worldgen's word functions, folded and with every lesser
// matter shown.
// GM-V4: the block lists exactly the stored sides of matter 1 (and of each
// lesser matter), each lead, co-lead, voice, opener and court a link that
// resolves, the want through matter_object_phrase.
// GM-V5: it lists exactly the stored endings with every favouring actor, an
// advocate marked.
// GM-V6: each --expect-sides <n> is at most the side count of matter 1;
// --expect-two-sided, --expect-dark-side, --expect-merged-side,
// --expect-borrowed-voice and --expect-advocate hold for matter 1.
// GM-V7: the "heard in:" groups list exactly the stored rumour rows; each
// rumour settlement stands at E, its entry carries its "heard here:" lines
// and its hover its "heard here" parts; key G draws one circle per rumour
// settlement of matter 1 and none before E; the hover of each place of
// matter 1 that belongs to a side names the side and its lead.
// GM-V8: the "crosses:" groups list exactly the rows of matter_link; every
// key of matter 1 has a reason; the entry of every actor of every matter
// (a god, realm, figure, faction or monster) carries its tail line with
// role, stance, side and want.
void check_matter(ViewerScreen& screen, const ViewerCheckOptions& options, const CheckExpect& expect);

}  // namespace unmapped
