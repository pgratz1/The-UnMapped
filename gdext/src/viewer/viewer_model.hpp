#pragma once

// ViewerModel: the model of the world viewer screen (design doc section 8,
// "each screen has one model and two views").
//
// Holds the open world, the list of views, the selected view and the decoded
// images, and reports changes by signals. It knows nothing about Controls:
// the flat view (ViewerScreen) reads it now, and a VR view can read the same
// model later.
//
// A view is one map the screen can show: first every layer of the file, in
// id order (drawn with worldgen's palette for it; the `biome` layer with the
// world's table `biome`), then every composite worldgen can build from those
// layers ("map", "biomes", "regions"; WorldFile::get_composite_names). It
// lists whatever the file holds, so layers added by later phases appear
// without changes here. Each view has a group (worldgen/inspect/layer_catalogue.hpp:
// "Composites", "Terrain", "Water", ...) for the list to be grouped by; the
// order of views is not the order a view shows them in.
//
// The model also gives the legend of the selected view and a description of
// any cell (value in display units, biome and region names), both from the
// world file's tables and worldgen's palettes.
//
// History (spec P4-03): when the world has a history, open_world reads it
// once (HistoryState); the model then holds a year Y in [0, E], opening at
// the present E, and a composite view `territory`, the first composite,
// whose image is redrawn in place when the holders at Y change. Every
// history method answers without history as P4-03 3.2 states.

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <string_view>
#include <vector>

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/ref.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_int64_array.hpp>
#include <godot_cpp/variant/string.hpp>

#include <godot_cpp/variant/packed_string_array.hpp>

#include "viewer/browser_state.hpp"
#include "viewer/plan_shapes.hpp"
#include "viewer/history_state.hpp"
#include "viewer/playback_state.hpp"
#include "viewer/smooth_map.hpp"
#include "world_file.hpp"
#include "world_layer.hpp"

namespace unmapped {

class ViewerModel : public godot::RefCounted {
    GDCLASS(ViewerModel, godot::RefCounted)

public:
    ViewerModel();

    // --- Bound to Godot ------------------------------------------------------
    // Signals:
    //   world_opened(path: String)
    //   world_open_failed(path: String, code: String, message: String)
    //   world_closed()
    //   view_selected(index: int)
    //   view_failed(index: int, code: String, message: String)
    //   year_changed(year: int)
    //   view_image_changed(index: int)   the image of a view was redrawn in
    //                                    place (same Image, same size)

    // Opens a world file (read-only). Emits world_opened, then selects the
    // first view if there is one; or world_open_failed.
    bool open_world(const godot::String& path);
    void close_world();
    [[nodiscard]] bool has_world() const;
    [[nodiscard]] godot::String get_world_path() const;
    [[nodiscard]] godot::String get_error_code() const;
    [[nodiscard]] godot::String get_error_message() const;

    [[nodiscard]] godot::Array get_meta_entries() const;

    // The layers of the file (views 0 .. layer_count - 1).
    [[nodiscard]] int64_t get_layer_count() const;
    // The composites (views layer_count .. view_count - 1).
    [[nodiscard]] int64_t get_composite_count() const;
    [[nodiscard]] int64_t get_view_count() const;
    // Dictionary {kind ("layer" or "composite"), name, group, unit, width,
    // height, element_type, palette, codec, encoded_size}. group is the
    // title of its group in the layer list; unit the catalogue's unit of a
    // layer ("" when unknown or for a composite). For a layer, the
    // WorldFile layer info plus kind and palette ("" until decoded); for a
    // composite, name is the composite's ("map"), width and height those of
    // `elevation`, element_type and palette "composite", codec "" and
    // encoded_size 0. Empty for an index out of range.
    [[nodiscard]] godot::Dictionary get_view_info(int64_t index) const;

    // Selects a view, decoding it on first use. Emits view_selected, or
    // view_failed and keeps the previous selection.
    bool select_view(int64_t index);
    [[nodiscard]] int64_t get_selected_view() const;

    // The image of a view (worldgen render_rgb or composite); null if it has
    // not been decoded or failed.
    [[nodiscard]] godot::Ref<godot::Image> get_view_image(int64_t index) const;
    // The decoded layer of a layer view; null otherwise.
    [[nodiscard]] godot::Ref<WorldLayer> get_layer(int64_t index) const;

    // What the selected view holds at a cell, as text; empty outside. A
    // layer: its exact value in decimal. A composite: "elevation <value>".
    [[nodiscard]] godot::String get_cell_text(int64_t x, int64_t y) const;

