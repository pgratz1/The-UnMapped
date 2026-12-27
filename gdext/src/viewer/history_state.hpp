#pragma once

// HistoryState: the history of the open world as the viewer model holds it
// (spec P4-03 3.3). C++ only, not registered with Godot, no Godot types.
//
// Read once when a world opens (load_history, P4-01 5.2), with the
// civilization colours (P4-03 7). Holds the current year Y and what depends
// on it: the year state and the holder vector (from worldgen: the viewer
// never decides who holds what, P4-03 6.2; the image is drawn with the
// timeline form of render_territory, r4 9.2), the year-independent base of the territory image once it is built,
// and the holder vector the image was last drawn with, which alone decides
// whether the image has to be redrawn (P4-00 V6). Nothing else is cached
// across a change of Y.
//
// Every answer comes from worldgen's timeline and the history tables; no
// SQL, no event kind tested by id (P4-00 V3, V7).

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/db/reader.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/creature_index.hpp"
#include "worldgen/inspect/geography.hpp"
#include "worldgen/inspect/hook_index.hpp"
#include "worldgen/inspect/matter_index.hpp"
#include "worldgen/inspect/land_mark_index.hpp"
#include "worldgen/inspect/land_mood_index.hpp"
#include "worldgen/inspect/layer_catalogue.hpp"
#include "worldgen/inspect/markers.hpp"
#include "worldgen/inspect/route_index.hpp"
#include "worldgen/inspect/site_index.hpp"
#include "worldgen/inspect/spellbook_index.hpp"
#include "worldgen/inspect/territory.hpp"

#include "viewer/route_strokes.hpp"

namespace unmapped {

enum class HistoryStatus { none, loaded, failed };

// One mark under the year slider (P4-03 4.5, 5.4).
struct YearMark {
    std::int64_t year = 0;
    std::string kind;   // "awakening", "phase" or "present"
    std::string label;  // the tooltip text
};

// The layers the territory base is built from (those of the composite
// regions); null water, river and flow_dir are absent layers.
struct TerritoryLayers {
    const worldgen::db::LayerGrid* elevation = nullptr;
    const worldgen::db::LayerGrid* water = nullptr;
    const worldgen::db::LayerGrid* river = nullptr;
    const worldgen::db::LayerGrid* flow_dir = nullptr;
    const worldgen::db::LayerGrid* biome = nullptr;
    const worldgen::db::LayerGrid* region = nullptr;
};

// Glyph names (P4-04 8.3): "<kind word>[ declining][ capital]", "ruin",
// "faded", "pass", "ring". One to one with the keys of section 5; empty /
// nullopt for a key or name outside them.
[[nodiscard]] std::string marker_glyph_name(worldgen::inspect::GlyphKey key);
[[nodiscard]] std::optional<worldgen::inspect::GlyphKey> marker_glyph_key(std::string_view name);
// P6-08a r2 18: the pixel of a land-mood overlay cell over base: code bits 0
// to 3 the tint (0 none; 3 (mood - 1) + 1 the fill at 4 of 16, + 2 the hatch
// at 8, + 3 the edge ring at 12 with the contrast rule), bit 4 the blight
// core (MOOD_COLOUR_CORE at 12 of 16, after the tint), each by
// draw_land_moods's blend (t a + c (16 - a)) div 16.
[[nodiscard]] worldgen::inspect::Rgb mood_pixel(worldgen::inspect::Rgb base, std::uint8_t code) noexcept;
// P5-06 6.10: the display name of figure `id` (worldgen's
// figure_display_name of its row), "figure <id>" when the world lacks it.
[[nodiscard]] std::string figure_display_name(const worldgen::history::LoadedHistory& history, std::int64_t id);

class HistoryState {
public:
    // Reads the history of a world (P4-03 3.1 steps 2 to 4). Never throws:
    // history_missing gives status none; any other error, out of memory
    // and a FatalError of civilization_colours included, gives failed with
    // worldgen's code name and message. Success: loaded, Y = E.
    void load(const worldgen::db::WorldReader& reader);
    void reset();

    [[nodiscard]] HistoryStatus status() const noexcept { return status_; }
    [[nodiscard]] bool loaded() const noexcept { return status_ == HistoryStatus::loaded; }
    [[nodiscard]] const std::string& error_code() const noexcept { return error_code_; }
    [[nodiscard]] const std::string& error_message() const noexcept { return error_message_; }

    // -1 without history.
    [[nodiscard]] std::int64_t end_year() const noexcept;
    [[nodiscard]] std::int64_t year() const noexcept { return loaded() ? year_ : -1; }
    [[nodiscard]] bool valid_year(std::int64_t y) const noexcept;

    // Y = y and the year state and holders recomputed (3.4 steps 1, 2).
    // False and nothing changed without history or for an invalid year.
    bool set_year(std::int64_t y);

    // Valid only while loaded().
    [[nodiscard]] const worldgen::history::LoadedHistory& history() const { return *history_; }
    [[nodiscard]] const worldgen::history::YearState& state() const noexcept { return state_; }
    [[nodiscard]] std::span<const worldgen::inspect::Rgb> colours() const noexcept { return colours_; }

    // Rows by id; null when there is none.
    [[nodiscard]] const worldgen::db::CivilizationRow* civilization(std::int64_t id) const noexcept;
    [[nodiscard]] const worldgen::db::RaceRow* race(std::int64_t id) const noexcept;
    [[nodiscard]] const worldgen::db::AgeRow* age(std::int64_t id) const noexcept;
    [[nodiscard]] const worldgen::db::PhaseRow* phase(std::int64_t id) const noexcept;
    // The colour of a civilization as 0xRRGGBB; -1 for an unknown id.
    [[nodiscard]] std::int64_t colour_of(std::int64_t civilization) const noexcept;

    // The holding of a region at Y; nullopt for a region the timeline does
    // not have or without history.
    [[nodiscard]] std::optional<worldgen::history::RegionHolding> holding(std::int64_t region) const;
    // The text P4-03 6.1 appends to a cell description for region v at Y
    // ("   |   held by <name> since <Y>", "   |   free since <Y>", "   |   free"),
    // a held region followed by ", ruled by <figure>" or, for a reign the
    // world does not record, ", ruler unrecorded" (P5-06 12, Timeline::ruler_at),
    // empty when nothing is appended.
    [[nodiscard]] std::string holding_text(std::int64_t region) const;
    // FA-01 16.4: ", vassal of <overlord name>" when civ has an overlord at Y,
    // then ", vassals: <n>" when it has n > 0 vassals at Y; empty otherwise.
    [[nodiscard]] std::string vassal_text(std::int64_t civ) const;
    // The name of region v at Y (Timeline::region_name, P4-01 r3 16.5,
    // P5-12): nullopt without history or for a region the timeline lacks.
    [[nodiscard]] std::optional<std::string> region_name(std::int64_t region) const;

