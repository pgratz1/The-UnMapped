#pragma once

// P6-08 17: PlanIndex, the one library reader of the settlement plans of a
// world (tables plan_kit, site_plan and plan_part). Every consumer (the world
// report, render, the viewer, the 3D track, P6-08a, P6-09) loads it through
// PlanIndex::load, so every consumer gives the same first error. Indexes are
// sorted vectors; no unordered container.

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/db/reader.hpp"
#include "worldgen/db/result.hpp"
#include "worldgen/derive/plans.hpp"
#include "worldgen/inspect/render.hpp"
#include "worldgen/inspect/route_index.hpp"

namespace worldgen::history {
struct LoadedHistory;
}

namespace worldgen::inspect {

struct PlanPoint {
    std::int32_t u = 0, v = 0;
    friend bool operator==(const PlanPoint&, const PlanPoint&) = default;
};
struct PlanPart {
    std::int64_t plan = 0;
    int seq = 0, kind = 0, use = 0;
    std::int64_t race = 0;
    int width = 0;
    std::int64_t ref = 0;
    std::vector<PlanPoint> points;
    friend bool operator==(const PlanPart&, const PlanPart&) = default;
};
struct PlanRow {
    std::int64_t id = 0;
    int owner_type = 0;
    std::int64_t owner_id = 0, kit = 0, owner_kit = 0, year = 0;
    std::int32_t anchor_x = 0, anchor_y = 0, unit = 0, cx = 0, cy = 0, radius = 0, axis = 0;
    int walled = 0, decay = 0, ruin = 0, stone = 0, clear_inner = 0, clear_outer = 0;
    std::int64_t layout_seed = 0;
    std::int64_t veil = 0, veil_welcome = 0;  // P6-08c 11
    std::int64_t form = 0;                    // P6-08c r4 10.2 (d): 0, 1 hill, 2 mountain
    std::int64_t sliver = 0;                  // P6-08c r5 10.16.6: 0 to 5
    friend bool operator==(const PlanRow&, const PlanRow&) = default;
};

class PlanIndex {
public:
    // Reads the three tables, the meta keys of 16 (meta_value_invalid for a
    // missing or invalid key in a world that ran plans), and, in a world that
    // ran plans, the layers elevation, water, river, flow_dir and
    // rock_district, the tables rock_district, road and derived_site and,
    // through history, the history tables; runs plan_tables_problem PL0 to
    // PL6 (P6-08c 17, L-B14: no recomputation; stats() is empty after it) and
    // returns its first error (corrupt_layer). history may be null only when
    // the world did not run plans.
    [[nodiscard]] static db::Result<PlanIndex> load(const db::WorldReader& world,
                                                    const history::LoadedHistory* history);
    // P6-08c 17: PL7, the recomputation, run after a successful load (by
    // report --db, the reader tests and the reference). On success stats()
    // holds its diagnostics. Same error texts as 0.55.0's load.
    [[nodiscard]] db::Status verify(const db::WorldReader& world, const history::LoadedHistory* history);
    // A test seam: rows already checked, on a map n cells wide. Kits are the
    // shipped values (none known: below() is false).
    [[nodiscard]] static PlanIndex from_rows(std::vector<PlanRow> rows, std::vector<PlanPart> parts, std::int32_t n);

