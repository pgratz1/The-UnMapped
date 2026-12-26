#pragma once

// P6-07a rock character (docs/specs/p6-07a-rock-character.md r1): the C++ port of the test writer's reference
// worldgen/tests/reference/p6_07a_rock_reference.py. Written from the spec and the reference, never from the engine's
// code. It uses only library API that exists before P6-07a (the world reader, hash_at3, stream_key, sha256), so it
// compiles and runs before integration: the golden test compares it with the golden file now (on 0.52.0 worlds, whose
// layers elevation, water and ore are the stage's exact input), and after integration the stored layer and rows are
// compared with it.
//
// Contents (spec sections): the tuning of 8 (fields, shipped values, fixtures, rock_shares), the field of 5 (s(t), warp,
// sites, the raw field with injected node values and sites, the whole-map field, the speckle pass), the counts of 6.1,
// mid-ranks (6.2), weights and pick (6.3), the draws (6.4) and the floor (7) with an injected draw hash, the meta keys
// (9.3), the reader checks RK0 to RK6 on a model world (11), the [rock] lines (13), the composites' tint (14.2), the
// invariants of 16, the hand grids (worldgen/tests/data/rock/grids.txt) and the golden's line makers. Readings R-n:
// docs/reviews/p6-07a-tests-notes.md.

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <functional>
#include <map>
#include <numeric>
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

namespace p607a_f {

using I64 = std::int64_t;
using U64 = std::uint64_t;
using Tuning = std::map<std::string, I64>;
using Row = std::array<I64, 10>;   // id, site_x, site_y, cells, land_cells, rock_cells, character, rock_type, density, joint
inline std::size_t sz(I64 x) { return static_cast<std::size_t>(x); }
inline std::string d(I64 x) { return std::to_string(x); }
inline std::string u(U64 x) { return std::to_string(x); }

inline constexpr const char* VERSION = "0.62.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)   // P6-08c (P6-08b: 0.55.0)
inline constexpr I64 SCHEMA = 37;   // P6-09a 10 (L-A2)   // P6-09 17 (P6-08d: 34)   // P6-08d 11 (P6-08a: 33)
inline constexpr const char* REPORT_HEADER = "# worldgen report v22";
inline constexpr I64 STREAM_COUNT = 168;
inline constexpr I64 LAYER_ID = 20;
inline constexpr I64 ALL_COMPOSITES = 5;
inline constexpr I64 ROCK_SQUARE_M = 640, ROCK_JITTER_MIN_M = 128, ROCK_JITTER_SPAN_M = 384, ROCK_WARP_M = 120,
                     ROCK_WARP_WAVE_M = 400;
inline const std::vector<std::string>& characters() {
    static const std::vector<std::string> v = {"bare", "boulder", "buttress", "pavement", "jointed", "scree"};
    return v;
}
inline const std::vector<std::string>& types() {
    static const std::vector<std::string> v = {"granite", "basalt", "banded", "limestone"};
    return v;
}
inline const std::array<std::array<I64, 3>, 6>& character_colour() {
    static const std::array<std::array<I64, 3>, 6> c = {{{200, 190, 170}, {150, 120, 90}, {170, 60, 50}, {220, 210, 110}, {70, 90, 170}, {125, 125, 125}}};
    return c;
}
inline const std::array<std::array<I64, 3>, 4>& type_colour() {
    static const std::array<std::array<I64, 3>, 4> c = {{{210, 140, 150}, {50, 50, 60}, {180, 150, 60}, {235, 235, 215}}};
    return c;
}
inline const std::vector<std::pair<std::string, I64>>& streams() {
    static const std::vector<std::pair<std::string, I64>> s = {{"derive.rock.site", 166}, {"derive.rock.warp", 167}, {"derive.rock.draw", 168}};
    return s;
}

// --- floor division (12: C++ / and % truncate) ------------------------------------------------------------------------
inline I64 fdiv(I64 a, I64 b) {
    I64 q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) --q;
    return q;
}
inline I64 fmod(I64 a, I64 b) { return a - fdiv(a, b) * b; }

// --- 8: the tuning ----------------------------------------------------------------------------------------------------
struct Field {
    std::string name;
    I64 lo = 0, hi = 0, value = 0;
};
inline const std::vector<Field>& fields() {
    static const std::vector<Field> v = [] {
        std::vector<Field> f = {{"steer", 0, 1, 1}, {"reroll", 0, 1, 1}, {"floor", 0, 1, 1}};
        const std::array<I64, 6> share = {180, 180, 220, 120, 130, 170};
        for (std::size_t c = 0; c < 6; ++c) f.push_back({characters()[c] + "_share", 0, 1000, share[c]});
        const std::array<std::array<I64, 4>, 6> rows = {{{400, 300, 300, 0}, {500, 150, 150, 200}, {250, 350, 300, 100},
                                                          {200, 0, 300, 500}, {250, 300, 350, 100}, {300, 300, 250, 150}}};
        for (std::size_t c = 0; c < 6; ++c) {
            for (std::size_t t = 0; t < 4; ++t) f.push_back({characters()[c] + "_" + types()[t], 0, 1000, rows[c][t]});
        }
        const std::array<I64, 6> steep = {-200, -400, 500, -800, 300, 600};
        for (std::size_t c = 0; c < 6; ++c) f.push_back({characters()[c] + "_steep", -2000, 2000, steep[c]});
        const std::array<I64, 4> height = {100, 0, 200, -600}, ore = {-200, 600, 0, -300};
        for (std::size_t t = 0; t < 4; ++t) f.push_back({types()[t] + "_height", -2000, 2000, height[t]});
        for (std::size_t t = 0; t < 4; ++t) f.push_back({types()[t] + "_ore", -2000, 2000, ore[t]});
        f.insert(f.end(), {{"steer_min", 1, 1000, 250}, {"steer_max", 1000, 10000, 2000}, {"dens_low_share", 1, 999, 250},
                           {"dens_low_min", 0, 4000, 100}, {"dens_low_max", 0, 4000, 350}, {"dens_high_min", 0, 4000, 700},
                           {"dens_high_max", 0, 4000, 1600}, {"rock_rise_mm", 1, 1000000, 6000}, {"rock_height_mm", 0, 2000000, 500000},
                           {"floor_min_cells", 1, 1600, 64}, {"floor_characters", 0, 6, 6}, {"floor_types", 0, 4, 4}});
        return f;
    }();
    return v;
}
inline Tuning shipped_tuning() {
    Tuning t;
    for (const Field& f : fields()) t[f.name] = f.value;
    return t;
}
inline Tuning fixture_edits(const std::string& name) {
    if (name == "plain") return {{"steer", 0}, {"reroll", 0}, {"floor", 0}};
    if (name == "forced") {
        return {{"bare_share", 1000},    {"boulder_share", 0}, {"buttress_share", 0}, {"pavement_share", 0},
                {"jointed_share", 0},    {"scree_share", 0},   {"floor_min_cells", 1}};
    }
    return {};
}
inline Tuning fixture_tuning(const std::string& name) {
    Tuning t = shipped_tuning();
    for (const auto& [k, v] : fixture_edits(name)) t[k] = v;
    return t;
}
inline std::string source_path(const std::string& rel) { return std::string(UNMAPPED_TEST_SOURCE_ROOT) + "/" + rel; }
inline std::string fixture_path(const std::string& name) {
    if (name == "plain") return source_path("worldgen/tests/data/rock/plain/derive/rock.toml");
    if (name == "forced") return source_path("worldgen/tests/data/rock/forced/derive/rock.toml");
    return source_path("worldgen/tests/data/rock/derive/rock.toml");
}
inline std::vector<std::string> file_lines(const std::string& path) {
    std::ifstream in(path);
    REQUIRE_MESSAGE(in.good(), "cannot read " << path);
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) out.push_back(l);
    return out;
}
// `key = <integer>` lines of a derive fixture file, in file order (kind and id are strings, skipped).
inline std::vector<std::pair<std::string, I64>> read_fields(const std::string& path) {
    std::vector<std::pair<std::string, I64>> out;
    for (const std::string& l : file_lines(path)) {
        const auto eq = l.find('=');
        if (l.empty() || l[0] == '#' || l[0] == '[' || eq == std::string::npos || l.find('"') != std::string::npos) continue;
        std::string k = l.substr(0, eq);
        while (!k.empty() && k.back() == ' ') k.pop_back();
        out.emplace_back(k, std::stoll(l.substr(eq + 1)));
    }
    return out;
}
inline Tuning read_tuning_file(const std::string& path) {
    Tuning t;
    for (const auto& [k, v] : read_fields(path)) t[k] = v;
    return t;
}
inline std::string rock_shares(const Tuning& t) {
    std::vector<std::string> out;
    I64 s = 0;
    for (const auto& c : characters()) s += t.at(c + "_share");
    if (s != 1000) out.push_back("rock: character shares sum to " + d(s) + ", expected 1000");
    for (const auto& c : characters()) {
        s = 0;
        for (const auto& ty : types()) s += t.at(c + "_" + ty);
        if (s != 1000) out.push_back("rock: " + c + " types sum to " + d(s) + ", expected 1000");
    }
    if (!(t.at("dens_low_min") < t.at("dens_low_max") && t.at("dens_low_max") <= t.at("dens_high_min") && t.at("dens_high_min") < t.at("dens_high_max"))) {
        out.push_back("rock: density bounds out of order");
    }
    std::string r;
    for (std::size_t i = 0; i < out.size(); ++i) r += (i ? "; " : "") + out[i];
    return r;
}
inline const std::vector<std::string>& extra_meta() {
    static const std::vector<std::string> v = {"lattice", "speckle_cells", "floor_applied"};
    return v;
}
inline const std::vector<std::string>& meta_keys() {   // 9.3: 62 keys in key order
    static const std::vector<std::string> v = [] {
        std::vector<std::string> k;
        for (const Field& f : fields()) k.push_back("rock." + f.name);
        for (const auto& e : extra_meta()) k.push_back("rock." + e);
        std::sort(k.begin(), k.end());
        return k;
    }();
    return v;
}
inline const std::vector<std::string>& report_keys() {
    static const std::vector<std::string> v = {"districts", "lattice", "land_districts", "rock_districts", "rock_cells_permille", "by_character",
                                               "character_area_permille", "by_type", "type_area_permille", "same_character_pairs_permille",
                                               "same_type_pairs_permille", "density_p50", "speckle_cells", "pieces_extra", "floor_applied"};
    return v;
}

