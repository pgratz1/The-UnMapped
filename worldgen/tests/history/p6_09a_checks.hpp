#pragma once

// The C++ port of the P6-09a reference (worldgen/tests/reference/p5_02_monsters_reference.py with use_061(),
// p6_09a_named_monsters_reference.py): the rules of docs/specs/p6-09a-named-monsters.md r1 section 6 as pure functions
// (p609a_f), the reader checks N1 to N8 of 11 and the invariants of 17 on a world's rows (p609a_check). Written from
// the spec, not from the engine; the unit test checks the port against the golden file's vectors, the property tests
// use it as the independent scan.

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "p6_02_checks.hpp"
#include "worldgen/history/draw.hpp"
#include "p6_09a_api.hpp"

namespace p609a_f {

using I64 = std::int64_t;

// 6.1: positions of the canonical order in id order: (id_rank ascending, canonical order), a stable sort.
inline std::vector<I64> kind_order(const std::vector<I64>& ranks) {
    std::vector<I64> idx(ranks.size());
    for (std::size_t i = 0; i < idx.size(); ++i) idx[i] = static_cast<I64>(i);
    std::stable_sort(idx.begin(), idx.end(), [&](I64 a, I64 b) {
        return ranks[static_cast<std::size_t>(a)] < ranks[static_cast<std::size_t>(b)];
    });
    return idx;
}
// 6.2: H = (sum cells x weight + shore x shore_weight) div 1000, one division.
inline I64 habitat(const std::vector<std::pair<I64, I64>>& cells_weight, I64 shore, I64 shore_weight) {
    I64 s = shore * shore_weight;
    for (const auto& [c, w] : cells_weight) s += c * w;
    return s / 1000;
}
inline bool habitat_ok(I64 h, I64 habitat_min) { return h >= std::max<I64>(1, habitat_min); }

struct Grid {
    I64 n = 0;
    std::vector<I64> region, water, hab, elev, biome;   // row-major
    [[nodiscard]] std::size_t at(I64 x, I64 y) const { return static_cast<std::size_t>(y * n + x); }
};
// 0: a 4-neighbour inside the map with water = 2 (a lake).
inline bool is_shore(const Grid& g, I64 x, I64 y) {
    return (x > 0 && g.water[g.at(x - 1, y)] == 2) || (x + 1 < g.n && g.water[g.at(x + 1, y)] == 2) ||
           (y > 0 && g.water[g.at(x, y - 1)] == 2) || (y + 1 < g.n && g.water[g.at(x, y + 1)] == 2);
}
// 6.2: shore(r): the land cells (water 0) of r that are shore cells.
inline I64 shore_count(const Grid& g, I64 rid) {
    I64 c = 0;
    for (I64 y = 0; y < g.n; ++y) {
        for (I64 x = 0; x < g.n; ++x) {
            if (g.region[g.at(x, y)] == rid && g.water[g.at(x, y)] == 0 && is_shore(g, x, y)) ++c;
        }
    }
    return c;
}
// 6.4: some cell inside the map within Chebyshev distance c is a lake cell.
inline bool near_lake(const Grid& g, I64 x, I64 y, I64 c) {
    for (I64 yy = std::max<I64>(0, y - c); yy <= std::min(g.n - 1, y + c); ++yy) {
        for (I64 xx = std::max<I64>(0, x - c); xx <= std::min(g.n - 1, x + c); ++xx) {
            if (g.water[g.at(xx, yy)] == 2) return true;
        }
    }
    return false;
}
// Critic round (docs/reviews/p6-09a-impl-notes.md 10.3; lead ruling L-A54). A lake body: a maximal set of lake cells
// (water 2) joined through their 8 neighbours inside the map; rivers and the ocean join nothing. Label 0: no lake
// cell; else 1.. in row-major order of each body's first cell (the numbering reaches no output).
inline std::vector<I64> lake_bodies(const Grid& g) {
    std::vector<I64> lab(static_cast<std::size_t>(g.n * g.n), 0);
    I64 count = 0;
    for (I64 y0 = 0; y0 < g.n; ++y0) {
        for (I64 x0 = 0; x0 < g.n; ++x0) {
            if (g.water[g.at(x0, y0)] != 2 || lab[g.at(x0, y0)] != 0) continue;
            lab[g.at(x0, y0)] = ++count;
            std::vector<std::pair<I64, I64>> todo = {{x0, y0}};
            while (!todo.empty()) {
                const auto [x, y] = todo.back();
                todo.pop_back();
                for (I64 yy = std::max<I64>(0, y - 1); yy <= std::min(g.n - 1, y + 1); ++yy) {
                    for (I64 xx = std::max<I64>(0, x - 1); xx <= std::min(g.n - 1, x + 1); ++xx) {
                        if (g.water[g.at(xx, yy)] != 2 || lab[g.at(xx, yy)] != 0) continue;
                        lab[g.at(xx, yy)] = count;
                        todo.emplace_back(xx, yy);
                    }
                }
            }
        }
    }
    return lab;
}
// 10.3: own(m): the bodies that hold one of the 4 neighbours (inside the map) of the lair cell.
inline std::set<I64> own_bodies(const Grid& g, const std::vector<I64>& lab, I64 x, I64 y) {
    std::set<I64> out;
    for (const auto& [xx, yy] : std::initializer_list<std::pair<I64, I64>>{{x - 1, y}, {x + 1, y}, {x, y - 1}, {x, y + 1}}) {
        if (xx < 0 || yy < 0 || xx >= g.n || yy >= g.n) continue;
        if (lab[g.at(xx, yy)] != 0) out.insert(lab[g.at(xx, yy)]);
    }
    return out;
}
// 10.3: some cell inside the map within Chebyshev distance c of (x, y) is a lake cell of a body in `own`.
inline bool on_own_water(const Grid& g, const std::vector<I64>& lab, I64 x, I64 y, I64 c, const std::set<I64>& own) {
    if (own.empty()) return false;
    for (I64 yy = std::max<I64>(0, y - c); yy <= std::min(g.n - 1, y + c); ++yy) {
        for (I64 xx = std::max<I64>(0, x - c); xx <= std::min(g.n - 1, x + c); ++xx) {
            if (own.count(lab[g.at(xx, yy)]) != 0U) return true;   // label 0 is never in `own`
        }
    }
    return false;
}
// A body's name that does not depend on the numbering: "x:y" of its first cell in row-major order.
inline std::map<I64, std::string> body_names(const Grid& g, const std::vector<I64>& lab) {
    std::map<I64, std::string> out;
    for (I64 y = 0; y < g.n; ++y) {
        for (I64 x = 0; x < g.n; ++x) {
            const I64 v = lab[g.at(x, y)];
            if (v != 0 && out.count(v) == 0U) out[v] = std::to_string(x) + ":" + std::to_string(y);
        }
    }
    return out;
}
// Border counts from r0 by breadth-first search (P5-02 15; r0 itself at 0; an unreachable region has no entry).
inline std::map<I64, I64> hops_from(const std::vector<std::pair<I64, I64>>& borders, I64 r0) {
    std::map<I64, std::set<I64>> nb;
    for (const auto& [a, b] : borders) {
        nb[a].insert(b);
        nb[b].insert(a);
    }
    std::map<I64, I64> dist = {{r0, 0}};
    std::vector<I64> fifo = {r0};
    for (std::size_t i = 0; i < fifo.size(); ++i) {
        const I64 at = fifo[i];
        for (const I64 y : nb[at]) {
            if (dist.count(y) != 0U) continue;
            dist[y] = dist[at] + 1;
            fifo.push_back(y);
        }
    }
    return dist;
}
// 10.2 (L-A53): near(k, r): some peopled region q with hops(r, q) <= range_hops.
inline bool near_people(const std::map<I64, I64>& hops_r, const std::set<I64>& peopled, I64 range_hops) {
    for (const I64 q : peopled) {
        const auto it = hops_r.find(q);
        if (it != hops_r.end() && it->second <= range_hops) return true;
    }
    return false;
}
// 6.3: is (x, y) in the candidate set C of `ground` (given that it is in F(r))?
inline bool candidate(const Grid& g, const std::string& ground, const std::set<I64>& biomes, I64 x, I64 y) {
    if (ground == "biome") return biomes.count(g.biome[g.at(x, y)]) != 0U;
    if (ground == "lake_shore") return is_shore(g, x, y);
    return true;
}
// 6.3's ranking key of a cell (smaller is better; each ends y, x).
inline std::tuple<I64, I64, I64, I64> rank_key(const Grid& g, const std::string& ground, I64 x, I64 y) {
    const I64 h = g.hab[g.at(x, y)], e = g.elev[g.at(x, y)];
    if (ground == "any") return {h, -e, y, x};
    if (ground == "high") return {-e, 0, y, x};
    return {h, e, y, x};
}
struct LairCell {
    I64 x = 0, y = 0, how = 0;   // how: 0 the candidate set, 1 the wild cell (P5-02 6.6.1), 2 the region's seed cell
    friend bool operator==(const LairCell&, const LairCell&) = default;
};
inline LairCell lair_cell(const Grid& g, I64 rid, const std::string& ground, const std::set<I64>& biomes,
                          const std::set<std::pair<I64, I64>>& taken, std::pair<I64, I64> seed_cell) {
    for (const std::string& gr : {ground, std::string("any")}) {
        std::optional<std::tuple<I64, I64, I64, I64>> best;
        LairCell cell;
        for (I64 y = 0; y < g.n; ++y) {
            for (I64 x = 0; x < g.n; ++x) {
                if (g.region[g.at(x, y)] != rid || g.water[g.at(x, y)] != 0 || taken.count({x, y}) != 0U) continue;
                if (!candidate(g, gr, biomes, x, y)) continue;
                const auto k = rank_key(g, gr, x, y);
                if (!best || k < *best) {
                    best = k;
                    cell = {x, y, 0};
                }
            }
        }
        if (best) {
            if (gr != ground) cell.how = 1;
            return cell;
        }
        if (ground == "any") break;
    }
    return {seed_cell.first, seed_cell.second, 2};
}
// 6.5 on P5-02 6.4.2's outcome draw u in [0, 1000).
inline std::string hunt_outcome(I64 u, I64 odds, I64 drive_permille, bool led, bool hero_only) {
    if (u < odds) return led ? "slain_by_hero" : hero_only ? "maimed" : "slain";
    if (u < odds + (1000 - odds) * drive_permille / 1000) return "driven";
    return "failed";
}
struct RoamRegion {
    I64 id = 0, hops = -1;   // hops -1: unreachable
    bool islet = false, open_lair = false;
    I64 habitat = 0;
};
// 6.6 item 1: (region, weight) in ascending id; nothing for a monster that holds a settlement or a kind that does not roam.
inline std::vector<std::pair<I64, I64>> roam_targets(I64 h, bool holds, I64 habitat_min, std::vector<RoamRegion> regions) {
    std::vector<std::pair<I64, I64>> out;
    if (holds || h <= 0) return out;
    std::sort(regions.begin(), regions.end(), [](const RoamRegion& a, const RoamRegion& b) { return a.id < b.id; });
    for (const RoamRegion& r : regions) {
        if (r.hops < 1 || r.hops > h || r.islet || r.open_lair || !habitat_ok(r.habitat, habitat_min)) continue;
        out.emplace_back(r.id, std::min(r.habitat, p609aapi::ROAM_WEIGHT_MAX));
    }
    return out;
}
// 6.6 item 2: weighted(D(hist.monsters.roam; m, 0, 0), w), w0 the step's year.
inline I64 roam_pick(std::uint64_t seed, I64 year, I64 monster, const std::vector<I64>& weights) {
    const std::uint64_t u = fa01api::draw(seed, p609aapi::ROAM_STREAM, year, monster, 0, 0);
    return static_cast<I64>(worldgen::history::weighted(u, std::span<const std::int64_t>(weights)));
}
// 6.7
struct Wasting {
    I64 region = 0, monster = 0, until = 0, permille = 0, event = 0;
};
inline void wasting_lay(std::vector<Wasting>& ws, const Wasting& w) {
    for (Wasting& x : ws) {
        if (x.monster == w.monster && x.region == w.region) {
            x = w;
            return;
        }
    }
    ws.push_back(w);
}
inline std::map<I64, I64> wasting_growth(std::vector<Wasting>& ws, I64 Y, const std::map<I64, I64>& g, I64 curse_max) {
    ws.erase(std::remove_if(ws.begin(), ws.end(), [&](const Wasting& x) { return x.until <= Y; }), ws.end());
    std::map<I64, I64> sum, out;
    for (const Wasting& x : ws) sum[x.region] += x.permille;
    for (const auto& [r, v] : g) {
        const auto it = sum.find(r);
        out[r] = std::max(p609aapi::GROWTH_FLOOR, v - std::min(curse_max, it == sum.end() ? 0 : it->second));
    }
    return out;
}
// 10.4 (L-A55): the raid's value `curse`: curse_years when the kind lays a wasting and none of this monster lies on the
// region (no entry (region, monster) with until > year: the year is tested, the list may hold expired entries).
inline I64 curse_value(const std::vector<Wasting>& ws, I64 region, I64 monster, I64 year, I64 curse_permille, I64 curse_years) {
    if (curse_permille <= 0) return 0;
    for (const Wasting& x : ws) {
        if (x.region == region && x.monster == monster && x.until > year) return 0;
    }
    return curse_years;
}
// 6.8
inline I64 floor_year(I64 E, I64 f) { return E * f / 1000; }
struct FloorKind {
    I64 rank = 0, kind = 0;
    bool ever = false;   // a monster of this kind has been created (any status)
};
// "nothing", "waits" or "floor <kind> <region>". cands: kind -> (region, H) of the regions passing islet, caps and habitat.
inline std::string floor_decision(I64 Y, I64 E, I64 f, bool created, bool quiet, I64 quiet_left, std::vector<FloorKind> order,
                                  const std::map<I64, std::vector<std::pair<I64, I64>>>& cands) {
    if (f <= 0 || created || Y < floor_year(E, f)) return "nothing";
    order.erase(std::remove_if(order.begin(), order.end(), [](const FloorKind& k) { return k.rank <= 0; }), order.end());
    if (order.empty() || std::any_of(order.begin(), order.end(), [](const FloorKind& k) { return k.ever; })) return "nothing";
    if (quiet && quiet_left <= 0) return "waits";
    std::sort(order.begin(), order.end(), [](const FloorKind& a, const FloorKind& b) {
        return std::make_pair(a.rank, a.kind) < std::make_pair(b.rank, b.kind);
    });
    for (const FloorKind& k : order) {
        const auto it = cands.find(k.kind);
        if (it == cands.end() || it->second.empty()) continue;
        std::pair<I64, I64> best = it->second.front();
        for (const auto& c : it->second) {
            if (c.second > best.second || (c.second == best.second && c.first < best.first)) best = c;
        }
        return "floor " + std::to_string(k.kind) + " " + std::to_string(best.first);
    }
    return "waits";
}
// 14, 15.2: CP0 for the meta text, then CP11 on stored places (id, creature kind key, region); "" when clean.
inline std::string cp11(const std::vector<std::pair<std::string, std::string>>& kin, const std::set<std::string>& creatures,
                        const std::set<std::string>& monsters, const std::vector<std::pair<std::string, I64>>& living,
                        const std::vector<std::tuple<I64, std::string, I64>>& places) {
    for (const auto& [c, m] : kin) {
        if (creatures.count(c) == 0U) return "creature: creatures.kin names an unknown key '" + c + "'";
        if (monsters.count(m) == 0U) return "creature: creatures.kin names an unknown key '" + m + "'";
    }
    for (const auto& [id, kind, region] : places) {
        for (const auto& [c, m] : kin) {
            if (c != kind) continue;
            for (const auto& [lk, lr] : living) {
                if (lk == m && lr == region) return "creature: place " + std::to_string(id) + " shares a region with its named kin";
            }
        }
    }
    return "";
}

}  // namespace p609a_f

