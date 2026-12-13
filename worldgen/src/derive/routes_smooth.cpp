// P6-03 lead ruling L-N6: the smoothing of a traced road or trail between the
// search and the stored row (impl notes, "Smoothing (L-N6)", which holds the
// exact rule for the reference).
//
// In short (as changed by "Look round two" in the impl notes): the search
// decides the corridor; the cells that must not move (the ends, lake-bridge
// cells and their chain neighbours, and cells of earlier rows) stay; between
// them the chain is pulled straight where a straight line is valid and costs
// at most smooth_pull_permille more, the straight pieces get side points
// every smooth_cells cells moved by a keyed offset whose side turns at three
// points in four, and a Hermite curve through those points, whose end
// tangents run through the chain before and after, is rasterised back to an
// 8-connected chain. Every new piece is checked against the move rule of the
// row's tier, may cross no more river cells than the traced piece, keeps off
// earlier roads by near_cells and costs at most smooth_cost_permille more; a
// piece that fails is tried with the offsets turned to the other side, then
// at half the offset on either side (look round three), then clamped toward
// the allowed side point by point, then split into parts of
// smooth_cells and smooth_cells / 4 traced cells; a part that still fails
// keeps its traced cells. Finally loops that come back beside the chain are
// cut.
//
// Determinism (23): integers only (fixed point 1/256 of a cell, floor
// division, checked products); every loop runs in chain order; the one draw
// is stream 162's key with w0 = 1 (words 0 and 1); per-cell scratch is a vector by cell.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "derive/routes_internal.hpp"
#include "worldgen/core/checked.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/core/math.hpp"
#include "worldgen/core/wide.hpp"
#include "worldgen/derive/routes.hpp"
#include "worldgen/history/draw.hpp"

namespace worldgen::derive {

namespace {

constexpr std::int64_t FP = 256;  // fixed point: 1/256 of a cell

// Audit A2: the bound behind the plain products below. Control points are
// clamped to the map, so a cell difference is below n and a piece's step
// count S = 4 (d + 1) is at most 4 n; the Smoother refuses n above
// N_MAX = 2^13, so S <= 2^15. Then s, S <= 2^15, S^3 <= 2^45, every Hermite
// weight (2 s^3, 3 s^2 S, s S^2, ...) is below 2^47 and their sums below
// 2^48; dx^2 + dy^2 < 2^27; an offset |o| <= 64 * 256 * 500 / 1000 = 8192
// (smooth_cells and smooth_offset_permille at their bounds), so o * half
// <= 2^14 and dy * o < 2^26. The products with the control coordinates
// (up to 2^21) go through checked_mul.
constexpr std::int64_t N_MAX = std::int64_t{1} << 13;
constexpr std::int64_t S_MAX = std::int64_t{1} << 15;

std::int64_t abs64(std::int64_t v) noexcept {
    return v < 0 ? -v : v;
}

std::int64_t cheb(std::int32_t n, std::int32_t a, std::int32_t b) noexcept {
    return std::max(abs64(std::int64_t{a % n} - b % n), abs64(std::int64_t{a / n} - b / n));
}

struct Pt {
    std::int64_t x = 0, y = 0;  // fixed point
};

class Smoother {
public:
    Smoother(const CostGrid& grid, const LandRule& rule, std::span<const std::int32_t> cells,
             const SharedCells& shared, const RoutesTuning& t, std::uint64_t key, SmoothScratch& s, SmoothStats& st)
        : g_(grid), r_(rule), c_(cells), sh_(shared), t_(t), key_(key), s_(s), st_(st), n_(grid.n),
          open_(rule.tier >= 3), whole_(rule.tier >= 4) {}