// --- 2, 5: the district field -----------------------------------------------------------------------------------------
inline I64 height_mm(I64 e) { return e > 0 ? 40 * e : 100 * e; }
inline I64 lattice(I64 n) { return fdiv(16 * n + 639, 640); }
struct Keys {
    U64 site = 0, warp = 0, draw = 0;
};
inline Keys keys(U64 seed) {
    return {worldgen::stream_key(seed, "derive.rock.site"), worldgen::stream_key(seed, "derive.rock.warp"), worldgen::stream_key(seed, "derive.rock.draw")};
}
inline I64 s_weight(I64 t) { return fdiv(t * t * (1200 - 2 * t) * 4096, 64000000); }
inline I64 node_value(U64 kw, I64 f, I64 a, I64 b) { return static_cast<I64>(worldgen::hash_at3(kw, a, b, f) % 241U) - 120; }
inline std::pair<I64, I64> site_offset(U64 ks, I64 i, I64 j) {
    return {128 + static_cast<I64>(worldgen::hash_at3(ks, i, j, 0) % 384U), 128 + static_cast<I64>(worldgen::hash_at3(ks, i, j, 1) % 384U)};
}
using NodeFn = std::function<I64(I64 f, I64 a, I64 b)>;
using OffFn = std::function<std::pair<I64, I64>(I64 i, I64 j)>;
inline I64 warp_scalar(const NodeFn& v, I64 f, I64 X, I64 Y) {
    const I64 a = fdiv(X, 400), tx = fmod(X, 400), b = fdiv(Y, 400), ty = fmod(Y, 400);
    const I64 sx = s_weight(tx), sy = s_weight(ty);
    const I64 A = v(f, a, b) * (4096 - sx) + v(f, a + 1, b) * sx;
    const I64 B = v(f, a, b + 1) * (4096 - sx) + v(f, a + 1, b + 1) * sx;
    const I64 W = A * (4096 - sy) + B * sy;
    return fdiv(W + (I64{1} << 23), I64{1} << 24);
}
struct Candidate {
    I64 id = 0, sx = 0, sy = 0, d2 = 0;
};
struct FieldPoint {
    I64 district = 0, px = 0, py = 0, i0 = 0, j0 = 0;
    std::vector<Candidate> cands;
};
inline FieldPoint field_scalar(I64 n, I64 X, I64 Y, const NodeFn& v, const OffFn& off) {
    const I64 L = lattice(n), top = 16 * n - 1;
    FieldPoint p;
    p.px = std::clamp(X + warp_scalar(v, 0, X, Y), I64{0}, top);
    p.py = std::clamp(Y + warp_scalar(v, 1, X, Y), I64{0}, top);
    p.i0 = fdiv(p.px, 640);
    p.j0 = fdiv(p.py, 640);
    I64 best = -1;
    for (I64 j = p.j0 - 1; j <= p.j0 + 1; ++j) {
        for (I64 i = p.i0 - 1; i <= p.i0 + 1; ++i) {
            if (i < 0 || j < 0 || i >= L || j >= L) continue;
            const auto [ox, oy] = off(i, j);
            Candidate c{j * L + i + 1, 640 * i + ox, 640 * j + oy, 0};
            c.d2 = (p.px - c.sx) * (p.px - c.sx) + (p.py - c.sy) * (p.py - c.sy);
            if (best < 0 || c.d2 < best) {   // ascending id, strict: a tie keeps the smaller id
                best = c.d2;
                p.district = c.id;
            }
            p.cands.push_back(c);
        }
    }
    return p;
}
inline NodeFn world_nodes(U64 seed) {
    const U64 kw = keys(seed).warp;
    return [kw](I64 f, I64 a, I64 b) { return node_value(kw, f, a, b); };
}
inline OffFn world_offsets(U64 seed) {
    const U64 ks = keys(seed).site;
    return [ks](I64 i, I64 j) { return site_offset(ks, i, j); };
}
// The nearest of all L^2 sites (the exactness claim of 5.2).
inline I64 nearest_all_sites(I64 n, I64 X, I64 Y, const NodeFn& v, const OffFn& off) {
    const I64 L = lattice(n), top = 16 * n - 1;
    const I64 px = std::clamp(X + warp_scalar(v, 0, X, Y), I64{0}, top), py = std::clamp(Y + warp_scalar(v, 1, X, Y), I64{0}, top);
    I64 best = -1, id = 0;
    for (I64 j = 0; j < L; ++j) {
        for (I64 i = 0; i < L; ++i) {
            const auto [ox, oy] = off(i, j);
            const I64 dd = (px - 640 * i - ox) * (px - 640 * i - ox) + (py - 640 * j - oy) * (py - 640 * j - oy);
            if (best < 0 || dd < best) {
                best = dd;
                id = j * L + i + 1;
            }
        }
    }
    return id;
}

