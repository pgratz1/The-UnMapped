// P6-03 4 and 5: the cost grid, the wander field and the least-cost search.
//
// Determinism (23): integers only; products of two variable terms through
// checked_mul, path sums through checked_add; the search settles cells in
// ascending (d, cell index) from a binary heap whose order is that strict
// total order on distinct entries (two equal entries are the same cell at the
// same cost, so their order cannot matter), and a cell takes an offer when
// (cost, predecessor) is lexicographically smaller, so the chain is fixed by
// the costs alone (5, "Result").

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>
#include <vector>

#include "derive/routes_internal.hpp"
#include "worldgen/core/checked.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/data/schema.hpp"
#include "worldgen/derive/routes.hpp"
#include "worldgen/history/draw.hpp"
#include "worldgen/stages/elevation.hpp"

namespace worldgen::derive {

namespace {

constexpr std::int32_t DX[8] = {1, 1, 0, -1, -1, -1, 0, 1};
constexpr std::int32_t DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};
constexpr std::int64_t INF_COST = std::numeric_limits<std::int64_t>::max();
constexpr std::int32_t NO_PRED = std::numeric_limits<std::int32_t>::max();

std::int64_t lattice_value(std::uint64_t key, std::int64_t X, std::int64_t Y) {
    return static_cast<std::int64_t>(
        history::draw(key, 0U, static_cast<std::uint64_t>(X), static_cast<std::uint64_t>(Y), 0U) % 1001U);
}

// 4.1 n(x, y) from the four lattice values around the cell.
std::int64_t blend(std::int64_t v00, std::int64_t v10, std::int64_t v01, std::int64_t v11, std::int64_t s,
                   std::int64_t fx, std::int64_t fy) {
    std::int64_t sum = checked_mul(v00, checked_mul(s - fx, s - fy));
    sum = checked_add(sum, checked_mul(v10, checked_mul(fx, s - fy)));
    sum = checked_add(sum, checked_mul(v01, checked_mul(s - fx, fy)));
    sum = checked_add(sum, checked_mul(v11, checked_mul(fx, fy)));
    return sum / checked_mul(s, s);
}

bool is_diagonal(int code) noexcept {
    return (code & 1) == 1;
}

std::int64_t abs64(std::int64_t v) noexcept {
    return v < 0 ? -v : v;
}

}  // namespace

RoutesTuning routes_tuning_from(const data::ContentSet& content) {
    const data::Definition* d = content.find(data::DERIVE_KIND, data::DERIVE_ROUTES_ID);
    if (d == nullptr) {
        fatal("routes: tuning: the content has no definition derive.routes");
    }
    const data::Record& r = d->record;
    RoutesTuning t;
    t.grade_ref_permille = r.get_int("grade_ref_permille");
    t.grade_cap_permille = r.get_int("grade_cap_permille");
    t.grade_max_permille = r.get_int("grade_max_permille");
    t.shore_permille = r.get_int("shore_permille");
    t.ford_cost = r.get_int("ford_cost");
    t.bridge_cost = r.get_int("bridge_cost");
    t.wander_cells = r.get_int("wander_cells");
    t.wander_permille = r.get_int("wander_permille");
    t.shared_permille = r.get_int("shared_permille");
    t.steep_factor = r.get_int("steep_factor");
    t.cut_radius = r.get_int("cut_radius");
    t.end_radius = r.get_int("end_radius");
    t.tier3_margin = r.get_int("tier3_margin");
    t.sea_shore_permille = r.get_int("sea_shore_permille");
    t.trail_max_cells = r.get_int("trail_max_cells");
    t.trails_max = r.get_int("trails_max");
    t.trail_margin = r.get_int("trail_margin");
    t.max_settled = r.get_int("max_settled");
    t.bridge_cells = r.get_int("bridge_cells");
    t.smooth_cells = r.get_int("smooth_cells");
    t.smooth_pull_cells = r.get_int("smooth_pull_cells");
    t.smooth_pull_permille = r.get_int("smooth_pull_permille");
    t.smooth_offset_permille = r.get_int("smooth_offset_permille");
    t.smooth_trail_permille = r.get_int("smooth_trail_permille");
    t.smooth_cost_permille = r.get_int("smooth_cost_permille");
    t.near_cells = r.get_int("near_cells");
    t.shared_wander_permille = r.get_int("shared_wander_permille");
    t.shared_walk = r.get_int("shared_walk");
    t.shared_ground = r.get_int("shared_ground");
    t.ferry_permille = r.get_int("ferry_permille");  // P6-06a 2.6: absent = 0 (off)
    return t;
}