    std::vector<std::int32_t> run() {
        std::vector<std::int32_t> out(c_.begin(), c_.end());
        const std::size_t m = c_.size();
        if (t_.smooth_cells <= 0 || m < 3U) {
            return out;
        }
        if (n_ < 1 || n_ > N_MAX) {
            fatal("routes: smoothing on a map wider than 8192 cells");
        }
        const std::size_t cells = static_cast<std::size_t>(n_) * static_cast<std::size_t>(n_);
        s_.prepare(cells);
        for (std::size_t i = 0; i < m; ++i) {
            const std::size_t ci = static_cast<std::size_t>(c_[i]);
            s_.orig[ci] = static_cast<std::int32_t>(i);
            s_.occ[ci] = 1U;
            s_.touched.push_back(c_[i]);
        }
        // Rule 1: the fixed positions.
        std::vector<std::uint8_t> fixed(m, 0U);
        fixed[0] = 1U;
        fixed[m - 1U] = 1U;
        for (std::size_t i = 0; i < m; ++i) {
            const std::size_t ci = static_cast<std::size_t>(c_[i]);
            if (g_.water[ci] >= 2U) {  // a lake bridge (rivers are not fixed: rule 6's crossing counts)
                fixed[i] = 1U;
                if (i > 0U) {
                    fixed[i - 1U] = 1U;
                }
                if (i + 1U < m) {
                    fixed[i + 1U] = 1U;
                }
            }
            if (sh_.at(c_[i])) {  // works cells are not fixed (look round two)
                fixed[i] = 1U;
            }
        }
        // Rule 2: the spans between consecutive fixed positions, in order.
        std::vector<std::int32_t> result;
        result.push_back(c_[0]);
        std::size_t a = 0;
        for (std::size_t b = 1; b < m; ++b) {
            if (fixed[b] == 0U) {
                continue;
            }
            if (b - a >= 2U) {
                ++st_.spans;
                span(a, b, result);
            } else {
                result.push_back(c_[b]);
            }
            a = b;
        }
        result = unloop(result);
        s_.reset();
        if (result != out) {
            ++st_.rows_changed;
        }
        return result;
    }

private:
    [[nodiscard]] std::size_t reg(std::int32_t c) const { return g_.region[static_cast<std::size_t>(c)]; }
    [[nodiscard]] std::int32_t idx_of(std::int32_t c) const { return r_.idx_at(reg(c)); }
    // L-N7: tiers 1 to 3 keep to P and the realm land, tier 4 to any land.
    [[nodiscard]] bool cell_ok(std::int32_t c) const {
        const std::int32_t x = c % n_, y = c / n_;
        const bool in_box = !r_.boxed || (x >= r_.x0 && x <= r_.x1 && y >= r_.y0 && y <= r_.y1);
        // L-N9: foreign ground only on a traced cell of this row (such a cell
        // is an earlier road's, so fixed by rule 1): no new cell leaves P and
        // the realm land.
        return g_.land(c) && in_box &&
               (whole_ || r_.region_allowed(reg(c)) ||
                (r_.on_ground(c) && s_.orig[static_cast<std::size_t>(c)] >= 0));
    }
    [[nodiscard]] bool sound(std::int32_t u, std::int32_t v) const {
        if (r_.special(v)) {
            return true;
        }
        return step_grade(g_, u, v) <= t_.grade_max_permille;
    }
    // Rule 6: the step u -> v (8-neighbours) under the tier's move rule.
    [[nodiscard]] bool step_ok(std::int32_t u, std::int32_t v) const {
        const std::int32_t dx = v % n_ - u % n_, dy = v / n_ - u / n_;
        if (dx != 0 && dy != 0) {
            const std::size_t c1 = static_cast<std::size_t>(u + dx), c2 = static_cast<std::size_t>(u + dy * n_);
            if (g_.water[c1] != 0U && g_.water[c2] != 0U) {
                return false;
            }
        }
        if (!open_ && !r_.in_order(reg(u), reg(v))) {
            return false;
        }
        const std::int32_t ou = s_.orig[static_cast<std::size_t>(u)];
        if (ou >= 0 && s_.orig[static_cast<std::size_t>(v)] == ou + 1) {
            return true;  // a step of the traced chain
        }
        return sound(u, v);
    }
    // The search's weight of u -> v at the row's tier (trace_land's enter).
    [[nodiscard]] std::int64_t weight(std::int32_t u, std::int32_t v) const {
        if (r_.tier == 1) {
            return step_cost(g_, u, v, sh_.at(v), false, t_);
        }
        const bool on_shared = sh_.at(v);
        const bool walkable = g_.walk[static_cast<std::size_t>(v)] > 0U || (t_.shared_walk != 0 && on_shared);
        const bool ok = r_.special(v) || (walkable && step_grade(g_, u, v) <= t_.grade_max_permille);
        std::int64_t w = step_cost(g_, u, v, on_shared, !ok, t_);
        if (whole_ && !r_.region_allowed(reg(v))) {
            w = checked_mul(w, t_.steep_factor);
        }
        return w;
    }
    // Rule 6: seq replaces the traced positions i .. j (seq.front() = c[i],
    // seq.back() = c[j], 8-connected, no repeat).
    [[nodiscard]] bool piece_ok(const std::vector<std::int32_t>& seq, std::size_t i, std::size_t j) const {
        std::int64_t wet = 0, wet_bridge = 0, cost = 0;
        for (std::size_t p = 1; p < seq.size(); ++p) {
            const std::int32_t v = seq[p];
            if (!cell_ok(v)) {
                return false;
            }
            const std::size_t vi = static_cast<std::size_t>(v);
            if (p + 1U < seq.size()) {
                const std::int32_t o = s_.orig[vi];
                const bool inside = o > static_cast<std::int32_t>(i) && o < static_cast<std::int32_t>(j);
                if (s_.occ[vi] != 0U && !inside) {
                    return false;
                }
                if (o < 0 && (g_.water[vi] >= 2U || g_.beach[vi] != 0U || sh_.at(v) || near_road(v))) {
                    return false;
                }
            }
            if (g_.water[vi] == 1U) {
                ++wet;
                wet_bridge += std::int64_t{g_.river[vi]} >= BRIDGE_CLASS ? 1 : 0;
            }
            if (!step_ok(seq[p - 1U], v)) {
                return false;
            }
            cost = path_add(cost, weight(seq[p - 1U], v));
        }
        // Look round two: no more river cells, nor bridge cells, than the
        // traced positions i + 1 .. j hold, and a cost of at most
        // (1000 + smooth_cost_permille) / 1000 of theirs.
        std::int64_t twet = 0, twet_bridge = 0;
        for (std::size_t p = i + 1U; p <= j; ++p) {
            const std::size_t ci = static_cast<std::size_t>(c_[p]);
            if (g_.water[ci] == 1U) {
                ++twet;
                twet_bridge += std::int64_t{g_.river[ci]} >= BRIDGE_CLASS ? 1 : 0;
            }
        }
        if (wet > twet || wet_bridge > twet_bridge) {
            return false;
        }
        return cost_ok(cost, W_[j - wa_] - W_[i - wa_], t_.smooth_cost_permille);
    }
    // Look round two: a new cell of a road may not lie within near_cells
    // (Chebyshev) of an earlier road cell, so that smoothing never lays a
    // road beside another.
    [[nodiscard]] bool near_road(std::int32_t v) const {
        return sh_.near != nullptr && t_.near_cells > 0 &&
               std::int64_t{(*sh_.near)[static_cast<std::size_t>(v)]} <= t_.near_cells;
    }
    // Rule 3: the straight line from cell a to cell b, D + 1 cells.
    [[nodiscard]] std::vector<std::int32_t> line(std::int32_t a, std::int32_t b) const {
        const std::int64_t ax = a % n_, ay = a / n_;
        const std::int64_t dx = b % n_ - ax, dy = b / n_ - ay;
        const std::int64_t D = std::max(abs64(dx), abs64(dy));
        std::vector<std::int32_t> out;
        for (std::int64_t k = 0; k <= D; ++k) {
            const std::int64_t x = ax + floor_div(2 * k * dx + D, 2 * D);
            const std::int64_t y = ay + floor_div(2 * k * dy + D, 2 * D);
            out.push_back(static_cast<std::int32_t>(y * n_ + x));
        }
        return out;
    }
    // Rule 5: the chain builder (gap fill, loop removal, corner thinning).
    void push(std::vector<std::int32_t>& out, std::int32_t c) {
        if (!out.empty() && cheb(n_, out.back(), c) > 1) {
            const std::vector<std::int32_t> fill = line(out.back(), c);
            for (std::size_t k = 1; k + 1U < fill.size(); ++k) {
                push_one(out, fill[k]);
            }
        }
        push_one(out, c);
    }
    void push_one(std::vector<std::int32_t>& out, std::int32_t c) {
        if (!out.empty() && out.back() == c) {
            return;
        }
        const std::size_t ci = static_cast<std::size_t>(c);
        if (s_.pos[ci] >= 0) {
            const std::size_t keep = static_cast<std::size_t>(s_.pos[ci]) + 1U;
            for (std::size_t k = keep; k < out.size(); ++k) {
                s_.pos[static_cast<std::size_t>(out[k])] = -1;
            }
            out.resize(keep);
            return;
        }
        while (out.size() >= 2U && cheb(n_, out[out.size() - 2U], c) <= 1) {
            s_.pos[static_cast<std::size_t>(out.back())] = -1;
            out.pop_back();
        }
        s_.pos[ci] = static_cast<std::int32_t>(out.size());
        s_.pos_touched.push_back(c);
        out.push_back(c);
    }
    void clear_pos(const std::vector<std::int32_t>& out) {
        for (const std::int32_t c : out) {
            s_.pos[static_cast<std::size_t>(c)] = -1;
        }
        for (const std::int32_t c : s_.pos_touched) {
            s_.pos[static_cast<std::size_t>(c)] = -1;
        }
        s_.pos_touched.clear();
    }