// The whole-map field of one seed and size, with the node values and sites precomputed.
struct RockField {
    I64 n = 0, L = 0, na = 0;
    std::vector<I64> nodes;   // [f][b][a]
    std::vector<I64> site_x, site_y;   // [j * L + i]
    std::array<I64, 400> S{};
    RockField(U64 seed, I64 size) : n(size), L(lattice(size)), na(fdiv(16 * size - 1, 400) + 2) {
        const Keys k = keys(seed);
        nodes.resize(sz(2 * na * na));
        for (I64 f = 0; f < 2; ++f) {
            for (I64 b = 0; b < na; ++b) {
                for (I64 a = 0; a < na; ++a) nodes[sz((f * na + b) * na + a)] = node_value(k.warp, f, a, b);
            }
        }
        for (I64 j = 0; j < L; ++j) {
            for (I64 i = 0; i < L; ++i) {
                const auto [ox, oy] = site_offset(k.site, i, j);
                site_x.push_back(640 * i + ox);
                site_y.push_back(640 * j + oy);
            }
        }
        for (I64 t = 0; t < 400; ++t) S[sz(t)] = s_weight(t);
    }
    [[nodiscard]] I64 v(I64 f, I64 a, I64 b) const { return nodes[sz((f * na + b) * na + a)]; }
    [[nodiscard]] I64 warp(I64 f, I64 X, I64 Y) const {
        const I64 a = X / 400, b = Y / 400;   // X, Y >= 0 here
        const I64 sx = S[sz(X % 400)], sy = S[sz(Y % 400)];
        const I64 A = v(f, a, b) * (4096 - sx) + v(f, a + 1, b) * sx;
        const I64 B = v(f, a, b + 1) * (4096 - sx) + v(f, a + 1, b + 1) * sx;
        return fdiv(A * (4096 - sy) + B * sy + (I64{1} << 23), I64{1} << 24);
    }
    [[nodiscard]] I64 raw(I64 X, I64 Y) const {
        const I64 top = 16 * n - 1;
        const I64 px = std::clamp(X + warp(0, X, Y), I64{0}, top), py = std::clamp(Y + warp(1, X, Y), I64{0}, top);
        const I64 i0 = px / 640, j0 = py / 640;
        I64 best = -1, id = 0;
        for (I64 j = j0 - 1; j <= j0 + 1; ++j) {
            for (I64 i = i0 - 1; i <= i0 + 1; ++i) {
                if (i < 0 || j < 0 || i >= L || j >= L) continue;
                const I64 dx = px - site_x[sz(j * L + i)], dy = py - site_y[sz(j * L + i)];
                if (best < 0 || dx * dx + dy * dy < best) {
                    best = dx * dx + dy * dy;
                    id = j * L + i + 1;
                }
            }
        }
        return id;
    }
    [[nodiscard]] std::vector<I64> raw_layer() const {
        std::vector<I64> R(sz(n * n));
        for (I64 y = 0; y < n; ++y) {
            for (I64 x = 0; x < n; ++x) R[sz(y * n + x)] = raw(16 * x + 8, 16 * y + 8);
        }
        return R;
    }
};
// 5.3 (L-R2): a cell none of whose 4-neighbours inside the map holds its R value takes the value most frequent among
// those neighbours, ties to the smallest id; reads R only.
inline std::pair<std::vector<I64>, I64> speckle(const std::vector<I64>& R, I64 w, I64 h) {
    std::vector<I64> F = R;
    I64 changed = 0;
    for (I64 y = 0; y < h; ++y) {
        for (I64 x = 0; x < w; ++x) {
            std::vector<I64> nb;
            if (y > 0) nb.push_back(R[sz((y - 1) * w + x)]);
            if (y + 1 < h) nb.push_back(R[sz((y + 1) * w + x)]);
            if (x > 0) nb.push_back(R[sz(y * w + x - 1)]);
            if (x + 1 < w) nb.push_back(R[sz(y * w + x + 1)]);
            const I64 own = R[sz(y * w + x)];
            if (nb.empty() || std::find(nb.begin(), nb.end(), own) != nb.end()) continue;
            I64 best = 0, best_votes = 0;
            for (const I64 a : nb) {
                const I64 votes = std::count(nb.begin(), nb.end(), a);
                if (votes > best_votes || (votes == best_votes && a < best)) {
                    best = a;
                    best_votes = votes;
                }
            }
            F[sz(y * w + x)] = best;
            ++changed;
        }
    }
    return {F, changed};
}

// --- 6.1: counts ------------------------------------------------------------------------------------------------------
struct Mask {
    std::vector<I64> hmm;
    std::vector<bool> land, rock;
};
inline Mask rock_mask(const std::vector<I64>& elev, const std::vector<I64>& water, I64 n, const Tuning& t) {
    Mask m;
    m.hmm.resize(elev.size());
    for (std::size_t c = 0; c < elev.size(); ++c) m.hmm[c] = height_mm(elev[c]);
    m.land.resize(elev.size());
    m.rock.resize(elev.size());
    for (I64 y = 0; y < n; ++y) {
        for (I64 x = 0; x < n; ++x) {
            const std::size_t c = sz(y * n + x);
            I64 rise = 0;
            const auto nb = [&](I64 xx, I64 yy) {
                if (xx >= 0 && yy >= 0 && xx < n && yy < n) rise = std::max(rise, std::abs(m.hmm[sz(yy * n + xx)] - m.hmm[c]));
            };
            nb(x - 1, y);
            nb(x + 1, y);
            nb(x, y - 1);
            nb(x, y + 1);
            m.land[c] = water[c] == 0 || water[c] == 1;
            m.rock[c] = m.land[c] && (rise >= t.at("rock_rise_mm") || m.hmm[c] >= t.at("rock_height_mm"));
        }
    }
    return m;
}
struct Counts {
    I64 cells = 0, land = 0, rock = 0, H = 0, O = 0, S = 0;
};
inline std::vector<Counts> counts(const std::vector<I64>& F, I64 L, const Mask& m, const std::vector<I64>& ore) {
    std::vector<Counts> cs(sz(L * L));
    std::vector<I64> hs(sz(L * L), 0), os(sz(L * L), 0);
    for (std::size_t c = 0; c < F.size(); ++c) {
        Counts& k = cs[sz(F[c] - 1)];
        ++k.cells;
        if (m.land[c]) {
            ++k.land;
            hs[sz(F[c] - 1)] += std::max<I64>(0, m.hmm[c]);
            os[sz(F[c] - 1)] += ore[c] * 1000;
        }
        if (m.rock[c]) ++k.rock;
    }
    for (std::size_t q = 0; q < cs.size(); ++q) {
        Counts& k = cs[q];
        if (k.land > 0) {
            k.H = hs[q] / k.land;
            k.O = os[q] / k.land;
            k.S = k.rock * 1000 / k.land;
        }
    }
    return cs;
}

