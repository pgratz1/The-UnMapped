#pragma once

// Headless check of the viewer (gdext/README.md, "Headless check").
//
// Run by the real viewer scene when it is started with `-- <world.db> --check
// <reference dir>`. It drives the screen as a user would (the world is
// opened through the screen, each view chosen through the layer list) and
// checks:
//   - the scene has every part the screen needs and a world opened;
//   - the layer list shows every view: every layer of the file (and, with
//     --expect-layers, that many) and every composite (with
//     --expect-composites, that many); the meta panel every meta row;
//   - a world with a `biome` layer has its table `biome` read;
//   - for each layer, the image handed to the map view equals, pixel for
//     pixel, <reference dir>/<layer name>.png written by
//     `worldgen-cli render --palette auto --scale 1`; for each composite,
//     <reference dir>/composite.<name>.png written by `worldgen-cli render
//     --composite <name>` (map, biomes, regions);
//   - the layer list groups the views under non-selectable headings,
//     composites first, and the world opens on the first entry;
//   - every view has a legend; for `biome`, `biomes` and `regions` it names
//     every (land) row of table `biome` with its colour;
//   - hovering a cell of a region describes it: coordinates, elevation in
//     metres, biome name, region id and name from table `region`;
//   - opening a missing file and a non-SQLite file give the reader's
//     distinct errors (file_unreadable, not_sqlite) with a message;
//   - with --expect-history none, the checks N1 to N3 of spec P4-03 10.2
//     (no territory view, the year bar disabled, no holding in the hover
//     text); with --expect-history loaded, H1 to H8 (the year bar, the
//     territory image at each year of --expect-years against
//     territory-<Y>.png, the readouts and the legend against the history
//     report, steps, keys, hover, colours, year marks);
//   - markers (spec P4-04 9.2): M0 without history; M1 to M9 with it (the
//     marker set against the history report, the pixels of the model's set
//     drawn by worldgen against <dir>/markers-<Y>.png for --expect-marker-years,
//     hover texts and mouse motions, toggles, markers_changed per year).
// Prints one line per check and "UNMAPPED-CHECK: PASS" or "UNMAPPED-CHECK:
// FAIL", and returns the process exit code (0 or 1).

#include <cstdint>
#include <vector>

#include <godot_cpp/variant/string.hpp>