    // Counts of P4-03 3.5 at Y.
    [[nodiscard]] std::int64_t regions_held() const noexcept;
    [[nodiscard]] std::int64_t settlements_standing() const noexcept;
    [[nodiscard]] std::int64_t wars() const noexcept;

    // The step targets of 3.2; nullopt when there is none.
    [[nodiscard]] std::optional<std::int64_t> previous_event_year() const;
    [[nodiscard]] std::optional<std::int64_t> next_event_year() const;
    [[nodiscard]] std::optional<std::int64_t> previous_change_year() const;
    [[nodiscard]] std::optional<std::int64_t> next_change_year() const;

    // P4-03 5.4: ascending year; ties awakening, phase, present.
    [[nodiscard]] std::vector<YearMark> year_marks() const;

    // The territory legend at Y (P4-03 6.4); biomes is the world's table
    // `biome`.
    [[nodiscard]] std::vector<worldgen::inspect::LegendEntry> legend(
        std::span<const worldgen::inspect::BiomeRecord> biomes) const;
    // The tooltip of a territory legend row (P4-03 r4 6.4): the longer
    // explanation of a border row, empty for every other label.
    [[nodiscard]] static std::string_view legend_tooltip(std::string_view label) noexcept;

    // --- The territory image -------------------------------------------------
    // Builds the year-independent base once (P4-03 3.1 step 5). Returns
    // worldgen's problem text when the layers do not suit the composite
    // regions (nothing built), else nullopt.
    std::optional<std::string> build_base(const TerritoryLayers& layers,
                                          std::span<const worldgen::inspect::BiomeColour> biome_table);
    [[nodiscard]] bool has_base() const noexcept { return base_.has_value(); }
    // The base once built, else nullptr (FA-01 16.4: check V0 renders with it).
    [[nodiscard]] const worldgen::inspect::TerritoryBase* base() const noexcept {
        return base_ ? &*base_ : nullptr;
    }
    [[nodiscard]] std::uint32_t base_width() const noexcept { return base_ ? base_->width() : 0U; }
    [[nodiscard]] std::uint32_t base_height() const noexcept { return base_ ? base_->height() : 0U; }
    // Whether the image drawn last is not the one of Y (never drawn, or the
    // holders differ).
    [[nodiscard]] bool needs_draw() const noexcept;
    // render_territory(base, timeline, colours, Y, 1) into out (3 width height
    // bytes); the drawn holder vector becomes Y's. FatalError from worldgen
    // passes through (a size mismatch: a caller's bug).
    void draw(std::span<std::uint8_t> out);
    // P6-05b: the territory of Y without rivers and borders (render_territory
    // on TerritoryBase::build_bare, built with the base) into out; nothing
    // without a base. The holders and overlords of Y (territory_holders,
    // territory_overlords).
    void draw_bare(std::span<std::uint8_t> out) const;
    [[nodiscard]] const std::vector<std::int64_t>& holders() const noexcept { return holders_; }
    [[nodiscard]] const std::vector<std::int64_t>& overlords() const noexcept { return overlords_; }
    // The image must be drawn again from scratch (e.g. it was dropped).
    void forget_drawn() noexcept { drawn_valid_ = false; }

    // --- Markers (spec P4-04 8.1) --------------------------------------------
    // Loaded with the history (MarkerIndex::load); a failure leaves the
    // history loaded and the markers unavailable, with worldgen's code and
    // message.
    [[nodiscard]] bool markers_available() const noexcept { return loaded() && markers_.has_value(); }
    [[nodiscard]] const std::string& markers_error_code() const noexcept { return markers_error_code_; }
    [[nodiscard]] const std::string& markers_error_message() const noexcept { return markers_error_message_; }
    [[nodiscard]] bool markers_enabled() const noexcept { return markers_enabled_; }
    [[nodiscard]] const worldgen::inspect::MarkerOptions& marker_options() const noexcept { return marker_options_; }
    // Sets the flag or the options (nothing else); call update_markers next.
    void set_markers_enabled(bool on) noexcept { markers_enabled_ = on; }
    void set_marker_options(const worldgen::inspect::MarkerOptions& options) noexcept { marker_options_ = options; }
    // Recomputes the marker set of Y (empty when disabled or unavailable)
    // into a scratch set; when it differs from the current one (the lists,
    // P5-11 with the artifacts; the year alone is no difference), swaps it in and returns true.
    // The time it took is kept for --bench.
    bool update_markers();
    // The current set: the markers of Y, empty when disabled or unavailable.
    [[nodiscard]] const worldgen::inspect::YearMarkers& markers() const noexcept { return markers_current_; }
    [[nodiscard]] const worldgen::inspect::MarkerIndex* marker_index() const noexcept {
        return markers_ ? &*markers_ : nullptr;
    }
    [[nodiscard]] std::int64_t last_marker_step_nsec() const noexcept { return last_marker_step_nsec_; }

    // --- Mountain depths (spec P5-07 11.2) -------------------------------------
    // The text a mine's hover gains at Y: ", delved <mine_depth_word(d)>" when
    // Timeline::mine_depth_at(site, Y) = d >= 1, then ", sealed in <year>"
    // when the horror its deep_woken woke was sealed by Y; empty otherwise.
    [[nodiscard]] std::string mine_depth_text(std::int64_t site) const;
    // The same for a settlement's warren (items 1 and 4): ", warrens delved
    // <word>" when Timeline::warren_depth_at(settlement, Y) = d >= 1, then
    // ", sealed in <year>" when the horror woken in its warren (a deep_woken
    // without a site at that settlement) was sealed by Y.
    [[nodiscard]] std::string warren_text(std::int64_t settlement) const;

