#pragma once

// P6-03 road network (docs/specs/p6-03-road-network.md r1): the C++ port of the test writer's reference
// worldgen/tests/reference/p6_03_routes_reference.py. Written from the spec and the reference, never from the
// engine's code. It uses only library API that exists before P6-03 (the world reader, stream_key, history::draw,
// sha256), so it compiles and runs before integration: the golden test compares it with the golden file now, and the
// property tests compare a 0.45.0 world's stored `road` table with it after integration (invariant 7).
//
// Contents (section numbers of the spec): the tuning of 11 (p603_f::interim), the points codec (13.2), wander and
// step cost (4), the search (5), roads with works cells and tiers (6), sea routes (7), trails (8), the network (9, 10),
// the reader checks W1 to W8 (15), the [routes] lines (16), draw_routes (17.4) and invariants 1 to 6 and 8 (21), on a
// world file (Inputs::load) or a hand-made grid (worldgen/tests/data/routes/grids.txt, parse_grids).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <queue>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include <doctest/doctest.h>

#include "worldgen/core/hash.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/history/draw.hpp"

#ifndef UNMAPPED_TEST_SOURCE_ROOT
#error "UNMAPPED_TEST_SOURCE_ROOT must name the repository root"
#endif

namespace p603_f {

using I64 = std::int64_t;
using I32 = std::int32_t;
using U8 = std::uint8_t;
using Bytes = std::vector<U8>;
using Tuning = std::map<std::string, I64>;

inline std::size_t sz(I64 x) { return static_cast<std::size_t>(x); }
// Floor division for b > 0 (the reference's //).
inline I64 fdiv(I64 a, I64 b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
inline std::string d(I64 x) { return std::to_string(x); }

inline constexpr I64 BRIDGE_CLASS = 3;
inline constexpr U8 OCEAN = 3, LAKE = 2, RIVER = 1;
inline constexpr I64 KIND_ROAD = 1, KIND_PASS_ROAD = 2, KIND_TRAIL = 3, KIND_SEA = 4;
inline constexpr I64 EV_ROAD = 142, EV_SEA = 147;
inline constexpr std::array<std::pair<int, int>, 8> D8 = {{{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}}};
inline constexpr I64 INF = std::numeric_limits<I64>::max();
inline I64 width_of(I64 kind) { return kind == 1 || kind == 2 ? 2 : kind == 3 ? 1 : 0; }
// P6-06a (docs/specs/p6-06a-ferries-and-mark-sizes.md r1): the port follows the 0.50.0 rules (the P6-03 golden's
// [routes] lines are v9 since P6-06a; its constant lines stay at 0.45.0): trace 4 (a ferry road) in W1 and W7, the
// [routes] block v9 and the ferry pass of the drawing. The ferry search itself is not ported: its rows are compared
// with the P6-06a golden (p6-06a-ferries.txt, from p6_06a_ferries_reference.py).
inline constexpr I64 TRACE_FERRY = 4;
inline constexpr I64 FERRY_LO = 1000, FERRY_HI = 100000;   // 2.6: optional, absent = 0 (off); not in optional_fields()
inline I64 ferry_of(const std::map<std::string, I64>& t) {
    const auto it = t.find("ferry_permille");
    return it == t.end() ? 0 : it->second;
}

struct Field {
    std::string name;
    I64 lo = 0, hi = 0, value = 0;
};
inline const std::vector<Field>& fields() {   // 11, in file order
    static const std::vector<Field> v = {
        {"grade_ref_permille", 10, 1000, 100}, {"grade_cap_permille", 100, 5000, 2000}, {"grade_max_permille", 10, 2000, 280},
        {"shore_permille", 0, 10000, 1500},    {"ford_cost", 0, 1000000, 4000},         {"bridge_cost", 0, 1000000, 12000},
        {"wander_cells", 2, 64, 8},            {"wander_permille", 0, 1000, 300},       {"shared_permille", 100, 1000, 650},
        {"steep_factor", 1, 100, 8},           {"cut_radius", 0, 32, 6},                {"end_radius", 0, 8, 2},
        {"tier3_margin", 0, 1024, 64},         {"sea_shore_permille", 0, 10000, 500},   {"trail_max_cells", 1, 4096, 160},
        {"trails_max", 0, 8, 3},               {"trail_margin", 0, 1024, 32},           {"max_settled", 1024, 67108864, 4194304},
        // lead rulings L-N5, L-N6 and L-N8 (bridge_cells, renamed from lake_bridge_cells), look round two; the
        // fixture's smooth_cells and near_cells are 0
        {"bridge_cells", 0, 160, 8},           {"smooth_cells", 0, 64, 0},              {"smooth_pull_cells", 0, 1024, 256},
        {"smooth_pull_permille", 0, 1000, 50}, {"smooth_offset_permille", 0, 500, 250}, {"smooth_trail_permille", 0, 1000, 800},
        {"smooth_cost_permille", 0, 1000, 200}, {"near_cells", 0, 16, 0},
    };
    return v;
}
// Optional fields after near_cells (look round three J1, J2; look round four L-N9): (name, lo, hi, absent value).
inline const std::vector<Field>& optional_fields() {
    static const std::vector<Field> v = {
        {"shared_wander_permille", 0, 1000, 1000}, {"shared_walk", 0, 1, 0}, {"shared_ground", 0, 1, 0}};
    return v;
}
inline Tuning interim() {
    Tuning t;
    for (const Field& f : fields()) t[f.name] = f.value;
    for (const Field& f : optional_fields()) t[f.name] = f.value;
    return t;
}

// --- 13.2: the points codec ----------------------------------------------------------------------------------------

inline void leb(Bytes& out, I64 n) {
    auto v = static_cast<std::uint64_t>(n);
    for (;;) {
        const auto b = static_cast<U8>(v & 0x7FU);
        v >>= 7U;
        if (v != 0U) {
            out.push_back(static_cast<U8>(b | 0x80U));
        } else {
            out.push_back(b);
            return;
        }
    }
}
inline int code_of(I64 N, I64 a, I64 b) {
    const I64 dx = b % N - a % N, dy = b / N - a / N;
    for (int c = 0; c < 8; ++c) {
        if (D8[sz(c)].first == dx && D8[sz(c)].second == dy) return c;
    }
    FAIL("cells " << a << " and " << b << " are not 8-neighbours");
    return -1;
}
inline Bytes encode_points(const std::vector<I32>& cells, I64 N) {
    Bytes out;
    leb(out, static_cast<I64>(cells.size()));
    if (cells.empty()) return out;
    leb(out, cells[0] % N);
    leb(out, cells[0] / N);
    std::vector<int> codes;
    for (std::size_t k = 1; k < cells.size(); ++k) codes.push_back(code_of(N, cells[k - 1], cells[k]));
    for (std::size_t k = 0; k < codes.size(); k += 2) {
        const int hi = k + 1 < codes.size() ? codes[k + 1] : 0;
        out.push_back(static_cast<U8>(codes[k] | (hi << 4)));
    }
    return out;
}
// 13.3: std::nullopt for a non-minimal varint, a first cell or a step outside the map, a code above 7 (reading T-2),
// a non-zero padding nibble, and trailing or missing bytes.
inline std::optional<std::uint64_t> read_leb(const Bytes& b, std::size_t& pos) {
    std::uint64_t v = 0;
    unsigned shift = 0;
    const std::size_t start = pos;
    for (;;) {
        if (pos >= b.size()) return std::nullopt;
        const U8 c = b[pos++];
        if (shift >= 64U) return std::nullopt;
        if (shift == 63U && (c & 0x7EU) != 0U) return std::nullopt;
        v |= static_cast<std::uint64_t>(c & 0x7FU) << shift;
        shift += 7U;
        if ((c & 0x80U) == 0U) break;
        if (pos - start >= 10U) return std::nullopt;
    }
    if (pos - start > 1U && b[pos - 1] == 0U) return std::nullopt;
    return v;
}
inline std::optional<std::vector<I32>> decode_points(const Bytes& b, I64 N) {
    std::size_t pos = 0;
    const auto n = read_leb(b, pos);
    if (!n) return std::nullopt;
    if (*n == 0U) {
        if (pos != b.size()) return std::nullopt;
        return std::vector<I32>{};
    }
    if (*n > static_cast<std::uint64_t>(N * N)) return std::nullopt;
    const auto x0 = read_leb(b, pos);
    if (!x0) return std::nullopt;
    const auto y0 = read_leb(b, pos);
    if (!y0) return std::nullopt;
    if (*x0 >= static_cast<std::uint64_t>(N) || *y0 >= static_cast<std::uint64_t>(N)) return std::nullopt;
    const std::size_t need = static_cast<std::size_t>(*n) / 2U;   // ceil((n - 1) / 2)
    if (b.size() - pos != need) return std::nullopt;
    I64 x = static_cast<I64>(*x0), y = static_cast<I64>(*y0);
    std::vector<I32> cells = {static_cast<I32>(y * N + x)};
    for (std::uint64_t k = 0; k + 1 < *n; ++k) {
        const U8 byte = b[pos + static_cast<std::size_t>(k / 2U)];
        const int c = (k % 2U) != 0U ? (byte >> 4U) : (byte & 0x0FU);
        if (c > 7) return std::nullopt;
        x += D8[sz(c)].first;
        y += D8[sz(c)].second;
        if (x < 0 || x >= N || y < 0 || y >= N) return std::nullopt;
        cells.push_back(static_cast<I32>(y * N + x));
    }
    if ((*n - 1U) % 2U == 1U && (b.back() >> 4U) != 0U) return std::nullopt;
    return cells;
}
inline std::string hex(const Bytes& b) {
    static const char* digits = "0123456789abcdef";
    std::string s;
    for (const U8 c : b) {
        s += digits[c >> 4U];
        s += digits[c & 15U];
    }
    return s;
}
inline Bytes unhex(const std::string& s) {
    Bytes b;
    for (std::size_t k = 0; k + 1 < s.size(); k += 2) b.push_back(static_cast<U8>(std::stoi(s.substr(k, 2), nullptr, 16)));
    return b;
}

// --- 4: wander and cost --------------------------------------------------------------------------------------------

inline I64 height_mm(I64 e) { return e > 0 ? 40 * e : 100 * e; }   // P1-07 3.2
inline std::uint64_t wander_key(std::uint64_t seed) { return worldgen::stream_key(seed, "derive.routes.wander"); }
inline I64 lattice(std::uint64_t key, I64 X, I64 Y) {
    return static_cast<I64>(worldgen::history::draw(key, 0, static_cast<std::uint64_t>(X), static_cast<std::uint64_t>(Y), 0) %
                            1001U);
}
inline I64 interp(I64 v00, I64 v10, I64 v01, I64 v11, I64 s, I64 fx, I64 fy) {
    return (v00 * (s - fx) * (s - fy) + v10 * fx * (s - fy) + v01 * (s - fx) * fy + v11 * fx * fy) / (s * s);
}
inline I64 wander_at(std::uint64_t key, I64 x, I64 y, const Tuning& t) {
    const I64 s = t.at("wander_cells");
    const I64 X = x / s, Y = y / s, fx = x % s, fy = y % s;
    const I64 n = interp(lattice(key, X, Y), lattice(key, X + 1, Y), lattice(key, X, Y + 1), lattice(key, X + 1, Y + 1), s, fx, fy);
    return t.at("wander_permille") * n / 1000;
}
// 4.2 on explicit inputs (the golden's cost vectors).
inline I64 cost_formula(const Tuning& t, bool diag, I64 eu, I64 ev, bool beach, I64 wander, I64 water_v, I64 river_v, bool shared,
                        bool steep) {
    const I64 L = diag ? 7 : 5, R = diag ? 22627 : 16000;
    const I64 graw = std::abs(height_mm(ev) - height_mm(eu)) * 1000 / R;
    const I64 gg = std::min(graw, t.at("grade_cap_permille"));
    const I64 G = t.at("grade_ref_permille");
    const I64 base = L * (1000 + gg * gg * 1000 / (G * G));
    const I64 F = 1000 + (beach ? t.at("shore_permille") : 0) + wander;
    const I64 river = water_v == RIVER ? (river_v >= BRIDGE_CLASS ? t.at("bridge_cost") : t.at("ford_cost")) : 0;
    I64 c = base * F / 1000 + river;
    if (shared) c = c * t.at("shared_permille") / 1000;
    if (steep) c = c * t.at("steep_factor");
    return c;
}

// The layers of 2 with lazily computed beach, coast-at-sea and wander, and a search workspace.
struct Grid {
    I64 N = 0;
    std::vector<I64> elev, water, river, walk, region;
    Tuning t;
    std::uint64_t key = 0;
    mutable std::vector<I64> wander_;
    mutable std::vector<U8> beach_, coast_;
    mutable std::map<std::pair<I64, I64>, I64> lat_;
    // search workspace
    mutable std::vector<I64> dist_;
    mutable std::vector<I32> pred_;
    mutable std::vector<U8> settled_;
    mutable std::vector<I32> touched_;
    mutable std::vector<I32> body_;

    void init(std::uint64_t seed) {
        key = wander_key(seed);
        const std::size_t nn = sz(N * N);
        wander_.assign(nn, -1);
        beach_.assign(nn, 2);
        coast_.assign(nn, 2);
        dist_.assign(nn, INF);
        pred_.assign(nn, -1);
        settled_.assign(nn, 0);
        lat_.clear();
        body_.clear();
    }
    // Impl notes "Untraced roads" rule 1: land bodies under 8-neighbour steps with the land corner rule, numbered from 1
    // by their first cell; lake and ocean cells 0.
    [[nodiscard]] const std::vector<I32>& bodies() const {
        if (!body_.empty()) return body_;
        body_.assign(sz(N * N), 0);
        I32 next = 0;
        std::vector<I64> q;
        for (I64 s0 = 0; s0 < N * N; ++s0) {
            if (body_[sz(s0)] != 0 || water[sz(s0)] > 1) continue;
            body_[sz(s0)] = ++next;
            q.assign(1, s0);
            for (std::size_t h = 0; h < q.size(); ++h) {
                const I64 u = q[h], x = u % N, y = u / N;
                for (const auto& [dx, dy] : D8) {
                    const I64 nx = x + dx, ny = y + dy;
                    if (nx < 0 || nx >= N || ny < 0 || ny >= N) continue;
                    const I64 v = ny * N + nx;
                    if (body_[sz(v)] != 0 || water[sz(v)] > 1) continue;
                    if (dx != 0 && dy != 0 && water[sz(y * N + nx)] != 0 && water[sz(ny * N + x)] != 0) continue;
                    body_[sz(v)] = next;
                    q.push_back(v);
                }
            }
        }
        return body_;
    }
    [[nodiscard]] bool land(I64 i) const { return water[sz(i)] == 0 || water[sz(i)] == 1; }
    template <class F>
    void each_nbr(I64 i, F f) const {
        const I64 x = i % N, y = i / N;
        for (const auto& [dx, dy] : D8) {
            const I64 nx = x + dx, ny = y + dy;
            if (nx >= 0 && nx < N && ny >= 0 && ny < N) f(ny * N + nx);
        }
    }
    [[nodiscard]] bool beach(I64 i) const {
        U8& b = beach_[sz(i)];
        if (b == 2) {
            bool any = false;
            each_nbr(i, [&](I64 j) { any = any || water[sz(j)] == OCEAN; });
            b = land(i) && any ? 1 : 0;
        }
        return b == 1;
    }
    [[nodiscard]] bool coast_at_sea(I64 i) const {
        U8& b = coast_[sz(i)];
        if (b == 2) {
            bool any = false;
            each_nbr(i, [&](I64 j) { any = any || water[sz(j)] != OCEAN; });
            b = water[sz(i)] == OCEAN && any ? 1 : 0;
        }
        return b == 1;
    }
    [[nodiscard]] I64 lat(I64 X, I64 Y) const {
        const auto k = std::make_pair(X, Y);
        const auto it = lat_.find(k);
        if (it != lat_.end()) return it->second;
        return lat_[k] = lattice(key, X, Y);
    }
    [[nodiscard]] I64 wander(I64 i) const {
        I64& w = wander_[sz(i)];
        if (w < 0) {
            const I64 s = t.at("wander_cells"), x = i % N, y = i / N;
            const I64 X = x / s, Y = y / s;
            const I64 n = interp(lat(X, Y), lat(X + 1, Y), lat(X, Y + 1), lat(X + 1, Y + 1), s, x % s, y % s);
            w = t.at("wander_permille") * n / 1000;
        }
        return w;
    }
    [[nodiscard]] I64 h(I64 i) const { return height_mm(elev[sz(i)]); }
    [[nodiscard]] bool diag(I64 u, I64 v) const { return u % N != v % N && u / N != v / N; }
    [[nodiscard]] I64 grade_raw(I64 u, I64 v) const { return std::abs(h(v) - h(u)) * 1000 / (diag(u, v) ? 22627 : 16000); }
    // 4.2 with J1 (look round three): a shared cell keeps shared_wander_permille of the wander term
    [[nodiscard]] I64 land_cost(I64 u, I64 v, bool shared, bool steep) const {
        const I64 wd = shared ? wander(v) * t.at("shared_wander_permille") / 1000 : wander(v);
        return cost_formula(t, diag(u, v), elev[sz(u)], elev[sz(v)], beach(v), wd, water[sz(v)], river[sz(v)], shared, steep);
    }
    [[nodiscard]] I64 sea_cost(I64 u, I64 v, bool shared) const {
        const I64 base = (diag(u, v) ? 7 : 5) * 1000;
        const I64 F = 1000 + (coast_at_sea(v) ? t.at("sea_shore_permille") : 0) + wander(v);
        I64 c = base * F / 1000;
        if (shared) c = c * t.at("shared_permille") / 1000;
        return c;
    }
    [[nodiscard]] bool land_corner_ok(I64 u, I64 v) const {
        if (!diag(u, v)) return true;
        return !(water[sz(u / N * N + v % N)] != 0 && water[sz(v / N * N + u % N)] != 0);
    }
    [[nodiscard]] bool sea_corner_ok(I64 u, I64 v) const {
        if (!diag(u, v)) return true;
        return !(water[sz(u / N * N + v % N)] != OCEAN && water[sz(v / N * N + u % N)] != OCEAN);
    }
};

// --- 5: the search ---------------------------------------------------------------------------------------------------

// The move rule of 6.3 and 8.2: tiers 1 to 3 and tier 4 (impl notes "Untraced roads": the whole map, a cell outside P
// and the realm land at steep_factor times the cost; stored as trace 3), `bridge` (L-N5, L-N8: the longest straight
// water run of a move), `realm` (L-N7: the realm land; empty for trails) and `ground` (L-N9: the mask of the earlier
// road rows' cells when shared_ground is 1, else null).
struct LandRule {
    I64 tier = 1;
    std::vector<I64> P;
    std::set<I64> works, ends;
    std::optional<std::array<I64, 4>> box;   // x0, y0, x1, y1 inclusive
    I64 bridge = 0;
    std::set<I64> realm;
    const std::vector<U8>* ground = nullptr;
    [[nodiscard]] bool special(I64 v) const { return works.count(v) != 0U || ends.count(v) != 0U; }
};

struct Trace {
    I64 tier = 0;   // the tier that found the chain (4 for tier 4), 0 when none
    std::vector<I32> cells;
    I64 cost = 0;
    LandRule rule;   // the rule of that tier (land traces)
};

// Dijkstra settling in ascending (d, cell); v takes (d_u + w, u) when below (d_v, pred_v); fails when the queue empties
// or max_settled cells were settled without the target (reading T-3: the target counts). step(u, v) returns the weight
// or -1 for a forbidden step; extra(u, offer) offers the further moves of a settled u (L-N5's bridges) after its eight
// neighbours. Between a cell and a predecessor that is no 8-neighbour the straight run is inserted; a chain that then
// holds a cell twice fails (L-N5 rule 4).
template <class Allowed, class Step, class Extra>
std::optional<std::pair<std::vector<I32>, I64>> search(const Grid& g, I64 src, I64 dst, Allowed allowed, Step step, I64 max_settled,
                                                       Extra extra) {
    auto& dist = g.dist_;
    auto& pred = g.pred_;
    auto& settled = g.settled_;
    auto& touched = g.touched_;
    for (const I32 c : touched) {
        dist[sz(c)] = INF;
        pred[sz(c)] = -1;
        settled[sz(c)] = 0;
    }
    touched.clear();
    using E = std::pair<I64, I64>;
    std::priority_queue<E, std::vector<E>, std::greater<E>> heap;
    dist[sz(src)] = 0;
    pred[sz(src)] = -1;
    touched.push_back(static_cast<I32>(src));
    heap.push({0, src});
    I64 count = 0;
    const I64 N = g.N;
    I64 du = 0;
    const auto offer = [&](I64 u, I64 v, I64 w) {
        const I64 nd = du + w;
        if (dist[sz(v)] == INF) touched.push_back(static_cast<I32>(v));
        if (nd < dist[sz(v)] || (nd == dist[sz(v)] && u < pred[sz(v)])) {
            dist[sz(v)] = nd;
            pred[sz(v)] = static_cast<I32>(u);
            heap.push({nd, v});
        }
    };
    while (!heap.empty()) {
        const auto [d0, u] = heap.top();
        heap.pop();
        du = d0;
        if (settled[sz(u)] != 0 || du != dist[sz(u)]) continue;
        settled[sz(u)] = 1;
        ++count;
        if (u == dst) {
            std::vector<I32> cells = {static_cast<I32>(u)};
            while (pred[sz(cells.back())] != -1) {
                const I64 v = cells.back(), p = pred[sz(v)];
                if (std::max(std::abs(p % N - v % N), std::abs(p / N - v / N)) > 1) {
                    const I64 dx = (p % N > v % N) - (p % N < v % N), dy = (p / N > v / N) - (p / N < v / N);
                    for (I64 c = v + dy * N + dx; c != p; c += dy * N + dx) cells.push_back(static_cast<I32>(c));
                }
                cells.push_back(static_cast<I32>(p));
            }
            std::reverse(cells.begin(), cells.end());
            if (std::set<I32>(cells.begin(), cells.end()).size() != cells.size()) return std::nullopt;
            return std::make_pair(cells, du);
        }
        if (count >= max_settled) return std::nullopt;
        const I64 x = u % N, y = u / N;
        for (const auto& [dx, dy] : D8) {
            const I64 nx = x + dx, ny = y + dy;
            if (nx < 0 || nx >= N || ny < 0 || ny >= N) continue;
            const I64 v = ny * N + nx;
            if (settled[sz(v)] != 0 || !allowed(v)) continue;
            const I64 w = step(u, v);
            if (w < 0) continue;
            offer(u, v, w);
        }
        extra(u, [&](I64 v, I64 w) {
            if (settled[sz(v)] == 0) offer(u, v, w);
        });
    }
    return std::nullopt;
}
template <class Allowed, class Step>
std::optional<std::pair<std::vector<I32>, I64>> search(const Grid& g, I64 src, I64 dst, Allowed allowed, Step step, I64 max_settled) {
    return search(g, src, dst, allowed, step, max_settled, [](I64, const auto&) {});
}

// The pieces of a land rule shared by the search and the smoothing (the reference's Fns).
struct RuleFns {
    const Grid& g;
    const LandRule& rule;
    const std::vector<U8>& shared;
    std::map<I64, I64> idx;
    I64 gmax = 0, steepf = 1, shared_walk = 0;
    RuleFns(const Grid& g_, const LandRule& r_, const std::vector<U8>& s_) : g(g_), rule(r_), shared(s_) {
        for (std::size_t k = 0; k < rule.P.size(); ++k) idx.emplace(rule.P[k], static_cast<I64>(k));
        gmax = g.t.at("grade_max_permille");
        steepf = g.t.at("steep_factor");
        shared_walk = g.t.at("shared_walk");
    }
    [[nodiscard]] I64 idx_of(I64 c) const {
        const auto it = idx.find(g.region[sz(c)]);
        return it == idx.end() ? -1 : it->second;
    }
    [[nodiscard]] bool in_box(I64 v) const {
        if (!rule.box) return true;
        const auto& b = *rule.box;
        const I64 x = v % g.N, y = v / g.N;
        return x >= b[0] && x <= b[2] && y >= b[1] && y <= b[3];
    }
    [[nodiscard]] bool is_realm(I64 v) const { return rule.realm.count(g.region[sz(v)]) != 0U; }
    [[nodiscard]] bool home(I64 v) const { return idx_of(v) >= 0 || is_realm(v); }
    [[nodiscard]] bool is_ground(I64 v) const { return rule.ground != nullptr && (*rule.ground)[sz(v)] != 0; }
    // L-N9 2: land, the box, and at tiers 1 to 3 P, the realm land or a ground cell
    [[nodiscard]] bool allowed(I64 v) const {
        if (!g.land(v) || !in_box(v)) return false;
        if (rule.tier >= 4) return true;
        return home(v) || is_ground(v);
    }
    [[nodiscard]] bool foreign(I64 v) const { return rule.tier <= 3 && !home(v); }
    // L-N7 3, L-N9 4 (tiers 1, 2)
    [[nodiscard]] bool in_order(I64 u, I64 v) const {
        if (foreign(u) || foreign(v)) return true;
        if (is_realm(u) || is_realm(v)) return true;
        const I64 dk = idx_of(v) - idx_of(u);
        return dk == 0 || dk == 1;
    }
    [[nodiscard]] bool walkable(I64 v) const { return g.walk[sz(v)] > 0 || (shared_walk == 1 && shared[sz(v)] != 0); }   // J2
    [[nodiscard]] bool sound(I64 u, I64 v) const { return rule.special(v) || (walkable(v) && g.grade_raw(u, v) <= gmax); }
    // the search's weight of u -> v at the rule's tier (L-N6 rule 3's w)
    [[nodiscard]] I64 weight(I64 u, I64 v) const {
        if (rule.tier == 1) return g.land_cost(u, v, shared[sz(v)] != 0, false);
        I64 c = g.land_cost(u, v, shared[sz(v)] != 0, !sound(u, v));
        if (rule.tier == 4 && !home(v)) c *= steepf;
        return c;
    }
    // an ordinary step without the corner rule: the region order (tiers 1, 2) and L-N1 at tier 1; -1 when refused
    [[nodiscard]] I64 entry(I64 u, I64 v) const {
        if (rule.tier <= 2 && !in_order(u, v)) return -1;
        if (rule.tier == 1 && !(rule.special(v) || g.grade_raw(u, v) <= gmax)) return -1;
        return weight(u, v);
    }
};

// 6.3 with L-N1 (tier 1 reads no walk_area), tier 4, L-N7, L-N9, and L-N8's bridges when rule.bridge > 0.
inline Trace trace_land(const Grid& g, const LandRule& rule, I64 src, I64 dst, const std::vector<U8>& shared) {
    const RuleFns f(g, rule, shared);
    const I64 N = g.N, B = rule.bridge;
    const auto allowed = [&](I64 v) { return f.allowed(v); };
    const auto step = [&](I64 u, I64 v) -> I64 {
        if (!g.land_corner_ok(u, v)) return -1;
        return f.entry(u, v);
    };
    const auto bridges = [&](I64 u, const auto& offer) {
        if (B <= 0) return;
        const auto& body = g.bodies();
        const I64 x = u % N, y = u / N;
        for (const auto& [dx, dy] : D8) {
            const I64 L = dx != 0 && dy != 0 ? 7 : 5;
            I64 prev = u, acc = 0;
            for (I64 j = 1; j <= B + 1; ++j) {
                const I64 cx = x + j * dx, cy = y + j * dy;
                if (cx < 0 || cx >= N || cy < 0 || cy >= N) break;
                const I64 c = cy * N + cx;
                if (g.water[sz(c)] >= LAKE) {
                    if (j > B || !f.in_box(c)) break;
                    I64 w = L * 1000 + g.t.at("bridge_cost");
                    if (shared[sz(c)] != 0) w = w * g.t.at("shared_permille") / 1000;
                    if (rule.tier == 4 && !f.home(c)) w *= f.steepf;
                    acc += w;
                    prev = c;
                    continue;
                }
                if (j >= 2 && f.allowed(c) && body[sz(c)] != body[sz(u)]) {
                    if (rule.tier <= 2 && !f.in_order(u, c)) break;
                    if (rule.tier == 1 && !(rule.special(c) || g.grade_raw(prev, c) <= f.gmax)) break;
                    offer(c, acc + f.weight(prev, c));
                }
                break;
            }
        }
    };
    const auto r = search(g, src, dst, allowed, step, g.t.at("max_settled"), bridges);
    if (!r) return {};
    return {rule.tier, r->first, r->second, rule};
}

// --- smoothing: L-N6 rules 0, 2, 3 and look round two's rules 1, 4 to 8 (the reference's smooth) ----------------------

inline I64 octile5(I64 dx, I64 dy) {
    dx = std::abs(dx);
    dy = std::abs(dy);
    return 5 * std::max(dx, dy) + 2 * std::min(dx, dy);
}
inline I64 cheb_of(I64 N, I64 a, I64 b) { return std::max(std::abs(a % N - b % N), std::abs(a / N - b / N)); }
inline std::vector<I64> line_cells(I64 N, I64 a, I64 b) {
    const I64 ax = a % N, ay = a / N, dx = b % N - ax, dy = b / N - ay, D = std::max(std::abs(dx), std::abs(dy));
    if (D == 0) return {a};
    std::vector<I64> out;
    for (I64 k = 0; k <= D; ++k) out.push_back((ay + fdiv(2 * k * dy + D, 2 * D)) * N + ax + fdiv(2 * k * dx + D, 2 * D));
    return out;
}
inline I64 isqrt_floor(I64 n) {
    I64 r = static_cast<I64>(std::sqrt(static_cast<double>(n)));
    while (r * r > n) --r;
    while ((r + 1) * (r + 1) <= n) ++r;
    return r;
}
// Look round two, the near field: near(v) = min(near(v), cheb(v, c)) for every cell c of a road row and cheb <= R.
inline void update_near(std::vector<U8>& near, const std::vector<I32>& cells, I64 R, I64 N) {
    for (const I32 c : cells) {
        const I64 cx = c % N, cy = c / N;
        for (I64 y = std::max<I64>(0, cy - R); y <= std::min(N - 1, cy + R); ++y) {
            for (I64 x = std::max<I64>(0, cx - R); x <= std::min(N - 1, cx + R); ++x) {
                const I64 dd = std::max(std::abs(x - cx), std::abs(y - cy));
                U8& n = near[sz(y * N + x)];
                if (dd < n) n = static_cast<U8>(dd);
            }
        }
    }
}

inline constexpr I64 CLAMP = 99;   // rule 4's clamped mode

// `near` is the near field of the roads (null for a trail); `trail` scales the offsets by smooth_trail_permille.
inline std::vector<I32> smooth(const Grid& g, const LandRule& rule, const std::vector<I32>& c, const std::vector<U8>& shared,
                               std::uint64_t key, const std::vector<U8>* near = nullptr, bool trail = false) {
    const Tuning& t = g.t;
    const I64 Ns = t.at("smooth_cells");
    const I64 m = static_cast<I64>(c.size());
    if (Ns == 0 || m < 3) return c;
    const I64 N = g.N, tier = rule.tier, gmax = t.at("grade_max_permille"), Pp = t.at("smooth_pull_cells"),
              pull = t.at("smooth_pull_permille"), A = t.at("smooth_offset_permille"), X = t.at("smooth_cost_permille");
    const I64 R = (near != nullptr && !trail) ? t.at("near_cells") : 0;
    const RuleFns f(g, rule, shared);
    std::map<I64, I64> orig;
    for (I64 i = 0; i < m; ++i) orig[c[sz(i)]] = i;
    const auto orig_of = [&](I64 v) {
        const auto it = orig.find(v);
        return it == orig.end() ? I64{-1} : it->second;
    };
    std::set<I64> occ(c.begin(), c.end());
    std::vector<I32> out = {c[0]};
    std::map<I64, I64> W;   // the span's prefix sums of rule 3
    const auto sh = [&](I64 v) { return shared[sz(v)] != 0; };
    const auto C = [&](I64 i) -> I64 { return c[sz(i)]; };
    const auto cell_ok = [&](I64 v) { return f.allowed(v) && (!f.foreign(v) || orig.count(v) != 0U); };   // L-N9 6
    // rule 1 (look round two)
    std::vector<bool> fixed(sz(m));
    for (I64 i = 0; i < m; ++i) {
        if (i == 0 || i == m - 1 || sh(C(i))) fixed[sz(i)] = true;
        if (g.water[sz(C(i))] >= LAKE) {
            fixed[sz(i)] = true;
            if (i > 0) fixed[sz(i - 1)] = true;
            if (i + 1 < m) fixed[sz(i + 1)] = true;
        }
    }
    const auto wet = [&](I64 v) { return g.water[sz(v)] == RIVER; };
    const auto wet_b = [&](I64 v) { return g.water[sz(v)] == RIVER && g.river[sz(v)] >= BRIDGE_CLASS; };
    // rule 6 (look round two)
    const auto valid = [&](const std::vector<I64>& q, I64 i, I64 j) {
        const std::size_t L = q.size() - 1;
        for (std::size_t p = 1; p <= L; ++p) {
            const I64 v = q[p];
            if (!cell_ok(v)) return false;
            if (p < L) {
                const I64 o = orig_of(v);
                if (occ.count(v) != 0U && !(i < o && o < j)) return false;
                if (o == -1 && (g.water[sz(v)] >= LAKE || g.beach(v) || sh(v) || (R > 0 && (*near)[sz(v)] <= R))) return false;
            }
            const I64 u = q[p - 1];
            if (!g.land_corner_ok(u, v)) return false;
            if (tier <= 2 && !f.in_order(u, v)) return false;
            const I64 ou = orig_of(u);
            if (ou >= 0 && orig_of(v) == ou + 1) continue;
            if (!(rule.special(v) || g.grade_raw(u, v) <= gmax)) return false;
        }
        I64 w1 = 0, w1b = 0, t1 = 0, t1b = 0;
        for (std::size_t p = 1; p <= L; ++p) {
            w1 += wet(q[p]) ? 1 : 0;
            w1b += wet_b(q[p]) ? 1 : 0;
        }
        for (I64 p = i + 1; p <= j; ++p) {
            t1 += wet(C(p)) ? 1 : 0;
            t1b += wet_b(C(p)) ? 1 : 0;
        }
        if (w1 > t1 || w1b > t1b) return false;
        I64 cost = 0;
        for (std::size_t p = 1; p <= L; ++p) cost += f.weight(q[p - 1], q[p]);
        return cost * 1000 <= (W.at(j) - W.at(i)) * (1000 + X);
    };
    // rule 3
    const auto keys_of = [&](I64 a, I64 b) {
        W.clear();
        W[a] = 0;
        for (I64 k = a + 1; k <= b; ++k) W[k] = W[k - 1] + f.weight(C(k - 1), C(k));
        std::vector<I64> keys = {a};
        I64 i = a;
        while (i < b) {
            std::vector<I64> cands;
            if (b - i <= Pp) cands.push_back(b);
            for (I64 k = Pp / Ns; k >= 1; --k) {
                if (i + k * Ns < b) cands.push_back(i + k * Ns);
            }
            I64 nxt = -1;
            for (const I64 j : cands) {
                const auto q = line_cells(N, C(i), C(j));
                if (!valid(q, i, j)) continue;
                I64 cost = 0;
                for (std::size_t p = 1; p < q.size(); ++p) cost += f.weight(q[p - 1], q[p]);
                if (cost * 1000 <= (W[j] - W[i]) * (1000 + pull)) {
                    nxt = j;
                    break;
                }
            }
            if (nxt < 0) nxt = std::min(b, i + Ns);
            keys.push_back(nxt);
            i = nxt;
        }
        return keys;
    };
    // rule 4 (look round two, with L-N7 5 and L-N9 6)
    I64 amax0 = Ns * 256 * A / 1000;
    if (trail) amax0 = amax0 * t.at("smooth_trail_permille") / 1000;
    const I64 top = 256 * (N - 1);
    using Pt = std::pair<I64, I64>;
    const auto pick = [](std::uint64_t u, I64 n) { return static_cast<I64>(((u >> 32U) * static_cast<std::uint64_t>(n)) >> 32U); };
    const auto polygon = [&](const std::vector<I64>& keys, I64 mode, std::vector<Pt>& V, std::vector<std::size_t>& key_at) {
        V.clear();
        key_at.clear();
        I64 count = 0;
        bool negative = false;
        for (std::size_t k = 0; k + 1 < keys.size(); ++k) {
            const I64 K = C(keys[k]), K2 = C(keys[k + 1]);
            const I64 px = K % N, py = K / N, dx = K2 % N - px, dy = K2 / N - py;
            key_at.push_back(V.size());
            V.push_back({256 * px, 256 * py});
            const I64 oc = octile5(dx, dy);
            I64 parts = std::max<I64>(1, (oc + (5 * Ns) / 2) / (5 * Ns));
            if (parts == 1 && 2 * oc >= 5 * Ns) parts = 2;
            const I64 seg = std::min(oc / parts, 5 * Ns);
            const I64 amax = amax0 * seg / (5 * Ns), lo = amax / 2;
            const I64 ln = std::max<I64>(1, isqrt_floor(dx * dx + dy * dy));
            I64 from = K, last = f.idx_of(K);
            const I64 end = f.idx_of(K2);
            for (I64 r = 1; r < parts; ++r) {
                const I64 bx = 256 * px + fdiv(r * 256 * dx, parts), by = 256 * py + fdiv(r * 256 * dy, parts);
                const auto Xa = static_cast<std::uint64_t>(fdiv(bx + 128, 256)), Ya = static_cast<std::uint64_t>(fdiv(by + 128, 256));
                const I64 mag = lo + pick(worldgen::history::draw(key, 1, Xa, Ya, 0), amax - lo + 1);
                const std::uint64_t d1 = worldgen::history::draw(key, 1, Xa, Ya, 1);
                if (count == 0) {
                    negative = pick(d1, 2) == 1;
                } else if (pick(d1, 4) != 0) {
                    negative = !negative;
                }
                ++count;
                const I64 o = negative ? -mag : mag;
                const auto place = [&](I64 off) -> Pt {
                    return {std::clamp<I64>(bx + fdiv(-dy * off, ln), 0, top), std::clamp<I64>(by + fdiv(dx * off, ln), 0, top)};
                };
                if (mode != CLAMP) {
                    V.push_back(place(fdiv(o * mode, 2)));
                    continue;
                }
                for (const I64 off : {o, -o, fdiv(o, 2), fdiv(-o, 2), I64{0}}) {
                    const Pt pt = place(off);
                    const I64 cell = fdiv(pt.second + 128, 256) * N + fdiv(pt.first + 128, 256);
                    if (off == 0) {
                        from = cell;
                        V.push_back(pt);
                        break;
                    }
                    std::vector<I64> xs;
                    if (from == cell) {
                        xs = {cell};
                    } else {
                        const auto ln2 = line_cells(N, from, cell);
                        xs.assign(ln2.begin() + 1, ln2.end());
                    }
                    I64 cur = last;
                    bool good = true;
                    for (const I64 x : xs) {
                        if (!cell_ok(x) || f.foreign(x)) {
                            good = false;
                            break;
                        }
                        if (!(orig.count(x) != 0U || (g.water[sz(x)] == 0 && !g.beach(x) && !sh(x)))) {
                            good = false;
                            break;
                        }
                        if (tier <= 2) {
                            if (f.is_realm(x)) continue;
                            const I64 ix = f.idx_of(x);
                            if (ix < cur || (end >= 0 && ix > end)) {
                                good = false;
                                break;
                            }
                            cur = ix;
                        }
                    }
                    if (good) {
                        last = cur;
                        from = cell;
                        V.push_back(pt);
                        break;
                    }
                }
            }
        }
        const I64 K = C(keys.back());
        key_at.push_back(V.size());
        V.push_back({256 * (K % N), 256 * (K / N)});
    };
    // rule 5 (amended: end tangents B and A)
    const auto curve = [&](const std::vector<Pt>& V, std::size_t j0, std::size_t j1, const std::optional<Pt>& Bp,
                           const std::optional<Pt>& Ap) {
        const std::size_t last = V.size() - 1;
        const auto chord = [&](std::size_t j) { return std::max<I64>(1, octile5(V[j + 1].first - V[j].first, V[j + 1].second - V[j].second)); };
        std::vector<I64> lst;
        const auto push_one = [&](I64 cc) {
            if (!lst.empty() && lst.back() == cc) return;
            const auto it = std::find(lst.begin(), lst.end(), cc);
            if (it != lst.end()) {
                lst.erase(std::next(it), lst.end());
                return;
            }
            while (lst.size() >= 2U && cheb_of(N, lst[lst.size() - 2], cc) <= 1) lst.pop_back();
            lst.push_back(cc);
        };
        const auto push = [&](I64 cc) {
            if (!lst.empty() && cheb_of(N, lst.back(), cc) > 1) {
                const auto ln = line_cells(N, lst.back(), cc);
                for (std::size_t k = 1; k + 1 < ln.size(); ++k) push_one(ln[k]);
            }
            push_one(cc);
        };
        for (std::size_t j = j0; j < j1; ++j) {
            const Pt Vj = V[j], Vk = V[j + 1];
            const I64 ch = chord(j);
            const std::optional<Pt> pv = j > 0 ? std::optional<Pt>(V[j - 1]) : Bp;
            const std::optional<Pt> nx = j + 1 != last ? std::optional<Pt>(V[j + 2]) : Ap;
            Pt m0, m1;
            if (!pv) {
                m0 = {Vk.first - Vj.first, Vk.second - Vj.second};
            } else {
                const I64 dp = std::max<I64>(1, octile5(Vj.first - pv->first, Vj.second - pv->second));
                m0 = {fdiv((Vk.first - pv->first) * ch, dp + ch), fdiv((Vk.second - pv->second) * ch, dp + ch)};
            }
            if (!nx) {
                m1 = {Vk.first - Vj.first, Vk.second - Vj.second};
            } else {
                const I64 dn = std::max<I64>(1, octile5(nx->first - Vk.first, nx->second - Vk.second));
                m1 = {fdiv((nx->first - Vj.first) * ch, ch + dn), fdiv((nx->second - Vj.second) * ch, ch + dn)};
            }
            const I64 S = 4 * (std::max(std::abs(Vk.first - Vj.first), std::abs(Vk.second - Vj.second)) / 256 + 1), S3 = S * S * S;
            for (I64 sv = j == j0 ? 0 : 1; sv <= S; ++sv) {
                const I64 s2 = sv * sv, s3 = s2 * sv;
                const I64 h00 = 2 * s3 - 3 * s2 * S + S3, h10 = s3 - 2 * s2 * S + sv * S * S, h01 = -2 * s3 + 3 * s2 * S, h11 = s3 - s2 * S;
                const I64 xx = std::clamp<I64>(fdiv(h00 * Vj.first + h10 * m0.first + h01 * Vk.first + h11 * m1.first + 128 * S3, 256 * S3), 0, N - 1);
                const I64 yy = std::clamp<I64>(fdiv(h00 * Vj.second + h10 * m0.second + h01 * Vk.second + h11 * m1.second + 128 * S3, 256 * S3), 0, N - 1);
                push(yy * N + xx);
            }
        }
        return lst;
    };
    const auto pt_of = [&](I64 cell) { return Pt{256 * (cell % N), 256 * (cell / N)}; };
    const auto accept = [&](const std::vector<I64>& q, I64 i, I64 j) {
        for (I64 p = i + 1; p < j; ++p) occ.erase(C(p));
        occ.insert(q.begin(), q.end());
        for (std::size_t p = 1; p < q.size(); ++p) out.push_back(static_cast<I32>(q[p]));
    };
    // rule 7 (look round two, J3)
    const I64 T = std::max<I64>(1, Ns / 2), F = std::max<I64>(2, Ns / 4);
    const std::array<I64, 5> MODES = {2, -2, 1, -1, CLAMP};
    std::function<void(const std::vector<I64>&, I64)> chunks = [&](const std::vector<I64>& keys, I64 level) {
        std::optional<Pt> Bp, Ap;
        const I64 osz = static_cast<I64>(out.size());
        if (osz >= 2) Bp = pt_of(out[sz(osz > T + 1 ? osz - 1 - T : 0)]);
        if (keys.back() < m - 1) Ap = pt_of(C(std::min(m - 1, keys.back() + T)));
        std::map<I64, std::pair<std::vector<Pt>, std::vector<std::size_t>>> polys;
        const auto attempt = [&](std::size_t k, I64 i, I64 j, bool chord_too, const std::vector<I64>& modes) -> std::optional<std::vector<I64>> {
            for (int tg = 0; tg < (chord_too ? 2 : 1); ++tg) {
                for (const I64 mode : modes) {
                    if (polys.count(mode) == 0U) polygon(keys, mode, polys[mode].first, polys[mode].second);
                    const auto& [V, key_at] = polys.at(mode);
                    auto q = tg == 0 ? curve(V, key_at[k], key_at[k + 1], Bp, Ap) : curve(V, key_at[k], key_at[k + 1], std::nullopt, std::nullopt);
                    if (!q.empty() && q.front() == C(i) && q.back() == C(j) && valid(q, i, j)) return q;
                }
            }
            return std::nullopt;
        };
        for (std::size_t k = 0; k + 1 < keys.size(); ++k) {
            const I64 i = keys[k], j = keys[k + 1];
            const bool outer = k == 0 || k + 2 == keys.size();
            if (level < 2) {
                if (auto q = attempt(k, i, j, outer, std::vector<I64>(MODES.begin(), MODES.end()))) {
                    accept(*q, i, j);
                    continue;
                }
            }
            if (level == 0 && j - i > Ns) {
                std::vector<I64> sub;
                for (I64 x = i; x < j; x += Ns) sub.push_back(x);
                sub.push_back(j);
                chunks(sub, 1);
                continue;
            }
            if (j - i <= Ns) {
                if (auto q = attempt(k, i, j, true, {0})) {
                    accept(*q, i, j);
                    continue;
                }
            }
            if (level < 2 && j - i > F) {
                std::vector<I64> sub;
                for (I64 x = i; x < j; x += F) sub.push_back(x);
                sub.push_back(j);
                chunks(sub, 2);
                continue;
            }
            for (I64 p = i + 1; p <= j; ++p) out.push_back(static_cast<I32>(C(p)));
        }
    };
    // rule 2
    I64 a = 0;
    for (I64 b = 1; b < m; ++b) {
        if (!fixed[sz(b)]) continue;
        if (b - a >= 2) {
            chunks(keys_of(a, b), 0);
        } else {
            out.push_back(static_cast<I32>(C(b)));
        }
        a = b;
    }
    // rule 8: loops
    const auto loop_step_ok = [&](I64 u, I64 v) {
        if (g.water[sz(u)] != 0 || g.water[sz(v)] != 0) return false;
        if (!g.land_corner_ok(u, v)) return false;
        if (tier <= 2 && !f.in_order(u, v)) return false;
        return rule.special(v) || g.grade_raw(u, v) <= gmax;
    };
    std::vector<I32> res;
    std::map<I64, I64> pos;
    for (const I32 v : out) {
        I64 best = -1;
        const I64 vx = v % N, vy = v / N;
        for (const auto& [dx, dy] : D8) {
            const I64 nx = vx + dx, ny = vy + dy;
            if (nx < 0 || nx >= N || ny < 0 || ny >= N) continue;
            const auto it = pos.find(ny * N + nx);
            if (it == pos.end()) continue;
            const I64 q = it->second;
            if (q + 4 <= static_cast<I64>(res.size()) && loop_step_ok(res[sz(q)], v) && (best < 0 || q < best)) best = q;
        }
        if (best >= 0) {
            for (std::size_t p = sz(best + 1); p < res.size(); ++p) pos.erase(res[p]);
            res.resize(sz(best + 1));
        }
        pos[v] = static_cast<I64>(res.size());
        res.push_back(v);
    }
    return res;
}

inline Trace trace_sea(const Grid& g, I64 src, I64 dst, const std::vector<U8>& shared) {
    if (src == dst) return {1, {static_cast<I32>(src)}, 0, {}};
    const auto allowed = [&](I64 v) { return g.water[sz(v)] == OCEAN || v == dst; };
    const auto step = [&](I64 u, I64 v) -> I64 {
        if (u == src) {
            if (g.water[sz(v)] != OCEAN) return -1;
        } else if (v != dst && !g.sea_corner_ok(u, v)) {
            return -1;
        }
        return g.sea_cost(u, v, shared[sz(v)] != 0);
    };
    const auto r = search(g, src, dst, allowed, step, g.t.at("max_settled"));
    if (!r) return {};
    return {1, r->first, r->second, {}};
}

inline std::vector<I64> disc(const Grid& g, I64 centre, I64 radius, const std::function<bool(I64)>& pred) {
    const I64 N = g.N, cx = centre % N, cy = centre / N;
    std::vector<I64> out;
    for (I64 y = std::max<I64>(0, cy - radius); y < std::min(N, cy + radius + 1); ++y) {
        for (I64 x = std::max<I64>(0, cx - radius); x < std::min(N, cx + radius + 1); ++x) {
            if (pred(y * N + x)) out.push_back(y * N + x);
        }
    }
    return out;
}
inline std::set<I64> end_cells(const Grid& g, const std::vector<I64>& towns) {
    std::set<I64> out;
    for (const I64 c : towns) {
        for (const I64 i : disc(g, c, g.t.at("end_radius"), [&](I64 j) { return g.land(j); })) out.insert(i);
    }
    return out;
}

// --- Inputs ----------------------------------------------------------------------------------------------------------

struct Border {
    I64 walk_pairs = 0, pass_id = 0, low_x = 0, low_y = 0;
};
struct Settlement {
    I64 x = 0, y = 0, region = 0, founded = 0;
    std::optional<I64> ruined;
    I64 ruin_event = 0;
};
struct Site {
    I64 kind = 0, x = 0, y = 0, settlement = 0;
};
struct Event {
    I64 id = 0, kind = 0, year = 0, builder = 0, partner = 0, from = 0, to = 0, motive = 0;
    std::vector<I64> regions, sites;
};
struct Row {
    I64 id = 0, kind = 0, width = 0, from_settlement = 0, to_settlement = 0, from_site = 0, to_site = 0, builder = 0, partner = 0,
        built_year = 0, built_event = 0;
    std::optional<I64> ended_year;
    I64 ending_event = 0, trace = 0, cells = 0;
    Bytes points;
    friend bool operator==(const Row&, const Row&) = default;
};

struct Inputs {
    I64 N = 0, E = 0;
    std::uint64_t seed = 0;
    Grid grid;
    std::map<I64, std::array<I64, 4>> bounds;
    std::map<std::pair<I64, I64>, Border> borders;
    std::map<I64, std::vector<I64>> passes;
    std::map<I64, Settlement> settlements;
    std::map<I64, Site> sites;
    std::vector<Event> events;   // every 142 and 147, ascending id
    std::map<std::pair<std::string, I64>, std::pair<std::optional<I64>, I64>> relations;   // (kind, since_event)
    std::vector<std::string> stages;
    std::optional<std::vector<Row>> stored;   // the `road` table when the world has one
    std::map<std::string, std::string> meta;   // the meta keys routes.* of a world file
    I64 bridge_limit = 0;    // B_r of W7 (L-N5, L-N8): meta routes.bridge_cells of a world that ran `routes`
    I64 shared_ground = 0;   // W8 as amended (L-N9): meta routes.shared_ground of a world that ran `routes`
    I64 ferry_limit = 0;     // P6-06a 2.7 W1: meta routes.ferry_permille of a world that ran `routes` (absent 0)
    struct Control {
        I64 region = 0, from = 0;
        std::optional<I64> to;
        I64 civ = 0;
    };
    struct Rel {
        std::string kind;
        I64 a = 0, b = 0, since = 0;
        std::optional<I64> until;
    };
    std::vector<Control> control;   // region_control rows
    std::vector<Rel> rels;          // alliance and vassal rows of civilizations

    // L-N7 1: the realm land of a road row built by `builder` in `year` (vassal rows never count; empty when builder < 1)
    [[nodiscard]] std::set<I64> realm(I64 builder, I64 year) const {
        std::set<I64> out;
        if (builder < 1) return out;
        std::set<I64> C = {builder};
        for (const Rel& r : rels) {
            if (r.kind != "alliance" || r.since > year || (r.until && year >= *r.until)) continue;
            if (r.a == builder) C.insert(r.b);
            if (r.b == builder) C.insert(r.a);
        }
        for (const Control& c : control) {
            if (C.count(c.civ) != 0U && c.from <= year && (!c.to || year < *c.to)) out.insert(c.region);
        }
        return out;
    }

    [[nodiscard]] I64 cell(I64 s) const { return settlements.at(s).y * N + settlements.at(s).x; }
    [[nodiscard]] const Border* border(I64 a, I64 b) const {
        const auto it = borders.find({std::min(a, b), std::max(a, b)});
        return it == borders.end() ? nullptr : &it->second;
    }
    [[nodiscard]] const Event* event(I64 id) const {
        for (const Event& e : events) {
            if (e.id == id) return &e;
        }
        return nullptr;
    }
};

namespace detail {
inline std::vector<I64> layer_ints(const worldgen::db::WorldReader& r, const char* name) {
    auto l = r.read_layer(name);
    REQUIRE_MESSAGE(l.ok(), "layer " << name);
    std::vector<I64> out;
    std::visit([&](const auto& v) { out.assign(v.begin(), v.end()); }, l.value().grid.values);
    return out;
}
inline std::vector<std::vector<worldgen::db::ColumnValue>> rows(const worldgen::db::WorldReader& r, const char* table) {
    auto t = r.table_rows(table);
    REQUIRE_MESSAGE(t.ok(), "table " << table);
    return std::move(t.value());
}
inline I64 I(const std::vector<worldgen::db::ColumnValue>& row, std::size_t k) { return row[k].integer; }
inline std::optional<I64> On(const std::vector<worldgen::db::ColumnValue>& row, std::size_t k) {
    if (row[k].type == worldgen::db::ValueType::null) return std::nullopt;
    return row[k].integer;
}
inline Bytes B(const std::vector<worldgen::db::ColumnValue>& row, std::size_t k) { return Bytes(row[k].bytes.begin(), row[k].bytes.end()); }
inline bool has_table(const worldgen::db::WorldReader& r, const std::string& name) {
    auto ts = r.tables();
    REQUIRE(ts.ok());
    for (const auto& t : ts.value()) {
        if (t.name == name) return true;
    }
    return false;
}
}  // namespace detail

// The stored `road` table of a world (columns of 13.1 in order), or std::nullopt when the world has none.
inline std::optional<std::vector<Row>> read_road_table(const worldgen::db::WorldReader& r) {
    using detail::I;
    if (!detail::has_table(r, "road")) return std::nullopt;
    std::vector<Row> out;
    for (const auto& c : detail::rows(r, "road")) {
        REQUIRE(c.size() == 16U);
        Row x;
        x.id = I(c, 0);
        x.kind = I(c, 1);
        x.width = I(c, 2);
        x.from_settlement = I(c, 3);
        x.to_settlement = I(c, 4);
        x.from_site = I(c, 5);
        x.to_site = I(c, 6);
        x.builder = I(c, 7);
        x.partner = I(c, 8);
        x.built_year = I(c, 9);
        x.built_event = I(c, 10);
        x.ended_year = detail::On(c, 11);
        x.ending_event = I(c, 12);
        x.trace = I(c, 13);
        x.cells = I(c, 14);
        x.points = detail::B(c, 15);
        out.push_back(std::move(x));
    }
    return out;
}

// A world file's inputs (2), read through the reader only.
inline Inputs load_world(const std::string& path, const Tuning& t) {
    using detail::I;
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE_MESSAGE(opened.ok(), "cannot open " << path);
    const worldgen::db::WorldReader& r = opened.value();
    Inputs w;
    w.N = static_cast<I64>(r.map_size());
    w.seed = r.seed();
    w.E = std::stoll(r.meta("history_end_year").value_or("0"));
    w.stages = r.stages();
    Grid& g = w.grid;
    g.N = w.N;
    g.t = t;
    g.elev = detail::layer_ints(r, "elevation");
    g.water = detail::layer_ints(r, "water");
    g.river = detail::layer_ints(r, "river");
    g.walk = detail::layer_ints(r, "walk_area");
    g.region = detail::layer_ints(r, "region");
    g.init(w.seed);
    for (const auto& c : detail::rows(r, "region")) w.bounds[I(c, 0)] = {I(c, 3), I(c, 4), I(c, 5), I(c, 6)};
    for (const auto& c : detail::rows(r, "region_border")) {
        w.borders[{std::min(I(c, 0), I(c, 1)), std::max(I(c, 0), I(c, 1))}] = Border{I(c, 6), I(c, 9), I(c, 4), I(c, 5)};
    }
    for (const auto& c : detail::rows(r, "pass")) {
        const Bytes b = detail::B(c, 8);
        std::vector<I64> cells;
        for (std::size_t k = 0; k + 3 < b.size(); k += 4) {
            cells.push_back(static_cast<I64>(static_cast<std::uint32_t>(b[k]) | (static_cast<std::uint32_t>(b[k + 1]) << 8U) |
                                             (static_cast<std::uint32_t>(b[k + 2]) << 16U) | (static_cast<std::uint32_t>(b[k + 3]) << 24U)));
        }
        w.passes[I(c, 0)] = cells;
    }
    if (detail::has_table(r, "settlement")) {
        // id, name, x, y, region, founder_civ, founded_year, founding_event, owner_civ, kind, status, population,
        // ruined_year, ruin_event, ending
        for (const auto& c : detail::rows(r, "settlement")) {
            w.settlements[I(c, 0)] = Settlement{I(c, 2), I(c, 3), I(c, 4), I(c, 6), detail::On(c, 12), I(c, 13)};
        }
    }
    if (detail::has_table(r, "site")) {
        for (const auto& c : detail::rows(r, "site")) w.sites[I(c, 0)] = Site{I(c, 2), I(c, 4), I(c, 5), I(c, 6)};
    }
    if (detail::has_table(r, "event")) {
        std::map<std::pair<I64, I64>, std::string> role, vkey;
        for (const auto& c : detail::rows(r, "event_kind_role")) role[{I(c, 0), I(c, 1)}] = c[2].bytes;
        for (const auto& c : detail::rows(r, "event_kind_value")) vkey[{I(c, 0), I(c, 1)}] = c[2].bytes;
        std::map<I64, Event> evs;
        for (const auto& c : detail::rows(r, "event")) {
            if (I(c, 3) == EV_ROAD || I(c, 3) == EV_SEA) {
                Event e;
                e.id = I(c, 0);
                e.year = I(c, 1);
                e.kind = I(c, 3);
                evs[e.id] = e;
            }
        }
        for (const auto& c : detail::rows(r, "event_participant")) {   // event, seq, role, entity_type, entity_id
            const auto it = evs.find(I(c, 0));
            if (it == evs.end()) continue;
            Event& e = it->second;
            const std::string& name = role.at({e.kind, I(c, 2)});
            const I64 ent = I(c, 4);
            if (name == "region") {
                e.regions.push_back(ent);
            } else if (name == "site") {
                e.sites.push_back(ent);
            } else if (name == "builder") {
                e.builder = ent;
            } else if (name == "partner") {
                e.partner = ent;
            } else if (name == "from") {
                e.from = ent;
            } else if (name == "to") {
                e.to = ent;
            }
        }
        for (const auto& c : detail::rows(r, "event_value")) {
            const auto it = evs.find(I(c, 0));
            if (it == evs.end()) continue;
            if (vkey[{it->second.kind, I(c, 1)}] == "motive") it->second.motive = I(c, 2);
        }
        for (auto& [id, e] : evs) w.events.push_back(e);
        // a_type, a_id, b_type, b_id, kind, since, until, since_event, until_event
        for (const auto& c : detail::rows(r, "relation")) {
            if (c[4].bytes == "road" || c[4].bytes == "sea_route") w.relations[{c[4].bytes, I(c, 7)}] = {detail::On(c, 6), I(c, 8)};
        }
    }
    if (detail::has_table(r, "relation")) {
        for (const auto& c : detail::rows(r, "relation")) {
            if (c[4].bytes == "alliance" || c[4].bytes == "vassal") w.rels.push_back({c[4].bytes, I(c, 1), I(c, 3), I(c, 5), detail::On(c, 6)});
        }
    }
    if (detail::has_table(r, "region_control")) {   // region, from_year, to_year, civ, event
        for (const auto& c : detail::rows(r, "region_control")) w.control.push_back({I(c, 0), I(c, 1), detail::On(c, 2), I(c, 3)});
    }
    w.stored = read_road_table(r);
    for (const char* k : {"routes.trails_untraced", "routes.bridge_cells", "routes.shared_ground", "routes.lake_bridge_cells", "routes.ferry_permille"}) {
        if (const auto v = r.meta(k)) w.meta[k] = *v;
    }
    // L-N5, L-N8, L-N9: a world that ran `routes` gives the reader's limits in meta (absent = 0); a world that did not
    // (an input of the port's replay) takes the tuning's, the values the stage writes
    if (std::find(w.stages.begin(), w.stages.end(), "routes") != w.stages.end()) {
        w.bridge_limit = w.meta.count("routes.bridge_cells") != 0U ? std::stoll(w.meta.at("routes.bridge_cells")) : 0;
        w.shared_ground = w.meta.count("routes.shared_ground") != 0U ? std::stoll(w.meta.at("routes.shared_ground")) : 0;
        w.ferry_limit = w.meta.count("routes.ferry_permille") != 0U ? std::stoll(w.meta.at("routes.ferry_permille")) : 0;
    } else {
        w.bridge_limit = t.at("bridge_cells");
        w.shared_ground = t.at("shared_ground");
        w.ferry_limit = ferry_of(t);
    }
    return w;
}

// --- 6 to 10: the network --------------------------------------------------------------------------------------------

inline std::set<I64> works_cells(const Inputs& w, const std::vector<I64>& P) {
    const Grid& g = w.grid;
    std::set<I64> out;
    for (std::size_t k = 0; k + 1 < P.size(); ++k) {
        const I64 a = P[k], b = P[k + 1];
        const Border* row = w.border(a, b);
        if (row == nullptr || row->walk_pairs > 0) continue;   // reading T-5
        if (row->pass_id > 0) {
            const auto it = w.passes.find(row->pass_id);
            if (it == w.passes.end()) continue;
            for (const I64 c : it->second) {
                if (c >= 0 && c < w.N * w.N && (g.region[sz(c)] == a || g.region[sz(c)] == b)) out.insert(c);
            }
        } else {
            for (const I64 c : disc(g, row->low_y * w.N + row->low_x, g.t.at("cut_radius"),
                                    [&](I64 i) { return g.land(i) && (g.region[sz(i)] == a || g.region[sz(i)] == b); })) {
                out.insert(c);
            }
        }
    }
    return out;
}
inline std::array<I64, 4> tier3_box(const Inputs& w, const std::vector<I64>& P) {
    const I64 m = w.grid.t.at("tier3_margin");
    std::array<I64, 4> b = {INF, INF, -1, -1};
    for (const I64 r : P) {
        const auto it = w.bounds.find(r);
        if (it == w.bounds.end()) continue;
        b[0] = std::min(b[0], it->second[0]);
        b[1] = std::min(b[1], it->second[1]);
        b[2] = std::max(b[2], it->second[2]);
        b[3] = std::max(b[3], it->second[3]);
    }
    return {std::max<I64>(0, b[0] - m), std::max<I64>(0, b[1] - m), std::min(w.N - 1, b[2] + m), std::min(w.N - 1, b[3] + m)};
}
// 6.3 with the land bodies, tier 4 and L-N5 (impl notes): tier 0 with no search when an end lies on no land body, or
// the ends lie on two bodies and bridge_cells is 0; bridges only between two bodies; L-N7 realm land, L-N9 ground.
inline Trace trace_road(const Inputs& w, const Event& ev, const std::vector<U8>& shared) {
    const I64 src = w.cell(ev.from), dst = w.cell(ev.to);
    const auto& body = w.grid.bodies();
    const I32 ba = body[sz(src)], bb = body[sz(dst)];
    if (ba == 0 || bb == 0) return {};
    const I64 B = ba == bb ? 0 : w.grid.t.at("bridge_cells");
    if (ba != bb && B == 0) return {};
    const std::set<I64> works = works_cells(w, ev.regions);
    const std::set<I64> ends = end_cells(w.grid, {src, dst});
    const std::set<I64> realm = w.realm(ev.builder, ev.year);
    for (I64 tier = 1; tier <= 4; ++tier) {
        LandRule rule{tier, ev.regions, works, ends, std::nullopt, B, realm, w.grid.t.at("shared_ground") == 1 ? &shared : nullptr};
        if (tier == 3) rule.box = tier3_box(w, ev.regions);
        Trace r = trace_land(w.grid, rule, src, dst, shared);
        if (r.tier != 0) return r;
    }
    return {};
}

struct Candidate {
    I64 o = 0, s = 0, t = 0;
    friend auto operator<=>(const Candidate&, const Candidate&) = default;
};
inline std::vector<Candidate> trail_candidates(const Inputs& w, const std::set<std::pair<I64, I64>>& road_pairs) {
    const Tuning& t = w.grid.t;
    std::vector<Candidate> out;
    const I64 lim = 5 * t.at("trail_max_cells");
    for (auto a = w.settlements.begin(); a != w.settlements.end(); ++a) {
        const Settlement& S = a->second;
        const I64 us = S.ruined.value_or(w.E + 1);
        for (auto b = std::next(a); b != w.settlements.end(); ++b) {
            const Settlement& T = b->second;
            const I64 ut = T.ruined.value_or(w.E + 1);
            if (!(std::max(S.founded, T.founded) < std::min(us, ut))) continue;
            if (S.region != T.region) {
                const Border* row = w.border(S.region, T.region);
                if (row == nullptr || row->walk_pairs <= 0) continue;
            }
            const I64 dx = std::abs(S.x - T.x), dy = std::abs(S.y - T.y);
            const I64 o = 5 * std::max(dx, dy) + 2 * std::min(dx, dy);
            if (o > lim) continue;
            if (road_pairs.count({a->first, b->first}) != 0U) continue;
            out.push_back({o, a->first, b->first});
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}
inline Trace trace_trail(const Inputs& w, I64 s, I64 t, const std::vector<U8>& shared, const std::vector<U8>* road_flag = nullptr) {
    const Settlement& S = w.settlements.at(s);
    const Settlement& T = w.settlements.at(t);
    LandRule rule;
    rule.tier = 1;
    rule.P = S.region == T.region ? std::vector<I64>{S.region} : std::vector<I64>{S.region, T.region};
    const I64 src = w.cell(s), dst = w.cell(t), m = w.grid.t.at("trail_margin");
    rule.ends = end_cells(w.grid, {src, dst});
    rule.box = std::array<I64, 4>{std::max<I64>(0, std::min(S.x, T.x) - m), std::max<I64>(0, std::min(S.y, T.y) - m),
                                  std::min(w.N - 1, std::max(S.x, T.x) + m), std::min(w.N - 1, std::max(S.y, T.y) + m)};
    if (w.grid.t.at("shared_ground") == 1) rule.ground = road_flag;   // L-N9 1: road rows only
    return trace_land(w.grid, rule, src, dst, shared);
}
struct Years {
    I64 built = 0;
    std::optional<I64> ended;
    I64 ending = 0;
    friend bool operator==(const Years&, const Years&) = default;
};
inline Years trail_years(const Inputs& w, I64 s, I64 t) {
    const Settlement& S = w.settlements.at(s);
    const Settlement& T = w.settlements.at(t);
    Years y;
    y.built = std::max(S.founded, T.founded);
    if (!S.ruined && !T.ruined) return y;
    const I64 ended = std::min(S.ruined.value_or(INF), T.ruined.value_or(INF));
    y.ended = ended;
    const I64 who = S.ruined == ended ? s : t;   // s < t: the smaller id when both fell that year
    y.ending = w.settlements.at(who).ruin_event;
    return y;
}

struct Network {
    std::vector<Row> rows;
    I64 untraced = 0;
};
// 9 with L-N6: every road and trail chain smoothed before it is stored and marked; tier 4 stored as trace 3.
inline Network network(const Inputs& w, bool smoothing = true) {
    const std::size_t nn = sz(w.N * w.N);
    const std::uint64_t key = wander_key(w.seed);
    std::vector<U8> road_flag(nn, 0), sea_flag(nn, 0), shared_trail(nn, 0), near(nn, 255);
    const I64 R = w.grid.t.at("near_cells");
    Network out;
    std::set<std::pair<I64, I64>> road_pairs;
    for (const Event& ev : w.events) {
        Row r;
        r.id = static_cast<I64>(out.rows.size()) + 1;
        r.from_settlement = ev.from;
        r.to_settlement = ev.to;
        r.builder = ev.builder;
        r.partner = ev.partner;
        r.built_year = ev.year;
        r.built_event = ev.id;
        Trace tr;
        if (ev.kind == EV_ROAD) {
            r.kind = ev.motive == 4 ? KIND_PASS_ROAD : KIND_ROAD;
            tr = trace_road(w, ev, road_flag);
            if (tr.tier != 0 && smoothing) tr.cells = smooth(w.grid, tr.rule, tr.cells, road_flag, key, &near);
            for (const I32 c : tr.cells) road_flag[sz(c)] = 1;
            if (R > 0) update_near(near, tr.cells, R, w.N);
            const auto it = w.relations.find({"road", ev.id});
            if (it != w.relations.end()) std::tie(r.ended_year, r.ending_event) = it->second;
            road_pairs.insert({std::min(ev.from, ev.to), std::max(ev.from, ev.to)});
        } else {
            r.kind = KIND_SEA;
            r.from_site = ev.sites.at(0);
            r.to_site = ev.sites.at(1);
            const Site& a = w.sites.at(r.from_site);
            const Site& b = w.sites.at(r.to_site);
            tr = trace_sea(w.grid, a.y * w.N + a.x, b.y * w.N + b.x, sea_flag);
            for (const I32 c : tr.cells) sea_flag[sz(c)] = 1;
            const auto it = w.relations.find({"sea_route", ev.id});
            if (it != w.relations.end()) std::tie(r.ended_year, r.ending_event) = it->second;
        }
        r.width = width_of(r.kind);
        r.trace = std::min<I64>(tr.tier, 3);
        r.cells = static_cast<I64>(tr.cells.size());
        r.points = encode_points(tr.cells, w.N);
        out.rows.push_back(r);
    }
    for (std::size_t i = 0; i < nn; ++i) shared_trail[i] = road_flag[i];
    const I64 tm = w.grid.t.at("trails_max");
    std::map<I64, I64> count;
    for (const Candidate& c : trail_candidates(w, road_pairs)) {
        if (count[c.s] >= tm || count[c.t] >= tm) continue;
        Trace tr = trace_trail(w, c.s, c.t, shared_trail, &road_flag);
        if (tr.tier == 0) {
            ++out.untraced;
            continue;
        }
        if (smoothing) tr.cells = smooth(w.grid, tr.rule, tr.cells, shared_trail, key, nullptr, true);
        ++count[c.s];
        ++count[c.t];
        for (const I32 x : tr.cells) shared_trail[sz(x)] = 1;
        const Years y = trail_years(w, c.s, c.t);
        Row r;
        r.id = static_cast<I64>(out.rows.size()) + 1;
        r.kind = KIND_TRAIL;
        r.width = 1;
        r.from_settlement = c.s;
        r.to_settlement = c.t;
        r.built_year = y.built;
        r.ended_year = y.ended;
        r.ending_event = y.ending;
        r.trace = 1;
        r.cells = static_cast<I64>(tr.cells.size());
        r.points = encode_points(tr.cells, w.N);
        out.rows.push_back(r);
    }
    return out;
}

inline std::string row_line(const Row& r) {
    return d(r.id) + " " + d(r.kind) + " " + d(r.width) + " " + d(r.from_settlement) + " " + d(r.to_settlement) + " " + d(r.from_site) +
           " " + d(r.to_site) + " " + d(r.builder) + " " + d(r.partner) + " " + d(r.built_year) + " " + d(r.built_event) + " " +
           (r.ended_year ? d(*r.ended_year) : std::string("NULL")) + " " + d(r.ending_event) + " " + d(r.trace) + " " + d(r.cells) + " " +
           hex(r.points);
}
// 25 (reading T-6): the sha256 of the rows' lines, each ended by LF.
inline std::string rows_hash(const std::vector<Row>& rows) {
    std::string s;
    for (const Row& r : rows) s += row_line(r) + "\n";
    return worldgen::sha256_hex(s);
}

inline bool in_force(const Row& r, I64 Y) { return r.built_year <= Y && (!r.ended_year || Y < *r.ended_year); }
inline bool old_road(const Row& r, I64 Y) { return (r.kind == 1 || r.kind == 2) && r.ended_year && *r.ended_year <= Y; }
inline std::vector<I32> cells_of(const Row& r, I64 N) { return decode_points(r.points, N).value_or(std::vector<I32>{}); }

// --- 15: the reader checks ---------------------------------------------------------------------------------------------

// W8 (L-N7 6, L-N9 7): the first cell's region is P_0 and the last's P_m; every land cell's region is in P or the
// realm land, or (earlier given: meta routes.shared_ground 1) the cell is in `earlier`; between consecutive land cells
// (water cells skipped) whose regions are both in P and neither realm land, idx rises by 0 or 1.
inline bool regions_follow(const Grid& g, const std::vector<I32>& cells, const std::vector<I64>& P, const std::set<I64>& realm = {},
                           const std::set<I64>* earlier = nullptr) {
    std::map<I64, I64> idx;
    for (std::size_t k = 0; k < P.size(); ++k) idx.emplace(P[k], static_cast<I64>(k));
    if (cells.empty() || P.empty() || g.region[sz(cells.front())] != P.front() || g.region[sz(cells.back())] != P.back()) return false;
    I64 prev = -1;
    for (const I32 c : cells) {
        if (g.water[sz(c)] >= LAKE) continue;
        const I64 r = g.region[sz(c)];
        const bool inP = idx.count(r) != 0U, inR = realm.count(r) != 0U;
        if (!inP && !inR && !(earlier != nullptr && earlier->count(c) != 0U)) return false;
        if (prev >= 0) {
            const I64 rp = g.region[sz(prev)];
            if (idx.count(rp) != 0U && inP && realm.count(rp) == 0U && !inR) {
                const I64 dk = idx.at(r) - idx.at(rp);
                if (dk != 0 && dk != 1) return false;
            }
        }
        prev = c;
    }
    return true;
}

// L-N8 5 (W7): the chain positions on a bridge (a maximal run of water cells of water 2 or 3, not at an end, at most B,
// land either side, one step direction from the cell before it to the cell after it).
inline std::set<std::size_t> water_bridges(const Grid& g, const std::vector<I32>& cs, I64 B) {
    const I64 N = g.N;
    std::set<std::size_t> out;
    const std::size_t n = cs.size();
    std::size_t i = 0;
    while (i < n) {
        if (g.water[sz(cs[i])] < LAKE) {
            ++i;
            continue;
        }
        const std::size_t i0 = i;
        while (i + 1 < n && g.water[sz(cs[i + 1])] >= LAKE) ++i;
        const std::size_t i1 = i;
        ++i;
        if (i0 < 1 || i1 + 1 >= n || static_cast<I64>(i1 - i0 + 1) > B) continue;
        if (g.water[sz(cs[i0 - 1])] > 1 || g.water[sz(cs[i1 + 1])] > 1) continue;
        std::set<std::pair<I64, I64>> steps;
        for (std::size_t k = i0; k <= i1 + 1; ++k) steps.insert({cs[k] % N - cs[k - 1] % N, cs[k] / N - cs[k - 1] / N});
        if (steps.size() == 1U) {
            for (std::size_t k = i0; k <= i1; ++k) out.insert(k);
        }
    }
    return out;
}

// The first error of W1 to W8 with its prefix, "" when none (reading T-7 for W6's coverage).
// P6-06a 2.7 W7 for a row of trace 4: one maximal run of water cells (water >= 2) with a land chain cell before and
// after it; the water corner rule inside the run, none on the steps into and out of it, the land corner rule between
// land cells. The first cell that breaks it, or -1. Reading F-T3: a chain with no water cell breaks at its last cell.
inline I64 ferry_chain_problem(const Grid& g, const std::vector<I32>& cs) {
    const I64 N = g.N;
    int state = 0;   // 0 before the run, 1 in it, 2 after it
    for (std::size_t p = 0; p < cs.size(); ++p) {
        const I64 c = cs[p];
        const bool wet = g.water[sz(c)] >= LAKE;
        if (wet) {
            if (state == 2 || p == 0 || p + 1 == cs.size()) return c;
            state = 1;
        } else if (state == 1) {
            state = 2;
        }
        if (p == 0) continue;
        const I64 u = cs[p - 1];
        if (wet && g.water[sz(u)] >= LAKE) {
            if (g.diag(u, c) && g.water[sz((u / N) * N + c % N)] <= 1 && g.water[sz((c / N) * N + u % N)] <= 1) return c;
        } else if (!wet && g.water[sz(u)] < LAKE) {
            if (!g.land_corner_ok(u, c)) return c;
        }
    }
    return state == 0 ? static_cast<I64>(cs.back()) : -1;
}
// 2.2: the crossing of a trace-4 row (its water run, chain positions [first, last]); nullopt for other rows.
inline std::optional<std::pair<std::size_t, std::size_t>> crossing_span(const Grid& g, const std::vector<I32>& cs) {
    std::size_t i = 0;
    while (i < cs.size() && g.water[sz(cs[i])] < LAKE) ++i;
    if (i == 0 || i >= cs.size()) return std::nullopt;
    std::size_t j = i;
    while (j + 1 < cs.size() && g.water[sz(cs[j + 1])] >= LAKE) ++j;
    return std::make_pair(i, j);
}
inline std::set<I32> crossing_cells(const Grid& g, const Row& r, I64 N) {
    std::set<I32> out;
    if ((r.kind != 1 && r.kind != 2) || r.trace != TRACE_FERRY) return out;
    const std::vector<I32> cs = cells_of(r, N);
    const auto sp = crossing_span(g, cs);
    if (sp) {
        for (std::size_t p = sp->first; p <= sp->second; ++p) out.insert(cs[p]);
    }
    return out;
}

inline std::string road_table_problem(const Inputs& w, const std::vector<Row>& rows) {
    const I64 N = w.N;
    const Grid& g = w.grid;
    std::size_t k_next = 0;
    bool seen_trail = false;
    std::set<I64> earlier;   // L-N9 W8: the cells of the rows of kind 1 and 2 read so far
    const auto P = [](const std::string& s) { return "road: " + s; };
    for (std::size_t pos = 0; pos < rows.size(); ++pos) {
        const Row& r = rows[pos];
        const std::string rid = d(r.id);
        // W1
        // P6-06a 2.7: trace 4 only on kinds 1 and 2 and only when routes.ferry_permille > 0
        const bool ferry = r.trace == TRACE_FERRY && (r.kind == 1 || r.kind == 2) && w.ferry_limit > 0;
        if (r.id != static_cast<I64>(pos) + 1 || r.kind < 1 || r.kind > 4 || r.width != width_of(r.kind) || r.trace < 0 || (r.trace > 3 && !ferry) ||
            (r.kind == 3 && r.trace != 1) || (r.kind == 4 && r.trace > 1)) {
            return P("row r" + rid + " has a bad code");
        }
        // W2
        const auto cells = decode_points(r.points, N);
        if (!cells || static_cast<I64>(cells->size()) != r.cells || (r.cells == 0) != (r.trace == 0) ||
            std::set<I32>(cells->begin(), cells->end()).size() != cells->size()) {
            return P("row r" + rid + " has bad points");
        }
        // W3, W4, W5
        const Event* e = w.event(r.built_event);
        if (r.kind == 1 || r.kind == 2) {
            const auto it = w.relations.find({"road", r.built_event});
            const std::pair<std::optional<I64>, I64> rel = it == w.relations.end() ? std::make_pair(std::optional<I64>{}, I64{0}) : it->second;
            if (e == nullptr || e->kind != EV_ROAD || e->year != r.built_year || e->from != r.from_settlement || e->to != r.to_settlement ||
                e->builder != r.builder || e->partner != r.partner || (r.kind == 2) != (e->motive == 4) || r.ended_year != rel.first ||
                r.ending_event != rel.second || r.from_site != 0 || r.to_site != 0) {
                return P("row r" + rid + " does not fit e" + d(r.built_event));
            }
        } else if (r.kind == 4) {
            const auto it = w.relations.find({"sea_route", r.built_event});
            const std::pair<std::optional<I64>, I64> rel = it == w.relations.end() ? std::make_pair(std::optional<I64>{}, I64{0}) : it->second;
            if (e == nullptr || e->kind != EV_SEA || e->year != r.built_year || e->from != r.from_settlement || e->to != r.to_settlement ||
                e->builder != r.builder || e->partner != r.partner || e->sites != std::vector<I64>{r.from_site, r.to_site} ||
                r.ended_year != rel.first || r.ending_event != rel.second) {
                return P("row r" + rid + " does not fit e" + d(r.built_event));
            }
        } else {
            bool ok = r.built_event == 0 && r.builder == 0 && r.partner == 0 && r.from_site == 0 && r.to_site == 0 &&
                      r.from_settlement < r.to_settlement && w.settlements.count(r.from_settlement) != 0U &&
                      w.settlements.count(r.to_settlement) != 0U;
            if (ok) ok = trail_years(w, r.from_settlement, r.to_settlement) == Years{r.built_year, r.ended_year, r.ending_event};
            if (!ok) return P("trail r" + rid + " does not fit its settlements");
        }
        // W6
        if (r.kind == 3) {
            // lead ruling R-1 (impl reading I-2): a 142 or 147 with no row is reported at the first trail row
            if (!seen_trail && k_next < w.events.size()) return P("rows out of order at r" + rid);
            seen_trail = true;
        } else {
            if (seen_trail || k_next >= w.events.size() || w.events[k_next].id != r.built_event) return P("rows out of order at r" + rid);
            ++k_next;
        }
        // W7
        if (!cells->empty()) {
            const std::vector<I32>& cs = *cells;
            I64 a = 0, z = 0;
            if (r.kind == 4) {
                const Site& sa = w.sites.at(r.from_site);
                const Site& sb = w.sites.at(r.to_site);
                a = sa.y * N + sa.x;
                z = sb.y * N + sb.x;
            } else {
                a = w.cell(r.from_settlement);
                z = w.cell(r.to_settlement);
            }
            const auto at = [&](I64 c) { return P("row r" + rid + " leaves its ground at cell " + d(c % N) + "," + d(c / N)); };
            if (cs.front() != a) return at(cs.front());
            if (r.trace == TRACE_FERRY) {   // P6-06a 2.7 W7
                I64 bad = ferry_chain_problem(g, cs);
                if (bad < 0 && cs.back() != z) bad = cs.back();
                if (bad >= 0) return at(bad);
            }
        }
        if (!cells->empty() && r.trace != TRACE_FERRY) {
            const std::vector<I32>& cs = *cells;
            I64 z = 0;
            if (r.kind == 4) {
                const Site& sb = w.sites.at(r.to_site);
                z = sb.y * N + sb.x;
            } else {
                z = w.cell(r.to_settlement);
            }
            const auto at = [&](I64 c) { return P("row r" + rid + " leaves its ground at cell " + d(c % N) + "," + d(c / N)); };
            const std::set<std::size_t> on_bridge = r.kind == 1 || r.kind == 2 ? water_bridges(g, cs, w.bridge_limit) : std::set<std::size_t>{};
            for (std::size_t p = 0; p < cs.size(); ++p) {
                const I64 c = cs[p];
                bool bad = r.kind != 4 ? !g.land(c) && on_bridge.count(p) == 0U : (p > 0 && p + 1 < cs.size() && g.water[sz(c)] != OCEAN);
                if (!bad && p > 0) {
                    const I64 u = cs[p - 1];
                    if (r.kind != 4) {
                        if (on_bridge.count(p) == 0U && on_bridge.count(p - 1) == 0U) bad = !g.land_corner_ok(u, c);
                    } else if (g.water[sz(u)] == OCEAN && g.water[sz(c)] == OCEAN) {
                        bad = !g.sea_corner_ok(u, c);
                    }
                }
                if (bad) return at(c);
            }
            if (cs.back() != z) return at(cs.back());
        }
        // W8
        const std::set<I64>* ear = w.shared_ground == 1 ? &earlier : nullptr;
        if ((r.kind == 1 || r.kind == 2) && (r.trace == 1 || r.trace == 2)) {
            if (!regions_follow(g, *cells, e->regions, w.realm(r.builder, r.built_year), ear)) return P("row r" + rid + " strays from its regions");
        } else if (r.kind == 3 && !cells->empty()) {
            const I64 ra = w.settlements.at(r.from_settlement).region, rb = w.settlements.at(r.to_settlement).region;
            if (!regions_follow(g, *cells, ra == rb ? std::vector<I64>{ra} : std::vector<I64>{ra, rb}, {}, ear)) {
                return P("row r" + rid + " strays from its regions");
            }
        }
        if (r.kind == 1 || r.kind == 2) earlier.insert(cells->begin(), cells->end());
    }
    if (k_next < w.events.size()) return P("rows out of order at r" + d(static_cast<I64>(rows.size()) + 1));
    return {};
}

// --- 16: [routes] ------------------------------------------------------------------------------------------------------

inline const std::vector<std::string>& routes_keys() {
    static const std::vector<std::string> v = {
        "roads", "roads_by_trace", "pass_roads", "trails", "trails_untraced", "sea_routes", "road_cells", "road_cells_shared_permille",
        "road_detour_p50_permille", "road_detour_p90_permille", "road_beach_permille", "fords", "bridges", "ferries", "ferry_cells", "trail_cells",
        "settlements_unjoined", "trails_per_settlement_p50", "open_at_end", "points_bytes"};
    return v;
}
inline I64 pq(std::vector<I64> xs, I64 q) {
    if (xs.empty()) return 0;
    std::sort(xs.begin(), xs.end());
    return xs[sz((static_cast<I64>(xs.size()) - 1) * q / 100)];
}
inline I64 o_of(I64 N, I64 a, I64 b) {
    const I64 dx = std::abs(a % N - b % N), dy = std::abs(a / N - b / N);
    return 5 * std::max(dx, dy) + 2 * std::min(dx, dy);
}
inline std::vector<std::string> routes_lines(const Inputs& w, const std::vector<Row>& rows, I64 untraced) {
    const I64 N = w.N;
    const Grid& g = w.grid;
    std::map<I64, I64> on;
    std::vector<I64> det;
    std::set<I64> crossing, tcells, ends;
    std::map<I64, I64> tcount;
    I64 roads = 0, trails = 0, seas = 0, pass_roads = 0;
    std::array<I64, 5> by_trace = {0, 0, 0, 0, 0};   // P6-06a 2.8: five counts
    I64 ferries = 0, ferry_cells = 0;
    std::array<I64, 3> open = {0, 0, 0};
    I64 bytes = 0;
    for (const Row& r : rows) {
        const std::vector<I32> cs = cells_of(r, N);
        bytes += static_cast<I64>(r.points.size());
        if (r.kind == 1 || r.kind == 2) {
            ++roads;
            pass_roads += r.kind == 2 ? 1 : 0;
            ++by_trace[sz(r.trace)];
            open[0] += r.ended_year ? 0 : 1;
            const std::set<I32> xs = crossing_cells(g, r, N);   // 2.8: land cells only; the crossing counted apart
            ferries += r.trace == TRACE_FERRY ? 1 : 0;
            ferry_cells += static_cast<I64>(xs.size());
            for (const I32 c : cs) {
                if (xs.count(c) == 0U) ++on[c];
            }
            if (cs.size() >= 2U) {
                I64 len = 0;
                for (std::size_t k = 1; k < cs.size(); ++k) len += g.diag(cs[k - 1], cs[k]) ? 7 : 5;
                const I64 o = o_of(N, cs.front(), cs.back());
                det.push_back(o != 0 ? len * 1000 / o : 0);
            }
        } else if (r.kind == 3) {
            ++trails;
            open[1] += r.ended_year ? 0 : 1;
            tcells.insert(cs.begin(), cs.end());
            ++tcount[r.from_settlement];
            ++tcount[r.to_settlement];
        } else {
            ++seas;
            open[2] += r.ended_year ? 0 : 1;
        }
        if (r.kind != 4) {
            for (const I32 c : cs) {
                if (g.water[sz(c)] == RIVER) crossing.insert(c);
            }
            ends.insert(r.from_settlement);
            ends.insert(r.to_settlement);
        }
    }
    const I64 road_cells = static_cast<I64>(on.size());
    I64 shared = 0, beach = 0, fords = 0;
    for (const auto& [c, n] : on) {
        shared += n >= 2 ? 1 : 0;
        beach += g.beach(c) ? 1 : 0;
    }
    for (const I64 c : crossing) fords += g.river[sz(c)] < BRIDGE_CLASS ? 1 : 0;
    std::set<I64> lake;   // L-N5, L-N8: lake and sea bridge cells count with the river bridges
    for (const auto& [c, n] : on) {
        if (g.water[sz(c)] >= LAKE) lake.insert(c);
    }
    std::vector<I64> per;
    I64 unjoined = 0;
    for (const auto& [s, S] : w.settlements) {
        if (S.ruined && !(S.founded < *S.ruined)) continue;
        per.push_back(tcount.count(s) != 0U ? tcount.at(s) : 0);
        unjoined += ends.count(s) == 0U ? 1 : 0;
    }
    const auto pm = [](I64 a, I64 b) { return b != 0 ? a * 1000 / b : 0; };
    std::map<std::string, std::string> v;
    v["roads"] = d(roads);
    v["roads_by_trace"] = d(by_trace[0]) + "/" + d(by_trace[1]) + "/" + d(by_trace[2]) + "/" + d(by_trace[3]) + "/" + d(by_trace[4]);
    v["ferries"] = d(ferries);
    v["ferry_cells"] = d(ferry_cells);
    v["pass_roads"] = d(pass_roads);
    v["trails"] = d(trails);
    v["trails_untraced"] = d(untraced);
    v["sea_routes"] = d(seas);
    v["road_cells"] = d(road_cells);
    v["road_cells_shared_permille"] = d(pm(shared, road_cells));
    v["road_detour_p50_permille"] = d(pq(det, 50));
    v["road_detour_p90_permille"] = d(pq(det, 90));
    v["road_beach_permille"] = d(pm(beach, road_cells));
    v["fords"] = d(fords);
    v["bridges"] = d(static_cast<I64>(crossing.size()) - fords + static_cast<I64>(lake.size()));
    v["trail_cells"] = d(static_cast<I64>(tcells.size()));
    v["settlements_unjoined"] = d(unjoined);
    v["trails_per_settlement_p50"] = d(pq(per, 50));
    v["open_at_end"] = d(open[0]) + "/" + d(open[1]) + "/" + d(open[2]);
    v["points_bytes"] = d(bytes);
    std::vector<std::string> out = {"[routes]"};
    for (const std::string& k : routes_keys()) out.push_back(k + " = " + v.at(k));
    return out;
}

// --- 17.4: drawing -------------------------------------------------------------------------------------------------------

struct Rgb {
    U8 r = 0, g = 0, b = 0;
};
// 17.3 as changed by look round two (impl notes, "Drawing")
inline constexpr Rgb ROUTE_ROAD_CORE{250, 236, 196}, ROUTE_ROAD_EDGE{58, 34, 16}, ROUTE_BRIDGE_EDGE{24, 20, 18}, ROUTE_TRAIL{140, 88, 38},
    ROUTE_SEA{238, 242, 246}, ROUTE_OLD_ROAD{178, 164, 142}, ROUTE_OLD_ROAD_EDGE{92, 84, 74};
// P6-06a r2 15.2: ROUTE_FERRY (r1 2.9) is removed; a crossing is drawn as cased dashes in the road's colours.
// The dash positions i (0 to m - 1) of a crossing of m water cells.
inline std::vector<I64> ferry_dash_positions(I64 m) {
    if (m <= 0) return {};
    if (m <= 3) return {0};
    if (m <= 7) return {0, m - 1};
    const I64 k = (m + 4) / 6, T = m - 2 * k;
    std::vector<I64> out;
    for (I64 j = 0; j < k; ++j) {
        const I64 s = 2 * j + (j * T) / (k - 1);
        out.push_back(s);
        out.push_back(s + 1);
    }
    return out;
}
// The crossing of a trace-4 chain from the water layer: its lake and sea cells in chain order (reading R2-6), and the
// dash cells of 15.2.
inline std::vector<I32> crossing_of_cells(const std::vector<I32>& cs, const std::vector<I64>& water) {
    std::vector<I32> out;
    for (const I32 c : cs) {
        if (water[sz(c)] >= LAKE) out.push_back(c);
    }
    return out;
}
inline std::vector<I32> ferry_dash_cells(const std::vector<I32>& cs, const std::vector<I64>& water) {
    const auto cr = crossing_of_cells(cs, water);
    std::vector<I32> out;
    for (const I64 i : ferry_dash_positions(static_cast<I64>(cr.size()))) out.push_back(cr[sz(i)]);
    return out;
}
inline constexpr I64 SITE_GLYPH_OFFSET = 7;   // P6-02: the harbour glyph at (0, +7) from its quay cell
struct DrawOptions {
    bool roads = true, trails = true, sea_routes = true, old_roads = true;
};
// 17.4 as changed by look round two on a width x height cell canvas at scale k; rows' cells are y * width + x. Returns
// false (draws nothing) for a bad scale or size (the library's FatalError).
inline bool draw_routes(std::vector<U8>& rgb, I64 width, I64 height, I64 k, const std::vector<Row>& rows, const std::vector<I64>& water,
                        I64 year, const DrawOptions& o = {}) {
    if (k < 1 || k > 16 || static_cast<I64>(rgb.size()) != 3 * width * k * height * k || static_cast<I64>(water.size()) != width * height) {
        return false;
    }
    const auto put = [&](I64 c, Rgb col) {
        const I64 x = c % width, y = c / width;
        for (I64 yy = y * k; yy < (y + 1) * k; ++yy) {
            for (I64 xx = x * k; xx < (x + 1) * k; ++xx) {
                const std::size_t at = sz((yy * width * k + xx) * 3);
                rgb[at] = col.r;
                rgb[at + 1] = col.g;
                rgb[at + 2] = col.b;
            }
        }
    };
    // a cased line: the case on dry neighbours, the bridge case on a water neighbour of a listed water cell, nothing on a
    // water neighbour of a dry cell, then the core on every listed cell
    const auto cased = [&](const std::vector<I64>& lst, Rgb core, Rgb cs, Rgb bcs, const std::set<I64>& nocase) {
        std::set<I64> mask(lst.begin(), lst.end());   // P6-06a r2 15.3: no case on the crossing cells of old ferries
        mask.insert(nocase.begin(), nocase.end());
        for (const I64 c : lst) {
            const I64 x = c % width, y = c / width;
            for (const auto& [dx, dy] : D8) {
                const I64 nx = x + dx, ny = y + dy;
                if (nx < 0 || nx >= width || ny < 0 || ny >= height) continue;
                const I64 n = ny * width + nx;
                if (mask.count(n) != 0U) continue;
                if (water[sz(n)] == 0) {
                    put(n, cs);
                } else if (water[sz(c)] != 0) {
                    put(n, bcs);
                }
            }
        }
        for (const I64 c : lst) put(c, core);
    };
    // P6-06a 2.9: passes 1, 4 and 5 draw a trace-4 row's land cells only (water <= 1); its crossing is its water run
    const auto drawn = [&](const Row& r, I32 c) { return r.trace != TRACE_FERRY || water[sz(c)] <= 1; };
    if (o.old_roads) {
        std::vector<I64> lst;
        std::set<I64> nocase;
        for (const Row& r : rows) {
            if (!old_road(r, year)) continue;
            const auto cs = cells_of(r, width);
            for (std::size_t p = 0; p < cs.size(); ++p) {
                if (drawn(r, cs[p]) && (water[sz(cs[p])] != 0 || p % 6U < 4U)) lst.push_back(cs[p]);
            }
            if (r.trace == TRACE_FERRY) {   // P6-06a r2 15.3: the old crossing's dash cells; its crossing uncased
                for (const I32 c : ferry_dash_cells(cs, water)) lst.push_back(c);
                for (const I32 c : crossing_of_cells(cs, water)) nocase.insert(c);
            }
        }
        cased(lst, ROUTE_OLD_ROAD, ROUTE_OLD_ROAD_EDGE, ROUTE_OLD_ROAD_EDGE, nocase);
    }
    if (o.sea_routes) {
        for (const Row& r : rows) {
            if (r.kind != 4 || !in_force(r, year)) continue;
            const auto cs = cells_of(r, width);
            for (std::size_t p = 0; p < cs.size(); ++p) {
                if (p % 6U < 4U) put(cs[p], ROUTE_SEA);
            }
            if (cs.empty()) continue;
            for (const I64 e : {static_cast<I64>(cs.front()), static_cast<I64>(cs.back())}) {
                for (I64 kk = 1; kk < SITE_GLYPH_OFFSET; ++kk) {
                    if (e / width + kk < height) put(e + kk * width, ROUTE_SEA);
                }
            }
        }
    }
    if (o.trails) {
        for (const Row& r : rows) {
            if (r.kind != 3 || !in_force(r, year)) continue;
            const auto cs = cells_of(r, width);
            for (std::size_t p = 0; p < cs.size(); p += 2) put(cs[p], ROUTE_TRAIL);
        }
    }
    if (o.roads) {   // P6-06a r2 15.2 pass 3a (reading F-T5: under the Roads option): the dash cells of every trace-4 row in
        // force, ascending row id then chain order, each once; cased in the road's colours; no case on a crossing cell
        std::vector<const Row*> order;
        for (const Row& r : rows) order.push_back(&r);
        std::stable_sort(order.begin(), order.end(), [](const Row* a, const Row* b) { return a->id < b->id; });
        std::vector<I64> lst;
        std::set<I64> nocase;
        for (const Row* r : order) {
            if ((r->kind != 1 && r->kind != 2) || r->trace != TRACE_FERRY || !in_force(*r, year)) continue;
            const auto cs = cells_of(*r, width);
            for (const I32 c : ferry_dash_cells(cs, water)) {
                if (nocase.insert(c).second) lst.push_back(c);
            }
            for (const I32 c : crossing_of_cells(cs, water)) nocase.insert(c);
        }
        for (const I64 c : lst) {
            const I64 x = c % width, y = c / width;
            for (const auto& [dx, dy] : D8) {
                const I64 nx = x + dx, ny = y + dy;
                if (nx < 0 || nx >= width || ny < 0 || ny >= height) continue;
                const I64 n = ny * width + nx;
                if (nocase.count(n) != 0U) continue;
                put(n, water[sz(n)] == 0 ? ROUTE_ROAD_EDGE : ROUTE_BRIDGE_EDGE);
            }
        }
        for (const I64 c : lst) put(c, ROUTE_ROAD_CORE);
    }
    if (o.roads) {
        std::vector<I64> lst;
        std::set<I64> seen;
        for (const I64 kind : {I64{1}, I64{2}}) {
            for (const Row& r : rows) {
                if (r.kind != kind || !in_force(r, year)) continue;
                const auto cs = cells_of(r, width);
                for (std::size_t p = 0; p < cs.size(); ++p) {
                    if (drawn(r, cs[p]) && seen.insert(cs[p]).second) lst.push_back(cs[p]);
                }
            }
        }
        cased(lst, ROUTE_ROAD_CORE, ROUTE_ROAD_EDGE, ROUTE_BRIDGE_EDGE, {});
    }
    return true;
}
inline std::vector<I64> draw_years(I64 E) {
    std::set<I64> s = {E / 2, 3 * E / 4, E};
    return {s.begin(), s.end()};
}
inline std::string draw_hash(const Inputs& w, const std::vector<Row>& rows, I64 year, const DrawOptions& o = {}) {
    std::vector<U8> buf(sz(3 * w.N * w.N), 0);
    REQUIRE(draw_routes(buf, w.N, w.N, 1, rows, w.grid.water, year, o));
    return worldgen::sha256_hex(std::span<const U8>(buf.data(), buf.size()));
}

// --- 21: invariants (1 to 6 and 8 in row form; 7 is network() against the stored rows) ---------------------------------

inline std::vector<std::string> invariants(const Inputs& w, const std::vector<Row>& rows) {
    std::vector<std::string> out;
    const std::string p = road_table_problem(w, rows);
    if (!p.empty()) return {"reader: " + p};
    const I64 N = w.N;
    const Grid& g = w.grid;
    I64 n142 = 0, n147 = 0, r12 = 0, r4 = 0;
    for (const Event& e : w.events) (e.kind == EV_ROAD ? n142 : n147) += 1;
    std::map<I64, I64> per;
    std::set<std::pair<I64, I64>> road_ends;
    for (const Row& r : rows) {
        if (r.kind == 1 || r.kind == 2) {
            ++r12;
            road_ends.insert({std::min(r.from_settlement, r.to_settlement), std::max(r.from_settlement, r.to_settlement)});
        }
        r4 += r.kind == 4 ? 1 : 0;
    }
    if (r12 != n142 || r4 != n147) out.push_back("1: coverage");
    for (const Row& r : rows) {
        const auto cs = cells_of(r, N);
        for (std::size_t k = 1; k < cs.size(); ++k) {
            if (std::max(std::abs(cs[k] % N - cs[k - 1] % N), std::abs(cs[k] / N - cs[k - 1] / N)) != 1) out.push_back("2: r" + d(r.id));
        }
        if (r.kind != 4) {
            bool wet = false;
            for (const I32 c : cs) wet = wet || g.water[sz(c)] >= LAKE;
            // L-N5, L-N8: lake or sea cells only on a road between two land bodies (their runs are W7's bridges)
            if (wet && (r.kind == 3 || g.bodies()[sz(w.cell(r.from_settlement))] == g.bodies()[sz(w.cell(r.to_settlement))])) {
                out.push_back("3: r" + d(r.id) + " on water without a bridge between two land bodies");
            }
        }
        if ((r.kind == 1 || r.kind == 2) && r.trace == 1) {
            const Event* e = w.event(r.built_event);
            const auto works = works_cells(w, e->regions);
            const auto ends = end_cells(g, {w.cell(e->from), w.cell(e->to)});
            for (std::size_t k = 1; k < cs.size(); ++k) {
                const I64 a = cs[k - 1], b = cs[k];
                if (g.water[sz(b)] < LAKE && !(works.count(b) != 0U || ends.count(b) != 0U ||
                      g.grade_raw(a, b) <= g.t.at("grade_max_permille"))) {   // L-N1: no walk_area at tier 1; no grade onto a lake bridge
                    out.push_back("4: r" + d(r.id) + " tier 1 with a steep step");
                    break;
                }
            }
        }
        // a trace-3 row may leave its tier-3 box when tier 4 found it (impl notes "Untraced roads"); 7's replay decides
        if (r.kind == 3) {
            ++per[r.from_settlement];
            ++per[r.to_settlement];
            if (road_ends.count({r.from_settlement, r.to_settlement}) != 0U) out.push_back("6: trail r" + d(r.id) + " duplicates a road");
        }
    }
    for (const auto& [s, n] : per) {
        if (n > g.t.at("trails_max")) out.push_back("6: settlement " + d(s) + " has " + d(n) + " trails");
    }
    // 8: in_force changes only in years of a 142, 147, 148 (the relations' until), a founding or a ruin
    std::set<I64> allowed = {0};
    for (const Event& e : w.events) allowed.insert(e.year);
    for (const auto& [s, S] : w.settlements) {
        allowed.insert(S.founded);
        if (S.ruined) allowed.insert(*S.ruined);
    }
    for (const auto& [k, v] : w.relations) {
        if (v.first) allowed.insert(*v.first);
    }
    for (const Row& r : rows) {
        if (allowed.count(r.built_year) == 0U || (r.ended_year && allowed.count(*r.ended_year) == 0U)) {
            out.push_back("8: r" + d(r.id) + " changes in a year of no event");
        }
    }
    return out;
}

// --- L-N6 per row: each stored road and trail against the search replayed on the stored rows before it ----------------
//
// For every row of kinds 1 to 3 in id order, the search of 6.3 (or 8.2) is run with the shared cells of the stored rows
// before it (kinds 1, 2 for a road; 1 to 3 for a trail; L-N9's ground: the road rows before it). Then: the tier found
// is the row's (tier 4 stored as 3); the ends and every bridge water cell of the found chain are cells of the stored
// chain, in the same order (rule 1 also fixes a bridge's land neighbours and shared cells, but rule 8's loop removal
// may cut those out with a loop); and the port's smoothing of the found chain (with the near field of the stored
// roads before it) is the stored chain. `smoother`, when given, is a second smoothing (the library's: rule, chain,
// mask, near field or null, trail) that must also give the stored chain. A list of problems.
struct RowSmoothing {
    std::vector<std::string> problems;
    I64 rows = 0, changed = 0;   // rows checked; rows whose stored chain differs from the found chain
};
inline RowSmoothing smoothing_per_row(
    const Inputs& w, const std::vector<Row>& rows,
    const std::function<std::vector<I32>(const LandRule&, const std::vector<I32>&, const std::vector<U8>&, const std::vector<U8>*, bool)>&
        smoother = {}) {
    RowSmoothing out;
    const I64 N = w.N;
    const Grid& g = w.grid;
    const std::size_t nn = sz(N * N);
    std::vector<U8> road(nn, 0), road_trail(nn, 0), near(nn, 255);
    const I64 R = g.t.at("near_cells");
    const std::uint64_t key = wander_key(w.seed);
    for (const Row& r : rows) {
        const std::vector<I32> stored = cells_of(r, N);
        if (r.kind == 4) continue;
        const std::vector<U8>& mask = r.kind == 3 ? road_trail : road;
        Trace tr;
        if (r.kind == 3) {
            tr = trace_trail(w, r.from_settlement, r.to_settlement, mask, &road);
        } else {
            const Event* e = w.event(r.built_event);
            if (e == nullptr) {
                out.problems.push_back("r" + d(r.id) + ": no event");
                continue;
            }
            tr = trace_road(w, *e, mask);
        }
        ++out.rows;
        if (std::min<I64>(tr.tier, 3) != r.trace) out.problems.push_back("r" + d(r.id) + ": tier " + d(tr.tier) + ", stored " + d(r.trace));
        if (tr.tier != 0) {
            const std::vector<I32>& c = tr.cells;
            const I64 m = static_cast<I64>(c.size());
            std::size_t at = 0;
            for (I64 i = 0; i < m; ++i) {
                // rule 1's fixed cells stay put, but rule 8 (loop removal) may cut a fixed neighbour or shared cell out with
                // a loop; the ends and the bridge water cells themselves always remain, in order
                const bool fixed = i == 0 || i == m - 1 || g.water[sz(c[sz(i)])] >= LAKE;
                if (!fixed) continue;
                while (at < stored.size() && stored[at] != c[sz(i)]) ++at;
                if (at == stored.size()) {
                    out.problems.push_back("r" + d(r.id) + ": fixed cell " + d(c[sz(i)] % N) + "," + d(c[sz(i)] / N) + " moved");
                    break;
                }
            }
            if (stored != c) ++out.changed;
            const bool trail = r.kind == 3;
            const std::vector<U8>* nr = trail ? nullptr : &near;
            if (smooth(g, tr.rule, c, mask, key, nr, trail) != stored) out.problems.push_back("r" + d(r.id) + ": the port's smoothing differs");
            if (smoother && smoother(tr.rule, c, mask, nr, trail) != stored) {
                out.problems.push_back("r" + d(r.id) + ": the second smoothing differs");
            }
        }
        for (const I32 x : stored) {
            if (r.kind != 3) road[sz(x)] = 1;
            road_trail[sz(x)] = 1;
        }
        if (r.kind != 3 && R > 0) update_near(near, stored, R, N);
    }
    return out;
}

// --- the hand-made grids -----------------------------------------------------------------------------------------------

struct Probe {
    std::string label;
    I64 tier = 1;
    I64 sx = 0, sy = 0, tx = 0, ty = 0;
    std::vector<I64> regions;
    std::optional<I64> max;
    bool sea = false;
};
struct GridDef {
    std::string name;
    I64 N = 0, seed = 0, E = 100;
    Tuning set;
    std::map<std::string, std::vector<std::string>> maps;
    std::vector<std::vector<I64>> towns, borders, sites, seas;
    std::vector<std::pair<I64, std::vector<std::pair<I64, I64>>>> passes;
    struct RoadLine {
        I64 id = 0, from = 0, to = 0, motive = 0, builder = 0, partner = 0, year = 0, until_event = 0;
        std::vector<I64> regions;
        std::optional<I64> until;
    };
    std::vector<RoadLine> roads;
    std::vector<Probe> probes;
    std::vector<Inputs::Control> control;   // control REGION FROM TO|- CIV (L-N7)
    std::vector<Inputs::Rel> rels;          // alliance|vassal A B SINCE [UNTIL]
};
inline std::vector<std::string> split(const std::string& s, char c) {
    std::vector<std::string> out;
    std::string cur;
    std::istringstream in(s);
    while (std::getline(in, cur, c)) {
        if (!cur.empty()) out.push_back(cur);
    }
    return out;
}
inline std::vector<I64> region_list(const std::string& s) {
    std::vector<I64> out;
    for (const std::string& p : split(s, ',')) out.push_back(p[0] - 'A' + 1);
    return out;
}
inline std::string grids_path() { return std::string(UNMAPPED_TEST_SOURCE_ROOT) + "/worldgen/tests/data/routes/grids.txt"; }
inline std::vector<GridDef> parse_grids(const std::string& path = grids_path()) {
    std::ifstream in(path, std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing " << path);
    std::vector<std::string> lines;
    for (std::string l; std::getline(in, l);) lines.push_back(l);
    std::vector<GridDef> out;
    GridDef cur;
    for (std::size_t k = 0; k < lines.size();) {
        const std::string line = lines[k++];
        if (line.empty() || line[0] == '#') continue;
        const auto p = split(line, ' ');
        const std::string& w0 = p[0];
        if (w0 == "canvas") break;   // P6-06a r2 15.6: the drawing canvases close the file (parse_canvases)
        const auto ints = [&](std::size_t from) {
            std::vector<I64> v;
            for (std::size_t i = from; i < p.size(); ++i) v.push_back(std::stoll(p[i]));
            return v;
        };
        if (w0 == "grid") {
            cur = GridDef{};
            cur.name = p[1];
            cur.N = std::stoll(p[2]);
            for (std::size_t i = 3; i + 1 < p.size(); i += 2) {
                if (p[i] == "seed") cur.seed = std::stoll(p[i + 1]);
                if (p[i] == "E") cur.E = std::stoll(p[i + 1]);
            }
        } else if (w0 == "end") {
            out.push_back(cur);
        } else if (w0 == "elev" || w0 == "water" || w0 == "region" || w0 == "walk") {
            std::vector<std::string> rows(lines.begin() + static_cast<std::ptrdiff_t>(k), lines.begin() + static_cast<std::ptrdiff_t>(k) + cur.N);
            k += sz(cur.N);
            cur.maps[w0] = rows;
        } else if (w0 == "set") {
            for (std::size_t i = 1; i < p.size(); ++i) {
                const auto kv = split(p[i], '=');
                cur.set[kv[0]] = std::stoll(kv[1]);
            }
        } else if (w0 == "town") {
            cur.towns.push_back(ints(1));
        } else if (w0 == "border") {
            cur.borders.push_back(ints(1));
        } else if (w0 == "site") {
            cur.sites.push_back(ints(1));
        } else if (w0 == "control") {
            cur.control.push_back({p[1][0] - 64, std::stoll(p[2]), p[3] == "-" ? std::nullopt : std::optional<I64>(std::stoll(p[3])),
                                   std::stoll(p[4])});
        } else if (w0 == "alliance" || w0 == "vassal") {
            cur.rels.push_back({w0, std::stoll(p[1]), std::stoll(p[2]), std::stoll(p[3]),
                                p.size() > 4 ? std::optional<I64>(std::stoll(p[4])) : std::nullopt});
        } else if (w0 == "sea") {
            cur.seas.push_back(ints(1));
        } else if (w0 == "pass") {
            std::vector<std::pair<I64, I64>> xy;
            for (std::size_t i = 2; i < p.size(); ++i) {
                const auto c = split(p[i], ',');
                xy.push_back({std::stoll(c[0]), std::stoll(c[1])});
            }
            cur.passes.push_back({std::stoll(p[1]), xy});
        } else if (w0 == "road") {
            GridDef::RoadLine r;
            r.id = std::stoll(p[1]);
            r.from = std::stoll(p[2]);
            r.to = std::stoll(p[3]);
            r.regions = region_list(p[4]);
            r.motive = std::stoll(p[5]);
            r.builder = std::stoll(p[6]);
            r.partner = std::stoll(p[7]);
            r.year = std::stoll(p[8]);
            if (p.size() > 9) r.until = std::stoll(p[9]);
            if (p.size() > 10) r.until_event = std::stoll(p[10]);
            cur.roads.push_back(r);
        } else if (w0 == "probe") {
            Probe pr;
            pr.label = p[1];
            pr.tier = std::stoll(p[2]);
            const auto s = split(p[3], ','), t = split(p[4], ',');
            pr.sx = std::stoll(s[0]);
            pr.sy = std::stoll(s[1]);
            pr.tx = std::stoll(t[0]);
            pr.ty = std::stoll(t[1]);
            pr.regions = region_list(p[5]);
            for (std::size_t i = 6; i < p.size(); ++i) {
                if (p[i] == "sea") pr.sea = true;
                if (p[i].rfind("max=", 0) == 0) pr.max = std::stoll(p[i].substr(4));
            }
            cur.probes.push_back(pr);
        } else {
            FAIL("grids.txt: unknown line " << line);
        }
    }
    return out;
}
// --- P6-06a r2 15.6: the ferry canvases at the end of grids.txt (format at the file's head) -------------------------------
struct FerryCanvas {
    std::string name;
    I64 W = 0, H = 0, year = 0;
    DrawOptions o;
    std::vector<I64> water;
    std::vector<Row> rows;
    std::map<I64, std::vector<I64>> dash;
    std::vector<std::pair<std::pair<I64, I64>, std::string>> pixel;
};

// The canvas's water as layer bytes. Element by element: an iterator-range
// copy narrows inside the library, which MSVC refuses (C4244).
inline std::vector<std::uint8_t> water_bytes(const FerryCanvas& c) {
    std::vector<std::uint8_t> out;
    out.reserve(c.water.size());
    for (const auto v : c.water) {
        out.push_back(static_cast<std::uint8_t>(v));
    }
    return out;
}
inline std::vector<FerryCanvas> parse_canvases(const std::string& path = grids_path()) {
    std::ifstream in(path, std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing " << path);
    std::vector<FerryCanvas> out;
    for (std::string raw; std::getline(in, raw);) {
        if (!raw.empty() && raw.back() == '\r') raw.pop_back();
        std::istringstream ls(raw.substr(0, raw.find('#')));
        std::vector<std::string> p;
        for (std::string x; ls >> x;) p.push_back(x);
        if (p.empty()) continue;
        std::map<std::string, std::string> kv;
        for (std::size_t i = 1; i < p.size(); ++i) {
            const auto eq = p[i].find('=');
            if (eq != std::string::npos) kv[p[i].substr(0, eq)] = p[i].substr(eq + 1);
        }
        if (p[0] == "canvas") {
            FerryCanvas c;
            c.name = p[1];
            c.W = std::stoll(kv.at("W"));
            c.H = std::stoll(kv.at("H"));
            c.year = std::stoll(kv.at("year"));
            const auto flag = [&](const char* k, bool& b) {
                if (kv.count(k) != 0U) b = kv.at(k) == "1";
            };
            flag("roads", c.o.roads);
            flag("trails", c.o.trails);
            flag("sea_routes", c.o.sea_routes);
            flag("old_roads", c.o.old_roads);
            c.water.assign(sz(c.W * c.H), 0);
            out.push_back(c);
            continue;
        }
        if (out.empty()) continue;   // the grids before the first canvas
        FerryCanvas& c = out.back();
        if (p[0] == "lake") {
            const auto f = split(p[1], ',');
            for (I64 y = std::stoll(f[1]); y <= std::stoll(f[3]); ++y) {
                for (I64 x = std::stoll(f[0]); x <= std::stoll(f[2]); ++x) c.water[sz(y * c.W + x)] = LAKE;
            }
        } else if (p[0] == "road") {
            const auto f = split(kv.at("line"), ',');
            std::vector<I32> cs;
            for (I64 x = std::stoll(f[0]); x <= std::stoll(f[1]); ++x) cs.push_back(static_cast<I32>(std::stoll(f[2]) * c.W + x));
            Row r;
            r.id = std::stoll(p[1]);
            r.kind = std::stoll(kv.at("kind"));
            r.width = 2;
            r.builder = 1;
            r.built_year = std::stoll(kv.at("built"));
            r.built_event = 1;
            if (kv.count("ended") != 0U) {
                r.ended_year = std::stoll(kv.at("ended"));
                r.ending_event = 2;
            }
            r.trace = std::stoll(kv.at("trace"));
            r.cells = static_cast<I64>(cs.size());
            r.points = encode_points(cs, c.W);
            c.rows.push_back(r);
        } else if (p[0] == "dash") {
            std::vector<I64> v;
            for (const auto& t : split(p[2], ',')) v.push_back(std::stoll(t));
            c.dash[std::stoll(p[1])] = v;
        } else if (p[0] == "pixel") {
            const auto f = split(p[1], ',');
            c.pixel.push_back({{std::stoll(f[0]), std::stoll(f[1])}, p[2]});
        } else {
            FAIL("grids.txt: unknown canvas line " << raw);
        }
    }
    return out;
}
inline std::vector<U8> canvas_buffer(const FerryCanvas& c, I64 k) {
    std::vector<U8> buf(sz(3 * c.W * k * c.H * k), 0);
    REQUIRE(draw_routes(buf, c.W, c.H, k, c.rows, c.water, c.year, c.o));
    return buf;
}
inline Rgb pixel_word(const std::string& w) {
    if (w == "core") return ROUTE_ROAD_CORE;
    if (w == "edge") return ROUTE_ROAD_EDGE;
    if (w == "bedge") return ROUTE_BRIDGE_EDGE;
    if (w == "old") return ROUTE_OLD_ROAD;
    if (w == "oldedge") return ROUTE_OLD_ROAD_EDGE;
    REQUIRE_MESSAGE(w == "none", "unknown pixel word " << w);
    return Rgb{0, 0, 0};
}
// The golden's `canvas <name> ...` lines (p6_03_routes_reference.canvas_lines).
inline std::vector<std::string> canvas_lines(const std::vector<FerryCanvas>& cs) {
    std::vector<std::string> L;
    const auto hex = [](const std::vector<U8>& b) { return worldgen::sha256_hex(std::span<const U8>(b.data(), b.size())); };
    for (const FerryCanvas& c : cs) {
        for (const Row& r : c.rows) {
            const auto cr = crossing_of_cells(cells_of(r, c.W), c.water);
            std::string ds;
            for (const I64 i : ferry_dash_positions(static_cast<I64>(cr.size()))) ds += (ds.empty() ? "" : ",") + std::to_string(i);
            L.push_back("canvas " + c.name + " r" + std::to_string(r.id) + " crossing " + std::to_string(cr.size()) + " dashes " + ds);
        }
        L.push_back("canvas " + c.name + " scale 1 " + hex(canvas_buffer(c, 1)));
        L.push_back("canvas " + c.name + " scale 2 " + hex(canvas_buffer(c, 2)));
    }
    return L;
}
inline I64 b36(char c) { return c >= '0' && c <= '9' ? c - '0' : c - 'a' + 10; }
inline Inputs grid_inputs(const GridDef& gd) {
    Inputs w;
    w.N = gd.N;
    w.seed = static_cast<std::uint64_t>(gd.seed);
    w.E = gd.E;
    Grid& g = w.grid;
    g.N = gd.N;
    g.t = interim();
    for (const auto& [k, v] : gd.set) g.t[k] = v;
    const auto& m = gd.maps;
    for (I64 y = 0; y < gd.N; ++y) {
        for (I64 x = 0; x < gd.N; ++x) {
            g.elev.push_back(100 + 40 * b36(m.at("elev")[sz(y)][sz(x)]));
            const char c = m.at("water")[sz(y)][sz(x)];
            I64 wv = 1, rv = 0;
            if (c == '.') {
                wv = 0;
            } else if (c == '~') {
                wv = 3;
            } else if (c == 'o') {
                wv = 2;
            } else {
                rv = c - '0';
            }
            g.water.push_back(wv);
            g.river.push_back(rv);
            const char rc = m.at("region")[sz(y)][sz(x)];
            g.region.push_back(rc == '-' ? 0 : rc - 'A' + 1);
            const bool hash = m.count("walk") != 0U && m.at("walk")[sz(y)][sz(x)] == '#';
            g.walk.push_back(hash || wv == 2 || wv == 3 ? 0 : 100);
        }
    }
    g.init(w.seed);
    for (I64 i = 0; i < gd.N * gd.N; ++i) {
        const I64 r = g.region[sz(i)];
        if (r == 0) continue;
        const I64 x = i % gd.N, y = i / gd.N;
        auto it = w.bounds.find(r);
        if (it == w.bounds.end()) {
            w.bounds[r] = {x, y, x, y};
        } else {
            auto& b = it->second;
            b = {std::min(b[0], x), std::min(b[1], y), std::max(b[2], x), std::max(b[3], y)};
        }
    }
    for (const auto& b : gd.borders) w.borders[{std::min(b[0], b[1]), std::max(b[0], b[1])}] = Border{b[2], b[3], b[4], b[5]};
    for (const auto& [id, xy] : gd.passes) {
        std::vector<I64> cells;
        for (const auto& [x, y] : xy) cells.push_back(y * gd.N + x);
        w.passes[id] = cells;
    }
    for (const auto& t : gd.towns) {
        Settlement s{t[1], t[2], g.region[sz(t[2] * gd.N + t[1])], t.size() > 3 ? t[3] : 0, std::nullopt, 0};
        if (t.size() > 4) s.ruined = t[4];
        if (t.size() > 5) s.ruin_event = t[5];
        w.settlements[t[0]] = s;
    }
    for (const auto& s : gd.sites) w.sites[s[0]] = Site{10, s[2], s[3], s[1]};
    for (const auto& r : gd.roads) {
        Event e;
        e.id = r.id;
        e.kind = EV_ROAD;
        e.year = r.year;
        e.builder = r.builder;
        e.partner = r.partner;
        e.from = r.from;
        e.to = r.to;
        e.regions = r.regions;
        e.motive = r.motive;
        w.events.push_back(e);
        w.relations[{"road", r.id}] = {r.until, r.until_event};
    }
    for (const auto& s : gd.seas) {   // id from to site1 site2 builder partner year
        Event e;
        e.id = s[0];
        e.kind = EV_SEA;
        e.from = s[1];
        e.to = s[2];
        e.sites = {s[3], s[4]};
        e.builder = s[5];
        e.partner = s[6];
        e.year = s[7];
        w.events.push_back(e);
        w.relations[{"sea_route", s[0]}] = {std::nullopt, 0};
    }
    std::sort(w.events.begin(), w.events.end(), [](const Event& a, const Event& b) { return a.id < b.id; });
    w.bridge_limit = g.t.at("bridge_cells");
    w.shared_ground = g.t.at("shared_ground");
    w.ferry_limit = ferry_of(g.t);
    w.rels = gd.rels;
    w.control = gd.control;
    std::sort(w.control.begin(), w.control.end(), [](const Inputs::Control& a, const Inputs::Control& b) {
        return std::tie(a.region, a.from) < std::tie(b.region, b.from);
    });
    return w;
}
inline Trace run_probe(Inputs& w, const Probe& pr) {
    const I64 N = w.N, src = pr.sy * N + pr.sx, dst = pr.ty * N + pr.tx;
    const Tuning saved = w.grid.t;
    if (pr.max) w.grid.t["max_settled"] = *pr.max;
    const std::vector<U8> shared(sz(N * N), 0);
    Trace r;
    if (pr.sea) {
        r = trace_sea(w.grid, src, dst, shared);
    } else {
        LandRule rule{pr.tier, pr.regions, {}, end_cells(w.grid, {src, dst}), std::nullopt, 0, {}, nullptr};
        r = trace_land(w.grid, rule, src, dst, shared);
    }
    w.grid.t = saved;
    return r;
}

// The grid lines of the golden (the reference's grid_lines), in order.
// P6-06a 9: the grids named `ferry-*` belong to the P6-06a golden and are skipped here.
inline bool is_ferry_grid(const GridDef& gd) { return gd.name.rfind("ferry-", 0) == 0; }
inline std::vector<std::string> grid_lines() {
    std::vector<std::string> out;
    for (const GridDef& gd : parse_grids()) {
        if (is_ferry_grid(gd)) continue;
        Inputs w = grid_inputs(gd);
        const I64 N = w.N;
        for (const Probe& pr : gd.probes) {
            const Trace t = run_probe(w, pr);
            out.push_back("probe " + gd.name + " " + pr.label + " " + d(t.tier) + " " + d(t.cost) + " " + hex(encode_points(t.cells, N)));
        }
        for (const Event& e : w.events) {
            if (e.kind != EV_ROAD) continue;
            std::string s;
            for (const I64 c : works_cells(w, e.regions)) s += (s.empty() ? "" : ";") + d(c % N) + "," + d(c / N);
            out.push_back("works " + gd.name + " e" + d(e.id) + " " + (s.empty() ? "-" : s));
        }
        const Network net = network(w);
        std::set<std::pair<I64, I64>> rp;
        for (const Row& r : net.rows) {
            if (r.kind == 1 || r.kind == 2) rp.insert({std::min(r.from_settlement, r.to_settlement), std::max(r.from_settlement, r.to_settlement)});
        }
        std::string cs;
        for (const Candidate& c : trail_candidates(w, rp)) cs += (cs.empty() ? "" : ";") + d(c.o) + "," + d(c.s) + "," + d(c.t);
        out.push_back("candidates " + gd.name + " " + (cs.empty() ? "-" : cs));
        for (const Row& r : net.rows) out.push_back("row " + gd.name + " " + row_line(r));
        out.push_back("untraced " + gd.name + " " + d(net.untraced));
        const std::string prob = road_table_problem(w, net.rows);
        out.push_back("problem " + gd.name + " " + (prob.empty() ? "none" : prob));
        const auto rl = routes_lines(w, net.rows, net.untraced);
        for (std::size_t k = 1; k < rl.size(); ++k) out.push_back("routes " + gd.name + " " + rl[k]);
        for (const I64 y : std::set<I64>{0, w.E / 2, w.E}) out.push_back("draw " + gd.name + " " + d(y) + " " + draw_hash(w, net.rows, y));
    }
    return out;
}

}  // namespace p603_f