// --- 6.2 to 7 ---------------------------------------------------------------------------------------------------------
inline I64 mid_rank(const std::vector<I64>& values, I64 v) {
    I64 less = 0, equal = 0;
    for (const I64 x : values) {
        less += x < v ? 1 : 0;
        equal += x == v ? 1 : 0;
    }
    return (2 * less + equal) * 1000 / (2 * static_cast<I64>(values.size()));
}
inline std::vector<I64> mid_ranks(const std::vector<I64>& values, const std::vector<bool>& member) {
    std::vector<I64> vals;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (member[i]) vals.push_back(values[i]);
    }
    std::sort(vals.begin(), vals.end());
    std::vector<I64> out;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (!member[i]) {
            out.push_back(500);
            continue;
        }
        const I64 less = std::lower_bound(vals.begin(), vals.end(), values[i]) - vals.begin();
        const I64 eq = (std::upper_bound(vals.begin(), vals.end(), values[i]) - vals.begin()) - less;
        out.push_back((2 * less + eq) * 1000 / (2 * static_cast<I64>(vals.size())));
    }
    return out;
}
inline std::vector<I64> char_weights(const Tuning& t, I64 fs) {
    std::vector<I64> w;
    for (const auto& c : characters()) {
        const I64 fac = t.at("steer") != 0 ? std::clamp(1000 + fdiv(t.at(c + "_steep") * (fs - 500), 1000), t.at("steer_min"), t.at("steer_max")) : 1000;
        w.push_back(t.at(c + "_share") * fac);
    }
    return w;
}
inline std::vector<I64> type_weights(const Tuning& t, I64 c, I64 fh, I64 fo) {
    std::vector<I64> w;
    for (const auto& ty : types()) {
        const I64 fac = t.at("steer") != 0
                            ? std::clamp(1000 + fdiv(t.at(ty + "_height") * (fh - 500) + t.at(ty + "_ore") * (fo - 500), 1000), t.at("steer_min"), t.at("steer_max"))
                            : 1000;
        w.push_back(t.at(characters()[sz(c)] + "_" + ty) * fac);
    }
    return w;
}
inline I64 pick(const std::vector<I64>& w, U64 h) {
    const I64 T = std::accumulate(w.begin(), w.end(), I64{0});
    REQUIRE_MESSAGE(T > 0, "pick over a zero total");
    const I64 r = static_cast<I64>(h % static_cast<U64>(T));
    I64 run = 0;
    for (std::size_t i = 0; i < w.size(); ++i) {
        run += w[i];
        if (run > r) return static_cast<I64>(i);
    }
    return -1;
}
inline I64 density(const Tuning& t, I64 uu) {
    const I64 ls = t.at("dens_low_share");
    if (uu < ls) return t.at("dens_low_min") + (uu * (t.at("dens_low_max") - t.at("dens_low_min"))) / ls;
    return t.at("dens_high_min") + ((uu - ls) * (t.at("dens_high_max") - t.at("dens_high_min"))) / (1000 - ls);
}
using DrawFn = std::function<U64(I64 i, I64 j, I64 k)>;
using Pick4 = std::array<I64, 4>;   // character, rock_type, density, joint
struct Feat {
    I64 fs = 500, fh = 500, fo = 500;
};
inline std::pair<std::vector<Pick4>, I64> draws(I64 L, const Tuning& t, const std::vector<Feat>& feats, const std::vector<I64>& rocks, const DrawFn& h) {
    const std::size_t k = sz(L * L);
    std::vector<I64> ch(k, 0), ty(k, 0), de(k, 0), jo(k, 0);
    for (std::size_t q = 0; q < k; ++q) {
        const I64 dd = static_cast<I64>(q), i = dd % L, j = dd / L;
        const std::vector<I64> wc = char_weights(t, feats[q].fs);
        I64 c = pick(wc, h(i, j, 0));
        if (t.at("reroll") != 0 && ((i >= 1 && c == ch[q - 1]) || (j >= 1 && c == ch[q - sz(L)]))) c = pick(wc, h(i, j, 4));
        ch[q] = c;
        const std::vector<I64> wt = type_weights(t, c, feats[q].fh, feats[q].fo);
        I64 y = pick(wt, h(i, j, 1));
        if (t.at("reroll") != 0 && ((i >= 1 && y == ty[q - 1]) || (j >= 1 && y == ty[q - sz(L)]))) y = pick(wt, h(i, j, 5));
        ty[q] = y;
        de[q] = density(t, static_cast<I64>(h(i, j, 2) % 1000U));
        jo[q] = static_cast<I64>(h(i, j, 3) % 360U);
    }
    I64 applied = 0;
    if (t.at("floor") != 0) {
        std::vector<std::size_t> E;
        for (std::size_t q = 0; q < k; ++q) {
            if (rocks[q] >= t.at("floor_min_cells")) E.push_back(q);
        }
        const auto step = [&](std::vector<I64>& val, I64 nvals, I64 want, bool is_type) {
            std::set<I64> present;
            for (const std::size_t q : E) present.insert(val[q]);
            I64 need = want - static_cast<I64>(present.size());
            for (I64 x = 0; x < nvals && need > 0; ++x) {
                bool there = false;
                for (const std::size_t q : E) there = there || val[q] == x;
                if (there) continue;
                std::map<I64, I64> cnt;
                for (const std::size_t q : E) ++cnt[val[q]];
                std::optional<std::size_t> donor;
                for (const std::size_t q : E) {
                    if (cnt[val[q]] < 2) continue;
                    if (is_type && t.at(characters()[sz(ch[q])] + "_" + types()[sz(x)]) <= 0) continue;
                    if (!donor) {
                        donor = q;
                        continue;
                    }
                    const std::size_t p = *donor;
                    if (std::make_tuple(-cnt[val[q]], -rocks[q], q) < std::make_tuple(-cnt[val[p]], -rocks[p], p)) donor = q;
                }
                if (!donor) break;   // R-2: no donor ends the step, for types as for characters
                const std::size_t q = *donor;
                val[q] = x;
                if (!is_type) {
                    const I64 dd = static_cast<I64>(q);
                    ty[q] = pick(type_weights(t, x, feats[q].fh, feats[q].fo), h(dd % L, dd / L, 6));
                }
                --need;
                ++applied;
            }
        };
        step(ch, 6, t.at("floor_characters"), false);
        step(ty, 4, t.at("floor_types"), true);
    }
    std::vector<Pick4> out;
    for (std::size_t q = 0; q < k; ++q) out.push_back({ch[q], ty[q], de[q], jo[q]});
    return {out, applied};
}
inline DrawFn world_draw(U64 seed) {
    const U64 kd = keys(seed).draw;
    return [kd](I64 i, I64 j, I64 k) { return worldgen::hash_at3(kd, i, j, k); };
}

// --- the stage on a world ---------------------------------------------------------------------------------------------
struct Result {
    I64 n = 0, L = 0, speckle = 0, applied = 0;
    std::vector<I64> F, R;
    std::vector<Row> rows;
    std::vector<Counts> cs;
    std::vector<Feat> feats;
};
inline Result derive(U64 seed, I64 n, const std::vector<I64>& elev, const std::vector<I64>& water, const std::vector<I64>& ore, const Tuning& t) {
    const RockField fld(seed, n);
    Result r;
    r.n = n;
    r.L = fld.L;
    r.R = fld.raw_layer();
    std::tie(r.F, r.speckle) = speckle(r.R, n, n);
    const Mask m = rock_mask(elev, water, n, t);
    r.cs = counts(r.F, r.L, m, ore);
    std::vector<bool> member;
    std::vector<I64> S, H, O, rocks;
    for (const Counts& c : r.cs) {
        member.push_back(c.land >= 1);
        S.push_back(c.S);
        H.push_back(c.H);
        O.push_back(c.O);
        rocks.push_back(c.rock);
    }
    const auto fs = mid_ranks(S, member), fh = mid_ranks(H, member), fo = mid_ranks(O, member);
    for (std::size_t q = 0; q < fs.size(); ++q) r.feats.push_back({fs[q], fh[q], fo[q]});
    std::vector<Pick4> picks;
    std::tie(picks, r.applied) = draws(r.L, t, r.feats, rocks, world_draw(seed));
    for (std::size_t q = 0; q < picks.size(); ++q) {
        const Counts& c = r.cs[q];
        r.rows.push_back({static_cast<I64>(q) + 1, fld.site_x[q], fld.site_y[q], c.cells, c.land, c.rock, picks[q][0], picks[q][1], picks[q][2], picks[q][3]});
    }
    return r;
}
inline std::vector<std::pair<std::string, std::string>> meta_values(const Tuning& t, const Result& r) {
    std::map<std::string, std::string> m;
    for (const Field& f : fields()) m["rock." + f.name] = d(t.at(f.name));
    m["rock.lattice"] = d(r.L);
    m["rock.speckle_cells"] = d(r.speckle);
    m["rock.floor_applied"] = d(r.applied);
    return {m.begin(), m.end()};
}

