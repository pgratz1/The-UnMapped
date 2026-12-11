#pragma once

// P6-02 (docs/specs/p6-02-roads-passes-sea.md r2): the C++ port of the test writer's reference
// (worldgen/tests/reference/p6_02_roads_reference.py):
//   - p602_f: the rules as pure functions and the formula vectors of golden/p6-02-roads.txt (each line exactly as the
//     reference prints it; `vectors()` returns them by name);
//   - p602_check: on a world's rows, the reader checks R1 to R13 of 13.2 (the reference's order and messages) and the
//     row invariants of 16 (items 1, 3, 5, 7a in its property form, 8, and I0's rows).

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "fa_04_checks.hpp"
#include "p6_02_api.hpp"

namespace p602_f {

using U = std::uint64_t;
using I64 = std::int64_t;
inline constexpr I64 ONE = I64{1} << 32;
inline constexpr I64 NONE_L = -1;   // a tick step
inline constexpr std::uint64_t VEC_SEED = 42;
inline constexpr std::uint8_t OCEAN = 3;

inline std::string d(I64 x) { return std::to_string(x); }
inline std::string jn(const std::vector<std::string>& xs) {   // the reference's _j: "" when empty
    std::string s;
    for (std::size_t i = 0; i < xs.size(); ++i) s += (i != 0U ? " " : "") + xs[i];
    return s;
}
inline std::string ji(const std::vector<I64>& xs) {
    std::vector<std::string> v;
    for (const I64 x : xs) v.push_back(d(x));
    return jn(v);
}
inline I64 floor_div(I64 a, I64 b) {
    const I64 q = a / b;
    return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q;
}
inline I64 clamp(I64 x, I64 lo, I64 hi) { return std::max(lo, std::min(hi, x)); }
inline bool chance_pm(U u, I64 p) { return static_cast<I64>(u >> 32U) < std::min(ONE, p * ONE / 1000); }
inline I64 q4(I64 p, I64 L) { return L == NONE_L ? p : std::min<I64>(1000, p * L); }

using Tuning = std::map<std::string, I64>;
inline Tuning defaults() { return p602api::start_tuning(); }

inline I64 warmth(I64 dv, I64 lo, I64 hi) { return clamp(floor_div((dv - lo) * 1000, hi - lo), 0, 1000); }
inline I64 trade_p(const Tuning& t, I64 rp, I64 wr, I64 L) { return q4(t.at("trade_road_permille") * rp / 1000 * wr / 1000, L); }
inline I64 opening_p(const Tuning& t, I64 rp, I64 wr, I64 L) { return q4(t.at("opening_permille") * rp / 1000 * wr / 1000, L); }
inline I64 realm_p(const Tuning& t, I64 rp, I64 L) { return q4(t.at("realm_road_permille") * rp / 1000, L); }
inline I64 pass_p(const Tuning& t, I64 rp, I64 L) { return q4(t.at("pass_road_permille") * rp / 1000, L); }
inline I64 harbour_p(const Tuning& t, I64 sea, I64 f, I64 L) {
    return q4(std::min<I64>(1000, t.at("harbour_permille") * sea / 1000 * f / 1000), L);
}
inline I64 voyage_p(const Tuning& t, I64 sea, I64 L) { return q4(t.at("voyage_permille") * sea / 1000, L); }
inline I64 telling(I64 a, I64 Y, I64 n = 3) { return (a + Y) % n; }

// --- 2, 6.4 ---------------------------------------------------------------------------------------------------------
struct Bd {
    I64 length_m = 1000, low_dm = 0, walk_pairs = 0, river_pairs = 0, pass_id = 0;
};
inline std::string border_class(const Bd& b) {
    if (b.walk_pairs > 0) return "walk";
    return b.pass_id > 0 ? "pass" : "closed";
}
inline bool is_river(const Bd& b, I64 share) { return b.length_m > 0 && b.river_pairs * 16 * 1000 >= share * b.length_m; }
inline std::optional<I64> base_cost(const Bd& b) {   // P3-05 border_cost with pass 3, river 2, share 500
    const std::string c = border_class(b);
    if (c == "closed") return std::nullopt;
    I64 cost = c == "walk" ? 1 : 3;
    if (is_river(b, 500)) cost += 2;
    return cost;
}
struct Arc {
    I64 w = 0;
    std::string work;   // "", "bridge", "pass", "cut"
};
inline std::optional<Arc> build_arc(const Bd& b, bool in_b, const Tuning& t, I64 share) {
    if (in_b) return Arc{t.at("road_cost"), ""};
    const std::string c = border_class(b);
    if (c == "walk") return is_river(b, share) ? Arc{t.at("bridge_build"), "bridge"} : Arc{t.at("road_cost"), ""};
    if (c == "pass") return Arc{t.at("pass_build"), "pass"};
    if (b.low_dm <= t.at("cut_max_height")) return Arc{t.at("cut_build"), "cut"};
    return std::nullopt;
}
inline I64 works_of(I64 cuts, I64 passes, I64 bridges) { return cuts > 0 ? 3 : passes > 0 ? 2 : bridges > 0 ? 1 : 0; }

using Key = std::pair<I64, I64>;
struct PathRes {
    std::string refused;   // "" ok, "none", "zero", "borders", "cost", "cuts"
    std::vector<I64> path;
    I64 cost = 0, borders = 0, bridges = 0, passes = 0, cuts = 0, works = 0;
};
inline PathRes search(const std::map<Key, Bd>& borders, const std::map<I64, I64>& owner, const std::set<I64>& allowed,
                      const std::set<I64>& S, const std::set<I64>& T, const std::set<Key>& B, const Tuning& t, I64 share) {
    std::map<I64, std::vector<std::pair<I64, I64>>> adj;
    for (const auto& [k, row] : borders) {
        const auto arc = build_arc(row, B.count(k) != 0U, t, share);
        if (!arc) continue;
        adj[k.first].emplace_back(k.second, arc->w);
        adj[k.second].emplace_back(k.first, arc->w);
    }
    for (auto& [u, v] : adj) std::sort(v.begin(), v.end());
    using T3 = std::tuple<I64, I64, I64>;
    std::map<I64, T3> best;   // (cost, borders, pred)
    std::set<T3> heap;        // (cost, borders, id), lazy
    for (const I64 s : S) {
        best[s] = {0, 0, 0};
        heap.insert({0, 0, s});
    }
    std::set<I64> settled;
    I64 end = 0;
    bool found = false;
    while (!heap.empty()) {
        const auto [c, n, v] = *heap.begin();
        heap.erase(heap.begin());
        if (settled.count(v) != 0U || std::get<0>(best[v]) != c || std::get<1>(best[v]) != n) continue;
        settled.insert(v);
        if (T.count(v) != 0U) {
            end = v;
            found = true;
            break;
        }
        for (const auto& [w, wt] : adj[v]) {
            const auto o = owner.find(w);
            if (settled.count(w) != 0U || allowed.count(o == owner.end() ? 0 : o->second) == 0U) continue;
            const T3 cand{c + wt, n + 1, v};
            const auto it = best.find(w);
            if (it == best.end() || cand < it->second) {
                const bool push = it == best.end() || std::get<0>(it->second) != c + wt || std::get<1>(it->second) != n + 1;
                best[w] = cand;
                if (push) heap.insert({c + wt, n + 1, w});
            }
        }
    }
    PathRes r;
    if (!found) {
        r.refused = "none";
        return r;
    }
    r.path = {end};
    while (std::get<2>(best[r.path.back()]) != 0) r.path.push_back(std::get<2>(best[r.path.back()]));
    std::reverse(r.path.begin(), r.path.end());
    r.cost = std::get<0>(best[end]);
    r.borders = static_cast<I64>(r.path.size()) - 1;
    for (std::size_t i = 0; i + 1 < r.path.size(); ++i) {
        const Key k{std::min(r.path[i], r.path[i + 1]), std::max(r.path[i], r.path[i + 1])};
        const auto arc = build_arc(borders.at(k), B.count(k) != 0U, t, share);
        if (arc->work == "bridge") ++r.bridges;
        if (arc->work == "pass") ++r.passes;
        if (arc->work == "cut") ++r.cuts;
    }
    r.works = works_of(r.cuts, r.passes, r.bridges);
    if (r.borders == 0) {
        r.refused = "zero";
    } else if (r.borders > t.at("road_max_borders")) {
        r.refused = "borders";
    } else if (r.cost > t.at("road_max_cost")) {
        r.refused = "cost";
    } else if (r.cuts > t.at("cuts_max")) {
        r.refused = "cuts";
    }
    return r;
}
inline I64 end_town(const std::vector<std::pair<I64, I64>>& towns) {
    if (towns.empty()) return 0;
    return std::min_element(towns.begin(), towns.end(), [](const auto& a, const auto& b) {
               return std::make_pair(-a.second, a.first) < std::make_pair(-b.second, b.first);
           })->first;
}

// --- 7.1, 7.2 -------------------------------------------------------------------------------------------------------
inline std::vector<I64> nb8(I64 N, I64 i) {
    std::vector<I64> out;
    const I64 x = i % N, y = i / N;
    for (I64 dy = -1; dy <= 1; ++dy) {
        for (I64 dx = -1; dx <= 1; ++dx) {
            if ((dx != 0 || dy != 0) && x + dx >= 0 && x + dx < N && y + dy >= 0 && y + dy < N) out.push_back((y + dy) * N + x + dx);
        }
    }
    return out;
}
inline I64 quay(I64 N, const std::vector<std::uint8_t>& water, I64 cell, I64 port_radius) {
    const I64 cx = cell % N, cy = cell / N, r = port_radius + 1;
    std::optional<std::pair<I64, I64>> best;
    for (I64 y = std::max<I64>(0, cy - r); y < std::min(N, cy + r + 1); ++y) {
        for (I64 x = std::max<I64>(0, cx - r); x < std::min(N, cx + r + 1); ++x) {
            const I64 i = y * N + x;
            if (water[static_cast<std::size_t>(i)] != 0) continue;
            const auto ns = nb8(N, i);
            if (!std::any_of(ns.begin(), ns.end(), [&](I64 j) { return water[static_cast<std::size_t>(j)] == OCEAN; })) continue;
            const std::pair<I64, I64> k{std::max(std::abs(x - cx), std::abs(y - cy)), i};
            if (!best || k < *best) best = k;
        }
    }
    return best ? best->second : -1;
}
inline std::vector<std::pair<I64, I64>> lane_list(I64 N, const std::vector<std::uint8_t>& water,
                                                  const std::vector<std::uint16_t>& region, I64 q, I64 sail,
                                                  const std::set<I64>& coastal) {
    std::map<I64, I64> dist;
    std::vector<I64> queue;
    for (const I64 j : nb8(N, q)) {
        if (water[static_cast<std::size_t>(j)] == OCEAN && dist.count(j) == 0U) {
            dist[j] = 1;
            queue.push_back(j);
        }
    }
    for (std::size_t h = 0; h < queue.size(); ++h) {
        const I64 o = queue[h];
        if (dist[o] >= sail) continue;
        for (const I64 j : nb8(N, o)) {
            if (water[static_cast<std::size_t>(j)] == OCEAN && dist.count(j) == 0U) {
                dist[j] = dist[o] + 1;
                queue.push_back(j);
            }
        }
    }
    std::map<I64, I64> reach;
    for (const auto& [o, dd] : dist) {
        for (const I64 j : nb8(N, o)) {
            const I64 c = region[static_cast<std::size_t>(j)];
            if (c != 0 && (reach.count(c) == 0U || dd < reach[c])) reach[c] = dd;
        }
    }
    std::vector<std::pair<I64, I64>> out;
    const I64 rq = region[static_cast<std::size_t>(q)];
    for (const auto& [c, r] : reach) {
        if (c != rq && coastal.count(c) != 0U) out.emplace_back(c, r);
    }
    return out;
}
struct Motive {
    I64 code = 0;
    std::string factor;   // "1000" for motive 3
};
inline std::optional<Motive> harbour_motive(bool alone, bool other, I64 trade_event) {
    if (alone && other) return Motive{1, "harbour_alone_permille"};
    if (trade_event != 0) return Motive{2, "harbour_trade_permille"};
    if (other) return Motive{3, "1000"};
    return std::nullopt;
}
struct Cand {
    I64 L = 0, C = 0, reach = 0;
};
inline std::vector<Cand> voyage_candidates(const std::vector<std::pair<I64, I64>>& lanes, const std::map<I64, I64>& lm, I64 home,
                                           const std::set<I64>& voyaged) {
    std::map<I64, std::pair<I64, I64>> best;   // L -> (reach, C)
    for (const auto& [c, r] : lanes) {
        const I64 L = lm.at(c);
        if (L == home || voyaged.count(L) != 0U) continue;
        if (best.count(L) == 0U || std::make_pair(r, c) < best[L]) best[L] = {r, c};
    }
    std::vector<Cand> out;
    for (const auto& [L, rc] : best) out.push_back(Cand{L, rc.second, rc.first});
    std::sort(out.begin(), out.end(), [](const Cand& a, const Cand& b) { return std::make_pair(a.reach, a.L) < std::make_pair(b.reach, b.L); });
    return out;
}

// --- 5.2 --------------------------------------------------------------------------------------------------------------
using E5 = std::tuple<I64, I64, I64, I64, I64>;   // u, v, cost, kind, event
inline std::map<I64, std::vector<std::tuple<I64, I64, I64, I64>>> merge_graph(const std::vector<E5>& edges) {
    std::map<Key, std::tuple<I64, I64, I64>> best;
    for (const auto& [u, v, c, k, e] : edges) {
        for (const Key ab : {Key{u, v}, Key{v, u}}) {
            const std::tuple<I64, I64, I64> x{c, k, e};
            const auto it = best.find(ab);
            if (it == best.end() || x < it->second) best[ab] = x;
        }
    }
    std::map<I64, std::vector<std::tuple<I64, I64, I64, I64>>> g;
    for (const auto& [ab, x] : best) g[ab.first].emplace_back(ab.second, std::get<0>(x), std::get<1>(x), std::get<2>(x));
    return g;
}

// --- 8, 9 -------------------------------------------------------------------------------------------------------------
inline std::optional<I64> ending_reason(bool ended, bool ruined, bool lost, bool idle) {
    if (ended) return 2;
    if (ruined) return 0;
    if (lost) return 1;
    if (idle) return 3;
    return std::nullopt;
}
inline bool idle_due(std::optional<I64> start, I64 Y, I64 iy) { return start.has_value() && Y - *start >= iy; }
inline I64 enrich(I64 W, I64 rich, I64 rmax) { return std::min(rmax, rich * W); }
inline I64 enriched_share(I64 share, I64 e) { return share * (1000 + e) / 1000; }

inline I64 win_p(I64 A, I64 D, I64 dv, I64 mx, I64 my) {   // FA-04a 1.3
    const I64 a2 = A * mx / 1000, d1 = D * dv / 1000, d2 = d1 * my / 1000;
    return a2 + d2 > 0 ? a2 * 1000 / (a2 + d2) : 500;
}
struct GateB {
    I64 p0 = 0, pg = 0, F = 0;
};
inline GateB gate_battle(I64 A, I64 D, I64 dv, I64 G, I64 mx, I64 my, I64 floor) {
    const I64 p0 = win_p(A, D, dv, mx, my), pg = win_p(A, D, dv + G, mx, my);
    return {p0, pg, std::max(pg, std::min(p0, floor))};
}
inline I64 siege_p(I64 left, I64 g) { return left + g > 0 ? left * 1000 / (left + g) : 0; }
inline std::pair<I64, I64> gate_siege(I64 left, I64 g, I64 G, I64 floor) {
    const I64 gg = g * (1000 + G) / 1000;
    return {gg, std::max(siege_p(left, gg), std::min(siege_p(left, g), floor))};
}
inline std::pair<I64, I64> gate_sack(I64 pm, I64 G, I64 floor) {
    const I64 sg = pm * 1000 / (1000 + G);
    return {sg, std::max(sg, std::min(pm, floor))};
}
inline bool over_built_way(I64 frm, I64 region, I64 ek, I64 ee, const std::string& cls, I64 base_reach_cost) {
    if (frm == region) return false;
    if (!(ek == 1 || (ek == 0 && ee > 0 && cls == "closed"))) return false;
    return base_reach_cost == -1;
}
inline I64 gate_value(bool over, I64 G, bool y_won, I64 region, I64 Y) {
    if (!over) return 0;
    const I64 t = (region + Y) % 2;
    if (G > 0) return y_won ? 1 + t : 3 + t;
    return y_won ? 5 : 6;
}
inline std::set<I64> reach_within(const std::map<I64, std::vector<I64>>& adj, const std::vector<I64>& pres, I64 h) {
    std::set<I64> seen(pres.begin(), pres.end());
    std::vector<I64> frontier(pres.begin(), pres.end());
    std::sort(frontier.begin(), frontier.end());
    for (I64 i = 0; i < h; ++i) {
        std::vector<I64> nxt;
        for (const I64 u : frontier) {
            const auto it = adj.find(u);
            if (it == adj.end()) continue;
            for (const I64 v : it->second) {
                if (seen.insert(v).second) nxt.push_back(v);
            }
        }
        std::sort(nxt.begin(), nxt.end());
        frontier = nxt;
    }
    return seen;
}

struct PinEv {
    I64 e = 0;
    std::string key;
    I64 civ = 0, cuts = 0;   // civ: a 142's builder (the civilization otherwise); cuts: a 142's `cuts`, else 0
};
// 11.2 P_R as amended by L-R13: part 1, every 146, 147, 143 and 142 with cuts > 0 in ascending id while fewer than
// SUMMARY_ROADS_PINNED are taken; part 2, each builder's earliest 142 in ascending id, skipped when taken in part 1,
// while fewer than SUMMARY_FIRST_ROADS_PINNED are added by part 2.
inline std::vector<I64> summary_pins(std::vector<PinEv> evs) {
    std::sort(evs.begin(), evs.end(), [](const PinEv& a, const PinEv& b) { return a.e < b.e; });
    std::vector<I64> out;
    for (const PinEv& x : evs) {
        if (static_cast<I64>(out.size()) >= p602api::SUMMARY_ROADS_PINNED) break;
        if (x.key == "landfall" || x.key == "sea_route_opened" || x.key == "pass_improved" ||
            (x.key == "road_built" && x.cuts > 0)) {
            out.push_back(x.e);
        }
    }
    std::set<I64> seen;
    I64 added = 0;
    for (const PinEv& x : evs) {
        if (x.key != "road_built" || !seen.insert(x.civ).second) continue;
        if (std::find(out.begin(), out.end(), x.e) != out.end()) continue;
        if (added >= p602api::SUMMARY_FIRST_ROADS_PINNED) break;
        out.push_back(x.e);
        ++added;
    }
    return out;
}
// L-R12: the 142's `opener` (hewn: the builder's race has gate_defense_permille > 0).
inline I64 road_opener(I64 motive, I64 tell, bool hewn) {
    if (motive == 1) return hewn ? 3 + tell % 2 : tell;
    return 2 * motive + 1 + (hewn ? 1 : 0);
}
inline I64 choice_words(const std::string& t, const std::string& key) {
    const std::size_t a = t.find("{" + key + "?");
    if (a == std::string::npos) return 0;
    I64 depth = 0, n = 1;
    for (std::size_t i = a; i < t.size(); ++i) {
        if (t[i] == '{') ++depth;
        if (t[i] == '}' && --depth == 0) return n;
        if (t[i] == '|' && depth == 1) ++n;
    }
    return -1;
}

// --- the vectors' hand-made inputs (as the reference's generators) ---------------------------------------------------
inline Bd vec_border(I64 a, I64 b, I64 k) {
    const I64 c = (7 * a + 3 * b + k) % 6;
    Bd row;
    if (c <= 2) row.walk_pairs = 5;
    if (c == 3 || c == 4) row.pass_id = 10 * a + b;
    if (c == 2 || c == 4) row.river_pairs = 32;
    if (c == 0 || c == 3) row.river_pairs = 31;
    if (c == 5) row.low_dm = k % 2 == 0 ? 12500 : 12501;
    return row;
}
inline std::map<Key, Bd> vec_grid(I64 W, I64 H, I64 k) {
    std::map<Key, Bd> b;
    for (I64 y = 0; y < H; ++y) {
        for (I64 x = 0; x < W; ++x) {
            const I64 r = y * W + x + 1;
            if (x + 1 < W) b[{r, r + 1}] = vec_border(r, r + 1, k);
            if (y + 1 < H) b[{r, r + W}] = vec_border(r, r + W, k);
        }
    }
    return b;
}
struct SearchCase {
    std::string label;
    std::map<Key, Bd> borders;
    std::map<I64, I64> owner;
    std::set<I64> allowed, S, T;
    std::set<Key> B;
    Tuning t;
};
inline std::vector<SearchCase> search_cases() {
    std::vector<SearchCase> out;
    const std::vector<std::array<I64, 3>> limits = {{6, 24, 2}, {3, 10, 0}, {15, 1000, 15}, {15, 6, 15}};
    const std::vector<std::pair<I64, I64>> grids = {{3, 3}, {4, 3}, {5, 4}, {6, 5}};
    for (const auto& [W, H] : grids) {
        const I64 n = W * H;
        for (I64 k = 0; k < 6; ++k) {
            const auto borders = vec_grid(W, H, k);
            std::map<I64, I64> owner;
            for (I64 r = 1; r <= n; ++r) owner[r] = (5 * r + k) % 4;
            std::set<Key> B;
            for (const auto& [key, row] : borders) {
                (void)row;
                if ((key.first + key.second + k) % 7 == 0) B.insert(key);
            }
            for (std::size_t li = 0; li < limits.size(); ++li) {
                Tuning t = defaults();
                t["road_max_borders"] = limits[li][0];
                t["road_max_cost"] = limits[li][1];
                t["cuts_max"] = limits[li][2];
                for (I64 mode = 0; mode < 3; ++mode) {
                    SearchCase c;
                    c.label = d(W) + " " + d(H) + " " + d(k) + " " + d(static_cast<I64>(li)) + " " + d(mode);
                    c.borders = borders;
                    c.owner = owner;
                    c.B = B;
                    c.t = t;
                    if (mode == 0) {
                        c.S = k % 2 != 0 ? std::set<I64>{1, 2} : std::set<I64>{1};
                        c.T = k % 3 == 0 ? std::set<I64>{n, n - 1} : std::set<I64>{n};
                        c.allowed = {0, 1, 2};
                    } else if (mode == 1) {
                        c.S = {1};
                        c.T = {n};
                        c.allowed = {0, 1};
                    } else {
                        c.S = {1, n};
                        c.T = {n};
                        c.allowed = {0, 1, 2};
                    }
                    out.push_back(std::move(c));
                }
            }
        }
    }
    return out;
}
inline std::string search_line(const std::string& label, const PathRes& r) {
    if (r.refused == "none") return label + " -> none";
    return label + " -> " + (r.refused.empty() ? std::string("ok") : r.refused) + " path " + ji(r.path) + " cost " + d(r.cost) +
           " borders " + d(r.borders) + " bridges " + d(r.bridges) + " passes " + d(r.passes) + " cuts " + d(r.cuts) +
           " works " + d(r.works);
}
struct TieCase {
    std::string label;
    std::map<Key, Bd> borders;
    std::set<I64> S, T;
};
inline std::vector<TieCase> tie_cases() {
    const Bd walk{1000, 0, 5, 0, 0};
    const Bd river{1000, 0, 5, 40, 0};
    const Bd pas{1000, 0, 0, 0, 7};
    return {{"diamond", {{{1, 2}, walk}, {{1, 3}, walk}, {{2, 4}, walk}, {{3, 4}, walk}}, {1}, {4}},
            {"late-smaller-pred", {{{1, 2}, river}, {{1, 3}, walk}, {{2, 4}, walk}, {{3, 4}, river}}, {1}, {4}},
            {"cheaper-longer", {{{1, 2}, pas}, {{2, 5}, walk}, {{1, 3}, walk}, {{3, 4}, walk}, {{4, 5}, walk}}, {1}, {5}},
            {"fewer-borders",
             {{{1, 2}, river}, {{2, 5}, walk}, {{1, 3}, walk}, {{3, 4}, walk}, {{4, 6}, walk}, {{5, 6}, walk}},
             {1},
             {5}},
            {"two-sources", {{{1, 3}, walk}, {{2, 3}, walk}, {{3, 4}, walk}}, {1, 2}, {4}},
            {"two-targets", {{{1, 2}, walk}, {{2, 3}, walk}, {{2, 4}, walk}}, {1}, {3, 4}}};
}

inline constexpr I64 LANE_N = 32;
struct LaneMap {
    std::vector<std::uint8_t> water;
    std::vector<std::uint16_t> region;
};
inline LaneMap lane_map() {
    const I64 N = LANE_N;
    LaneMap m;
    m.water.assign(static_cast<std::size_t>(N * N), OCEAN);
    m.region.assign(static_cast<std::size_t>(N * N), 0);
    for (I64 y = 0; y < N; ++y) {
        for (I64 x = 0; x < N; ++x) {
            const auto i = static_cast<std::size_t>(y * N + x);
            if (x >= 3 && x <= 12 && y >= 4 && y <= 14) {
                m.water[i] = 0;
                m.region[i] = static_cast<std::uint16_t>(x < 8 ? 1 : 2);
            } else if (x >= 20 && x <= 28 && y >= 6 && y <= 20) {
                m.water[i] = 0;
                m.region[i] = static_cast<std::uint16_t>(y < 13 ? 3 : 4);
            } else if (x >= 16 && x <= 17 && y >= 25 && y <= 26) {
                m.water[i] = 0;
                m.region[i] = 5;
            }
        }
    }
    m.water[static_cast<std::size_t>(9 * N + 5)] = 2;
    m.water[static_cast<std::size_t>(15 * N + 24)] = 1;
    return m;
}
inline std::map<I64, I64> lane_coast(const LaneMap& m) {
    std::map<I64, I64> coast;
    for (I64 i = 0; i < LANE_N * LANE_N; ++i) {
        const auto u = static_cast<std::size_t>(i);
        if (m.water[u] == OCEAN || m.region[u] == 0) continue;
        const auto ns = nb8(LANE_N, i);
        if (std::any_of(ns.begin(), ns.end(), [&](I64 j) { return m.water[static_cast<std::size_t>(j)] == OCEAN; })) ++coast[m.region[u]];
    }
    return coast;
}
inline std::vector<std::string> lane_lines() {
    const LaneMap m = lane_map();
    auto coast = lane_coast(m);
    const std::map<I64, I64> landmass = {{1, 1}, {2, 1}, {3, 2}, {4, 2}, {5, 3}};
    std::vector<std::string> out;
    std::vector<std::string> cs;
    for (I64 r = 1; r <= 5; ++r) cs.push_back(d(r) + ":" + d(coast[r]));
    out.push_back("coast " + jn(cs));
    const std::vector<std::pair<I64, I64>> towns = {{5, 5}, {12, 14}, {8, 9}, {20, 6}, {28, 20}, {24, 13}, {16, 25}, {14, 14}};
    for (const I64 cmin : {8, 32}) {
        std::set<I64> coastal;
        for (I64 r = 1; r <= 5; ++r) {
            if (coast[r] >= cmin && r != 5) coastal.insert(r);
        }
        for (const auto& [tx, ty] : towns) {
            const I64 q = quay(LANE_N, m.water, ty * LANE_N + tx, 3);
            if (q < 0) {
                out.push_back(d(cmin) + " " + d(tx) + " " + d(ty) + " -> no quay");
                continue;
            }
            for (const I64 sail : {1, 2, 4, 7, 8, 12, 40}) {
                const auto lanes = lane_list(LANE_N, m.water, m.region, q, sail, coastal);
                const auto cands = voyage_candidates(lanes, landmass, landmass.at(m.region[static_cast<std::size_t>(q)]), {});
                std::vector<std::string> ls, cv;
                for (const auto& [c, r] : lanes) ls.push_back(d(c) + ":" + d(r));
                for (const Cand& c : cands) cv.push_back(d(c.L) + "/" + d(c.C) + "/" + d(c.reach));
                out.push_back(d(cmin) + " " + d(tx) + " " + d(ty) + " " + d(sail) + " -> quay " + d(q) + " lanes " +
                              (ls.empty() ? "-" : jn(ls)) + " cands " + (cv.empty() ? "-" : jn(cv)));
            }
        }
    }
    return out;
}
inline std::vector<E5> merge_edges(I64 k) {
    std::vector<E5> edges;
    for (I64 u = 1; u <= 6; ++u) {
        for (I64 v = u + 1; v <= 6; ++v) {
            const I64 m = (u * 5 + v * 3 + k) % 9;
            if (m < 4) edges.emplace_back(u, v, 1 + (m + k) % 3, m, (m == 0 && (u + k) % 2 != 0) ? 0 : 100 + u * 10 + v);
            if (m == 1 && k % 2 == 0) edges.emplace_back(v, u, 1 + (m + k + 1) % 3, 3, 200 + u * 10 + v);
            if (m == 2 && k % 3 == 0) edges.emplace_back(u, v, 1 + (m + k) % 3, m, 50 + u);
        }
    }
    return edges;
}
inline std::string merged_text(const std::vector<std::tuple<I64, I64, I64, I64>>& list) {
    std::vector<std::string> xs;
    for (const auto& [v, c, k, e] : list) xs.push_back(d(v) + ":" + d(c) + ":" + d(k) + ":" + d(e));
    return jn(xs);
}

// The formula vectors, by name, each line exactly as the reference prints it.
inline std::map<std::string, std::vector<std::string>> vectors() {
    std::map<std::string, std::vector<std::string>> v;
    for (const auto& [lo, hi] : std::vector<std::pair<I64, I64>>{{-100, 150}, {0, 1000}, {-2000, 2000}}) {
        for (const I64 x : {-3000, -300, -101, -100, -99, 0, 25, 149, 150, 151, 400, 999, 3000}) {
            v["warmth"].push_back(d(x) + " " + d(lo) + " " + d(hi) + " -> " + d(warmth(x, lo, hi)));
        }
    }
    const Tuning t = defaults();
    for (const I64 L : {NONE_L, I64{1}, I64{7}, I64{40}, I64{1000}}) {
        const std::string Ls = L == NONE_L ? "-" : d(L);
        for (const I64 rp : {0, 50, 150, 300, 600, 1000}) {
            for (const I64 wr : {0, 1, 333, 1000}) {
                v["chances"].push_back("trade " + Ls + " " + d(rp) + " " + d(wr) + " -> " + d(trade_p(t, rp, wr, L)));
                v["chances"].push_back("opening " + Ls + " " + d(rp) + " " + d(wr) + " -> " + d(opening_p(t, rp, wr, L)));
            }
            v["chances"].push_back("realm " + Ls + " " + d(rp) + " -> " + d(realm_p(t, rp, L)));
            v["chances"].push_back("pass " + Ls + " " + d(rp) + " -> " + d(pass_p(t, rp, L)));
            v["chances"].push_back("voyage " + Ls + " " + d(rp) + " -> " + d(voyage_p(t, rp, L)));
            for (const I64 f : {t.at("harbour_alone_permille"), t.at("harbour_trade_permille"), I64{1000}}) {
                v["chances"].push_back("harbour " + Ls + " " + d(rp) + " " + d(f) + " -> " + d(harbour_p(t, rp, f, L)));
            }
        }
    }
    {
        Tuning t2 = t;
        t2["harbour_permille"] = 1000;
        for (const I64 f : {999, 10000}) v["chances"].push_back("harbour-max " + d(f) + " -> " + d(harbour_p(t2, 1000, f, NONE_L)));
    }
    for (const I64 p : {0, 1, 30, 500, 999, 1000}) {
        const I64 q = std::min(p * ONE / 1000, ONE - 1);
        for (const U u : {U{0}, static_cast<U>(q) << 32U, q != 0 ? static_cast<U>(q - 1) << 32U : U{0},
                          static_cast<U>(ONE - 1) << 32U}) {
            v["chance_pm"].push_back(std::to_string(u) + " " + d(p) + " -> " + d(chance_pm(u, p) ? 1 : 0));
        }
    }
    for (const std::string& s : p602api::streams()) {
        for (const auto& [y, a, b, k] : std::vector<std::array<I64, 4>>{{0, 1, 2, 1}, {1999, 2, 1, 2}, {4000, 7, 31, 3},
                                                                        {4000, 7, 1234567, 4}, {12000, 3, 9, 0}}) {
            const U u = fa03_f::D(VEC_SEED, s, y, a, b, k);
            v["draws"].push_back(s + " " + d(y) + " " + d(a) + " " + d(b) + " " + d(k) + " -> " + std::to_string(u) + " " +
                                 d(chance_pm(u, 300) ? 1 : 0));
        }
    }
    for (I64 k = 0; k < 6; ++k) {
        for (const auto& [a, b] : std::vector<Key>{{1, 2}, {1, 4}, {2, 3}, {5, 9}, {7, 8}, {11, 12}, {13, 17}}) {
            const Bd row = vec_border(a, b, k);
            const auto arc = build_arc(row, false, t, 500);
            const auto bc = base_cost(row);
            v["borders"].push_back(d(k) + " " + d(a) + " " + d(b) + " -> " + border_class(row) + " " + (is_river(row, 500) ? "1" : "0") +
                                   " " + (bc ? d(*bc) : "-") + " " + (arc ? d(arc->w) : "-") + " " +
                                   (!arc || arc->work.empty() ? std::string("-") : arc->work));
        }
    }
    for (const SearchCase& c : search_cases()) {
        v["search"].push_back(search_line(c.label, search(c.borders, c.owner, c.allowed, c.S, c.T, c.B, c.t, 500)));
    }
    for (const TieCase& c : tie_cases()) v["ties"].push_back(search_line(c.label, search(c.borders, {}, {0}, c.S, c.T, {}, t, 500)));
    for (const auto& ts : std::vector<std::vector<std::pair<I64, I64>>>{
             {{4, 100}, {2, 100}, {9, 50}}, {{7, 10}}, {{3, 5}, {1, 6}}, {{5, 0}, {6, 0}}, {}}) {
        std::vector<std::string> xs;
        for (const auto& [id, pop] : ts) xs.push_back(d(id) + ":" + d(pop));
        v["ends"].push_back(jn(xs) + " -> " + d(end_town(ts)));
    }
    v["lanes"] = lane_lines();
    for (const int alone : {0, 1}) {
        for (const int other : {0, 1}) {
            for (const I64 te : {0, 17}) {
                const auto m = harbour_motive(alone != 0, other != 0, te);
                v["harbour_motive"].push_back(d(alone) + " " + d(other) + " " + d(te) + " -> " +
                                              (m ? d(m->code) + " " + m->factor : std::string("-")));
            }
        }
    }
    {
        const std::vector<std::pair<I64, I64>> lanes = {{2, 5}, {3, 9}, {4, 2}, {6, 9}, {7, 1}, {8, 30}};
        const std::map<I64, I64> lm = {{2, 1}, {3, 2}, {4, 3}, {6, 2}, {7, 4}, {8, 3}};
        for (const I64 home : {1, 2, 5}) {
            for (const auto& voy : std::vector<std::vector<I64>>{{}, {3}, {2, 4}, {1, 2, 3, 4}}) {
                const auto c = voyage_candidates(lanes, lm, home, std::set<I64>(voy.begin(), voy.end()));
                std::vector<std::string> cs;
                for (const Cand& x : c) cs.push_back(d(x.L) + "/" + d(x.C) + "/" + d(x.reach));
                v["voyages"].push_back(d(home) + " " + (voy.empty() ? std::string("-") : ji(voy)) + " -> " +
                                       (cs.empty() ? std::string("-") : jn(cs)));
            }
        }
    }
    for (I64 k = 0; k < 8; ++k) {
        for (const auto& [u, list] : merge_graph(merge_edges(k))) v["merge"].push_back(d(k) + " " + d(u) + " -> " + merged_text(list));
    }
    for (const auto& [rich, rmax] : std::vector<Key>{{150, 300}, {0, 300}, {150, 0}, {400, 1000}, {1000, 1000}}) {
        for (I64 W = 0; W < 5; ++W) {
            const I64 e = enrich(W, rich, rmax);
            std::vector<std::string> xs;
            for (const I64 s : {0, 1, 7, 999, 1000, 123456}) xs.push_back(d(enriched_share(s, e)));
            v["enrich"].push_back(d(rich) + " " + d(rmax) + " " + d(W) + " -> " + d(e) + " " + jn(xs));
        }
    }
    for (const I64 iy : {1, 100, 300}) {
        for (const std::optional<I64> s : {std::optional<I64>{}, std::optional<I64>{0}, std::optional<I64>{4000}}) {
            for (const I64 Y : {0, 99, 100, 299, 300, 4100, 4299, 4300, 4301}) {
                v["idle"].push_back((s ? d(*s) : std::string("-")) + " " + d(Y) + " " + d(iy) + " -> " + (idle_due(s, Y, iy) ? "1" : "0"));
            }
        }
    }
    for (const int a : {0, 1}) {
        for (const int b : {0, 1}) {
            for (const int c : {0, 1}) {
                for (const int e : {0, 1}) {
                    const auto r = ending_reason(a != 0, b != 0, c != 0, e != 0);
                    v["ending"].push_back(d(a) + " " + d(b) + " " + d(c) + " " + d(e) + " -> " + (r ? d(*r) : std::string("-")));
                }
            }
        }
    }
    for (const auto& [dv, my] : std::vector<Key>{{1000, 1000}, {1500, 1000}, {2000, 1000}, {1000, 2320}, {1500, 2320}, {2000, 2320}}) {
        const GateB g = gate_battle(1000, 1000, dv, 350, 1000, my, 200);
        v["gate_table"].push_back(d(dv) + " " + d(my) + " -> " + d(g.p0) + " " + d(g.pg) + " " + d(g.F));
    }
    for (const I64 A : {0, 500, 1000, 2000}) {
        for (const I64 D : {500, 1000, 2000}) {
            for (const I64 dv : {1000, 1500, 2000, 2350}) {
                for (const I64 G : {0, 200, 350, 600}) {
                    for (const I64 mx : {1000, 1300, 2320}) {
                        for (const I64 my : {1000, 1300, 2320}) {
                            for (const I64 fl : {0, 200, 500}) {
                                const GateB g = gate_battle(A, D, dv, G, mx, my, fl);
                                v["gate_grid"].push_back(d(A) + " " + d(D) + " " + d(dv) + " " + d(G) + " " + d(mx) + " " + d(my) +
                                                         " " + d(fl) + " -> " + d(g.p0) + " " + d(g.pg) + " " + d(g.F));
                            }
                        }
                    }
                }
            }
        }
    }
    for (const I64 left : {0, 1, 100, 500, 2000}) {
        for (const I64 g : {0, 1, 100, 700, 5000}) {
            for (const I64 G : {0, 350, 600, 1000}) {
                for (const I64 fl : {0, 200, 500}) {
                    const auto [gg, ps] = gate_siege(left, g, G, fl);
                    v["siege"].push_back(d(left) + " " + d(g) + " " + d(G) + " " + d(fl) + " -> " + d(gg) + " " + d(ps));
                }
            }
        }
    }
    for (const I64 pm : {0, 1, 100, 199, 200, 270, 500, 1000}) {
        for (const I64 G : {0, 350, 600, 1000}) {
            for (const I64 fl : {0, 200, 500}) {
                const auto [sg, c] = gate_sack(pm, G, fl);
                v["sack"].push_back(d(pm) + " " + d(G) + " " + d(fl) + " -> " + d(sg) + " " + d(c));
            }
        }
    }
    for (const int same : {0, 1}) {
        for (I64 ek = 0; ek < 4; ++ek) {
            for (const I64 ee : {0, 9}) {
                for (const std::string cls : {"walk", "pass", "closed", "-"}) {
                    for (const I64 bc : {-1, 0, 4}) {
                        const I64 frm = 3, reg = same != 0 ? 3 : 4;
                        v["approach"].push_back(d(same) + " " + d(ek) + " " + d(ee) + " " + cls + " " + d(bc) + " -> " +
                                                (over_built_way(frm, reg, ek, ee, cls, bc) ? "1" : "0"));
                    }
                }
            }
        }
    }
    for (const int o : {0, 1}) {
        for (const I64 G : {0, 350}) {
            for (const int yw : {0, 1}) {
                for (const I64 r : {4, 5}) {
                    for (const I64 Y : {100, 101}) {
                        v["gate_value"].push_back(d(o) + " " + d(G) + " " + d(yw) + " " + d(r) + " " + d(Y) + " -> " +
                                                  d(gate_value(o != 0, G, yw != 0, r, Y)));
                    }
                }
            }
        }
    }
    {
        const std::map<I64, std::vector<I64>> adj = {{1, {2}}, {2, {1, 3, 5}}, {3, {2, 4}}, {4, {3, 6}}, {5, {2}}, {6, {4}}};
        for (const auto& pres : std::vector<std::vector<I64>>{{1}, {5}, {1, 6}, {3, 5}}) {
            for (const I64 h : {0, 1, 2, 3, 5}) {
                const auto s = reach_within(adj, pres, h);
                v["reach"].push_back(ji(pres) + " " + d(h) + " -> " + ji(std::vector<I64>(s.begin(), s.end())));
            }
        }
    }
    {
        const std::vector<std::string> keys = {"road_built",   "pass_improved",    "voyage",     "landfall",
                                               "harbour_built", "sea_route_opened", "road_built", "road_abandoned"};
        for (const I64 n : {0, 3, 7, 12, 30}) {
            std::vector<PinEv> evs;
            for (I64 e = 1; e <= n; ++e) {
                const std::string& k = keys[static_cast<std::size_t>((e * 3 + n) % 8)];
                evs.push_back(PinEv{e, k, 1 + (e + n) % 7, k == "road_built" ? (e + n) % 3 : 0});
            }
            const auto p = summary_pins(evs);
            v["pins"].push_back(d(n) + " -> " + (p.empty() ? std::string("-") : ji(p)));
        }
    }
    for (const I64 m : {1, 2, 3, 4}) {
        for (const I64 tl : {0, 1, 2}) {
            for (const I64 h : {0, 1}) v["opener"].push_back(d(m) + " " + d(tl) + " " + d(h) + " -> " + d(road_opener(m, tl, h != 0)));
        }
    }
    for (const I64 a : {0, 1, 7, 123}) {
        for (const I64 Y : {0, 1, 2, 4999}) v["telling"].push_back(d(a) + " " + d(Y) + " -> " + d(telling(a, Y)) + " " + d(telling(a, Y, 2)));
    }
    for (const p602api::Choice& c : p602api::structure()) {
        v["structure"].push_back(d(c.kind) + " " + c.key + " " + d(choice_words(p602api::templates().at(c.kind), c.key)));
    }
    v["structure"].push_back("clause landing " + d(choice_words(std::string(p602api::LANDING_CLAUSE), "landing")));
    v["structure"].push_back("clause gate " + d(choice_words(std::string(p602api::GATE_CLAUSE), "gate")));
    return v;
}

}  // namespace p602_f

