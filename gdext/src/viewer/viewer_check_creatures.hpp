#pragma once

// The land-mood and creature part of the headless check (spec P6-08a 19,
// checks MD0 to MD2 and CR0 to CR4; M30 is the land moods and creature
// glyphs in image_with_markers). The check reads the moods and creatures
// through its own LandMoodIndex and CreatureIndex and draws the expected
// pixels with the library.

#include <cstdint>
#include <string>

#include <godot_cpp/variant/string.hpp>

#include "viewer/viewer_check.hpp"
#include "viewer/viewer_check_browser.hpp"

namespace unmapped {

class ViewerScreen;

// The world whose creatures expected_occupant_text reads (set once per run).
void set_creature_check_world(const godot::String& path);
// "; creatures: <creature_why_text>" when the dungeon at site has a tenant or
// successor creature place (occupant_of type 8), from the check's own read;
// empty otherwise.
[[nodiscard]] std::string expected_occupant_text(std::int64_t site);
// P6-08a r2 (Q5): a creature place from the check's own read: its cell, its
// kind's temper and its kind's name in a hook line (the noun for one, else
// "<count> <plural>"). False when the place is unknown.
struct OwnCreaturePlace {
    std::int64_t x = 0, y = 0;
    int temper = 0;
    std::string name;
};
[[nodiscard]] bool expected_creature_place(std::int64_t id, OwnCreaturePlace& out);

// MD0 (--expect-moods): at three years (the first mood's, halfway to E, E)
// the model's draw_land_moods equals the library's from the check's own
// index, and the map's tiles equal the view's image with those moods and the
// model's routes (Land marks off); one cell of each mood present names its
// rows ("; mood: ..."); with the box `Land moods` off no mood pixel, key row
// or hover line remains, and all come back.
// MD1 (--expect-fae-wood): a fae wood (source 8) tints only woodland cells of
// its region (where no other mood covers), and a focus glyph's hover names
// its ring, grove or spring.
// MD2 (--expect-blight-core): a blight's core cell hover says "blighted
// waste" and its even cells carry the core tint.
// CR0 (--expect-creatures): the model's creature entries equal the check's
// own places at E (cell + (6, 6) at a site), the model's
// draw_creature_glyphs equals the library's; the box `Creatures` removes and
// restores the entries and key rows; a wild place's hover, by a mouse motion
// over its glyph, is creature_why_text.
// CR1 (--expect-successor): a successor's dungeon text ends with its
// creature text, which names the tenant it followed.
// CR2 (--expect-crossing): a crossing place's entry at its cell and hover.
// CR3 (--expect-gentle): a wary or friendly creature's entry colour and hover.
// CR5 (r2; required with --expect-creatures): one or two friendly places at
// E, each an entry of glyph 37 ("friendly creature") in CREATURE_FRIENDLY at
// its cell (+ the site offset), whose hover is creature_why_text naming the
// kind, then "; sought for: <quest word>".
// CR6 (r2; --expect-dark-place): the first shown place whose
// mood row is corrupted: its hover cites the row's source word.
// CR4 (required with --expect-creatures): the first creature place with an
// event in the browser: the event's detail lists "creatures: <why text>" for
// each place of the event or of one of its sites, ascending id, each linked to
// the place's cell; the pane shows the line, and a click on it centres the map.
void check_creatures(ViewerScreen& screen, const ViewerCheckOptions& options, const CheckExpect& expect);

}  // namespace unmapped