// --- 13: the [rock] lines ---------------------------------------------------------------------------------------------
inline I64 components(const std::vector<I64>& F, I64 n) {
    std::vector<std::size_t> parent(F.size());
    std::iota(parent.begin(), parent.end(), std::size_t{0});
    const std::function<std::size_t(std::size_t)> find = [&](std::size_t x) {
        while (parent[x] != x) {
            parent[x] = parent[parent[x]];
            x = parent[x];
        }
        return x;
    };
    const auto unite = [&](std::size_t a, std::size_t b) {
        a = find(a);
        b = find(b);
        if (a != b) parent[std::max(a, b)] = std::min(a, b);
    };
    for (I64 y = 0; y < n; ++y) {
        for (I64 x = 0; x < n; ++x) {
            const std::size_t c = sz(y * n + x);
            if (x + 1 < n && F[c] == F[c + 1]) unite(c, c + 1);
            if (y + 1 < n && F[c] == F[c + sz(n)]) unite(c, c + sz(n));
        }
    }
    I64 k = 0;
    for (std::size_t c = 0; c < F.size(); ++c) k += find(c) == c ? 1 : 0;
    return k;
}
inline std::string slash(const std::vector<I64>& v) {
    std::string s;
    for (std::size_t i = 0; i < v.size(); ++i) s += (i ? "/" : "") + d(v[i]);
    return s;
}
inline std::vector<std::string> rock_lines(const std::vector<Row>& rows, I64 L, I64 speck, I64 applied, const std::vector<I64>& F, I64 n) {
    I64 land_sum = 0, rock_sum = 0, land_d = 0, rock_d = 0;
    std::vector<I64> byc(6, 0), cap(6, 0), byt(4, 0), tap(4, 0), dens;
    for (const Row& r : rows) {
        land_sum += r[4];
        rock_sum += r[5];
        land_d += r[4] >= 1 ? 1 : 0;
        cap[sz(r[6])] += r[5];
        tap[sz(r[7])] += r[5];
        if (r[5] >= 1) {
            ++rock_d;
            ++byc[sz(r[6])];
            ++byt[sz(r[7])];
            dens.push_back(r[8]);
        }
    }
    for (I64& x : cap) x = rock_sum ? x * 1000 / rock_sum : 0;
    for (I64& x : tap) x = rock_sum ? x * 1000 / rock_sum : 0;
    I64 pairs = 0, samec = 0, samet = 0, cells_d = 0;
    for (const Row& r : rows) {
        const I64 q = r[0] - 1, i = q % L, j = q / L;
        cells_d += r[3] >= 1 ? 1 : 0;
        for (const I64 o : {i + 1 < L ? q + 1 : -1, j + 1 < L ? q + L : -1}) {
            if (o < 0) continue;
            const Row& p = rows[sz(o)];
            if (r[5] >= 1 && p[5] >= 1) {
                ++pairs;
                samec += r[6] == p[6] ? 1 : 0;
                samet += r[7] == p[7] ? 1 : 0;
            }
        }
    }
    std::sort(dens.begin(), dens.end());
    const I64 p50 = dens.empty() ? 0 : dens[sz((static_cast<I64>(dens.size()) - 1) / 2)];
    return {"[rock]",
            "districts = " + d(L * L),
            "lattice = " + d(L),
            "land_districts = " + d(land_d),
            "rock_districts = " + d(rock_d),
            "rock_cells_permille = " + d(land_sum ? rock_sum * 1000 / land_sum : 0),
            "by_character = " + slash(byc),
            "character_area_permille = " + slash(cap),
            "by_type = " + slash(byt),
            "type_area_permille = " + slash(tap),
            "same_character_pairs_permille = " + d(pairs ? samec * 1000 / pairs : 0),
            "same_type_pairs_permille = " + d(pairs ? samet * 1000 / pairs : 0),
            "density_p50 = " + d(p50),
            "speckle_cells = " + d(speck),
            "pieces_extra = " + d(components(F, n) - cells_d),
            "floor_applied = " + d(applied)};
}

// --- hashes (the `hash --detail` convention) --------------------------------------------------------------------------
inline void put_u64(std::vector<std::uint8_t>& b, U64 v, int bytes) {
    for (int i = 0; i < bytes; ++i) b.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xFFU));
}
inline std::string table_hash(const std::vector<Row>& rows) {
    std::vector<std::uint8_t> b;
    put_u64(b, 10, 8);
    for (const Row& r : rows) {
        for (const I64 v : r) {
            b.push_back(1);
            put_u64(b, static_cast<U64>(v), 8);
        }
    }
    return worldgen::sha256_hex(std::span<const std::uint8_t>(b));
}
inline std::string layer_hash(const std::vector<I64>& F, I64 n) {
    std::vector<std::uint8_t> b;
    put_u64(b, static_cast<U64>(n), 4);
    put_u64(b, static_cast<U64>(n), 4);
    b.push_back(3);   // u16
    for (const I64 v : F) put_u64(b, static_cast<U64>(v), 2);
    return worldgen::sha256_hex(std::span<const std::uint8_t>(b));
}

// --- 11: the reader checks on a model world ---------------------------------------------------------------------------
inline const std::string P = "rock_district: ";
inline std::optional<Tuning> tuning_from_meta(const std::map<std::string, std::string>& meta) {
    Tuning t;
    for (const Field& f : fields()) {
        const auto it = meta.find("rock." + f.name);
        if (it == meta.end() || it->second.empty()) return std::nullopt;
        I64 v = 0;
        try {
            std::size_t used = 0;
            v = std::stoll(it->second, &used);
            if (used != it->second.size()) return std::nullopt;
        } catch (...) {
            return std::nullopt;
        }
        if (d(v) != it->second) return std::nullopt;
        t[f.name] = v;
    }
    return t;
}
struct Model {
    U64 seed = 0;
    I64 n = 0;
    std::vector<std::string> stages;
    std::map<std::string, std::string> meta;
    std::vector<Row> rows;
    std::optional<std::vector<I64>> layer;
};
inline bool ran_rock(const std::vector<std::string>& stages) { return std::find(stages.begin(), stages.end(), "rock") != stages.end(); }
inline std::string tables_problem(const Model& w, const std::vector<I64>& elev, const std::vector<I64>& water, const std::vector<I64>& ore) {
    if (!ran_rock(w.stages)) return (!w.rows.empty() || w.layer.has_value()) ? P + "rows or layer in a world without rock" : "";
    if (w.rows.empty() || !w.layer.has_value()) return P + "the world ran rock but has no rows or no layer";
    const auto tt = tuning_from_meta(w.meta);
    if (!tt) return "meta_value_invalid";   // R-8
    const Tuning& t = *tt;
    const I64 n = w.n, L = lattice(n);
    if (w.meta.count("rock.lattice") == 0U || w.meta.at("rock.lattice") != d(L)) return "meta_value_invalid";
    for (std::size_t k = 0; k < w.rows.size(); ++k) {
        if (w.rows[k][0] != static_cast<I64>(k) + 1 || w.rows[k][0] > L * L) return P + "r" + d(w.rows[k][0]) + " is out of place";
    }
    if (static_cast<I64>(w.rows.size()) != L * L) return P + "r" + d(static_cast<I64>(w.rows.size()) + 1) + " is out of place";   // R-7
    for (const Row& r : w.rows) {
        const I64 i = (r[0] - 1) % L, j = (r[0] - 1) / L;
        const bool ok = r[6] >= 0 && r[6] <= 5 && r[7] >= 0 && r[7] <= 3 && r[8] >= t.at("dens_low_min") && r[8] < t.at("dens_high_max") && r[9] >= 0 &&
                        r[9] <= 359 && r[1] >= 640 * i + 128 && r[1] <= 640 * i + 511 && r[2] >= 640 * j + 128 && r[2] <= 640 * j + 511 && 0 <= r[5] &&
                        r[5] <= r[4] && r[4] <= r[3];
        if (!ok) return P + "r" + d(r[0]) + " has a bad value";
    }
    const std::vector<I64>& lay = *w.layer;
    if (static_cast<I64>(lay.size()) != n * n) return P + "layer has a bad value at (0, 0)";   // R-10
    for (std::size_t c = 0; c < lay.size(); ++c) {
        if (lay[c] < 1 || lay[c] > L * L) return P + "layer has a bad value at (" + d(static_cast<I64>(c) % n) + ", " + d(static_cast<I64>(c) / n) + ")";
    }
    const auto cs = counts(lay, L, rock_mask(elev, water, n, t), ore);
    for (const Row& r : w.rows) {
        const Counts& c = cs[sz(r[0] - 1)];
        if (r[3] != c.cells || r[4] != c.land || r[5] != c.rock) return P + "r" + d(r[0]) + " has bad counts";
    }
    const Result res = derive(w.seed, n, elev, water, ore, t);
    for (std::size_t c = 0; c < lay.size(); ++c) {
        if (lay[c] != res.F[c]) return P + "layer differs from the field at (" + d(static_cast<I64>(c) % n) + ", " + d(static_cast<I64>(c) / n) + ")";
    }
    if (w.meta.count("rock.speckle_cells") == 0U || w.meta.at("rock.speckle_cells") != d(res.speckle)) return P + "layer differs from the field at (0, 0)";   // R-11
    for (std::size_t k = 0; k < w.rows.size(); ++k) {
        if (w.rows[k] != res.rows[k]) return P + "r" + d(w.rows[k][0]) + " has bad values";
    }
    if (w.meta.count("rock.floor_applied") == 0U || w.meta.at("rock.floor_applied") != d(res.applied)) return P + "r1 has bad values";   // R-11
    return "";
}