    // --- Pantheon and cults (spec P5-08 11.2) ----------------------------------
    // The hover text of a shrine, temple or sanctum (site kinds 5 to 7):
    // "<name> (<shrine_word> <god name>), since <year>", "<name> (temple of
    // <cult name>), since <year>", "<name> (sanctum of the hidden cult <cult
    // name>), since <year>", and (FA-02 13.4) for a kind 7 site opened by a
    // cult_uncovered "<name> (refuge of the faithful of <cult name>, driven
    // from <settlement name>), since <year>"; a temple ended by Y gains ", <ending> in <year>"
    // (ending 4 lost, 7 abandoned, 8 suppressed). Empty for a site of
    // another kind or an id the world lacks. The god is the `god` participant
    // of the shrine's divine_mark, the cult the `faction` participant of the
    // site's origin event.
    [[nodiscard]] std::string faith_site_text(std::int64_t site) const;
    // The text a standing settlement's hover gains at Y: "; <faith_site_text>"
    // for each shrine and temple of the settlement founded by Y, ascending
    // site id (a temple ended by Y with its ending and year).
    [[nodiscard]] std::string settlement_faith_text(std::int64_t settlement) const;
    // FA-02 13.4: the text a standing settlement's hover gains at Y,
    // ", hidden cult: <name>[, <name>]" for the followings of
    // Timeline::hidden_at(settlement, Y) (always shown: the viewer is a map of
    // the world file, Q-FA-02-4); empty when none.
    [[nodiscard]] std::string hidden_cult_text(std::int64_t settlement) const;
    // The name of cult (faction) `id`, "cult <id>" when the world lacks it.
    [[nodiscard]] std::string cult_name(std::int64_t id) const;

    // --- Guilds (spec FA-03 13.4) ----------------------------------------------
    // The hover text of a guild house (site kind 8): "<name> (house of <guild
    // name>), since <year>"; the guild is the one whose Timeline::
    // guild_house_at(g, Y) is the site, else the `faction` participant of the
    // site's origin event. Empty for a site of another kind or an id the
    // world lacks.
    [[nodiscard]] std::string guild_house_text(std::int64_t site) const;
    // The text a standing settlement's hover gains at Y: ", guilds: <name>[,
    // <name>]" for the guilds of Timeline::chapters_at(settlement, Y),
    // ascending faction id (hidden guilds shown, as hidden cults are; reading
    // G-R5); empty when none.
    [[nodiscard]] std::string guilds_text(std::int64_t settlement) const;

    // --- Orders (spec FA-04 14.4) ----------------------------------------------
    // The hover text of an order seat (site kind 9): "<name> (seat of <order
    // name>), since <year>", then ", keeping watch" while the order keeps
    // watch at Y, and ", taken in <year>" (ending 9), ", abandoned in <year>"
    // (7) or ", ended in <year>" once the seat has ended by Y. The order is
    // the one whose Timeline::order_seat_at(o, Y) is the site, else the
    // `order` participant of the site's origin event. Empty for a site of
    // another kind or an id the world lacks.
    [[nodiscard]] std::string order_seat_text(std::int64_t site) const;
    // The text a standing settlement's hover gains at Y: ", orders: <name>[,
    // <name>]" for Timeline::orders_in(settlement, Y); empty when none.
    [[nodiscard]] std::string orders_text(std::int64_t settlement) const;
    // The state of order `id` at Y: "serving" (it serves its founding
    // realm), "in exile" (another realm), "keeping watch" (none), "disbanded"
    // (ended by Y); empty for an id that is no order.
    [[nodiscard]] std::string order_state_at(std::int64_t id) const;
    // The name of faction `id`, "<fallback> <id>" when it has none.
    [[nodiscard]] std::string faction_name(std::int64_t id, const char* fallback) const;

    // --- Roads, harbours and sea routes (spec P6-02 14.4) ----------------------
    // The hover text of a harbour (site kind 10): "<name> (harbour of <realm
    // name>), since <year>", the realm the site's founder. Empty for a site
    // of another kind or an id the world lacks.
    [[nodiscard]] std::string harbour_text(std::int64_t site) const;
    // The text a standing settlement's hover gains at Y: ", roads: <n>", n the
    // links in force at Y (Timeline::roads_at, roads and sea routes) with the
    // settlement at an end; empty when none.
    [[nodiscard]] std::string roads_text(std::int64_t settlement) const;

    // --- Drawn routes (spec P6-03 18) ------------------------------------------
    // The road table, read with the history through worldgen's one reader
    // (RoadIndex::load, P6-03 14), and the water layer the casing needs. A
    // failure leaves the history and the markers loaded and the routes
    // unavailable, with worldgen's code and message.
    [[nodiscard]] const worldgen::inspect::RoadIndex* road_index() const noexcept {
        return roads_ ? &*roads_ : nullptr;
    }
    [[nodiscard]] std::span<const std::uint8_t> route_water() const noexcept { return route_water_; }
    [[nodiscard]] const std::string& routes_error_code() const noexcept { return routes_error_code_; }
    [[nodiscard]] const std::string& routes_error_message() const noexcept { return routes_error_message_; }
    // Whether routes are drawn at all: markers available and on, and a road
    // table with rows.
    [[nodiscard]] bool routes_drawn() const noexcept;
    // worldgen's draw_routes (P6-03 17) for Y with the current marker options
    // into rgb (3 width height bytes, scale 1); nothing when routes_drawn() is
    // false. The one path from the model to the route pixels: the map's
    // overlay and the check's marker images both come from it (M26).
    void draw_routes(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height) const;
    // Recomputes the overlay of Y: the cells draw_routes paints and their
    // colours, ascending cell, and the rows in force and the old roads of Y
    // for the hover. True when the overlay differs from the one before.
    bool update_routes();
    [[nodiscard]] const std::vector<std::uint32_t>& route_cells() const noexcept { return route_cells_; }
    [[nodiscard]] const std::vector<std::uint8_t>& route_rgb() const noexcept { return route_rgb_; }
    // The map side the overlay is for (0 when there is none).
    [[nodiscard]] std::uint32_t route_map_size() const noexcept { return route_n_; }
    // The text the cell hover gains at Y for the routes drawn at (x, y)
    // (18, "Hover"): the first of a road (core or casing: the in-force road
    // of smallest id with a cell at or 8-next to (x, y)), a trail dot, a sea
    // route dash, an old road; " (and <n> more)" when more rows of that
    // class meet there. Only classes whose box is on; empty when none.
    // P6-05a: with whole, a trail or sea route is named on any cell of its
    // chain, not only on its dot or dash cells (the map then draws them in
    // screen space, where the dashes no longer follow the cells).
    [[nodiscard]] std::string route_text(std::int64_t x, std::int64_t y, bool whole = false) const;
    // P6-05a: the routes of Y as strokes (route_strokes.hpp), for the map's
    // screen-space drawing when zoomed in: the same rows and boxes as
    // draw_routes, in its order; rebuilt by update_routes, each row's
    // geometry smoothed once per world.
    [[nodiscard]] const std::vector<RouteStroke>& route_strokes() const noexcept { return route_strokes_; }
    // P6-06a 2.9: the positions in a row's chain of the first and last cell
    // of its crossing when it is a ferry road (trace 4, RoadIndex::ferry);
    // empty otherwise.
    [[nodiscard]] std::optional<std::pair<std::size_t, std::size_t>> ferry_span(
        const worldgen::inspect::RoadRow& row) const;
    // Whether the cell is on the crossing of row (a ferry road).
    [[nodiscard]] bool on_crossing(const worldgen::inspect::RoadRow& row, std::int32_t cell) const;
    // Whether the world has a ferry road (a row of trace 4), whatever the
    // year: the key list's row `ferry` while Roads is on.
    [[nodiscard]] bool has_ferry() const noexcept;

