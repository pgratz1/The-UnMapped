// P6-03 lead ruling L-N6: the smoothing of a traced road or trail between the
// search and the stored row (impl notes, "Smoothing (L-N6)", which holds the
// exact rule for the reference).
//
// In short: the search decides the corridor; the cells that must not move
// (the ends, river and lake cells and their chain neighbours, works cells and
// cells of earlier rows) stay; between them the chain is pulled straight
// where a straight line is valid and costs at most smooth_pull_permille more,
// the straight pieces get side points every smooth_cells cells moved by a
// keyed offset, and a Hermite curve through those points is rasterised back
// to an 8-connected chain. Every new piece is checked against the move rule
// of the row's tier; a piece that fails is tried with the offsets turned to
// the other side, then halved (both sides), then with none, then split into
// parts of smooth_cells traced cells tried the same way; a part that still
// fails keeps its traced cells.
//
// Determinism (23): integers only (fixed point 1/256 of a cell, floor
// division, checked products); every loop runs in chain order; the one draw
// is stream 162's key with w0 = 1; per-cell scratch is a vector by cell.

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
          open_(rule.tier >= 3) {}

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
            if (g_.water[ci] != 0U) {
                fixed[i] = 1U;
                if (i > 0U) {
                    fixed[i - 1U] = 1U;
                }
                if (i + 1U < m) {
                    fixed[i + 1U] = 1U;
                }
            }
            if (sh_.at(c_[i]) || std::binary_search(r_.works.begin(), r_.works.end(), c_[i])) {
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
        s_.reset();
        if (result != out) {
            ++st_.rows_changed;
        }
        return result;
    }