    [[nodiscard]] Pt at(std::size_t i) const {
        return Pt{std::int64_t{c_[i] % n_} * FP, std::int64_t{c_[i] / n_} * FP};
    }

    [[nodiscard]] std::int32_t cell_at(std::int64_t x, std::int64_t y) const {
        return static_cast<std::int32_t>(floor_div(y + FP / 2, FP) * n_ + floor_div(x + FP / 2, FP));
    }
    // Rule 4c: whether a clamped side point's cell may follow the previous
    // control cell `from`: every cell of line(from, to) after `from` is
    // cell_ok, a traced cell or a dry, non-beach, non-shared one, and at
    // tiers 1 and 2 its region position does not fall below `last` nor rise
    // above `end_idx`; `last` becomes the position of `to`.
    [[nodiscard]] bool side_ok(std::int32_t from, std::int32_t to, std::int32_t& last, std::int32_t end_idx) const {
        const std::vector<std::int32_t> ln = from == to ? std::vector<std::int32_t>{to} : line(from, to);
        std::int32_t cur = last;
        for (std::size_t p = (from == to ? 0U : 1U); p < ln.size(); ++p) {
            const std::int32_t v = ln[p];
            const std::size_t vi = static_cast<std::size_t>(v);
            if (!cell_ok(v) || (!whole_ && !r_.region_allowed(reg(v)))) {
                return false;  // L-N9: a side never runs over foreign ground
            }
            if (s_.orig[vi] < 0 && (g_.water[vi] != 0U || g_.beach[vi] != 0U || sh_.at(v))) {
                return false;
            }
            // L-N7: a cell of realm land is free of the order; another
            // keeps it (an end key on realm land outside P bounds nothing).
            if (!open_ && !r_.realm_at(reg(v))) {
                const std::int32_t iv = idx_of(v);
                if (iv < cur || (end_idx >= 0 && iv > end_idx)) {
                    return false;
                }
                cur = iv;
            }
        }
        last = cur;
        return true;
    }