    // --- Derived sites and dungeons (spec P6-04 17) ---------------------------
    // The sites of the world through worldgen's one reader (SiteIndex::load,
    // P6-04 13), read with the history after the routes. A failure leaves the
    // history, the markers and the routes as they are and no derived site
    // drawn, with worldgen's code and message (shown as the routes' error is).
    [[nodiscard]] const worldgen::inspect::SiteIndex* site_index() const noexcept {
        return sites_ ? &*sites_ : nullptr;
    }
    [[nodiscard]] const std::string& sites_error_code() const noexcept { return sites_error_code_; }
    [[nodiscard]] const std::string& sites_error_message() const noexcept { return sites_error_message_; }
    // The derived sites drawn at Y (SiteIndex::derived(Y), battlefields
    // while the option battlefields is on, barrows, tombs and graves while
    // tombs is on; P6-04a: then the dens of Y while dens is on), ascending id; empty while the markers are off or
    // unavailable. Recomputed by update_markers, which reports a change of
    // this list as a change of the markers.
    [[nodiscard]] const std::vector<std::int64_t>& derived_sites() const noexcept { return derived_current_; }
    // worldgen's draw_site_markers (P6-04 16.2) for Y with the current
    // options into rgb (3 width height bytes, scale 1); nothing while the
    // markers are off or unavailable or there is no index. With draw_routes
    // before it and draw_markers after it, the one path from the model to
    // the pixels of the markers (M27).
    void draw_site_markers(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height) const;
    // The hover text of a derived site (17, "Hover"): a battlefield, barrow,
    // tomb or grave, followed by its dungeon_text. Empty for another id.
    [[nodiscard]] std::string derived_site_text(std::int64_t site) const;
    // (r3, L-S9) The hover of a burial ground, for any tomb at its cell:
    // "burial ground of <settlement>, <n> tombs", then for each notable tomb
    // (one with a dungeon row) of tombs_at(cell, Y), ascending id, at most
    // four, "; <figure> of <civilization>, died <year>" and its dungeon_text;
    // "; and <k> more" past four. derived_site_text gives it for a tomb whose
    // cell holds two or more tombs at Y.
    [[nodiscard]] std::string burial_ground_text(std::int64_t site) const;
    // "; dungeon: <origin word>, <levels> levels[, <inhabitant word>
    // <name>][, holds <goal>]" for a site with a dungeon row, else empty.
    // P6-04a 16 adds ", beasts <plural>" and ", drawn <kind name>", the
    // lesser goals ("the <class> of <figure>", "a <quality> <class>[ of
    // <civilization>]", "a cache of <cache word>, worth <worth>"), " (carried
    // off)" after a carried artifact, and "; also <prize>, ..." for the other
    // prizes in rank order, at most three, then " and <k> more".
    [[nodiscard]] std::string dungeon_text(std::int64_t site) const;
    // P6-04a 16: one prize as the dungeon text names it.
    [[nodiscard]] std::string prize_text(const worldgen::inspect::PrizeRow& prize) const;
    // P6-04a 16: a den's hover, "den[ of <tenant>] where <artifact> was
    // <lost|cast out>, <year>" and its dungeon_text; the tenant a beast's
    // plural in lower case, or a drawn monster kind's noun (reading 1 of the
    // viewer notes). Empty for another id.
    [[nodiscard]] std::string den_text(std::int64_t site) const;
    // P6-04a 16: the dungeon text of the fallen temple (a kind 6 site ended
    // by Y) where the artifact is enshrined at Y; empty otherwise. The hover
    // of the artifact's glyph appends it, as a fallen temple has no glyph.
    [[nodiscard]] std::string fallen_temple_text(std::int64_t artifact) const;
    // P6-04a 16: a beast's plural in lower case; a monster kind's name and noun.
    [[nodiscard]] std::string beast_plural(std::int64_t beast) const;
    [[nodiscard]] std::string monster_kind_name(std::int64_t kind) const;
    [[nodiscard]] std::string monster_kind_noun(std::int64_t kind) const;
    // P6-04a 16: the monster of a lair, by name: the dungeon's monster
    // inhabitant, else the site's monster; "a monster" when neither.
    [[nodiscard]] std::string lair_keeper_name(std::int64_t site) const;
    // P6-09a 15: the text a cell's hover gains at Y for the lairs (sites of
    // kind 1) at (x, y), ascending id, "   |   <lair>[; <lair>]": a lair
    // held at Y (origin_year <= Y, not yet ended) reads "<name> (lair of
    // <monster>)"; one its monster had moved from by Y (ending 10,
    // ended_year <= Y) reads worldgen's former_lair_text, "<name> (former
    // lair of <monster>), left in <year>". A lair ended otherwise adds
    // nothing. Empty without a history.
    [[nodiscard]] std::string lair_text(std::int64_t x, std::int64_t y) const;
    // The dungeon text of the ruin of a settlement: its derived ruin (kind
    // 15), else a lair on it (a kind 1 site whose settlement it is, the
    // fallen fortress of 8.1); empty when neither has a dungeon.
    [[nodiscard]] std::string ruin_dungeon_text(std::int64_t settlement) const;
    // "<site word> (<x>, <y>)" of a site, empty for an id the index lacks.
    [[nodiscard]] std::string site_place_text(std::int64_t site) const;
    // The figures whose resting place (rest(f), 7.1) is the site, ascending id.
    [[nodiscard]] std::vector<std::int64_t> resting_figures(std::int64_t site) const;
    // The figure a tomb or grave is for (the one resting there, else the
    // figure of its origin event); 0 when none.
    [[nodiscard]] std::int64_t buried_figure(std::int64_t site) const;

