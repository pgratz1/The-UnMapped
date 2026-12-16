#pragma once

// Stage P6-03 the road network (spec docs/specs/p6-03-road-network.md): the
// pure functions of 13.3, the tuning of 11 and the helper types they share.
// Everything here is integer arithmetic; every product of two variable
// terms goes through checked_mul and every path sum through checked_add.
// Nothing here reads a clock, a thread count or an unordered container.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "worldgen/data/content.hpp"
#include "worldgen/db/result.hpp"
#include "worldgen/db/writer.hpp"

namespace worldgen::history {
struct LoadedHistory;
}

namespace worldgen::derive {

// 2: a road cell with water 1 is a bridge when its river class is at least
// this, else a ford. A constant, not tuning, so that a reader can classify
// crossings without the tuning.
inline constexpr std::int64_t BRIDGE_CLASS = 3;

// The meta key the stage writes with the count of 8.1's candidate pairs
// whose trace failed; report v4 reads trails_untraced from it (lead ruling
// L-N2), never from the tuning present when report runs.
inline constexpr std::string_view META_TRAILS_UNTRACED = "routes.trails_untraced";

// Lead rulings L-N5 and L-N8 (impl notes, "Lake strait bridges", "Realm
// land (L-N7) and long bridges (L-N8)"): the meta key the stage writes with
// the tuning's bridge_cells, the longest straight run of water cells (lake
// or sea) a road may bridge; the reader's ground check (W7) reads the limit
// from it, never from the data present when it runs (L-N2). Absent means 0:
// no water cell is allowed.
inline constexpr std::string_view META_BRIDGE_CELLS = "routes.bridge_cells";
// The largest value of bridge_cells (data check range and reader bound).
inline constexpr std::int64_t BRIDGE_CELLS_MAX = 160;
// Lead ruling L-N9 (impl notes, "Look round four"): the meta key the stage
// writes with the tuning's shared_ground (0 or 1); the reader's region check
// (W8) reads it, never the data present when it runs (L-N2). Absent means 0.
inline constexpr std::string_view META_SHARED_GROUND = "routes.shared_ground";
// P6-06a 2.7: the meta key the stage writes with the tuning's ferry_permille
// (0 when the field is absent); the reader's code check (W1) reads it.
// Absent means 0; a value must be 0 or in FERRY_PERMILLE_MIN to _MAX.
inline constexpr std::string_view META_FERRY_PERMILLE = "routes.ferry_permille";
inline constexpr std::int64_t FERRY_PERMILLE_MIN = 1000;
inline constexpr std::int64_t FERRY_PERMILLE_MAX = 100000;
// P6-06a 2.5: the trace of a ferry road (a land leg, one crossing of lake or
// sea, a land leg).
inline constexpr std::int64_t TRACE_FERRY = 4;

// The row kinds of 10 and their width classes.
inline constexpr std::int64_t ROAD_KIND_ROAD = 1;
inline constexpr std::int64_t ROAD_KIND_PASS_ROAD = 2;
inline constexpr std::int64_t ROAD_KIND_TRAIL = 3;
inline constexpr std::int64_t ROAD_KIND_SEA_ROUTE = 4;
[[nodiscard]] constexpr std::int64_t road_width_of(std::int64_t kind) noexcept {
    return kind == ROAD_KIND_ROAD || kind == ROAD_KIND_PASS_ROAD ? 2 : (kind == ROAD_KIND_TRAIL ? 1 : 0);
}

// The motive of a 142 that makes a pass road (6.1).
inline constexpr std::int64_t PASS_ROAD_MOTIVE = 4;

// Definition derive.routes (11), field for field; the defaults equal the
// shipped file (game/data/derive/routes.toml) after calibration.
struct RoutesTuning {
    std::int64_t grade_ref_permille = 100;
    std::int64_t grade_cap_permille = 2000;
    std::int64_t grade_max_permille = 360;
    std::int64_t shore_permille = 1500;
    std::int64_t ford_cost = 4000;
    std::int64_t bridge_cost = 12000;
    std::int64_t wander_cells = 16;
    std::int64_t wander_permille = 900;
    std::int64_t shared_permille = 650;
    std::int64_t steep_factor = 8;
    std::int64_t cut_radius = 6;
    std::int64_t end_radius = 2;
    std::int64_t tier3_margin = 64;
    std::int64_t sea_shore_permille = 500;
    std::int64_t trail_max_cells = 160;
    std::int64_t trails_max = 3;
    std::int64_t trail_margin = 32;
    std::int64_t max_settled = 4194304;
    // L-N5, L-N8: the longest straight run of water cells (lake or sea) a
    // road between two land bodies may bridge; 0 = off. 156 cells = 2.5 km
    // at 16 m.
    std::int64_t bridge_cells = 156;
    // L-N6 smoothing (impl notes, "Smoothing (L-N6)"): the spacing of the
    // side points in cells (0 = off: the traced chains are stored as found),
    // the longest straight pull in cells, the extra cost a pull may add in
    // per mille, and the largest side offset in per mille of the spacing.
    std::int64_t smooth_cells = 24;
    std::int64_t smooth_pull_cells = 256;
    std::int64_t smooth_pull_permille = 50;
    std::int64_t smooth_offset_permille = 350;
    // Look round two (impl notes): a trail's side offsets in per mille of a
    // road's; the most a smoothed piece may cost above its traced cells in
    // per mille; how far (Chebyshev, cells) a road's smoothing keeps its new
    // cells from earlier road cells (0 = off).
    std::int64_t smooth_trail_permille = 800;
    std::int64_t smooth_cost_permille = 200;
    std::int64_t near_cells = 2;
    // Look round three (impl notes, "Joining roads"): the share, in per
    // mille, of the wander term kept on a cell of an earlier row (1000 = the
    // whole term, as before; 0 = none), so that a later road is drawn onto
    // an earlier road's cells instead of a cheap line a few cells beside
    // them; and whether (1) or not (0) a cell of an earlier road counts as
    // walkable ground for the soundness of tiers 2 to 4. Both optional in
    // the data, absent = 1000 and 0 (the earlier rule).
    std::int64_t shared_wander_permille = 0;
    std::int64_t shared_walk = 1;
    // Lead ruling L-N9 (impl notes, "Look round four"): whether (1) or not
    // (0) a cell of an earlier road row (kinds 1 and 2) is allowed ground at
    // tiers 1 to 3 for a later road or trail, whatever its region. Optional
    // in the data, absent = 0 (the earlier rule).
    std::int64_t shared_ground = 1;
    // P6-06a 2.6: a water step of a ferry search weighs L * ferry_permille
    // (L 5 straight, 7 diagonal); 0 = off (no ferry, the rule of P6-03).
    // Optional in the data, absent = 0.
    std::int64_t ferry_permille = 4000;
    friend bool operator==(const RoutesTuning&, const RoutesTuning&) = default;
};

// The definition derive.routes of the content; FatalError "routes: tuning:
// the content has no definition derive.routes" when absent.
[[nodiscard]] RoutesTuning routes_tuning_from(const data::ContentSet& content);

// --- 13.2 points ---------------------------------------------------------------

// The chain code of cells (indices y * n_map + x, each step to an
// 8-neighbour). FatalError when a step is not to an 8-neighbour or a cell is
// outside the map.
[[nodiscard]] std::vector<std::uint8_t> encode_points(std::span<const std::int32_t> cells, std::int32_t n_map);
// The cells of a chain code; corrupt_layer ("bad points: <why>") on a
// non-minimal varint, a cell or step outside the map, a non-zero padding
// nibble or trailing bytes.
[[nodiscard]] db::Result<std::vector<std::int32_t>> decode_points(std::span<const std::uint8_t> blob,
                                                                  std::int32_t n_map);

// --- 2, 4 the cost grid ---------------------------------------------------------

// The layers of 2 as integers, cell index i = y * n + x, and the per-cell
// flags and wander the search reads.
struct CostGrid {
    std::int32_t n = 0;
    std::vector<std::int64_t> h;      // height_mm(elevation)
    std::vector<std::uint8_t> water;  // 0 dry, 1 river, 2 lake, 3 ocean
    std::vector<std::uint8_t> river;  // class 0 to 15
    std::vector<std::uint16_t> walk;  // walk_area
    std::vector<std::uint16_t> region;
    std::vector<std::uint8_t> beach;      // land with an ocean 8-neighbour
    std::vector<std::uint8_t> sea_coast;  // ocean with a non-ocean 8-neighbour
    std::vector<std::int64_t> wander;     // 4.1 wander(i)