std::int64_t wander_at(std::uint64_t key, std::int32_t x, std::int32_t y, const RoutesTuning& t) {
    if (x < 0 || y < 0 || t.wander_cells < 1) {
        fatal("wander_at: negative cell or lattice spacing below 1");
    }
    const std::int64_t s = t.wander_cells;
    const std::int64_t X = x / s, Y = y / s, fx = x % s, fy = y % s;
    const std::int64_t n = blend(lattice_value(key, X, Y), lattice_value(key, X + 1, Y), lattice_value(key, X, Y + 1),
                                 lattice_value(key, X + 1, Y + 1), s, fx, fy);
    return checked_mul(t.wander_permille, n) / 1000;
}

CostGrid build_cost_grid(std::int32_t n, std::span<const std::int64_t> elevation, std::span<const std::int64_t> water,
                         std::span<const std::int64_t> river, std::span<const std::int64_t> walk_area,
                         std::span<const std::int64_t> region, std::uint64_t wander_key, const RoutesTuning& t) {
    const std::size_t cells = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    if (n < 1 || elevation.size() != cells || water.size() != cells || river.size() != cells ||
        walk_area.size() != cells || region.size() != cells) {
        fatal("routes: a layer does not have n * n cells");
    }
    CostGrid g;
    g.n = n;
    g.h.resize(cells);
    g.water.resize(cells);
    g.river.resize(cells);
    g.walk.resize(cells);
    g.region.resize(cells);
    for (std::size_t i = 0; i < cells; ++i) {
        if (elevation[i] < -32768 || elevation[i] > 32767 || water[i] < 0 || water[i] > 3 || river[i] < 0 ||
            river[i] > 255 || walk_area[i] < 0 || walk_area[i] > 65535 || region[i] < 0 || region[i] > 65535) {
            fatal("routes: a layer value outside its range");
        }
        g.h[i] = worldgen::height_mm(static_cast<std::int32_t>(elevation[i]));
        g.water[i] = static_cast<std::uint8_t>(water[i]);
        g.river[i] = static_cast<std::uint8_t>(river[i]);
        g.walk[i] = static_cast<std::uint16_t>(walk_area[i]);
        g.region[i] = static_cast<std::uint16_t>(region[i]);
    }
    g.beach.assign(cells, 0U);
    g.sea_coast.assign(cells, 0U);
    for (std::int32_t y = 0; y < n; ++y) {
        for (std::int32_t x = 0; x < n; ++x) {
            const std::size_t i = static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
            bool ocean_near = false, dry_near = false;
            for (int d = 0; d < 8; ++d) {
                const std::int32_t nx = x + DX[d], ny = y + DY[d];
                if (nx < 0 || ny < 0 || nx >= n || ny >= n) {
                    continue;
                }
                const std::uint8_t w = g.water[static_cast<std::size_t>(ny) * static_cast<std::size_t>(n) +
                                               static_cast<std::size_t>(nx)];
                ocean_near = ocean_near || w == 3U;
                dry_near = dry_near || w != 3U;
            }
            g.beach[i] = g.water[i] <= 1U && ocean_near ? 1U : 0U;
            g.sea_coast[i] = g.water[i] == 3U && dry_near ? 1U : 0U;
        }
    }
    // 4.1 with the lattice cached by lattice index (23).
    const std::int64_t s = t.wander_cells;
    const std::int64_t lat = n / s + 2;
    std::vector<std::int64_t> v(static_cast<std::size_t>(lat * lat));
    for (std::int64_t Y = 0; Y < lat; ++Y) {
        for (std::int64_t X = 0; X < lat; ++X) {
            v[static_cast<std::size_t>(Y * lat + X)] = lattice_value(wander_key, X, Y);
        }
    }
    g.wander.resize(cells);
    for (std::int32_t y = 0; y < n; ++y) {
        for (std::int32_t x = 0; x < n; ++x) {
            const std::int64_t X = x / s, Y = y / s, fx = x % s, fy = y % s;
            const auto at = [&](std::int64_t a, std::int64_t b) { return v[static_cast<std::size_t>(b * lat + a)]; };
            const std::int64_t nv = blend(at(X, Y), at(X + 1, Y), at(X, Y + 1), at(X + 1, Y + 1), s, fx, fy);
            g.wander[static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x)] =
                checked_mul(t.wander_permille, nv) / 1000;
        }
    }
    return g;
}