    // --- Grouped sites and the burial headstone (spec P6-05 15, 16) ---------
    // The groups of SiteIndex derived sites at Y (worldgen's site_groups with
    // the current options), recomputed by update_markers with the derived
    // list (a change counts as a change of the markers); empty while the
    // markers are off or unavailable.
    [[nodiscard]] const std::vector<worldgen::inspect::SiteGroup>& site_groups() const noexcept {
        return groups_current_;
    }
    // Whether a derived site is a member of a group at Y (drawn only when
    // the map is zoomed in past SITE_GROUP_ZOOM).
    [[nodiscard]] bool grouped(std::int64_t site) const;
    // The hover of group i: "<n> sites: <b> battlefields, <r> barrows, <g>
    // graves, <first year> to <last year>; zoom in to see them".
    [[nodiscard]] std::string site_group_text(std::size_t index) const;
    // The cell at which a derived site's glyph is drawn: a burial ground's
    // tomb by worldgen's burial_glyph_offset from its settlement's cell (15.2),
    // every other site at its cell. {0, 0} for an id the index lacks.
    [[nodiscard]] std::array<std::int64_t, 2> derived_glyph_cell(std::int64_t site) const;

    // --- Land marks (spec P6-05 14.1, 16) -------------------------------------
    // The land marks through worldgen's one reader (LandMarkIndex::load),
    // read after the sites. A failure leaves everything else as it is and no
    // mark drawn, with worldgen's code and message.
    [[nodiscard]] const worldgen::inspect::LandMarkIndex* land_mark_index() const noexcept {
        return marks_ ? &*marks_ : nullptr;
    }
    [[nodiscard]] const std::string& marks_error_code() const noexcept { return marks_error_code_; }
    [[nodiscard]] const std::string& marks_error_message() const noexcept { return marks_error_message_; }
    // Whether marks are drawn: markers available and on, the option
    // land_marks on, and an index with rows.
    [[nodiscard]] bool land_marks_drawn() const noexcept;
    // worldgen's draw_land_marks for Y with the current options into rgb
    // (3 width height bytes, scale 1); nothing when land_marks_drawn() is
    // false. With draw_routes, draw_site_markers and draw_markers after it,
    // the one path from the model to the pixels of the overlay (M28).
    void draw_land_marks(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height) const;
    // Recomputes the mark overlay of Y from worldgen's shown_land_marks
    // (P6-06a 15.1): the shown cells, ascending, each with 4 bytes (kind,
    // old 0 or 1, ring 0 or 1, 0); the point marks with a ring (radius 2 or
    // more, kind != 8) shown somewhere, and each shown cell's slot in that
    // list (UINT32_MAX when its mark has none). The map view draws each
    // cell as land_mark_pixel. Recomputed only when the marks in force or
    // the old marks change in number (marks never end). True when the
    // overlay differs from the one before.
    bool update_land_marks();
    [[nodiscard]] const std::vector<std::uint32_t>& mark_cells() const noexcept { return mark_cells_; }
    [[nodiscard]] const std::vector<std::uint8_t>& mark_tints() const noexcept { return mark_tints_; }
    [[nodiscard]] const std::vector<MarkRing>& mark_rings() const noexcept { return mark_rings_; }
    [[nodiscard]] const std::vector<std::uint32_t>& mark_slots() const noexcept { return mark_slots_; }
    [[nodiscard]] std::uint32_t mark_map_size() const noexcept { return mark_n_; }
    // 16: the text a hover gains at (x, y) at Y: "; marked: <kind word>
    // (<source word>, <year>)" for each covering mark, youngest first (P6-06a
    // 4: larger year, then larger id), at most four, then "; and <k> more"; a region mark reads "(<source word>
    // of <region name at Y>, <year>)". Empty when none or not drawn.
    [[nodiscard]] std::string land_mark_text(std::int64_t x, std::int64_t y) const;
    // "<kind word> at (<x>, <y>)" of a mark, then ", <radius> cells" or ",
    // the whole region"; empty for an id the index lacks.
    [[nodiscard]] std::string land_mark_place_text(std::int64_t id) const;

    // --- Land moods and creatures of place (spec P6-08a 18, 19) ---------------
    // Through worldgen's readers (LandMoodIndex::load after the land marks,
    // CreatureIndex::load after it); a failure leaves the rest loaded, with
    // worldgen's code and message.
    [[nodiscard]] const worldgen::inspect::LandMoodIndex* land_mood_index() const noexcept {
        return moods_ ? &*moods_ : nullptr;
    }
    [[nodiscard]] const worldgen::inspect::CreatureIndex* creature_index() const noexcept {
        return creatures_ ? &*creatures_ : nullptr;
    }
    [[nodiscard]] const std::string& moods_error_code() const noexcept { return moods_error_code_; }
    [[nodiscard]] const std::string& moods_error_message() const noexcept { return moods_error_message_; }
    [[nodiscard]] const std::string& creatures_error_code() const noexcept { return creatures_error_code_; }
    [[nodiscard]] const std::string& creatures_error_message() const noexcept { return creatures_error_message_; }
    // Moods drawn: markers available and on, the option moods on, an index
    // with rows. Creatures drawn likewise with the option creatures.
    [[nodiscard]] bool land_moods_drawn() const noexcept;
    [[nodiscard]] bool creatures_drawn() const noexcept;
    // worldgen's draw_land_moods for Y with the current options (scale 1);
    // nothing when land_moods_drawn() is false.
    void draw_land_moods(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height) const;
    // worldgen's draw_creature_glyphs for Y with the current options (scale 1).
    void draw_creature_glyphs(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height) const;
    // Recomputes the mood overlay of Y: draw_land_moods over a black buffer,
    // each tinted cell decoded exactly into its mood_pixel code. True when
    // the overlay differs from the one before.
    bool update_land_moods();
    [[nodiscard]] const std::vector<std::uint32_t>& mood_cells() const noexcept { return mood_cells_; }
    [[nodiscard]] const std::vector<std::uint8_t>& mood_codes() const noexcept { return mood_codes_; }
    [[nodiscard]] std::uint32_t mood_map_size() const noexcept { return mood_n_; }
    // 19: "; mood: <mood word> (<source word>, <from_year>[ to <to_year>])"
    // per row holding at Y over (x, y), ascending id, at most three, then
    // "; and <k> more", then "; blighted waste" in a C1 core. Empty when
    // moods are not drawn.
    [[nodiscard]] std::string land_mood_text(std::int64_t x, std::int64_t y) const;
    // The foci holding at Y (F1 to F3 rows), ascending id, while moods are drawn.
    [[nodiscard]] std::vector<std::int64_t> foci_shown() const;
    // The creature places shown at Y (14.2: from the latest of the year of
    // event and the site's origin_year), ascending id, while creatures are drawn.
    [[nodiscard]] std::vector<std::int64_t> creatures_shown() const;
    // The foci and creature places of the current marker set (computed by
    // update_markers with foci_shown and creatures_shown; a change of either
    // is a change of the markers).
    [[nodiscard]] const std::vector<std::int64_t>& focus_markers() const noexcept { return focus_current_; }
    [[nodiscard]] const std::vector<std::int64_t>& creature_markers() const noexcept { return creature_current_; }
    // The year from which place id is shown (14.2).
    [[nodiscard]] std::int64_t creature_from_year(std::int64_t id) const;
    // A focus glyph's hover: "fae <ring|grove|spring> of the fae wood of
    // <region name at Y>, since <from_year>".
    [[nodiscard]] std::string focus_text(std::int64_t id) const;
    // A creature glyph's hover: worldgen's creature_why_text.
    // [r2] with sought: a friendly kind's text ends "; sought for: <quest word>"
    // (the glyph's hover; the browser and dungeon lines use the why text alone).
    [[nodiscard]] std::string creature_text(std::int64_t id, bool sought = false) const;
    // 19: the occupant of a dungeon when it is a creature place (tenant or
    // successor): "; creatures: <creature_why_text>"; empty otherwise.
    [[nodiscard]] std::string occupant_text(std::int64_t site) const;