    // A description of cell (x, y) for the selected view, one line: the
    // cell, the view's value in display units (a composite: the elevation),
    // then, when the world has them, the cell's biome name (table `biome`)
    // and region id and name (table `region`). Empty outside the map or
    // without a selection. Decodes `biome` and `region` on first use.
    godot::String describe_cell(int64_t x, int64_t y);
    // P6-05a, C++ only: the same, with whole for HistoryState::route_text
    // (the map draws the routes in screen space when zoomed in, and the
    // screen then names a trail or sea route on any cell of it).
    godot::String describe_cell_with_routes(int64_t x, int64_t y, bool whole);

    // The legend of the selected view: an Array of Dictionary {label,
    // colours (PackedInt32Array of 0xRRGGBB: one is a swatch, several a
    // gradient strip)}. Empty without a selection.
    [[nodiscard]] godot::Array get_legend() const;
    // A heading for the legend: the view's name and what its colours show.
    [[nodiscard]] godot::String get_legend_title() const;

    // The underlying data-access object.
    [[nodiscard]] godot::Ref<WorldFile> get_world() const;

    // --- History (P4-03 3.2) --------------------------------------------------
    // "none", "loaded" or "failed" ("none" with no world open).
    [[nodiscard]] godot::String get_history_status() const;
    [[nodiscard]] bool has_history() const;
    // worldgen's code name and message when failed; empty otherwise.
    [[nodiscard]] godot::String get_history_error_code() const;
    [[nodiscard]] godot::String get_history_error_message() const;
    // E and Y; -1 without history.
    [[nodiscard]] int64_t get_end_year() const;
    [[nodiscard]] int64_t get_year() const;
    // False (nothing changes) without history or for y outside [0, E].
    // Otherwise true; if y differs from Y, Y = y, the territory image is
    // redrawn when the holders changed (view_image_changed), the legend of
    // a selected territory view is rebuilt, and year_changed is emitted once.
    bool set_year(int64_t year);
    bool step_year(int64_t delta);
    // direction -1 or +1: the previous / next event start year.
    bool step_event(int64_t direction);
    // direction -1 or +1: the previous / next year in which a holder changes.
    bool step_holder_change(int64_t direction);
    [[nodiscard]] bool has_previous_event() const;
    [[nodiscard]] bool has_next_event() const;
    [[nodiscard]] bool has_previous_change() const;
    [[nodiscard]] bool has_next_change() const;
    // P4-03 3.5; empty without history.
    [[nodiscard]] godot::Dictionary get_year_info() const;
    // Array of Dictionary {year, kind, label} (P4-03 5.4).
    [[nodiscard]] godot::Array get_year_marks() const;
    // {region, civilization, name, since, event} at Y; empty for a region the
    // timeline does not have.
    [[nodiscard]] godot::Dictionary get_region_holding(int64_t region) const;
    // {id, name, race, race_key, race_name, race_plural, colour (0xRRGGBB),
    // founded_year, ended_year (-1 while none)}; empty for an unknown id.
    [[nodiscard]] godot::Dictionary get_civilization_info(int64_t civilization) const;
    // The civilizations alive at Y, ascending id.
    [[nodiscard]] godot::PackedInt64Array get_civilizations_alive() const;
    // The view index of `territory`, or -1.
    [[nodiscard]] int64_t get_territory_view() const;

