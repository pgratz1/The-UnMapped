// Stage P6-03 routes (spec docs/specs/p6-03-road-network.md 3, 6 to 10): the
// roads, pass roads and sea routes recorded by history traced as chains of
// cells, then the trails between neighbouring settlements, written to table
// road in id order.
//
// Determinism (23): one thread; rows traced in the order of 9 (142s and 147s
// by event id, then trails by (o, s, t)); every lookup is a binary search
// over rows in key order or a vector indexed by id; the shared cells are a
// vector of flags by cell, set after each row; the one keyed stream is
// derive.routes.wander (4.1).

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "derive/routes_internal.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/routes.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/stages/routes.hpp"

namespace worldgen::stages {

namespace {

using derive::LandRule;
using derive::RoutesTuning;
using derive::TraceResult;

std::string num(std::int64_t v) {
    return db::format_i64(v);
}

[[noreturn]] void fail(const std::string& what) {
    throw FatalError("routes: " + what);
}

// The participants and values of one event, read from the rows in key order.
struct EventFacts {
    const db::EventRow* row = nullptr;
    std::vector<const db::EventParticipantRow*> participants;  // seq order
    std::vector<std::int64_t> values;                          // value seq 1, 2, ... at index 0, 1, ...
};

EventFacts facts_of(const RoutesWorld& w, const db::EventRow& e) {
    EventFacts f;
    f.row = &e;
    const auto p0 = std::lower_bound(w.event_participants.begin(), w.event_participants.end(), e.id,
                                     [](const db::EventParticipantRow& p, std::int64_t id) { return p.event < id; });
    for (auto it = p0; it != w.event_participants.end() && it->event == e.id; ++it) {
        f.participants.push_back(&*it);
    }
    const auto v0 = std::lower_bound(w.event_values.begin(), w.event_values.end(), e.id,
                                     [](const db::EventValueRow& v, std::int64_t id) { return v.event < id; });
    for (auto it = v0; it != w.event_values.end() && it->event == e.id; ++it) {
        if (it->seq != static_cast<std::int64_t>(f.values.size()) + 1) {
            fail("event e" + num(e.id) + " has a gap in its values");
        }
        f.values.push_back(it->value);
    }
    return f;
}

std::vector<std::int64_t> role_ids(const EventFacts& f, const history::KindDef& k, std::string_view role) {
    std::vector<std::int64_t> out;
    const history::RoleDef* r = k.find_role(role);
    if (r == nullptr) {
        fail("the catalogue kind " + std::string(k.key) + " has no role " + std::string(role));
    }
    for (const db::EventParticipantRow* p : f.participants) {
        if (p->role == r->seq) {
            out.push_back(p->entity_id);
        }
    }
    return out;
}

std::int64_t role_first(const EventFacts& f, const history::KindDef& k, std::string_view role) {
    const std::vector<std::int64_t> v = role_ids(f, k, role);
    return v.empty() ? 0 : v.front();
}

std::int64_t value_of(const EventFacts& f, const history::KindDef& k, std::string_view key) {
    const std::int64_t seq = k.value_seq(key);
    if (seq < 1 || static_cast<std::size_t>(seq) > f.values.size()) {
        return 0;
    }
    return f.values[static_cast<std::size_t>(seq - 1)];
}

template <class Row>
const Row* by_id(std::span<const Row> rows, std::int64_t id) {
    const auto it =
        std::lower_bound(rows.begin(), rows.end(), id, [](const Row& r, std::int64_t key) { return r.id < key; });
    return it != rows.end() && it->id == id ? &*it : nullptr;
}

// The pass path of P1-01 9.1: u32 little-endian cell indices.
std::vector<std::int32_t> pass_cells(const db::PassRow& p) {
    std::vector<std::int32_t> out;
    for (std::size_t k = 0; k + 3U < p.path.size(); k += 4U) {
        const std::uint32_t v = std::uint32_t{p.path[k]} | (std::uint32_t{p.path[k + 1U]} << 8U) |
                                (std::uint32_t{p.path[k + 2U]} << 16U) | (std::uint32_t{p.path[k + 3U]} << 24U);
        out.push_back(static_cast<std::int32_t>(v));
    }
    return out;
}

class Tracer {
public:
    Tracer(const RoutesWorld& w, const RoutesTuning& t)
        : w_(w), t_(t), wander_key_(stream_key(w.seed, streams::derive_routes_wander)),
          grid_(derive::build_cost_grid(w.n, w.elevation, w.water, w.river, w.walk_area, w.region, wander_key_, t)) {
        shared_.assign(static_cast<std::size_t>(w.n) * static_cast<std::size_t>(w.n), 0U);
        near_.assign(static_cast<std::size_t>(w.n) * static_cast<std::size_t>(w.n), NEAR_FAR);
        std::int64_t max_region = 0;
        for (const db::RegionRow& r : w.regions) {
            max_region = std::max(max_region, r.id);
        }
        region_slots_ = static_cast<std::size_t>(max_region) + 1U;
        label_land_bodies();
    }

