#pragma once

// Settlement and place markers (spec P4-04 sections 3 to 6): which markers
// exist at a year Y, where, with which glyph and colour, which settlement is
// a capital, when and by what a ruin fell, the pixels of every glyph, and the
// overlay drawn onto an RGB buffer. Integer arithmetic only; every list in
// the order section 4 states. The marker set and the overlay pixels are part
// of the cross-platform contract (section 13).

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "worldgen/db/reader.hpp"
#include "worldgen/db/result.hpp"
#include "worldgen/db/writer.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/render.hpp"

namespace worldgen::inspect {

class RoadIndex;
class SiteIndex;
class LandMarkIndex;

enum class MarkerType : std::uint8_t {
    pass = 1,
    place = 2,
    faded = 3,
    ruin = 4,
    standing = 5,
    site = 6 /*P5-04 11.3, P5-06 11.4: mines (kind 3) and towers (kind 4)*/,
    figure = 7 /*reserved*/,
    artifact = 8 /*P5-11 11.1: an artifact in states 3 to 6*/
};
// The symbol of an event place (3.4); the enumerator order is the priority.
enum class EventSymbol : std::uint8_t { plain = 0, plague = 1, battle = 2, siege = 3, sack = 4 };

struct MarkerOptions {
    bool faded = false;
    bool events = true;
    bool passes = true;
    bool sites = true;  // P5-04 11.3
    // P5-08 11.1: shrines (kind 5), and temples with sanctums (kinds 6, 7).
    bool shrines = true;
    bool temples = true;
    bool artifacts = true;  // P5-11 11.1
    bool guild_houses = true;  // FA-03 13.4: guild houses (kind 8)
    bool order_seats = true;   // FA-04 14.4: order seats (kind 9)
    bool harbours = true;      // P6-02 14.4: harbours (kind 10)
    bool roads = true;         // P6-03 17.2: the drawn roads and pass roads (P6-02: the links)
    bool trails = true;        // P6-03 17.2 (Q-P6-03-2, meanwhile: shown)
    bool sea_routes = true;    // P6-03 17.2
    bool old_roads = true;     // P6-03 17.2 (Q-P6-03-3, meanwhile: shown)
    bool battlefields = true;  // P6-04 16.2
    bool tombs = true;         // P6-04 16.2: tombs, barrows and graves
    bool land_marks = true;    // P6-05 14.1
    bool site_groups = true;   // P6-05 15.1: crowded battlefields, barrows and graves drawn grouped
    bool dens = true;          // P6-04a 16: dens (derived site kind 16)
    bool moods = true;         // P6-08a 18: the land moods and the focus glyphs
    bool creatures = true;     // P6-08a 18: the creature glyphs
};

struct SettlementMarker {
    std::int64_t settlement = 0, x = 0, y = 0;
    std::int64_t kind = 0, status = 0, owner = 0, population = 0, since = 0, founded = 0;
    bool capital = false;                           // standing only (3.2)
    std::int64_t ruined_year = -1, ruin_event = 0;  // ruin and faded only (3.3); standing: -1 and 0
    // P5-06 25.1 (e): a status 3 entry whose ruin is OLD_RUIN_YEARS or more
    // before Y, an entry of type faded (an old ruin).
    bool old_ruin = false;
    friend bool operator==(const SettlementMarker&, const SettlementMarker&) = default;
};
struct PlaceMarker {
    std::int64_t x = 0, y = 0;
    EventSymbol symbol = EventSymbol::plain;
    std::vector<std::int64_t> events;  // ascending id, at least one
    friend bool operator==(const PlaceMarker&, const PlaceMarker&) = default;
};
struct PassMarker {
    std::int64_t pass = 0, x = 0, y = 0, kind = 0;
    friend bool operator==(const PassMarker&, const PassMarker&) = default;
};
// P5-04 11.3: a site of kind 3 (a mine) existing at Y, at its cell; P5-06
// 11.4: or of kind 4 (a tower; settlement its library's settlement, 0 for a
// tower in the wild).
struct SiteMarker {
    std::int64_t site = 0, x = 0, y = 0, kind = 0, founder = 0;
    std::int64_t settlement = 0;
    friend bool operator==(const SiteMarker&, const SiteMarker&) = default;
};
inline constexpr std::uint8_t GLYPH_MINE = 19;   // 16 + kind 3
inline constexpr std::uint8_t GLYPH_TOWER = 20;  // 16 + kind 4 (P5-06 11.4)
inline constexpr Rgb MARKER_MINE{60, 60, 60};
inline constexpr Rgb MARKER_TOWER{120, 60, 180};
// P5-08 11.1: shrine, temple, sanctum (16 + kind); a shrine at a settlement
// is drawn one glyph cell to its lower right, a temple one to the lower left
// of its settlement; a shrine in the wild and a sanctum at their own cell.
inline constexpr std::uint8_t GLYPH_SHRINE = 21;
inline constexpr std::uint8_t GLYPH_TEMPLE = 22;
inline constexpr std::uint8_t GLYPH_SANCTUM = 23;
inline constexpr Rgb MARKER_SHRINE{215, 180, 40};
inline constexpr Rgb MARKER_TEMPLE{225, 215, 190};
inline constexpr Rgb MARKER_SANCTUM{120, 20, 40};
// P5-11 11.1: an artifact of Timeline::artifacts_placed(Y) at its place at
// Y (a hoard at its keeper's lair, a lost, buried or enshrined artifact at
// its holding's cell); settlement the place's settlement (0 none).
struct ArtifactMarker {
    std::int64_t artifact = 0, x = 0, y = 0, state = 0, settlement = 0, site = 0;
    friend bool operator==(const ArtifactMarker&, const ArtifactMarker&) = default;
};
inline constexpr std::uint8_t GLYPH_ARTIFACT = 24;
inline constexpr Rgb MARKER_ARTIFACT{70, 200, 220};
// FA-03 13.4: a guild house (16 + kind 9 would clash; the next free key, 25),
// a banner on a pole, drawn at the free corner (+7, -7) of its settlement.
inline constexpr std::uint8_t GLYPH_GUILD_HOUSE = 25;
inline constexpr Rgb MARKER_GUILD_HOUSE{190, 120, 50};
// FA-04 14.4: an order seat, a shield, drawn at the free corner (+7, +7) of
// its town or on its own cell in the wild.
inline constexpr std::uint8_t GLYPH_ORDER_SEAT = 26;
inline constexpr Rgb MARKER_ORDER_SEAT{80, 110, 170};
// P6-02 14.4: a harbour, an anchor, drawn at its quay cell just above mines.
inline constexpr std::uint8_t GLYPH_HARBOUR = 27;
inline constexpr Rgb MARKER_HARBOUR{40, 90, 160};
// P6-04 16.1 (r3, L-S12): the glyphs of the derived sites, drawn at their
// cell with no offset, a body and a dark outline with no halo: a battlefield
// (crossed blades), a barrow (a mound), a tomb (a headstone) and a grave (a
// marker stone, radius 2). Tombs and graves are filled with MARKER_TOMB.
inline constexpr std::uint8_t GLYPH_BATTLEFIELD = 28;
inline constexpr std::uint8_t GLYPH_BARROW = 29;
inline constexpr std::uint8_t GLYPH_TOMB = 30;
inline constexpr std::uint8_t GLYPH_GRAVE = 31;
inline constexpr Rgb MARKER_BATTLE{170, 30, 30};
inline constexpr Rgb MARKER_BARROW{112, 132, 82};
inline constexpr Rgb MARKER_TOMB{165, 165, 175};
// P6-05 15.1: a group of crowded battlefields, barrows and graves, a framed
// cross of radius 4 (body where max(|dx|, |dy|) = 3 or |dx| = |dy| <= 2,
// the outline rule of P6-04 16.1), filled MARKER_BATTLE when the group holds
// a battlefield, else MARKER_BARROW. Distances in map cells.
inline constexpr std::uint8_t GLYPH_SITE_GROUP = 32;
// P6-04a 16 (lead ruling L-P1: glyph 33, since P6-05 took 32): a den, a
// cave mouth of radius 3 (body where |dx| = 2 and dy in {0, 1}, or dy = -1
// and |dx| <= 1; the outline rule of P6-04 16.1), filled MARKER_DEN.
inline constexpr std::uint8_t GLYPH_DEN = 33;
inline constexpr Rgb MARKER_DEN{139, 90, 43};
// P6-08a 18 [r2]: the creature glyphs by temper, each with a 1-cell outline
// (GLYPH_INK cells) on the 8-neighbours of the shape that are not in it:
// glyph 34 hostile, a downward triangle (dy -2: |dx| <= 3; dy -1: |dx| <= 2;
// dy 0: |dx| <= 1; dy 1: dx 0); glyph 36 wary, a ring (4 <= dx^2 + dy^2 <=
// 9); glyph 37 friendly, a star (dx 0 and |dy| <= 3; dy 0 and |dx| <= 3;
// |dx| = |dy| = 1); all of radius 4. Glyph 35, a fae focus (radius 2: the
// cells with max(|dx|, |dy|) = 2 that are not corners), filled
// MOOD_COLOUR_ENCHANTED with the outline rule of P6-04 16.1.
inline constexpr std::uint8_t GLYPH_CREATURE_HOSTILE = 34;
inline constexpr std::uint8_t GLYPH_CREATURE = GLYPH_CREATURE_HOSTILE;  // r1 name, kept for the viewer
inline constexpr std::uint8_t GLYPH_FOCUS = 35;
inline constexpr std::uint8_t GLYPH_CREATURE_WARY = 36;
inline constexpr std::uint8_t GLYPH_CREATURE_FRIENDLY = 37;
inline constexpr Rgb CREATURE_HOSTILE{240, 110, 20};
inline constexpr Rgb CREATURE_WARY{150, 190, 230};
inline constexpr Rgb CREATURE_FRIENDLY{140, 230, 40};
inline constexpr Rgb CREATURE_OUTLINE{0, 0, 0};             // glyphs 34 and 36
inline constexpr Rgb CREATURE_FRIENDLY_OUTLINE{255, 255, 255};  // glyph 37
// [r2] The glyph and its fill and outline for a temper (1 hostile, 2 wary, 3 friendly).
[[nodiscard]] constexpr std::uint8_t creature_glyph_of(int temper) noexcept {
    return temper == 3 ? GLYPH_CREATURE_FRIENDLY : (temper == 2 ? GLYPH_CREATURE_WARY : GLYPH_CREATURE_HOSTILE);
}
inline constexpr Rgb MOOD_COLOUR_CORRUPTED{130, 30, 150};
inline constexpr Rgb MOOD_COLOUR_ENCHANTED{40, 170, 150};
inline constexpr Rgb MOOD_COLOUR_HALLOWED{230, 200, 90};
inline constexpr Rgb MOOD_COLOUR_CORE{60, 50, 40};
// A creature place at a site is drawn at its cell + (CREATURE_SITE_OFFSET, CREATURE_SITE_OFFSET).
inline constexpr std::int64_t CREATURE_SITE_OFFSET = 6;
inline constexpr std::int64_t SITE_GROUP_RADIUS = 6;
inline constexpr std::int64_t SITE_GROUP_MIN = 7;
// P6-05 14.1: the tint of each land mark kind (index kind - 1) and its
// weight in sixteenths, halved for a mark OLD_RUIN_YEARS or more old.
// P6-06a 15.1: fill 8/16 (old 4/16), the corrupted wood a dark violet at
// 9/16 (old 5/16), and an edge ring at 12/16 (old 6/16) kept at least
// MARK_RING_CONTRAST luma from its base.
inline constexpr Rgb MARK_COLOUR_BATTLEFIELD{170, 30, 30};
inline constexpr Rgb MARK_COLOUR_PLAGUE{120, 160, 40};
inline constexpr Rgb MARK_COLOUR_FAMINE{170, 150, 60};
inline constexpr Rgb MARK_COLOUR_SACKED{120, 40, 20};
inline constexpr Rgb MARK_COLOUR_RUIN{110, 100, 90};
inline constexpr Rgb MARK_COLOUR_RAVAGED{200, 90, 20};
inline constexpr Rgb MARK_COLOUR_REFUGE{20, 110, 60};
inline constexpr Rgb MARK_COLOUR_CORRUPTED{40, 10, 55};
inline constexpr std::uint32_t MARK_TINT = 8;
inline constexpr std::uint32_t MARK_TINT_OLD = 4;
inline constexpr std::uint32_t MARK_TINT_CORRUPTED = 9;
inline constexpr std::uint32_t MARK_TINT_CORRUPTED_OLD = 5;
inline constexpr std::uint32_t MARK_RING = 12;
inline constexpr std::uint32_t MARK_RING_OLD = 6;
inline constexpr std::int32_t MARK_RING_CONTRAST = 32;
// P6-03 17.3: the colours of the drawn routes (P6-02's straight links and
// their colours MARKER_ROAD and MARKER_SEA_ROUTE are removed, 17.1). A warm
// light core in a dark brown case, away from the rivers' blue and the
// borders' black (Q-P6-03-1, meanwhile as recommended).
// Look round two (impl notes): a paler core in a near-black case, so that a
// road reads on yellow and orange realms at whole-map scale; the case of a
// road cell on water (a bridge or ford) is drawn over the water beside it in
// ROUTE_BRIDGE_EDGE; old roads are a broken, cased grey-brown line, solid
// over water; trails a warm dotted line.
inline constexpr Rgb ROUTE_ROAD_CORE{250, 236, 196};
inline constexpr Rgb ROUTE_ROAD_EDGE{58, 34, 16};
inline constexpr Rgb ROUTE_BRIDGE_EDGE{24, 20, 18};
inline constexpr Rgb ROUTE_TRAIL{140, 88, 38};
inline constexpr Rgb ROUTE_SEA{238, 242, 246};
inline constexpr Rgb ROUTE_OLD_ROAD{178, 164, 142};
inline constexpr Rgb ROUTE_OLD_ROAD_EDGE{92, 84, 74};
// P5-11 11.1 (part D reading): the glyph is drawn one glyph cell above its
// cell when the place has a settlement, so that the settlement or ruin
// glyph stays visible, else at its cell.
[[nodiscard]] std::array<std::int64_t, 2> artifact_glyph_offset(const ArtifactMarker& artifact) noexcept;
// P5-11 11.1: "kept", "borne", "hoarded", "lost", "buried", "enshrined" for
// states 1 to 6, anything else empty.
[[nodiscard]] std::string_view artifact_state_word(std::int64_t state) noexcept;
// The mine glyph is drawn one glyph cell (7 cells) to the upper right of
// the site's cell, so that a town does not hide its own mine; a library's
// one glyph cell to the upper left of its settlement; a tower in the wild
// at its own cell (P5-06 11.4).
inline constexpr std::int64_t SITE_GLYPH_OFFSET = 7;
// P5-06 25.1 (e): a ruin this many years old or more is an old ruin, an
// entry of type faded.
inline constexpr std::int64_t OLD_RUIN_YEARS = 1500;

// The offset (dx, dy; y southward) of a site's glyph centre from its cell:
// a mine (+7, -7), a library (-7, -7), a tower in the wild (0, 0), (P6-02
// L-R16) a harbour (0, +7) from its quay cell.
[[nodiscard]] std::array<std::int64_t, 2> site_glyph_offset(const SiteMarker& site) noexcept;
// The glyph key of a site entry: GLYPH_MINE for kind 3, GLYPH_TOWER for kind
// 4, (P5-08) GLYPH_SHRINE, GLYPH_TEMPLE, GLYPH_SANCTUM for kinds 5 to 7,
// (FA-03) GLYPH_GUILD_HOUSE for kind 8 at (+7, -7), base 0 otherwise. Offsets (P5-08): a shrine at a settlement (+7, +7), a
// temple (-7, +7), a shrine in the wild and a sanctum (0, 0).
[[nodiscard]] std::uint8_t site_glyph_base(const SiteMarker& site) noexcept;
// P5-08 11.1: the shrine hover's words, "holy to" or "cursed by".
[[nodiscard]] std::string_view shrine_word(bool profane) noexcept;

struct YearMarkers {
    std::int64_t year = 0;
    std::vector<SiteMarker> sites;              // ascending site id (P5-04 11.3)
    std::vector<SettlementMarker> settlements;  // ascending settlement id (3.1)
    std::vector<PlaceMarker> places;            // ascending smallest event id (3.4)
    std::vector<PassMarker> passes;             // ascending pass id (3.5)
    std::vector<ArtifactMarker> artifacts;      // ascending artifact id (P5-11 11.1)
    friend bool operator==(const YearMarkers&, const YearMarkers&) = default;
};

// The symbol of an event kind key (3.4), compared as bytes; plain for any
// key the table does not name.
[[nodiscard]] EventSymbol event_symbol(std::string_view kind_key) noexcept;
// "plain", "plague", "battle", "siege", "sack".
[[nodiscard]] std::string_view event_symbol_word(EventSymbol symbol) noexcept;
// The ring colour of 3.4.
[[nodiscard]] Rgb event_symbol_colour(EventSymbol symbol) noexcept;
// P5-07 11.1: the mine hover's depth words: 1 "below daylight", 2 "to the
// mountain's roots", 3 "to the old deep", anything else empty.
[[nodiscard]] std::string_view mine_depth_word(std::int64_t depth) noexcept;

class MarkerIndex {
public:
    // Reads tables region (seed cells) and pass, and builds the capital runs
    // (3.2) and the ruin years and events (3.3) from the history. Errors,
    // first returned: the reader's; table pass with the report's row checks
    // and message (P1-00 10.3, P0-04 amendment 17: corrupt_layer "corrupt
    // table 'pass': <reason>", map size from meta.param.map_size); region ids
    // not equal, in order, to history.tables.regions: corrupt_layer "corrupt
    // table 'region': the file changed while it was read". std::bad_alloc:
    // out_of_memory "out of memory while building the markers". Never throws
    // for a bad file. Holds no reference into `history` or `world`.
    [[nodiscard]] static db::Result<MarkerIndex> load(const db::WorldReader& world,
                                                      const history::LoadedHistory& history);