    // --- Markers (P4-04 8.1) -------------------------------------------------
    // Signal: markers_changed()   the marker set differs from the one before
    //                             (a year, an option or the enabled flag changed)
    // History loaded and the marker index loaded.
    [[nodiscard]] bool get_markers_available() const;
    [[nodiscard]] godot::String get_markers_error_code() const;
    [[nodiscard]] godot::String get_markers_error_message() const;
    [[nodiscard]] bool get_markers_enabled() const;
    // False and nothing changed when the markers are not available.
    bool set_markers_enabled(bool on);
    // "faded" (old ruins, P5-06 25.1 (e)), "events", "passes", "sites"
    // (MarkerOptions::sites: mines and towers, P5-04 11.3, P5-06 11.4; "mines"
    // is accepted as its former name), and (P5-08 11.1) "shrines" and
    // "temples" (temples and hidden sanctums), drawn only with "sites" on,
    // and (P5-11 11.2) "artifacts" (the artifacts in states 3 to 6 at their
    // place), and (FA-03 13.4) "guild_houses" and (FA-04 14.4) "order_seats"
    // and (P6-02 14.4) "harbours" (drawn only with "sites" on), and (P6-02
    // 14.4) "roads", with (P6-03 18) "trails", "sea_routes" and "old_roads"
    // (the drawn routes);
    // false for any other name or when not available.
    [[nodiscard]] bool get_marker_option(const godot::String& name) const;
    bool set_marker_option(const godot::String& name, bool on);
    // Array of Dictionary in draw order (P4-04 6.1): {type, id, x, y, glyph,
    // fill, capital, small, events (places only), offset_x and offset_y
    // (sites and artifacts: the glyph's offset in glyph cells), state
    // (artifacts, P5-11: 3 to 6)}. Empty when disabled or not available.
    // Type "artifact" entries (P5-11 11.1) come last.
    [[nodiscard]] godot::Array get_markers() const;
    // P6-03 18: the routes are not entries of this list. They are drawn into
    // the map's cells (history_state().route_cells() and route_rgb(), the
    // overlay of draw_routes for the year and options), which changes with
    // the signal routes_changed.
    // {radius, cells (PackedByteArray of P4-04 5)}; empty for an unknown name.
    [[nodiscard]] godot::Dictionary get_marker_glyph(const godot::String& name);
    // The hover text of entry index of get_markers() (8.5); empty out of range.
    [[nodiscard]] godot::String describe_marker(int64_t index) const;
    // P6-05 16: the land-mark part of a hover at (x, y) ("; marked: ..."),
    // which the screen appends to a marker's text; describe_cell has it.
    [[nodiscard]] godot::String describe_land_marks(int64_t x, int64_t y) const;
    // P6-08a 19: the land-mood part of a cell's hover at Y (HistoryState::land_mood_text).
    [[nodiscard]] godot::String describe_land_moods(int64_t x, int64_t y) const;
    // P6-07a 14.3: the rock part of a cell's hover, "; rock: <district
    // text>", the last part of describe_cell; empty without rock districts.
    [[nodiscard]] godot::String describe_rock(int64_t x, int64_t y) const;
    // P6-08 22: the plan part of a cell's hover, after the rock part: for
    // each plan whose footprint holds the cell centre "; plan: <plan_text>"
    // (", <decay word>, <ending word>" for a ruin) and, on a plot, "; <use
    // word>: <site or civilization name>"; empty without plans.
    [[nodiscard]] godot::String describe_plans(int64_t x, int64_t y) const;
    // P6-08 22: the plans as the model read them (nullptr when the world has
    // none or they failed to load), their shapes and the Plans box.
    [[nodiscard]] const worldgen::inspect::PlanIndex* plan_index() const noexcept {
        return plans_ ? &*plans_ : nullptr;
    }
    [[nodiscard]] std::shared_ptr<const std::vector<PlanShape>> plan_shapes() const { return plan_shapes_; }
    [[nodiscard]] bool plans_shown() const noexcept { return plans_shown_; }
    // P6-07a 14.3: the rock districts as the model read them (nullptr when
    // the world has none or they failed to load).
    [[nodiscard]] const worldgen::inspect::RockIndex* rock_index() const noexcept {
        return rock_ ? &*rock_ : nullptr;
    }
    // Array of Dictionary {label, colours, glyph} (8.6).
    [[nodiscard]] godot::Array get_marker_legend() const;
    // The fill of the key list's settlement icons, 0xRRGGBB (8.6).
    [[nodiscard]] static int64_t marker_legend_grey();

