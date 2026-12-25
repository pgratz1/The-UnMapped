#pragma once

// The named-monster part of the headless check (spec P6-09a 15, checks N0 to
// N2). The check reads the history through its own WorldReader and builds
// the texts it expects from the tables.

#include "viewer/viewer_check.hpp"
#include "viewer/viewer_check_browser.hpp"

namespace unmapped {

class ViewerScreen;

// N0 (--expect-monster-kind <key>, repeatable): the first monster of that
// kind: its entry (ViewerModel::get_monster_block) starts with "m<id> <name>:
// <kind name>, <kind noun>; <state>, <born>-<died or E>[; maimed <n>]", then
// "lairs: <n>" and one line per lair; the lair it holds or last held is a
// link to its cell, a click on which centres the map, and at a year at which
// it holds that lair the cell's hover reads "<lair> (lair of <monster>)".
// N1 (--expect-monster-moved; run as a note on any world with a
// monster_moved): the first monster_moved: its detail's `monster`, `lair` and
// `former` participants are links that can be followed; the m link selects
// the monster (entity type 8) and the pane shows its entry, whose line of the
// former lair is "  <from>-<to>: <name> (former lair of <monster>), left in
// <year of the event>" and whose two lairs link to their cells; at the
// event's year the former lair's cell hover holds that text and the new
// lair's "<lair> (lair of <monster>)", the year before the former lair's
// cell reads "(lair of"; Timeline::monster_at gives the new lair from the
// event's year and the former one the year before.
// N2 (--expect-wasting; a note on any world with one): the first
// monster_raid with the value curse above 0: its detail lists "curse = <n>",
// its sentence holds ", and a wasting lay on the land for", and the pane
// shows both.
void check_monsters(ViewerScreen& screen, const ViewerCheckOptions& options, const CheckExpect& expect);

}  // namespace unmapped