std::int64_t step_grade(const CostGrid& grid, std::int32_t u, std::int32_t v) {
    const std::int32_t dx = v % grid.n - u % grid.n;
    const std::int32_t dy = v / grid.n - u / grid.n;
    const bool diagonal = dx != 0 && dy != 0;
    const std::int64_t R = diagonal ? 22627 : 16000;
    const std::int64_t dh = abs64(grid.h[static_cast<std::size_t>(v)] - grid.h[static_cast<std::size_t>(u)]);
    return checked_mul(dh, 1000) / R;
}

std::int64_t path_add(std::int64_t a, std::int64_t b) {
    if (b > 0 && a > std::numeric_limits<std::int64_t>::max() - b) {
        fatal("routes: path cost overflow");
    }
    return checked_add(a, b);
}

std::int64_t step_cost(const CostGrid& grid, std::int32_t u, std::int32_t v, bool shared, bool steep,
                       const RoutesTuning& t) {
    const std::int32_t dx = v % grid.n - u % grid.n;
    const std::int32_t dy = v / grid.n - u / grid.n;
    const bool diagonal = dx != 0 && dy != 0;
    const std::int64_t L = diagonal ? 7 : 5;
    const std::int64_t g = std::min(step_grade(grid, u, v), t.grade_cap_permille);
    const std::int64_t G2 = checked_mul(t.grade_ref_permille, t.grade_ref_permille);
    const std::int64_t base = checked_mul(L, checked_add(1000, checked_mul(checked_mul(g, g), 1000) / G2));
    const std::size_t vi = static_cast<std::size_t>(v);
    // Look round three: on a shared cell only shared_wander_permille of the
    // wander term counts.
    const std::int64_t wander = shared ? checked_mul(grid.wander[vi], t.shared_wander_permille) / 1000 : grid.wander[vi];
    const std::int64_t F = 1000 + (grid.beach[vi] != 0U ? t.shore_permille : 0) + wander;
    const std::int64_t river =
        grid.water[vi] == 1U ? (std::int64_t{grid.river[vi]} >= BRIDGE_CLASS ? t.bridge_cost : t.ford_cost) : 0;
    std::int64_t c = checked_add(checked_mul(base, F) / 1000, river);
    if (shared) {
        c = checked_mul(c, t.shared_permille) / 1000;
    }
    if (steep) {
        c = checked_mul(c, t.steep_factor);
    }
    return c;
}