// --- 16: invariants 1 and 3 -------------------------------------------------------------------------------------------
inline std::vector<std::string> invariant_failures(const std::vector<Row>& rows, const std::vector<I64>& F, I64 n) {
    std::vector<std::string> f;
    const I64 L = lattice(n);
    I64 sum = 0;
    for (const I64 v : F) {
        if (v < 1 || v > L * L) {
            f.push_back("1: a cell outside 1..L^2");
            break;
        }
    }
    for (std::size_t k = 0; k < rows.size(); ++k) {
        sum += rows[k][3];
        if (rows[k][0] != static_cast<I64>(k) + 1) f.push_back("1: rows not 1..L^2");
    }
    if (static_cast<I64>(rows.size()) != L * L) f.push_back("1: rows not 1..L^2");
    if (sum != n * n) f.push_back("1: cells do not sum to N^2");
    for (I64 y = 1; y + 1 < n; ++y) {
        for (I64 x = 1; x + 1 < n; ++x) {
            const I64 up = F[sz((y - 1) * n + x)];
            if (up == F[sz((y + 1) * n + x)] && up == F[sz(y * n + x - 1)] && up == F[sz(y * n + x + 1)] && up != F[sz(y * n + x)]) {
                f.push_back("3: cell (" + d(x) + ", " + d(y) + ") has four neighbours of another district");
                return f;
            }
        }
    }
    return f;
}

// --- 14.2: the composites' tint over the composite `map` at scale 1 ---------------------------------------------------
// base: the map composite's RGB (n x n, scale 1); returns the rock (by_type false) or rock_type composite at `scale`.
inline std::vector<std::uint8_t> composite(const std::vector<std::uint8_t>& base, const std::vector<I64>& F, const std::vector<Row>& rows,
                                           const std::vector<I64>& water, const Mask& m, I64 n, bool by_type, I64 scale) {
    std::vector<std::uint8_t> one = base;
    for (std::size_t c = 0; c < F.size(); ++c) {
        if (!m.land[c]) continue;
        const Row& r = rows[sz(F[c] - 1)];
        const auto& col = by_type ? type_colour()[sz(r[7])] : character_colour()[sz(r[6])];
        const I64 a = m.rock[c] ? 11 : 5;
        for (std::size_t ch = 0; ch < 3; ++ch) one[3 * c + ch] = static_cast<std::uint8_t>((one[3 * c + ch] * (16 - a) + col[ch] * a + 8) / 16);
    }
    (void)water;
    std::vector<std::uint8_t> two = one;
    for (I64 y = 0; y < n; ++y) {
        for (I64 x = 0; x < n; ++x) {
            const std::size_t c = sz(y * n + x);
            if (!m.land[c]) continue;
            const bool east = x + 1 < n && m.land[c + 1] && F[c + 1] != F[c];
            const bool south = y + 1 < n && m.land[c + sz(n)] && F[c + sz(n)] != F[c];
            if (east || south) {
                for (std::size_t ch = 0; ch < 3; ++ch) two[3 * c + ch] = static_cast<std::uint8_t>(one[3 * c + ch] * 9 / 16);
            }
        }
    }
    if (scale == 1) return two;
    const I64 W = n * scale;
    std::vector<std::uint8_t> out(sz(W * W * 3));
    for (I64 y = 0; y < W; ++y) {
        for (I64 x = 0; x < W; ++x) {
            for (std::size_t ch = 0; ch < 3; ++ch) out[sz((y * W + x) * 3) + ch] = two[sz(((y / scale) * n + x / scale) * 3) + ch];
        }
    }
    return out;
}

// --- hand grids -------------------------------------------------------------------------------------------------------
struct Grid {
    std::string kind, name;
    I64 L = 0, speckle_n = -1, applied = -1;
    std::vector<std::vector<I64>> R, F;
    Tuning set;
    std::map<I64, std::array<I64, 4>> district;   // rock, fs, fh, fo
    std::map<std::tuple<I64, I64, I64>, U64> draw;
    std::map<I64, Pick4> expect;
};
inline std::vector<std::string> tokens(const std::string& s) {
    std::istringstream in(s);
    std::vector<std::string> out;
    for (std::string t; in >> t;) out.push_back(t);
    return out;
}
inline std::vector<Grid> parse_grids() {
    std::vector<Grid> out;
    Grid g;
    for (const std::string& raw : file_lines(source_path("worldgen/tests/data/rock/grids.txt"))) {
        const auto t = tokens(raw.substr(0, raw.find('#')));
        if (t.empty()) continue;
        const auto ints = [&](std::size_t from) {
            std::vector<I64> v;
            for (std::size_t i = from; i < t.size(); ++i) v.push_back(std::stoll(t[i]));
            return v;
        };
        if (t[0] == "grid") {
            g = Grid{};
            g.kind = t[1];
            g.name = t[2];
            if (g.kind == "draws") g.L = std::stoll(t[3]);
        } else if (t[0] == "R") {
            g.R.push_back(ints(1));
        } else if (t[0] == "F") {
            g.F.push_back(ints(1));
        } else if (t[0] == "speckle") {
            g.speckle_n = std::stoll(t[1]);
        } else if (t[0] == "set") {
            g.set[t[1]] = std::stoll(t[2]);
        } else if (t[0] == "district") {
            const auto v = ints(2);
            g.district[std::stoll(t[1])] = {v[0], v[1], v[2], v[3]};
        } else if (t[0] == "draw") {
            g.draw[{std::stoll(t[1]), std::stoll(t[2]), std::stoll(t[3])}] = std::stoull(t[4]);
        } else if (t[0] == "expect") {
            const auto v = ints(2);
            g.expect[std::stoll(t[1])] = {v[0], v[1], v[2], v[3]};
        } else if (t[0] == "applied") {
            g.applied = std::stoll(t[1]);
        } else if (t[0] == "end") {
            out.push_back(g);
        } else {
            FAIL("grids.txt: unknown line " << raw);
        }
    }
    return out;
}
inline std::pair<std::vector<std::vector<I64>>, I64> speckle_grid(const Grid& g) {
    const I64 h = static_cast<I64>(g.R.size()), w = static_cast<I64>(g.R[0].size());
    std::vector<I64> flat;
    for (const auto& r : g.R) flat.insert(flat.end(), r.begin(), r.end());
    const auto [F, n] = speckle(flat, w, h);
    std::vector<std::vector<I64>> out;
    for (I64 y = 0; y < h; ++y) out.emplace_back(F.begin() + y * w, F.begin() + (y + 1) * w);
    return {out, n};
}
inline std::pair<std::vector<Pick4>, I64> draws_grid(const Grid& g) {
    Tuning t = shipped_tuning();
    for (const auto& [k, v] : g.set) t[k] = v;
    std::vector<Feat> feats;
    std::vector<I64> rocks;
    for (I64 q = 1; q <= g.L * g.L; ++q) {
        const auto it = g.district.find(q);
        const std::array<I64, 4> v = it != g.district.end() ? it->second : std::array<I64, 4>{0, 500, 500, 500};
        rocks.push_back(v[0]);
        feats.push_back({v[1], v[2], v[3]});
    }
    return draws(g.L, t, feats, rocks, [&g](I64 i, I64 j, I64 k) {
        const auto it = g.draw.find({i, j, k});
        return it != g.draw.end() ? it->second : U64{0};
    });
}
inline std::string join(const std::vector<I64>& v, const std::string& sep = " ") {
    std::string s;
    for (std::size_t i = 0; i < v.size(); ++i) s += (i ? sep : "") + d(v[i]);
    return s;
}
inline std::vector<std::string> grid_lines(const std::vector<Grid>& grids) {
    std::vector<std::string> out;
    for (const Grid& g : grids) {
        std::string s;
        if (g.kind == "speckle") {
            const auto [F, n] = speckle_grid(g);
            for (std::size_t i = 0; i < F.size(); ++i) s += (i ? " / " : "") + join(F[i]);
            out.push_back("grid " + g.name + " speckle " + d(n) + " F " + s);
        } else {
            const auto [rows, applied] = draws_grid(g);
            for (std::size_t i = 0; i < rows.size(); ++i) s += (i ? " / " : "") + join({rows[i].begin(), rows[i].end()});
            out.push_back("grid " + g.name + " applied " + d(applied) + " rows " + s);
        }
    }
    return out;
}