    // Rule 4: the control points for the key positions; mode 2 or -2 the
    // offsets times mode / 2, 0 none, MODE_CLAMP each offset clamped toward
    // the allowed side (rule 4c); key_at[k] is the index in the result of
    // key k.
    static constexpr int MODE_CLAMP = 3;
    std::vector<Pt> polygon(const std::vector<std::size_t>& keys, int mode, std::vector<std::size_t>& key_at) {
        std::vector<Pt> v;
        key_at.clear();
        const std::int64_t N = t_.smooth_cells;
        std::int64_t amax0 = N * FP * t_.smooth_offset_permille / 1000;
        if (r_.trail) {
            amax0 = amax0 * t_.smooth_trail_permille / 1000;
        }
        const std::int64_t hi = std::int64_t{n_ - 1} * FP;
        std::int64_t count = 0;  // side points so far in this polygon
        bool negative = false;
        for (std::size_t k = 0; k + 1U < keys.size(); ++k) {
            const Pt p = at(keys[k]), q = at(keys[k + 1U]);
            key_at.push_back(v.size());
            v.push_back(p);
            const std::int64_t dx = (q.x - p.x) / FP, dy = (q.y - p.y) / FP;
            const std::int64_t oct = octile5(dx, dy);
            std::int64_t parts = std::max<std::int64_t>(1, (oct + (5 * N) / 2) / (5 * N));
            if (parts == 1 && 2 * oct >= 5 * N) {
                parts = 2;  // a short pair still gets one side point
            }
            const std::int64_t seg = std::min(oct / parts, 5 * N);
            const std::int64_t amax = amax0 * seg / (5 * N);
            const std::int64_t lo = amax / 2;
            const std::int64_t len = std::max<std::int64_t>(
                1, static_cast<std::int64_t>(isqrt_u64(static_cast<std::uint64_t>(dx * dx + dy * dy))));
            std::int32_t from = c_[keys[k]];
            std::int32_t last = open_ ? 0 : idx_of(from);
            const std::int32_t end_idx = open_ ? 0 : idx_of(c_[keys[k + 1U]]);
            for (std::int64_t r = 1; r < parts; ++r) {
                const std::int64_t bx = p.x + floor_div(checked_mul(r, q.x - p.x), parts);
                const std::int64_t by = p.y + floor_div(checked_mul(r, q.y - p.y), parts);
                const std::uint64_t ax = static_cast<std::uint64_t>(floor_div(bx + FP / 2, FP));
                const std::uint64_t ay = static_cast<std::uint64_t>(floor_div(by + FP / 2, FP));
                const std::int64_t mag = lo + static_cast<std::int64_t>(history::pick(
                                                  history::draw(key_, 1U, ax, ay, 0U), static_cast<std::uint64_t>(amax - lo + 1)));
                const std::uint64_t d1 = history::draw(key_, 1U, ax, ay, 1U);
                if (count == 0) {
                    negative = history::pick(d1, 2U) == 1U;
                } else if (history::pick(d1, 4U) != 0U) {
                    negative = !negative;  // the side turns at three points in four
                }
                ++count;
                const std::int64_t o = negative ? -mag : mag;
                const auto place = [&](std::int64_t off) {
                    return Pt{std::clamp<std::int64_t>(bx + floor_div(-dy * off, len), 0, hi),
                              std::clamp<std::int64_t>(by + floor_div(dx * off, len), 0, hi)};
                };
                if (mode != MODE_CLAMP) {
                    v.push_back(place(floor_div(o * mode, 2)));
                    continue;
                }
                const std::int64_t cands[5] = {o, -o, floor_div(o, 2), floor_div(-o, 2), 0};
                Pt chosen = place(0);
                for (const std::int64_t off : cands) {
                    const Pt pt = place(off);
                    const std::int32_t cell = cell_at(pt.x, pt.y);
                    std::int32_t l = last;
                    if (off == 0 || side_ok(from, cell, l, end_idx)) {
                        chosen = pt;
                        if (off != 0) {
                            last = l;  // the chord point (offset 0) leaves `last` as it was
                        }
                        from = cell;
                        break;
                    }
                }
                v.push_back(chosen);
            }
        }
        key_at.push_back(v.size());
        v.push_back(at(keys.back()));
        return v;
    }