    // --- Spellbooks (spec P6-06 12) -------------------------------------------
    // The copies of the books through worldgen's one reader
    // (SpellbookIndex::load), read after the land marks. A failure leaves
    // everything else as it is and no copy shown, with worldgen's code and
    // message.
    [[nodiscard]] const worldgen::inspect::SpellbookIndex* spellbook_index() const noexcept {
        return spellbooks_ ? &*spellbooks_ : nullptr;
    }
    [[nodiscard]] const std::string& spellbooks_error_code() const noexcept { return spellbooks_error_code_; }
    [[nodiscard]] const std::string& spellbooks_error_message() const noexcept { return spellbooks_error_message_; }
    // The book row of an id, null when the world lacks it.
    [[nodiscard]] const worldgen::db::BookRow* book(std::int64_t id) const noexcept;
    // Whether a copy is named by the hovers at Y (a reading of the viewer
    // notes): from the year of its event and of its book on; the state word
    // is the present's.
    [[nodiscard]] bool copy_shown(const worldgen::inspect::SpellbookRow& row) const;
    // "; books: <title> (<state word>)" for the copies at a site shown at Y,
    // in row id order, at most three, then " and <k> more"; empty when none.
    [[nodiscard]] std::string books_text(std::int64_t site) const;
    // "; books: <title> (plundered from <site name>)" for the plundered
    // copies (site 0) in a settlement, the same limits; empty when none.
    [[nodiscard]] std::string plundered_books_text(std::int64_t settlement) const;
    // P6-06a 4.1: "; books: <title> (left at <site name>)" for the copies of
    // state 2 (left) whose site belongs to the settlement (site.settlement),
    // shown at Y, in row id order, the same limits; empty when none. Appended
    // to a ruin's hover.
    [[nodiscard]] std::string left_books_text(std::int64_t settlement) const;
    // The name a copy line gives a site: its name; else its settlement's
    // name; else its site word ("tomb").
    [[nodiscard]] std::string copy_site_name(std::int64_t site) const;

    // --- Quest hooks and chronicles (spec P6-07 14) ---------------------------
    // The hooks and chronicles through worldgen's one reader
    // (HookIndex::load, which reads the chronicles first), read after the
    // spellbooks. A failure leaves everything else as it is, with worldgen's
    // code and message.
    [[nodiscard]] const worldgen::inspect::HookIndex* hook_index() const noexcept {
        return hooks_ ? &*hooks_ : nullptr;
    }
    [[nodiscard]] const std::string& hooks_error_code() const noexcept { return hooks_error_code_; }
    [[nodiscard]] const std::string& hooks_error_message() const noexcept { return hooks_error_message_; }
    // Whether the hovers name hooks and chronicles: the index is read and
    // the shown year is E (hooks and chronicles are the present).
    [[nodiscard]] bool quest_hovers_shown() const noexcept;
    // The title of a template (its quest_template row), "template <id>" when absent.
    [[nodiscard]] std::string hook_template_title(int templ) const;
    // The name of an entity of a hook type code (1 to 12, P6-07 5.1): the
    // record's name; a figure's display name; a site as copy_site_name; a
    // road "the road from <a> to <b>"; a chronicle as chronicle_name.
    [[nodiscard]] std::string hook_entity_name(int type, std::int64_t id) const;
    // "<kind word> of <subject name>" ("annals of <realm>", "roll of
    // battles of <order>"); a reading of 14, which writes the subject first.
    [[nodiscard]] std::string chronicle_name(const worldgen::inspect::ChronicleEntry& row) const;
    // The name of a chronicle's place: its site's (copy_site_name), else its settlement's.
    [[nodiscard]] std::string chronicle_place_name(const worldgen::inspect::ChronicleEntry& row) const;
    // The cell of a chronicle's place (its site's, else its settlement's); nullopt when unknown.
    [[nodiscard]] std::optional<std::array<std::int64_t, 2>> chronicle_cell(
        const worldgen::inspect::ChronicleEntry& row) const;
    // The name of a hook's place: its site's, else its settlement's, else its region's at E.
    [[nodiscard]] std::string hook_place_name(const worldgen::inspect::HookEntry& row) const;
    // The hooks whose place is the settlement (site 0), whose target is it,
    // or that hold it in a parameter of type 4; ascending id.
    [[nodiscard]] std::vector<const worldgen::inspect::HookEntry*> hooks_at_settlement(std::int64_t settlement) const;
    // "; hooks: <title>[, <title>]" for the hooks that point at the sites (P6-07 2), distinct titles
    // in hook id order, at most three, then " and <k> more"; empty when none or not shown.
    [[nodiscard]] std::string hooks_sites_text(const std::vector<std::int64_t>& sites) const;
    // The same for the hooks of hooks_at_settlement.
    [[nodiscard]] std::string hooks_settlement_text(std::int64_t settlement) const;
    // "; chronicles: <chronicle name> (<state word>)" for the chronicles at
    // the sites (ChronicleIndex::at_site), the same limits.
    [[nodiscard]] std::string chronicles_sites_text(const std::vector<std::int64_t>& sites) const;
    // The same for the chronicles in a settlement with no site (at_settlement).
    [[nodiscard]] std::string chronicles_settlement_text(std::int64_t settlement) const;
    // Both, as a site's or a settlement's hover ends.
    // (P6-09b 18: then the matters' part, matter_site_text.)
    [[nodiscard]] std::string quest_site_text(std::int64_t site) const {
        return hooks_sites_text({site}) + chronicles_sites_text({site}) + matter_sites_text({site});
    }
    [[nodiscard]] std::string quest_settlement_text(std::int64_t settlement) const {
        return hooks_settlement_text(settlement) + chronicles_settlement_text(settlement) +
               matter_settlement_text(settlement);
    }