    // The markers of state.year (section 3). `state` must be
    // history.timeline's year_state of that year and `history` the one load
    // was given (FatalError "markers: ..." otherwise, where detectable:
    // settlement count or year out of range). Reuses out's buffers.
    void markers_at(const history::LoadedHistory& history, const history::YearState& state,
                    const MarkerOptions& options, YearMarkers& out) const;
    // FatalError as Timeline for a bad year.
    [[nodiscard]] YearMarkers markers_at(const history::LoadedHistory& history, std::int64_t year,
                                         const MarkerOptions& options) const;

    // 3.2 and 3.3 directly (FatalError "markers: no civilization <c>" / "no
    // settlement <s>", or a bad year).
    [[nodiscard]] std::int64_t capital(const history::LoadedHistory& history, std::int64_t civ,
                                       std::int64_t year) const;  // 0: none
    [[nodiscard]] std::int64_t ruined_year(std::int64_t settlement) const;  // -1: never ruined
    [[nodiscard]] std::int64_t ruin_event(std::int64_t settlement) const;   // 0: none
    [[nodiscard]] std::span<const db::PassRow> passes() const noexcept { return passes_; }  // ascending id

    // P4-05 4.6, the place of 3.4: the event's settlement cell, else its
    // region's seed cell, else none. markers_at uses it for its places.
    // `history` the one load was given; FatalError "markers: no event <e>"
    // for an id not in the log.
    [[nodiscard]] std::optional<std::array<std::int64_t, 2>> event_place(const history::LoadedHistory& history,
                                                                         std::int64_t event) const;

private:
    struct CapitalEntry {
        std::int64_t year = 0, event = 0, settlement = 0;
    };
    struct EventPlace {
        bool placed = false;
        std::int64_t x = 0, y = 0;
        EventSymbol symbol = EventSymbol::plain;
    };