private:
    [[nodiscard]] std::int32_t idx_of(std::int32_t c) const {
        const std::size_t r = g_.region[static_cast<std::size_t>(c)];
        return r < r_.idx.size() ? r_.idx[r] : -1;
    }
    [[nodiscard]] bool cell_ok(std::int32_t c) const {
        const std::int32_t x = c % n_, y = c / n_;
        const bool in_box = !r_.boxed || (x >= r_.x0 && x <= r_.x1 && y >= r_.y0 && y <= r_.y1);
        return g_.land(c) && in_box && (open_ || idx_of(c) >= 0);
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
        if (!open_) {
            const std::int32_t iu = idx_of(u), iv = idx_of(v);
            if (iv != iu && iv != iu + 1) {
                return false;
            }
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
        const bool ok = r_.special(v) || (g_.walk[static_cast<std::size_t>(v)] > 0U &&
                                          step_grade(g_, u, v) <= t_.grade_max_permille);
        std::int64_t w = step_cost(g_, u, v, sh_.at(v), !ok, t_);
        if (r_.tier == 4 && idx_of(v) < 0) {
            w = checked_mul(w, t_.steep_factor);
        }
        return w;
    }
    // Rule 6: seq replaces the traced positions i .. j (seq.front() = c[i],
    // seq.back() = c[j], 8-connected, no repeat).
    [[nodiscard]] bool piece_ok(const std::vector<std::int32_t>& seq, std::size_t i, std::size_t j) const {
        for (std::size_t p = 1; p < seq.size(); ++p) {
            const std::int32_t v = seq[p];
            if (!cell_ok(v)) {
                return false;
            }
            if (p + 1U < seq.size()) {
                const std::size_t vi = static_cast<std::size_t>(v);
                const std::int32_t o = s_.orig[vi];
                const bool inside = o > static_cast<std::int32_t>(i) && o < static_cast<std::int32_t>(j);
                if (s_.occ[vi] != 0U && !inside) {
                    return false;
                }
                if (o < 0 && (g_.water[vi] != 0U || g_.beach[vi] != 0U || sh_.at(v))) {
                    return false;
                }
            }
            if (!step_ok(seq[p - 1U], v)) {
                return false;
            }
        }
        return true;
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

    // Rule 4: the control points of the span for the key positions, the
    // offsets times half / 2 (half one of 2, -2, 1, -1, 0); key_at[k] is the
    // index in the result of key k.
    std::vector<Pt> polygon(const std::vector<std::size_t>& keys, std::int64_t half, std::vector<std::size_t>& key_at) {
        std::vector<Pt> v;
        key_at.clear();
        const std::int64_t N = t_.smooth_cells;
        const std::int64_t amax = N * FP * t_.smooth_offset_permille / 1000;
        const std::int64_t hi = std::int64_t{n_ - 1} * FP;
        for (std::size_t k = 0; k + 1U < keys.size(); ++k) {
            const Pt p = at(keys[k]), q = at(keys[k + 1U]);
            key_at.push_back(v.size());
            v.push_back(p);
            const std::int64_t dx = (q.x - p.x) / FP, dy = (q.y - p.y) / FP;
            const std::int64_t parts = std::max<std::int64_t>(1, (octile5(dx, dy) + (5 * N) / 2) / (5 * N));
            const std::int64_t len = std::max<std::int64_t>(
                1, static_cast<std::int64_t>(isqrt_u64(static_cast<std::uint64_t>(dx * dx + dy * dy))));
            for (std::int64_t r = 1; r < parts; ++r) {
                const std::int64_t bx = p.x + floor_div(checked_mul(r, q.x - p.x), parts);
                const std::int64_t by = p.y + floor_div(checked_mul(r, q.y - p.y), parts);
                const std::uint64_t ax = static_cast<std::uint64_t>(floor_div(bx + FP / 2, FP));
                const std::uint64_t ay = static_cast<std::uint64_t>(floor_div(by + FP / 2, FP));
                const std::int64_t lo = amax / 2;
                std::int64_t o = lo + static_cast<std::int64_t>(history::pick(history::draw(key_, 1U, ax, ay, 0U),
                                                                              static_cast<std::uint64_t>(amax - lo + 1)));
                if (history::pick(history::draw(key_, 1U, ax, ay, 1U), 2U) == 1U) {
                    o = -o;
                }
                o = floor_div(o * half, 2);
                const std::int64_t x = std::clamp<std::int64_t>(bx + floor_div(-dy * o, len), 0, hi);
                const std::int64_t y = std::clamp<std::int64_t>(by + floor_div(dx * o, len), 0, hi);
                v.push_back(Pt{x, y});
            }
        }
        key_at.push_back(v.size());
        v.push_back(at(keys.back()));
        return v;
    }

    // Rule 5: the cells of the Hermite pieces from control point j0 to j1.
    std::vector<std::int32_t> curve(const std::vector<Pt>& v, std::size_t j0, std::size_t j1) {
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
            if (j > 0U) {
                const std::int64_t dp = chord(j - 1U);
                m0 = Pt{floor_div(checked_mul(v[j + 1U].x - v[j - 1U].x, dj), dp + dj),
                        floor_div(checked_mul(v[j + 1U].y - v[j - 1U].y, dj), dp + dj)};
            }
            if (j + 1U < last) {
                const std::int64_t dn = chord(j + 1U);
                m1 = Pt{floor_div(checked_mul(v[j + 2U].x - v[j].x, dj), dj + dn),
                        floor_div(checked_mul(v[j + 2U].y - v[j].y, dj), dj + dn)};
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
        std::vector<std::int64_t> W(b - a + 1U, 0);  // W[k]: traced cost from a to a + k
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
                if (pull_ok(cost, W[j - a] - W[i - a])) {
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
    [[nodiscard]] bool pull_ok(std::int64_t cost, std::int64_t traced) const {
        if (cost < 0 || traced < 0) {
            fatal("routes: smoothing with a negative path cost");
        }
        const U128 lhs = mul_u64_wide(static_cast<std::uint64_t>(cost), 1000U);
        const U128 rhs = mul_u64_wide(static_cast<std::uint64_t>(traced),
                                      static_cast<std::uint64_t>(1000 + t_.smooth_pull_permille));
        return lhs <= rhs;
    }

    void span(std::size_t a, std::size_t b, std::vector<std::int32_t>& result) {
        chunks(keys_of(a, b), true, result);
    }

    // Rule 7: the pieces between consecutive key positions, each tried with
    // the polygons of the factors 2, -2, 1, -1, 0 (offset times f / 2); a
    // piece that fails all five is split at every smooth_cells positions of
    // the traced chain (top level only) and its parts tried the same way; a
    // part that fails keeps its cells.
    void chunks(const std::vector<std::size_t>& keys, bool top, std::vector<std::int32_t>& result) {
        static constexpr std::int64_t FACTORS[5] = {2, -2, 1, -1, 0};  // offset times f / 2
        std::vector<std::vector<Pt>> polys(5);
        std::vector<std::vector<std::size_t>> key_at(5);
        const std::size_t N = static_cast<std::size_t>(t_.smooth_cells);
        for (std::size_t k = 0; k + 1U < keys.size(); ++k) {
            const std::size_t i = keys[k], j = keys[k + 1U];
            bool done = false;
            for (std::size_t h = 0; h < 5U && !done; ++h) {
                const std::int64_t half = FACTORS[h];
                if (polys[h].empty()) {
                    polys[h] = polygon(keys, half, key_at[h]);
                }
                const std::vector<std::int32_t> seq = curve(polys[h], key_at[h][k], key_at[h][k + 1U]);
                if (seq.front() != c_[i] || seq.back() != c_[j]) {
                    continue;
                }
                if (!piece_ok(seq, i, j)) {
                    continue;
                }
                accept(seq, i, j, result);
                ++(h < 2U ? st_.chunks_full : (h < 4U ? st_.chunks_half : st_.chunks_flat));
                ++st_.chunks;
                done = true;
            }
            if (done) {
                continue;
            }
            if (top && j - i > N) {
                std::vector<std::size_t> sub;
                for (std::size_t p = i; p < j; p += N) {
                    sub.push_back(p);
                }
                sub.push_back(j);
                chunks(sub, false, result);
                continue;
            }
            ++st_.chunks;
            ++st_.chunks_reverted;
            for (std::size_t p = i + 1U; p <= j; ++p) {
                result.push_back(c_[p]);
            }
        }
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