// --- vectors ----------------------------------------------------------------------------------------------------------
inline std::vector<std::string> data_lines() {
    const std::vector<std::pair<std::string, Tuning>> cases = {
        {"shipped", {}},
        {"character_sum", {{"bare_share", 181}}},
        {"type_sum", {{"scree_limestone", 151}}},
        {"two_rows", {{"bare_granite", 0}, {"pavement_banded", 299}}},
        {"density_equal", {{"dens_low_min", 350}}},
        {"density_touch", {{"dens_low_max", 700}}},
        {"density_order", {{"dens_high_min", 1600}}},
        {"all_three", {{"boulder_share", 0}, {"jointed_basalt", 0}, {"dens_high_max", 100}}}};
    std::vector<std::string> out;
    for (const auto& [name, edits] : cases) {
        Tuning t = shipped_tuning();
        for (const auto& [k, v] : edits) t[k] = v;
        const std::string m = rock_shares(t);
        out.push_back("rock_shares " + name + " : " + (m.empty() ? "ok" : m));
    }
    return out;
}
inline std::vector<std::string> vector_lines() {
    const Tuning t = shipped_tuning();
    std::vector<std::string> L;
    for (I64 x = 0; x < 400; ++x) L.push_back("s " + d(x) + " " + d(s_weight(x)));
    const std::vector<std::pair<I64, I64>> nodes = {{0, 0}, {1, 0}, {0, 1}, {5, 7}, {20, 20}, {41, 41}};
    const std::vector<std::pair<I64, I64>> squares = {{0, 0}, {1, 0}, {0, 1}, {12, 12}, {25, 25}, {7, 19}};
    const std::vector<std::pair<I64, I64>> points = {{0, 0},       {8, 8},         {639, 639},   {640, 640},  {1608, 600},
                                                     {4000, 4001}, {8191, 8191},   {8191, 0},    {0, 8191},   {12345, 6789},
                                                     {16383, 16383}, {16383, 0},   {399, 400},   {400, 399},  {10000, 3}};
    for (const U64 seed : {U64{0}, U64{42}}) {
        const Keys k = keys(seed);
        L.push_back("keys " + u(seed) + " " + u(k.site) + " " + u(k.warp) + " " + u(k.draw));
        for (const auto& [a, b] : nodes) L.push_back("node " + u(seed) + " " + d(a) + " " + d(b) + " " + d(node_value(k.warp, 0, a, b)) + " " + d(node_value(k.warp, 1, a, b)));
        for (const auto& [i, j] : squares) {
            const auto [ox, oy] = site_offset(k.site, i, j);
            L.push_back("site " + u(seed) + " " + d(i) + " " + d(j) + " " + d(640 * i + ox) + " " + d(640 * j + oy));
        }
        const NodeFn v = world_nodes(seed);
        const OffFn off = world_offsets(seed);
        for (const I64 n : {I64{512}, I64{1024}}) {
            for (const auto& [X, Y] : points) {
                if (X > 16 * n - 1 || Y > 16 * n - 1) continue;
                const FieldPoint p = field_scalar(n, X, Y, v, off);
                L.push_back("field " + u(seed) + " " + d(n) + " " + d(X) + " " + d(Y) + " " + d(warp_scalar(v, 0, X, Y)) + " " + d(warp_scalar(v, 1, X, Y)) +
                            " " + d(p.px) + " " + d(p.py) + " " + d(p.district));
            }
        }
    }
    for (const I64 n : {1, 40, 41, 512, 1024, 2048, 4096}) L.push_back("lattice " + d(n) + " " + d(lattice(n)));
    for (const std::vector<I64>& vals : std::vector<std::vector<I64>>{{0, 0, 0, 0, 0, 0, 120, 300, 300, 610}, {5}, {7, 7}, {3, 1, 2}, {-5, 0, 5, 5, 5, 9}}) {
        std::vector<I64> rk;
        for (const I64 x : vals) rk.push_back(mid_rank(vals, x));
        L.push_back("rank " + join(vals) + " : " + join(rk));
    }
    const std::vector<std::pair<std::vector<I64>, std::vector<U64>>> picks = {
        {{167400, 154800, 258500, 86400, 143650, 205700}, {0, 600000, 1016449, 1016450, 167399, 167400}},
        {{0, 5, 0, 5}, {0, 4, 5, 9, 10}},
        {{1}, {0, 7, ~U64{0}}},
        {{400, 300, 300, 0}, {~U64{0}, 699, 700, 999}}};
    for (const auto& [w, hs] : picks) {
        for (const U64 h : hs) L.push_back("pick " + join(w) + " : " + u(h) + " " + d(pick(w, h)));
    }
    for (const I64 uu : {0, 120, 249, 250, 640, 999}) L.push_back("density " + d(uu) + " " + d(density(t, uu)));
    for (const I64 fs : {0, 1, 250, 499, 500, 501, 850, 999}) L.push_back("weights_character " + d(fs) + " " + join(char_weights(t, fs)));
    for (I64 c = 0; c < 6; ++c) {
        for (const auto& [fh, fo] : std::vector<std::pair<I64, I64>>{{500, 500}, {0, 999}, {999, 0}, {999, 999}, {0, 0}, {250, 750}}) {
            L.push_back("weights_type " + d(c) + " " + d(fh) + " " + d(fo) + " " + join(type_weights(t, c, fh, fo)));
        }
    }
    return L;
}
// 5.4: the worked example with the spec's invented draws.
inline FieldPoint example_54(I64* w0 = nullptr, I64* w1 = nullptr) {
    const NodeFn v = [](I64 f, I64 a, I64 b) -> I64 {
        if (f == 1) return -45;
        if (a == 4 && b == 1) return 30;
        if (a == 5 && b == 1) return -60;
        if (a == 4 && b == 2) return 90;
        return 0;   // (5, 2)
    };
    const OffFn off = [](I64 i, I64 j) -> std::pair<I64, I64> {
        static const std::map<std::pair<I64, I64>, std::pair<I64, I64>> o = {{{1, 0}, {500, 300}}, {{2, 0}, {130, 400}}, {{3, 0}, {200, 200}},
                                                                             {{1, 1}, {300, 150}}, {{2, 1}, {450, 140}}, {{3, 1}, {128, 128}}};
        return o.at({i, j});
    };
    const I64 X = 16 * 100 + 8, Y = 16 * 37 + 8;
    if (w0) *w0 = warp_scalar(v, 0, X, Y);
    if (w1) *w1 = warp_scalar(v, 1, X, Y);
    return field_scalar(1024, X, Y, v, off);
}
inline std::vector<std::string> example_lines() {
    I64 w0 = 0, w1 = 0;
    const FieldPoint p = example_54(&w0, &w1);
    std::vector<std::string> out = {"example54 warp " + d(w0) + " " + d(w1) + " point " + d(p.px) + " " + d(p.py) + " square " + d(p.i0) + " " + d(p.j0) +
                                    " district " + d(p.district)};
    for (const Candidate& c : p.cands) out.push_back("example54 candidate " + d(c.id) + " " + d(c.sx) + " " + d(c.sy) + " " + d(c.d2));
    return out;
}