    // Rule 5: the cells of the Hermite pieces from control point j0 to j1.
    std::vector<std::int32_t> curve(const std::vector<Pt>& v, std::size_t j0, std::size_t j1, const Pt* before,
                                    const Pt* after) {
        std::vector<std::int32_t> out;
        const auto chord = [&](std::size_t j) {
            return std::max<std::int64_t>(1, octile5(v[j + 1U].x - v[j].x, v[j + 1U].y - v[j].y));
        };
        const std::size_t last = v.size() - 1U;
        for (std::size_t j = j0; j < j1; ++j) {
            const Pt p0 = v[j], p1 = v[j + 1U];
            Pt m0{p1.x - p0.x, p1.y - p0.y};
            Pt m1 = m0;
            const std::int64_t dj = chord(j);
            const Pt* pv = j > 0U ? &v[j - 1U] : before;
            const Pt* nx = j + 1U < last ? &v[j + 2U] : after;
            if (pv != nullptr) {
                const std::int64_t dp = std::max<std::int64_t>(1, octile5(p0.x - pv->x, p0.y - pv->y));
                m0 = Pt{floor_div(checked_mul(p1.x - pv->x, dj), dp + dj), floor_div(checked_mul(p1.y - pv->y, dj), dp + dj)};
            }
            if (nx != nullptr) {
                const std::int64_t dn = std::max<std::int64_t>(1, octile5(nx->x - p1.x, nx->y - p1.y));
                m1 = Pt{floor_div(checked_mul(nx->x - p0.x, dj), dj + dn), floor_div(checked_mul(nx->y - p0.y, dj), dj + dn)};
            }
            const std::int64_t S = 4 * (std::max(abs64(p1.x - p0.x), abs64(p1.y - p0.y)) / FP + 1);
            if (S > S_MAX) {
                fatal("routes: smoothing piece of more than 2^15 steps");  // A2: cannot happen for n <= N_MAX
            }
            const std::int64_t S2 = S * S, S3 = S2 * S;
            for (std::int64_t s = (j == j0 ? 0 : 1); s <= S; ++s) {
                const std::int64_t s2 = s * s, s3 = s2 * s;
                const std::int64_t h00 = 2 * s3 - 3 * s2 * S + S3;
                const std::int64_t h10 = s3 - 2 * s2 * S + s * S2;
                const std::int64_t h01 = -2 * s3 + 3 * s2 * S;
                const std::int64_t h11 = s3 - s2 * S;
                const auto coord = [&](std::int64_t a0, std::int64_t t0, std::int64_t a1, std::int64_t t1) {
                    std::int64_t num = checked_mul(h00, a0);
                    num = checked_add(num, checked_mul(h10, t0));
                    num = checked_add(num, checked_mul(h01, a1));
                    num = checked_add(num, checked_mul(h11, t1));
                    const std::int64_t cell = floor_div(checked_add(num, (FP / 2) * S3), FP * S3);
                    return std::clamp<std::int64_t>(cell, 0, n_ - 1);
                };
                const std::int64_t x = coord(p0.x, m0.x, p1.x, m1.x);
                const std::int64_t y = coord(p0.y, m0.y, p1.y, m1.y);
                push(out, static_cast<std::int32_t>(y * n_ + x));
            }
        }
        clear_pos(out);
        return out;
    }