    void check_history(const history::LoadedHistory& history) const;
    [[nodiscard]] std::size_t settlement_index(std::int64_t settlement) const;
    // The place entry of event `event` (3.4); FatalError for an id not in the log.
    [[nodiscard]] const EventPlace& place_of(std::int64_t event) const;
    // The settlement of the last run entry of civ index c with year <= Y, 0 when none.
    [[nodiscard]] std::int64_t run_settlement(std::size_t c, std::int64_t year) const;
    // capital(c, Y) of 3.2 given the settlement states at Y and whether c is alive.
    [[nodiscard]] std::int64_t capital_from(std::size_t c, std::int64_t year, bool alive,
                                            std::span<const history::SettlementState> states) const;

    std::int64_t end_year_ = 0;
    std::vector<db::PassRow> passes_;
    // Settlements (index id - 1).
    std::vector<std::int64_t> settlement_x_, settlement_y_, settlement_founded_;
    std::vector<std::int64_t> ruined_year_, ruin_event_;
    // Civilizations (index id - 1): the alive rule of the timeline, and the
    // capital runs capitals_[run_offsets_[c]] .. capitals_[run_offsets_[c + 1] - 1].
    std::vector<std::int64_t> civ_founded_;
    std::vector<std::int64_t> civ_ended_;  // -1: not ended
    std::vector<CapitalEntry> capitals_;
    std::vector<std::size_t> run_offsets_;
    // Events (index id - 1): the place cell and symbol (3.4).
    std::vector<EventPlace> event_places_;
    // P6-02 14.4: region seed cells (index id - 1).
    std::vector<std::array<std::int64_t, 2>> region_seeds_;
};

// Glyphs (section 5) and drawing (section 6).
struct GlyphKey {
    std::uint8_t base = 0;   // 1..5 settlement kind, 8 ruin, 9 faded, 10 pass, 11 place ring; 16..31 reserved for sites
    bool declining = false;  // base 1..5 only
    bool capital = false;    // base 1..5 only
    friend bool operator==(const GlyphKey&, const GlyphKey&) = default;
};
struct Glyph {
    std::int32_t radius = 0;          // the grid is (2 radius + 1) squared
    std::vector<std::uint8_t> cells;  // row-major from (-radius, -radius); 0 none, 1 halo, 2 fill, 3 ink, 4 interior
};
inline constexpr std::uint8_t GLYPH_NONE = 0;
inline constexpr std::uint8_t GLYPH_HALO = 1;
inline constexpr std::uint8_t GLYPH_FILL = 2;
inline constexpr std::uint8_t GLYPH_INK = 3;
inline constexpr std::uint8_t GLYPH_INTERIOR = 4;

inline constexpr Rgb MARKER_INK{0, 0, 0};
inline constexpr Rgb MARKER_HALO{240, 240, 240};
inline constexpr Rgb MARKER_FADED{150, 150, 150};
inline constexpr Rgb MARKER_NO_OWNER{128, 128, 128};

// FatalError "marker_glyph: ..." for a key section 5 does not define. Ruin
// (8) and faded (9) as P4-05 12.1 F3.
[[nodiscard]] Glyph marker_glyph(GlyphKey key);
// The key of a settlement entry: status 1 or 2 base = kind (0 for a kind
// outside 1..5), declining = status 2, capital; status 3 base 8 (an old
// ruin, P5-06 25.1 (e): base 9); status 4 base 9; any other status base 0.
[[nodiscard]] GlyphKey glyph_of(const SettlementMarker& marker) noexcept;
// The type of a settlement entry: standing (status 1 or 2), faded (status
// 4, or an old ruin), else ruin.
[[nodiscard]] MarkerType settlement_marker_type(const SettlementMarker& marker) noexcept;

// Draws the markers onto an RGB buffer laid out as render_rgb (width x
// height cells at scale k), in the order of 6.1. colours:
// civilization_colours (index id - 1). FatalError "draw_markers: ..." when
// rgb.size() != 3 (width k) (height k), k outside 1..16, or an owner without
// a colour.
void draw_markers(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                  const YearMarkers& markers, std::span<const Rgb> colours);
// P6-03 17.2, 17.4: the routes of year Y drawn in cells (cell (x, y) covers
// pixels [x k, (x + 1) k) x [y k, (y + 1) k) at scale k), in the passes of
// 17.4 as changed by look round two (impl notes): old roads (broken and
// cased, solid on water), sea-route dashes reaching the harbour glyphs, trail
// dots, the road casing (on water only beside a road cell on water, in
// ROUTE_BRIDGE_EDGE), the road core. P6-06a 2.9: passes 4 and 5 draw a
// ferry road's (trace 4) land cells only; pass 3a, after the trails and
// before the roads, when options.roads, draws the dash cells
// (ferry_dash_cell) of the crossing of each ferry road in force as a cased
// road (r2 15.2: ROUTE_ROAD_EDGE on dry, ROUTE_BRIDGE_EDGE on wet
// neighbours, never on a crossing cell, then ROUTE_ROAD_CORE); pass 1 draws
// an old ferry's land cells by the old-road rule and its crossing's dash
// cells in old-road colours (15.3).
// Called before draw_markers, so every glyph lies
// above every route. FatalError "draw_markers: ..." for a scale outside 1 to
// 16, a buffer that is not 3 (width k) (height k) bytes, or a water span
// that is not width x height cells (when the index has rows).
void draw_routes(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                 const RoadIndex& index, std::span<const std::uint8_t> water, std::int64_t year,
                 const MarkerOptions& options);

// P6-04 16.2: the derived sites of index.derived(year) at their cells with no
// offset, ascending id: battlefields (glyph 28, fill MARKER_BATTLE) when
// options.battlefields, barrows (29, fill MARKER_BARROW), tombs (30) and
// graves (31, both fill MARKER_TOMB) when options.tombs. (r3, L-S9) One tomb
// glyph per cell: a tomb is skipped when a tomb of smaller id in
// index.derived(year) has its cell. (P6-04a 16) Then the dens (glyph 33, fill
// MARKER_DEN) with origin_year <= year when options.dens, ascending id. Called after draw_routes and before
// draw_markers, so every history glyph lies above a derived one. FatalError
// "draw_markers: ..." for a scale outside 1 to 16 or a buffer that is not
// 3 (width k) (height k) bytes.
void draw_site_markers(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                       const SiteIndex& index, std::int64_t year, const MarkerOptions& options);

// P6-05 15.1: a group of crowded derived sites: its seed (the smallest
// member), its centre (floor of the mean of the members' cells), its members
// ascending, and whether it holds a battlefield.
struct SiteGroup {
    std::int64_t seed = 0, x = 0, y = 0;
    std::vector<std::int64_t> members;
    bool battlefield = false;
    friend bool operator==(const SiteGroup&, const SiteGroup&) = default;
};
// 15.1: the groups of year Y, greedily in ascending id over the battlefields
// (when options.battlefields), barrows and graves (when options.tombs) of
// index.derived(year): G(s) = the members not yet grouped within Chebyshev
// distance SITE_GROUP_RADIUS of s, s included, a group when it has at least
// SITE_GROUP_MIN members. Ascending seed. Empty when options.site_groups is
// false.
[[nodiscard]] std::vector<SiteGroup> site_groups(const SiteIndex& index, std::int64_t year,
                                                 const MarkerOptions& options);

// 15.2: BURIAL_CLEAR = r_s + 3 + 1, r_s the largest radius marker_glyph
// gives any settlement GlyphKey (computed from the glyph table once).
[[nodiscard]] std::int64_t burial_clear();
// 15.2: the cell at which the tomb glyph of a burial ground is drawn, from
// the tomb's cell and its settlement's cell: the tomb cell when d =
// max(|dx|, |dy|) >= BURIAL_CLEAR; else the settlement cell + (q(dx), q(dy))
// with q(v) = sign(v) ((|v| C + d div 2) div d); for d = 0 the settlement
// cell + (-C, +C). The row's cell is unchanged.
[[nodiscard]] std::array<std::int64_t, 2> burial_glyph_offset(std::array<std::int64_t, 2> tomb,
                                                               std::array<std::int64_t, 2> settlement);

// P6-06a 15.2: whether position i (0 <= i < m) of a ferry crossing of m
// water cells is a dash cell: {0} for m 1 to 3, {0, m - 1} for m 4 to 7, and
// for m >= 8 the k = (m + 4) div 6 dashes of two cells at s_j = 2 j +
// floor(j T / (k - 1)), T = m - 2 k.
[[nodiscard]] bool ferry_dash_cell(std::size_t i, std::size_t m) noexcept;

// P6-06a 15.1: the colour of a land mark kind (MARK_COLOUR_*), and its fill
// weight in sixteenths (MARK_TINT, MARK_TINT_OLD; kind 8 MARK_TINT_CORRUPTED,
// MARK_TINT_CORRUPTED_OLD).
[[nodiscard]] Rgb land_mark_colour(int kind) noexcept;
[[nodiscard]] std::uint32_t land_mark_fill(int kind, bool old) noexcept;
// P6-06a 15.1: the shown mark of each cell (row-major) and its ring flag.
// id[c]: the first covering point mark by (kind priority, larger year, larger
// id), else on a hatch cell ((x + y) mod 4 = 0) the first covering region mark
// of its region in the same order; 0 when none or on the ocean (region 0).
// ring[c] = 1 when id[c] names a point mark of radius >= 2 and kind != 8 and
// some 4-neighbour on the map is not covered by it (off the map counts as
// covered). FatalError "draw_markers: ..." for a region layer that is not
// width x height cells (when the index has rows).
struct ShownLandMarks {
    std::vector<std::int64_t> id;
    std::vector<std::uint8_t> ring;
};
[[nodiscard]] ShownLandMarks shown_land_marks(const LandMarkIndex& index, std::span<const std::uint16_t> region_layer,
                                              std::uint32_t width, std::uint32_t height, std::int64_t year);
// P6-06a 15.1: a pixel of a land mark: without ring blend(base, t,
// land_mark_fill(kind, old)); with ring p = blend(base, t, old ? MARK_RING_OLD
// : MARK_RING), kept when |L(p) - L(base)| >= MARK_RING_CONTRAST, else darkened
// (each channel p 8 div 16) on a base of luma 128 or more, lightened (c + (255 -
// c) 8 div 16) otherwise; L(c) = (77 R + 150 G + 29 B) div 256.
[[nodiscard]] Rgb land_mark_pixel(Rgb base, int kind, bool old, bool ring) noexcept;

// P6-05 14.1: the land marks of in_year(year) tinted onto the map, under
// every route and glyph: for each land cell (region layer > 0) the shown
// mark is the first covering point mark by (kind priority 8, 6, 1, 4, 2, 3,
// 5, 7, then larger year, then larger id; P6-06a 4: the youngest of a stack),
// else, on cells with (x + y) mod 4 = 0, the first covering region mark in
// the same order (shown_land_marks); each pixel of a shown cell is
// land_mark_pixel(pixel, kind, old, ring), old for a shown mark
// OLD_RUIN_YEARS or more before Y (P6-06a 15.1). Nothing when
// options.land_marks is false.
// FatalError "draw_markers: ..." for a scale outside 1 to 16, a buffer that
// is not 3 (width k) (height k) bytes, or a region layer that is not width x
// height cells (when the index has rows).
void draw_land_marks(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                     const LandMarkIndex& index, std::span<const std::uint16_t> region_layer, std::int64_t year,
                     const MarkerOptions& options);

class LandMoodIndex;
class CreatureIndex;

// P6-08a 18 [r2]: the land moods holding at year tinted onto the map (before
// the land marks). Per cell the shown mood is the first holding row covering
// it by priority corrupted, hallowed, enchanted, point rows before region
// rows, then smallest id. Blend out = (colour a + base (16 - a)) div 16 per
// channel: every covered cell at a = 4, a hatch cell ((x - y) mod 4 = 0) at
// a = 8; an edge cell (some cell within cheb 2 inside the map not covered by
// a holding row of the same mood) at a = 12, with the colour halved per
// channel where the luma (299 R + 587 G + 114 B) div 1000 of the base and
// the colour differ by less than 48; a C1 core cell with x and y even then
// MOOD_COLOUR_CORE at a = 12. Cells of region 0 are untouched. Nothing when
// options.moods is false.
void draw_land_moods(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                     const LandMoodIndex& index, std::int64_t year, const MarkerOptions& options);
// P6-08a 18: the focus glyphs (options.moods) of the foci holding at year,
// then the creature glyphs (options.creatures) of the places shown at year
// (CreatureIndex::shown_from, spec 14.2), ascending id. A place with a site
// at its cell + (6, 6), wild, crossing and heart places at their cell; [r2]
// the glyph by the kind's temper (creature_glyph_of).
void draw_creature_glyphs(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                          const LandMoodIndex& moods, const CreatureIndex& creatures, std::int64_t year,
                          const MarkerOptions& options);

}  // namespace worldgen::inspect