    [[nodiscard]] std::int64_t whole_map_roads() const noexcept { return whole_map_; }
    [[nodiscard]] const derive::SmoothStats& smooth_stats() const noexcept { return smooth_; }

    [[nodiscard]] std::int32_t cell(std::int64_t x, std::int64_t y) const {
        if (x < 0 || y < 0 || x >= w_.n || y >= w_.n) {
            fail("a cell (" + num(x) + ", " + num(y) + ") outside the map");
        }
        return static_cast<std::int32_t>(y * w_.n + x);
    }

    // 6.2 end cells: land cells within Chebyshev end_radius of either cell.
    void add_ends(std::vector<std::int32_t>& out, std::int32_t c) const {
        add_square(out, c % w_.n, c / w_.n, t_.end_radius, [](std::int32_t) { return true; });
    }

    template <class Keep>
    void add_square(std::vector<std::int32_t>& out, std::int64_t cx, std::int64_t cy, std::int64_t r,
                    const Keep& keep) const {
        for (std::int64_t y = std::max<std::int64_t>(0, cy - r); y <= std::min<std::int64_t>(w_.n - 1, cy + r); ++y) {
            for (std::int64_t x = std::max<std::int64_t>(0, cx - r); x <= std::min<std::int64_t>(w_.n - 1, cx + r);
                 ++x) {
                const std::int32_t c = static_cast<std::int32_t>(y * w_.n + x);
                if (grid_.land(c) && keep(c)) {
                    out.push_back(c);
                }
            }
        }
    }

    static void normalise(std::vector<std::int32_t>& v) {
        std::stable_sort(v.begin(), v.end());
        v.erase(std::unique(v.begin(), v.end()), v.end());
    }

    // 6.2, L-N7, L-N9: the move rule of a road along P built by `builder`
    // in `year`, without its end cells: P, the realm land, the works cells
    // and (shared_ground) the earlier roads' cells as ground.
    LandRule road_rule(const std::vector<std::int64_t>& path, std::int64_t builder, std::int64_t year) const {
        LandRule rule;
        rule.idx.assign(region_slots_, -1);
        // Lead ruling L-N7: the realm land of the builder and its allies in
        // the building year joins P as allowed ground of tiers 1 to 3.
        rule.realm.assign(region_slots_, 0U);
        for (const std::int64_t r : derive::realm_regions(w_.region_control, w_.relations, builder, year)) {
            if (r >= 1 && static_cast<std::size_t>(r) < region_slots_) {
                rule.realm[static_cast<std::size_t>(r)] = 1U;
            }
        }
        for (std::size_t k = 0; k < path.size(); ++k) {
            if (path[k] < 1 || static_cast<std::size_t>(path[k]) >= region_slots_) {
                fail("a road path names region " + num(path[k]) + ", which does not exist");
            }
            rule.idx[static_cast<std::size_t>(path[k])] = static_cast<std::int32_t>(k);
        }
        for (std::size_t k = 0; k + 1U < path.size(); ++k) {
            add_works(rule.works, path[k], path[k + 1U]);
        }
        normalise(rule.works);
        // L-N9: the cells of the earlier road rows are allowed ground.
        if (t_.shared_ground != 0) {
            rule.ground = &shared_;
        }
        return rule;
    }