    // --- Browser (P4-05 5.2) -------------------------------------------------
    // Signals: browser_selection_changed(), event_list_changed() (the id list
    // differs from the one before), highlight_changed().
    // Every method answers empty, -1 or false without the browser.
    // History, markers and the browser index loaded.
    [[nodiscard]] bool get_browser_available() const;
    [[nodiscard]] godot::String get_browser_error_code() const;
    [[nodiscard]] godot::String get_browser_error_message() const;
    // The group words in code order (worldgen's event_group_word over the
    // codes of ALL_GROUPS); empty without the browser.
    [[nodiscard]] godot::PackedStringArray get_event_groups() const;
    // Array of {id, name, race, race_name, colour, founded_year, ended_year,
    // fate ("alive" / "ended"), events}, ascending id.
    [[nodiscard]] godot::Array get_civilization_list() const;
    // Array of {text, links} at the current level; links Array of {start,
    // length (characters), target, tagged}.
    [[nodiscard]] godot::Array get_civilization_block(int64_t civilization) const;
    // P5-06 11.3: Array of {id, name (display name), role (word), civ,
    // civ_name, born, died (-1 alive), events}, ascending id.
    [[nodiscard]] godot::Array get_figure_list() const;
    // figure_block's lines at the current level, as get_civilization_block.
    [[nodiscard]] godot::Array get_figure_block(int64_t figure) const;
    // P5-08 11.1: Array of {target ("g<id>" or "fa<id>"), kind ("god" or
    // "cult"), id, name, detail (a god's title; a cult's god), founded_year
    // and ended_year (cults; -1 open or a god), status (a cult's word:
    // "present", "hidden", "ended"; empty for a god)}: the gods ascending id,
    // then the cults ascending id.
    [[nodiscard]] godot::Array get_god_list() const;
    // FA-02 13.4: the followings at the current year, for the Gods tab's
    // four sections: Array of {target ("fa<id>"), id, name, god (its god's
    // name), section (Timeline::following_word_at: 1 religion, 2 cult, 3
    // hidden cult, 4 ended), word (following_word), founded_year, ended_year
    // (-1 open), places: Array of {target ("c<id>", "s<id>" or "si<id>"),
    // name, role ("held by" a realm holding it as its faith, "hidden in" a
    // town of Timeline::hidden_places_at, "refuge" a kind 7 site opened by a
    // cult_uncovered of it and open at Y)}}, by section then ascending id;
    // followings not yet founded are left out.
    [[nodiscard]] godot::Array get_followings() const;
    // FA-03 13.4: the guilds founded by the current year (Timeline::
    // guilds_at), for the Factions tab: Array of {target ("fa<id>"), id,
    // name, title (its guild kind's title), side ("both", "bright", "dark"),
    // hidden (bool), founder_target ("f<id>", empty for none), founder_name,
    // founded_year, house_target ("si<id>", empty when none at Y),
    // house_name, chapters (the number at Y), realms: Array of {target
    // ("c<id>"; empty for an unowned town), name, places: Array of {target
    // ("s<id>"), name}} (the chapter towns at Y by their owner at Y, realms
    // by chapters descending then id, towns ascending)}, ascending id.
    [[nodiscard]] godot::Array get_guilds() const;
    // FA-03: true when faction `id` is a guild (kind 2).
    [[nodiscard]] bool is_guild(int64_t id) const;
    // FA-04 14.4: the orders founded by the current year (disbanded ones
    // too), for the Factions tab's Orders section: Array of {target
    // ("fa<id>"), id, name, charge (order_charge_word), state ("serving",
    // "in exile", "keeping watch", "disbanded"), founder_target ("f<id>",
    // empty for none), founder_name, founded_year, oath_target (the sworn
    // row's b: "c<id>", "si<id>", "g<id>" or "ar<id>"; empty for none),
    // oath_name, seat_target ("si<id>", empty when none at Y), seat_name,
    // seat_town_target ("s<id>", empty for a wild seat), seat_town_name,
    // serves_target ("c<id>", empty when none at Y), serves_name,
    // master_target ("f<id>", empty when none at Y), master_name, chapters:
    // Array of {target ("s<id>"), name} (Timeline::order_chapters_at)},
    // ascending id.
    [[nodiscard]] godot::Array get_orders() const;
    // FA-04: true when faction `id` is a knightly order (kind 3).
    [[nodiscard]] bool is_order(int64_t id) const;
    // god_block's and cult_block's lines, as get_civilization_block; empty
    // for an id the world lacks.
    [[nodiscard]] godot::Array get_god_block(int64_t god) const;
    [[nodiscard]] godot::Array get_cult_block(int64_t cult) const;
    // P5-11 11.2 item 3: Array of {target ("ar<id>"), id, name, kind (the
    // kind form, "a sword of deep iron"), made_year, state (its state word
    // at the shown year; empty before its making), text (HistoryState::
    // artifact_text at the shown year)}, ascending id. The state and text
    // follow the year.
    [[nodiscard]] godot::Array get_artifact_list() const;
    // artifact_block's lines ([artifacts] line and held: line), as
    // get_civilization_block; empty for an id the world lacks.
    [[nodiscard]] godot::Array get_artifact_block(int64_t artifact) const;
    // P6-09a 15: worldgen's monster_block (the monster's line, "lairs: <n>"
    // and one line per lair with its years, a lair it moved from reading
    // "(former lair of <monster>), left in <year>"), as
    // get_civilization_block; each lair's name is a link that centres the map
    // on its cell. Empty for an id the world lacks.
    [[nodiscard]] godot::Array get_monster_block(int64_t monster) const;
    [[nodiscard]] godot::PackedInt64Array get_event_ids() const;
    [[nodiscard]] godot::PackedStringArray get_event_rows() const;
    // Dictionary of 5.2; empty for an unknown id.
    [[nodiscard]] godot::Dictionary get_event_detail(int64_t event) const;
    // "all", "entity", "place"; false for another word.
    bool set_browser_scope(const godot::String& scope);
    // "all" or a group word.
    bool set_browser_group(const godot::String& group);
    // "summary" or "full".
    bool set_browser_level(const godot::String& level);
    // -1 for an open end; false for a year below -1 or above E.
    bool set_browser_years(int64_t from, int64_t to);
    bool set_browser_this_year(bool on);
    // 0 clears. Scope entity, follow on (off when cleared), event and place
    // cleared; pushes the path.
    bool select_civilization(int64_t civilization);
    // P5-06 11.3: a figure, as select_civilization (0 clears).
    bool select_figure(int64_t figure);
    // P5-08 11.1: a god (entity type 2) or a cult (faction, type 7), as
    // select_civilization (0 clears). The list of scope Selected holds the
    // events with it as a participant (EventFilter has no field for them, so
    // BrowserState filters the selection by participant).
    bool select_god(int64_t god);
    bool select_cult(int64_t cult);
    // P5-11 11.2 item 3: an artifact (entity type 10), as select_god: the
    // list of scope Selected holds the events with it as a participant.
    bool select_artifact(int64_t artifact);
    // P6-09a 15: a monster (entity type 8), as select_artifact; reached by an
    // m link (an event's participant, a sentence's name).
    bool select_monster(int64_t monster);
    // event = e and Y its year; pushes the path.
    bool select_event(int64_t event);
    // type 4 (settlement) or 5 (region); scope place, event cleared; pushes
    // the path.
    bool select_place(int64_t type, int64_t id);
    // Everything cleared, scope all, follow off; pushes the path (key Escape).
    bool clear_selection();
    // c<id>, s<id>, rg<id>, e<id>, f<id> (P5-06 11.3); false for any other tag.
    bool follow_link(const godot::String& target);
    // P6-04 17: the link target "cell<y N + x>" of a site's cell, "" for an
    // id the site index lacks; follow_link emits centre_requested(x, y) for it.
    [[nodiscard]] std::string site_cell_target(int64_t site) const;
    // P6-06 12: the book and copy lines of a figure's entry (get_figure_block
    // ends with them), per book of the figure ascending id; empty when none.
    [[nodiscard]] std::vector<godot::Dictionary> book_lines(int64_t figure) const;
    // P6-07 14: the pieces (text, link target) of a hook's line.
    [[nodiscard]] std::vector<std::pair<std::string, std::string>> hook_pieces(
        const worldgen::inspect::HookEntry& hook) const;
    // --- Quest hooks and chronicles (spec P6-07 14) ---------------------------
    // The Hooks tab: Array of Dictionaries in display order: a heading
    // {heading: title, templ, count} per template with rows, in template
    // order, then its lines {text, links (as get_civilization_block), hook:
    // id, templ}, ascending hook id. A line reads "<giver> -> <target> at
    // <place> (<year>)" (" at <place>" left out when the target is the place's
    // site) and ends " [floor]" for a floor row; the giver and
    // target select their entity (an entity with no browser entry, a
    // monster, race, road or chronicle, and a derived site, is a link to the
    // hook's cell), the place is a cell link.
    [[nodiscard]] godot::Array get_hook_lines() const;
    // The line of one hook in that form (empty for an id the index lacks).
    [[nodiscard]] godot::Dictionary get_hook_line(int64_t hook) const;
    // The lines a civilization's entry ends with: "annals: <place> (<x>,
    // <y>), <state word>" (the place a cell link) when it has annals.
    [[nodiscard]] godot::Array get_civilization_tail(int64_t civilization) const;
    // The lines a faction's entry ends with: for an order with a roll,
    // "roll of battles: <n> battles, <place>, <state word>"; then, when
    // hooks name the faction (HookIndex::of_entity(7, id)), "hooks:" and one
    // line per hook ("  " and the Hooks tab's form).
    [[nodiscard]] godot::Array get_faction_tail(int64_t faction) const;
    // --- The great matter (spec P6-09b 18) ------------------------------------
    // The Hooks tab's first block, Array of Dictionaries {text, links (as
    // get_civilization_block), matter: rank, part} in display order; empty
    // in a world without the stage:
    //   part "title" (bold: true)  "The great matter: <title>"
    //   part "state"               "<label>; <state word>"
    //   part "actors"              "actors: <name> (<actor word>), ..." (entity links; "none")
    //   part "places"              "places: <place> (<place word>), ..." (cell links)
    //   part "keys"                "keys: <thing> at <place>[ (held by <realm>)], ..."
    //   part "dungeons"            "great dungeons: <site> (<tie word>), ..."; a free one
    //                              "<site> (free)", one a lesser matter took "<site> (lesser <rank>: heart)"
    //   part "lesser"              "Lesser: <title> (<label>)", the whole line a link
    //                              "matter<rank>" that expands or folds its block (expanded: bool);
    //                              expanded, its "state" ("  <state word>"), "actors" and "places"
    //                              lines follow, indented by two spaces.
    // A world whose stage chose no matter gives one line of part "none".
    [[nodiscard]] godot::Array get_matter_lines() const;
    // A lesser matter's block shown or folded (follow_link("matter<rank>")
    // does it); emits matter_lines_changed.
    bool toggle_matter(int64_t rank);
    // The lines an actor's or subject's entry ends with (hook type codes 1,
    // 2, 3, 6, 7, 8, 10): "great matter: <actor word> in <title>" or "lesser
    // matter <rank>: <actor word> in <title>" per matter in rank order; the
    // word is "subject" for a subject that is no actor.
    [[nodiscard]] godot::Array get_matter_tail(int64_t type, int64_t id) const;
    // The map's rings (17): Array of {x, y, radius} for the places of matter
    // 1, the heart last with radius 2, the others radius 1; empty unless the
    // marker option "great_matter" is on, the markers are shown and Y = E.
    [[nodiscard]] godot::Array get_matter_rings() const;
    // P6-09e 19, as built (docs/reviews/p6-09e-viewer-notes.md). The block of
    // get_matter_lines is now, for matter 1: "title", "state" (W5), "actors"
    // (each "<name> (<role word>[, <stance word> <toward>[, opposed in this
    // matter]][; side <n>])"), "uncommitted" (the realms and factions of no
    // side and every advocate), "sides_head" ("sides:[ (two-sided)]") and one
    // "side" line per side (seq: n), "heard_head" and one "heard" line per
    // rumour row, "endings_head" and one "ending" line per ending, "places"
    // (with ", side <n>"), "keys" (with the reason), "dungeons",
    // "crosses_head" and one "cross" line per matter it has a link with
    // (other: rank); an expanded lesser matter shows the same parts but the
    // keys and the dungeons, indented by two spaces.
    // get_matter_tail also gives, for a settlement (type 4), one line of part
    // "heard" per rumour row naming it: "heard here: <title> (<of the matter |
    // side <n>: lead>)".
    // The settlements where matter 1 is heard of: Array of {x, y, settlement},
    // one per settlement in rumour order; empty when get_matter_rings is.
    [[nodiscard]] godot::Array get_matter_rumours() const;
    // " [great matter]" and " [lesser <rank>]" for the matters linked to a
    // hook (matter_hook), in rank order; empty when none.
    [[nodiscard]] std::string hook_matter_tags(int64_t hook) const;
    // Whether follow_link would follow a target of this form (c, s, rg, e, f).
    [[nodiscard]] bool can_follow_link(const godot::String& target) const;
    bool browser_back();
    bool browser_forward();
    [[nodiscard]] bool can_browser_back() const;
    [[nodiscard]] bool can_browser_forward() const;
    bool set_follow(bool on);
    [[nodiscard]] bool get_follow() const;
    bool follow_first();
    // Array of {target, name, kind} from worldgen's search (at most 50).
    [[nodiscard]] godot::Array search_names(const godot::String& query) const;
    // 5.1's selection plus scope, group, level, from, to, this_year, follow.
    [[nodiscard]] godot::Dictionary get_selection() const;
    // {civilization, regions, settlements, place (Vector2i, (-1, -1) none),
    // place_event, place_settlement, dim}.
    [[nodiscard]] godot::Dictionary get_highlight() const;
    // The heading of the place detail (3): the hover text of the selected
    // settlement at Y, or "<region name at Y>   |   <holding>"; empty
    // without a place.
    [[nodiscard]] godot::String get_place_text() const;
    // The row of the current list where the events of year Y begin (6.3).
    [[nodiscard]] int64_t get_event_row_at_year(int64_t year) const;
    // The value of layer `region` at a cell; 0 outside, -1 without the layer.
    int64_t get_region_at(int64_t x, int64_t y);

