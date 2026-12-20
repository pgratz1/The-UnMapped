#pragma once

// P6-08 settlement plans (docs/specs/p6-08-settlement-plans.md r2): the test writer's C++ port of the primitives of the
// reference worldgen/tests/reference/p6_08_plans_reference.py, written from the spec, never from the engine's code. It
// uses only library API that exists before P6-08 (the world reader, stream_key, history::draw, sha256).
//
// What is ported: D16, rnd, off, bearing (2); the samples of a polyline (8); the inside test (7.4) and the ring edges;
// the river test of one channel and the ground at sub-cell points (6); the blob codec (4); the sector races (12); the
// decay band (13); the kit and tuning fields with their shipped values (14, 15); the vector, example and grid lines of the
// golden file; the `hash --detail` hash of a table; and the independent scans of the invariants of 24 over a stored plan
// (the property tests). The plan grammar itself (7 to 13) is not ported: the engine meets it through the golden file's
// per-plan hashes and the hand grids (docs/reviews/p6-08-tests-notes.md, "What the C++ side checks").

#include <algorithm>
#include <functional>
#include <array>
#include <cstdint>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_03_checks.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/history/draw.hpp"

namespace p608_f {

using I64 = std::int64_t;
using U64 = std::uint64_t;
using Pt = std::pair<I64, I64>;
using Bytes = std::vector<std::uint8_t>;

inline constexpr const char* VERSION = "0.54.0";
inline constexpr I64 SCHEMA = 30;
inline constexpr const char* REPORT_HEADER = "# worldgen report v13";
inline constexpr I64 STREAM_COUNT = 170;
inline const std::vector<std::pair<std::string, I64>>& streams() {
    static const std::vector<std::pair<std::string, I64>> s = {{"derive.plans.shape", 169}, {"derive.plans.layout", 170}};
    return s;
}

inline std::string d(I64 v) { return std::to_string(v); }
inline std::string source_path(const std::string& rel) { return std::string(UNMAPPED_TEST_SOURCE_ROOT) + "/" + rel; }
inline std::vector<std::string> file_lines(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    REQUIRE_MESSAGE(f.good(), "cannot read " << path);
    std::vector<std::string> out;
    std::string l;
    while (std::getline(f, l)) out.push_back(l);
    return out;
}

// --- 2: div, mod, rnd, D16, off, bearing ------------------------------------------------------------------------------
inline I64 floordiv(I64 a, I64 b) {   // b > 0: floor division (C++ `/` truncates)
    const I64 q = a / b;
    return (a % b != 0 && a < 0) ? q - 1 : q;
}
inline I64 floormod(I64 a, I64 b) { return a - floordiv(a, b) * b; }
inline I64 rnd(I64 a, I64 n) { return floordiv(2 * a + n, 2 * n); }
inline constexpr std::array<I64, 16> DX = {0, 392, 724, 946, 1024, 946, 724, 392, 0, -392, -724, -946, -1024, -946, -724, -392};
inline constexpr std::array<I64, 16> DY = {-1024, -946, -724, -392, 0, 392, 724, 946, 1024, 946, 724, 392, 0, -392, -724, -946};
inline int k16(I64 k) { return static_cast<int>(floormod(k, 16)); }
inline Pt off(I64 r, I64 k) {
    const int kk = k16(k);
    return {rnd(r * DX[static_cast<std::size_t>(kk)], 1024), rnd(r * DY[static_cast<std::size_t>(kk)], 1024)};
}
inline Pt add(Pt a, Pt b) { return {a.first + b.first, a.second + b.second}; }
inline Pt sub(Pt a, Pt b) { return {a.first - b.first, a.second - b.second}; }
inline I64 norm2(Pt a) { return a.first * a.first + a.second * a.second; }
inline I64 cross(Pt a, Pt b) { return a.first * b.second - a.second * b.first; }
inline int bearing(Pt v) {
    REQUIRE(v != Pt{0, 0});
    int bk = 0;
    I64 best = 0;
    for (int k = 0; k < 16; ++k) {
        const I64 dd = v.first * DX[static_cast<std::size_t>(k)] + v.second * DY[static_cast<std::size_t>(k)];
        if (k == 0 || dd > best) {
            best = dd;
            bk = k;
        }
    }
    return bk;
}
inline I64 isqrt(I64 n) {   // floor(sqrt(n)) by binary search (the earlier Newton start overshot to n / 2 and stepped down by one)
    if (n <= 0) return 0;
    I64 lo = 0, hi = std::min<I64>(n, 3037000499);   // hi * hi fits in int64
    while (lo < hi) {
        const I64 mid = lo + (hi - lo + 1) / 2;
        if (mid <= n / mid) lo = mid;
        else hi = mid - 1;
    }
    return lo;
}

// --- 8: samples of a polyline ------------------------------------------------------------------------------------------
struct Sampled {
    std::vector<Pt> s;
    std::vector<std::size_t> idx;   // the sample index of each point
};
inline Sampled samples(const std::vector<Pt>& Q) {
    Sampled out;
    for (std::size_t i = 0; i + 1 < Q.size(); ++i) {
        out.idx.push_back(out.s.size());
        const I64 dx = Q[i + 1].first - Q[i].first, dy = Q[i + 1].second - Q[i].second;
        const I64 n = std::max(dx < 0 ? -dx : dx, dy < 0 ? -dy : dy);
        if (n < 1) continue;
        for (I64 t = 0; t < n; ++t) out.s.push_back({Q[i].first + rnd(dx * t, n), Q[i].second + rnd(dy * t, n)});
    }
    out.idx.push_back(out.s.size());
    if (!Q.empty()) out.s.push_back(Q.back());
    return out;
}

// --- 7.4: the inside test, and the ring's edges -----------------------------------------------------------------------
inline bool inside(const std::vector<Pt>& V, Pt C, Pt P) {
    for (std::size_t k = 0; k < 16; ++k) {
        const Pt a = V[k], b = V[(k + 1) % 16];
        const I64 a2 = cross(sub(a, C), sub(b, C));
        if (a2 == 0) continue;
        const I64 c1 = cross(sub(a, C), sub(P, C)), c2 = cross(sub(b, a), sub(P, a)), c3 = cross(sub(C, b), sub(P, b));
        const auto same = [a2](I64 c) { return c == 0 || (c > 0) == (a2 > 0); };
        if (same(c1) && same(c2) && same(c3)) return true;
    }
    return false;
}
inline bool on_ring(const std::vector<Pt>& V, Pt P) {
    for (std::size_t k = 0; k < V.size(); ++k) {
        const Pt a = V[k], b = V[(k + 1) % V.size()];
        if (cross(sub(b, a), sub(P, a)) != 0) continue;
        if (std::min(a.first, b.first) <= P.first && P.first <= std::max(a.first, b.first) && std::min(a.second, b.second) <= P.second &&
            P.second <= std::max(a.second, b.second))
            return true;
    }
    return false;
}
// Four times the squared distance from P to the ring, rounded up, for the note test of R-21 (a point within 1.5 m of
// the ring that the inside test refuses is a note, not a failure: off() rounding beside a short ray).
inline I64 ring_dist2_x4(const std::vector<Pt>& V, Pt P) {
    I64 best = -1;
    for (std::size_t k = 0; k < V.size(); ++k) {
        const Pt a = V[k], b = V[(k + 1) % V.size()];
        const Pt ab = sub(b, a), ap = sub(P, a);
        const I64 L2 = norm2(ab), t = ap.first * ab.first + ap.second * ab.second;
        I64 v = 0;
        if (L2 == 0 || t <= 0)
            v = 4 * norm2(ap);
        else if (t >= L2)
            v = 4 * norm2(sub(P, b));
        else {
            const I64 c = cross(ab, ap);
            v = (4 * c * c + L2 - 1) / L2;
        }
        best = best < 0 ? v : std::min(best, v);
    }
    return best;
}
// The closed plot test of 10 (four edge crosses 0 or of the plot's orientation sign).
inline bool in_plot(const std::vector<Pt>& cs, Pt P) {
    I64 sg = 0;
    for (std::size_t i = 0; i < 4; ++i) sg += cross(cs[i], cs[(i + 1) % 4]);
    for (std::size_t i = 0; i < 4; ++i) {
        const I64 c = cross(sub(cs[(i + 1) % 4], cs[i]), sub(P, cs[i]));
        if (c != 0 && (c > 0) != (sg > 0)) return false;
    }
    return true;
}

// --- 6: the river test of one channel ----------------------------------------------------------------------------------
inline bool river_channel(Pt P, Pt A, Pt B, I64 hw) {
    const I64 L2 = norm2(sub(B, A));
    if (L2 == 0) return norm2(sub(P, A)) * 1000000 <= hw * hw;
    const I64 t = (P.first - A.first) * (B.first - A.first) + (P.second - A.second) * (B.second - A.second);
    I64 d2m = 0;
    if (t <= 0)
        d2m = norm2(sub(P, A)) * L2;
    else if (t >= L2)
        d2m = norm2(sub(P, B)) * L2;
    else {
        const I64 c = cross(sub(P, A), sub(B, A));
        d2m = c * c;
    }
    return d2m * 1000000 <= hw * hw * L2;
}

// --- 4: the blob -------------------------------------------------------------------------------------------------------
// 2 (r3): dist16, near (1.5 m: 4 d^2 <= 9), 7.3 spikes and 8.1 field gates.
inline I64 dist16(I64 a, I64 b) {
    const I64 x = floormod(a - b, 16);
    return std::min(x, 16 - x);
}
inline bool near_boundary(const std::vector<Pt>& Q, Pt P, bool closed) {
    const std::size_t n = Q.size();
    std::vector<std::pair<Pt, Pt>> sides;
    if (n == 1) sides.push_back({Q[0], Q[0]});
    else
        for (std::size_t i = 0; i < (closed ? n : n - 1); ++i) sides.push_back({Q[i], Q[(i + 1) % n]});
    for (const auto& [A, B] : sides) {
        const I64 L2 = norm2(sub(B, A));
        const I64 tt = (P.first - A.first) * (B.first - A.first) + (P.second - A.second) * (B.second - A.second);
        if (tt <= 0) {
            if (4 * norm2(sub(P, A)) <= 9) return true;
        } else if (tt >= L2) {
            if (4 * norm2(sub(P, B)) <= 9) return true;
        } else {
            const I64 c = cross(sub(B, A), sub(P, A));
            if (4 * c * c <= 9 * L2) return true;
        }
    }
    return false;
}
inline std::vector<I64> spikes(const std::vector<I64>& w, I64 spike) {
    if (spike == 0) return w;
    std::vector<I64> r(16);
    for (int k = 0; k < 16; ++k) r[static_cast<std::size_t>(k)] = std::min(w[static_cast<std::size_t>(k)],
                                                                          ((w[static_cast<std::size_t>(k16(k - 1))] + w[static_cast<std::size_t>(k16(k + 1))]) * spike / 2000) / 2 * 2);
    I64 across_t = 0, across_w = 0;   // guard (L-P16): a trim that cuts the across-extent to under 3/5 is dropped for the whole plan
    for (std::size_t k = 0; k < 8; ++k) {
        across_t = std::max(across_t, r[k] + r[k + 8]);
        across_w = std::max(across_w, w[k] + w[k + 8]);
    }
    if (5 * across_t < 3 * across_w) return w;
    return r;
}
// 8.1: the rays of the field gates in the order added; dry[k]: W_k is dry.
inline std::vector<I64> field_gate_rays(const std::vector<I64>& entry, const std::vector<I64>& b, const std::vector<bool>& dry,
                                        const std::vector<I64>& r, I64 k0, I64 gmin) {
    std::vector<I64> rays = entry, added;
    while (static_cast<I64>(rays.size()) < gmin) {
        I64 best = -1;
        std::tuple<I64, I64, I64> bk{};
        for (I64 k = 0; k < 16; ++k) {
            const auto ku = static_cast<std::size_t>(k);
            if (std::find(rays.begin(), rays.end(), k) != rays.end() || b[ku] <= 0 || !dry[ku]) continue;
            I64 m = 0;
            if (rays.empty()) m = dist16(k, k0);
            else {
                m = 99;
                for (const I64 q : rays) m = std::min(m, dist16(k, q));
                m = -m;
            }
            const std::tuple<I64, I64, I64> key{m, -r[ku], k};
            if (best < 0 || key < bk) {
                best = k;
                bk = key;
            }
        }
        if (best < 0) break;
        rays.push_back(best);
        added.push_back(best);
    }
    return added;
}

inline void leb(Bytes& b, U64 v) {
    do {
        std::uint8_t c = static_cast<std::uint8_t>(v & 0x7FU);
        v >>= 7;
        if (v != 0) c = static_cast<std::uint8_t>(c | 0x80U);
        b.push_back(c);
    } while (v != 0);
}
inline U64 zz(I64 a) { return a >= 0 ? static_cast<U64>(a) * 2U : static_cast<U64>(-a) * 2U - 1U; }
inline I64 unzz(U64 z) { return (z & 1U) == 0 ? static_cast<I64>(z >> 1) : -static_cast<I64>((z + 1) >> 1); }
inline Bytes encode_points(const std::vector<Pt>& p) {
    Bytes b;
    leb(b, p.size());
    for (std::size_t i = 0; i < p.size(); ++i) {
        if (i == 0) {
            leb(b, zz(p[0].first));
            leb(b, zz(p[0].second));
        } else {
            leb(b, zz(p[i].first - p[i - 1].first));
            leb(b, zz(p[i].second - p[i - 1].second));
        }
    }
    return b;
}
// The strict decoder of PL3: refuses a short blob, a non-minimal varint and trailing bytes.
inline std::optional<std::vector<Pt>> decode_points(const Bytes& b) {
    std::size_t pos = 0;
    const auto var = [&](U64& out) {
        out = 0;
        int sh = 0;
        const std::size_t start = pos;
        while (true) {
            if (pos >= b.size() || sh > 63) return false;
            const std::uint8_t c = b[pos++];
            out |= static_cast<U64>(c & 0x7FU) << sh;
            sh += 7;
            if ((c & 0x80U) == 0) break;
        }
        return !(pos - start > 1 && b[pos - 1] == 0);
    };
    U64 n = 0;
    if (!var(n)) return std::nullopt;
    std::vector<Pt> pts;
    I64 u = 0, v = 0;
    for (U64 i = 0; i < n; ++i) {
        U64 a = 0, c = 0;
        if (!var(a) || !var(c)) return std::nullopt;
        u = (i == 0 ? 0 : u) + unzz(a);
        v = (i == 0 ? 0 : v) + unzz(c);
        pts.push_back({u, v});
    }
    if (pos != b.size()) return std::nullopt;
    return pts;
}
inline std::string hex(const Bytes& b) {
    static const char* H = "0123456789abcdef";
    std::string s;
    for (const std::uint8_t c : b) {
        s += H[c >> 4];
        s += H[c & 15];
    }
    return s;
}
inline Bytes unhex(const std::string& s) {
    Bytes b;
    for (std::size_t i = 0; i + 1 < s.size(); i += 2) b.push_back(static_cast<std::uint8_t>(std::stoi(s.substr(i, 2), nullptr, 16)));
    return b;
}
inline std::string pts_text(const std::vector<Pt>& p) {
    std::string s;
    for (std::size_t i = 0; i < p.size(); ++i) s += (i ? ";" : "") + d(p[i].first) + "," + d(p[i].second);
    return s.empty() ? "-" : s;
}

// --- 12: sector races; 13: decay ---------------------------------------------------------------------------------------
inline std::vector<I64> sector_races(const std::vector<std::pair<I64, I64>>& shares, I64 n) {
    std::vector<I64> base, rem;
    I64 used = 0;
    for (const auto& [r, v] : shares) {
        base.push_back(v * n / 1000);
        rem.push_back(v * n % 1000);
        used += v * n / 1000;
    }
    std::vector<std::size_t> order(shares.size());
    for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return rem[a] > rem[b]; });
    std::vector<I64> extra(shares.size(), 0);
    for (I64 left = n - used, i = 0; left > 0; --left, ++i) ++extra[order[static_cast<std::size_t>(i) % order.size()]];   // R-19
    std::vector<I64> out;
    for (std::size_t i = 0; i < shares.size(); ++i) {
        for (I64 j = 0; j < base[i] + extra[i]; ++j) out.push_back(shares[i].first);
    }
    out.resize(static_cast<std::size_t>(n));
    return out;
}
inline I64 decay_band(I64 y1, I64 y2, I64 y3, I64 age) { return 1 + (y1 <= age) + (y2 <= age) + (y3 <= age); }