    // 6.3: the tiers 1 to 4 of `rule` from a to b along P, each chain
    // smoothed (L-N6); tier 4 is returned as 3. `count` adds a whole-map
    // find to the stage's count (rows only, not ferry legs).
    TraceResult tiers(LandRule& rule, const std::vector<std::int64_t>& path, std::int32_t a, std::int32_t b,
                      bool count) {
        const derive::SharedCells shared{&shared_, derive::SHARED_ROAD, &near_};
        for (int tier = 1; tier <= 4; ++tier) {
            rule.tier = tier;
            if (tier == 4) {
                rule.boxed = false;  // the whole map; lakes and the sea are still never entered
            }
            if (tier == 3) {
                rule.boxed = true;
                std::int64_t x0 = w_.n, y0 = w_.n, x1 = -1, y1 = -1;
                for (const std::int64_t r : path) {
                    const db::RegionRow* row = by_id(w_.regions, r);
                    if (row == nullptr) {
                        fail("a road path names region " + num(r) + ", which has no row");
                    }
                    x0 = std::min(x0, row->x_min);
                    y0 = std::min(y0, row->y_min);
                    x1 = std::max(x1, row->x_max);
                    y1 = std::max(y1, row->y_max);
                }
                rule.x0 = static_cast<std::int32_t>(std::max<std::int64_t>(0, x0 - t_.tier3_margin));
                rule.y0 = static_cast<std::int32_t>(std::max<std::int64_t>(0, y0 - t_.tier3_margin));
                rule.x1 = static_cast<std::int32_t>(std::min<std::int64_t>(w_.n - 1, x1 + t_.tier3_margin));
                rule.y1 = static_cast<std::int32_t>(std::min<std::int64_t>(w_.n - 1, y1 + t_.tier3_margin));
            }
            TraceResult r = derive::trace_land(grid_, rule, a, b, shared, t_, &scratch_);
            if (r.tier != 0) {
                // L-N6: smoothed before the row is marked as shared ground.
                r.cells = derive::smooth_land(grid_, rule, r.cells, shared, t_, wander_key_, &smooth_scratch_, &smooth_);
                if (r.tier == 4) {
                    r.tier = 3;  // stored as trace 3, the open tier (10 keeps 0 to 3)
                    whole_map_ += count ? 1 : 0;
                }
                return r;
            }
        }
        return TraceResult{};
    }

    // 6: a road along the path P from town cell a to town cell b, built by
    // `builder` in `year`; tiers 1 to 4. P6-06a 2.1: a road between two land
    // bodies that no tier finds with bridges (or at once with bridge_cells
    // 0) is traced as a ferry road (trace 4) when ferry_permille is above 0.
    TraceResult road(const std::vector<std::int64_t>& path, std::int32_t a, std::int32_t b, std::int64_t builder,
                     std::int64_t year) {
        LandRule rule = road_rule(path, builder, year);
        add_ends(rule.ends, a);
        add_ends(rule.ends, b);
        normalise(rule.ends);
        // Untraced roads (impl notes): two towns on different land bodies
        // (a town on an island) have no path over land at any tier. Lead
        // rulings L-N5 and L-N8: such a road alone may bridge a straight
        // run of at most bridge_cells water cells, lake or sea, from one
        // land body to another (LandRule::bridge, LandRule::body); with
        // bridge_cells 0, or a town on no land body, the row is tier 0
        // without a search. A road whose ends share a land body never
        // bridges and never takes a ferry.
        const std::uint32_t body_a = land_body_[static_cast<std::size_t>(a)];
        const std::uint32_t body_b = land_body_[static_cast<std::size_t>(b)];
        if (body_a == 0U || body_b == 0U) {
            return TraceResult{};
        }
        if (body_a == body_b) {
            return tiers(rule, path, a, b, true);
        }
        if (t_.bridge_cells > 0) {
            rule.bridge = t_.bridge_cells;
            rule.body = &land_body_;
            TraceResult r = tiers(rule, path, a, b, true);
            if (r.tier != 0) {
                return r;
            }
        }
        if (t_.ferry_permille > 0) {
            return ferry(path, rule, a, b, builder, year);
        }
        return TraceResult{};
    }