    // --- Playback (P4-06 5.2) ------------------------------------------------
    // Signals: playback_changed() (state, span, speed or skip changed),
    // playback_finished(), ticker_changed().
    // Every method answers false, empty or "stopped" without history.
    // A session over [from, to] (-1: that end of the default span, 3); false
    // for a span outside [0, E] or from > to.
    bool play(int64_t from, int64_t to);
    bool toggle_playback();
    bool stop_playback();
    // 4.2: the only time source; true when the year changed.
    bool playback_advance(int64_t usec);
    // {state, from, to, speed, skip_quiet, clock, stops}; while stopped, from
    // and to are the default span.
    [[nodiscard]] godot::Dictionary get_playback() const;
    [[nodiscard]] godot::PackedInt64Array get_playback_speeds() const;
    bool set_playback_speed(int64_t speed);
    bool step_playback_speed(int64_t delta);
    bool set_playback_skip_quiet(bool on);
    [[nodiscard]] godot::PackedInt64Array get_playback_stop_years() const;
    // Array of {year, event, kind, text, current}, oldest first (6.1).
    [[nodiscard]] godot::Array get_ticker_lines() const;
    // Array of {event, x, y, colour, age, life} (7).
    [[nodiscard]] godot::Array get_flashes() const;

    // C++ only.
    [[nodiscard]] const PlaybackState& playback_state() const noexcept { return playback_; }
    // The model's work of the last playback_advance without its set_year and
    // without the signal handlers, and the ticker and flash part of its
    // arrival, nanoseconds (--bench, 10).
    struct PlaybackTimings {
        int64_t advance = 0;
        int64_t ticker = 0;
        int64_t source = 0;          // the last list and stop recomputation (10: 2 ms)
        int64_t slowest_source = 0;
    };
    [[nodiscard]] const PlaybackTimings& playback_timings() const noexcept { return playback_timings_; }