    // Rule 3: the key positions of the span a .. b.
    std::vector<std::size_t> keys_of(std::size_t a, std::size_t b) {
        W_.assign(b - a + 1U, 0);  // W[k]: traced cost from a to a + k
        wa_ = a;
        std::vector<std::int64_t>& W = W_;
        for (std::size_t k = a + 1U; k <= b; ++k) {
            W[k - a] = path_add(W[k - a - 1U], weight(c_[k - 1U], c_[k]));
        }
        const std::size_t N = static_cast<std::size_t>(t_.smooth_cells);
        const std::size_t P = static_cast<std::size_t>(t_.smooth_pull_cells);
        std::vector<std::size_t> keys{a};
        std::size_t i = a;
        while (i < b) {
            std::vector<std::size_t> cands;
            if (b - i <= P) {
                cands.push_back(b);
            }
            for (std::size_t k = P / N; k >= 1U; --k) {
                if (i + k * N < b) {
                    cands.push_back(i + k * N);
                }
            }
            std::size_t pick_j = std::min(b, i + N);
            for (const std::size_t j : cands) {
                const std::vector<std::int32_t> ln = line(c_[i], c_[j]);
                if (!piece_ok(ln, i, j)) {
                    continue;
                }
                std::int64_t cost = 0;
                for (std::size_t p = 1; p < ln.size(); ++p) {
                    cost = path_add(cost, weight(ln[p - 1U], ln[p]));
                }
                if (cost_ok(cost, W[j - a] - W[i - a], t_.smooth_pull_permille)) {
                    pick_j = j;
                    break;
                }
            }
            keys.push_back(pick_j);
            i = pick_j;
        }
        return keys;
    }

    // Audit A1: cost * 1000 <= traced * (1000 + smooth_pull_permille),
    // compared exactly in 128 bits, so no product can overflow (tier 4
    // applies steep_factor twice and w reaches about 2.1e14 at the bounds).
    [[nodiscard]] bool cost_ok(std::int64_t cost, std::int64_t traced, std::int64_t extra_permille) const {
        if (cost < 0 || traced < 0) {
            fatal("routes: smoothing with a negative path cost");
        }
        const U128 lhs = mul_u64_wide(static_cast<std::uint64_t>(cost), 1000U);
        const U128 rhs = mul_u64_wide(static_cast<std::uint64_t>(traced),
                                      static_cast<std::uint64_t>(1000 + extra_permille));
        return lhs <= rhs;
    }

    void span(std::size_t a, std::size_t b, std::vector<std::int32_t>& result) {
        chunks(keys_of(a, b), 0, result);
    }