    // P6-06a 2.2 to 2.3: the ferry search from a to b, then leg A (a to La)
    // and leg B (Lb to b) as roads of 6.3 on one body each, joined by the
    // crossing. Tier 4 (the row's trace) with the whole chain, or tier 0
    // with no cells when the search or either leg fails.
    TraceResult ferry(const std::vector<std::int64_t>& path, const LandRule& base, std::int32_t a, std::int32_t b,
                      std::int64_t builder, std::int64_t year) {
        const derive::SharedCells shared{&shared_, derive::SHARED_FERRY};
        const TraceResult found = derive::trace_ferry(grid_, base, land_body_, a, b, shared, t_, &scratch_);
        if (found.tier == 0) {
            return TraceResult{};
        }
        // The chain is A cells, one run of W cells (at least one), B cells.
        std::size_t i0 = found.cells.size(), i1 = 0;
        for (std::size_t k = 0; k < found.cells.size(); ++k) {
            if (wet(found.cells[k])) {
                i0 = std::min(i0, k);
                i1 = k;
            }
        }
        if (i0 == 0 || i0 >= found.cells.size() || i1 + 1U >= found.cells.size()) {
            fail("a ferry search gave a chain without a crossing between two landings");
        }
        const std::int32_t la = found.cells[i0 - 1U];
        const std::int32_t lb = found.cells[i1 + 1U];
        const TraceResult leg_a = leg(path, builder, year, a, la);
        if (leg_a.tier == 0) {
            return TraceResult{};
        }
        const TraceResult leg_b = leg(path, builder, year, lb, b);
        if (leg_b.tier == 0) {
            return TraceResult{};
        }
        TraceResult out;
        out.tier = static_cast<int>(derive::TRACE_FERRY);
        out.cells = leg_a.cells;
        out.cells.insert(out.cells.end(), found.cells.begin() + static_cast<std::ptrdiff_t>(i0),
                         found.cells.begin() + static_cast<std::ptrdiff_t>(i1) + 1);
        out.cells.insert(out.cells.end(), leg_b.cells.begin(), leg_b.cells.end());
        out.cost = found.cost;
        ++ferries_;
        ferry_cells_ += static_cast<std::int64_t>(i1 - i0) + 1;
        return out;
    }

    // P6-06a 2.3: a leg from cell u to cell v on one land body, a road of
    // 6.3 with the row's P, realm land, works and ground and the end cells of
    // its own two ends, no bridge, tiers 1 to 4 and the smoothing; a leg
    // whose ends are one cell is that cell, with no search.
    TraceResult leg(const std::vector<std::int64_t>& path, std::int64_t builder, std::int64_t year, std::int32_t u,
                    std::int32_t v) {
        if (u == v) {
            return TraceResult{1, {u}, 0};
        }
        LandRule rule = road_rule(path, builder, year);
        add_ends(rule.ends, u);
        add_ends(rule.ends, v);
        normalise(rule.ends);
        return tiers(rule, path, u, v, false);
    }

    // 8.2: a trail between cells a and b of regions ra and rb.
    TraceResult trail(std::int32_t a, std::int64_t ra, std::int32_t b, std::int64_t rb) {
        LandRule rule;
        rule.tier = 1;
        rule.trail = true;
        for (const std::int64_t r : {ra, rb}) {
            if (r < 1 || static_cast<std::size_t>(r) >= region_slots_) {
                fail("a trail end names region " + num(r) + ", which does not exist");
            }
        }
        rule.idx.assign(region_slots_, -1);
        rule.idx[static_cast<std::size_t>(ra)] = 0;
        if (rb != ra) {
            rule.idx[static_cast<std::size_t>(rb)] = 1;
        }
        add_ends(rule.ends, a);
        add_ends(rule.ends, b);
        normalise(rule.ends);
        if (t_.shared_ground != 0) {
            rule.ground = &shared_;  // L-N9: the cells of every road row (all are earlier than a trail)
        }
        rule.boxed = true;
        const std::int64_t ax = a % w_.n, ay = a / w_.n, bx = b % w_.n, by = b / w_.n;
        rule.x0 = static_cast<std::int32_t>(std::max<std::int64_t>(0, std::min(ax, bx) - t_.trail_margin));
        rule.y0 = static_cast<std::int32_t>(std::max<std::int64_t>(0, std::min(ay, by) - t_.trail_margin));
        rule.x1 = static_cast<std::int32_t>(std::min<std::int64_t>(w_.n - 1, std::max(ax, bx) + t_.trail_margin));
        rule.y1 = static_cast<std::int32_t>(std::min<std::int64_t>(w_.n - 1, std::max(ay, by) + t_.trail_margin));
        const derive::SharedCells shared{&shared_, static_cast<std::uint8_t>(derive::SHARED_ROAD | derive::SHARED_TRAIL)};
        TraceResult r = derive::trace_land(grid_, rule, a, b, shared, t_, &scratch_);
        if (r.tier != 0) {
            r.cells = derive::smooth_land(grid_, rule, r.cells, shared, t_, wander_key_, &smooth_scratch_, &smooth_);
        }
        return r;
    }