// --- 14, 15: kits and tuning -------------------------------------------------------------------------------------------
struct Field {
    std::string name;
    I64 lo, hi, value;
};
inline const std::vector<std::string>& race_keys() {
    static const std::vector<std::string> k = {"dwarf", "elf", "faerie", "goblin", "human", "orc"};
    return k;
}
inline const std::vector<Field>& kit_fields() {   // (name, lo, hi); value unused
    static const std::vector<Field> f = [] {
        std::vector<Field> v = {{"size", 100, 1500, 0}};
        for (int i = 0; i < 16; ++i) v.push_back({"ray_" + std::to_string(i), 100, 2000, 0});
        const std::vector<Field> rest = {{"jitter", 0, 500, 0},   {"max_grade", 50, 3000, 0}, {"above", 50, 1000, 0}, {"weave", 0, 1, 0},
                                         {"ring", 0, 900, 0},     {"grid", 0, 64, 0},         {"street", 2, 12, 0},   {"wall_kind", 0, 4, 0},
                                         {"walled", 0, 31, 0},    {"wall_inset", 0, 16, 0},   {"core", 100, 900, 0},  {"home_use", 2, 8, 0},
                                         {"clear", 0, 1000, 0},   {"thin", 0, 96, 0},         {"square", 0, 2000, 0},
                                         {"lanes", 0, 8, 0}};
        v.insert(v.end(), rest.begin(), rest.end());
        return v;
    }();
    return f;
}
using Kit = std::map<std::string, I64>;
inline std::map<std::string, Kit> shipped_kits() {
    const std::map<std::string, std::array<I64, 6>> cols = {
        {"size", {900, 1000, 600, 900, 1000, 1000}},   {"jitter", {60, 200, 100, 300, 80, 20}},       {"max_grade", {1500, 600, 600, 800, 400, 350}},
        {"above", {300, 1000, 1000, 600, 1000, 1000}}, {"weave", {0, 1, 1, 1, 1, 0}},                 {"ring", {0, 525, 500, 0, 500, 0}},
        {"grid", {0, 0, 0, 0, 0, 24}},                 {"street", {6, 5, 3, 4, 6, 8}},                {"wall_kind", {2, 4, 0, 3, 2, 1}},
        {"walled", {28, 8, 0, 16, 28, 30}},            {"wall_inset", {4, 6, 0, 2, 4, 2}},            {"core", {500, 350, 500, 300, 350, 300}},
        {"home_use", {6, 2, 7, 8, 2, 2}},              {"clear", {1000, 600, 0, 1000, 1000, 1000}},   {"thin", {24, 48, 16, 24, 32, 40}},
        {"square", {500, 800, 600, 0, 1000, 1200}},   {"lanes", {0, 2, 0, 1, 1, 0}}};
    std::map<std::string, Kit> kits;
    for (std::size_t i = 0; i < 6; ++i) {
        Kit k;
        for (const auto& [n, v] : cols) k[n] = v[i];
        const std::array<I64, 4> orc = {750, 812, 1061, 812};
        for (std::size_t j = 0; j < 16; ++j) k["ray_" + std::to_string(j)] = race_keys()[i] == "orc" ? orc[j % 4] : 1000;
        kits[race_keys()[i]] = k;
    }
    return kits;
}
inline const std::vector<std::string>& kinds() {
    static const std::vector<std::string> k = {"hamlet", "village", "town", "city", "fortress"};
    return k;
}
inline const std::vector<Field>& tuning_fields() {
    static const std::vector<Field> f = [] {
        std::vector<Field> v;
        const std::array<I64, 5> rmin = {16, 25, 50, 90, 30}, rmax = {28, 46, 92, 140, 56}, sec = {0, 4, 4, 8, 4}, sq = {0, 12, 20, 30, 16},
                                 seat = {12, 16, 24, 32, 24};
        for (std::size_t i = 0; i < 5; ++i) v.push_back({"r_min_" + kinds()[i], 4, 200, rmin[i]});
        for (std::size_t i = 0; i < 5; ++i) v.push_back({"r_max_" + kinds()[i], 4, 200, rmax[i]});
        v.push_back({"area_m2", 1, 100, 8});
        v.push_back({"ray_cap", 1000, 1500, 1080});
        v.push_back({"gap_m", 2, 32, 4});
        v.push_back({"step_m", 4, 16, 8});
        for (std::size_t i = 0; i < 5; ++i) v.push_back({"sectors_" + kinds()[i], 0, 8, sec[i]});
        for (std::size_t i = 0; i < 5; ++i) v.push_back({"square_" + kinds()[i], 0, 60, sq[i]});
        for (std::size_t i = 0; i < 5; ++i) v.push_back({"seat_" + kinds()[i], 0, 60, seat[i]});
        for (const auto& [n, x] : std::vector<std::pair<std::string, I64>>{{"temple_m", 16}, {"guild_m", 12}, {"order_m", 16}, {"library_m", 12}})
            v.push_back({n, 6, 48, x});
        v.push_back({"slot_1", 100, 900, 250});
        v.push_back({"slot_2", 100, 900, 450});
        v.push_back({"slot_3", 100, 900, 650});
        v.push_back({"wall_m", 1, 8, 3});
        v.push_back({"ring_min_m", 0, 200, 30});
        v.push_back({"grid_min_run", 2, 40, 4});
        v.push_back({"reach_m", 0, 200, 64});
        const std::array<I64, 11> hw = {1400, 2000, 2850, 4000, 5650, 8000, 11300, 16000, 22650, 32000, 32000};
        for (std::size_t i = 0; i < 11; ++i) v.push_back({"river_hw_" + std::to_string(i + 1), 0, 32000, hw[i]});
        const std::array<I64, 3> dy = {100, 500, 1500};
        for (std::size_t i = 0; i < 3; ++i) v.push_back({"decay_years_" + std::to_string(i + 1), 0, 100000, dy[i]});
        const std::array<I64, 4> di = {1000, 500, 0, 0}, dout = {1000, 700, 300, 0};
        for (std::size_t i = 0; i < 4; ++i) v.push_back({"decay_inner_" + std::to_string(i + 1), 0, 1000, di[i]});
        for (std::size_t i = 0; i < 4; ++i) v.push_back({"decay_outer_" + std::to_string(i + 1), 0, 1000, dout[i]});
        v.push_back({"floor_walled", 0, 1, 1});
        const std::array<I64, 5> gmin = {0, 2, 3, 4, 2};   // r3: 8.1
        for (std::size_t i = 0; i < 5; ++i) v.push_back({"gates_min_" + kinds()[i], 0, 8, gmin[i]});
        v.push_back({"river_step_mm", 0, 100000, 5000});
        v.push_back({"turn_mm", 0, 10000, 85});
        v.push_back({"straight_m", 0, 64, 24});
        v.push_back({"spike", 0, 2000, 1350});   // 0, or 1000 to 2000
        v.push_back({"grid_river_stop", 0, 1, 1});
        v.push_back({"landmark_search", 0, 1, 1});
        return v;
    }();
    return f;
}
using Tuning = std::map<std::string, I64>;
inline Tuning shipped_tuning() {
    Tuning t;
    for (const Field& f : tuning_fields()) t[f.name] = f.value;
    return t;
}
// 16 (r3): the 74 fields of 15 and the four counters (`plans.floor_applied` is the counter, `plans.floor_walled` the
// field): 78 keys in key order.
inline std::vector<std::string> meta_keys() {
    std::set<std::string> s;
    for (const Field& f : tuning_fields()) s.insert("plans." + f.name);
    for (const char* c : {"empty", "landmarks_unplaced", "floor_applied", "rays_cut"}) s.insert(std::string("plans.") + c);
    return {s.begin(), s.end()};
}
inline std::string plans_order(const Tuning& t) {
    std::vector<std::string> out;
    for (const std::string& k : kinds()) {
        if (t.at("r_min_" + k) > t.at("r_max_" + k)) out.push_back("plans: r_min_" + k + " is above r_max_" + k);
    }
    if (!(t.at("slot_1") < t.at("slot_2") && t.at("slot_2") < t.at("slot_3"))) out.push_back("plans: slots are not ascending");
    if (!(t.at("decay_years_1") < t.at("decay_years_2") && t.at("decay_years_2") < t.at("decay_years_3")))
        out.push_back("plans: decay years are not ascending");
    for (int i = 1; i < 11; ++i) {
        if (t.at("river_hw_" + std::to_string(i)) > t.at("river_hw_" + std::to_string(i + 1))) {
            out.push_back("plans: river half widths descend");
            break;
        }
    }
    std::string s;
    for (std::size_t i = 0; i < out.size(); ++i) s += (i ? "; " : "") + out[i];
    return s;
}
// A fixture file of 27.4 (`name = value` lines; header lines and comments skipped).
inline std::map<std::string, I64> read_ints(const std::string& path) {
    std::map<std::string, I64> m;
    for (const std::string& l : file_lines(path)) {
        const std::size_t eq = l.find(" = ");
        if (l.empty() || l[0] == '#' || l[0] == '[' || eq == std::string::npos) continue;
        const std::string v = l.substr(eq + 3);
        if (v.empty() || v[0] == '"') continue;
        m[l.substr(0, eq)] = std::stoll(v);
    }
    return m;
}
inline std::string fixture_dir(const std::string& name) { return source_path("worldgen/tests/data/plans/" + name); }