namespace unmapped {

class ViewerScreen;

struct ViewerCheckOptions {
    godot::String reference_dir;
    int64_t expect_layers = -1;      // -1: not checked
    int64_t expect_composites = -1;  // -1: not checked
    // P4-03 10.2: "none" (checks N1 to N3), "loaded" (H1 to H8), "library" (M12 only,
    // P5-04a 21.7 item 4) or empty.
    godot::String expect_history;
    int64_t expect_end_year = -1;
    std::vector<int64_t> expect_years;  // compared with <reference dir>/territory-<Y>.png
    godot::String history_report;       // `report --history --level full` of the world
    std::vector<int64_t> marker_years;  // P4-04 9: compared with <reference dir>/markers-<Y>.png
    int64_t expect_passes = -1;         // the world report's passes; -1: not checked
    int64_t expect_mines = -1;          // the history report's mine_opened lines (P5-04 11.3); -1: not checked
    godot::String history_summary;      // P4-05 8.1: `report --history --level summary`
    int64_t expect_library = -1;        // P5-04a 21.7 item 4: a library's site id (check M12); -1: not checked
    // P5-07 11.2: --expect-depths: the world must have a deepened mine, a
    // sealed mine and a delved warren (checks M13 and M14); without it the
    // checks run on what the world has.
    bool expect_depths = false;
    // P5-08 11.2: --expect-pantheon: the world must have a shrine, a temple,
    // a sanctum, an ended temple at a standing settlement, a realm with a
    // faith and a cult (checks M16 to M18 and B16).
    bool expect_pantheon = false;
    // P5-11 11.2: --expect-artifacts: the world must have a kept, a borne
    // and a placed artifact at E, a realm keeping one and a realm block
    // linking one (checks M19 to M21 and B17).
    bool expect_artifacts = false;
    // P5-11a 10.1: --expect-cast-out: the world must have an event 119
    // artifact_cast_out (check B18); without it B18 runs on what it has.
    bool expect_cast_out = false;
    // P5-11b 14: --expect-deed: the world must have an event 117
    // artifact_corrupted with a deed 1 to 6 (check B19); without it B19 runs
    // on what it has.
    bool expect_deed = false;
    // FA-01 16.4: --expect-vassal: the world must have a vassal bond at the
    // present (check V0); without it V0 runs on what it has.
    bool expect_vassal = false;
    // FA-02 13.4: --expect-hidden-cult: the world must have a cult_hidden
    // whose town still hides the following at the present (check G0);
    // --expect-faith-change: a faith_changed whose realm holds a region in its
    // year (G1); --expect-refuge: a refuge, a kind 7 site opened by a
    // cult_uncovered (G2). Without them the checks run on what the world has.
    bool expect_hidden_cult = false;
    bool expect_faith_change = false;
    bool expect_refuge = false;
    // FA-03 13.4: --expect-guilds: check K0 (the Factions tab lists the six
    // guilds at the present and none before the first founding, a chapter
    // town names its guilds in the hover, the house glyph's pixels equal
    // draw_markers'); --expect-guild-driven-out: K1 must find a
    // guild_driven_out (its detail shows the motive, its guild's events list
    // it); --expect-house-move: K2 must find a guild_house_moved (the old
    // house's entry goes, the new one's comes). Without them the checks run
    // on what the world has.
    bool expect_guilds = false;
    bool expect_guild_driven_out = false;
    bool expect_house_move = false;
    // FA-03a 7.2 item 12: --expect-guild-return: K3 must find a return (a
    // chapter_opened with how 5 after a guild_driven_out of its guild and realm).
    bool expect_guild_return = false;
    // FA-04 14.4: --expect-orders: check O0 (the Factions tab's Orders
    // section, an order selected, a town's and a seat's hover, the seat
    // glyph's pixels, the Order seats box) must find orders and a seat at
    // the present; --expect-order-exile: O1 must find an order_bereft with
    // outcome 1; --expect-order-watch: O2 an order keeping watch at the
    // present; --expect-seat-lost: O3 an order_seat_lost;
    // --expect-order-chapter: O4 an order_chapter. Without them the checks
    // run where the world has the case and report "none" otherwise.
    bool expect_orders = false;
    bool expect_order_exile = false;
    bool expect_order_watch = false;
    bool expect_seat_lost = false;
    bool expect_order_chapter = false;
    // FA-04a 14.4: --expect-order-battle: O5 must find a battle citing an
    // order's service event (and, when the world has one, a decisive
    // order_fought).
    bool expect_order_battle = false;
    // FA-05 16.5: --expect-battle-order: O6 must find a battle naming an
    // order; --expect-ended-tower: M24 must find a tower with an ending.
    bool expect_battle_order = false;
    bool expect_ended_tower = false;
    // P6-02 14.4: --expect-roads: R0 must find a land road in force at the
    // present (and M25 a harbour); --expect-landfall: R1 a landfall (146);
    // --expect-pass-improved: R2 a pass_improved (143). Without them the
    // checks run on what the world has.
    bool expect_roads = false;
    bool expect_landfall = false;
    bool expect_pass_improved = false;
    // P6-03 18: --expect-trail: R3 must find a trail that ends (a year both
    // towns stand and the year one falls); --expect-sea-route: R4 a sea
    // route; --expect-old-road: R5 an abandoned road. --expect-roads now
    // asks R0 for a drawn road in force at the present.
    bool expect_trail = false;
    bool expect_sea_route = false;
    bool expect_old_road = false;
    // P6-06a 2.9: --expect-ferry: R6 must find a ferry road (trace 4); the
    // check runs alone on a world given only this (the ferry world).
    bool expect_ferry = false;
    // P6-07a 14.3: --expect-rock: RC0 and RC1 must find the rock districts
    // (they run on every world that has them).
    bool expect_rock = false;
    // P6-08 22: --expect-plans: U0 to U2 must find the plans (they run on
    // every world that has them); --expect-mixed-plan: U3 must find a plan
    // whose districts name two races (otherwise it is reported).
    bool expect_plans = false;
    bool expect_mixed_plan = false;
    bool expect_lots = false;  // P6-08b 20: U4 and U5 must find their witness
    // P6-08c 20: U8 (--expect-veil), U9 (--expect-below-lots), U10
    // (--expect-great), U15 (--expect-governed) and U16
    // (--expect-dwarf-forms) must find their witness (otherwise a note).
    bool expect_veil = false;
    bool expect_below_lots = false;
    bool expect_great = false;
    bool expect_governed = false;
    bool expect_dwarf_forms = false;
    // P6-08c r5: --expect-link: U17 must find a moved plan with a link
    // (otherwise a note).
    bool expect_link = false;
    // P6-06a 4.1: --expect-ruin-books: C4 must find a copy left in a ruin
    // drawn at E (otherwise it is reported); the spellbook checks run alone
    // on a world given only this (the ruin-books world).
    bool expect_ruin_books = false;
    // P6-04 17: --expect-sites (S0: a battlefield at the present), --expect-tomb
    // (S1: a ruler's tomb), --expect-grave (S2: a grave holding an artifact),
    // --expect-dungeon (S3: a dungeon of every origin and inhabitant type the
    // world has).
    bool expect_sites = false;
    bool expect_tomb = false;
    bool expect_grave = false;
    bool expect_dungeon = false;
    // (r3) --expect-restless (S4: a dungeon whose inhabitant is the restless
    // dead, type 5). S1 is restated for a burial ground of two or more tombs.
    bool expect_restless = false;
    // P6-04a 16: --expect-den (S7: a den's hover and its artifact's entry),
    // --expect-carried (S8: an artifact carried to a lair, from the tables'
    // dungeon_prize and event_site link 4 rows), --expect-lesser (S9: a
    // dungeon with a lesser item goal and one with a cache goal). Without
    // them the checks run on what the world has. M29 runs with S7.
    bool expect_den = false;
    bool expect_carried = false;
    bool expect_lesser = false;
    // P6-05 16: --expect-land-marks (L0), --expect-blight-mark (L1),
    // --expect-region-mark (L2), --expect-refuge-mark (L3),
    // --expect-site-group (S5), --expect-burial-offset (S6). Without them the
    // checks run on what the world has.
    // P6-08a 19: --expect-moods (MD0), --expect-fae-wood (MD1),
    // --expect-blight-core (MD2), --expect-creatures (CR0),
    // --expect-successor (CR1), --expect-crossing (CR2), --expect-gentle
    // (CR3). Without them the checks run on what the world has and report a
    // missing witness as a note.
    bool expect_moods = false;
    bool expect_fae_wood = false;
    bool expect_blight_core = false;
    bool expect_creatures = false;
    bool expect_successor = false;
    bool expect_crossing = false;
    bool expect_gentle = false;
    bool expect_dark_place = false;  // P6-08a r2: --expect-dark-place (CR6)
    // P6-09a 15: --expect-monster-kind <key>, repeatable (N0),
    // --expect-monster-moved (N1), --expect-wasting (N2). Without the last
    // two the checks run on what the world has and report a missing witness
    // as a note.
    std::vector<godot::String> expect_monster_kinds;
    bool expect_monster_moved = false;
    bool expect_wasting = false;
    // P6-09b 18: --expect-matter <kind key> (GM-V3: the kind of matter 1) and
    // --expect-lesser-matter <kind key> (the kind of some lesser matter),
    // both repeatable. (The spec's --expect-lesser was taken by S9.)
    std::vector<godot::String> expect_matters;
    std::vector<godot::String> expect_lesser_matters;
    // P6-09e 19 (GM-V6): --expect-sides <n> (repeatable), --expect-two-sided,
    // --expect-dark-side, --expect-merged-side, --expect-borrowed-voice,
    // --expect-advocate, each of the great matter.
    std::vector<int64_t> expect_sides;
    bool expect_two_sided = false;
    bool expect_dark_side = false;
    bool expect_merged_side = false;
    bool expect_borrowed_voice = false;
    bool expect_advocate = false;
    bool expect_land_marks = false;
    bool expect_blight_mark = false;
    bool expect_region_mark = false;
    bool expect_refuge_mark = false;
    bool expect_site_group = false;
    bool expect_burial_offset = false;
    // P6-06 12: --expect-plundered (C3: a plundered copy in its capital's
    // hover); without it C3 is reported when the world has none.
    bool expect_plundered = false;
    // P6-07 14: --expect-hook <key>, repeatable: Q4 wants a quest_hook row of
    // each template key. Q0 to Q3 run with it or with --expect-history loaded.
    std::vector<godot::String> expect_hooks;
    bool wired = false;
};

[[nodiscard]] int run_viewer_check(ViewerScreen& screen, const ViewerCheckOptions& options);

}  // namespace unmapped