    TraceResult sea(std::int32_t a, std::int32_t b) {
        const derive::SharedCells shared{&shared_, derive::SHARED_SEA};
        return derive::trace_sea(grid_, a, b, shared, t_, &scratch_);
    }

    void mark(const std::vector<std::int32_t>& cells, std::uint8_t bit) {
        for (const std::int32_t c : cells) {
            shared_[static_cast<std::size_t>(c)] = static_cast<std::uint8_t>(shared_[static_cast<std::size_t>(c)] | bit);
        }
        if (bit == derive::SHARED_ROAD && t_.near_cells > 0) {
            stamp_near(cells);
        }
    }

    // P6-06a 2.4: a road row's cells as shared cells: every cell of a row of
    // trace 1 to 3 (bridges too) gets SHARED_ROAD; a ferry row's land cells
    // get SHARED_ROAD and its crossing cells only SHARED_FERRY.
    void mark_road(const std::vector<std::int32_t>& cells, int trace) {
        if (trace != static_cast<int>(derive::TRACE_FERRY)) {
            mark(cells, derive::SHARED_ROAD);
            return;
        }
        std::vector<std::int32_t> land, crossing;
        for (const std::int32_t c : cells) {
            (wet(c) ? crossing : land).push_back(c);
        }
        mark(land, derive::SHARED_ROAD);
        mark(crossing, derive::SHARED_FERRY);
    }

    [[nodiscard]] std::int64_t ferries() const noexcept { return ferries_; }
    [[nodiscard]] std::int64_t ferry_cells() const noexcept { return ferry_cells_; }

    [[nodiscard]] std::int32_t n() const noexcept { return w_.n; }
    [[nodiscard]] bool wet(std::int32_t c) const noexcept { return grid_.water[static_cast<std::size_t>(c)] >= 2U; }

private:
    static constexpr std::uint8_t NEAR_FAR = 255U;

    // Look round two: near(v) = min(near(v), Chebyshev distance to c) for
    // every road cell c and every v within near_cells of it (the order of
    // the stamps does not matter: a minimum).
    void stamp_near(const std::vector<std::int32_t>& cells) {
        const std::int64_t r = t_.near_cells, n = w_.n;
        for (const std::int32_t c : cells) {
            const std::int64_t cx = c % n, cy = c / n;
            for (std::int64_t y = std::max<std::int64_t>(0, cy - r); y <= std::min<std::int64_t>(n - 1, cy + r); ++y) {
                for (std::int64_t x = std::max<std::int64_t>(0, cx - r); x <= std::min<std::int64_t>(n - 1, cx + r);
                     ++x) {
                    const std::int64_t d = std::max(x > cx ? x - cx : cx - x, y > cy ? y - cy : cy - y);
                    std::uint8_t& v = near_[static_cast<std::size_t>(y * n + x)];
                    if (static_cast<std::int64_t>(v) > d) {
                        v = static_cast<std::uint8_t>(d);
                    }
                }
            }
        }
    }

    // The land bodies: the components of land cells (water <= 1) under the
    // steps a land trace may take (8 neighbours with the corner rule, which
    // is symmetric), numbered from 1 in ascending order of their smallest
    // cell; 0 for lake and sea cells. A breadth-first fill from each
    // unlabelled land cell in ascending cell order.
    void label_land_bodies() {
        static constexpr std::int32_t DX[8] = {1, 1, 0, -1, -1, -1, 0, 1};
        static constexpr std::int32_t DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};
        const std::int32_t n = w_.n;
        const std::size_t cells = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
        land_body_.assign(cells, 0U);
        std::vector<std::int32_t> queue;
        std::uint32_t next = 0;
        for (std::size_t start = 0; start < cells; ++start) {
            const std::int32_t sc = static_cast<std::int32_t>(start);
            if (land_body_[start] != 0U || !grid_.land(sc)) {
                continue;
            }
            ++next;
            land_body_[start] = next;
            queue.clear();
            queue.push_back(sc);
            for (std::size_t head = 0; head < queue.size(); ++head) {
                const std::int32_t u = queue[head];
                const std::int32_t ux = u % n, uy = u / n;
                for (int code = 0; code < 8; ++code) {
                    const std::int32_t vx = ux + DX[code], vy = uy + DY[code];
                    if (vx < 0 || vy < 0 || vx >= n || vy >= n) {
                        continue;
                    }
                    const std::int32_t v = vy * n + vx;
                    const std::size_t vi = static_cast<std::size_t>(v);
                    if (land_body_[vi] != 0U || !grid_.land(v)) {
                        continue;
                    }
                    if ((code & 1) == 1) {
                        const std::size_t c1 = static_cast<std::size_t>(uy * n + vx);
                        const std::size_t c2 = static_cast<std::size_t>(vy * n + ux);
                        if (grid_.water[c1] != 0U && grid_.water[c2] != 0U) {
                            continue;
                        }
                    }
                    land_body_[vi] = next;
                    queue.push_back(v);
                }
            }
        }
    }