    [[nodiscard]] bool land(std::int32_t i) const noexcept {
        return water[static_cast<std::size_t>(i)] <= 1U;
    }
};

// 4.1: n(x, y) * wander_permille div 1000 with K_w = key; lattice draws
// draw(key, 0, X, Y, 0) mod 1001.
[[nodiscard]] std::int64_t wander_at(std::uint64_t key, std::int32_t x, std::int32_t y, const RoutesTuning& t);

// Builds the grid from the layers (each n * n cells; FatalError on a size
// mismatch) and the wander key stream_key(seed, "derive.routes.wander").
[[nodiscard]] CostGrid build_cost_grid(std::int32_t n, std::span<const std::int64_t> elevation,
                                       std::span<const std::int64_t> water, std::span<const std::int64_t> river,
                                       std::span<const std::int64_t> walk_area, std::span<const std::int64_t> region,
                                       std::uint64_t wander_key, const RoutesTuning& t);

// 4.2: the weight of the step u -> v of a land trace (roads and trails).
// shared: v is a shared cell (9); steep: the step is steep and the tier
// allows it (6.3, tiers 2 and 3).
[[nodiscard]] std::int64_t step_cost(const CostGrid& grid, std::int32_t u, std::int32_t v, bool shared, bool steep,
                                     const RoutesTuning& t);
// 4.2: the weight of the step u -> v of a sea trace.
[[nodiscard]] std::int64_t sea_step_cost(const CostGrid& grid, std::int32_t u, std::int32_t v, bool shared,
                                         const RoutesTuning& t);
// 4.2: the grade of u -> v in per mille, before the cap.
[[nodiscard]] std::int64_t step_grade(const CostGrid& grid, std::int32_t u, std::int32_t v);

// --- 5 to 8 the search ------------------------------------------------------------

// The shared cells of 9: a mask per cell (bit 1 a cell of a road or pass
// road, bit 2 a trail, bit 4 a sea route) and the bits that count for the
// trace at hand.
inline constexpr std::uint8_t SHARED_ROAD = 1;
inline constexpr std::uint8_t SHARED_TRAIL = 2;
inline constexpr std::uint8_t SHARED_SEA = 4;
// P6-06a 2.4: a crossing cell of an earlier ferry road; read only by the
// ferry search (never ground, never shared for roads, bridges or trails).
inline constexpr std::uint8_t SHARED_FERRY = 8;
struct SharedCells {
    const std::vector<std::uint8_t>* mask = nullptr;  // nullptr: no shared cell
    std::uint8_t bits = 0;
    // Look round two: by cell, the Chebyshev distance to the nearest road
    // cell, capped at near_cells + 1 (roads only; nullptr for trails and sea
    // routes). Read by smoothing only.
    const std::vector<std::uint8_t>* near = nullptr;
    [[nodiscard]] bool at(std::int32_t i) const noexcept {
        return mask != nullptr && ((*mask)[static_cast<std::size_t>(i)] & bits) != 0;
    }
};

// The move rule of a land trace (6.2, 6.3, 8.2).
struct LandRule {
    // 1 strict, 2 relaxed, 3 open (boxed), 4 open over the whole map with
    // cells outside P at steep_factor times the cost (stored as trace 3).
    int tier = 1;
    // Tiers 1 and 2: the position of each region in the path P, indexed by
    // region id; -1 when the region is not in P.
    std::vector<std::int32_t> idx;
    // Tier 3 and trails: the box the cells must lie in, inclusive.
    bool boxed = false;
    std::int32_t x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    // Works and end cells (6.2), ascending cell index, no repeats.
    std::vector<std::int32_t> works;
    std::vector<std::int32_t> ends;
    // L-N5, L-N8: when above 0, the search may also cross a straight run of
    // 1 to `bridge` water cells (water 2 or 3) from a land cell to a land
    // cell in one of its eight step directions (roads between two land
    // bodies only). When `body` is given (land body by cell, 0 on water), a
    // bridge must land on another body than the one it leaves.
    std::int64_t bridge = 0;
    const std::vector<std::uint32_t>* body = nullptr;
    // Look round two: a trail (its side offsets are smooth_trail_permille
    // of a road's).
    bool trail = false;
    // Lead ruling L-N7: by region id, 1 for the road's realm land (regions
    // held, in the year the road was built, by its builder or by a
    // civilization allied with the builder that year). Tiers 1 to 3 allow
    // a land cell whose region is in P or realm land; at tiers 1 and 2 the
    // order rule binds only a step between two regions that are both not
    // realm land; tier 4 weighs a cell outside both by steep_factor. Empty
    // (trails, the test API): no realm land, the rules of 6.3 as before.
    std::vector<std::uint8_t> realm;
    // Lead ruling L-N9: by cell, the shared mask of the trace (bit
    // SHARED_ROAD set on every cell of an earlier road or pass road row);
    // nullptr when shared_ground is off. At tiers 1 to 3 a land cell with
    // the bit is allowed whatever its region, and a step from or to a cell
    // whose region is not allowed (foreign ground) is free of the order.
    const std::vector<std::uint8_t>* ground = nullptr;