    // C++ only: the dimming mask of the highlight (one byte per cell, 1 =
    // dimmed; empty when nothing is dimmed), its size, and a counter that
    // changes whenever the mask is rebuilt.
    [[nodiscard]] const std::vector<std::uint8_t>& highlight_mask() const noexcept { return mask_; }
    [[nodiscard]] std::uint32_t highlight_mask_width() const noexcept { return mask_width_; }
    [[nodiscard]] std::uint32_t highlight_mask_height() const noexcept { return mask_height_; }
    [[nodiscard]] int64_t highlight_mask_version() const noexcept { return mask_version_; }
    [[nodiscard]] const BrowserState& browser_state() const noexcept { return browser_; }
    struct BrowserTimings {
        int64_t list_changes = 0;       // event_list_changed emitted
        int64_t highlight_changes = 0;  // highlight_changed emitted
        int64_t mask_rebuilds = 0;
        int64_t slowest_mask_nsec = 0;  // the model's part of a mask rebuild
        int64_t last_mask_nsec = 0;
        int64_t last_year_nsec = 0;     // the browser part of the last year change
        int64_t slowest_year_nsec = 0;
    };
    [[nodiscard]] const BrowserTimings& browser_timings() const noexcept { return browser_timings_; }
    void reset_browser_timings() noexcept { browser_timings_ = {}; }