    // 6.2: the works cells of the border between regions p and q (none when
    // the pair has no region_border row).
    void add_works(std::vector<std::int32_t>& out, std::int64_t p, std::int64_t q) const {
        const std::pair<std::int64_t, std::int64_t> key{std::min(p, q), std::max(p, q)};
        const auto it = std::lower_bound(w_.region_borders.begin(), w_.region_borders.end(), key,
                                         [](const db::RegionBorderRow& r, const std::pair<std::int64_t, std::int64_t>& k) {
                                             return std::make_pair(r.a, r.b) < k;
                                         });
        if (it == w_.region_borders.end() || it->a != key.first || it->b != key.second) {
            return;  // 6.2: no region_border row of the pair gives no works cells (P6-06a integration, L-F1)
        }
        const db::RegionBorderRow& b = *it;
        const auto in_pair = [&](std::int32_t c) {
            const std::int64_t r = static_cast<std::int64_t>(grid_.region[static_cast<std::size_t>(c)]);
            return r == p || r == q;
        };
        if (b.walk_pairs > 0) {
            return;
        }
        if (b.pass_id > 0) {
            const db::PassRow* pass = by_id(w_.passes, b.pass_id);
            if (pass == nullptr) {
                fail("border (" + num(b.a) + ", " + num(b.b) + ") names pass " + num(b.pass_id) + ", which does not exist");
            }
            for (const std::int32_t c : pass_cells(*pass)) {
                if (c >= 0 && static_cast<std::size_t>(c) < grid_.region.size() && in_pair(c)) {
                    out.push_back(c);
                }
            }
            return;
        }
        add_square(out, b.low_x, b.low_y, t_.cut_radius, in_pair);
    }

    const RoutesWorld& w_;
    const RoutesTuning& t_;
    std::uint64_t wander_key_;
    derive::CostGrid grid_;
    std::vector<std::uint8_t> shared_;
    std::vector<std::uint8_t> near_;  // Look round two: distance to the nearest road cell, NEAR_FAR beyond
    std::size_t region_slots_ = 1;
    derive::SearchScratch scratch_;
    derive::SmoothScratch smooth_scratch_;
    derive::SmoothStats smooth_;
    std::vector<std::uint32_t> land_body_;  // by cell: land body from 1, 0 on lake or sea
    std::int64_t whole_map_ = 0;             // roads found only at tier 4
    std::int64_t ferries_ = 0;               // P6-06a: rows of trace 4
    std::int64_t ferry_cells_ = 0;           // P6-06a: their crossing cells
};

}  // namespace