// --- the golden file ---------------------------------------------------------------------------------------------------
inline std::vector<std::string> golden_lines() {
    std::vector<std::string> L;
    for (const std::string& l : file_lines(source_path("worldgen/tests/golden/p6-08-plans.txt"))) {
        if (!l.empty() && l[0] != '#') L.push_back(l);
    }
    return L;
}
inline std::vector<std::string> golden_with(const std::string& prefix) {
    static const std::vector<std::string> all = golden_lines();
    std::vector<std::string> out;
    for (const std::string& l : all) {
        if (l.rfind(prefix, 0) == 0) out.push_back(l);
    }
    return out;
}
inline std::vector<std::string> identity_lines() {
    std::vector<std::string> L;
    for (const std::string& l : file_lines(source_path("worldgen/tests/golden/p6-08-identity.txt"))) {
        if (!l.empty() && l[0] != '#') L.push_back(l);
    }
    return L;
}

// --- the vector and example lines of the golden file (the reference's vector_lines and example_lines) -------------------
inline std::vector<std::string> vector_lines() {
    std::vector<std::string> L;
    for (const auto& [a, n] : std::vector<std::pair<I64, I64>>{{5, 2},     {-5, 2},     {3, 2},       {-3, 2},       {1, 2},
                                                                {-1, 2},    {7, 4},      {-7, 4},      {11760, 1024}, {-28380, 1024},
                                                                {512, 1024}, {-512, 1024}, {1536, 1024}, {-1536, 1024}, {0, 7}})
        L.push_back("rnd " + d(a) + " " + d(n) + " " + d(rnd(a, n)));
    for (const I64 r : {0, 1, 2, 3, 8, 30, -8, -30, 46, 151, -151}) {
        for (I64 k = 0; k < 16; ++k) {
            const Pt o = off(r, k);
            L.push_back("off " + d(r) + " " + d(k) + " " + d(o.first) + " " + d(o.second));
        }
    }
    for (const Pt v : std::vector<Pt>{{1, 0},  {0, 1},    {-1, 0},  {0, -1}, {-40, 0}, {40, 0},  {392, -946}, {1, -2}, {2, -1},
                                      {1, 1},  {-1, -1},  {5, 12},  {-5, 12}, {100, 41}, {3, 7}, {-7, -3},   {946, 392}})
        L.push_back("bearing " + d(v.first) + " " + d(v.second) + " " + d(bearing(v)));
    struct RV {
        Pt P, A, B;
        I64 hw;
    };
    for (const RV& x : std::vector<RV>{{{0, 0}, {0, 0}, {16, 0}, 1400},     {{8, 1}, {0, 0}, {16, 0}, 1400},   {{8, 2}, {0, 0}, {16, 0}, 1400},
                                       {{-1, 1}, {0, 0}, {16, 0}, 1400},    {{-1, 1}, {0, 0}, {16, 0}, 1415},  {{17, 1}, {0, 0}, {16, 0}, 1414},
                                       {{17, 1}, {0, 0}, {16, 0}, 1415},    {{48, 0}, {0, 0}, {0, 0}, 32000},  {{32, 0}, {0, 0}, {0, 0}, 32000},
                                       {{33, 0}, {0, 0}, {0, 0}, 32000},    {{8, 8}, {0, 0}, {16, 16}, 0},     {{9, 8}, {0, 0}, {16, 16}, 707},
                                       {{9, 8}, {0, 0}, {16, 16}, 708},     {{40, 30}, {8, 8}, {24, 24}, 16000}})
        L.push_back("river " + d(x.P.first) + " " + d(x.P.second) + " " + d(x.A.first) + " " + d(x.A.second) + " " + d(x.B.first) + " " +
                    d(x.B.second) + " " + d(x.hw) + " " + d(river_channel(x.P, x.A, x.B, x.hw) ? 1 : 0));
    for (const std::vector<Pt>& p : std::vector<std::vector<Pt>>{{{-3, 5}, {4, 5}}, {}, {{0, 0}}, {{63, -64}}, {{64, -65}},
                                                                 {{0, 0}, {8, 0}, {8, 8}, {-120, 300}}, {{1000, -1000}, {1000, -1000}}})
        L.push_back("blob " + pts_text(p) + " " + hex(encode_points(p)));
    for (const std::string b : {"0205", "02050a0e0000", "01800000", "0100", "00", "0180", "0280010000"}) {
        const auto r = decode_points(unhex(b));
        L.push_back("unblob " + b + " " + (r ? pts_text(*r) : std::string("refused")));
    }
    using Sh = std::vector<std::pair<I64, I64>>;
    for (const auto& [sh, n] : std::vector<std::pair<Sh, I64>>{{{{5, 610}, {1, 390}}, 4},           {{{1, 500}, {2, 500}}, 4},
                                                               {{{3, 334}, {1, 333}, {2, 333}}, 4}, {{{2, 1000}}, 8},
                                                               {{{4, 400}, {1, 300}, {6, 300}}, 8}, {{{1, 250}, {2, 250}, {3, 250}, {4, 250}}, 8},
                                                               {{{1, 600}, {2, 200}}, 4}}) {
        std::string a, b;
        for (std::size_t i = 0; i < sh.size(); ++i) a += (i ? "," : "") + d(sh[i].first) + ":" + d(sh[i].second);
        const auto r = sector_races(sh, n);
        for (std::size_t i = 0; i < r.size(); ++i) b += (i ? "," : "") + d(r[i]);
        L.push_back("sectors " + a + " " + d(n) + " " + b);
    }
    for (const I64 age : {0, 99, 100, 499, 500, 1499, 1500, 5999}) L.push_back("decay " + d(age) + " " + d(decay_band(100, 500, 1500, age)));
    for (const std::vector<Pt>& p : std::vector<std::vector<Pt>>{{{0, 0}, {5, 0}}, {{0, 0}, {3, 7}}, {{0, 0}, {0, 0}, {2, -2}}, {{4, 4}, {-4, 4}, {-4, -4}}}) {
        const Sampled s = samples(p);
        std::string ix;
        for (std::size_t i = 0; i < s.idx.size(); ++i) ix += (i ? "," : "") + d(static_cast<I64>(s.idx[i]));
        L.push_back("samples " + pts_text(p) + " " + pts_text(s.s) + " | " + ix);
    }
    for (const Pt ab : std::vector<Pt>{{0, 0}, {0, 8}, {0, 9}, {15, 0}, {3, 12}, {12, 3}, {4, 13}})
        L.push_back("dist16 " + d(ab.first) + " " + d(ab.second) + " " + d(dist16(ab.first, ab.second)));
    {
        const std::vector<Pt> seg = {{0, 0}, {10, 0}}, sq = {{4, 4}, {-4, 4}, {-4, -4}, {4, -4}}, one = {{0, 0}};
        struct NV {
            const std::vector<Pt>* Q;
            Pt P;
            int cl;
        };
        for (const NV& x : std::vector<NV>{{&seg, {5, 1}, 0}, {&seg, {5, 2}, 0}, {&seg, {11, 1}, 0}, {&seg, {12, 0}, 0}, {&sq, {0, 0}, 1},
                                           {&sq, {5, 0}, 1},  {&sq, {3, 0}, 1},  {&sq, {2, 0}, 1},   {&one, {1, 1}, 0}})
            L.push_back("near " + pts_text(*x.Q) + " " + d(x.P.first) + "," + d(x.P.second) + " " + d(x.cl) + " " +
                        d(near_boundary(*x.Q, x.P, x.cl == 1) ? 1 : 0));
    }
    {
        const auto rep16 = [](std::vector<I64> head, I64 v) {
            while (head.size() < 16) head.push_back(v);
            return head;
        };
        std::vector<I64> m9 = rep16({}, 46);
        m9[8] = 20;
        m9[10] = 22;
        std::vector<I64> alt;
        for (int i = 0; i < 8; ++i) {
            alt.push_back(10);
            alt.push_back(2);
        }
        for (const auto& [wv, sp] : std::vector<std::pair<std::vector<I64>, I64>>{
                 {rep16({}, 46), 1350}, {rep16({44, 30, 46}, 46), 1350}, {m9, 1350}, {rep16({16, 16, 16, 4, 16, 4}, 16), 1350},
                 {rep16({40, 0, 40}, 40), 1000}, {rep16({40, 0, 40}, 40), 2000}, {rep16({40, 0, 40}, 40), 0}, {alt, 1350},
                 {std::vector<I64>{40, 0, 0, 0, 0, 0, 0, 0, 40, 0, 0, 0, 0, 0, 0, 0}, 1350}, {std::vector<I64>{40, 4, 0, 0, 0, 0, 0, 0, 40, 0, 0, 0, 0, 0, 0, 0}, 1350},
                 {std::vector<I64>{30, 30, 0, 30, 0, 30, 0, 30, 30, 0, 30, 0, 30, 0, 30, 30}, 1350}}) {
            std::string a, b;
            const auto r = spikes(wv, sp);
            for (std::size_t i = 0; i < 16; ++i) {
                a += (i ? " " : "") + d(wv[i]);
                b += (i ? " " : "") + d(r[i]);
            }
            L.push_back("spike " + d(sp) + " " + a + " | " + b);
        }
        const std::vector<I64> full(16, 46);
        const std::vector<bool> alldry(16, true), nodry(16, false);
        std::vector<bool> no12(16, true);
        no12[12] = false;
        std::vector<I64> r1113(16, 46);
        r1113[11] = 40;
        r1113[13] = 44;
        std::vector<I64> half(16, 46);
        for (std::size_t i = 0; i < 8; ++i) half[i] = 0;
        struct FV {
            std::vector<I64> entry, b;
            std::vector<bool> dry;
            std::vector<I64> r;
            I64 k0, gm;
        };
        for (const FV& x : std::vector<FV>{{{4}, full, alldry, full, 4, 2},
                                           {{4}, full, alldry, full, 4, 3},
                                           {{}, full, alldry, full, 5, 4},
                                           {{4}, full, no12, r1113, 4, 2},
                                           {{0, 8}, full, alldry, full, 0, 0},
                                           {{2}, half, alldry, full, 2, 4},
                                           {{}, full, nodry, full, 0, 3},
                                           {{}, full, alldry, full, 0, 16}}) {
            std::string en, dr, rr, out;
            for (std::size_t i = 0; i < x.entry.size(); ++i) en += (i ? "," : "") + d(x.entry[i]);
            for (std::size_t i = 0; i < 16; ++i) {
                dr += x.dry[i] ? "1" : "0";
                rr += (i ? " " : "") + d(x.r[i]);
            }
            const auto fg = field_gate_rays(x.entry, x.b, x.dry, x.r, x.k0, x.gm);
            for (std::size_t i = 0; i < fg.size(); ++i) out += (i ? "," : "") + d(fg[i]);
            L.push_back("fieldgates " + (en.empty() ? std::string("-") : en) + " k0 " + d(x.k0) + " min " + d(x.gm) + " dry " + dr + " b0 " +
                        d(x.b[0]) + " r " + rr + " | " + (out.empty() ? std::string("-") : out));
        }
    }
    for (const U64 seed : {U64{0}, U64{42}}) {
        for (const U64 s : {U64{1}, U64{7}, U64{100}}) {
            for (const U64 k : {U64{0}, U64{1}, U64{15}})
                L.push_back("draw " + d(static_cast<I64>(seed)) + " " + d(static_cast<I64>(s)) + " " + d(static_cast<I64>(k)) + " " +
                            std::to_string(worldgen::history::draw(worldgen::stream_key(seed, "derive.plans.shape"), s, k, 0, 0)));
            L.push_back("layout_seed " + d(static_cast<I64>(seed)) + " " + d(static_cast<I64>(s)) + " " +
                        d(static_cast<I64>(worldgen::history::draw(worldgen::stream_key(seed, "derive.plans.layout"), 0, s, 0, 0))));
        }
    }
    return L;
}
inline std::vector<std::string> example_lines() {
    std::vector<std::string> L;
    const I64 q = isqrt(900 * 8 * 1000 / 3142);
    const I64 R0 = std::min(std::max(q, I64{25}), I64{46});
    L.push_back("example26 R0 " + d(R0) + " isqrt " + d(q) + " R " + d(R0) + " Rcap " + d(R0 * 1080 / 1000));
    const I64 j = 40, f = std::min(std::max(1000 + j, I64{100}), I64{1080});
    const Pt o = off(30, 1);
    L.push_back("example26 ray1 j " + d(j) + " f " + d(f) + " R1 " + d((46 * f / 1000) / 2 * 2) + " off30 " + d(o.first) + " " + d(o.second));
    const Tuning t = shipped_tuning();
    {
        std::vector<I64> w = {44, 30, 46, 46, 46, 46, 46, 46, 20, 46, 22, 46, 46, 46, 46, 46};
        const auto rr = spikes(w, t.at("spike"));
        L.push_back("example26 spike r1 " + d(rr[1]) + " r9 " + d(rr[9]));
        std::vector<bool> dry(16, true);
        dry[12] = false;
        std::vector<I64> rg(16, 46);
        rg[11] = 40;
        rg[13] = 44;
        const auto fg = field_gate_rays({4}, std::vector<I64>(16, 46), dry, rg, 4, t.at("gates_min_village"));
        std::string s;
        for (std::size_t i = 0; i < fg.size(); ++i) s += (i ? "," : "") + d(fg[i]);
        L.push_back("example26 fieldgate " + s);
    }
    const Pt P = {40, 0};
    const int ks = bearing(sub({0, 0}, P));
    std::vector<Pt> c;
    for (const int kk : {ks, ks - 1, ks + 1}) c.push_back(add(P, off(8, kk)));
    L.push_back("example26 street kstar " + d(ks) + " cands " + d(c[0].first) + "," + d(c[0].second) + " " + d(c[1].first) + "," + d(c[1].second) + " " +
                d(c[2].first) + "," + d(c[2].second) + " progress " + d(norm2(P) - 64 / 4) + " dists " + d(norm2(c[0])) + " " + d(norm2(c[1])) + " " +
                d(norm2(c[2])));
    const std::array<I64, 3> dh = {400, 150, 150};
    std::array<I64, 3> keys{};
    for (std::size_t i = 0; i < 3; ++i) keys[i] = dh[i] + t.at("turn_mm") * dist16(bearing(sub(c[i], P)), 12);
    std::size_t best = 0;
    for (std::size_t i = 1; i < 3; ++i) {
        if (keys[i] < keys[best]) best = i;
    }
    L.push_back("example26 street keys " + d(keys[0]) + " " + d(keys[1]) + " " + d(keys[2]) + " P1 " + d(c[best].first) + "," + d(c[best].second));
    L.push_back("example26 straight " + d(norm2({24, 0})) + " " + d(t.at("straight_m") * t.at("straight_m")));
    L.push_back("example26 lane r0 " + d(((44 - t.at("wall_m") - 4) / 2) * 2) + " ring " + d((44 * 500 / 1000) / 2 * 2));
    const auto sr = sector_races({{5, 610}, {1, 390}}, 4);
    L.push_back("example26 sectors " + d(sr[0]) + "," + d(sr[1]) + "," + d(sr[2]) + "," + d(sr[3]));
    L.push_back("example26 blob " + hex(encode_points({{-3, 5}, {4, 5}})));
    return L;
}