    // --- C++ only (timings for --bench; presentation side) ---------------------
    struct TerritoryTimings {
        int64_t first_image_usec = -1;  // building the base and the first image
        int64_t redraws = 0;            // in-place redraws since the world opened
        int64_t slowest_redraw_usec = 0;
    };
    [[nodiscard]] const TerritoryTimings& territory_timings() const noexcept { return timings_; }
    [[nodiscard]] const HistoryState& history_state() const noexcept { return history_; }
    // P6-05b: the smooth map of a view (a composite or the territory, once
    // its image is built; kept in step with the territory's year), null for
    // a layer or when it cannot be built; and the rivers drawn over it as
    // lines (empty for a view without a smooth map). C++ only.
    [[nodiscard]] std::shared_ptr<const SmoothMap> smooth_map(int64_t view) const;
    [[nodiscard]] const std::vector<RiverStroke>& river_strokes_of(int64_t view) const;
    struct MarkerTimings {
        int64_t steps = 0;  // marker steps since the world opened
        int64_t total_nsec = 0;
        int64_t slowest_nsec = 0;
        int64_t changes = 0;  // markers_changed emitted
    };
    [[nodiscard]] const MarkerTimings& marker_timings() const noexcept { return marker_timings_; }
    // The steps of the last set_year that changed the year (spec P4-05
    // 12.3), nanoseconds; a step that did not run is 0. The *_signal fields
    // are the time spent in the connected handlers of that signal.
    struct YearChangeSteps {
        int64_t state = 0;           // (a) year_state and the holders
        int64_t draw = 0;            // (b) render_territory into the image
        int64_t image_signal = 0;    // (c) view_image_changed handlers
        int64_t markers = 0;         // (d) markers_at, compare and draw order
        int64_t markers_signal = 0;  // (d) markers_changed handlers
        int64_t legend = 0;          // (e) HistoryState::legend and legend_array
        int64_t browser = 0;         // P4-05 7: highlight, This year list, mask
        int64_t browser_signal = 0;  // P4-05 7: highlight_changed, event_list_changed handlers
        int64_t year_signal = 0;     // (f, g, h) year_changed handlers
        int64_t total = 0;           // the whole set_year
    };
    [[nodiscard]] const YearChangeSteps& last_year_change() const noexcept { return year_steps_; }

protected:
    static void _bind_methods();
    static void bind_browser_methods();   // viewer_model_browser.cpp
    static void bind_playback_methods();  // viewer_model_playback.cpp

private:
    // One entry of get_markers(): which list of the current YearMarkers and
    // the index in it.
    struct MarkerRef {
        worldgen::inspect::MarkerType type = worldgen::inspect::MarkerType::pass;
        std::size_t index = 0;
        // P6-04 17: a derived site; index into HistoryState::derived_sites()
        // (type is then site and means nothing).
        bool derived = false;
        // P6-05 15.1: a group of derived sites; index into
        // HistoryState::site_groups().
        bool group = false;
        // P6-08a 19: a fae focus (a land_mood row id) or a creature place (a
        // creature_place id), id in mood_or_place.
        bool focus = false;
        bool creature = false;
        std::int64_t mood_or_place = 0;
    };
    // Recomputes the marker set (HistoryState::update_markers), rebuilds the
    // draw order and emits markers_changed when it differs.
    void update_markers();
    void rebuild_marker_order();
    [[nodiscard]] godot::Dictionary marker_dictionary(const MarkerRef& ref) const;