std::vector<db::RoadTableRow> derive_routes(const RoutesWorld& w, const RoutesTuning& t, RoutesStats* stats) {
    RoutesStats local;
    RoutesStats& st = stats != nullptr ? *stats : local;
    st = RoutesStats{};
    const history::EventCatalogue& catalogue = history::compiled_event_catalogue();
    const history::KindDef* built = catalogue.find("road_built");
    const history::KindDef* opened = catalogue.find("sea_route_opened");
    if (built == nullptr || opened == nullptr) {
        fail("the event catalogue has no road_built or sea_route_opened");
    }
    // The relation rows of the roads and sea routes, by opening event (10).
    std::map<std::int64_t, const db::RelationRow*> relation_of;
    for (const db::RelationRow& r : w.relations) {
        if (r.kind == "road" || r.kind == "sea_route") {
            relation_of.emplace(r.since_event, &r);
        }
    }
    Tracer tracer(w, t);
    std::vector<db::RoadTableRow> rows;
    const auto settlement = [&w](std::int64_t id) -> const db::SettlementRow& {
        const db::SettlementRow* s = by_id(w.settlements, id);
        if (s == nullptr) {
            fail("settlement " + num(id) + " does not exist");
        }
        return *s;
    };
    const auto close = [&](db::RoadTableRow& row, std::string_view kind) {
        const auto it = relation_of.find(row.built_event);
        if (it == relation_of.end() || it->second->kind != kind) {
            fail("event e" + num(row.built_event) + " has no " + std::string(kind) + " relation row");
        }
        row.ended_year = it->second->until;
        row.ending_event = it->second->until ? it->second->until_event : 0;
    };
    const auto finish = [&](db::RoadTableRow& row, const TraceResult& r) {
        row.id = static_cast<std::int64_t>(rows.size()) + 1;
        row.width = derive::road_width_of(row.kind);
        row.trace = r.tier;
        row.cells = static_cast<std::int64_t>(r.cells.size());
        row.points = derive::encode_points(r.cells, tracer.n());
    };
    // 9 item 1: roads and sea routes in ascending building event id.
    for (const db::EventRow& e : w.events) {
        if (e.kind != built->id && e.kind != opened->id) {
            continue;
        }
        const EventFacts f = facts_of(w, e);
        db::RoadTableRow row;
        row.built_year = e.year;
        row.built_event = e.id;
        if (e.kind == built->id) {
            row.kind = value_of(f, *built, "motive") == derive::PASS_ROAD_MOTIVE ? derive::ROAD_KIND_PASS_ROAD
                                                                                 : derive::ROAD_KIND_ROAD;
            row.builder = role_first(f, *built, "builder");
            row.partner = role_first(f, *built, "partner");
            row.from_settlement = role_first(f, *built, "from");
            row.to_settlement = role_first(f, *built, "to");
            const std::vector<std::int64_t> path = role_ids(f, *built, "region");
            // P6-03 6.2: P = (P_0, ..., P_m), m >= 0. History refuses a path of
            // no border (P6-02 "Search"); a path of one region is traced like
            // any other (P6-06a integration, L-F2).
            if (path.empty()) {
                fail("road event e" + num(e.id) + " has no region");
            }
            close(row, "road");
            const db::SettlementRow& a = settlement(row.from_settlement);
            const db::SettlementRow& b = settlement(row.to_settlement);
            const TraceResult r =
                tracer.road(path, tracer.cell(a.x, a.y), tracer.cell(b.x, b.y), row.builder, row.built_year);
            finish(row, r);
            tracer.mark_road(r.cells, r.tier);
            ++st.roads;
            ++st.by_tier[r.tier];
            if (r.tier != static_cast<int>(derive::TRACE_FERRY)) {
                const std::int64_t wet_cells = static_cast<std::int64_t>(std::count_if(
                    r.cells.begin(), r.cells.end(), [&tracer](std::int32_t c) { return tracer.wet(c); }));
                st.bridge_cells += wet_cells;
                st.roads_bridged += wet_cells > 0 ? 1 : 0;
            }
        } else {
            row.kind = derive::ROAD_KIND_SEA_ROUTE;
            row.builder = role_first(f, *opened, "builder");
            row.partner = role_first(f, *opened, "partner");
            row.from_settlement = role_first(f, *opened, "from");
            row.to_settlement = role_first(f, *opened, "to");
            const std::vector<std::int64_t> sites = role_ids(f, *opened, "site");
            if (sites.size() != 2U) {
                fail("sea route event e" + num(e.id) + " does not have two sites");
            }
            row.from_site = sites[0];
            row.to_site = sites[1];
            close(row, "sea_route");
            const db::SiteRow* a = by_id(w.sites, row.from_site);
            const db::SiteRow* b = by_id(w.sites, row.to_site);
            if (a == nullptr || b == nullptr) {
                fail("sea route event e" + num(e.id) + " names a site that does not exist");
            }
            const TraceResult r = tracer.sea(tracer.cell(a->x, a->y), tracer.cell(b->x, b->y));
            finish(row, r);
            tracer.mark(r.cells, derive::SHARED_SEA);
            ++st.sea_routes;
        }
        rows.push_back(std::move(row));
    }
    st.roads_whole_map = tracer.whole_map_roads();
    st.ferries = tracer.ferries();
    st.ferry_cells = tracer.ferry_cells();
    // 9 item 2: the trails of 8.
    derive::RouteInputs in;
    in.end_year = w.end_year;
    for (const db::SettlementRow& s : w.settlements) {
        in.settlements.push_back(derive::RouteSettlement{s.id, s.x, s.y, s.region, s.founded_year, s.ruined_year,
                                                         s.ruin_event});
    }
    for (const db::RegionBorderRow& b : w.region_borders) {
        if (b.walk_pairs > 0) {
            in.walk_borders.emplace_back(b.a, b.b);
        }
    }
    for (const db::RoadTableRow& r : rows) {
        if (r.kind == derive::ROAD_KIND_ROAD || r.kind == derive::ROAD_KIND_PASS_ROAD) {
            in.road_ends.emplace_back(std::min(r.from_settlement, r.to_settlement),
                                      std::max(r.from_settlement, r.to_settlement));
        }
    }
    std::stable_sort(in.road_ends.begin(), in.road_ends.end());
    std::stable_sort(in.walk_borders.begin(), in.walk_borders.end());
    std::map<std::int64_t, std::int64_t> traced;  // settlement -> trails traced
    for (const derive::TrailPair& p : derive::trail_candidates(in, t)) {
        if (traced[p.s] >= t.trails_max || traced[p.t] >= t.trails_max) {
            continue;
        }
        const db::SettlementRow& a = settlement(p.s);
        const db::SettlementRow& b = settlement(p.t);
        const TraceResult r = tracer.trail(tracer.cell(a.x, a.y), a.region, tracer.cell(b.x, b.y), b.region);
        if (r.tier == 0) {
            ++st.trails_untraced;
            continue;
        }
        ++traced[p.s];
        ++traced[p.t];
        db::RoadTableRow row;
        row.kind = derive::ROAD_KIND_TRAIL;
        row.from_settlement = p.s;
        row.to_settlement = p.t;
        row.built_year = std::max(a.founded_year, b.founded_year);
        // 8.3: the earlier ruin ends the trail; the smaller id when both fell that year.
        if (a.ruined_year && (!b.ruined_year || *a.ruined_year <= *b.ruined_year)) {
            row.ended_year = a.ruined_year;
            row.ending_event = a.ruin_event;
        } else if (b.ruined_year) {
            row.ended_year = b.ruined_year;
            row.ending_event = b.ruin_event;
        }
        finish(row, r);
        tracer.mark(r.cells, derive::SHARED_TRAIL);
        ++st.trails;
        rows.push_back(std::move(row));
    }
    st.smooth = tracer.smooth_stats();
    return rows;
}