std::int64_t sea_step_cost(const CostGrid& grid, std::int32_t u, std::int32_t v, bool shared, const RoutesTuning& t) {
    const std::int32_t dx = v % grid.n - u % grid.n;
    const std::int32_t dy = v / grid.n - u / grid.n;
    const bool diagonal = dx != 0 && dy != 0;
    const std::int64_t base = (diagonal ? 7 : 5) * std::int64_t{1000};
    const std::size_t vi = static_cast<std::size_t>(v);
    const std::int64_t F = 1000 + (grid.sea_coast[vi] != 0U ? t.sea_shore_permille : 0) + grid.wander[vi];
    std::int64_t c = checked_mul(base, F) / 1000;
    if (shared) {
        c = checked_mul(c, t.shared_permille) / 1000;
    }
    return c;
}

bool LandRule::special(std::int32_t v) const {
    return std::binary_search(works.begin(), works.end(), v) || std::binary_search(ends.begin(), ends.end(), v);
}

std::vector<std::int64_t> realm_regions(std::span<const db::RegionControlRow> control,
                                        std::span<const db::RelationRow> relations, std::int64_t builder,
                                        std::int64_t year) {
    std::vector<std::int64_t> out;
    if (builder < 1) {
        return out;
    }
    std::vector<std::int64_t> civs{builder};
    for (const db::RelationRow& r : relations) {
        if (r.kind != "alliance" || r.since > year || (r.until && year >= *r.until)) {
            continue;
        }
        if (r.a_id == builder) {
            civs.push_back(r.b_id);
        } else if (r.b_id == builder) {
            civs.push_back(r.a_id);
        }
    }
    std::stable_sort(civs.begin(), civs.end());
    for (const db::RegionControlRow& c : control) {
        if (c.from_year <= year && (!c.to_year || year < *c.to_year) &&
            std::binary_search(civs.begin(), civs.end(), c.civ)) {
            out.push_back(c.region);
        }
    }
    std::stable_sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

// --- The search (5) ---------------------------------------------------------------------

void SearchScratch::prepare(std::size_t cells) {
    if (d.size() != cells) {
        d.assign(cells, INF_COST);
        pred.assign(cells, NO_PRED);
        settled.assign(cells, 0U);
        touched.clear();
    }
}

void SearchScratch::reset() {
    for (const std::int32_t c : touched) {
        const std::size_t i = static_cast<std::size_t>(c);
        d[i] = INF_COST;
        pred[i] = NO_PRED;
        settled[i] = 0U;
    }
    touched.clear();
    heap.clear();
}

namespace {

using Entry = std::pair<std::int64_t, std::int32_t>;  // (d, cell index)

// A binary min-heap on (d, cell index), the lexicographic order of 5.
void heap_push(std::vector<Entry>& h, Entry e) {
    h.push_back(e);
    std::size_t i = h.size() - 1U;
    while (i > 0U) {
        const std::size_t p = (i - 1U) / 2U;
        if (!(h[i] < h[p])) {
            break;
        }
        std::swap(h[i], h[p]);
        i = p;
    }
}

Entry heap_pop(std::vector<Entry>& h) {
    const Entry top = h.front();
    h.front() = h.back();
    h.pop_back();
    std::size_t i = 0;
    const std::size_t n = h.size();
    for (;;) {
        const std::size_t l = 2U * i + 1U, r = l + 1U;
        std::size_t m = i;
        if (l < n && h[l] < h[m]) {
            m = l;
        }
        if (r < n && h[r] < h[m]) {
            m = r;
        }
        if (m == i) {
            break;
        }
        std::swap(h[i], h[m]);
        i = m;
    }
    return top;
}

// The generic search of 5. allowed(u, v, code, w) returns false when the
// step does not exist and sets w to its weight otherwise. extra(u, offer)
// may offer further moves from the settled cell u to cells that are not its
// 8-neighbours (L-N5's lake bridges: a straight run, whose cells between u
// and the target are filled in when the chain is read back); it calls
// offer(v, w) with the move's whole weight.
template <class Allowed, class Extra>
TraceResult search(const CostGrid& grid, std::int32_t from, std::int32_t to, const RoutesTuning& t, int tier,
                   SearchScratch& s, const Allowed& allowed, const Extra& extra) {
    TraceResult out;
    const std::size_t cells = static_cast<std::size_t>(grid.n) * static_cast<std::size_t>(grid.n);
    if (from < 0 || to < 0 || static_cast<std::size_t>(from) >= cells || static_cast<std::size_t>(to) >= cells) {
        fatal("routes: a trace end outside the map");
    }
    s.prepare(cells);
    s.reset();
    const auto offer = [&s](std::int32_t v, std::int64_t dv, std::int32_t u) {
        const std::size_t vi = static_cast<std::size_t>(v);
        if (dv < s.d[vi] || (dv == s.d[vi] && u < s.pred[vi])) {
            if (s.d[vi] == INF_COST) {
                s.touched.push_back(v);
            }
            s.d[vi] = dv;
            s.pred[vi] = u;
            heap_push(s.heap, Entry{dv, v});
        }
    };
    s.d[static_cast<std::size_t>(from)] = 0;
    s.pred[static_cast<std::size_t>(from)] = -1;
    s.touched.push_back(from);
    heap_push(s.heap, Entry{0, from});
    std::int64_t settled = 0;
    bool found = false;
    while (!s.heap.empty()) {
        const Entry e = heap_pop(s.heap);
        const std::size_t ui = static_cast<std::size_t>(e.second);
        if (s.settled[ui] != 0U || e.first != s.d[ui]) {
            continue;
        }
        s.settled[ui] = 1U;
        if (e.second == to) {
            found = true;
            break;
        }
        ++settled;
        if (settled >= t.max_settled) {
            break;
        }
        const std::int32_t ux = e.second % grid.n, uy = e.second / grid.n;
        for (int code = 0; code < 8; ++code) {
            const std::int32_t vx = ux + DX[code], vy = uy + DY[code];
            if (vx < 0 || vy < 0 || vx >= grid.n || vy >= grid.n) {
                continue;
            }
            const std::int32_t v = vy * grid.n + vx;
            if (s.settled[static_cast<std::size_t>(v)] != 0U) {
                continue;
            }
            std::int64_t w = 0;
            if (!allowed(e.second, v, code, w)) {
                continue;
            }
            offer(v, path_add(e.first, w), e.second);
        }
        extra(e.second, [&](std::int32_t v, std::int64_t w) {
            if (s.settled[static_cast<std::size_t>(v)] == 0U) {
                offer(v, path_add(e.first, w), e.second);
            }
        });
    }
    if (!found) {
        return out;
    }
    out.tier = tier;
    out.cost = s.d[static_cast<std::size_t>(to)];
    for (std::int32_t c = to; c != -1; c = s.pred[static_cast<std::size_t>(c)]) {
        out.cells.push_back(c);
        const std::int32_t p = s.pred[static_cast<std::size_t>(c)];
        if (p < 0) {
            continue;
        }
        // A move of extra: the straight run's cells between c and p.
        const std::int32_t dx = p % grid.n - c % grid.n, dy = p / grid.n - c / grid.n;
        const std::int32_t k = std::max(dx < 0 ? -dx : dx, dy < 0 ? -dy : dy);
        for (std::int32_t j = 1; j < k; ++j) {
            out.cells.push_back(c + j * (dy / k) * grid.n + j * (dx / k));
        }
    }
    std::reverse(out.cells.begin(), out.cells.end());
    return out;
}

}  // namespace

TraceResult trace_land(const CostGrid& grid, const LandRule& rule, std::int32_t from, std::int32_t to,
                       const SharedCells& shared, const RoutesTuning& t, SearchScratch* scratch) {
    SearchScratch own;
    SearchScratch& s = scratch != nullptr ? *scratch : own;
    const std::int32_t n = grid.n;
    const auto reg = [&](std::int32_t c) -> std::size_t { return grid.region[static_cast<std::size_t>(c)]; };
    const auto in_box = [&](std::int32_t c) {
        const std::int32_t x = c % n, y = c / n;
        return !rule.boxed || (x >= rule.x0 && x <= rule.x1 && y >= rule.y0 && y <= rule.y1);
    };
    // Tiers 1 to 3 keep to P, the realm land (L-N7) and the cells of earlier
    // roads (L-N9); tier 4 to any land.
    const bool whole = rule.tier >= 4;
    const auto cell_ok = [&](std::int32_t c) {
        return grid.land(c) && in_box(c) && (whole || rule.region_allowed(reg(c)) || rule.on_ground(c));
    };
    if (!cell_ok(from) || !cell_ok(to)) {
        return TraceResult{};
    }
    if (from == to) {
        return TraceResult{rule.tier, {from}, 0};
    }
    // The weight of entering land cell v from p (a land cell, or the last
    // water cell of a bridge), without the corner rule; false when the
    // region order (checked from the land cell o: p itself, or the cell a
    // bridge leaves) or tier 1's grade refuses it.
    const auto enter = [&](std::int32_t o, std::int32_t p, std::int32_t v, std::int64_t& w) {
        if (rule.tier <= 2 && !rule.in_order(reg(o), reg(v))) {
            return false;
        }
        // Lead ruling L-N1: tier 1 enters a land cell whose step has a grade
        // of at most grade_max_permille, or a works or end cell; it does not
        // read walk_area. Tiers 2 to 4 keep 6.2's soundness (walk_area > 0
        // and the grade) for the steep factor.
        if (rule.tier == 1) {
            if (!rule.special(v) && step_grade(grid, p, v) > t.grade_max_permille) {
                return false;
            }
            w = step_cost(grid, p, v, shared.at(v), false, t);
            return true;
        }
        // Look round three: with shared_walk, a cell of an earlier road is
        // walkable ground (a tier-1 road may cross cells of walk_area 0).
        const bool on_shared = shared.at(v);
        const bool walkable = grid.walk[static_cast<std::size_t>(v)] > 0U || (t.shared_walk != 0 && on_shared);
        const bool sound = rule.special(v) || (walkable && step_grade(grid, p, v) <= t.grade_max_permille);
        w = step_cost(grid, p, v, on_shared, !sound, t);
        // Tier 4 (impl notes, "Untraced roads"): a cell outside P and the
        // realm land costs steep_factor times as much, so the road keeps to
        // the ground of tiers 1 to 3 where it can.
        if (whole && !rule.region_allowed(reg(v))) {
            w = checked_mul(w, t.steep_factor);
        }
        return true;
    };
    const auto allowed = [&](std::int32_t u, std::int32_t v, int code, std::int64_t& w) {
        if (!cell_ok(v)) {
            return false;
        }
        if (is_diagonal(code)) {
            const std::int32_t ux = u % n, uy = u / n;
            const std::size_t c1 = static_cast<std::size_t>(uy * n + ux + DX[code]);
            const std::size_t c2 = static_cast<std::size_t>((uy + DY[code]) * n + ux);
            if (grid.water[c1] != 0U && grid.water[c2] != 0U) {
                return false;
            }
        }
        return enter(u, u, v, w);
    };
    // L-N5, L-N8 bridges: from land cell u, in each step direction, a run of
    // 1 to `bridge` water cells (lake or sea, water 2 or 3) followed by a
    // land cell v of another land body than u's (when rule.body is given).
    // A water cell keeps the box (tier 3) and no region rule; it weighs
    // L * 1000 + bridge_cost (L 5 straight, 7 diagonal), times
    // shared_permille / 1000 on a shared cell, times steep_factor at tier 4
    // when its region is outside P and the realm land. The landing on v
    // weighs as an ordinary step from the last water cell, with the region
    // order checked from u. No corner rule on the run. A scan reads at most
    // bridge + 1 cells per direction and stops at once on a land cell, so
    // only shore cells scan.
    const auto bridges = [&](std::int32_t u, const auto& offer_move) {
        if (rule.bridge <= 0) {
            return;
        }
        const std::uint32_t body_u = rule.body != nullptr ? (*rule.body)[static_cast<std::size_t>(u)] : 0U;
        const std::int32_t ux = u % n, uy = u / n;
        for (int code = 0; code < 8; ++code) {
            const std::int64_t L = is_diagonal(code) ? 7 : 5;
            std::int64_t sum = 0;
            std::int32_t prev = u;
            for (std::int64_t j = 1; j <= rule.bridge + 1; ++j) {
                const std::int64_t cx = ux + j * DX[code], cy = uy + j * DY[code];
                if (cx < 0 || cy < 0 || cx >= n || cy >= n) {
                    break;
                }
                const std::int32_t c = static_cast<std::int32_t>(cy * n + cx);
                if (grid.water[static_cast<std::size_t>(c)] >= 2U) {
                    if (j > rule.bridge || !in_box(c)) {
                        break;
                    }
                    std::int64_t w = checked_add(checked_mul(L, 1000), t.bridge_cost);
                    if (shared.at(c)) {
                        w = checked_mul(w, t.shared_permille) / 1000;
                    }
                    if (whole && !rule.region_allowed(reg(c))) {
                        w = checked_mul(w, t.steep_factor);
                    }
                    sum = path_add(sum, w);
                    prev = c;
                    continue;
                }
                std::int64_t w = 0;
                const bool other_body =
                    rule.body == nullptr || (*rule.body)[static_cast<std::size_t>(c)] != body_u;
                if (j >= 2 && other_body && cell_ok(c) && enter(u, prev, c, w)) {
                    offer_move(c, path_add(sum, w));
                }
                break;
            }
        }
    };
    TraceResult r = search(grid, from, to, t, rule.tier, s, allowed, bridges);
    if (rule.bridge > 0 && r.tier != 0) {
        // Two bridges of one chain could share a lake cell; such a chain
        // fails this tier (W2 refuses a repeated cell).
        std::vector<std::int32_t> sorted = r.cells;
        std::stable_sort(sorted.begin(), sorted.end());
        if (std::adjacent_find(sorted.begin(), sorted.end()) != sorted.end()) {
            return TraceResult{};
        }
    }
    return r;
}

TraceResult trace_sea(const CostGrid& grid, std::int32_t from, std::int32_t to, const SharedCells& shared,
                      const RoutesTuning& t, SearchScratch* scratch) {
    SearchScratch own;
    SearchScratch& s = scratch != nullptr ? *scratch : own;
    const std::int32_t n = grid.n;
    if (from == to) {
        return TraceResult{1, {from}, 0};
    }
    const auto ocean = [&](std::int32_t c) { return grid.water[static_cast<std::size_t>(c)] == 3U; };
    const auto allowed = [&](std::int32_t u, std::int32_t v, int code, std::int64_t& w) {
        if (u == from) {
            if (!ocean(v)) {
                return false;
            }
        } else if (v != to) {
            if (!ocean(v)) {
                return false;
            }
            if (is_diagonal(code)) {
                const std::int32_t ux = u % n, uy = u / n;
                if (!ocean(uy * n + ux + DX[code]) && !ocean((uy + DY[code]) * n + ux)) {
                    return false;
                }
            }
        }
        w = sea_step_cost(grid, u, v, shared.at(v), t);
        return true;
    };
    const auto none = [](std::int32_t, const auto&) {};
    return search(grid, from, to, t, 1, s, allowed, none);
}

TraceResult trace_ferry(const CostGrid& grid, const LandRule& rule, const std::vector<std::uint32_t>& body,
                        std::int32_t from, std::int32_t to, const SharedCells& shared, const RoutesTuning& t,
                        SearchScratch* scratch) {
    SearchScratch own;
    SearchScratch& s = scratch != nullptr ? *scratch : own;
    const std::int32_t n = grid.n;
    const std::size_t cells = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    if (body.size() != cells) {
        fatal("routes: the land bodies do not cover the map");
    }
    if (from < 0 || to < 0 || static_cast<std::size_t>(from) >= cells || static_cast<std::size_t>(to) >= cells) {
        fatal("routes: a trace end outside the map");
    }
    const std::uint32_t body_a = body[static_cast<std::size_t>(from)];
    const std::uint32_t body_b = body[static_cast<std::size_t>(to)];
    if (t.ferry_permille <= 0 || body_a == 0U || body_b == 0U || body_a == body_b) {
        return TraceResult{};
    }
    // 2.2: the cell classes; NONE for every other cell (land of a third body).
    enum : int { NONE = 0, A = 1, W = 2, B = 3 };
    const auto cls = [&](std::int32_t c) -> int {
        const std::size_t i = static_cast<std::size_t>(c);
        if (grid.water[i] >= 2U) {
            return W;
        }
        return body[i] == body_a ? A : (body[i] == body_b ? B : NONE);
    };
    const auto ferry_mask = [&](std::int32_t c) {
        return shared.mask != nullptr && ((*shared.mask)[static_cast<std::size_t>(c)] & SHARED_FERRY) != 0U;
    };
    const auto allowed = [&](std::int32_t u, std::int32_t v, int code, std::int64_t& w) {
        const int cu = cls(u), cv = cls(v);
        const std::int64_t L = is_diagonal(code) ? 7 : 5;
        const std::int32_t ux = u % n, uy = u / n;
        const std::size_t c1 = static_cast<std::size_t>(uy * n + ux + DX[code]);
        const std::size_t c2 = static_cast<std::size_t>((uy + DY[code]) * n + ux);
        if ((cu == A && cv == A) || (cu == B && cv == B)) {
            // The land corner rule (P6-03 2) and the land weight.
            if (is_diagonal(code) && grid.water[c1] != 0U && grid.water[c2] != 0U) {
                return false;
            }
            w = step_cost(grid, u, v, false, false, t);
            if (!rule.region_allowed(grid.region[static_cast<std::size_t>(v)])) {
                w = checked_mul(w, t.steep_factor);
            }
            return true;
        }
        if ((cu == A && cv == W) || (cu == W && cv == B)) {
            w = checked_mul(L, t.ferry_permille);  // no corner rule onto or off the water
            return true;
        }
        if (cu == W && cv == W) {
            // The water corner rule: refused when both corner cells are land.
            if (is_diagonal(code) && grid.water[c1] <= 1U && grid.water[c2] <= 1U) {
                return false;
            }
            w = checked_mul(L, t.ferry_permille);
            if (ferry_mask(v)) {
                w = checked_mul(w, t.shared_permille) / 1000;
            }
            return true;
        }
        return false;  // W to A, B to W, A to B and every move of a third body
    };
    const auto none = [](std::int32_t, const auto&) {};
    TraceResult r = search(grid, from, to, t, 4, s, allowed, none);
    return r;
}

TraceResult trace_ferry(const CostGrid& grid, const LandRule& rule, const std::vector<std::uint32_t>& body,
                        std::int32_t from, std::int32_t to, const SharedCells& shared, const RoutesTuning& t) {
    return trace_ferry(grid, rule, body, from, to, shared, t, nullptr);
}

TraceResult trace_land(const CostGrid& grid, const LandRule& rule, std::int32_t from, std::int32_t to,
                       const SharedCells& shared, const RoutesTuning& t) {
    return trace_land(grid, rule, from, to, shared, t, nullptr);
}

TraceResult trace_sea(const CostGrid& grid, std::int32_t from, std::int32_t to, const SharedCells& shared,
                      const RoutesTuning& t) {
    return trace_sea(grid, from, to, shared, t, nullptr);
}

std::int64_t octile5(std::int64_t dx, std::int64_t dy) noexcept {
    const std::int64_t a = abs64(dx), b = abs64(dy);
    return 5 * std::max(a, b) + 2 * std::min(a, b);
}

}  // namespace worldgen::derive