namespace p602_check {

using p508_check::I;
using p508_check::null_at;
using p508_check::Row;
using p508_check::S;
using p602_f::d;
using I64 = std::int64_t;
namespace db = worldgen::db;

// A world's rows: FA-04's indexes, and the region, region_border and pass tables.
struct World {
    fa04_check::World f;
    std::map<I64, const Row*> region, pass, harbours;
    std::map<std::pair<I64, I64>, const Row*> border;
    std::vector<Row> region_rows, border_rows, pass_rows;
    std::vector<const Row*> rel;

    [[nodiscard]] const p508_check::World& w() const { return f.x.w; }
    [[nodiscard]] bool has(I64 e) const { return w().ev.count(e) != 0U; }
    [[nodiscard]] std::string key(I64 e) const { return has(e) ? f.x.key(e) : std::string(); }
    [[nodiscard]] std::optional<I64> year(I64 e) const {
        return has(e) ? std::optional<I64>(w().ev.at(e).year) : std::nullopt;
    }
    [[nodiscard]] std::vector<I64> role(I64 e, const std::string& r) const { return has(e) ? w().role(e, r) : std::vector<I64>{}; }
    [[nodiscard]] I64 one(I64 e, const std::string& r) const {
        const auto v = role(e, r);
        return v.empty() ? 0 : v.front();
    }
    [[nodiscard]] std::optional<I64> val(I64 e, const std::string& k) const { return has(e) ? w().val(e, k) : std::nullopt; }
    [[nodiscard]] std::vector<I64> causes(I64 e) const { return f.causes(e); }
    [[nodiscard]] std::vector<I64> of(const std::string& k) const { return f.of(k); }
    [[nodiscard]] std::optional<I64> landmass(I64 r) const {
        const auto it = region.find(r);
        return it == region.end() ? std::nullopt : std::optional<I64>(I(*it->second, 9));
    }
    [[nodiscard]] const Row* bord(I64 a, I64 b) const {
        const auto it = border.find({std::min(a, b), std::max(a, b)});
        return it == border.end() ? nullptr : it->second;
    }
    [[nodiscard]] std::string cls(I64 a, I64 b) const {
        const Row* x = bord(a, b);
        if (x == nullptr) return "";
        return I(*x, 6) > 0 ? "walk" : I(*x, 9) > 0 ? "pass" : "closed";
    }
    [[nodiscard]] std::vector<const Row*> rows(const std::string& kind) const {
        std::vector<const Row*> out;
        for (const Row* q : rel) {
            if (S(*q, 4) == kind) out.push_back(q);
        }
        return out;
    }
    [[nodiscard]] static bool open_at(const Row& s, I64 y) { return I(s, 9) <= y && (null_at(s, 11) || I(s, 11) > y); }
    [[nodiscard]] I64 owner_at(I64 u, I64 y) const { return f.x.owner_at(u, y); }
    [[nodiscard]] const Row* civ(I64 c) const {
        const auto it = w().civ.find(c);
        return it == w().civ.end() ? nullptr : it->second;
    }
    [[nodiscard]] const Row* stl(I64 s) const {
        const auto it = w().stl.find(s);
        return it == w().stl.end() ? nullptr : it->second;
    }
    [[nodiscard]] std::set<I64> entities(I64 e, I64 type) const {
        std::set<I64> out;
        const auto it = f.x.parts.find(e);
        if (it == f.x.parts.end()) return out;
        for (const auto& p : it->second) {
            if (p.type == type) out.insert(p.entity);
        }
        return out;
    }
};

inline World rows_of(const std::string& path) {
    World W;
    W.f = fa04_check::rows_of(path);
    const db::WorldReader r = chrono_test::open_world(path);
    for (const auto& [name, dst] : std::vector<std::pair<const char*, std::vector<Row>*>>{
             {"region", &W.region_rows}, {"region_border", &W.border_rows}, {"pass", &W.pass_rows}}) {
        auto rows = r.table_rows(name);
        REQUIRE_MESSAGE(rows.ok(), "cannot read table " << name);
        *dst = std::move(rows).value();
    }
    for (const Row& q : W.region_rows) W.region[I(q, 0)] = &q;
    for (const Row& q : W.border_rows) W.border[{I(q, 0), I(q, 1)}] = &q;
    for (const Row& q : W.pass_rows) W.pass[I(q, 0)] = &q;
    for (const auto& [id, s] : W.w().site) {
        if (I(*s, 2) == p602api::SITE_HARBOUR) W.harbours[id] = s;
    }
    W.rel = W.f.x.rel;
    return W;
}

inline std::string ev_at(I64 e) { return "corrupt table 'event': row " + d(e) + ": "; }
inline std::string site_at(I64 s) { return "corrupt table 'site': row " + d(s) + ": "; }
inline std::string rel_at(const Row& q) { return fa03_check::rel_at(q); }
inline bool is_battle(const std::string& k) { return k == "battle" || k == "battle_at_pass" || k == "allied_battle" || k == "battle_led"; }
inline bool is_gate_kind(const std::string& k) { return k == "battle" || k == "allied_battle" || k == "battle_led"; }
inline bool is_road_key(const std::string& k) {
    for (const auto& kd : p602api::kind_defs()) {
        if (kd.key == k) return true;
    }
    return false;
}
inline bool contains(const std::vector<I64>& xs, I64 x) { return std::find(xs.begin(), xs.end(), x) != xs.end(); }
inline bool names_pair(const World& W, I64 x, I64 a, I64 b) {
    const auto civs = W.entities(x, p602api::CIV);
    return civs.count(a) != 0U && civs.count(b) != 0U;
}
inline bool crosses(const std::vector<I64>& path, I64 a, I64 b) {
    for (std::size_t i = 0; i + 1 < path.size(); ++i) {
        if ((path[i] == a && path[i + 1] == b) || (path[i] == b && path[i + 1] == a)) return true;
    }
    return false;
}

inline bool r4_ok(const World& W, I64 e) {
    const I64 y = W.year(e).value_or(0);
    const auto m = W.val(e, "motive"), n = W.val(e, "borders"), br = W.val(e, "bridges"), ps = W.val(e, "passes"),
               ct = W.val(e, "cuts"), wk = W.val(e, "works");
    if (!m || !n || !br || !ps || !ct || !wk) return false;
    const I64 b = W.one(e, "builder"), fr = W.one(e, "from"), to = W.one(e, "to");
    const auto p = W.role(e, "partner");
    int opened = 0;
    bool ends_ok = true;
    for (const Row* q : W.rows("road")) {
        if (I(*q, 7) != e) continue;
        ++opened;
        ends_ok = ends_ok && I(*q, 1) == fr && I(*q, 3) == to;
    }
    if (opened != 1 || !ends_ok) return false;
    const auto rs = W.role(e, "region");
    if (static_cast<I64>(rs.size()) != *n + 1 || W.stl(fr) == nullptr || W.stl(to) == nullptr) return false;
    if (rs.front() != I(*W.stl(fr), 4) || rs.back() != I(*W.stl(to), 4)) return false;
    for (std::size_t i = 0; i + 1 < rs.size(); ++i) {
        if (W.bord(rs[i], rs[i + 1]) == nullptr) return false;
    }
    if (*br + *ps + *ct > *n || *wk != p602_f::works_of(*ct, *ps, *br)) return false;
    I64 n143 = 0;
    for (const I64 x : W.causes(e)) n143 += W.key(x) == "pass_improved" ? 1 : 0;
    if (n143 != *ps) return false;
    if ((p.size() == 1U) != (*m == 1 || *m == 2) || p.size() > 1U) return false;
    const I64 partner = p.empty() ? b : p.front();
    if (*m == 1) {
        bool ok = false;
        for (const I64 x : W.causes(e)) ok = ok || (W.key(x) == "trade_opened" && names_pair(W, x, b, partner));
        if (!ok) return false;
    }
    if (*m == 2) {
        const I64 rb = W.civ(b) != nullptr ? I(*W.civ(b), 2) : -1, rp = W.civ(partner) != nullptr ? I(*W.civ(partner), 2) : -2;
        bool ok = false;
        for (const I64 x : W.causes(e)) {
            if (W.key(x) == "peoples_met" && rb != rp) {
                const auto races = W.entities(x, 1);
                ok = ok || (races.size() == 2U && races.count(rb) != 0U && races.count(rp) != 0U);
            } else if (W.key(x) == "civ_founded" && rb == rp) {
                const auto civs = W.entities(x, p602api::CIV);
                ok = ok || civs.count(b) != 0U || civs.count(partner) != 0U;
            }
        }
        if (!ok) return false;
    }
    // Integration (G-11): F-I10's owner, as the spec's "(census, as FA-03 F-I10)" says: the census row at or before
    // y, or the one before y, since a change later in the same year is booked at y.
    const auto owned = [&W, y](I64 u, I64 c) { return W.owner_at(u, y) == c || W.owner_at(u, y - 1) == c; };
    return owned(fr, b) && owned(to, partner);
}

inline bool r10_ok(const World& W, I64 e) {
    const I64 y = W.year(e).value_or(0);
    const auto way = W.val(e, "way"), reason = W.val(e, "reason");
    if (!way || (*way != 1 && *way != 2)) return false;
    std::vector<const Row*> rows;
    for (const Row* q : W.rows(*way == 1 ? "road" : "sea_route")) {
        if (I(*q, 8) == e) rows.push_back(q);
    }
    if (rows.size() != 1U || !contains(W.causes(e), I(*rows[0], 7))) return false;
    const Row& q = *rows[0];
    if (W.val(e, "years") != y - W.year(I(q, 7)).value_or(0)) return false;
    if (reason == 2) {
        bool ok = false;
        for (const I64 c : {W.one(e, "builder"), W.one(e, "partner")}) {
            const Row* r = W.civ(c);
            ok = ok || (r != nullptr && !null_at(*r, 8) && I(*r, 8) <= y);
        }
        if (!ok) return false;
    }
    if (reason == 0) {
        bool ok = false;
        for (const I64 t : {W.one(e, "from"), W.one(e, "to")}) {
            const Row* s = W.stl(t);
            ok = ok || (s != nullptr && !null_at(*s, 12) && I(*s, 12) <= y);
        }
        if (*way == 2) {
            for (const I64 h : {I(q, 1), I(q, 3)}) {
                const auto it = W.harbours.find(h);
                ok = ok || (it != W.harbours.end() && !null_at(*it->second, 11) && I(*it->second, 11) <= y);
            }
        }
        if (!ok) return false;
    }
    return true;
}

// 13.2 R1 to R13 in the reference's order and messages.
inline std::vector<std::string> reader_problems(const World& W, bool first = false) {
    std::vector<std::string> out;
    const auto done = [&] { return first && !out.empty(); };
    std::map<I64, int> per_stl;
    for (const auto& [sid, s] : W.harbours) {
        (void)sid;
        ++per_stl[I(*s, 6)];
    }
    for (const auto& [sid, sp] : W.harbours) {   // R1
        const Row& s = *sp;
        const I64 oe = I(s, 10);
        bool ok = I(s, 6) != 0 && W.stl(I(s, 6)) != nullptr && I(*W.stl(I(s, 6)), 4) == I(s, 3);
        ok = ok && W.key(oe) == "harbour_built" && W.one(oe, "site") == sid && W.year(oe) == I(s, 9);
        ok = ok && W.one(oe, "civilization") == I(s, 7) && I(s, 8) == 0;
        const I64 ending = I(s, 13);
        const Row* fc = W.civ(I(s, 7));
        if (ending == 0) {
            ok = ok && null_at(s, 11) && I(s, 12) == 0;
        } else if (ending == p602api::SITE_ENDING_FELL) {
            ok = ok && fc != nullptr && I(s, 12) == I(*fc, 9) && I(s, 12) != 0 && !null_at(s, 11) && W.year(I(s, 12)) == I(s, 11);
        } else if (ending == p602api::SITE_ENDING_LOST) {
            ok = ok && I(s, 12) != 0 && W.has(I(s, 12)) && !null_at(s, 11) && W.year(I(s, 12)) == I(s, 11);
        } else {
            ok = false;
        }
        ok = ok && per_stl[I(s, 6)] == 1;
        if (!ok) {
            out.push_back(site_at(sid) + "harbour si" + d(sid) + " does not fit its events");
            if (done()) return out;
        }
    }
    for (const Row* qp : W.rows("road")) {   // R2
        const Row& q = *qp;
        const I64 e = I(q, 7), u = I(q, 8);
        bool ok = I(q, 0) == p602api::SETTLEMENT && I(q, 2) == p602api::SETTLEMENT && W.key(e) == "road_built";
        ok = ok && W.one(e, "from") == I(q, 1) && W.one(e, "to") == I(q, 3) && W.year(e) == I(q, 5);
        if (null_at(q, 6)) {
            ok = ok && u == 0;
        } else {
            ok = ok && W.key(u) == "road_abandoned" && W.val(u, "way") == 1 && W.one(u, "from") == I(q, 1) &&
                 W.one(u, "to") == I(q, 3) && contains(W.causes(u), e) && W.year(u) == I(q, 6);
        }
        if (!ok) {
            out.push_back(rel_at(q) + "road row s" + d(I(q, 1)) + "-s" + d(I(q, 3)) + " does not fit its events");
            if (done()) return out;
        }
    }
    for (const Row* qp : W.rows("sea_route")) {   // R3
        const Row& q = *qp;
        const I64 e = I(q, 7), u = I(q, 8);
        const auto ha = W.harbours.find(I(q, 1)), hb = W.harbours.find(I(q, 3));
        const bool both = ha != W.harbours.end() && hb != W.harbours.end();
        bool ok = I(q, 0) == p602api::SITE && I(q, 2) == p602api::SITE && both;
        ok = ok && W.key(e) == "sea_route_opened" && W.role(e, "site") == std::vector<I64>{I(q, 1), I(q, 3)} && W.year(e) == I(q, 5);
        if (null_at(q, 6)) {
            ok = ok && u == 0;
        } else {
            ok = ok && both && W.key(u) == "road_abandoned" && W.val(u, "way") == 2 && W.one(u, "from") == I(*ha->second, 6) &&
                 W.one(u, "to") == I(*hb->second, 6) && contains(W.causes(u), e) && W.year(u) == I(q, 6);
        }
        if (!ok) {
            out.push_back(rel_at(q) + "sea_route row si" + d(I(q, 1)) + "-si" + d(I(q, 3)) + " does not fit its events");
            if (done()) return out;
        }
    }
    std::set<std::pair<I64, I64>> voy_seen, fall_seen, pass_seen;
    std::map<I64, I64> gate_of;
    for (const auto& [e, ev] : W.w().ev) {
        const std::string k = W.key(e);
        const I64 y = ev.year;
        if (k == "road_built") {   // R4
            if (!r4_ok(W, e)) out.push_back(ev_at(e) + "road_built e" + d(e) + " and its path disagree");
        } else if (k == "pass_improved") {   // R5
            auto rs = W.role(e, "region");
            std::sort(rs.begin(), rs.end());
            const Row* b = rs.size() == 2U ? W.bord(rs[0], rs[1]) : nullptr;
            bool ok = b != nullptr && W.cls(rs[0], rs[1]) == "pass" && W.val(e, "pass") == I(*b, 9);
            ok = ok && W.pass.count(I(*b, 9)) != 0U && W.val(e, "capped") == I(*W.pass.at(I(*b, 9)), 3);
            int citing = 0;
            if (rs.size() == 2U) {
                for (const I64 x : W.of("road_built")) {
                    if (contains(W.causes(x), e) && W.year(x) == y && W.one(x, "builder") == W.one(e, "builder") &&
                        crosses(W.role(x, "region"), rs[0], rs[1])) {
                        ++citing;
                    }
                }
            }
            ok = ok && citing == 1 && pass_seen.count({rs[0], rs[1]}) == 0U;
            if (rs.size() == 2U) pass_seen.insert({rs[0], rs[1]});
            if (!ok) out.push_back(ev_at(e) + "pass_improved e" + d(e) + " and its pass disagree");
        } else if (k == "harbour_built") {   // R6
            const I64 st = W.one(e, "settlement");
            std::vector<const Row*> sites;
            for (const auto& [sid, s] : W.harbours) {
                (void)sid;
                if (I(*s, 10) == e) sites.push_back(s);
            }
            bool ok = sites.size() == 1U && I(*sites[0], 6) == st && W.one(e, "site") == I(*sites[0], 0);
            ok = ok && W.owner_at(st, y) == W.one(e, "civilization");
            if (!ok) out.push_back(ev_at(e) + "harbour_built e" + d(e) + " and its harbour disagree");
        } else if (k == "voyage") {   // R7
            const auto it = W.harbours.find(W.one(e, "site"));
            const I64 c = W.one(e, "civilization");
            const auto L = W.val(e, "landmass");
            bool ok = it != W.harbours.end() && I(*it->second, 7) == c && World::open_at(*it->second, y);
            ok = ok && L.has_value() && L == W.landmass(ev.region) && L != W.landmass(I(*it->second, 3));
            ok = ok && voy_seen.count({c, L.value_or(-1)}) == 0U && contains(W.causes(e), I(*it->second, 10));
            voy_seen.insert({c, L.value_or(-1)});
            if (!ok) out.push_back(ev_at(e) + "voyage e" + d(e) + " and its harbour disagree");
        } else if (k == "landfall") {   // R8 (reading T-5)
            const Row* st = W.stl(W.one(e, "settlement"));
            const I64 c = W.one(e, "civilization");
            const auto L = W.val(e, "landmass");
            bool ok = st != nullptr && I(*st, 5) == c && contains(W.causes(e), I(*st, 7)) && W.year(I(*st, 7)).has_value() &&
                      *W.year(I(*st, 7)) <= y;
            int vs = 0;
            for (const I64 x : W.causes(e)) {
                if (W.key(x) == "voyage" && W.one(x, "civilization") == c && W.val(x, "landmass") == L &&
                    W.one(x, "site") == W.one(e, "site")) {
                    ++vs;
                }
            }
            ok = ok && vs == 1 && L == W.landmass(I(*st, 4)) && fall_seen.count({c, L.value_or(-1)}) == 0U;
            fall_seen.insert({c, L.value_or(-1)});
            if (!ok) out.push_back(ev_at(e) + "landfall e" + d(e) + " and its voyage disagree");
        } else if (k == "sea_route_opened") {   // R9
            const auto ss = W.role(e, "site");
            const I64 b = W.one(e, "builder"), p = W.one(e, "partner");
            bool ok = ss.size() == 2U && W.harbours.count(ss[0]) != 0U && W.harbours.count(ss[1]) != 0U;
            ok = ok && I(*W.harbours.at(ss[0]), 7) == b && I(*W.harbours.at(ss[1]), 7) == p;
            ok = ok && World::open_at(*W.harbours.at(ss[0]), y) && World::open_at(*W.harbours.at(ss[1]), y);
            bool trade = false;
            for (const I64 x : W.causes(e)) trade = trade || (W.key(x) == "trade_opened" && names_pair(W, x, b, p));
            int opened = 0;
            for (const Row* q : W.rows("sea_route")) opened += I(*q, 7) == e ? 1 : 0;
            if (!(ok && trade && opened == 1)) out.push_back(ev_at(e) + "sea_route_opened e" + d(e) + " and its harbours disagree");
        } else if (k == "road_abandoned") {   // R10
            if (!r10_ok(W, e)) out.push_back(ev_at(e) + "road_abandoned e" + d(e) + " and its road disagree");
        } else if (is_battle(k)) {   // R11, then R13
            bool sea = false, ok = true;
            for (const I64 x : W.causes(e)) {
                const std::string kx = W.key(x);
                if (!is_road_key(kx)) continue;
                sea = sea || kx == "voyage" || kx == "sea_route_opened";
                ok = ok && (kx == "road_built" || kx == "pass_improved" || kx == "voyage" || kx == "sea_route_opened");
            }
            if (k == "battle_at_pass") {
                ok = ok && !sea;
            } else if (const auto lv = W.val(e, "landing"); lv.has_value()) {
                ok = ok && ((*lv == 1) == sea);
            }
            if (!ok) {
                out.push_back(ev_at(e) + "battle e" + d(e) + " and its crossing disagree");
            } else if (is_gate_kind(k)) {
                const I64 g = W.val(e, "gate").value_or(0);
                gate_of[e] = g;
                if (g > 0) {
                    const I64 reg = ev.region;
                    bool gok = W.val(e, "landing").value_or(0) == 0;
                    bool road = false;
                    for (const I64 x : W.causes(e)) road = road || (W.key(x) == "road_built" && contains(W.role(x, "region"), reg));
                    gok = gok && road;
                    if (g >= 1 && g <= 4) gok = gok && (g - 1) % 2 == (reg + y) % 2;
                    if (!gok) out.push_back(ev_at(e) + "battle e" + d(e) + " and its gate disagree");
                }
            }
        } else if (k == "siege") {   // R13's last clause
            for (const I64 x : W.causes(e)) {
                const auto it = gate_of.find(x);
                if (it != gate_of.end() && (it->second == 1 || it->second == 2)) {
                    out.push_back(ev_at(x) + "battle e" + d(x) + " and its gate disagree");
                    break;
                }
            }
        }
        if (done()) return out;
    }
    std::vector<I64> promos;
    for (const char* pk : {"became_village", "became_town", "became_city"}) {
        for (const I64 e : W.of(pk)) promos.push_back(e);
    }
    std::sort(promos.begin(), promos.end());
    for (const I64 e : promos) {   // R12
        const I64 st = W.w().ev.at(e).settlement, y = W.year(e).value_or(0);
        for (const I64 x : W.causes(e)) {
            const std::string kx = W.key(x);
            if (kx != "road_built" && kx != "sea_route_opened") continue;
            std::vector<const Row*> rows;
            for (const Row* q : W.rows(kx == "road_built" ? "road" : "sea_route")) {
                if (I(*q, 7) == x) rows.push_back(q);
            }
            // L-R7 (reading I-22): in force at the event, so a row closed in the promotion's year by a later event serves it.
            bool ok = rows.size() == 1U && I(*rows[0], 5) <= y &&
                      (null_at(*rows[0], 6) || y < I(*rows[0], 6) || (y == I(*rows[0], 6) && I(*rows[0], 8) > e));
            if (ok) {
                const Row& q = *rows[0];
                std::vector<I64> ends;
                if (kx == "road_built") {
                    ends = {I(q, 1), I(q, 3)};
                } else {
                    for (const I64 h : {I(q, 1), I(q, 3)}) ends.push_back(W.harbours.count(h) != 0U ? I(*W.harbours.at(h), 6) : -1);
                }
                ok = contains(ends, st);
            }
            if (!ok) {
                out.push_back(ev_at(e) + "promotion e" + d(e) + " cites a road that does not serve it");
                if (done()) return out;
                break;
            }
        }
    }
    return out;
}

// 16: the row invariants (the reference's `violations`). races: race id -> gate_defense_permille, empty to skip 7a.
// Round four (port of the reference's lr_violations): L-R12 the 142's `opener` (0 to 10; road_opener of its motive,
// telling and the builder race's gate when races is not empty), L-R14 every harbour's town at least harbour_min_years
// old at the 144, L-R15 a trade_broken cites a road_abandoned only with reason 2, at most one, after its trade_opened,
// touching the pair, with no later 148 touching the pair before the break.
inline std::vector<std::string> lr_violations(const World& W, const std::map<std::string, I64>& t,
                                              const std::map<I64, I64>& races) {
    std::vector<std::string> out;
    for (const I64 e : W.of("road_built")) {
        const auto ov = W.val(e, "opener");
        if (!ov || *ov < 0 || *ov > 10) {
            out.push_back("L-R12: road_built e" + d(e) + " opener " + (ov ? d(*ov) : std::string("None")));
            continue;
        }
        const Row* b = W.civ(W.one(e, "builder"));
        if (!races.empty() && b != nullptr) {
            const auto it = races.find(I(*b, 2));
            const bool hewn = it != races.end() && it->second > 0;
            const I64 want = p602_f::road_opener(W.val(e, "motive").value_or(0), W.val(e, "telling").value_or(0), hewn);
            if (*ov != want) out.push_back("L-R12: road_built e" + d(e) + " opener " + d(*ov) + ", want " + d(want));
        }
    }
    const I64 my = t.count("harbour_min_years") != 0U ? t.at("harbour_min_years") : 0;
    for (const I64 e : W.of("harbour_built")) {
        const Row* st = W.stl(W.one(e, "settlement"));
        if (st != nullptr && W.year(e).value_or(0) - I(*st, 6) < my) {
            out.push_back("L-R14: harbour_built e" + d(e) + " on s" + d(I(*st, 0)) + " founded " + d(I(*st, 6)));
        }
    }
    const std::vector<I64> ends = W.of("road_abandoned");
    const auto touches = [&](I64 x, const std::set<I64>& pair) {
        return pair.count(W.one(x, "builder")) != 0U || (W.one(x, "partner") != 0 && pair.count(W.one(x, "partner")) != 0U);
    };
    for (const I64 e : W.of("trade_broken")) {
        std::set<I64> pair;
        for (const I64 x : W.role(e, "partner_a")) pair.insert(x);
        for (const I64 x : W.role(e, "partner_b")) pair.insert(x);
        std::vector<I64> cited, opened;
        for (const I64 x : W.causes(e)) {
            if (W.key(x) == "road_abandoned") cited.push_back(x);
            if (W.key(x) == "trade_opened") opened.push_back(x);
        }
        if (cited.empty()) continue;
        const I64 c = cited.back();
        bool bad = W.val(e, "reason") != 2 || cited.size() > 1 || !touches(c, pair) || (!opened.empty() && c < opened.front());
        for (const I64 x : ends) bad = bad || (x > c && x < e && touches(x, pair));
        if (bad) out.push_back("L-R15: trade_broken e" + d(e) + " cites road_abandoned e" + d(c));
    }
    return out;
}

inline std::vector<std::string> violations(const World& W, const std::map<std::string, I64>& t, bool shipped,
                                           const std::map<I64, I64>& races) {
    std::vector<std::string> out;
    const I64 E = W.w().end_year;
    I64 road_events = 0;
    for (const auto& [e, ev] : W.w().ev) {
        (void)ev;
        road_events += is_road_key(W.key(e)) ? 1 : 0;
    }
    if (shipped && road_events > p602api::ROAD_EVENTS_MAX) out.push_back("16.8: " + d(road_events) + " road events");
    std::vector<I64> gate_battles;
    for (const char* k : {"battle", "allied_battle", "battle_led"}) {
        for (const I64 e : W.of(k)) gate_battles.push_back(e);
    }
    std::sort(gate_battles.begin(), gate_battles.end());
    if (t.at("enabled") == 0) {
        if (road_events > 0 || !W.rows("road").empty() || !W.rows("sea_route").empty() || !W.harbours.empty()) {
            out.push_back("I0: rows with the roads off");
        }
        for (const I64 e : gate_battles) {
            if (W.val(e, "landing").value_or(0) != 0 || W.val(e, "gate").value_or(0) != 0) {
                out.push_back("I0: battle e" + d(e) + " with landing or gate");
            }
        }
    }
    std::set<std::pair<I64, I64>> B;
    for (const I64 e : W.of("road_built")) {   // 1
        const auto rs = W.role(e, "region");
        I64 nb = 0, np = 0, nc = 0;
        for (std::size_t i = 0; i + 1 < rs.size(); ++i) {
            const std::pair<I64, I64> k{std::min(rs[i], rs[i + 1]), std::max(rs[i], rs[i + 1])};
            if (B.count(k) != 0U) continue;
            const std::string c = W.cls(rs[i], rs[i + 1]);
            const Row* row = W.bord(rs[i], rs[i + 1]);
            if (c == "pass") {
                ++np;
            } else if (c == "closed") {
                ++nc;
            } else if (row != nullptr && I(*row, 2) > 0 && I(*row, 7) * 16 * 1000 >= 500 * I(*row, 2)) {
                ++nb;
            }
        }
        if (W.val(e, "passes") != np || W.val(e, "cuts") != nc) out.push_back("16.1: road_built e" + d(e) + " counts works on built borders");
        if (W.val(e, "bridges") != nb) {
            out.push_back("16.1 (T-6): road_built e" + d(e) + " bridges " + d(W.val(e, "bridges").value_or(-1)) + ", river borders " + d(nb));
        }
        if (nc > t.at("cuts_max") || static_cast<I64>(rs.size()) - 1 > t.at("road_max_borders")) {
            out.push_back("16.2: road_built e" + d(e) + " beyond the caps");
        }
        for (std::size_t i = 0; i + 1 < rs.size(); ++i) B.insert({std::min(rs[i], rs[i + 1]), std::max(rs[i], rs[i + 1])});
    }
    std::set<std::pair<I64, I64>> seen;   // 3
    for (const I64 e : W.of("road_built")) {
        const std::pair<I64, I64> k{W.one(e, "builder"), W.year(e).value_or(0)};
        if (!seen.insert(k).second) out.push_back("16.3: two roads by c" + d(k.first) + " in " + d(k.second));
    }
    struct Route {
        I64 since = 0;
        std::optional<I64> until;
        I64 opening = 0, builder = 0, partner = 0, motive = 0;
    };
    std::vector<Route> routes;
    for (const Row* q : W.rows("road")) {
        const I64 e = I(*q, 7);
        routes.push_back(Route{I(*q, 5), null_at(*q, 6) ? std::nullopt : std::optional<I64>(I(*q, 6)), e, W.one(e, "builder"),
                               W.one(e, "partner"), W.val(e, "motive").value_or(0)});
    }
    for (const Row* q : W.rows("sea_route")) {
        const I64 e = I(*q, 7);
        routes.push_back(Route{I(*q, 5), null_at(*q, 6) ? std::nullopt : std::optional<I64>(I(*q, 6)), e, W.one(e, "builder"),
                               W.one(e, "partner"), 9});
    }
    for (const Route& x : routes) {
        const I64 y = x.since;
        std::vector<const Route*> live;
        for (const Route& r : routes) {
            if (r.opening <= x.opening && (!r.until || *r.until > y) && r.since <= y) live.push_back(&r);
        }
        for (const I64 c : std::set<I64>{x.builder, x.partner}) {
            if (c == 0) continue;
            I64 mine = 0, realm = 0;
            for (const Route* r : live) {
                if ((r->builder == c || r->partner == c) && r->motive != 9) {
                    ++mine;
                    realm += r->motive == 3 && r->builder == c ? 1 : 0;
                }
            }
            if (mine > t.at("roads_max")) out.push_back("16.3: c" + d(c) + " holds " + d(mine) + " roads in " + d(y));
            if (realm > t.at("realm_roads_max")) out.push_back("16.3: c" + d(c) + " holds too many realm roads in " + d(y));
        }
        if (x.motive == 1 || x.motive == 2 || x.motive == 9) {
            int n = 0;
            for (const Route* r : live) {
                if ((r->motive == 1 || r->motive == 2 || r->motive == 9) &&
                    std::set<I64>{r->builder, r->partner} == std::set<I64>{x.builder, x.partner}) {
                    ++n;
                }
            }
            if (n > 1) {
                out.push_back("16.3: two routes between c" + d(std::min(x.builder, x.partner)) + " and c" +
                              d(std::max(x.builder, x.partner)) + " in " + d(y));
            }
        }
    }
    for (const auto& [sid, s] : W.harbours) {
        (void)sid;
        const I64 y = I(*s, 9);
        I64 n = 0;
        for (const auto& [hid, h] : W.harbours) {
            (void)hid;
            n += I(*h, 7) == I(*s, 7) && World::open_at(*h, y) ? 1 : 0;
        }
        if (n > t.at("harbours_max")) out.push_back("16.3: c" + d(I(*s, 7)) + " holds " + d(n) + " harbours in " + d(y));
    }
    for (const Row* q : W.rows("road")) {   // 5
        if (!null_at(*q, 6)) continue;
        const I64 e = I(*q, 7), b = W.one(e, "builder");
        const I64 p = W.one(e, "partner") != 0 ? W.one(e, "partner") : b;
        for (const auto& [town, c] : std::vector<std::pair<I64, I64>>{{I(*q, 1), b}, {I(*q, 3), p}}) {
            const Row* st = W.stl(town);
            const Row* cr = W.civ(c);
            const bool ended = cr != nullptr && !null_at(*cr, 8);
            const bool bad = st == nullptr || !null_at(*st, 12) || I(*st, 8) != c || ended;
            bool late = st != nullptr && ((!null_at(*st, 12) && I(*st, 12) >= E - 1) || (ended && I(*cr, 8) >= E - 1));
            const auto it = W.f.x.census.find(town);
            if (it != W.f.x.census.end()) {
                for (const Row* r : it->second) late = late || I(*r, 1) >= E - 1;
            }
            if (bad && !late) out.push_back("16.5: road e" + d(e) + " open at E with s" + d(town) + " not standing or held");
        }
    }
    if (!races.empty()) {   // 7a (property form)
        const bool none = std::all_of(races.begin(), races.end(), [](const auto& r) { return r.second == 0; });
        for (const I64 e : gate_battles) {
            const I64 g = W.val(e, "gate").value_or(0);
            if (g < 1 || g > 4) continue;
            if (none) out.push_back("16.7a: battle e" + d(e) + " has gate " + d(g) + " with no gate race");
            const I64 yc = g <= 2 ? W.one(e, "winner") : W.one(e, "loser");
            const Row* cr = W.civ(yc);
            const auto it = cr == nullptr ? races.end() : races.find(I(*cr, 2));
            if (it == races.end() || it->second == 0) {
                out.push_back("16.7a: battle e" + d(e) + " gate " + d(g) + ", defender c" + d(yc) + " of a race with no gate");
            }
        }
    }
    return out;
}

}  // namespace p602_check