namespace {

std::vector<std::int64_t> layer_values(const StageContext& context, std::string_view name) {
    const db::LayerGrid& g = context.layer(name);
    std::vector<std::int64_t> out;
    std::visit(
        [&out](const auto& v) {
            out.reserve(v.size());
            for (const auto x : v) {
                out.push_back(static_cast<std::int64_t>(x));
            }
        },
        g.values);
    return out;
}

}  // namespace

void run_routes(StageContext& context) {
    if (context.regions().empty()) {
        fail("input precondition: no region rows");
    }
    const RoutesTuning t = derive::routes_tuning_from(context.content());
    const std::vector<std::int64_t> elevation = layer_values(context, "elevation");
    const std::vector<std::int64_t> water = layer_values(context, "water");
    const std::vector<std::int64_t> river = layer_values(context, "river");
    const std::vector<std::int64_t> walk = layer_values(context, "walk_area");
    const std::vector<std::int64_t> region = layer_values(context, "region");
    RoutesWorld w;
    w.seed = context.seed();
    w.n = static_cast<std::int32_t>(context.map_size());
    w.end_year = context.history_params().span;
    w.elevation = elevation;
    w.water = water;
    w.river = river;
    w.walk_area = walk;
    w.region = region;
    w.regions = context.regions();
    w.region_borders = context.region_borders();
    w.passes = context.passes();
    w.settlements = context.settlements();
    w.sites = context.sites();
    w.relations = context.relations();
    w.region_control = context.region_controls();
    w.events = context.events();
    w.event_participants = context.event_participants();
    w.event_values = context.event_values();
    RoutesStats stats;
    for (const db::RoadTableRow& row : derive_routes(w, t, &stats)) {
        context.write_road(row);
    }
    context.set_meta_integer(derive::META_TRAILS_UNTRACED, stats.trails_untraced);
    context.set_meta_integer(derive::META_BRIDGE_CELLS, t.bridge_cells);
    context.set_meta_integer(derive::META_SHARED_GROUND, t.shared_ground);
    context.set_meta_integer(derive::META_FERRY_PERMILLE, t.ferry_permille);
}

}  // namespace worldgen::stages