    [[nodiscard]] bool has_plans() const noexcept { return has_plans_; }
    [[nodiscard]] std::int32_t map_size() const noexcept { return n_; }
    [[nodiscard]] const std::vector<PlanRow>& rows() const noexcept { return rows_; }  // ascending id
    [[nodiscard]] const PlanRow* row(std::int64_t id) const noexcept;
    [[nodiscard]] const PlanRow* of_settlement(std::int64_t s) const noexcept;  // nullptr none
    [[nodiscard]] std::span<const PlanPart> parts(std::int64_t plan) const noexcept;  // seq order
    // Plans whose footprint holds the cell centre, ascending id.
    [[nodiscard]] std::vector<std::int64_t> at_cell(std::int32_t x, std::int32_t y) const;
    // 7.4 at map metres (X, Y).
    [[nodiscard]] bool inside(std::int64_t plan, std::int32_t x, std::int32_t y) const;
    // 11.2: a plot whose four corners are not all built, of a plan whose
    // founder kit has above < 1000 (a hall below ground).
    [[nodiscard]] bool below(const PlanPart& plot) const;
    // The settlement kind at the plan year (1 hamlet .. 5 fortress; 0 for an
    // index from from_rows).
    [[nodiscard]] int kind(std::int64_t plan) const noexcept;
    // 20: max over k = 0..7 of isqrt(|V_k - V_{k+8}|^2) of the footprint; 0
    // for an empty plan.
    [[nodiscard]] std::int64_t across(std::int64_t plan) const;
    // The race key of a race id ("" unknown).
    [[nodiscard]] std::string_view race_key(std::int64_t race) const noexcept;
    [[nodiscard]] const std::vector<db::PlanKitRow>& kits() const noexcept { return kits_; }
    [[nodiscard]] const derive::PlansCounters& counters() const noexcept { return counters_; }
    // The r3 diagnostics of PL7's recomputation (25 PN13); empty from from_rows.
    [[nodiscard]] const derive::PlansStats& stats() const noexcept { return stats_; }
    // P6-08b 16: the lots of a plan (the sum of the uses of its lot rows).
    [[nodiscard]] std::int64_t lots(std::int64_t plan) const;
    // The hall tunnel (kind 11, use 1) of a plot; nullptr none.
    [[nodiscard]] const PlanPart* tunnel_of(std::int64_t plan, int plot_seq) const;
    // 3: the plot of seq plot_seq fronts by its class (on the stored parts;
    // the square and the burial ground always do).
    [[nodiscard]] bool fronts(std::int64_t plan, int plot_seq) const;
    // 3: how it fronts (none, direct, access lane, tunnel chain).
    [[nodiscard]] derive::PlanReach reach(std::int64_t plan, int plot_seq) const;
    // The tuning value front_m of the world (3 from from_rows).
    [[nodiscard]] std::int64_t front_m() const noexcept { return front_m_; }
    // P6-08c 16: the lots of below lot rows (10.10.2), the dwellings (lots
    // and trunk points, 10.10), whether part seq is a below lot row, the veil.
    [[nodiscard]] std::int64_t lots_below(std::int64_t plan) const;
    [[nodiscard]] std::int64_t dwellings(std::int64_t plan) const;
    [[nodiscard]] bool below_lot(std::int64_t plan, int seq) const;
    [[nodiscard]] std::int64_t veil(std::int64_t plan) const;
    [[nodiscard]] std::int64_t veil_welcome(std::int64_t plan) const;
    // P6-08c r4 16: site_plan.form; the lots of shop rows (kind 12, width 1);
    // whether part seq is a shop row; the plots of use 32.
    [[nodiscard]] std::int64_t form(std::int64_t plan) const;
    [[nodiscard]] std::int64_t shops(std::int64_t plan) const;
    [[nodiscard]] bool shop_row(std::int64_t plan, int seq) const;
    [[nodiscard]] std::int64_t guild_halls(std::int64_t plan) const;
    // P6-08c r5 16
    [[nodiscard]] std::int64_t sliver(std::int64_t plan) const;      // site_plan.sliver, 0..5
    [[nodiscard]] const PlanPart* link_of(std::int64_t plan) const;  // its kind-5 use-8 part; nullptr none
    [[nodiscard]] std::int64_t moved_m(std::int64_t plan) const;     // isqrt(cx^2 + cy^2)

private:
    [[nodiscard]] static db::Result<PlanIndex> load_checked(const db::WorldReader& world,
                                                            const history::LoadedHistory* history, bool recompute);
    std::vector<PlanRow> rows_;
    std::vector<PlanPart> parts_;                          // (plan, seq) order
    std::vector<std::pair<std::size_t, std::size_t>> span_;  // per plan (by id - 1): [first, end) in parts_
    std::vector<std::pair<std::int64_t, std::int64_t>> by_settlement_;  // (settlement, plan), ascending
    std::vector<int> kinds_;                                // per plan (by id - 1)
    std::vector<db::PlanKitRow> kits_;                      // ascending race
    std::vector<std::pair<std::int64_t, std::string>> race_keys_;  // ascending id
    derive::PlansCounters counters_;
    derive::PlansStats stats_;
    std::int32_t n_ = 0;
    bool has_plans_ = false;
    std::int64_t front_m_ = 3;
};

// P6-08b 7: the lots of a lot row (kind 12), in order, each as four corners:
// lot i of n has its front from i/n to (i + 1)/n of the front edge (points 0
// to 1) and its back likewise of the back edge (points 3 to 2), by rnd.
[[nodiscard]] std::vector<std::array<PlanPoint, 4>> lot_quads(const PlanPart& lot_row);

// 17: the words of the codes.
// plan_part_word: "footprint", "surface", "wall", "gate", "street", "bridge",
// "plot", "district", "quay", "landing stage", "tunnel", "lot row" for kinds 1
// to 12; "" otherwise.
[[nodiscard]] std::string_view plan_part_word(int kind) noexcept;
// plan_use_word: the word of a use of a part kind (16's table): "palisade",
// "stone", "earth bank", "hedge"; "trail", "road"; "main", "ring", "grid",
// "quay lead", "lane", "access"; "square", "seat", "temple", "guild house",
// "order house", "library", "burial ground", "market", "hall", "inn", "well",
// "smithy", "granary", "wayshrine"; "old town", "homes", "craft", "keep",
// "below", "grove", "warren"; "hall tunnel" (kind 11 use 1); "" otherwise.
[[nodiscard]] std::string_view plan_use_word(int kind, int use) noexcept;
// P6-08c 10.7.4: the word of a great building code 1..6 ("" for 0 or out of range).
[[nodiscard]] std::string_view plan_great_word(int code) noexcept;
// P6-08c r4 10.7.5: the word of a governing house code 1..6 ("" for 0 or out of range).
[[nodiscard]] std::string_view plan_gov_word(int code) noexcept;
// P6-08c r4 10.2 (d): "hill" (1), "mountain" (2); "" otherwise.
[[nodiscard]] std::string_view plan_form_word(int form) noexcept;
// P6-08c r5 16: "moved", "steep", "old ruin", "floor shape", "failed" for 1 to 5; empty otherwise.
[[nodiscard]] std::string_view plan_sliver_word(int sliver) noexcept;
[[nodiscard]] std::string_view wall_kind_word(int wall_kind) noexcept;  // "palisade", "stone", "earth bank", "hedge"
[[nodiscard]] std::string_view decay_word(int decay) noexcept;  // "", "fresh", "weathered", "old", "ancient"
// The settlement ending of a ruin plan (site_plan.ruin): "sacked", "overrun",
// "plague", "famine", "left", "fled" for 1 to 6; "" otherwise.
[[nodiscard]] std::string_view plan_ruin_word(int ruin) noexcept;
// A plot (4 corners, plan units) holds the plan point (u, v), edges included.
[[nodiscard]] bool plan_plot_holds(const PlanPart& plot, std::int64_t u, std::int64_t v) noexcept;
// "human town plan, across 184 m, stone walls, 3 gates, 112 lots, civic: market,hall,inn,
// quarters: human 2, elf 2" (P6-08b 16: ", <n> lots" when n > 0 and ", civic: <words>"
// in seq order, ','-joined, when any, before the quarters)
// (an empty plan: "human town plan, empty"; no wall: "unwalled"; the races by
// key; quarters are the districts other than the core, by count descending,
// then race id).
[[nodiscard]] std::string plan_text(const PlanRow& row, const PlanIndex& index);

// P6-08 20: the section [plans] of the world report v13 (P6-08b 19: v14, twelve
// lines appended), with its header line.
[[nodiscard]] db::Result<std::string> plans_section(const db::WorldReader& world);

// --- 21: drawing ---------------------------------------------------------------------------------
inline constexpr std::uint32_t MIN_PLAN_SCALE = 1, MAX_PLAN_SCALE = 8, DEFAULT_PLAN_SCALE = 2;
// The box of a plan in map metres: C +- (max r_k + 48), as (x0, y0, side).
// P6-08c r5: when the anchor (the settlement's marker cell, plan point
// (0, 0)) lies farther than max r_k from C (a moved plan), the box is the
// smallest square, centred on the union, that holds C +- (max r_k + 48) and
// the anchor +- 48, so the picture frames the plan, its link and its anchor.
struct PlanBox {
    std::int64_t x0 = 0, y0 = 0, side = 0;
};
[[nodiscard]] PlanBox plan_box(const PlanRow& row, const PlanIndex& index);
// 21: the picture of one plan at `scale` pixels per metre: width = height =
// box side x scale; `map_rgb` the map at scale 1 (n x n x 3), the
// river test of 6 through `ground`. P6-08b L-B12: `map_rgb` is the bare
// composite map (render_composite_map_bare: a river cell, water 1, is drawn
// as the land it lies on, its own hypsometric colour with its hillshade),
// so the only river in the picture is the plan's band at its true half
// width (plan_river outside open water); lakes and sea as the map draws
// them. FatalError for an unknown plan or a scale
// outside 1..8.
[[nodiscard]] std::vector<std::uint8_t> render_plan(const PlanIndex& index, std::int64_t plan,
                                                    std::span<const std::uint8_t> map_rgb,
                                                    const derive::PlanGround& ground, std::uint32_t scale);
// The same with the roads of 21 (L-P12): every row of kinds 1 to 3 in force
// at the plan's year with a chain cell in the box, drawn outside the
// footprint in (130, 100, 70), 4 m (width 2) or 2 m (width 1) wide; `roads`
// in ascending id (RoadIndex::rows()).
[[nodiscard]] std::vector<std::uint8_t> render_plan(const PlanIndex& index, std::int64_t plan,
                                                    std::span<const std::uint8_t> map_rgb,
                                                    const derive::PlanGround& ground, std::uint32_t scale,
                                                    std::span<const RoadRow> roads);
// 21: every footprint outline, 1 px (60, 50, 40), over an image of the map at
// `scale` pixels per cell; width and height are the map's in cells.
void draw_plan_outlines(std::vector<std::uint8_t>& rgb, std::uint32_t width, std::uint32_t height,
                        std::uint32_t scale, const PlanIndex& index);
// The colours of 21, the one table for `render --plan`, its legend and the
// viewer.
inline constexpr Rgb PLAN_FOOTPRINT{230, 220, 190}, PLAN_SURFACE{200, 180, 140}, PLAN_RIVER{40, 90, 170},
    PLAN_STREET{90, 70, 50}, PLAN_BRIDGE{60, 60, 60}, PLAN_WALL{40, 35, 30}, PLAN_GATE{230, 200, 60},
    PLAN_QUAY{120, 90, 60}, PLAN_OUTLINE{60, 50, 40}, PLAN_ROAD{130, 100, 70};
// Plot fills by use (L-P20): seat (11) (140, 40, 40), temple (12)
// (120, 70, 160), guild house (13) (210, 120, 40), order house (14)
// (30, 110, 110), library (15) (200, 90, 140), square (10) (210, 200, 170),
// burial ground (16) (90, 90, 100), any other plot (110, 60, 40).
inline constexpr Rgb PLAN_PLOT_SEAT{140, 40, 40}, PLAN_PLOT_TEMPLE{120, 70, 160}, PLAN_PLOT_GUILD{210, 120, 40},
    PLAN_PLOT_ORDER{30, 110, 110}, PLAN_PLOT_LIBRARY{200, 90, 140}, PLAN_PLOT_SQUARE{210, 200, 170},
    PLAN_PLOT_BURIAL{90, 90, 100}, PLAN_PLOT_OTHER{110, 60, 40};
// P6-08b 8.1: civic plots (17 to 23), lot rows, access lanes, tunnels, halls
// below and the district outlines of below (6) and warren (8).
inline constexpr Rgb PLAN_PLOT_MARKET{200, 170, 90}, PLAN_PLOT_HALL{160, 90, 60}, PLAN_PLOT_INN{170, 120, 80},
    PLAN_PLOT_WELL{70, 130, 190}, PLAN_PLOT_SMITHY{80, 80, 90}, PLAN_PLOT_GRANARY{190, 160, 60},
    PLAN_PLOT_WAYSHRINE{150, 150, 200};
inline constexpr Rgb PLAN_LOT_OUTLINE{60, 50, 40}, PLAN_ACCESS{90, 70, 50}, PLAN_TUNNEL{70, 55, 95},
    PLAN_BELOW{70, 55, 95}, PLAN_WARREN{120, 130, 60};
// P6-08c (plain styles of 8.1): terraces, trunk rings, towers and the plots
// of uses 24 to 30.
inline constexpr Rgb PLAN_TERRACE{60, 85, 40}, PLAN_TRUNK{60, 100, 40}, PLAN_TOWER{40, 35, 30};
inline constexpr Rgb PLAN_PLOT_SHRINE{160, 140, 200}, PLAN_PLOT_SANCTUM{90, 60, 120}, PLAN_PLOT_HARBOUR{90, 120, 150},
    PLAN_PLOT_OLD_SEAT{110, 70, 70}, PLAN_PLOT_MINE{120, 100, 70}, PLAN_PLOT_CHAPTER{150, 110, 140},
    PLAN_PLOT_GREAT{130, 40, 40};
// P6-08c r4 8.1: the governing house (31), the local guild hall (32) and the
// outline of a shop row (kind 12, width 1).
inline constexpr Rgb PLAN_PLOT_GOV{160, 70, 55}, PLAN_PLOT_GUILD_HALL{175, 135, 70}, PLAN_SHOP{200, 120, 40};
// P6-08d (8.5): the edge drawn round the governing plots (seat, old seat,
// great building, governing house) so that they read first; the veil rings
// (11; veil solid, welcome dashed); the ruin marks by ending (8.5 (b)).
inline constexpr Rgb PLAN_GOVERNING_EDGE{30, 20, 15}, PLAN_VEIL{150, 70, 170}, PLAN_VEIL_WELCOME{190, 140, 210};
inline constexpr Rgb PLAN_RUIN_VIOLENT{170, 40, 30}, PLAN_RUIN_BLIGHT{110, 130, 60}, PLAN_RUIN_LEFT{110, 110, 110};
// P6-08c r5 (drawing of the sliver rule): the link street (street and
// bridge use 8) is a track leading in, drawn like the traced road outside a
// plan (legend row "road"): PLAN_LINK_WIDTH_M (4 m, the road's width) in
// PLAN_LINK_CORE (= PLAN_ROAD), with small dark dashes along its middle
// (1 m wide in PLAN_LINK_DASH at PLAN_LINK_DASH16, 2 m on and 6 m off) that
// tell it from a road; on a bridge, a casing 2 m wider in
// PLAN_LINK_BRIDGE_CASE under the core, no dashes. It is drawn also in a ruin
// (at street16, or 8/16 dotted where the streets are gone, without dashes).
// A steep plan
// (sliver 2) carries the contour rings of plan_steep_rings, thin and dashed in
// PLAN_STEEP; a hill or mountain dwarf hold (form 1, 2) has its footprint
// edged 2 px in PLAN_HOLD_HILL or PLAN_HOLD_MOUNTAIN.
inline constexpr Rgb PLAN_LINK_CORE = PLAN_ROAD, PLAN_LINK_DASH{58, 34, 16}, PLAN_LINK_BRIDGE_CASE{24, 20, 18};
inline constexpr std::int64_t PLAN_LINK_WIDTH_M = 4, PLAN_LINK_DASH_M = 1;
inline constexpr int PLAN_LINK_DASH16 = 10;
// The link's dash pattern over its 1 m samples: 2 on, 6 off.
[[nodiscard]] constexpr bool plan_link_dash(std::int64_t i) noexcept {
    return i >= 0 && i % 8 < 2;
}
inline constexpr Rgb PLAN_STEEP{230, 205, 135}, PLAN_HOLD_HILL{95, 130, 50}, PLAN_HOLD_MOUNTAIN{75, 85, 135};
inline constexpr int PLAN_STEEP_ALPHA16 = 12, PLAN_HOLD_EDGE16 = 14;
// The edge colour of a hold of form 1 or 2 (PLAN_OUTLINE otherwise).
[[nodiscard]] Rgb plan_hold_colour(std::int64_t form) noexcept;
// The contour rings of a steep plan: the footprint drawn toward C, each
// vertex V at C + rnd(k (V - C) / 4) for k = 1, 2, 3 (integer only).
[[nodiscard]] std::vector<std::vector<PlanPoint>> plan_steep_rings(const std::vector<PlanPoint>& footprint, PlanPoint c);
// Things below ground (halls below, below lot rows, the below district) are
// a light tone at PLAN_BELOW_FILL16 / 16 under their dashed outline (8.5,
// P6-08d: "outline plus a lighter tone"); the below district at 3/16.
inline constexpr Rgb PLAN_BELOW_TONE{235, 230, 245};
inline constexpr int PLAN_BELOW_FILL16 = 8;
// A hall below is tinted by its use: (use colour + 3 x tone) div 4.
[[nodiscard]] constexpr Rgb plan_below_tint(Rgb use) noexcept {
    return Rgb{static_cast<std::uint8_t>((use.r + 3 * PLAN_BELOW_TONE.r) / 4),
               static_cast<std::uint8_t>((use.g + 3 * PLAN_BELOW_TONE.g) / 4),
               static_cast<std::uint8_t>((use.b + 3 * PLAN_BELOW_TONE.b) / 4)};
}
// 8.1: a lot row is filled at 7/16 of its district race colour (times the
// decay's fill16 / 16).
inline constexpr int PLAN_LOT_FILL16 = 7;
// 8.3: ruins by decay (0 to 4). fill16: district and lot fills (x / 16; 0
// none, then 1 px outlines); plot16: plot fill or outline strength; walls
// are drawn at sample i when (i div 6) mod wall_mod < wall_keep_lt; streets
// at street16 / 16, dotted ((i div 3) mod 2 = 0) when street_dotted, not at
// all when !streets (bridges are kept); plots filled when plots_filled, with
// an outline when plot_outline. lot16: lot fill; lot outline at lot_outline16.
struct PlanDecayStyle {
    int fill16 = 16, plot16 = 16;
    int wall_mod = 1, wall_keep_lt = 1;
    bool street_dotted = false, streets = true;
    bool plots_filled = true;
    int street16 = 16;
    bool plot_outline = false;
    int lot_outline16 = 16;
};
[[nodiscard]] PlanDecayStyle plan_decay_style(int decay) noexcept;
[[nodiscard]] Rgb plan_plot_colour(int use) noexcept;
// P6-08d: the plots drawn with PLAN_GOVERNING_EDGE (uses 11, 27, 30, 31).
[[nodiscard]] bool plan_governing_plot(int use) noexcept;
// 8.5 (b): the colour of the ruin mark of a plan's ending (site_plan.ruin).
[[nodiscard]] Rgb plan_ruin_colour(int ruin) noexcept;
// P6-08c 11: the ring at `dist` metres outside a footprint (plan units): each
// vertex V moved away from C along C->V by dist, rounded (integer only).
[[nodiscard]] std::vector<PlanPoint> plan_veil_ring(const std::vector<PlanPoint>& footprint, PlanPoint c,
                                                    std::int64_t dist);
[[nodiscard]] Rgb plan_race_colour(std::string_view race_key) noexcept;
struct PlanLegendRow {
    std::string label;
    Rgb colour;
};
// The plot rows: seat, temple, guild house, order house and library plots,
// any other plot, square, burial ground (L-P20; the viewer's key list), then
// (P6-08b 8.2) market, hall, inn, well, smithy, granary, wayshrine.
[[nodiscard]] std::vector<PlanLegendRow> plan_plot_legend();
// Every row of 21: the parts, the plot rows, `road` and the races; P6-08b
// 8.2 adds `lot row`, `access lane`, `tunnel`, `hall below` and `below`
// after `gate`; P6-08c r5 adds `link`, `steep ground`, `hill hold` and
// `mountain hold` after `shop row`.
[[nodiscard]] std::vector<PlanLegendRow> plan_legend();
// 8.5 (d): how a legend row's swatch is drawn: a filled box, a 2 px line
// across the box, an outlined box with a light fill (things below ground), an
// outlined box (veil rings), a hatched box (guild halls) or a cross (the ruin mark).
// P6-08c r5: cased, the link: a line in PLAN_LINK_CORE (the road colour) with small PLAN_LINK_DASH dashes.
enum class PlanSwatch : std::uint8_t { fill = 0, line = 1, below = 2, ring = 3, hatch = 4, cross = 5, cased = 6 };
struct PlanPanelRow {
    std::string label;
    Rgb colour;
    PlanSwatch swatch = PlanSwatch::fill;
};
// 8.5 (d): the rows of the legend panel of one plan: the rows of
// plan_legend() whose thing occurs in the plan (river and road when drawn),
// then "<race key> quarter" per district race in race id order, then (P6-08d)
// "veil <m> m" and "welcome <m> m" for a veiled plan and "<ending> ruin" (or
// "ruin") for a ruin.
[[nodiscard]] std::vector<PlanPanelRow> plan_panel_rows(const PlanIndex& index, std::int64_t plan, bool river_drawn,
                                                        bool road_drawn);
// 8.5 (d): the 5 x 7 font of the panel: lower-case ASCII letters, digits,
// space, apostrophe and hyphen; seven rows of five bits (bit 4 the left
// column). Any other character gives a blank glyph.
[[nodiscard]] std::array<std::uint8_t, 7> plan_font_5x7(char c) noexcept;

// P6-08d: a whole plan picture with its options. width x height x 3 RGB.
struct PlanPictureOptions {
    bool legend = true;  // 8.5 (d), --no-legend
    bool veil = true;    // P6-08c 11: the two veil rings, --no-veil
};
struct PlanPicture {
    std::vector<std::uint8_t> rgb;
    std::uint32_t width = 0, height = 0;
};
// render_plan's picture with the ruin mark (8.5 (b)), the veil rings and the
// legend panel (8.5 (d)): the panel lies at (2, 2) over the picture, or on a
// strip added on the right when it does not fit (then width > height).
[[nodiscard]] PlanPicture render_plan_picture(const PlanIndex& index, std::int64_t plan,
                                              std::span<const std::uint8_t> map_rgb, const derive::PlanGround& ground,
                                              std::uint32_t scale, std::span<const RoadRow> roads,
                                              const PlanPictureOptions& options);

}  // namespace worldgen::inspect