// --- `hash --detail` of a table (P0-04): integers, text and blobs -----------------------------------------------------
using Cell = worldgen::db::ColumnValue;
inline std::string table_hash(const std::vector<std::vector<Cell>>& rows, std::size_t ncols) {
    Bytes b;
    const auto put = [&b](U64 v, int n) {
        for (int i = 0; i < n; ++i) b.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xFFU));
    };
    put(ncols, 8);
    for (const auto& r : rows) {
        for (const Cell& c : r) {
            if (c.type == worldgen::db::ValueType::null) {
                b.push_back(0);
            } else if (c.type == worldgen::db::ValueType::integer) {
                b.push_back(1);
                put(static_cast<U64>(c.integer), 8);
            } else {
                b.push_back(c.type == worldgen::db::ValueType::text ? 3 : 4);
                put(c.bytes.size(), 8);
                b.insert(b.end(), c.bytes.begin(), c.bytes.end());
            }
        }
    }
    return worldgen::sha256_hex(std::span<const std::uint8_t>(b));
}

// --- a stored world: the plan tables and the inputs of the independent scans of 24 -------------------------------------
struct Part {
    I64 plan, seq, kind, use, race, width, ref;
    Bytes blob;
    std::vector<Pt> pts;
};
struct World {
    std::string path;
    I64 n = 0, E = 6000;
    std::vector<std::string> stages;
    std::map<std::string, std::string> meta;
    std::vector<I64> elev, water, river, flow;
    std::vector<I64> region;   // P6-08c r5: the `region` layer (10.16.2 test 2)
    std::vector<std::vector<Cell>> kit_rows, plan_rows, part_rows;
    std::vector<Part> parts;
    std::map<I64, std::vector<std::pair<I64, I64>>> census_kind;   // settlement -> (year, kind) ascending
    std::map<I64, std::vector<std::pair<I64, I64>>> census_pop;    // settlement -> (year, pop) ascending (P6-08c r4 10.14)
    std::vector<std::array<I64, 10>> settlements;   // id x y founder_civ founded_year owner kind pop ruined(-1) ending
    std::vector<std::array<I64, 5>> sites;          // id kind x y settlement (both tables)
    std::map<std::string, I64> race_ids;            // key -> id
    [[nodiscard]] std::vector<const Part*> parts_of(I64 plan) const {
        std::vector<const Part*> out;
        for (const Part& p : parts) {
            if (p.plan == plan) out.push_back(&p);
        }
        return out;
    }
};
inline World load_world(const std::string& path) {
    namespace dt = p603_f::detail;
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE_MESSAGE(opened.ok(), "cannot open " << path);
    const worldgen::db::WorldReader& r = opened.value();
    World w;
    w.path = path;
    w.n = static_cast<I64>(r.map_size());
    w.stages = r.stages();
    for (const auto& m : r.meta_entries()) w.meta[m.key] = m.value;
    if (w.meta.count("history_end_year") != 0U) w.E = std::stoll(w.meta["history_end_year"]);
    w.elev = dt::layer_ints(r, "elevation");
    w.water = dt::layer_ints(r, "water");
    w.river = dt::layer_ints(r, "river");
    w.flow = dt::layer_ints(r, "flow_dir");
    w.region = dt::layer_ints(r, "region");
    if (dt::has_table(r, "settlement_census")) {
        for (const auto& c : dt::rows(r, "settlement_census")) {
            w.census_kind[dt::I(c, 0)].emplace_back(dt::I(c, 1), dt::I(c, 3));
            w.census_pop[dt::I(c, 0)].emplace_back(dt::I(c, 1), dt::I(c, 5));
        }
    }
    for (const auto& c : dt::rows(r, "settlement")) {   // id name x y region founder_civ founded_year founding_event owner kind status pop ruined_year ruin_event ending
        const auto ry = dt::On(c, 12);
        w.settlements.push_back({dt::I(c, 0), dt::I(c, 2), dt::I(c, 3), dt::I(c, 5), dt::I(c, 6), dt::I(c, 8), dt::I(c, 9), dt::I(c, 11), ry ? *ry : -1, dt::I(c, 14)});
    }
    for (const auto& c : dt::rows(r, "site")) w.sites.push_back({dt::I(c, 0), dt::I(c, 2), dt::I(c, 4), dt::I(c, 5), dt::I(c, 6)});
    if (dt::has_table(r, "derived_site")) {
        for (const auto& c : dt::rows(r, "derived_site")) w.sites.push_back({dt::I(c, 0), dt::I(c, 1), dt::I(c, 3), dt::I(c, 4), dt::I(c, 5)});
    }
    for (const auto& c : dt::rows(r, "race")) w.race_ids[c[1].bytes] = dt::I(c, 0);
    if (dt::has_table(r, "site_plan")) {
        w.kit_rows = dt::rows(r, "plan_kit");
        w.plan_rows = dt::rows(r, "site_plan");
        w.part_rows = dt::rows(r, "plan_part");
        for (const auto& c : w.part_rows) {
            Part p{dt::I(c, 0), dt::I(c, 1), dt::I(c, 2), dt::I(c, 3), dt::I(c, 4), dt::I(c, 5), dt::I(c, 6), dt::B(c, 7), {}};
            const auto pts = decode_points(p.blob);
            if (pts) p.pts = *pts;
            w.parts.push_back(std::move(p));
        }
    }
    return w;
}