    // --- The great matter (spec P6-09b 18) -----------------------------------
    // The matters through worldgen's one reader (MatterIndex::load), read
    // after the hooks; null when the world lacks the stage's tables or the
    // read failed (the error then says why; everything else stays loaded).
    [[nodiscard]] const worldgen::inspect::MatterIndex* matter_index() const noexcept {
        return matters_ ? &*matters_ : nullptr;
    }
    [[nodiscard]] const std::string& matters_error_code() const noexcept { return matters_error_code_; }
    [[nodiscard]] const std::string& matters_error_message() const noexcept { return matters_error_message_; }
    // Whether the hovers and the map name the matters: the index is read and
    // the shown year is E (a matter is the present).
    [[nodiscard]] bool matter_hovers_shown() const noexcept;
    // The label of a kind (matter_kind.label); "kind <n>" when the world lacks it.
    [[nodiscard]] std::string matter_kind_label(int kind) const;
    // "great matter" for rank 1, "lesser matter <rank>" after.
    [[nodiscard]] static std::string matter_rank_text(int rank);
    // The name of a matter's place: its site's (hook_entity_name 9), else its
    // settlement's, else its region's at E.
    [[nodiscard]] std::string matter_place_name(const worldgen::inspect::MatterPlace& place) const;
    // A site in the great-matter block (L-B19): "the ruin of <settlement>",
    // "the grave of <figure>", else hook_entity_name(9, site).
    [[nodiscard]] std::string matter_site_name(std::int64_t site) const;
    // The name of a key's thing (types 10, 12, 21, 23).
    [[nodiscard]] std::string matter_key_name(const worldgen::inspect::MatterKey& key) const;
    // The owner of a great structure as (hook type code 9 or 4, id); (0, 0)
    // when the structure tables were not read.
    struct GreatDungeon {
        std::int64_t structure = 0;
        int matter = 0, tie = 0;
        int owner_type = 0;
        std::int64_t owner_id = 0;
    };
    [[nodiscard]] const std::vector<GreatDungeon>& great_dungeons() const noexcept { return great_dungeons_; }
    // "; great matter: <place word>" (rank 1) or "; lesser matter <rank>:
    // <place word>" for each matter with a place at one of the sites, in rank
    // order, then "; great dungeon: <tie word>" for each great structure
    // owned by one of them; empty when none or not shown.
    [[nodiscard]] std::string matter_sites_text(const std::vector<std::int64_t>& sites) const;
    // The same for a settlement: the places with no site in it, the sites
    // its glyph stands for (its derived ruin, a lair on its ruin, its ended
    // sites such as a hold's sealed delvings) and a great hold of its own.
    [[nodiscard]] std::string matter_settlement_text(std::int64_t settlement) const;
    // The same for a cell's own hover: the places that no glyph stands for
    // or whose glyph may be hidden (a region's or a bare cell's place, forms
    // 3 and 4; a lair; an ended site of history; a ruin, whose glyph the
    // Faded box hides) at the cell.
    [[nodiscard]] std::string matter_cell_text(std::int64_t x, std::int64_t y) const;
    // --- Sides and choice (spec P6-09e 19) -----------------------------------
    // The name of any entity a matter row names: a site as matter_site_name,
    // a lesser item (21) and a copy (23) as matter_key_name, a structure (24)
    // by its owner, an event (20) as "event <id>", else hook_entity_name.
    [[nodiscard]] std::string matter_entity_name(int type, std::int64_t ref) const;
    // W5: whether the matter's subject monster is asleep at E.
    [[nodiscard]] bool matter_subject_asleep(const worldgen::inspect::MatterEntry& m) const;
    // "<want word> <object>" through worldgen's matter_object_phrase (W1, W2,
    // W6) with the names of matter_entity_name.
    [[nodiscard]] std::string matter_phrase(const worldgen::inspect::MatterEntry& m, int want, int object_type,
                                            std::int64_t object, int who_type, std::int64_t who,
                                            bool as_ending = false) const;
    // The template title of a hook; "hook <id>" when the hooks were not read.
    [[nodiscard]] std::string matter_hook_title(std::int64_t hook) const;
    // 9.4 over two stored sides (as the dossier's ", opposed in this matter").
    [[nodiscard]] static bool matter_sides_opposed(const worldgen::inspect::MatterEntry& m,
                                                   const worldgen::inspect::MatterSide& s,
                                                   const worldgen::inspect::MatterSide& t);
    // L-E9: an ally of a lead whose side its own side opposes.
    [[nodiscard]] static bool matter_opposed_ally(const worldgen::inspect::MatterEntry& m,
                                                  const worldgen::inspect::MatterActor& a);
    // 10.3: an actor of no side that favours an ending no side leads.
    [[nodiscard]] static bool matter_advocate(const worldgen::inspect::MatterEntry& m,
                                              const worldgen::inspect::MatterActor& a);
    // The side a place belongs to: the side whose court it is, else the side
    // of the actor it is a place of (ref_type, ref_id); 0 none.
    [[nodiscard]] static int matter_place_side(const worldgen::inspect::MatterEntry& m,
                                               const worldgen::inspect::MatterPlace& p);
    // W7: "<lead>[ with <co-lead>, ...]" of a side.
    [[nodiscard]] std::string matter_side_leads(const worldgen::inspect::MatterEntry& m,
                                                const worldgen::inspect::MatterSide& s) const;
    // "of the matter" or "side <n>" of a rumour row.
    [[nodiscard]] static std::string matter_rumour_of(const worldgen::inspect::MatterRumour& r);
    // "; great matter: heard here (<of the matter | side <n>>, <source word>)"
    // (or "; lesser matter <rank>: heard here (...)") per rumour row naming the
    // settlement (MatterIndex::heard_in); empty when none or not shown.
    [[nodiscard]] std::string matter_heard_text(std::int64_t settlement) const;