    // The browser after a change of selection, filter or year: the list
    // (event_list_changed when it differs), the highlight and its mask
    // (highlight_changed when it differs). list: whether the list may have
    // changed.
    void refresh_browser(bool list);
    void rebuild_mask();
    // Restores a path entry (selection, scope, year).
    void restore_path(const BrowserPathEntry& entry);
    // P5-08: selects (type, id) as select_civilization does (0 clears);
    // the caller has checked the id.
    bool select_entity(int64_t type, int64_t id);
    // The model side of a selection change: refresh, then
    // browser_selection_changed.
    void selection_changed(bool list);
    [[nodiscard]] godot::Dictionary linked_dictionary(const worldgen::history::LinkedText& text) const;

    // Playback (viewer_model_playback.cpp). The list L, holder changes and
    // phase starts handed to PlaybackState (3).
    [[nodiscard]] PlaySource playback_source() const;
    void refresh_playback_source();
    // set_year made by playback (5.3: no pause).
    void playback_set_year(int64_t year);
    // 6.1, 7: the ticker entries and flashes of year y; true when the ticker
    // changed.
    bool playback_arrive(int64_t year);
    // 5.3: a year change not made by playback, while a session is open.
    void playback_outside_change();
    // Starts a session over [p0, p1] (4.4 start rule) and emits.
    void playback_start(int64_t p0, int64_t p1, int64_t start);

    void reset_views();
    bool decode_layer(int64_t layer_index);
    bool build_image(int64_t view_index);
    // The grid of a layer by name, decoded on first use; null if absent or
    // unreadable.
    const worldgen::db::LayerGrid* layer_grid(std::string_view name);
    bool build_territory_image(int64_t view_index);
    void redraw_territory();
    void rebuild_legend();
    // The composite of a composite view; nullopt for territory or a layer.
    [[nodiscard]] std::optional<worldgen::inspect::Composite> composite_of(int64_t view_index) const;

    godot::Ref<WorldFile> world_;
    // Per composite view: the composite, or nullopt for territory (first).
    std::vector<std::optional<worldgen::inspect::Composite>> composites_;
    HistoryState history_;
    std::optional<worldgen::inspect::RockIndex> rock_;  // P6-07a 14.3
    std::optional<worldgen::inspect::PlanIndex> plans_;  // P6-08 22
    std::shared_ptr<const std::vector<PlanShape>> plan_shapes_;
    bool plans_shown_ = true;
    bool veil_shown_ = true;  // P6-08c 11
    bool matter_shown_ = false;  // P6-09b 18: the Great matter box, off by default
    std::vector<int64_t> matter_expanded_;  // the lesser matters whose block is shown, ascending
    BrowserState browser_;
    BrowserTimings browser_timings_;
    PlaybackState playback_;
    PlaybackTimings playback_timings_;
    bool playback_year_ = false;  // the set_year in progress is playback's
    std::vector<std::uint8_t> mask_;
    std::uint32_t mask_width_ = 0;
    std::uint32_t mask_height_ = 0;
    int64_t mask_version_ = 0;
    bool in_year_change_ = false;
    TerritoryTimings timings_;
    MarkerTimings marker_timings_;
    YearChangeSteps year_steps_;
    std::vector<MarkerRef> marker_order_;  // the current set in draw order
    godot::Array markers_array_;           // get_markers(), rebuilt on change
    std::map<std::string, worldgen::inspect::Glyph> glyphs_;  // by glyph name
    std::vector<godot::Ref<WorldLayer>> layers_;   // per layer
    std::vector<godot::Ref<godot::Image>> images_;  // per view
    std::vector<std::shared_ptr<SmoothMap>> smooth_;  // per view (P6-05b)
    std::vector<RiverStroke> rivers_;                 // P6-05b, built with the first smooth map
    bool rivers_built_ = false;
    void build_rivers(const worldgen::db::LayerGrid* water, const worldgen::db::LayerGrid* river,
                      const worldgen::db::LayerGrid* flow_dir);
    godot::Array legend_;                           // of the selected view
    int64_t selected_ = -1;
    godot::String error_code_;
    godot::String error_message_;
};

}  // namespace unmapped