namespace p609a_check {

using p508_check::I;
using p508_check::null_at;
using p508_check::Row;
using p508_check::S;
using I64 = std::int64_t;
using p602_check::World;

inline std::string d(I64 x) { return std::to_string(x); }
inline std::string site_at(I64 s) { return "corrupt table 'site': row " + d(s) + ": "; }
inline std::string monster_at(I64 m) { return "corrupt table 'monster': row " + d(m) + ": "; }
inline std::string event_at(I64 e) { return "corrupt table 'event': row " + d(e) + ": "; }

// site: 0 id, 2 kind, 3 region, 4 x, 5 y, 6 settlement, 8 monster, 9 origin_year, 10 origin_event, 11 ended_year,
// 12 ending_event, 13 ending. monster: 0 id, 2 kind, 3 lair_site, 4 born, 5 born_event, 6 died, 7 death_event, 9 status.
inline std::map<I64, std::vector<const Row*>> lairs_by_monster(const World& W) {
    std::map<I64, std::vector<const Row*>> out;
    for (const auto& [id, s] : W.w().site) {
        if (I(*s, 2) == p609aapi::LAIR && I(*s, 8) != 0) out[I(*s, 8)].push_back(s);
    }
    return out;
}
inline bool has_key(const World& W, const std::string& key) { return W.w().kid.count(key) != 0U; }

// 11: N1 to N8 in order, each over its rows in key order (the reference's myth_reader_problems).
inline std::vector<std::string> reader_problems(const World& W) {
    std::vector<std::string> out;
    const auto& w = W.w();
    const bool cat = has_key(W, "monster_moved");
    const auto is_moved = [&](I64 e) { return cat && W.key(e) == "monster_moved"; };
    for (const auto& [id, s] : w.site) {   // N1
        if (I(*s, 13) < 0 || I(*s, 13) > 10) out.push_back(site_at(id) + "ending " + d(I(*s, 13)) + " outside 0 to 10");
    }
    std::map<I64, std::vector<I64>> origin_of;
    for (const auto& [id, s] : w.site) {   // N2
        const I64 e = I(*s, 10);
        origin_of[e].push_back(id);
        if (is_moved(e) && (W.year(e).value_or(-1) != I(*s, 9) || W.role(e, "lair") != std::vector<I64>{id})) {
            out.push_back(site_at(id) + "origin_event " + d(e) + " is not an event of its year naming this site");
        }
    }
    const std::vector<I64> moves = cat ? W.of("monster_moved") : std::vector<I64>{};
    for (const I64 e : moves) {
        I64 n = 0;
        for (const I64 q : origin_of[e]) n += W.role(e, "lair") == std::vector<I64>{q} ? 1 : 0;
        if (n != 1) out.push_back(event_at(e) + "monster_moved without its site row");
    }
    for (const auto& [id, s] : w.site) {   // N3
        if (I(*s, 13) != p609aapi::SITE_ENDING_MOVED_ON) continue;
        const I64 e = I(*s, 12);
        if (!(I(*s, 2) == p609aapi::LAIR && is_moved(e) && !null_at(*s, 11) && W.year(e).value_or(-1) == I(*s, 11) &&
              W.role(e, "former") == std::vector<I64>{id} && W.role(e, "monster") == std::vector<I64>{I(*s, 8)})) {
            out.push_back(site_at(id) + "ending_event " + d(e) + " is not this lair's leaving");
        }
    }
    for (const I64 e : moves) {   // N4
        const I64 m = W.one(e, "monster");
        const auto a = w.site.find(W.one(e, "lair")), b = w.site.find(W.one(e, "former"));
        if (!(a != w.site.end() && b != w.site.end() && a->first != b->first && I(*a->second, 2) == p609aapi::LAIR &&
              I(*b->second, 2) == p609aapi::LAIR && I(*a->second, 8) == m && I(*b->second, 8) == m &&
              I(*b->second, 12) == e)) {
            out.push_back(event_at(e) + "monster_moved " + d(e) + " does not join two lairs of its monster");
            continue;
        }
        const std::vector<I64> cs = W.causes(e);
        if (!(cs.size() == 1U && W.key(cs[0]) == "monster_driven_off" && W.year(cs[0]) == W.year(e) &&
              W.role(cs[0], "monster") == std::vector<I64>{m})) {
            out.push_back(event_at(e) + "monster_moved " + d(e) + " is not caused by its driving off");
        }
    }
    const auto lairs = lairs_by_monster(W);
    for (const auto& [id, m] : w.monster) {   // N5
        I64 last = 0;
        if (const auto it = lairs.find(id); it != lairs.end()) last = I(*it->second.back(), 0);
        if (I(*m, 3) != last) out.push_back(monster_at(id) + "lair_site " + d(I(*m, 3)) + " is not this monster's last lair");
    }
    for (const auto& [mid, ls] : lairs) {   // N6
        for (std::size_t i = 0; i + 1 < ls.size(); ++i) {
            const Row& a = *ls[i];
            const Row& b = *ls[i + 1];
            const bool moved = I(a, 13) == p609aapi::ENDING_MOVED || I(a, 13) == p609aapi::SITE_ENDING_MOVED_ON;
            if ((moved && (null_at(a, 11) || I(a, 11) != I(b, 9))) || I(a, 13) == 0) {
                out.push_back(site_at(I(a, 0)) + "lair overlaps the next lair of monster " + d(mid));
            }
        }
    }
    struct Range {   // N7
        const char* key;
        const char* value;
        I64 lo, hi;
    };
    // The engine's reading E-10 (lead ruling L-A20): a stored 0 reads as the absent row; the message is the engine's
    // (lead ruling L-A14): `corrupt table 'event': row <e>: value <key> <v> outside 0 to <top>`.
    for (const Range& r : {Range{"monster_appeared", "floor", 0, 1}, Range{"monster_raid", "curse", 0, 1000},
                           Range{"monster_driven_off", "maimed", 0, 1},
                           Range{"monster_driven_off", "moved", 0, 1}}) {   // critic round 10.5
        if (!has_key(W, r.key)) continue;
        const auto vs = w.value_seq.find(w.kid.at(r.key));
        if (vs == w.value_seq.end() || vs->second.count(r.value) == 0U) continue;
        for (const I64 e : W.of(r.key)) {
            const auto v = W.val(e, r.value);
            if (v && (*v < r.lo || *v > r.hi)) {
                out.push_back("corrupt table 'event': row " + d(e) + ": value " + r.value + " " + d(*v) + " outside " + d(r.lo) +
                              " to " + d(r.hi));
            }
        }
    }
    bool seen = false;   // N8
    for (const I64 e : W.of("monster_appeared")) {
        if (W.val(e, "floor").value_or(0) != 1) continue;
        if (seen) out.push_back(event_at(e) + "a second floor appearance");
        seen = true;
    }
    return out;
}

// What 17 reads of the data: per monster_kind id its key and fields.
struct Kinds {
    std::map<I64, std::string> key;                 // monster_kind id -> key
    std::map<std::string, p609aapi::Myth> myth;     // by key
    std::map<std::string, I64> range_hops;          // by key (P5-02 4.2; the critic round's near_people reads it)
    std::set<std::string> deep;                     // keys of the kinds with wake = "deep" (lead ruling L-A38)
    [[nodiscard]] bool wakes_deep(I64 kind) const {
        const auto k = key.find(kind);
        return k != key.end() && deep.count(k->second) != 0U;
    }
    [[nodiscard]] const p609aapi::Myth& of(I64 kind) const {
        static const p609aapi::Myth none;
        const auto k = key.find(kind);
        if (k == key.end()) return none;
        const auto m = myth.find(k->second);
        return m == myth.end() ? none : m->second;
    }
};
// A table the shared World does not hold (monster_kind, meta, region_biome, biome).
inline std::vector<Row> table_rows(const std::string& path, const std::string& name) {
    const worldgen::db::WorldReader r = chrono_test::open_world(path);
    auto rows = r.table_rows(name);
    REQUIRE_MESSAGE(rows.ok(), "cannot read table " << name);
    return std::move(rows).value();
}
inline std::string meta_of(const std::string& path, const std::string& key) {
    for (const Row& r : table_rows(path, "meta")) {
        if (S(r, 0) == key) return S(r, 1);
    }
    return "";
}
inline Kinds kinds_of(const std::string& path, const worldgen::data::ContentSet& content) {
    Kinds k;
    k.myth = p609aapi::myths_of(content);
    for (const worldgen::data::KindContent& kc : content.kinds) {
        if (kc.kind != "monster") continue;
        for (const worldgen::data::Definition& def : kc.definitions) {
            const worldgen::data::Value* v = p609aapi::field(def, "wake");
            if (v != nullptr && v->as_string() == "deep") k.deep.insert(def.id);
            k.range_hops[def.id] = p609aapi::int_field(def, "range_hops", 0);
        }
    }
    for (const Row& r : table_rows(path, "monster_kind")) k.key[I(r, 0)] = S(r, 1);
    return k;
}
inline std::map<I64, std::map<I64, I64>> hop_table(const World& W) {
    std::map<I64, std::vector<I64>> nb;
    for (const Row& b : W.border_rows) {
        nb[I(b, 0)].push_back(I(b, 1));
        nb[I(b, 1)].push_back(I(b, 0));
    }
    std::map<I64, std::map<I64, I64>> out;
    for (const auto& [r0, _n] : nb) {
        std::map<I64, I64>& dist = out[r0];
        dist[r0] = 0;
        std::vector<I64> fifo = {r0};
        for (std::size_t i = 0; i < fifo.size(); ++i) {
            for (const I64 y : nb[fifo[i]]) {
                if (dist.count(y) == 0U) {
                    dist[y] = dist[fifo[i]] + 1;
                    fifo.push_back(y);
                }
            }
        }
    }
    return out;
}
// A lair's open span: [origin event, ending event) in event order (0 = open to the end).
inline bool lair_open_at_event(const Row& s, I64 e) { return I(s, 10) < e && (I(s, 12) == 0 || I(s, 12) >= e); }

// 17: invariants 2, 5, 6 (rows part), 7, 8 and 12 on the rows; `E` the history's end year, `floor_after` the tuning's
// floor_after_permille. Invariants 3, 4 and 9 read the layers (layer_violations below).
inline std::vector<std::string> violations(const World& W, const Kinds& K, I64 E, I64 floor_after, bool shipped_ids) {
    std::vector<std::string> out;
    const auto& w = W.w();
    const auto lairs = lairs_by_monster(W);
    // 2: a living monster has exactly one open lair; no region holds two open lairs at the end, nor at any 44 or 149
    std::map<I64, I64> open_in;
    for (const auto& [id, m] : w.monster) {
        I64 open = 0;
        if (const auto it = lairs.find(id); it != lairs.end()) {
            for (const Row* s : it->second) open += I(*s, 13) == 0 ? 1 : 0;
        }
        const bool alive = I(*m, 9) == p609aapi::AWAKE || I(*m, 9) == p609aapi::ASLEEP;
        if (open != (alive ? 1 : 0)) out.push_back("2: monster " + d(id) + " has " + d(open) + " open lairs");
    }
    for (const auto& [id, s] : w.site) {
        if (I(*s, 2) != p609aapi::LAIR) continue;
        for (const auto& [id2, s2] : w.site) {
            if (id2 <= id || I(*s2, 2) != p609aapi::LAIR || I(*s2, 3) != I(*s, 3) || I(*s2, 8) == I(*s, 8)) continue;
            // two lairs of different monsters in one region: their spans in event order must not overlap, except
            // where a settlement's cell is the lair (an overrun or a rising at a ruin, P5-02 6.3)
            if (I(*s, 6) != 0 || I(*s2, 6) != 0) continue;
            // lead ruling L-A38: "one open lair per region" does not bind a deep waking (a deep kind wakes from a
            // mine and makes no caps test, P5-02 and P5-07): the pair is skipped when either monster is of a deep kind
            const auto deep_lair = [&](const Row& lair) {
                const auto m = w.monster.find(I(lair, 8));
                return m != w.monster.end() && K.wakes_deep(I(*m->second, 2));
            };
            if (deep_lair(*s) || deep_lair(*s2)) continue;
            if (lair_open_at_event(*s, I(*s2, 10)) && I(*s2, 10) > I(*s, 10)) {
                out.push_back("2: lairs " + d(id) + " and " + d(id2) + " are open together in region " + d(I(*s, 3)));
            }
        }
    }
    // 5
    for (const auto& [id, m] : w.monster) {
        if (K.of(I(*m, 2)).hero_only && I(*m, 7) != 0 && W.key(I(*m, 7)) == "monster_slain") {
            out.push_back("5: hero_only monster " + d(id) + " was slain by a realm");
        }
    }
    for (const I64 e : W.of("monster_driven_off")) {
        const auto v = W.val(e, "maimed");
        if (!v) continue;
        const auto m = w.monster.find(W.one(e, "monster"));
        if (*v != 1 || m == w.monster.end() || !K.of(I(*m->second, 2)).hero_only) {
            out.push_back("5: event " + d(e) + " carries maimed for a kind that is not hero_only");
        }
    }
    // 6
    const auto hops = hop_table(W);
    if (has_key(W, "monster_moved")) {
        for (const I64 e : W.of("monster_moved")) {
            const I64 mid = W.one(e, "monster");
            const auto m = w.monster.find(mid);
            const auto a = w.site.find(W.one(e, "lair")), b = w.site.find(W.one(e, "former"));
            if (m == w.monster.end() || a == w.site.end() || b == w.site.end()) {
                out.push_back("6: event " + d(e) + " names missing rows");
                continue;
            }
            const I64 h = K.of(I(*m->second, 2)).roams;
            if (h <= 0) out.push_back("6: event " + d(e) + " moves a monster of a kind that does not roam");
            const std::vector<I64> cs = W.causes(e);
            if (cs.size() != 1U || W.key(cs[0]) != "monster_driven_off" || W.one(cs[0], "monster") != mid ||
                W.year(cs[0]) != W.year(e) || cs[0] != e - 1) {
                out.push_back("6: event " + d(e) + " does not directly follow its driving off");
            }
            const I64 r0 = I(*b->second, 3), r1 = I(*a->second, 3);
            const auto hr = hops.find(r0);
            const I64 dist = hr == hops.end() || hr->second.count(r1) == 0U ? -1 : hr->second.at(r1);
            if (dist < 1 || dist > h) out.push_back("6: event " + d(e) + " moves " + d(dist) + " borders, roams " + d(h));
            for (const auto& [sid, s] : w.site) {
                if (sid != a->first && I(*s, 2) == p609aapi::LAIR && I(*s, 3) == r1 && lair_open_at_event(*s, e)) {
                    out.push_back("6: event " + d(e) + " moves into region " + d(r1) + " beside the open lair " + d(sid));
                }
            }
        }
    }
    // 7 as amended by the critic round (impl notes 10.4, L-A55, L-A62): `curse` is curse_years on the raid that lays
    // a new wasting and absent on a renewal. Every raid of such a kind sets the entry (region, monster) to
    // year + curse_years (6.7, unchanged), so the wasting lies at a raid exactly when the monster's last raid into
    // that region was less than curse_years before.
    std::map<std::pair<I64, I64>, I64> last_raid;   // (monster, region) -> the year of its last raid there
    for (const I64 e : W.of("monster_raid")) {      // ascending event id
        const auto m = w.monster.find(W.one(e, "monster"));
        if (m == w.monster.end()) continue;
        const p609aapi::Myth& k = K.of(I(*m->second, 2));
        const I64 v = W.val(e, "curse").value_or(0);
        I64 want = 0;
        if (k.curse_permille > 0) {
            const std::pair<I64, I64> key{m->first, w.ev.at(e).region};
            const auto prev = last_raid.find(key);
            want = prev != last_raid.end() && prev->second + k.curse_years > w.ev.at(e).year ? 0 : k.curse_years;
            last_raid[key] = w.ev.at(e).year;
        }
        if (v != want) out.push_back("7: raid " + d(e) + " carries curse " + d(v) + ", the rule gives " + d(want));
    }
    // critic round 10.5: `moved` is 1 if and only if the next event is the monster_moved this driving off causes
    for (const I64 e : W.of("monster_driven_off")) {
        const bool told = W.val(e, "moved").value_or(0) == 1;
        const bool follows = W.has(e + 1) && W.key(e + 1) == "monster_moved" && W.causes(e + 1) == std::vector<I64>{e};
        if (told != follows) {
            out.push_back("6 (10.5): driving off " + d(e) + " has moved " + (told ? "1" : "0") + ", a move follows: " +
                          (follows ? "yes" : "no"));
        }
    }
    // critic round 10.2 (L-A53): a monster of a near_people kind that appeared by 44 (wild or by the floor) lies
    // within range_hops of a region with a settlement founded before the appearance and no ruin yet at it. (The
    // settlement's status in that very step is not stored: this is the part of "living" the rows give.)
    for (const auto& [id, m] : w.monster) {
        const p609aapi::Myth& k = K.of(I(*m, 2));
        const I64 born = I(*m, 5);
        if (!k.near_people || W.key(born) != "monster_appeared") continue;
        const I64 r = w.ev.at(born).region;
        const auto kk = K.key.find(I(*m, 2));
        const auto rh = kk == K.key.end() ? K.range_hops.end() : K.range_hops.find(kk->second);
        const I64 range = rh == K.range_hops.end() ? 0 : rh->second;
        const auto hr = hops.find(r);
        bool near = false;
        for (const auto& [sid, u] : w.stl) {   // settlement: 4 region, 7 founding_event, 13 ruin_event
            if (I(*u, 7) >= born || (I(*u, 13) != 0 && I(*u, 13) <= born)) continue;
            I64 dist = I(*u, 4) == r ? 0 : -1;
            if (dist < 0 && hr != hops.end()) {
                const auto dq = hr->second.find(I(*u, 4));
                if (dq != hr->second.end()) dist = dq->second;
            }
            if (dist >= 0 && dist <= range) {
                near = true;
                break;
            }
        }
        if (!near) {
            out.push_back("10.2: monster " + d(id) + " of a near_people kind appeared in region " + d(r) +
                          " with no settlement within " + d(range) + " borders");
        }
    }
    // 8
    std::vector<I64> floors;
    for (const I64 e : W.of("monster_appeared")) {
        if (W.val(e, "floor").value_or(0) != 0) floors.push_back(e);
    }
    if (floors.size() > 1U) out.push_back("8: " + d(static_cast<I64>(floors.size())) + " floor appearances");
    if (!floors.empty()) {
        const I64 e = floors.front();
        if (floor_after <= 0 || W.year(e).value_or(-1) < p609a_f::floor_year(E, floor_after)) {
            out.push_back("8: the floor appearance " + d(e) + " comes before E x floor_after_permille div 1000");
        }
        const auto fm = w.monster.find(W.one(e, "monster"));
        if (fm == w.monster.end() || K.of(I(*fm->second, 2)).floor_rank <= 0) out.push_back("8: the floor made no floor kind");
        for (const auto& [id, m] : w.monster) {
            if (K.of(I(*m, 2)).floor_rank > 0 && I(*m, 5) < e) out.push_back("8: floor kind monster " + d(id) + " precedes the floor");
        }
    }
    // 12
    if (shipped_ids) {
        const auto& old = p609aapi::old_kind_keys();
        for (std::size_t i = 0; i < old.size(); ++i) {
            const auto it = K.key.find(static_cast<I64>(i + 1));
            if (it == K.key.end() || it->second != old[i]) out.push_back("12: monster kind " + d(static_cast<I64>(i + 1)) + " is not " + old[i]);
        }
        const auto& nk = p609aapi::new_kind_keys();
        for (std::size_t i = 0; i < nk.size(); ++i) {
            const auto it = K.key.find(static_cast<I64>(10 + i));
            if (it == K.key.end() || it->second != nk[i]) out.push_back("12 (6.1): monster kind " + d(static_cast<I64>(10 + i)) + " is not " + nk[i]);
        }
    }
    return out;
}

// The layers 17's invariants 3, 4 and 9 read, as a p609a_f::Grid.
inline p609a_f::Grid grid_of(const worldgen::db::WorldReader& r) {
    p609a_f::Grid g;
    const auto read = [&](const char* name, std::vector<I64>& dst) {
        auto l = r.read_layer(name);
        REQUIRE_MESSAGE(l.ok(), "layer " << name);
        const worldgen::db::LayerGrid& grid = l.value().grid;
        g.n = static_cast<I64>(grid.width);
        std::visit(
            [&](const auto& v) {
                dst.clear();
                for (const auto x : v) dst.push_back(static_cast<I64>(x));
            },
            grid.values);
    };
    read("region", g.region);
    read("water", g.water);
    read("habitability", g.hab);
    read("elevation", g.elev);
    read("biome", g.biome);
    return g;
}
// 17 items 3, 4 and 9 by an independent scan of the layers. 3 is checked in its sound form: a lair of a kind with
// a lair ground that is not on a cell of its candidate set is an error when some candidate cell of its region was
// never the cell of a settlement or of an earlier site (such a cell cannot have been taken); a lair on a candidate
// cell must rank no worse than every such never-used candidate cell.
inline std::vector<std::string> layer_violations(const World& W, const Kinds& K, const p609a_f::Grid& g,
                                                 const std::map<std::string, I64>& biome_id,
                                                 const std::map<std::string, std::map<std::string, I64>>& weights,
                                                 const std::vector<Row>& region_biome, const std::map<I64, std::string>& biome_key,
                                                 I64 prey_shore_cells) {
    std::vector<std::string> out;
    const auto& w = W.w();
    std::set<std::pair<I64, I64>> stl_cells;
    for (const auto& [id, s] : w.stl) stl_cells.insert({I(*s, 2), I(*s, 3)});
    for (const auto& [sid, s] : w.site) {   // 3
        if (I(*s, 2) != p609aapi::LAIR || I(*s, 6) != 0 || I(*s, 8) == 0) continue;
        const auto m = w.monster.find(I(*s, 8));
        if (m == w.monster.end()) continue;
        const bool by_appear = W.key(I(*s, 10)) == "monster_appeared" || W.key(I(*s, 10)) == "monster_moved";
        const p609aapi::Myth& k = K.of(I(*m->second, 2));
        if (!by_appear || k.lair_ground == "any") continue;
        std::set<I64> biomes;
        for (const std::string& b : k.lair_biomes) {
            if (const auto it = biome_id.find(b); it != biome_id.end()) biomes.insert(it->second);
        }
        std::set<std::pair<I64, I64>> used = stl_cells;
        for (const auto& [id2, s2] : w.site) {
            if (I(*s2, 10) < I(*s, 10)) used.insert({I(*s2, 4), I(*s2, 5)});
        }
        const I64 x = I(*s, 4), y = I(*s, 5), rid = I(*s, 3);
        const bool on = g.region[g.at(x, y)] == rid && g.water[g.at(x, y)] == 0 && p609a_f::candidate(g, k.lair_ground, biomes, x, y);
        const auto mine = p609a_f::rank_key(g, k.lair_ground, x, y);
        for (I64 yy = 0; yy < g.n; ++yy) {
            for (I64 xx = 0; xx < g.n; ++xx) {
                if (g.region[g.at(xx, yy)] != rid || g.water[g.at(xx, yy)] != 0 || used.count({xx, yy}) != 0U) continue;
                if (!p609a_f::candidate(g, k.lair_ground, biomes, xx, yy)) continue;
                if (!on) {
                    out.push_back("3: lair " + d(sid) + " is off its candidate set though " + d(xx) + "," + d(yy) + " was free");
                    yy = g.n;
                    break;
                }
                if (p609a_f::rank_key(g, k.lair_ground, xx, yy) < mine) {
                    out.push_back("3: lair " + d(sid) + " ranks behind the free candidate cell " + d(xx) + "," + d(yy));
                    yy = g.n;
                    break;
                }
            }
        }
    }
    for (const I64 e : W.of("monster_raid")) {   // 4
        const auto m = w.monster.find(W.one(e, "monster"));
        if (m == w.monster.end() || K.of(I(*m->second, 2)).prey != "shore") continue;
        const auto u = w.stl.find(w.ev.at(e).settlement);
        if (u == w.stl.end() || !p609a_f::near_lake(g, I(*u->second, 2), I(*u->second, 3), prey_shore_cells)) {
            out.push_back("4: raid " + d(e) + " of a shore kind strikes a settlement with no lake within " + d(prey_shore_cells));
        }
    }
    // critic round 10.3 (L-A54): a raid of an own_water kind strikes a settlement on a lake body that the cell of
    // the monster's lair at the raid touches ("0 raids across dry land")
    std::vector<I64> lab;
    for (const I64 e : W.of("monster_raid")) {
        const auto m = w.monster.find(W.one(e, "monster"));
        if (m == w.monster.end() || !K.of(I(*m->second, 2)).own_water) continue;
        if (lab.empty()) lab = p609a_f::lake_bodies(g);
        const Row* lair = nullptr;   // the monster's lair open at e: its last lair with origin_event < e not ended before e
        for (const auto& [sid, s] : w.site) {
            if (I(*s, 2) == p609aapi::LAIR && I(*s, 8) == m->first && I(*s, 10) < e && (I(*s, 12) == 0 || I(*s, 12) > e)) lair = s;
        }
        const auto u = w.stl.find(w.ev.at(e).settlement);
        if (lair == nullptr || u == w.stl.end()) {
            out.push_back("10.3: raid " + d(e) + " of an own_water kind has no lair or no settlement");
            continue;
        }
        const std::set<I64> own = p609a_f::own_bodies(g, lab, I(*lair, 4), I(*lair, 5));
        if (!p609a_f::on_own_water(g, lab, I(*u->second, 2), I(*u->second, 3), prey_shore_cells, own)) {
            out.push_back("10.3: raid " + d(e) + " strikes settlement " + d(u->first) + ", which is not on a lake its lair " +
                          d(I(*lair, 0)) + " touches");
        }
    }
    std::map<I64, I64> shore;   // 9
    for (I64 y = 0; y < g.n; ++y) {
        for (I64 x = 0; x < g.n; ++x) {
            const I64 r = g.region[g.at(x, y)];
            if (r != 0 && g.water[g.at(x, y)] == 0 && p609a_f::is_shore(g, x, y)) ++shore[r];
        }
    }
    for (const auto& [id, m] : w.monster) {
        const auto kk = K.key.find(I(*m, 2));
        if (kk == K.key.end()) continue;
        const p609aapi::Myth& k = K.of(I(*m, 2));
        if (k.habitat_min <= 0 && k.shore_weight <= 0) continue;
        if (W.key(I(*m, 5)) != "monster_appeared") continue;   // a god-sent or risen monster is not born by 6.2's test
        const I64 r = w.ev.at(I(*m, 5)).region;
        std::vector<std::pair<I64, I64>> cw;
        const auto wt = weights.find(kk->second);
        for (const Row& rb : region_biome) {
            if (I(rb, 0) != r) continue;
            const auto bk = biome_key.find(I(rb, 1));
            I64 wgt = 0;
            if (wt != weights.end() && bk != biome_key.end()) {
                if (const auto x = wt->second.find(bk->second); x != wt->second.end()) wgt = x->second;
            }
            cw.emplace_back(I(rb, 2), wgt);
        }
        const I64 h = p609a_f::habitat(cw, shore[r], k.shore_weight);
        if (!p609a_f::habitat_ok(h, k.habitat_min)) {
            out.push_back("9: monster " + d(id) + " was born in region " + d(r) + " with H " + d(h) + " below " + d(std::max<I64>(1, k.habitat_min)));
        }
    }
    return out;
}

// The five [stats] values of 12 from the rows, as the report prints them.
inline std::map<std::string, std::string> stats(const World& W, const Kinds& K) {
    std::map<std::string, std::string> out;
    const auto& w = W.w();
    const auto count_val = [&](const char* key, const char* value) {
        I64 n = 0;
        for (const I64 e : W.of(key)) n += W.val(e, value).value_or(0) != 0 ? 1 : 0;
        return n;
    };
    out["monsters_moved"] = d(has_key(W, "monster_moved") ? static_cast<I64>(W.of("monster_moved").size()) : 0);
    out["monsters_maimed"] = d(count_val("monster_driven_off", "maimed"));
    out["wastings_laid"] = d(count_val("monster_raid", "curse"));
    out["monster_floor"] = d(count_val("monster_appeared", "floor") != 0 ? 1 : 0);
    // lead ruling L-A13: a new kind sets at least one of the eleven fields to a value other than its absent value;
    // one count per such kind in kind id order, `0` when the data has none (no kind key is named)
    std::string nk;
    for (const auto& [kid, key] : K.key) {
        if (K.of(kid) == p609aapi::Myth{}) continue;
        I64 n = 0;
        for (const auto& [id, m] : w.monster) n += I(*m, 2) == kid ? 1 : 0;
        nk += (nk.empty() ? "" : "/") + d(n);
    }
    out["monsters_new_kinds"] = nk.empty() ? "0" : nk;
    return out;
}

}  // namespace p609a_check