    // --- Artifacts (spec P5-11 11.2) -----------------------------------------
    // The hover text of artifact `id` at Y (11.2 item 2): "<name>, <kind
    // form> (<state word>[ by <holder name>]), since <year>": " by <monster
    // name>" for a hoard (state 3), " by <realm name>" and " by <figure
    // display name>" for the kept and borne states (shown only in the
    // browser's list), and, a reading, " with <figure display name>" for an
    // artifact buried with its bearer (state 5: "buried by" would name the
    // dead as the one who buried it); lost and enshrined name no holder (the
    // place is the map's). Empty before its making or for an id the world
    // lacks.
    [[nodiscard]] std::string artifact_text(std::int64_t id) const;
    // The name of artifact `id`, "artifact <id>" when the world lacks it.
    [[nodiscard]] std::string artifact_name(std::int64_t id) const;

private:
    HistoryStatus status_ = HistoryStatus::none;
    std::string error_code_;
    std::string error_message_;
    std::optional<worldgen::history::LoadedHistory> history_;
    std::vector<worldgen::inspect::Rgb> colours_;
    std::optional<worldgen::inspect::TerritoryBase> base_;
    std::optional<worldgen::inspect::TerritoryBase> base_bare_;  // P6-05b
    std::int64_t year_ = 0;
    worldgen::history::YearState state_;
    std::vector<std::int64_t> holders_;
    std::vector<std::int64_t> drawn_holders_;
    // FA-01 16.4: the overlords at the year (territory_overlords), which also
    // decide the image (the border between a vassal and its overlord).
    std::vector<std::int64_t> overlords_;
    std::vector<std::int64_t> drawn_overlords_;
    bool drawn_valid_ = false;

    std::optional<worldgen::inspect::MarkerIndex> markers_;
    std::string markers_error_code_;
    std::string markers_error_message_;
    bool markers_enabled_ = true;
    worldgen::inspect::MarkerOptions marker_options_;
    worldgen::inspect::YearMarkers markers_current_;
    worldgen::inspect::YearMarkers markers_scratch_;
    std::int64_t last_marker_step_nsec_ = 0;

    // P6-03 18: the routes.
    std::optional<worldgen::inspect::RoadIndex> roads_;
    std::vector<std::uint8_t> route_water_;
    std::string routes_error_code_;
    std::string routes_error_message_;
    std::uint32_t route_n_ = 0;
    std::vector<std::uint8_t> route_scratch_;    // draw_routes over the sentinel
    std::vector<std::uint32_t> route_cells_;     // the overlay: cells, ascending
    std::vector<std::uint8_t> route_rgb_;        // and their colours, 3 bytes each
    void build_route_strokes();                  // P6-05a, from update_routes
    std::vector<RouteStroke> route_strokes_;     // P6-05a
    // By row position, built on use: the whole chain, and for a ferry road
    // (P6-06a) its land legs and its crossing (from La to Lb).
    struct RowGeometry {
        bool built = false;
        std::shared_ptr<const RouteGeometry> whole, leg_a, crossing, leg_b;
    };
    std::vector<RowGeometry> route_geometry_;
    std::vector<std::int64_t> routes_in_force_;  // RoadIndex::in_force(Y)
    std::vector<std::int64_t> routes_old_;       // RoadIndex::old_roads(Y)

    // P6-04 17: the sites and the derived sites drawn at Y.
    std::optional<worldgen::inspect::SiteIndex> sites_;
    std::string sites_error_code_;
    std::string sites_error_message_;
    std::vector<std::int64_t> derived_current_;
    std::vector<std::int64_t> derived_scratch_;
    // P6-05 15.1: the groups at Y and their members, ascending.
    std::vector<worldgen::inspect::SiteGroup> groups_current_;
    std::vector<std::int64_t> grouped_ids_;
    // P6-05 16: the land marks and their overlay.
    std::optional<worldgen::inspect::LandMarkIndex> marks_;
    std::string marks_error_code_;
    std::string marks_error_message_;
    std::uint32_t mark_n_ = 0;
    std::vector<std::uint32_t> mark_cells_;
    std::vector<std::uint8_t> mark_tints_;
    std::vector<MarkRing> mark_rings_;
    std::vector<std::uint32_t> mark_slots_;
    // The overlay's key: (marks in force, old marks, drawn); -1 none yet.
    std::array<std::int64_t, 3> mark_key_{-1, -1, -1};
    // P6-06 12: the copies of the books.
    std::optional<worldgen::inspect::LandMoodIndex> moods_;       // P6-08a 19
    std::optional<worldgen::inspect::CreatureIndex> creatures_;
    std::string moods_error_code_, moods_error_message_;
    std::string creatures_error_code_, creatures_error_message_;
    std::vector<std::uint32_t> mood_cells_;
    std::vector<std::uint8_t> mood_codes_;
    std::uint32_t mood_n_ = 0;
    std::vector<std::int64_t> mood_key_{-1};
    std::vector<std::int64_t> focus_current_;
    std::vector<std::int64_t> creature_current_;
    std::optional<worldgen::inspect::SpellbookIndex> spellbooks_;
    std::string spellbooks_error_code_;
    std::string spellbooks_error_message_;
    // P6-07 14: the hooks and chronicles.
    std::optional<worldgen::inspect::HookIndex> hooks_;
    std::string hooks_error_code_;
    std::string hooks_error_message_;
    // P6-09b 18: the matters and the owners of the great structures.
    std::optional<worldgen::inspect::MatterIndex> matters_;
    std::string matters_error_code_;
    std::string matters_error_message_;
    std::vector<GreatDungeon> great_dungeons_;
    void load_matters(const worldgen::db::WorldReader& reader);
    // The parts of the matter hover texts for the places at_site / at_settlement give.
    // (matter, place role, side of the place: P6-09e).
    using MatterPart = std::array<int, 3>;
    // The rows of at_site (settlement 0) or at_settlement (site 0).
    void add_matter_parts(std::vector<MatterPart>& parts, const std::vector<std::pair<int, int>>& rows,
                          std::int64_t site, std::int64_t settlement) const;
    void add_matter_part(std::vector<MatterPart>& parts, const MatterPart& part) const;
    [[nodiscard]] std::string matter_parts_text(const std::vector<MatterPart>& parts, const std::vector<int>& ties) const;
    // The battle (winner, loser) of an event by its roles; (0, 0) when none.
    [[nodiscard]] std::pair<std::int64_t, std::int64_t> battle_sides(std::int64_t event) const;

    // P5-07: the monster woken at a mine (site id, monster) and in a warren
    // (settlement id, monster), from the deep_woken events, ascending key.
    std::vector<std::pair<std::int64_t, std::int64_t>> mine_horrors_;
    std::vector<std::pair<std::int64_t, std::int64_t>> warren_horrors_;
    // The ", sealed in <year>" part for a horror list's key at Y.
    [[nodiscard]] std::string sealed_text(const std::vector<std::pair<std::int64_t, std::int64_t>>& horrors,
                                          std::int64_t key) const;
};

}  // namespace unmapped