// --- worlds -----------------------------------------------------------------------------------------------------------
struct World {
    std::string path;
    U64 seed = 0;
    I64 n = 0;
    std::vector<std::string> stages;
    std::map<std::string, std::string> meta;
    std::vector<I64> elev, water, ore;
    std::optional<std::vector<Row>> stored;
    std::optional<std::vector<I64>> layer;
    [[nodiscard]] Model model() const { return {seed, n, stages, meta, stored ? *stored : std::vector<Row>{}, layer}; }
};
inline World load_world(const std::string& path) {
    namespace dt = p603_f::detail;
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE_MESSAGE(opened.ok(), "cannot open " << path);
    const worldgen::db::WorldReader& r = opened.value();
    World w;
    w.path = path;
    w.n = static_cast<I64>(r.map_size());
    w.seed = r.seed();
    w.stages = r.stages();
    for (const auto& m : r.meta_entries()) w.meta[m.key] = m.value;
    w.elev = dt::layer_ints(r, "elevation");
    w.water = dt::layer_ints(r, "water");
    w.ore = dt::layer_ints(r, "ore");
    if (dt::has_table(r, "rock_district")) {
        std::vector<Row> rows;
        for (const auto& c : dt::rows(r, "rock_district")) {
            Row x{};
            for (std::size_t k = 0; k < 10; ++k) x[k] = dt::I(c, k);
            rows.push_back(x);
        }
        w.stored = rows;
    }
    if (auto l = r.read_layer("rock_district"); l.ok()) {
        std::vector<I64> v;
        std::visit([&](const auto& vals) { v.assign(vals.begin(), vals.end()); }, l.value().grid.values);
        w.layer = v;
    }
    return w;
}
inline std::pair<std::vector<std::string>, Result> world_lines(const std::string& name, const World& w, const Tuning& t) {
    const Result res = derive(w.seed, w.n, w.elev, w.water, w.ore, t);
    Model m{w.seed, w.n, w.stages, {}, res.rows, res.F};
    if (!ran_rock(m.stages)) m.stages.push_back("rock");
    for (const auto& [k, v] : meta_values(t, res)) m.meta[k] = v;
    const std::string p = tables_problem(m, w.elev, w.water, w.ore);
    REQUIRE_MESSAGE(p.empty(), name << ": the port's own rows fail its reader: " << p);
    std::vector<std::string> out = {"case " + name + " rows " + d(static_cast<I64>(res.rows.size())), "case " + name + " table rock_district " + table_hash(res.rows),
                                    "case " + name + " layer rock_district " + layer_hash(res.F, w.n)};
    for (const auto& [k, v] : meta_values(t, res)) {
        if (k == "rock.lattice" || k == "rock.speckle_cells" || k == "rock.floor_applied") out.push_back("case " + name + " meta " + k + " " + v);
    }
    const auto rl = rock_lines(res.rows, res.L, res.speckle, res.applied, res.F, w.n);
    for (std::size_t i = 1; i < rl.size(); ++i) out.push_back("case " + name + " " + rl[i]);
    for (const I64 q : {I64{1}, res.L + 2, res.L * res.L / 2, res.L * res.L}) {
        const Row& r = res.rows[sz(q - 1)];
        out.push_back("case " + name + " row " + join({r.begin(), r.end()}));
    }
    return {out, res};
}

// --- the reader lines: corrupt copies of a world (11, 18.1) -----------------------------------------------------------
// Each corruption is given as a model edit (for the port) and as SQL plus a layer replacement (for the engine's copy).
struct Corruption {
    std::string name, target;
    Model model;
    std::string sql;                            // applied to the world file; layer edits below
    std::optional<std::vector<I64>> new_layer;  // the rock_district layer to write into the copy
};
// R-12: the first rock district, cell (3, 2), and the first cell in index order whose east neighbour lies in another
// district.
inline std::vector<Corruption> corruptions(const World& w, const Result& res, const Tuning& t) {
    const I64 n = res.n, L = res.L;
    I64 rid = 0;
    for (const Row& r : res.rows) {
        if (r[5] >= 1) {
            rid = r[0];
            break;
        }
    }
    I64 kcell = 0;
    for (I64 c = 0; c < n * n; ++c) {
        if (c % n < n - 1 && res.F[sz(c)] != res.F[sz(c + 1)]) {
            kcell = c;
            break;
        }
    }
    Model base{w.seed, n, w.stages, {}, res.rows, res.F};
    if (!ran_rock(base.stages)) base.stages.push_back("rock");
    for (const auto& [k, v] : meta_values(t, res)) base.meta[k] = v;
    std::vector<Corruption> out;
    const auto add = [&](const std::string& name, const std::string& target, Model m, const std::string& sql, std::optional<std::vector<I64>> lay = std::nullopt) {
        out.push_back({name, target, std::move(m), sql, std::move(lay)});
    };
    const auto row_edit = [&](std::size_t col, I64 value, const std::string& column) {
        Model m = base;
        m.rows[sz(rid - 1)][col] = value;
        return std::make_pair(m, "UPDATE rock_district SET " + column + " = " + d(value) + " WHERE id = " + d(rid));
    };
    const std::string R = "r" + d(rid);
    add("pass", "-", base, "");
    {
        Model m = base;
        m.stages.erase(std::remove(m.stages.begin(), m.stages.end(), "rock"), m.stages.end());
        add("rk0_no_stage", "-", m, "UPDATE meta SET value = replace(value, ',rock', '') WHERE key = 'stages'");
    }
    {
        Model m = base;
        m.rows.clear();
        add("rk0_no_rows", "-", m, "DELETE FROM rock_district");
    }
    {
        Model m = base;
        m.rows.erase(m.rows.begin() + 4);
        add("rk1_gap", "r5", m, "DELETE FROM rock_district WHERE id = 5");
    }
    {
        Model m = base;
        m.rows.pop_back();
        add("rk1_tail", "r" + d(L * L), m, "DELETE FROM rock_district WHERE id = " + d(L * L));
    }
    const Row& rr = res.rows[sz(rid - 1)];
    const I64 ri = (rid - 1) % L;
    for (const auto& [name, col, value, column] : std::vector<std::tuple<std::string, std::size_t, I64, std::string>>{
             {"rk2_character", 6, 6, "character"},
             {"rk2_type", 7, -1, "rock_type"},
             {"rk2_density_high", 8, t.at("dens_high_max"), "density"},
             {"rk2_density_low", 8, t.at("dens_low_min") - 1, "density"},
             {"rk2_joint", 9, 360, "joint"},
             {"rk2_site", 1, 640 * ri + 127, "site_x"},
             {"rk2_rock_over_land", 5, rr[4] + 1, "rock_cells"}}) {
        auto [m, sql] = row_edit(col, value, column);
        add(name, R, m, sql);
    }
    for (const auto& [name, value] : std::vector<std::pair<std::string, I64>>{{"rk3_zero", 0}, {"rk3_over", L * L + 1}}) {
        Model m = base;
        (*m.layer)[sz(2 * n + 3)] = value;
        add(name, "(3, 2)", m, "", m.layer);
    }
    {
        auto [m, sql] = row_edit(3, rr[3] + 1, "cells");
        add("rk4_cells", R, m, sql);
    }
    {
        const Mask mk = rock_mask(w.elev, w.water, n, t);
        const I64 a = res.F[sz(kcell)], b = res.F[sz(kcell + 1)];
        const I64 lk = mk.land[sz(kcell)] ? 1 : 0, rk = mk.rock[sz(kcell)] ? 1 : 0;
        Model m = base;
        (*m.layer)[sz(kcell)] = b;
        Row& ra = m.rows[sz(a - 1)];
        Row& rb = m.rows[sz(b - 1)];
        ra[3] -= 1;
        ra[4] -= lk;
        ra[5] -= rk;
        rb[3] += 1;
        rb[4] += lk;
        rb[5] += rk;
        const std::string sql = "UPDATE rock_district SET cells = " + d(ra[3]) + ", land_cells = " + d(ra[4]) + ", rock_cells = " + d(ra[5]) + " WHERE id = " + d(a) +
                                "; UPDATE rock_district SET cells = " + d(rb[3]) + ", land_cells = " + d(rb[4]) + ", rock_cells = " + d(rb[5]) + " WHERE id = " + d(b);
        add("rk5_cell", "(" + d(kcell % n) + ", " + d(kcell / n) + ")", m, sql, m.layer);
    }
    {
        auto [m, sql] = row_edit(9, (rr[9] + 1) % 360, "joint");
        add("rk6_joint", R, m, sql);
    }
    {
        Model m = base;
        m.meta["rock.steer"] = "0";
        add("rk6_meta_steer", "-", m, "UPDATE meta SET value = '0' WHERE key = 'rock.steer'");
    }
    return out;
}
inline std::vector<std::string> reader_lines(const World& w, const Result& res, const Tuning& t) {
    std::vector<std::string> out;
    for (const Corruption& c : corruptions(w, res, t)) {
        const std::string m = tables_problem(c.model, w.elev, w.water, w.ore);
        out.push_back("reader " + c.name + " " + c.target + " : " + (m.empty() ? "ok" : m));
    }
    return out;
}

// --- golden files -----------------------------------------------------------------------------------------------------
inline std::vector<std::string> golden_lines() {
    std::vector<std::string> L;
    for (const std::string& l : file_lines(source_path("worldgen/tests/golden/p6-07a-rock.txt"))) {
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
inline std::vector<std::string> identity_with(const std::string& prefix) {
    static const std::vector<std::string> all = file_lines(source_path("worldgen/tests/golden/p6-07a-identity.txt"));
    std::vector<std::string> out;
    for (const std::string& l : all) {
        if (!l.empty() && l[0] != '#' && l.rfind(prefix, 0) == 0) out.push_back(l);
    }
    return out;
}

}  // namespace p607a_f