// The ground of 6 on a stored world.
struct Ground {
    const World& w;
    Tuning t;
    [[nodiscard]] I64 cell(I64 x, I64 y, const std::vector<I64>& L) const {
        x = std::clamp<I64>(x, 0, w.n - 1);
        y = std::clamp<I64>(y, 0, w.n - 1);
        return L[static_cast<std::size_t>(y * w.n + x)];
    }
    [[nodiscard]] bool open_water(I64 X, I64 Y) const {
        if (X < 0 || Y < 0 || X > 16 * w.n - 1 || Y > 16 * w.n - 1) return true;   // the reference's in_map: M = 16 n - 1
        return cell(floordiv(X, 16), floordiv(Y, 16), w.water) >= 2;
    }
    [[nodiscard]] bool river(I64 X, I64 Y) const {
        static const std::array<Pt, 8> D8 = {Pt{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};
        const I64 px = floordiv(X, 16), py = floordiv(Y, 16);
        for (I64 cy = py - 3; cy <= py + 3; ++cy) {
            for (I64 cx = px - 3; cx <= px + 3; ++cx) {
                if (cx < 0 || cy < 0 || cx >= w.n || cy >= w.n || cell(cx, cy, w.water) != 1) continue;
                const Pt A = {16 * cx + 8, 16 * cy + 8};
                Pt B = A;
                const I64 f = cell(cx, cy, w.flow);
                if (f >= 0 && f < 8) {
                    const Pt s = D8[static_cast<std::size_t>(f)];
                    const I64 bx = cx + s.first, by = cy + s.second;
                    if (bx >= 0 && by >= 0 && bx < w.n && by < w.n) B = {16 * bx + 8, 16 * by + 8};
                }
                const I64 cls = std::clamp<I64>(cell(cx, cy, w.river), 1, 11);   // R-11
                if (river_channel({X, Y}, A, B, t.at("river_hw_" + std::to_string(cls)))) return true;
            }
        }
        return false;
    }
    [[nodiscard]] bool wet(I64 X, I64 Y) const { return open_water(X, Y) || river(X, Y); }
};

// The independent scans of 24 (r3a) on a stored world, with the tolerances of 2 (near: 1.5 m) and 24 invariant 3 (R-22:
// a sample fails only when none of its eight integer neighbours passes). r_k, b_k and W_k are recovered from the stored
// footprint and the stored kits (8: b_k from `above`, and `wall_inset` of the holder's kit when walled).
struct Scan {
    std::vector<std::string> hard;
};
template <class Bad>
inline bool tolerant_any(const Bad& bad, const std::vector<Pt>& S) {
    for (const Pt q : S) {
        if (!bad(q)) continue;
        bool rescued = false;
        for (I64 dx = -1; dx <= 1 && !rescued; ++dx) {
            for (I64 dy = -1; dy <= 1 && !rescued; ++dy) {
                if ((dx != 0 || dy != 0) && !bad({q.first + dx, q.second + dy})) rescued = true;
            }
        }
        if (!rescued) return true;
    }
    return false;
}
inline std::vector<Pt> plot_corners(Pt S, I64 h, I64 ax) {
    std::vector<Pt> out;
    for (const Pt ab : std::array<Pt, 4>{Pt{1, 1}, {1, -1}, {-1, -1}, {-1, 1}}) {
        const Pt u = off(ab.first * h, ax), v = off(ab.second * h, ax + 4);
        out.push_back({S.first + u.first + v.first, S.second + u.second + v.second});
    }
    return out;
}
// The rules P6-08b changes in invariants 5 and 9 (P6-08b 22): the defaults are P6-08's.
struct ScanRules {
    bool seat_slot_exempt = true;   // P6-08b 5.5: withdrawn when frontage is 1
    bool access_as_lane = false;    // P6-08b: an access lane (use 6) ends on its plot's edge, tested as a lane (B-22)
    I64 gate_shore = 16;            // P6-08b 4.2: gate_shore_m; above 16 the segment to it must also miss open water
    // P6-08c (p6_08c_checks.hpp): the build ring of a plan when `above` alone does not give it (10.2 (a) court by
    // population, (b) gate-only); sets b and returns true, or returns false for the rule above. Arcs (kind 5 use 7) are
    // tested like lanes in 5 (C-11), and a below square (10.2 (c)) is not held to 4's built test.
    std::function<bool(const std::vector<Cell>& row, const std::vector<const Part*>& parts, Pt C, const std::vector<I64>& r,
                       std::vector<I64>& b)>
        ring;
    bool arc_as_lane = false;
    bool below_square = false;
};
inline Scan scan_invariants(const World& w, const Tuning& t, const ScanRules& rules = {}) {
    Scan out;
    const Ground g{w, t};
    // 1: one plan per settlement that ever stood, in id order
    std::vector<I64> S;
    for (const auto& s : w.settlements) {
        if (s[4] <= w.E && (s[8] < 0 || s[4] < s[8])) S.push_back(s[0]);
    }
    if (w.plan_rows.size() != S.size()) out.hard.push_back("1: " + d(static_cast<I64>(w.plan_rows.size())) + " plans for " + d(static_cast<I64>(S.size())));
    for (std::size_t i = 0; i < std::min(S.size(), w.plan_rows.size()); ++i) {
        if (w.plan_rows[i][2].integer != S[i] || w.plan_rows[i][0].integer != static_cast<I64>(i + 1)) out.hard.push_back("1: p" + d(static_cast<I64>(i + 1)));
    }
    std::map<I64, const std::vector<Cell>*> kit_by_race;
    for (const auto& k : w.kit_rows) kit_by_race[k[0].integer] = &k;
    struct Fp {
        Pt O, C;
        std::vector<Pt> V;
        I64 id, sid, sliver;
    };
    std::vector<Fp> fps;
    for (const auto& row : w.plan_rows) {
        const I64 pid = row[0].integer;
        const auto ps = w.parts_of(pid);
        if (ps.empty()) continue;
        const Pt O = {16 * row[6].integer + 8, 16 * row[7].integer + 8};
        const Pt C = {row[9].integer, row[10].integer};
        const I64 k0 = row[12].integer;
        const bool walled = row[13].integer == 1;
        const std::vector<Pt>& V = ps[0]->pts;
        if (ps[0]->kind != 1 || V.size() != 16) {
            out.hard.push_back("p" + d(pid) + " footprint");
            continue;
        }
        fps.push_back({O, C, V, pid, row[2].integer, row.size() > 23U ? row[23].integer : 0});
        const auto kf = kit_by_race.find(row[3].integer), kw = kit_by_race.find(row[4].integer);
        if (kf == kit_by_race.end() || kw == kit_by_race.end()) {
            out.hard.push_back("p" + d(pid) + " kit missing");
            continue;
        }
        const I64 above = (*kf->second)[6].integer, ring = (*kf->second)[8].integer, inset = (*kw->second)[13].integer;
        std::vector<I64> r(16, -1), b(16, 0);
        std::vector<Pt> Wr(16);
        for (int k = 0; k < 16; ++k) {
            const auto ku = static_cast<std::size_t>(k);
            for (I64 x = 0; x <= 600; x += 2) {   // r_k is always even: an odd x could match first (integration)
                if (add(C, off(x, k)) == V[ku]) {
                    r[ku] = x;
                    break;
                }
            }
            if (r[ku] < 0) {
                out.hard.push_back("p" + d(pid) + " footprint vertex " + d(k) + " is no ray point");
                r[ku] = 0;
            }
            b[ku] = above == 1000 ? r[ku] : (r[ku] * above / 1000) / 2 * 2;
            if (walled) b[ku] = std::max<I64>(0, b[ku] - inset);
            Wr[ku] = add(C, off(b[ku], k));
        }
        if (rules.ring && rules.ring(row, ps, C, r, b)) {
            for (int k = 0; k < 16; ++k) Wr[static_cast<std::size_t>(k)] = add(C, off(b[static_cast<std::size_t>(k)], k));
        }
        const auto wet_at = [&](Pt q) { return g.wet(O.first + q.first, O.second + q.second); };
        const auto ow_at = [&](Pt q) { return g.open_water(O.first + q.first, O.second + q.second); };
        // reserved cells: every site with settlement != s but battlefields (the burial ground's first tomb is the plot's)
        std::set<Pt> reserved;
        for (const auto& s : w.sites) {
            if (s[1] != 11 && s[4] != row[2].integer) reserved.insert({s[2], s[3]});
        }
        struct St {
            std::vector<Pt> s;
            I64 width, use;
            const Part* p;
        };
        std::map<I64, St> streets;
        std::vector<const Part*> plots;
        for (const Part* p : ps) {
            const I64 kind = p->kind, use = p->use;
            // P6-08c r5 10.16.4: the link (street and bridges of use 8) is exempt, like a quay lead
            if (kind == 1 || kind == 2 || (kind == 6 && use != 8) || kind == 8 || (kind == 5 && use != 4 && use != 8) || (kind == 7 && use != 16)) {
                for (const Pt q : p->pts) {
                    if (!inside(V, C, q) && !near_boundary(V, q, true)) {
                        out.hard.push_back("4: p" + d(pid) + " part " + d(p->seq) + " point " + d(q.first) + "," + d(q.second) + " leaves the footprint");
                        break;
                    }
                }
            }
            bool below_sq = false;
            if (rules.below_square && kind == 7 && use == 10) {
                for (const Pt q : p->pts) below_sq = below_sq || !inside(Wr, C, q);
            }
            if (((kind == 5 && use != 4 && use != 8) || (kind == 6 && use != 8) || (kind == 7 && use == 10)) && !below_sq) {
                for (const Pt q : p->pts) {
                    if (!inside(Wr, C, q) && !near_boundary(Wr, q, true)) {
                        out.hard.push_back("4: p" + d(pid) + " part " + d(p->seq) + " point " + d(q.first) + "," + d(q.second) + " is not built");
                        break;
                    }
                }
            }
            if (kind == 3 && tolerant_any(wet_at, samples(p->pts).s)) out.hard.push_back("3: p" + d(pid) + " wall " + d(p->seq) + " on wet ground");
            if (kind == 6 && use == 5) out.hard.push_back("3: p" + d(pid) + " bridge " + d(p->seq) + " of a lane");
            if (kind == 7) plots.push_back(p);
            if (kind != 5) continue;
            const Sampled s5 = samples(p->pts);
            streets[p->seq] = {s5.s, p->width, use, p};
            if (use == 5) {
                if (tolerant_any(wet_at, s5.s)) out.hard.push_back("3: p" + d(pid) + " lane " + d(p->seq) + " on wet ground");
                continue;
            }
            if (tolerant_any(ow_at, s5.s)) out.hard.push_back("3: p" + d(pid) + " street " + d(p->seq) + " on open water");
            std::vector<std::pair<std::size_t, std::size_t>> spans;
            for (const Part* br : ps) {
                if (br->kind != 6 || br->pts.size() != 2) continue;
                std::size_t a = s5.s.size(), z = s5.s.size();
                for (std::size_t i = 0; i < s5.s.size(); ++i) {
                    if (s5.s[i] == br->pts[0] && a == s5.s.size()) a = i;
                    if (s5.s[i] == br->pts[1]) z = i;
                }
                if (a < s5.s.size() && z < s5.s.size()) spans.push_back({a, z});
            }
            for (std::size_t i = 0; i < s5.s.size(); ++i) {
                const I64 X = O.first + s5.s[i].first, Y = O.second + s5.s[i].second;
                if (!g.open_water(X, Y) && g.river(X, Y)) {
                    bool covered = false;
                    for (const auto& [a, z] : spans) covered = covered || (a <= i && i <= z);
                    if (!covered) {
                        out.hard.push_back("3: p" + d(pid) + " street " + d(p->seq) + " on a river without a bridge");
                        break;
                    }
                }
            }
        }
        // 3 and 5 on the raster points of plots (10): wet, reserved, overlap; R-20: the burial ground is exempt
        I64 maxr = 0;
        for (const I64 x : r) maxr = std::max(maxr, x);
        const I64 M2 = (maxr + 8) / 2;
        std::map<const Part*, std::vector<Pt>> raster;
        for (I64 j = -M2; j <= M2; ++j) {
            for (I64 i = -M2; i <= M2; ++i) {
                const Pt q = {C.first + 2 * i, C.second + 2 * j};
                std::vector<const Part*> holders;
                for (const Part* pp : plots) {
                    if (in_plot(pp->pts, q)) holders.push_back(pp);
                }
                if (holders.empty()) continue;
                const I64 X = O.first + q.first, Y = O.second + q.second;
                I64 non_burial = 0;
                for (const Part* pp : holders) {
                    raster[pp].push_back(q);
                    if (pp->use == 16) continue;
                    ++non_burial;
                    if (g.wet(X, Y)) out.hard.push_back("3: p" + d(pid) + " plot " + d(pp->use) + " wet");
                    if (reserved.count({floordiv(X, 16), floordiv(Y, 16)}) != 0U) out.hard.push_back("5: p" + d(pid) + " plot " + d(pp->use) + " on a reserved cell");
                }
                if (non_burial >= 2) out.hard.push_back("5: p" + d(pid) + " plots overlap");
            }
        }
        // 5 (R-25): a plot's raster points are not marked by a street of 9.1 or the ring; no grid or lane sample lies
        // inside a plot farther than 1.5 m from its edge. Exempt: the square, a seat at the square's slot, the burial ground.
        for (const Part* pp : plots) {
            if (pp->use == 16 || pp->use == 10) continue;
            if (pp->use == 11 && rules.seat_slot_exempt) {
                I64 sx = 0, sy = 0;
                for (const Pt q : pp->pts) {
                    sx += q.first;
                    sy += q.second;
                }
                bool slot = false;
                if (sx == 4 * C.first && sy == 4 * C.second) {
                    for (I64 h = 3; h < 40 && !slot; ++h) slot = plot_corners(C, h, k0) == pp->pts;
                }
                if (slot) continue;
            }
            const auto& rp = raster[pp];
            if (rp.empty()) continue;
            for (const auto& [seq, st] : streets) {
                bool hit = false;
                if (st.use == 3 || st.use == 5 || (rules.access_as_lane && st.use == 6) || (rules.arc_as_lane && st.use == 7)) {
                    for (const Pt q : st.s) {
                        if (in_plot(pp->pts, q) && !near_boundary(pp->pts, q, true)) {
                            hit = true;
                            break;
                        }
                    }
                } else {
                    // Only street samples within width / 2 of the raster's bounding box can reach a raster point: the
                    // others are left out before the pairwise test (the same result; P6-08 27.1 at 2048 spent its hour here).
                    I64 x0 = rp[0].first, x1 = x0, y0 = rp[0].second, y1 = y0;
                    for (const Pt a : rp) {
                        x0 = std::min(x0, a.first);
                        x1 = std::max(x1, a.first);
                        y0 = std::min(y0, a.second);
                        y1 = std::max(y1, a.second);
                    }
                    const I64 aw = st.width < 0 ? -st.width : st.width;
                    const auto near_box = [&](Pt q) {
                        const I64 ox = std::max<I64>({0, x0 - q.first, q.first - x1}), oy = std::max<I64>({0, y0 - q.second, q.second - y1});
                        return 2 * ox <= aw && 2 * oy <= aw;
                    };
                    for (const Pt q : st.s) {
                        if (!near_box(q)) continue;
                        for (const Pt a : rp) {
                            if (4 * norm2(sub(q, a)) <= st.width * st.width) {
                                hit = true;
                                break;
                            }
                        }
                        if (hit) break;
                    }
                }
                if (hit) out.hard.push_back("5: p" + d(pid) + " plot " + d(pp->use) + " meets street " + d(seq) + " (use " + d(st.use) + ")");
            }
        }
        // 6: across
        I64 kind = 1;
        for (const auto& s : w.settlements) {
            if (s[0] != row[2].integer) continue;
            kind = s[6];
            if (s[8] >= 0) {   // a ruin keeps the kind of its last census before the ruin (reference: Pre.kind)
                const auto it = w.census_kind.find(s[0]);
                if (it != w.census_kind.end()) {
                    for (const auto& [yr, kd] : it->second) {
                        if (yr < s[8]) kind = kd;
                    }
                }
            }
        }
        const std::string kn = kinds()[static_cast<std::size_t>(std::clamp<I64>(kind, 1, 5) - 1)];
        I64 across = 0;
        for (std::size_t k = 0; k < 8; ++k) across = std::max(across, r[k] + r[k + 8]);
        if (across > 2 * t.at("r_max_" + kn) * t.at("ray_cap") / 1000) out.hard.push_back("6: p" + d(pid) + " across");
        // 8: lanes at least two steps long, and joined in a kit with a ring
        for (const auto& [seq, st] : streets) {
            if (st.use != 5) continue;
            const auto& pts = st.p->pts;
            if (norm2(sub(pts.back(), pts.front())) < 4 * t.at("step_m") * t.at("step_m")) out.hard.push_back("8: p" + d(pid) + " lane " + d(seq) + " is short");
            if (ring > 0) {
                bool joined = false;
                for (const auto& [s2, st2] : streets) {
                    if (s2 >= seq) continue;
                    for (const Pt q : st2.s) joined = joined || 4 * norm2(sub(pts.back(), q)) <= (st2.width + 3) * (st2.width + 3);
                }
                if (!joined) out.hard.push_back("8: p" + d(pid) + " lane " + d(seq) + " ends blind");
            }
        }
        // 9: gates: the middle of a gate part is W_k; no two on one ray; fewer than gates_min only with no free ray
        std::vector<Pt> mids;
        for (const Part* p : ps) {
            if (p->kind == 4 && p->pts.size() == 2)
                mids.push_back({floordiv(p->pts[0].first + p->pts[1].first, 2), floordiv(p->pts[0].second + p->pts[1].second, 2)});
        }
        const std::set<Pt> mid_set(mids.begin(), mids.end());
        const auto at_c = static_cast<std::size_t>(std::count(mids.begin(), mids.end(), C));   // R-30: b_k 0 puts W_k at C
        if (mid_set.size() + (at_c > 1 ? at_c - 1 : 0) != mids.size()) out.hard.push_back("9: p" + d(pid) + " two gates share a ray");
        if (static_cast<I64>(mids.size()) < t.at("gates_min_" + kn)) {
            for (std::size_t k = 0; k < 16; ++k) {
                const Pt shore = add(C, off(b[k] + rules.gate_shore, static_cast<I64>(k)));   // L-P19: dry land beyond the build ring
                bool seg_wet = false;
                if (rules.gate_shore > 16) {
                    for (const Pt q : samples({Wr[k], shore}).s) seg_wet = seg_wet || g.open_water(O.first + q.first, O.second + q.second);
                }
                if (b[k] > 0 && mid_set.count(Wr[k]) == 0U && !g.wet(O.first + Wr[k].first, O.second + Wr[k].second) &&
                    !g.open_water(O.first + shore.first, O.second + shore.second) && !seg_wet) {
                    out.hard.push_back("9: p" + d(pid) + " has " + d(static_cast<I64>(mids.size())) + " gates and a free ray " + d(static_cast<I64>(k)));
                    break;
                }
            }
        }
    }
    // 2: footprint vertices lie on their own side of every neighbour's bisector strip; P6-08c r5 (10.16.4) amends it: a plan
    // with sliver 3, or 4 when sliver_old_ruins is 1, may overlap an old ruin (ruined in or before its founding year)
    std::map<I64, std::pair<I64, I64>> founded_ruined;
    for (const auto& s : w.settlements) founded_ruined[s[0]] = {s[4], s[8]};
    const I64 old_ruins = w.meta.count("plans.sliver_old_ruins") != 0U ? std::stoll(w.meta.at("plans.sliver_old_ruins")) : 0;
    for (const Fp& a : fps) {
        const bool relaxed = a.sliver == 3 || (a.sliver == 4 && old_ruins == 1);
        for (const Fp& b : fps) {
            if (a.id == b.id) continue;
            const I64 ruined = founded_ruined[b.sid].second;
            if (relaxed && ruined >= 0 && ruined <= founded_ruined[a.sid].first) continue;
            const I64 D = isqrt(norm2(sub(a.O, b.O)));
            for (const Pt v : a.V) {
                const Pt P = add(a.O, v);
                if (norm2(sub(P, b.O)) - norm2(sub(P, a.O)) < t.at("gap_m") * D) {
                    out.hard.push_back("2: p" + d(a.id) + " vertex too near p" + d(b.id));
                    break;
                }
            }
        }
    }
    return out;
}

}  // namespace p608_f