    // Rule 7: the pieces between consecutive key positions. Each piece is
    // tried with the tangent modes "joined" (the ends' tangents through the
    // chain before and after this key list) then "chord", and in each with
    // the polygons of mode 2, -2, 1, -1 (half offsets, look round three)
    // and clamped; a piece that fails them all is
    // split at every smooth_cells traced positions (top level, longer than
    // smooth_cells), else tried straight (mode 0, at most smooth_cells
    // positions), else keeps its traced cells.
    // level 0: the keys of rule 3; 1: a level-0 piece split every
    // smooth_cells positions; 2: a level-1 piece split every
    // max(2, smooth_cells / 4) positions, tried straight only (mode 0).
    void chunks(const std::vector<std::size_t>& keys, int level, std::vector<std::int32_t>& result) {
        // Look round three: the half offsets (modes 1 and -1) come before
        // the clamped polygon, so that a piece whose full bend costs too
        // much or crosses a river once more still bends a little.
        static constexpr int MODES[5] = {2, -2, 1, -1, MODE_CLAMP};
        static constexpr std::size_t FLAT = 5U;  // the slot of mode 0
        std::vector<std::vector<Pt>> polys(6);   // modes 2, -2, 1, -1, clamp, 0
        std::vector<std::vector<std::size_t>> key_at(6);
        const std::size_t N = static_cast<std::size_t>(t_.smooth_cells);
        const std::size_t T = std::max<std::size_t>(1U, N / 2U);
        const std::size_t m = c_.size();
        // The joined tangents' outer points: the built chain T cells back
        // from its end when this call starts, and the traced cell T
        // positions after the last key.
        bool has_before = false, has_after = false;
        Pt before, after;
        if (result.size() >= 2U) {
            const std::size_t bi = result.size() > T + 1U ? result.size() - 1U - T : 0U;
            before = Pt{std::int64_t{result[bi] % n_} * FP, std::int64_t{result[bi] / n_} * FP};
            has_before = true;
        }
        if (keys.back() + 1U < m) {
            after = at(std::min(m - 1U, keys.back() + T));
            has_after = true;
        }
        const auto attempt = [&](std::size_t slot, int mode, std::size_t k, bool joined) {
            if (polys[slot].empty()) {
                polys[slot] = polygon(keys, mode, key_at[slot]);
            }
            const std::vector<std::int32_t> seq =
                curve(polys[slot], key_at[slot][k], key_at[slot][k + 1U], joined && has_before ? &before : nullptr,
                      joined && has_after ? &after : nullptr);
            const std::size_t i = keys[k], j = keys[k + 1U];
            if (seq.front() != c_[i] || seq.back() != c_[j] || !piece_ok(seq, i, j)) {
                return false;
            }
            accept(seq, i, j, result);
            return true;
        };
        for (std::size_t k = 0; k + 1U < keys.size(); ++k) {
            const std::size_t i = keys[k], j = keys[k + 1U];
            const bool outer = k == 0U || k + 2U == keys.size();
            bool done = false;
            for (int tm = 0; tm < 2 && !done && level < 2; ++tm) {
                if (tm == 1 && !outer) {
                    break;  // an inner piece has the same curve in both modes
                }
                for (std::size_t h = 0; h < 5U && !done; ++h) {
                    if (attempt(h, MODES[h], k, tm == 0)) {
                        ++(h < 2U ? st_.chunks_full : st_.chunks_half);
                        ++st_.chunks;
                        done = true;
                    }
                }
            }
            if (done) {
                continue;
            }
            const auto split = [&](std::size_t step, int to_level) {
                std::vector<std::size_t> sub;
                for (std::size_t p = i; p < j; p += step) {
                    sub.push_back(p);
                }
                sub.push_back(j);
                chunks(sub, to_level, result);
            };
            if (level == 0 && j - i > N) {
                split(N, 1);
                continue;
            }
            if (j - i <= N) {
                for (int tm = 0; tm < 2 && !done; ++tm) {
                    if (attempt(FLAT, 0, k, tm == 0)) {
                        ++st_.chunks_flat;
                        ++st_.chunks;
                        done = true;
                    }
                }
                if (done) {
                    continue;
                }
            }
            const std::size_t F = std::max<std::size_t>(2U, N / 4U);
            if (level < 2 && j - i > F) {
                split(F, 2);
                continue;
            }
            ++st_.chunks;
            ++st_.chunks_reverted;
            for (std::size_t p = i + 1U; p <= j; ++p) {
                result.push_back(c_[p]);
            }
        }
    }