    [[nodiscard]] bool special(std::int32_t v) const;
    [[nodiscard]] bool on_ground(std::int32_t c) const noexcept {
        return ground != nullptr && ((*ground)[static_cast<std::size_t>(c)] & SHARED_ROAD) != 0U;
    }
    [[nodiscard]] std::int32_t idx_at(std::size_t region) const noexcept {
        return region < idx.size() ? idx[region] : -1;
    }
    [[nodiscard]] bool realm_at(std::size_t region) const noexcept {
        return region < realm.size() && realm[region] != 0U;
    }
    // L-N7: a region the road may enter at tiers 1 to 3.
    [[nodiscard]] bool region_allowed(std::size_t region) const noexcept {
        return idx_at(region) >= 0 || realm_at(region);
    }
    // L-N7: the region order of tiers 1 and 2 for a step from region ru to
    // region rv (both allowed).
    [[nodiscard]] bool in_order(std::size_t ru, std::size_t rv) const noexcept {
        if (ground != nullptr && (!region_allowed(ru) || !region_allowed(rv))) {
            return true;  // L-N9: a step from or onto foreign ground (an earlier road's cell)
        }
        if (realm_at(ru) || realm_at(rv)) {
            return true;
        }
        const std::int32_t iu = idx_at(ru), iv = idx_at(rv);
        return iv == iu || iv == iu + 1;
    }
};

struct TraceResult {
    int tier = 0;                     // 0 when no path was found
    std::vector<std::int32_t> cells;  // source to target
    std::int64_t cost = 0;
};

// 5 with the land move rule; the result's tier is rule.tier, or 0 on failure.
[[nodiscard]] TraceResult trace_land(const CostGrid& grid, const LandRule& rule, std::int32_t from, std::int32_t to,
                                     const SharedCells& shared, const RoutesTuning& t);
// 5 with the sea move rule of 7; tier 1, or 0 on failure. Equal quays give
// the one cell.
[[nodiscard]] TraceResult trace_sea(const CostGrid& grid, std::int32_t from, std::int32_t to,
                                    const SharedCells& shared, const RoutesTuning& t);

// P6-06a 2.2: the ferry search from town cell `from` to town cell `to` on
// different land bodies (`body`: land body by cell, 0 on lake or sea). The
// cell classes A (land of body(from)), W (water >= 2) and B (land of
// body(to)); moves A-A and B-B with the land corner rule at
// step_cost(u, v, false, false) times steep_factor when region(v) is not
// allowed by `rule` (P or realm land; rule.idx and rule.realm only), A-W and
// W-B at L * ferry_permille, W-W with the water corner rule at
// L * ferry_permille, times shared_permille / 1000 on a cell whose mask
// (shared.mask) has SHARED_FERRY. Tier 4 and the chain (A cells, one run of
// W cells, B cells) on success; tier 0 when the heap empties or max_settled
// is reached, or t.ferry_permille is 0.
[[nodiscard]] TraceResult trace_ferry(const CostGrid& grid, const LandRule& rule,
                                      const std::vector<std::uint32_t>& body, std::int32_t from, std::int32_t to,
                                      const SharedCells& shared, const RoutesTuning& t);

// --- L-N6 smoothing ---------------------------------------------------------------

// Counts of smooth_land (not stored).
struct SmoothStats {
    std::int64_t rows_changed = 0;     // chains whose cells changed
    std::int64_t spans = 0;            // free spans of two or more steps
    std::int64_t chunks = 0;           // pieces between key positions
    std::int64_t chunks_full = 0;      // smoothed with the full offset (either side)
    std::int64_t chunks_half = 0;      // with the offsets clamped point by point
    std::int64_t chunks_flat = 0;      // with no offset
    std::int64_t chunks_reverted = 0;  // kept their traced cells
    std::int64_t loops_removed = 0;    // rule 8 cuts
};

// L-N6: the chain `cells` found by trace_land under `rule` (the tier that
// found it, before tier 4 is stored as 3) smoothed between its fixed cells;
// key = stream_key(seed, "derive.routes.wander"). The chain as given when
// t.smooth_cells is 0 or it has fewer than three cells.
[[nodiscard]] std::vector<std::int32_t> smooth_land(const CostGrid& grid, const LandRule& rule,
                                                    std::span<const std::int32_t> cells, const SharedCells& shared,
                                                    const RoutesTuning& t, std::uint64_t key,
                                                    SmoothStats* stats = nullptr);

// --- 8.1 trail pairs -----------------------------------------------------------------

struct RouteSettlement {
    std::int64_t id = 0, x = 0, y = 0, region = 0, founded = 0;
    std::optional<std::int64_t> ruined;
    std::int64_t ruin_event = 0;
};
struct RouteInputs {
    std::int64_t end_year = 0;                       // E
    std::vector<RouteSettlement> settlements;        // ascending id
    std::vector<std::pair<std::int64_t, std::int64_t>> walk_borders;  // (a, b), a < b, walk_pairs > 0, ascending
    std::vector<std::pair<std::int64_t, std::int64_t>> road_ends;     // {from, to} of kinds 1 and 2, min first, ascending
};
struct TrailPair {
    std::int64_t o = 0, s = 0, t = 0;
    friend bool operator==(const TrailPair&, const TrailPair&) = default;
};
// 8.1 items 1 to 4, ascending (o, s, t).
[[nodiscard]] std::vector<TrailPair> trail_candidates(const RouteInputs& inputs, const RoutesTuning& t);

// 8.1 item 3: o = 5 max(|dx|, |dy|) + 2 min(|dx|, |dy|).
[[nodiscard]] std::int64_t octile5(std::int64_t dx, std::int64_t dy) noexcept;

// --- 15 reader checks ------------------------------------------------------------------

// The layers the checks read (n * n each).
struct RoadCheckLayers {
    std::int32_t n = 0;
    std::span<const std::int64_t> water;
    std::span<const std::int64_t> region;
    // L-N5, L-N8: meta routes.bridge_cells of the world (0 when absent).
    std::int64_t bridge_cells = 0;
    // L-N9: meta routes.shared_ground of the world (0 when absent).
    std::int64_t shared_ground = 0;
    // P6-06a 2.7: meta routes.ferry_permille of the world (0 when absent).
    std::int64_t ferry_permille = 0;
};

// Lead ruling L-N7: the realm land of a road built in `year` by `builder`:
// the regions held in that year (a region_control row with from_year <= year
// and to_year NULL or year < to_year) by the builder or by a civilization
// allied with it in that year (a relation row of kind alliance with since <=
// year and until NULL or year < until, the builder at either end; vassal
// bonds do not count). Ascending region ids, each once; empty when builder
// is below 1.
[[nodiscard]] std::vector<std::int64_t> realm_regions(std::span<const db::RegionControlRow> control,
                                                      std::span<const db::RelationRow> relations,
                                                      std::int64_t builder, std::int64_t year);
// W1 to W8 of 15 on the rows in id order, the first failure as "road: <message>".
// history may be null only when rows is empty.
[[nodiscard]] std::optional<std::string> road_table_problem(std::span<const db::RoadTableRow> rows,
                                                            const RoadCheckLayers& layers,
                                                            const history::LoadedHistory* history);

}  // namespace worldgen::derive