    // Rule 8: loops. Walking the built chain in order, each cell v is joined
    // to the earliest kept cell u adjacent to it (Chebyshev 1) that lies at
    // least three cells before the last kept cell, when the step u -> v is
    // a dry step (neither cell water), passes the corner rule, the region
    // order and the grade (or v is special); the cells after u are dropped.
    [[nodiscard]] bool loop_step_ok(std::int32_t u, std::int32_t v) const {
        const std::size_t ui = static_cast<std::size_t>(u), vi = static_cast<std::size_t>(v);
        if (g_.water[ui] != 0U || g_.water[vi] != 0U) {
            return false;
        }
        const std::int32_t dx = v % n_ - u % n_, dy = v / n_ - u / n_;
        if (dx != 0 && dy != 0 && g_.water[static_cast<std::size_t>(u + dx)] != 0U &&
            g_.water[static_cast<std::size_t>(u + dy * n_)] != 0U) {
            return false;
        }
        if (!open_ && !r_.in_order(reg(u), reg(v))) {
            return false;
        }
        return sound(u, v);
    }
    std::vector<std::int32_t> unloop(const std::vector<std::int32_t>& chain) {
        static constexpr std::int32_t DX[8] = {1, 1, 0, -1, -1, -1, 0, 1};
        static constexpr std::int32_t DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};
        std::vector<std::int32_t> out;
        for (const std::int32_t v : chain) {
            const std::int32_t vx = v % n_, vy = v / n_;
            std::int32_t best = -1;
            for (int d = 0; d < 8; ++d) {
                const std::int32_t x = vx + DX[d], y = vy + DY[d];
                if (x < 0 || y < 0 || x >= n_ || y >= n_) {
                    continue;
                }
                const std::int32_t q = s_.pos[static_cast<std::size_t>(y * n_ + x)];
                if (q >= 0 && static_cast<std::size_t>(q) + 4U <= out.size() && (best < 0 || q < best) &&
                    loop_step_ok(out[static_cast<std::size_t>(q)], v)) {
                    best = q;
                }
            }
            if (best >= 0) {
                for (std::size_t k = static_cast<std::size_t>(best) + 1U; k < out.size(); ++k) {
                    s_.pos[static_cast<std::size_t>(out[k])] = -1;
                }
                out.resize(static_cast<std::size_t>(best) + 1U);
                ++st_.loops_removed;
            }
            s_.pos[static_cast<std::size_t>(v)] = static_cast<std::int32_t>(out.size());
            out.push_back(v);
        }
        for (const std::int32_t c : out) {
            s_.pos[static_cast<std::size_t>(c)] = -1;
        }
        return out;
    }

    void accept(const std::vector<std::int32_t>& seq, std::size_t i, std::size_t j, std::vector<std::int32_t>& result) {
        for (std::size_t p = i + 1U; p < j; ++p) {
            s_.occ[static_cast<std::size_t>(c_[p])] = 0U;
        }
        for (std::size_t p = 1; p < seq.size(); ++p) {
            const std::size_t vi = static_cast<std::size_t>(seq[p]);
            if (s_.occ[vi] == 0U) {
                s_.occ[vi] = 1U;
                s_.touched.push_back(seq[p]);
            }
            result.push_back(seq[p]);
        }
    }

    const CostGrid& g_;
    const LandRule& r_;
    std::span<const std::int32_t> c_;
    const SharedCells& sh_;
    const RoutesTuning& t_;
    std::uint64_t key_;
    SmoothScratch& s_;
    SmoothStats& st_;
    std::int32_t n_;
    bool open_;
    bool whole_;  // tier 4: any land (L-N7)
    std::vector<std::int64_t> W_;  // rule 3's W of the span being smoothed
    std::size_t wa_ = 0;           // its first position
};

}  // namespace

void SmoothScratch::prepare(std::size_t cells) {
    if (orig.size() != cells) {
        orig.assign(cells, -1);
        occ.assign(cells, 0U);
        pos.assign(cells, -1);
        touched.clear();
        pos_touched.clear();
    }
}

void SmoothScratch::reset() {
    for (const std::int32_t c : touched) {
        orig[static_cast<std::size_t>(c)] = -1;
        occ[static_cast<std::size_t>(c)] = 0U;
    }
    touched.clear();
}

std::vector<std::int32_t> smooth_land(const CostGrid& grid, const LandRule& rule, std::span<const std::int32_t> cells,
                                      const SharedCells& shared, const RoutesTuning& t, std::uint64_t key,
                                      SmoothScratch* scratch, SmoothStats* stats) {
    SmoothScratch own;
    SmoothStats local;
    Smoother sm(grid, rule, cells, shared, t, key, scratch != nullptr ? *scratch : own,
                stats != nullptr ? *stats : local);
    return sm.run();
}

std::vector<std::int32_t> smooth_land(const CostGrid& grid, const LandRule& rule, std::span<const std::int32_t> cells,
                                      const SharedCells& shared, const RoutesTuning& t, std::uint64_t key,
                                      SmoothStats* stats) {
    return smooth_land(grid, rule, cells, shared, t, key, nullptr, stats);
}

}  // namespace worldgen::derive
