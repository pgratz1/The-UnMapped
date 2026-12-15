#pragma once

// P6-04 sites and dungeon records (docs/specs/p6-04-sites-dungeon-records.md r3): the C++ port of the test writer's
// reference worldgen/tests/reference/p6_04_sites_reference.py. Written from the spec and the reference, never from the
// engine's code. It uses only library API that exists before P6-04 (the world reader, stream_key, history::draw and
// weighted, sha256) and the P6-03 port's reading helpers and points codec, so it compiles and runs before integration:
// the golden test compares it with the golden file now (on 0.45.0 worlds, whose history is the stage's exact input),
// and the property tests compare a 0.46.0 world's four tables with it after integration.
//
// Contents (spec sections): the tuning of 10 (shipped_tuning, small_tuning, tuning_messages), layout seeds (4), intents
// and ids (5), placement (6: Masks, candidates, place, default_anchor, battlefield_spec, grave_spec), resting places and
// links (7), dungeons (8), the reader checks S1 to E1 (14, site_tables_problem), the [derived_sites] lines (15), the
// glyphs and pixels of 16, the hand-made grids (worldgen/tests/data/sites/grids.txt) and the golden's line makers.
// r3 (section 31): burial grounds (6.5), the restless dead (8.2a), rows of tombs and barrows only with something inside
// (8.1), one hoard one dungeon (8.3 item 4), levels (8.4), S8, D1a and D1b (14), the report lines (15), glyphs without
// plates and one tomb glyph per cell (16), invariants 10 to 13 (20).

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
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

namespace p604_f {

using I64 = std::int64_t;
using I32 = std::int32_t;
using U8 = std::uint8_t;
using Tuning = std::map<std::string, I64>;
inline std::size_t sz(I64 x) { return static_cast<std::size_t>(x); }
inline std::string d(I64 x) { return std::to_string(x); }

inline constexpr I64 SITE_BATTLEFIELD = 11, SITE_BARROW = 12, SITE_TOMB = 13, SITE_GRAVE = 14, SITE_RUIN = 15;
inline constexpr I64 ORIGIN_TOMB = 1, ORIGIN_MINE = 2, ORIGIN_FORTRESS = 3, ORIGIN_SANCTUM = 4, ORIGIN_LAIR = 5;
inline constexpr I64 LINK_ORIGIN = 1, LINK_RESTING = 2, LINK_LAID = 3;
inline constexpr I64 LEVELS_MAX = 4;
inline constexpr const char* META_BARROW = "sites.barrow_min_dead";
inline constexpr const char* META_FALLBACKS = "sites.fallbacks";
inline bool is_battle(I64 k) { return k == 22 || k == 23 || k == 71 || k == 85; }

struct Fatal : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// --- 10: tuning ----------------------------------------------------------------------------------------------------
struct Field {
    std::string name;
    I64 lo = 0, hi = 0, value = 0;
};
inline const std::vector<Field>& fields() {
    static const std::vector<Field> v = {
        {"field_min_cells", 0, 64, 3},         {"field_max_cells", 1, 128, 24},   {"pass_field_cells", 1, 64, 6},
        {"road_permille", 1000, 20000, 3000},  {"barrow_min_dead", 1, 1000000, 400}, {"barrow_max_cells", 1, 32, 4},
        {"tomb_min_cells", 0, 64, 4},          {"tomb_max_cells", 1, 128, 16},    {"caster_tomb_max_cells", 1, 64, 6},
        {"grave_max_cells", 1, 64, 8},         {"settlement_gap_cells", 0, 16, 2}, {"fallback_factor", 1, 4, 2}};
    return v;
}
inline Tuning shipped_tuning() {
    Tuning t;
    for (const Field& f : fields()) t[f.name] = f.value;
    return t;
}
inline Tuning small_tuning() {   // 23.4
    Tuning t = shipped_tuning();
    t["barrow_min_dead"] = 50;
    t["field_max_cells"] = 8;
    t["fallback_factor"] = 1;
    return t;
}
inline std::vector<std::string> tuning_messages(const Tuning& t) {
    std::vector<std::string> out;
    for (const Field& f : fields()) {
        const auto it = t.find(f.name);
        if (it == t.end()) {
            out.push_back("missing required field \"" + f.name + "\"");
        } else if (it->second < f.lo || it->second > f.hi) {
            out.push_back("'derive.sites." + f.name + "' is " + d(it->second) + "; expected an integer from " + d(f.lo) + " to " + d(f.hi));
        }
    }
    if (!out.empty()) return out;
    if (t.at("field_min_cells") > t.at("field_max_cells")) {
        out.push_back("field_min_cells " + d(t.at("field_min_cells")) + " is above field_max_cells " + d(t.at("field_max_cells")));
    }
    if (t.at("tomb_min_cells") > t.at("tomb_max_cells")) {
        out.push_back("tomb_min_cells " + d(t.at("tomb_min_cells")) + " is above tomb_max_cells " + d(t.at("tomb_max_cells")));
    }
    return out;
}
// A derive/sites.toml of `key = value` lines (the fixture's form); absent fields stay absent.
inline Tuning read_tuning_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing " << path);
    Tuning t;
    for (std::string l; std::getline(in, l);) {
        if (l.empty() || l[0] == '#' || l[0] == '[') continue;
        const auto eq = l.find('=');
        if (eq == std::string::npos) continue;
        std::string k = l.substr(0, eq), v = l.substr(eq + 1);
        k.erase(k.find_last_not_of(' ') + 1);
        t[k] = std::stoll(v);
    }
    return t;
}
inline std::string fixture_tuning_path() { return std::string(UNMAPPED_TEST_SOURCE_ROOT) + "/worldgen/tests/data/sites/derive/sites.toml"; }

// --- 2, 4: draws, layout seeds -------------------------------------------------------------------------------------
inline I64 as_i64(std::uint64_t u) { return static_cast<I64>(u); }   // two's complement (C++20)
inline I64 layout_seed(std::uint64_t seed, I64 id) {
    return as_i64(worldgen::history::draw(worldgen::stream_key(seed, "derive.sites.layout"), 0, static_cast<std::uint64_t>(id), 0, 0));
}
inline std::uint64_t place_key(std::uint64_t seed) { return worldgen::stream_key(seed, "derive.sites.place"); }
inline std::uint64_t place_draw(std::uint64_t kp, I64 kind, I64 key, I64 level) {
    return worldgen::history::draw(kp, static_cast<std::uint64_t>(kind), static_cast<std::uint64_t>(key), 0, static_cast<std::uint64_t>(level));
}
inline I64 height_mm(I64 e) { return e > 0 ? 40 * e : 100 * e; }
inline I64 octile5(I64 dx, I64 dy) {
    const I64 ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    return 5 * std::max(ax, ay) + 2 * std::min(ax, ay);
}
inline I64 pq(std::vector<I64> xs, I64 q) {
    if (xs.empty()) return 0;
    std::sort(xs.begin(), xs.end());
    return xs[sz((static_cast<I64>(xs.size()) - 1) * q / 100)];
}

// --- Inputs (2) ----------------------------------------------------------------------------------------------------
struct Event {
    I64 id = 0, year = 0, kind = 0, region = 0;
    std::map<std::string, std::vector<I64>> roles;
    std::map<std::string, I64> values;
    std::vector<I64> causes;   // ascending
    [[nodiscard]] I64 role(const std::string& n) const {
        const auto it = roles.find(n);
        return it == roles.end() || it->second.empty() ? 0 : it->second.front();
    }
    [[nodiscard]] bool names(const std::string& n, I64 id_) const {
        const auto it = roles.find(n);
        return it != roles.end() && std::find(it->second.begin(), it->second.end(), id_) != it->second.end();
    }
    [[nodiscard]] I64 value(const std::string& n) const {
        const auto it = values.find(n);
        return it == values.end() ? 0 : it->second;
    }
};
struct Settlement {
    I64 x = 0, y = 0, region = 0, founded = 0;
    std::optional<I64> ruined;
    I64 ruin_event = 0, owner = 0, kind = 0;
};
struct Site {
    I64 kind = 0, region = 0, x = 0, y = 0, settlement = 0, civ = 0, monster = 0, origin_year = 0, origin_event = 0;
};
struct Figure {
    I64 role = 0, status = 0, civ = 0;
    std::optional<I64> died;
    I64 death_event = 0, death_region = 0, death_settlement = 0;
};
struct Monster {
    I64 kind = 0, lair = 0, status = 0, hoard = 0;
};
struct Holding {
    I64 artifact = 0, seq = 0;
    std::optional<I64> to;
    I64 state = 0, type = 0, holder = 0, region = 0, settlement = 0, site = 0, x = 0, y = 0, event = 0;
};
struct Road {
    I64 id = 0, kind = 0, built = 0;
    std::optional<I64> ended;
    I64 event = 0, trace = 0;
    std::vector<I64> cells;
};
struct Pass {
    I64 col_x = 0, col_y = 0;
    std::vector<I64> path;
};
struct Ruled {   // (r3) a `relation` row of kind `ruled`: a figure (a_type 6) over a civilization (b_type 3)
    I64 figure = 0, civ = 0, since = 0;
    std::optional<I64> until;
    I64 since_event = 0, until_event = 0;
};
using DRow = std::array<I64, 9>;   // id, kind, region, x, y, settlement, founder_civ, origin_year, origin_event
using LRow = std::array<I64, 2>;   // site, layout_seed
using GRow = std::array<I64, 7>;   // site, origin, inhabitant_type, inhabitant, goal_type, goal, levels
using ERow = std::array<I64, 3>;   // event, site, link
struct Stored {
    std::vector<DRow> derived;
    std::vector<LRow> layout;
    std::vector<GRow> dungeon;
    std::vector<ERow> links;
};
// P6-04a integration (L-P6): the rows of a 0.48.0 world that are still P6-04's: every derived row but the dens
// (kind 16), every layout row but a den's, every event_site row of link 1 to 3 at a site that is not a den. The
// dungeon rows are kept as stored; at 0.48.0 they carry P6-04a's goals and levels and are compared by its tests.
inline Stored p604_rows(const Stored& s) {
    Stored o;
    std::set<I64> dens;
    for (const DRow& r : s.derived) {
        if (r[1] == 16) {
            dens.insert(r[0]);
        } else {
            o.derived.push_back(r);
        }
    }
    for (const LRow& r : s.layout) {
        if (dens.count(r[0]) == 0) o.layout.push_back(r);
    }
    o.dungeon = s.dungeon;
    for (const ERow& e : s.links) {
        if (e[2] >= 1 && e[2] <= 3 && dens.count(e[1]) == 0) o.links.push_back(e);
    }
    return o;
}
inline std::vector<ERow> p604_links(const std::vector<ERow>& v, const Stored& s) {
    Stored t;
    t.derived = s.derived;
    t.links = v;
    return p604_rows(t).links;
}
struct World {
    I64 N = 0;
    std::uint64_t seed = 0;
    I64 E = 0;
    std::vector<std::string> stages;
    std::map<std::string, std::string> meta;
    std::vector<I64> water, walk, region, elev;
    std::map<I64, std::array<I64, 4>> bounds;
    std::map<I64, std::pair<I64, I64>> rseed;
    std::map<I64, Pass> passes;
    std::map<I64, Event> events;
    std::map<I64, Settlement> settlements;
    std::map<I64, Site> sites;
    std::map<I64, Figure> figures;
    std::map<I64, Monster> monsters;
    std::map<I64, I64> wake;
    std::vector<Holding> holdings;   // ascending (artifact, seq)
    std::map<I64, I64> books;        // id -> author
    std::map<I64, I64> factions;     // id -> status
    std::vector<Road> roads;
    std::map<I64, I64> artifact_god;   // (r3) artifact -> god
    std::map<I64, I64> god_camp;       // (r3) god -> camp
    std::vector<Ruled> ruled;          // (r3) ascending (civ, since_event, figure)
    std::optional<Stored> stored;
    // caches
    mutable std::optional<std::map<I64, I64>> deep_last;
    mutable std::optional<std::map<I64, I64>> walk_cache;   // (r3) walkers: figure -> its largest corruption
    mutable std::optional<std::map<I64, std::vector<std::pair<I64, std::optional<I64>>>>> road_idx;
    [[nodiscard]] I64 cell(I64 x, I64 y) const { return y * N + x; }
    [[nodiscard]] bool has_stage(const std::string& s) const { return std::find(stages.begin(), stages.end(), s) != stages.end(); }
};

inline const std::vector<I64>& needed_kinds() {
    static const std::vector<I64> k = {22, 23, 71, 85, 86, 89, 90, 109, 93, 94, 95, 96, 97, 98, 99, 108, 131, 116, 142, 117, 118, 119};
    return k;
}

inline World load_world(const std::string& path) {
    namespace dt = p603_f::detail;
    using dt::I;
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE_MESSAGE(opened.ok(), "cannot open " << path);
    const worldgen::db::WorldReader& r = opened.value();
    World w;
    w.N = static_cast<I64>(r.map_size());
    w.seed = r.seed();
    w.E = std::stoll(r.meta("history_end_year").value_or("0"));
    w.stages = r.stages();
    for (const auto& m : r.meta_entries()) w.meta[m.key] = m.value;
    w.water = dt::layer_ints(r, "water");
    w.walk = dt::layer_ints(r, "walk_area");
    w.region = dt::layer_ints(r, "region");
    w.elev = dt::layer_ints(r, "elevation");
    for (const auto& c : dt::rows(r, "region")) {
        w.bounds[I(c, 0)] = {I(c, 3), I(c, 4), I(c, 5), I(c, 6)};
        w.rseed[I(c, 0)] = {I(c, 7), I(c, 8)};
    }
    for (const auto& c : dt::rows(r, "pass")) {
        const p603_f::Bytes b = dt::B(c, 8);
        Pass p{I(c, 4), I(c, 5), {}};
        for (std::size_t k = 0; k + 3 < b.size(); k += 4) {
            p.path.push_back(static_cast<I64>(static_cast<std::uint32_t>(b[k]) | (static_cast<std::uint32_t>(b[k + 1]) << 8U) |
                                              (static_cast<std::uint32_t>(b[k + 2]) << 16U) | (static_cast<std::uint32_t>(b[k + 3]) << 24U)));
        }
        w.passes[I(c, 0)] = p;
    }
    if (dt::has_table(r, "artifact_holding")) {
        for (const auto& c : dt::rows(r, "artifact_holding")) {
            w.holdings.push_back(Holding{I(c, 0), I(c, 1), dt::On(c, 3), I(c, 4), I(c, 5), I(c, 6), I(c, 7), I(c, 8), I(c, 9), I(c, 10),
                                         I(c, 11), I(c, 12)});
        }
    }
    if (dt::has_table(r, "event")) {
        std::set<I64> held;   // L-S2: the events of open state-5 holdings (a grave's origin)
        for (const Holding& h : w.holdings) {
            if (!h.to && h.state == 5) held.insert(h.event);
        }
        std::map<std::pair<I64, I64>, std::string> role, vkey;
        for (const auto& c : dt::rows(r, "event_kind_role")) role[{I(c, 0), I(c, 1)}] = c[2].bytes;
        for (const auto& c : dt::rows(r, "event_kind_value")) vkey[{I(c, 0), I(c, 1)}] = c[2].bytes;
        for (const auto& c : dt::rows(r, "event")) w.events[I(c, 0)] = Event{I(c, 0), I(c, 1), I(c, 3), I(c, 5), {}, {}, {}};
        const auto needed = [&](I64 eid) -> Event* {
            const auto it = w.events.find(eid);
            if (it == w.events.end()) return nullptr;
            const auto& k = needed_kinds();
            return std::find(k.begin(), k.end(), it->second.kind) != k.end() || held.count(eid) != 0U ? &it->second : nullptr;
        };
        for (const auto& c : dt::rows(r, "event_participant")) {
            if (Event* e = needed(I(c, 0))) e->roles[role.at({e->kind, I(c, 2)})].push_back(I(c, 4));
        }
        for (const auto& c : dt::rows(r, "event_value")) {
            if (Event* e = needed(I(c, 0))) e->values[vkey.at({e->kind, I(c, 1)})] = I(c, 2);
        }
        for (const auto& c : dt::rows(r, "event_cause")) {
            if (Event* e = needed(I(c, 0))) e->causes.push_back(I(c, 1));
        }
        for (auto& [id, e] : w.events) std::sort(e.causes.begin(), e.causes.end());
    }
    if (dt::has_table(r, "settlement")) {
        for (const auto& c : dt::rows(r, "settlement")) {
            w.settlements[I(c, 0)] = Settlement{I(c, 2), I(c, 3), I(c, 4), I(c, 6), dt::On(c, 12), I(c, 13), I(c, 8), I(c, 9)};
        }
    }
    if (dt::has_table(r, "site")) {
        for (const auto& c : dt::rows(r, "site")) {
            w.sites[I(c, 0)] = Site{I(c, 2), I(c, 3), I(c, 4), I(c, 5), I(c, 6), I(c, 7), I(c, 8), I(c, 9), I(c, 10)};
        }
    }
    if (dt::has_table(r, "figure")) {
        for (const auto& c : dt::rows(r, "figure")) {
            w.figures[I(c, 0)] = Figure{I(c, 3), I(c, 14), I(c, 6), dt::On(c, 10), I(c, 11), I(c, 12), I(c, 13)};
        }
    }
    if (dt::has_table(r, "monster")) {
        for (const auto& c : dt::rows(r, "monster")) w.monsters[I(c, 0)] = Monster{I(c, 2), I(c, 3), I(c, 9), I(c, 10)};
        for (const auto& c : dt::rows(r, "monster_kind")) w.wake[I(c, 0)] = I(c, 5);
    }
    if (dt::has_table(r, "book")) {
        for (const auto& c : dt::rows(r, "book")) w.books[I(c, 0)] = I(c, 2);
    }
    if (dt::has_table(r, "faction")) {
        for (const auto& c : dt::rows(r, "faction")) w.factions[I(c, 0)] = I(c, 12);
    }
    if (dt::has_table(r, "artifact")) {   // r3, 2: artifact.god
        for (const auto& c : dt::rows(r, "artifact")) w.artifact_god[I(c, 0)] = I(c, 6);
    }
    if (dt::has_table(r, "god")) {   // r3, 2: god.camp
        for (const auto& c : dt::rows(r, "god")) w.god_camp[I(c, 0)] = I(c, 2);
    }
    if (dt::has_table(r, "relation")) {   // r3, 2: the `ruled` rows
        for (const auto& c : dt::rows(r, "relation")) {
            if (c[4].bytes != "ruled" || I(c, 0) != 6 || I(c, 2) != 3) continue;
            w.ruled.push_back(Ruled{I(c, 1), I(c, 3), I(c, 5), dt::On(c, 6), I(c, 7), I(c, 8)});
        }
        std::sort(w.ruled.begin(), w.ruled.end(), [](const Ruled& a, const Ruled& b) { return std::tie(a.civ, a.since_event, a.figure) < std::tie(b.civ, b.since_event, b.figure); });
    }
    if (dt::has_table(r, "road")) {
        for (const auto& c : dt::rows(r, "road")) {
            Road rd{I(c, 0), I(c, 1), I(c, 9), dt::On(c, 11), I(c, 10), I(c, 13), {}};
            const auto cells = p603_f::decode_points(dt::B(c, 15), w.N);
            REQUIRE_MESSAGE(cells.has_value(), "road r" << rd.id << " has bad points");
            for (const I32 x : *cells) rd.cells.push_back(x);
            w.roads.push_back(std::move(rd));
        }
    }
    if (dt::has_table(r, "derived_site")) {
        Stored s;
        const auto arr = [](const std::vector<worldgen::db::ColumnValue>& c, auto& out) {
            for (std::size_t k = 0; k < out.size(); ++k) out[k] = c[k].integer;
        };
        for (const auto& c : dt::rows(r, "derived_site")) {
            DRow x{};
            arr(c, x);
            s.derived.push_back(x);
        }
        for (const auto& c : dt::rows(r, "site_layout")) {
            LRow x{};
            arr(c, x);
            s.layout.push_back(x);
        }
        for (const auto& c : dt::rows(r, "dungeon")) {
            GRow x{};
            arr(c, x);
            s.dungeon.push_back(x);
        }
        for (const auto& c : dt::rows(r, "event_site")) {
            ERow x{};
            arr(c, x);
            s.links.push_back(x);
        }
        w.stored = std::move(s);
    }
    return w;
}

// --- 2, 5: the record's facts ---------------------------------------------------------------------------------------
inline std::vector<I64> battles(const World& w) {
    std::vector<I64> out;
    for (const auto& [id, e] : w.events) {
        if (is_battle(e.kind)) out.push_back(id);
    }
    return out;
}
inline I64 pass_of(const Event& e) { return e.kind == 23 || e.kind == 71 || e.kind == 85 ? e.value("pass") : 0; }
inline I64 dead_of(const Event& e) { return e.value("winner_dead") + e.value("loser_dead"); }
inline I64 battle_of(const World& w, I64 eid) {
    const auto it = w.events.find(eid);
    if (it == w.events.end()) return 0;
    for (const I64 c : it->second.causes) {
        const auto ce = w.events.find(c);
        if (ce != w.events.end() && is_battle(ce->second.kind)) return c;
    }
    return 0;
}
inline I64 tower_of(const World& w, I64 fid) {
    const Figure& f = w.figures.at(fid);
    I64 best = 0;
    for (const auto& [id, e] : w.events) {
        if ((e.kind == 90 || e.kind == 109) && e.names("figure", fid) && f.died && e.year <= *f.died) best = id;
    }
    return best != 0 ? w.events.at(best).role("site") : 0;
}
// "ruler", "caster" or "" (5.1, S-R5)
inline std::string died_at_home(const World& w, I64 fid) {
    const Figure& f = w.figures.at(fid);
    if (f.status != 3) return "";
    if (f.role == 1 && f.death_settlement > 0) return "ruler";
    if (f.role == 5 && tower_of(w, fid) > 0) return "caster";
    return "";
}
inline bool stands(const Settlement& s, I64 Y) { return s.founded <= Y && (!s.ruined || Y < *s.ruined); }
inline bool is_alive(const Monster& m) { return m.status == 1 || m.status == 2; }
inline I64 last_deep(const World& w, I64 mid) {
    if (!w.deep_last) {
        std::map<I64, I64> m;
        for (const auto& [id, e] : w.events) {
            if (e.kind >= 94 && e.kind <= 99) {
                const auto it = e.roles.find("monster");
                if (it != e.roles.end()) {
                    for (const I64 x : it->second) m[x] = id;
                }
            }
        }
        w.deep_last = std::move(m);
    }
    const auto it = w.deep_last->find(mid);
    return it == w.deep_last->end() ? 0 : it->second;
}
inline I64 seal_of(const World& w, I64 mid) {
    const I64 last = last_deep(w, mid);
    if (last == 0) return 0;
    const I64 k = w.events.at(last).kind;
    return k == 95 || k == 99 ? last : 0;
}
inline bool is_horror(const World& w, I64 mid) {
    const auto it = w.wake.find(w.monsters.at(mid).kind);
    return it != w.wake.end() && it->second == 3;
}
inline I64 mine_depth(const World& w, I64 site) {
    I64 depth = 0;
    for (const auto& [id, e] : w.events) {
        if (e.kind == 93 && e.role("site") == site) depth = std::max(depth, e.value("depth"));
    }
    return depth;
}
inline std::map<I64, std::vector<I64>> buried_events(const World& w) {
    std::map<I64, std::vector<I64>> out;
    for (const auto& [id, e] : w.events) {
        if (e.kind != 116) continue;
        const auto it = e.roles.find("figure");
        if (it == e.roles.end()) continue;
        for (const I64 f : it->second) out[f].push_back(id);
    }
    return out;
}

// L-S2 (2026-12-13): f -> the origin event of f's grave if f needs one: its smallest 116, else (a figure buried with an
// artifact that no 116 names) the event of the open state-5 holding of smallest artifact whose holder is f.
inline std::map<I64, I64> grave_origins(const World& w) {
    std::map<I64, I64> out;
    for (const auto& [f, evs] : buried_events(w)) out[f] = evs.front();
    for (const Holding& h : w.holdings) {   // ascending (artifact, seq)
        if (!h.to && h.state == 5 && out.count(h.holder) == 0U) out[h.holder] = h.event;
    }
    return out;
}

// --- r3, 2 and 8.2a: evil artifacts, the ruler of a 117, corruptions and who walks -----------------------------------
inline bool is_evil(const World& w, I64 a) {
    const auto g = w.artifact_god.find(a);
    if (g == w.artifact_god.end() || g->second == 0) return false;
    const auto c = w.god_camp.find(g->second);
    return c != w.god_camp.end() && c->second == 2;
}
// The smallest figure of the `ruled` rows over the 117's civilization with since_event <= e and (until NULL or
// until_event > e); 0 when none.
inline I64 ruler_of(const World& w, I64 eid) {
    const I64 c = w.events.at(eid).role("civilization");
    I64 best = 0;
    for (const Ruled& r : w.ruled) {
        if (r.civ == c && r.since_event <= eid && (!r.until || r.until_event > eid) && (best == 0 || r.figure < best)) best = r.figure;
    }
    return best;
}
// figure -> its largest corruption, for the figures that walk (no 119 of theirs after it; R3-3).
inline const std::map<I64, I64>& walkers(const World& w) {
    if (!w.walk_cache) {
        std::map<I64, I64> last, cast;
        for (const auto& [id, e] : w.events) {
            const auto it = e.roles.find("figure");
            if (e.kind == 118 && it != e.roles.end()) {
                for (const I64 f : it->second) last[f] = id;
            } else if (e.kind == 117) {
                const I64 f = ruler_of(w, id);
                if (f != 0) last[f] = id;
            } else if (e.kind == 119 && it != e.roles.end()) {
                for (const I64 f : it->second) cast[f] = id;
            }
        }
        std::map<I64, I64> out;
        for (const auto& [f, c] : last) {
            const auto ci = cast.find(f);
            if (ci == cast.end() || ci->second < c) out[f] = c;
        }
        w.walk_cache = std::move(out);
    }
    return *w.walk_cache;
}
inline std::set<I64> evil_holders(const World& w) {
    std::set<I64> out;
    for (const Holding& h : w.holdings) {
        if (!h.to && h.state == 5 && is_evil(w, h.artifact)) out.insert(h.holder);
    }
    return out;
}
inline std::vector<I64> fallen_in(const World& w, I64 b) {
    std::vector<I64> out;
    for (const auto& [fid, f] : w.figures) {
        const auto de = w.events.find(f.death_event);
        if (f.status == 4 && de != w.events.end() && de->second.kind == 86 && battle_of(w, de->first) == b) out.push_back(fid);
    }
    return out;
}
inline bool butchers_battle(const World& w, I64 b) {
    const auto e = w.events.find(b);
    if (e == w.events.end()) return false;
    for (const I64 c : e->second.causes) {
        const auto ce = w.events.find(c);
        if (ce != w.events.end() && ce->second.kind == 118) return true;
    }
    return false;
}

// --- 5: intents -----------------------------------------------------------------------------------------------------
inline std::set<I64> barrow_battles(const World& w, I64 bmd) {
    std::set<I64> of86, out;
    for (const auto& [id, e] : w.events) {
        if (e.kind == 86) {
            const I64 b = battle_of(w, id);
            if (b != 0) of86.insert(b);
        }
    }
    for (const I64 b : battles(w)) {
        if (dead_of(w.events.at(b)) >= bmd || of86.count(b) != 0U) out.insert(b);
    }
    return out;
}
struct Intent {
    I64 origin_event = 0, kind = 0, key = 0, origin_year = 0, settlement = 0, civ = 0, subject = 0;
};
inline std::vector<Intent> intents(const World& w, I64 bmd) {
    std::vector<Intent> out;
    const std::set<I64> bb = barrow_battles(w, bmd);
    for (const I64 b : battles(w)) {
        const Event& e = w.events.at(b);
        out.push_back({b, SITE_BATTLEFIELD, 0, e.year, 0, e.role("winner"), b});
        if (bb.count(b) != 0U) out.push_back({b, SITE_BARROW, 0, e.year, 0, e.role("winner"), b});
    }
    std::set<I64> tombs;
    for (const auto& [fid, f] : w.figures) {
        const std::string how = died_at_home(w, fid);
        if (how.empty()) continue;
        const I64 s = how == "ruler" ? f.death_settlement : w.sites.at(tower_of(w, fid)).settlement;
        out.push_back({f.death_event, SITE_TOMB, fid, *f.died, s, f.civ, fid});
        tombs.insert(fid);
    }
    for (const auto& [fid, oe] : grave_origins(w)) {
        if (tombs.count(fid) != 0U) continue;
        const auto fi = w.figures.find(fid);
        if (fi != w.figures.end() && fi->second.status == 4 && bb.count(battle_of(w, fi->second.death_event)) != 0U) continue;
        const Event& e = w.events.at(oe);
        out.push_back({e.id, SITE_GRAVE, fid, e.year, 0, e.role("civilization"), fid});
    }
    for (const auto& [sid, s] : w.settlements) {
        if (s.ruined) out.push_back({s.ruin_event, SITE_RUIN, sid, *s.ruined, sid, s.owner, sid});
    }
    std::sort(out.begin(), out.end(), [](const Intent& a, const Intent& b) {
        return std::tie(a.origin_event, a.kind, a.key) < std::tie(b.origin_event, b.kind, b.key);
    });
    return out;
}

// --- 6: placement ---------------------------------------------------------------------------------------------------
struct Masks {
    std::vector<U8> taken, near;
    Masks(const World& w, const Tuning& t) : taken(sz(w.N * w.N), 0), near(sz(w.N * w.N), 0) {
        for (const auto& [id, s] : w.sites) taken[sz(w.cell(s.x, s.y))] = 1;
        const I64 g = t.at("settlement_gap_cells") - 1;
        for (const auto& [id, s] : w.settlements) {
            taken[sz(w.cell(s.x, s.y))] = 1;
            if (g < 0) continue;
            for (I64 y = std::max<I64>(0, s.y - g); y <= std::min(w.N - 1, s.y + g); ++y) {
                for (I64 x = std::max<I64>(0, s.x - g); x <= std::min(w.N - 1, s.x + g); ++x) near[sz(y * w.N + x)] = 1;
            }
        }
    }
};
inline bool beside(const World& w, I64 c, I64 Y) {
    if (!w.road_idx) {
        std::map<I64, std::vector<std::pair<I64, std::optional<I64>>>> idx;
        for (const Road& r : w.roads) {
            if (r.kind != 1 && r.kind != 2) continue;
            for (const I64 x : r.cells) idx[x].push_back({r.built, r.ended});
        }
        w.road_idx = std::move(idx);
    }
    const I64 x = c % w.N, y = c / w.N;
    for (I64 dy = -1; dy <= 1; ++dy) {
        for (I64 dx = -1; dx <= 1; ++dx) {
            const I64 xx = x + dx, yy = y + dy;
            if (xx < 0 || yy < 0 || xx >= w.N || yy >= w.N) continue;
            const auto it = w.road_idx->find(yy * w.N + xx);
            if (it == w.road_idx->end()) continue;
            for (const auto& [b, e] : it->second) {
                if (b <= Y && (!e || Y < *e)) return true;
            }
        }
    }
    return false;
}
inline bool is_beach(const World& w, I64 c) {
    if (w.water[sz(c)] != 0) return false;
    const I64 x = c % w.N, y = c / w.N;
    for (I64 dy = -1; dy <= 1; ++dy) {
        for (I64 dx = -1; dx <= 1; ++dx) {
            const I64 xx = x + dx, yy = y + dy;
            if ((dx != 0 || dy != 0) && xx >= 0 && yy >= 0 && xx < w.N && yy < w.N && w.water[sz(yy * w.N + xx)] == 3) return true;
        }
    }
    return false;
}
struct Search {   // the arguments of 6.2's place
    I64 kind = 0, key = 0, R = 0, A = 0, rmin = 0, rmax = 0;
    bool walk = true;
    std::string extra = "none";   // "none" or "beach"
    std::string f = "flat";       // "flat", "road" or "rise"
    I64 year = 0;
};
inline I64 weight_f(const World& w, const Tuning& t, const Search& s, I64 c) {
    if (s.f == "flat") return 1000;
    if (s.f == "road") return beside(w, c, s.year) ? t.at("road_permille") : 1000;
    return height_mm(w.elev[sz(c)]) >= height_mm(w.elev[sz(s.A)]) ? 2000 : 1000;
}
struct Cand {
    I64 cell = 0, D = 0, w = 0;
};
inline std::vector<Cand> candidates(const World& w, const Tuning& t, const Masks& m, const Search& s, I64 rmin, I64 rmax, bool walk,
                                    const std::string& extra) {
    const I64 ax = s.A % w.N, ay = s.A / w.N, W = 5 * rmax + 1;
    std::vector<Cand> out;
    for (I64 y = std::max<I64>(0, ay - rmax); y <= std::min(w.N - 1, ay + rmax); ++y) {
        for (I64 x = std::max<I64>(0, ax - rmax); x <= std::min(w.N - 1, ax + rmax); ++x) {
            const I64 c = y * w.N + x;
            if (w.region[sz(c)] != s.R || w.water[sz(c)] != 0 || m.taken[sz(c)] != 0 || m.near[sz(c)] != 0) continue;
            const I64 D = octile5(x - ax, y - ay);
            if (D < 5 * rmin || D > 5 * rmax) continue;
            if (walk && w.walk[sz(c)] <= 0) continue;
            if (extra == "beach" && !is_beach(w, c)) continue;
            out.push_back({c, D, (W - D) * weight_f(w, t, s, c)});
        }
    }
    return out;
}
struct Placed {
    I64 cell = 0, level = 0;
};
inline Placed place(const World& w, const Tuning& t, const Masks& m, std::uint64_t kp, const Search& s) {
    const auto pick = [&](const std::vector<Cand>& c, I64 level) {
        std::vector<I64> ws;
        for (const Cand& x : c) ws.push_back(x.w);
        const std::size_t i = worldgen::history::weighted(place_draw(kp, s.kind, s.key, level), ws);
        return Placed{c[i].cell, level};
    };
    auto c = candidates(w, t, m, s, s.rmin, s.rmax, s.walk, s.extra);
    if (!c.empty()) return pick(c, 0);
    c = candidates(w, t, m, s, 0, s.rmax * t.at("fallback_factor"), false, "none");
    if (!c.empty()) return pick(c, 1);
    const I64 ax = s.A % w.N, ay = s.A / w.N;
    const auto& b = w.bounds.at(s.R);
    for (int level = 2; level <= 3; ++level) {
        std::optional<std::pair<I64, I64>> best;
        for (I64 y = b[1]; y <= b[3]; ++y) {
            for (I64 x = b[0]; x <= b[2]; ++x) {
                const I64 cc = y * w.N + x;
                if (w.region[sz(cc)] != s.R || w.water[sz(cc)] != 0) continue;
                if (level == 2 && (m.taken[sz(cc)] != 0 || m.near[sz(cc)] != 0)) continue;
                const std::pair<I64, I64> k{octile5(x - ax, y - ay), cc};
                if (!best || k < *best) best = k;
            }
        }
        if (best) return {best->second, level};
    }
    throw Fatal("sites: region " + d(s.R) + " has no dry cell");
}
inline std::pair<I64, std::string> default_anchor(const World& w, I64 R, I64 Y) {
    std::optional<std::pair<I64, I64>> best;
    for (const auto& [sid, s] : w.settlements) {
        if (s.region == R && stands(s, Y)) {
            const std::pair<I64, I64> k{s.founded, sid};
            if (!best || k < *best) best = k;
        }
    }
    if (best) {
        const Settlement& s = w.settlements.at(best->second);
        return {w.cell(s.x, s.y), "town"};
    }
    const auto& rs = w.rseed.at(R);
    return {w.cell(rs.first, rs.second), "seed"};
}
inline const Road* road_of_event(const World& w, I64 eid) {
    for (const Road& r : w.roads) {
        if (r.event == eid) return &r;
    }
    return nullptr;
}
// 6.3 for a battlefield: the search (kind, key and year set) and the anchor word
inline std::pair<Search, std::string> battlefield_spec(const World& w, const Tuning& t, I64 b) {
    const Event& e = w.events.at(b);
    Search s;
    s.kind = SITE_BATTLEFIELD;
    s.key = b;
    s.year = e.year;
    s.R = e.region;
    std::optional<I64> A;
    std::string word;
    const I64 p = pass_of(e);
    if (p > 0) {
        const Pass& ps = w.passes.at(p);
        if (w.region[sz(w.cell(ps.col_x, ps.col_y))] == s.R) {
            A = w.cell(ps.col_x, ps.col_y);
            word = "pass-col";
        } else {
            for (const I64 c : ps.path) {
                if (w.region[sz(c)] == s.R) {
                    A = c;
                    word = "pass-path";
                    break;
                }
            }
        }
        if (!A) std::tie(A, word) = default_anchor(w, s.R, e.year);
        s.A = *A;
        s.rmin = 0;
        s.rmax = t.at("pass_field_cells");
        s.walk = false;
        s.f = "flat";
        return {s, "pass:" + word};
    }
    if (e.value("gate") >= 1) {
        I64 c142 = 0;
        for (const I64 c : e.causes) {
            const auto it = w.events.find(c);
            if (it != w.events.end() && it->second.kind == 142) {
                c142 = c;
                break;
            }
        }
        const Road* r = c142 != 0 ? road_of_event(w, c142) : nullptr;
        if (r != nullptr && !r->cells.empty()) {
            for (std::size_t i = 1; i < r->cells.size(); ++i) {
                if (w.region[sz(r->cells[i])] == s.R && w.region[sz(r->cells[i - 1])] != s.R) {
                    A = r->cells[i];
                    word = "way-entry";
                    break;
                }
            }
            if (!A) {
                for (const I64 c : r->cells) {
                    if (w.region[sz(c)] == s.R) {
                        A = c;
                        word = "way-first";
                        break;
                    }
                }
            }
        }
        if (!A) std::tie(A, word) = default_anchor(w, s.R, e.year);
        s.A = *A;
        s.rmin = 0;
        s.rmax = t.at("field_max_cells");
        s.f = "road";
        return {s, "way:" + word};
    }
    std::tie(s.A, word) = default_anchor(w, s.R, e.year);
    s.rmin = t.at("field_min_cells");
    s.rmax = t.at("field_max_cells");
    s.f = "road";
    if (e.value("landing") == 1) {
        s.extra = "beach";
        return {s, "landing:" + word};
    }
    return {s, word};
}
inline std::tuple<I64, I64, std::string> grave_spec(const World& w, I64 fid, I64 e116) {
    const Figure& f = w.figures.at(fid);
    if (f.status == 5) {
        const auto de = w.events.find(f.death_event);
        const I64 m = de != w.events.end() ? de->second.role("monster") : 0;
        const auto mi = w.monsters.find(m);
        const I64 L = mi != w.monsters.end() ? mi->second.lair : 0;
        const auto li = w.sites.find(L);
        if (L > 0 && li != w.sites.end() && li->second.region == f.death_region) {
            return {li->second.region, w.cell(li->second.x, li->second.y), "lair"};
        }
    }
    const Holding* h = nullptr;
    for (const Holding& x : w.holdings) {
        if (x.event == e116 && x.state == 5 && (h == nullptr || x.artifact < h->artifact)) h = &x;
    }
    if (h == nullptr) {
        // L-S5 (integration, 6.3; I-2 over R-7): no burial holding: the death region's seed cell (else the 116's region)
        const auto ei = w.events.find(e116);
        const I64 R = f.death_region != 0 ? f.death_region : (ei != w.events.end() ? ei->second.region : 0);
        const auto rs = w.rseed.find(R);
        if (rs == w.rseed.end()) throw Fatal("sites: the grave of figure f" + d(fid) + " has no region");
        return {R, w.cell(rs->second.first, rs->second.second), "seed"};
    }
    return {h->region, w.cell(h->x, h->y), "holding"};
}

struct Derived {
    std::vector<DRow> rows;
    std::map<I64, std::pair<I64, I64>> keys;            // id -> (kind, subject)
    std::map<I64, std::optional<I64>> level;            // none for a ruin and for a later tomb of a burial ground
    std::map<I64, std::pair<std::string, I64>> anchor;  // id -> (word, cell)
    I64 fallbacks = 0;
    std::vector<LRow> layout;
    std::vector<GRow> dungeons;
    std::vector<ERow> links;
    std::map<I64, I64> rest;   // every figure -> its resting place, 0 none
    std::string fatal;         // the stage's fatal message, "" when it ran
};
inline Derived finish(const World& w, Derived dd, I64 bmd);
inline Derived derive(const World& w, const Tuning& t) {
    const I64 bmd = t.at("barrow_min_dead");
    Derived dd;
    const I64 H = w.sites.empty() ? 0 : w.sites.rbegin()->first;
    Masks m(w, t);
    const std::uint64_t kp = place_key(w.seed);
    std::map<I64, I64> battlefield_cell;
    std::map<I64, std::pair<I64, I64>> ground;   // (r3, 6.5) settlement -> (region, cell) of its first ruler's tomb
    const auto ins = intents(w, bmd);
    try {
        for (std::size_t k = 0; k < ins.size(); ++k) {
            const Intent& in = ins[k];
            const I64 sid = H + 1 + static_cast<I64>(k);
            dd.keys[sid] = {in.kind, in.subject};
            if (in.kind == SITE_TOMB && w.figures.at(in.subject).role == 1 && ground.count(in.settlement) != 0U) {
                // 6.5: a later tomb of a burial ground: the first tomb's cell, no search, no draw, not a fallback
                const auto [R, c] = ground.at(in.settlement);
                dd.rows.push_back({sid, in.kind, R, c % w.N, c / w.N, in.settlement, in.civ, in.origin_year, in.origin_event});
                dd.level[sid] = std::nullopt;
                dd.anchor[sid] = {"ground", c};
                continue;
            }
            if (in.kind == SITE_RUIN) {
                const Settlement& s = w.settlements.at(in.subject);
                dd.rows.push_back({sid, in.kind, s.region, s.x, s.y, in.settlement, in.civ, in.origin_year, in.origin_event});
                dd.level[sid] = std::nullopt;
                dd.anchor[sid] = {"ruin", w.cell(s.x, s.y)};
                continue;
            }
            Search s;
            std::string word;
            if (in.kind == SITE_BATTLEFIELD) {
                std::tie(s, word) = battlefield_spec(w, t, in.origin_event);
            } else if (in.kind == SITE_BARROW) {
                s.kind = SITE_BARROW;
                s.key = in.origin_event;
                s.year = in.origin_year;
                s.R = w.events.at(in.origin_event).region;
                s.A = battlefield_cell.at(in.origin_event);
                s.rmin = 1;
                s.rmax = t.at("barrow_max_cells");
                s.f = "rise";
                word = "battlefield";
            } else if (in.kind == SITE_TOMB) {
                const Figure& f = w.figures.at(in.subject);
                s.kind = SITE_TOMB;
                s.key = in.subject;
                s.year = *f.died;
                s.f = "road";
                if (f.role == 1) {
                    const Settlement& st = w.settlements.at(f.death_settlement);
                    s.R = st.region;
                    s.A = w.cell(st.x, st.y);
                    s.rmin = t.at("tomb_min_cells");
                    s.rmax = t.at("tomb_max_cells");
                    word = "capital";
                } else {
                    const Site& st = w.sites.at(tower_of(w, in.subject));
                    s.R = st.region;
                    s.A = w.cell(st.x, st.y);
                    s.rmin = 1;
                    s.rmax = t.at("caster_tomb_max_cells");
                    word = "tower";
                }
            } else {
                s.kind = SITE_GRAVE;
                s.key = in.subject;
                s.year = in.origin_year;
                std::tie(s.R, s.A, word) = grave_spec(w, in.subject, in.origin_event);
                s.rmin = 1;
                s.rmax = t.at("grave_max_cells");
                s.f = "flat";
            }
            const Placed p = place(w, t, m, kp, s);
            m.taken[sz(p.cell)] = 1;
            if (in.kind == SITE_BATTLEFIELD) battlefield_cell[in.origin_event] = p.cell;
            if (in.kind == SITE_TOMB && w.figures.at(in.subject).role == 1) ground[in.settlement] = {s.R, p.cell};
            if (p.level >= 1) ++dd.fallbacks;
            dd.rows.push_back({sid, in.kind, s.R, p.cell % w.N, p.cell / w.N, in.settlement, in.civ, in.origin_year, in.origin_event});
            dd.level[sid] = p.level;
            dd.anchor[sid] = {word, s.A};
        }
    } catch (const Fatal& e) {
        Derived f;
        f.fatal = e.what();
        return f;
    }
    return finish(w, std::move(dd), bmd);
}

// --- 7: resting places and links ------------------------------------------------------------------------------------
inline std::map<I64, I64> resting(const World& w, const Derived& dd) {
    // L-S6 (integration, 7.1): the tomb keyed on f first, then the first tomb of f's death event (I-4 over R-4)
    std::map<I64, I64> tomb_by_event, tomb_by_fig, barrow_by_battle, grave_by_fig, out;
    for (const DRow& r : dd.rows) {
        const auto& [kind, subj] = dd.keys.at(r[0]);
        if (kind == SITE_TOMB) tomb_by_event.emplace(r[8], r[0]);
        if (kind == SITE_TOMB) tomb_by_fig.emplace(subj, r[0]);
        if (kind == SITE_BARROW) barrow_by_battle[r[8]] = r[0];
        if (kind == SITE_GRAVE) grave_by_fig[subj] = r[0];
    }
    for (const auto& [fid, f] : w.figures) {
        I64 s = 0;
        if (tomb_by_fig.count(fid) != 0U) s = tomb_by_fig.at(fid);
        if (s == 0 && f.death_event != 0 && tomb_by_event.count(f.death_event) != 0U) s = tomb_by_event.at(f.death_event);
        if (s == 0 && f.status == 4) {
            const I64 b = battle_of(w, f.death_event);
            if (b != 0 && barrow_by_battle.count(b) != 0U) s = barrow_by_battle.at(b);
        }
        if (s == 0 && grave_by_fig.count(fid) != 0U) s = grave_by_fig.at(fid);
        out[fid] = s;
    }
    return out;
}
inline std::vector<ERow> links_of(const World& w, const Derived& dd) {
    std::map<std::pair<I64, I64>, I64> rows;
    std::map<I64, I64> kind_of;
    for (const DRow& r : dd.rows) {
        kind_of[r[0]] = r[1];
        rows[{r[8], r[0]}] = LINK_ORIGIN;
    }
    for (const auto& [fid, s] : dd.rest) {
        if (s != 0 && (kind_of.at(s) == SITE_BARROW || kind_of.at(s) == SITE_GRAVE)) rows.emplace(std::make_pair(w.figures.at(fid).death_event, s), LINK_RESTING);
    }
    for (const auto& [eid, e] : w.events) {
        if (e.kind != 116) continue;
        const auto it = e.roles.find("figure");
        if (it == e.roles.end()) continue;
        for (const I64 f : it->second) {
            const auto ri = dd.rest.find(f);
            if (ri != dd.rest.end() && ri->second != 0) rows.emplace(std::make_pair(eid, ri->second), LINK_LAID);
        }
    }
    std::vector<ERow> out;
    for (const auto& [k, v] : rows) out.push_back({k.first, k.second, v});
    return out;
}

// --- 8: dungeons ----------------------------------------------------------------------------------------------------
struct AnySite {
    I64 kind = 0, settlement = 0, monster = 0;
};
inline std::map<I64, AnySite> all_sites(const World& w, const Derived& dd) {
    std::map<I64, AnySite> out;
    for (const auto& [id, s] : w.sites) out[id] = {s.kind, s.settlement, s.monster};
    for (const DRow& r : dd.rows) out[r[0]] = {r[1], r[5], 0};
    return out;
}
inline I64 dungeon_origin(const World& w, const AnySite& s) {
    if (s.kind == SITE_TOMB || s.kind == SITE_BARROW) return ORIGIN_TOMB;
    if (s.kind == 3) return ORIGIN_MINE;
    if (s.kind == 1) return s.settlement > 0 ? ORIGIN_FORTRESS : ORIGIN_LAIR;
    if (s.kind == SITE_RUIN) {
        bool lair_on = false;
        for (const auto& [id, o] : w.sites) lair_on = lair_on || (o.kind == 1 && o.settlement == s.settlement);
        return w.settlements.at(s.settlement).kind >= 3 && !lair_on ? ORIGIN_FORTRESS : 0;
    }
    if (s.kind == 7) return ORIGIN_SANCTUM;
    return 0;
}
inline I64 mine_event(const World& w, I64 sid) {
    I64 best = 0;
    for (const auto& [id, e] : w.events) {
        if ((e.kind == 94 || e.kind == 95) && e.role("site") == sid) best = id;
    }
    return best;
}
// r3, 8.2a: site -> F(s), the figures f with rest(f) = s, ascending id.
inline std::map<I64, std::vector<I64>> resting_in(const Derived& dd) {
    std::map<I64, std::vector<I64>> out;
    for (const auto& [fid, s] : dd.rest) {
        if (s != 0) out[s].push_back(fid);
    }
    return out;
}
// r3, 8.2a for a tomb or barrow: (rule letter, inhabitant) of the first rule that applies, else (0, 0).
inline std::pair<char, I64> restless(const World& w, const Derived& dd, I64 sid, const AnySite& s, const std::map<I64, std::vector<I64>>& FF) {
    static const std::vector<I64> none;
    const auto fi = FF.find(sid);
    const std::vector<I64>& F = fi == FF.end() ? none : fi->second;
    const auto& walk = walkers(w);
    for (const I64 f : F) {
        if (walk.count(f) != 0U) return {'a', f};
    }
    const std::set<I64> evil = evil_holders(w);
    for (const I64 f : F) {
        if (evil.count(f) != 0U) return {'b', f};
    }
    if (s.kind == SITE_BARROW) {
        const I64 b = dd.keys.at(sid).second;   // the barrow's battle
        if (butchers_battle(w, b)) {
            const auto fallen = fallen_in(w, b);
            return {'c', fallen.empty() ? 0 : fallen.front()};
        }
    }
    return {0, 0};
}
inline std::pair<I64, I64> inhabitant(const World& w, const Derived& dd, I64 sid, const AnySite& s, const std::map<I64, std::vector<I64>>& FF) {
    if (s.kind == SITE_TOMB || s.kind == SITE_BARROW) {   // r3, 8.2a
        const auto [rule, f] = restless(w, dd, sid, s, FF);
        return rule != 0 ? std::pair<I64, I64>{5, f} : std::pair<I64, I64>{0, 0};
    }
    if (s.kind == 1) {
        for (const auto& [mid, m] : w.monsters) {
            if (m.lair != sid || !is_alive(m)) continue;
            const I64 seal = seal_of(w, mid);
            if (seal != 0 && w.events.at(seal).names("lair", sid)) return {3, mid};
            return {is_horror(w, mid) ? 2 : 1, mid};
        }
        return {0, 0};
    }
    if (s.kind == 3) {
        const I64 e = mine_event(w, sid);
        if (e != 0) {
            const I64 m = w.events.at(e).role("monster");
            const auto mi = w.monsters.find(m);
            if (mi != w.monsters.end() && is_alive(mi->second) && last_deep(w, m) == e) return {w.events.at(e).kind == 95 ? 3 : 2, m};
        }
        return {0, 0};
    }
    if (s.kind == 7) {
        const auto e = w.events.find(w.sites.at(sid).origin_event);
        const I64 fac = e != w.events.end() ? e->second.role("faction") : 0;
        const auto fi = w.factions.find(fac);
        if (fac != 0 && fi != w.factions.end() && (fi->second == 1 || fi->second == 2)) return {4, fac};
        return {0, 0};
    }
    return {0, 0};
}
inline std::pair<I64, I64> goal(const World& w, const Derived& dd, I64 sid, const AnySite& s, I64 itype, I64 inh) {
    std::optional<I64> best;
    for (const Holding& h : w.holdings) {
        if (h.to) continue;
        bool hit = false;
        if ((h.state == 6 || h.state == 4) && h.site == sid) {
            hit = true;
        } else if (h.state == 4 && h.type == 4 && (s.kind == 1 || s.kind == SITE_RUIN) && s.settlement > 0 && h.holder == s.settlement) {
            hit = true;
        } else if (h.state == 3 && itype >= 1 && itype <= 3 && h.holder == inh) {
            hit = true;
        } else if (h.state == 5) {
            const auto ri = dd.rest.find(h.holder);
            hit = ri != dd.rest.end() && ri->second == sid;
        }
        if (hit && (!best || h.artifact < *best)) best = h.artifact;
    }
    if (best) return {1, *best};
    if (itype == 3) return {4, s.kind == 1 ? seal_of(w, inh) : mine_event(w, sid)};
    if (s.kind == SITE_TOMB) {
        const I64 fid = dd.keys.at(sid).second;
        if (w.figures.at(fid).role == 5) {
            I64 b = 0;
            for (const auto& [id, author] : w.books) {
                if (author == fid) b = id;
            }
            if (b != 0) return {3, b};
        }
    }
    if (s.kind == 1) {   // r3, 8.3 item 4 (L-S10): one hoard, one dungeon
        I64 m = 0;
        if (itype >= 1 && itype <= 3) {
            m = inh;
        } else if (itype == 0) {
            const auto mi = w.monsters.find(s.monster);
            if (mi != w.monsters.end() && mi->second.status == 4) m = s.monster;
        }
        if (m != 0 && w.monsters.at(m).lair == sid && w.monsters.at(m).hoard > 0) return {2, m};
    }
    return {0, 0};
}
inline I64 levels(const World& w, const Derived& dd, I64 sid, const AnySite& s, I64 origin, I64 itype, I64 gtype, I64 bmd) {
    I64 v = 0;   // 8.4 (r3, L-S11), capped at LEVELS_MAX
    if (s.kind == SITE_TOMB) {
        v = 1 + (gtype != 0 ? 1 : 0) + (itype != 0 ? 1 : 0);
    } else if (s.kind == SITE_BARROW) {
        v = 1 + (dead_of(w.events.at(dd.keys.at(sid).second)) >= 2 * bmd ? 1 : 0) + (itype != 0 ? 1 : 0);
    } else if (origin == ORIGIN_MINE) {
        v = 1 + mine_depth(w, sid);
    } else if (origin == ORIGIN_FORTRESS) {
        v = 1 + (w.settlements.at(s.settlement).kind >= 4 ? 1 : 0) + (itype != 0 ? 1 : 0);
    } else if (origin == ORIGIN_SANCTUM) {
        v = 1 + (itype != 0 ? 1 : 0);
    } else {
        v = 1 + 2 * (itype == 2 || itype == 3 ? 1 : 0);
    }
    return std::min(v, LEVELS_MAX);
}
// 8.1 to 8.4 for every site with an origin, the tombs and barrows with nothing inside included.
inline std::vector<GRow> contents(const World& w, const Derived& dd, I64 bmd) {
    std::vector<GRow> out;
    const auto FF = resting_in(dd);
    for (const auto& [sid, s] : all_sites(w, dd)) {
        const I64 o = dungeon_origin(w, s);
        if (o == 0) continue;
        const auto [it, inh] = inhabitant(w, dd, sid, s, FF);
        const auto [gt, g] = goal(w, dd, sid, s, it, inh);
        out.push_back({sid, o, it, inh, gt, g, levels(w, dd, sid, s, o, it, gt, bmd)});
    }
    return out;
}
// 8.1 (r3, L-S7): a tomb or barrow has a row only when its inhabitant type or goal type is not 0.
inline std::vector<GRow> dungeons_of(const World& w, const Derived& dd, I64 bmd) {
    std::vector<GRow> out;
    const auto sites = all_sites(w, dd);
    for (const GRow& r : contents(w, dd, bmd)) {
        const I64 k = sites.at(r[0]).kind;
        if ((k == SITE_TOMB || k == SITE_BARROW) && r[2] == 0 && r[4] == 0) continue;
        out.push_back(r);
    }
    return out;
}
inline Derived finish(const World& w, Derived dd, I64 bmd) {
    dd.layout.clear();
    for (const auto& [id, s] : w.sites) dd.layout.push_back({id, layout_seed(w.seed, id)});
    for (const DRow& r : dd.rows) dd.layout.push_back({r[0], layout_seed(w.seed, r[0])});
    dd.rest = resting(w, dd);
    dd.links = links_of(w, dd);
    dd.dungeons = dungeons_of(w, dd, bmd);
    return dd;
}
inline Stored stored_of(const Derived& dd) { return {dd.rows, dd.layout, dd.dungeons, dd.links}; }

// --- 14: the reader checks -------------------------------------------------------------------------------------------
inline std::string site_tables_problem(const World& w, const Stored& st, const Tuning& t) {
    const auto& ds = st.derived;
    if (!w.has_stage("sites")) {
        if (!st.derived.empty()) return "derived_site: rows in a world without sites";
        if (!st.layout.empty()) return "site_layout: rows in a world without sites";
        if (!st.dungeon.empty()) return "dungeon: rows in a world without sites";
        if (!st.links.empty()) return "event_site: rows in a world without sites";
        return "";
    }
    const auto mb = w.meta.find(META_BARROW);
    const I64 bmd = mb != w.meta.end() ? std::stoll(mb->second) : t.at("barrow_min_dead");
    const I64 H = w.sites.empty() ? 0 : w.sites.rbegin()->first;
    for (std::size_t k = 0; k < ds.size(); ++k) {   // S1
        if (ds[k][0] != H + 1 + static_cast<I64>(k) || ds[k][1] < 11 || ds[k][1] > 15) return "derived_site: s" + d(ds[k][0]) + " is out of place";
    }
    {   // S2 (R-9: the smaller of the two differing ids)
        std::vector<I64> want, got;
        for (const auto& [id, s] : w.sites) want.push_back(id);
        for (const DRow& r : ds) want.push_back(r[0]);
        for (const LRow& r : st.layout) got.push_back(r[0]);
        for (std::size_t k = 0; k < std::max(want.size(), got.size()); ++k) {
            const std::optional<I64> a = k < got.size() ? std::optional<I64>(got[k]) : std::nullopt;
            const std::optional<I64> b = k < want.size() ? std::optional<I64>(want[k]) : std::nullopt;
            if (a != b) return "site_layout: rows disagree at s" + d(!a ? *b : !b ? *a : std::min(*a, *b));
        }
    }
    for (const LRow& r : st.layout) {   // S3
        if (r[1] != layout_seed(w.seed, r[0])) return "site_layout: s" + d(r[0]) + " has a bad layout seed";
    }
    for (const DRow& r : ds) {   // S4
        bool ok = r[3] >= 0 && r[4] >= 0 && r[3] < w.N && r[4] < w.N;
        if (ok && r[1] == SITE_RUIN) {
            const auto s = w.settlements.find(r[5]);
            ok = s != w.settlements.end() && s->second.x == r[3] && s->second.y == r[4] && s->second.region == r[2];
        } else if (ok) {
            const I64 c = r[4] * w.N + r[3];
            ok = w.region[sz(c)] == r[2] && w.water[sz(c)] == 0;
        }
        if (!ok) return "derived_site: s" + d(r[0]) + " has a bad place";
    }
    const auto bf = buried_events(w);
    const auto go = grave_origins(w);
    std::map<I64, std::vector<I64>> go_by_event;
    for (const auto& [f, oe] : go) go_by_event[oe].push_back(f);
    std::map<I64, std::array<I64, 4>> keys;   // id -> (origin, kind, key, subject)
    for (const DRow& r : ds) {   // S5
        const I64 sid = r[0], kind = r[1], sett = r[5], civ = r[6], oy = r[7], oe = r[8];
        const auto ei = w.events.find(oe);
        const Event* e = ei == w.events.end() ? nullptr : &ei->second;
        bool fit = false;
        if (kind == SITE_BATTLEFIELD || kind == SITE_BARROW) {
            fit = e != nullptr && is_battle(e->kind) && oy == e->year && sett == 0 && civ == e->role("winner");
            keys[sid] = {oe, kind, 0, oe};
        } else if (kind == SITE_TOMB) {
            // L-S6 (I-3): the tombs of one death event pair with its figures by ascending id
            std::set<I64> used;
            for (const auto& [k2, v2] : keys) {
                if (v2[0] == oe && v2[1] == SITE_TOMB) used.insert(v2[2]);
            }
            for (const auto& [fid, f] : w.figures) {
                if (f.death_event != oe || used.count(fid) != 0U) continue;
                const std::string how = died_at_home(w, fid);
                if (how.empty()) continue;
                const I64 s = how == "ruler" ? f.death_settlement : w.sites.at(tower_of(w, fid)).settlement;
                fit = f.died && oy == *f.died && sett == s && civ == f.civ;
                keys[sid] = {oe, kind, fid, fid};
                break;
            }
        } else if (kind == SITE_GRAVE) {
            if (e != nullptr && e->kind == 116 && e->role("figure") != 0) {
                const I64 f = e->role("figure");
                fit = bf.at(f).front() == oe && oy == e->year && sett == 0 && civ == e->role("civilization");
                keys[sid] = {oe, kind, f, f};
            } else if (e != nullptr && go_by_event.count(oe) != 0U) {   // L-S2: a holding's event; its first unused figure
                std::set<I64> used;
                for (const auto& [k, v] : keys) {
                    if (v[0] == oe && v[1] == SITE_GRAVE) used.insert(v[2]);
                }
                for (const I64 f : go_by_event.at(oe)) {
                    if (used.count(f) != 0U || bf.count(f) != 0U) continue;
                    fit = oy == e->year && sett == 0 && civ == e->role("civilization");
                    keys[sid] = {oe, kind, f, f};
                    break;
                }
            }
        } else if (kind == SITE_RUIN) {
            const auto s = w.settlements.find(sett);
            fit = s != w.settlements.end() && s->second.ruined && oe == s->second.ruin_event && oy == *s->second.ruined && civ == s->second.owner;
            keys[sid] = {oe, kind, sett, sett};
        }
        if (!fit) return "derived_site: s" + d(sid) + " does not fit e" + d(oe);
    }
    {   // S6 (R-10)
        std::map<std::pair<I64, I64>, I64> count;
        for (const DRow& r : ds) ++count[{r[1], keys.at(r[0])[3]}];
        const auto cnt = [&](I64 kind, I64 subj) {
            const auto it = count.find({kind, subj});
            return it == count.end() ? I64{0} : it->second;
        };
        const std::set<I64> bb = barrow_battles(w, bmd);
        for (const I64 b : battles(w)) {
            if (cnt(SITE_BATTLEFIELD, b) != 1) return "derived_site: battle e" + d(b) + " has " + d(cnt(SITE_BATTLEFIELD, b)) + " sites of kind 11";
            const I64 want = bb.count(b) != 0U ? 1 : 0;
            if (cnt(SITE_BARROW, b) != want) return "derived_site: battle e" + d(b) + " has " + d(cnt(SITE_BARROW, b)) + " sites of kind 12";
        }
        std::set<I64> figs;
        for (const auto& [f, x] : w.figures) figs.insert(f);
        for (const auto& [f, x] : go) figs.insert(f);
        for (const I64 f : figs) {
            const bool home = w.figures.count(f) != 0U && !died_at_home(w, f).empty();
            if (cnt(SITE_TOMB, f) != (home ? 1 : 0)) return "derived_site: figure f" + d(f) + " has " + d(cnt(SITE_TOMB, f)) + " sites of kind 13";
            I64 want_g = 0;
            if (go.count(f) != 0U && !home) {
                const auto fi = w.figures.find(f);
                want_g = fi != w.figures.end() && fi->second.status == 4 && bb.count(battle_of(w, fi->second.death_event)) != 0U ? 0 : 1;
            }
            if (cnt(SITE_GRAVE, f) != want_g) return "derived_site: figure f" + d(f) + " has " + d(cnt(SITE_GRAVE, f)) + " sites of kind 14";
        }
        for (const auto& [sid, s] : w.settlements) {
            if (cnt(SITE_RUIN, sid) != (s.ruined ? 1 : 0)) return "derived_site: settlement t" + d(sid) + " has " + d(cnt(SITE_RUIN, sid)) + " sites of kind 15";
        }
    }
    {   // S7
        std::optional<std::array<I64, 3>> prev;
        for (const DRow& r : ds) {
            const auto& k4 = keys.at(r[0]);
            const std::array<I64, 3> k{k4[0], k4[1], k4[2]};
            if (prev && !(*prev < k)) return "derived_site: rows out of order at s" + d(r[0]);
            prev = k;
        }
    }
    {   // S8 (r3, 6.5): every ruler's tomb has the cell and region of its settlement's ruler tomb of smallest id
        std::map<I64, const DRow*> first;
        for (const DRow& r : ds) {
            if (r[1] != SITE_TOMB || w.figures.at(keys.at(r[0])[3]).role != 1) continue;
            const DRow* f0 = first.emplace(r[5], &r).first->second;
            if ((*f0)[2] != r[2] || (*f0)[3] != r[3] || (*f0)[4] != r[4]) return "derived_site: s" + d(r[0]) + " is off its burial ground";
        }
    }
    Derived dd;
    dd.rows = ds;
    for (const auto& [sid, k] : keys) dd.keys[sid] = {k[1], k[3]};
    dd.rest = resting(w, dd);
    const auto want_links = links_of(w, dd);
    const auto want_dg = dungeons_of(w, dd, bmd);
    std::map<I64, GRow> wd;
    for (const GRow& r : want_dg) wd[r[0]] = r;
    const auto& dg = st.dungeon;
    for (std::size_t k = 0; k < std::max(dg.size(), want_dg.size()); ++k) {   // D1
        const GRow* a = k < dg.size() ? &dg[k] : nullptr;
        const GRow* b = k < want_dg.size() ? &want_dg[k] : nullptr;
        if (a == nullptr || b == nullptr || (*a)[0] != (*b)[0] || (*a)[1] != (*b)[1]) {
            return "dungeon: s" + d(a == nullptr ? (*b)[0] : b == nullptr ? (*a)[0] : std::min((*a)[0], (*b)[0])) + " does not fit its site";
        }
    }
    const auto kind_of = all_sites(w, dd);
    for (const GRow& r : dg) {   // D1a (r3)
        if (r[2] != 5) continue;
        const I64 k = kind_of.at(r[0]).kind;
        const auto fi = w.figures.find(r[3]);
        const bool ok = (k == SITE_BARROW || k == SITE_TOMB) &&
                        ((r[3] == 0 && k == SITE_BARROW) || (r[3] != 0 && fi != w.figures.end() && fi->second.died.has_value()));
        if (!ok) return "dungeon: s" + d(r[0]) + " has a bad restless dead";
    }
    for (const GRow& r : dg) {   // D1b (r3, L-S10)
        if (r[4] != 2) continue;
        const auto mi = w.monsters.find(r[5]);
        if (kind_of.at(r[0]).kind != 1 || mi == w.monsters.end() || mi->second.lair != r[0]) {
            return "dungeon: s" + d(r[0]) + " holds the hoard of m" + d(r[5]) + " away from its lair";
        }
    }
    for (const GRow& r : dg) {
        if (r[2] != wd.at(r[0])[2] || r[3] != wd.at(r[0])[3]) return "dungeon: s" + d(r[0]) + " has a bad inhabitant";
    }
    for (const GRow& r : dg) {
        if (r[4] != wd.at(r[0])[4] || r[5] != wd.at(r[0])[5]) return "dungeon: s" + d(r[0]) + " has a bad goal";
    }
    for (const GRow& r : dg) {
        if (r[6] != wd.at(r[0])[6]) return "dungeon: s" + d(r[0]) + " has bad levels";
    }
    const auto& es = st.links;   // E1
    for (std::size_t k = 0; k < std::max(es.size(), want_links.size()); ++k) {
        const ERow* a = k < es.size() ? &es[k] : nullptr;
        const ERow* b = k < want_links.size() ? &want_links[k] : nullptr;
        if (a == nullptr || b == nullptr || *a != *b) {
            std::pair<I64, I64> x;
            if (a == nullptr) {
                x = {(*b)[0], (*b)[1]};
            } else if (b == nullptr) {
                x = {(*a)[0], (*a)[1]};
            } else {
                x = std::min(std::make_pair((*a)[0], (*a)[1]), std::make_pair((*b)[0], (*b)[1]));
            }
            return "event_site: rows disagree at e" + d(x.first) + " s" + d(x.second);
        }
    }
    return "";
}

// --- 15: [derived_sites] ---------------------------------------------------------------------------------------------
inline std::vector<std::string> derived_lines(const World& w, const Derived& dd, I64 fallbacks) {
    I64 bf = 0, at_pass = 0, beside_n = 0, barrows = 0, tombs = 0, rulers = 0, graves = 0, ruins = 0;
    for (const DRow& r : dd.rows) {
        if (r[1] == SITE_BATTLEFIELD) {
            ++bf;
            at_pass += pass_of(w.events.at(r[8])) > 0 ? 1 : 0;
            beside_n += beside(w, w.cell(r[3], r[4]), w.events.at(r[8]).year) ? 1 : 0;
        }
        barrows += r[1] == SITE_BARROW ? 1 : 0;
        if (r[1] == SITE_TOMB) {
            ++tombs;
            rulers += w.figures.at(dd.keys.at(r[0]).second).role == 1 ? 1 : 0;
        }
        graves += r[1] == SITE_GRAVE ? 1 : 0;
        ruins += r[1] == SITE_RUIN ? 1 : 0;
    }
    std::set<I64> arts5, rest_arts;
    for (const Holding& h : w.holdings) {
        if (h.to || h.state != 5) continue;
        arts5.insert(h.artifact);
        const auto ri = dd.rest.find(h.holder);
        if (ri != dd.rest.end() && ri->second != 0) rest_arts.insert(h.artifact);
    }
    const auto counts = [&](std::size_t col, I64 lo, I64 hi) {
        std::string s;
        for (I64 k = lo; k <= hi; ++k) {
            I64 n = 0;
            for (const GRow& r : dd.dungeons) n += r[col] == k ? 1 : 0;
            s += (k == lo ? "" : "/") + d(n);
        }
        return s;
    };
    std::vector<I64> lv;
    I64 with_content = 0;
    for (const GRow& r : dd.dungeons) {
        lv.push_back(r[6]);
        with_content += r[2] != 0 || r[4] != 0 ? 1 : 0;
    }
    std::map<I64, I64> grounds;   // r3, 15: settlement -> ruler tombs
    for (const DRow& r : dd.rows) {
        if (r[1] == SITE_TOMB && w.figures.at(dd.keys.at(r[0]).second).role == 1) ++grounds[r[5]];
    }
    I64 largest = 0;
    for (const auto& [sett, n] : grounds) largest = std::max(largest, n);
    return {"[derived_sites]",
            "battles = " + d(static_cast<I64>(battles(w).size())),
            "battlefields = " + d(bf),
            "battlefields_at_pass = " + d(at_pass),
            "battlefields_beside_road_permille = " + d(bf != 0 ? beside_n * 1000 / bf : 0),
            "barrows = " + d(barrows),
            "tombs = " + d(tombs) + "/" + d(rulers) + "/" + d(tombs - rulers),
            "burial_grounds = " + d(static_cast<I64>(grounds.size())) + "/" + d(largest),
            "graves = " + d(graves),
            "ruins = " + d(ruins),
            "placement_fallbacks = " + d(fallbacks),
            "resting_artifacts = " + d(static_cast<I64>(rest_arts.size())) + "/" + d(static_cast<I64>(arts5.size())),
            "dungeons = " + d(static_cast<I64>(dd.dungeons.size())),
            "dungeons_with_content = " + d(with_content),
            "dungeons_by_origin = " + counts(1, 1, 5),
            "dungeon_inhabitants = " + counts(2, 0, 5),
            "dungeon_goals = " + counts(4, 0, 4),
            "dungeon_levels_p50 = " + d(pq(lv, 50)),
            "event_site_rows = " + d(static_cast<I64>(dd.links.size()))};
}

// --- 16: glyphs and pixels -------------------------------------------------------------------------------------------
struct Glyph {
    I64 radius = 3;
    std::vector<int> cells;   // row-major, 0 nothing, 1 halo, 2 fill, 3 ink
};
// 16.1 (r3, L-S12): the body (class 2) of each derived glyph, then the outline: every class-0 cell with a 4-neighbour
// of class 2 becomes 3 (ink). No halo.
inline bool glyph_body(int gid, I64 dx, I64 dy) {
    const I64 ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    if (gid == 28) return (ax == ay && ax <= 1) || (dx == 0 && dy == 2);   // L-S13
    if (gid == 29) return ((dy == 0 || dy == 1) && ax <= 2) || (dy == -1 && ax <= 1);
    if (gid == 30) return (ax <= 1 && dy >= -1 && dy <= 2) || (dx == 0 && dy == -2);
    if (gid == 31) return dx == 0 && ay <= 1;
    FAIL("glyph " << gid);
    return false;
}
inline Glyph glyph(int gid) {
    Glyph g;
    g.radius = gid == 31 ? 2 : 3;
    const I64 r = g.radius, n = 2 * r + 1;
    std::vector<int> c(sz(n * n), 0);
    for (I64 j = 0; j < n; ++j) {
        for (I64 i = 0; i < n; ++i) c[sz(j * n + i)] = glyph_body(gid, i - r, j - r) ? 2 : 0;
    }
    g.cells = c;
    static const std::array<std::pair<I64, I64>, 4> nb{{{-1, 0}, {1, 0}, {0, -1}, {0, 1}}};
    for (I64 j = 0; j < n; ++j) {
        for (I64 i = 0; i < n; ++i) {
            if (c[sz(j * n + i)] != 0) continue;
            for (const auto& [a, b] : nb) {
                if (i + a >= 0 && i + a < n && j + b >= 0 && j + b < n && c[sz((j + b) * n + i + a)] == 2) g.cells[sz(j * n + i)] = 3;
            }
        }
    }
    return g;
}
inline std::vector<std::string> glyph_rows(int gid) {
    const Glyph g = glyph(gid);
    const I64 n = 2 * g.radius + 1;
    std::vector<std::string> out;
    for (I64 j = 0; j < n; ++j) {
        std::string s;
        for (I64 i = 0; i < n; ++i) s += ".hFK"[g.cells[sz(j * n + i)]];
        out.push_back(s);
    }
    return out;
}
struct CanvasRow {
    I64 id = 0, kind = 0, x = 0, y = 0, origin_year = 0;
};
inline const std::vector<CanvasRow>& canvas_rows() {   // the reference's CANVAS_ROWS on a 24 x 8 canvas
    static const std::vector<CanvasRow> v = {{1, 11, 3, 3, 100}, {2, 12, 6, 4, 100}, {3, 13, 11, 3, 250}, {4, 14, 15, 4, 300}, {5, 11, 19, 3, 900},
                                             {6, 15, 23, 3, 50}, {7, 13, 0, 7, 10},  {8, 14, 23, 7, 20},  {9, 12, 12, 4, 260},
                                             {10, 13, 11, 3, 120}};   // (r3) s10 a later tomb on s3's cell
    return v;
}
inline const std::vector<I64>& canvas_years() {   // (r3) 200: s10 alone on the burial ground
    static const std::vector<I64> v = {0, 100, 200, 260, 1000};
    return v;
}
inline constexpr std::uint32_t CANVAS_W = 24, CANVAS_H = 8;
inline void draw_site_markers(std::vector<U8>& rgb, std::uint32_t width, std::uint32_t height, std::uint32_t k, std::vector<CanvasRow> rows,
                              I64 year, bool battlefields, bool tombs) {
    REQUIRE(rgb.size() == std::size_t{3} * width * k * height * k);
    std::sort(rows.begin(), rows.end(), [](const CanvasRow& a, const CanvasRow& b) { return a.id < b.id; });
    const std::size_t W = std::size_t{width} * k;
    std::set<std::pair<I64, I64>> tomb_cells;   // (r3, L-S9) one tomb glyph per cell: the smallest id
    for (const CanvasRow& r : rows) {
        if (r.kind < 11 || r.kind > 14 || r.origin_year > year) continue;
        if (r.kind == SITE_TOMB && !tomb_cells.insert({r.x, r.y}).second) continue;
        if (r.kind == 11 && !battlefields) continue;
        if (r.kind != 11 && !tombs) continue;
        const int gid = static_cast<int>(r.kind) + 17;
        const Glyph g = glyph(gid);
        const I64 n = 2 * g.radius + 1;
        for (I64 j = 0; j < n; ++j) {
            for (I64 i = 0; i < n; ++i) {
                const int c = g.cells[sz(j * n + i)];
                if (c == 0) continue;
                const I64 cx = r.x + i - g.radius, cy = r.y + j - g.radius;
                if (cx < 0 || cy < 0 || cx >= width || cy >= height) continue;
                std::array<U8, 3> col{240, 240, 240};
                if (c == 3) col = {0, 0, 0};
                if (c == 2) {   // 16.2 (r3): battlefield, barrow, and MARKER_TOMB for tombs and graves
                    col = gid == 28 ? std::array<U8, 3>{170, 30, 30} : gid == 29 ? std::array<U8, 3>{112, 132, 82} : std::array<U8, 3>{165, 165, 175};
                }
                for (std::size_t py = sz(cy) * k; py < sz(cy + 1) * k; ++py) {
                    for (std::size_t px = sz(cx) * k; px < sz(cx + 1) * k; ++px) {
                        for (std::size_t q = 0; q < 3; ++q) rgb[(py * W + px) * 3 + q] = col[q];
                    }
                }
            }
        }
    }
}
inline std::string canvas_hash(I64 year, std::uint32_t k = 1, bool battlefields = true, bool tombs = true) {
    std::vector<U8> rgb(std::size_t{3} * CANVAS_W * k * CANVAS_H * k, 0);
    draw_site_markers(rgb, CANVAS_W, CANVAS_H, k, canvas_rows(), year, battlefields, tombs);
    return worldgen::sha256_hex(std::span<const U8>(rgb));
}

// --- table hashes (the `hash --detail` convention) -----------------------------------------------------------------
template <std::size_t C>
inline std::string table_hash(const std::vector<std::array<I64, C>>& rows) {
    worldgen::Sha256 h;
    const auto le = [&](std::uint64_t v, U8 prefix, bool with_prefix) {
        std::array<U8, 9> b{};
        std::size_t n = 0;
        if (with_prefix) b[n++] = prefix;
        for (int i = 0; i < 8; ++i) b[n++] = static_cast<U8>((v >> (8 * i)) & 0xFFU);
        h.update(std::span<const U8>(b.data(), n));
    };
    le(C, 0, false);
    for (const auto& r : rows) {
        for (const I64 v : r) le(static_cast<std::uint64_t>(v), 1, true);
    }
    return worldgen::to_hex(h.final());
}

// --- the hand-made grids ---------------------------------------------------------------------------------------------
struct Probe {
    std::map<std::string, std::string> kv;
};
struct Grid {
    std::string name;
    World w;
    Tuning t;
    std::vector<Probe> probes;
};
inline std::vector<std::string> words_of(const std::string& s) { return p603_f::split(s, ' '); }
inline std::map<std::string, std::string> kv_of(const std::vector<std::string>& tok, std::size_t from) {
    std::map<std::string, std::string> out;
    for (std::size_t i = from; i < tok.size(); ++i) {
        const auto eq = tok[i].find('=');
        REQUIRE_MESSAGE(eq != std::string::npos, "token without '=': " << tok[i]);
        out[tok[i].substr(0, eq)] = tok[i].substr(eq + 1);
    }
    return out;
}
inline I64 get(const std::map<std::string, std::string>& kv, const std::string& k, I64 def = 0) {
    const auto it = kv.find(k);
    return it == kv.end() ? def : std::stoll(it->second);
}
inline std::optional<I64> opt(const std::map<std::string, std::string>& kv, const std::string& k) {
    const auto it = kv.find(k);
    if (it == kv.end() || it->second == "-") return std::nullopt;
    return std::stoll(it->second);
}
inline std::vector<I64> xy_list(const std::string& v, I64 N) {
    std::vector<I64> out;
    if (v.empty() || v == "-") return out;
    for (const std::string& p : p603_f::split(v, ';')) {
        const auto c = p603_f::split(p, ',');
        out.push_back(std::stoll(c.at(1)) * N + std::stoll(c.at(0)));
    }
    return out;
}
inline std::string trim(const std::string& s) {
    const auto a = s.find_first_not_of(" \t\r");
    if (a == std::string::npos) return "";
    return s.substr(a, s.find_last_not_of(" \t\r") - a + 1);
}
inline std::vector<Grid> parse_grids() {
    const std::string path = std::string(UNMAPPED_TEST_SOURCE_ROOT) + "/worldgen/tests/data/sites/grids.txt";
    std::ifstream in(path, std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing " << path);
    std::vector<std::string> lines;
    for (std::string l; std::getline(in, l);) lines.push_back(l);
    std::vector<Grid> out;
    std::string block;
    std::vector<std::string> rows;
    const auto close_block = [&]() {
        World& w = out.back().w;
        REQUIRE(static_cast<I64>(rows.size()) == w.N);
        std::vector<I64> v;
        for (const std::string& r : rows) {
            REQUIRE(static_cast<I64>(r.size()) == w.N);
            for (const char ch : r) {
                if (block == "regions") v.push_back(ch >= 'a' ? ch - 'a' + 10 : ch - '0');
                if (block == "water") v.push_back(ch == '.' ? 0 : ch == 'r' ? 1 : ch == 'o' ? 2 : 3);
                if (block == "walk") v.push_back(ch == '#' ? 1 : 0);
                if (block == "elev") v.push_back(10 * (ch - '0'));
            }
        }
        (block == "regions" ? w.region : block == "water" ? w.water : block == "walk" ? w.walk : w.elev) = v;
        block.clear();
        rows.clear();
    };
    const auto finish_grid = [&]() {
        if (out.empty()) return;
        World& w = out.back().w;
        if (w.walk.empty()) w.walk.assign(sz(w.N * w.N), 1);
        if (w.elev.empty()) w.elev.assign(sz(w.N * w.N), 0);
        for (I64 c = 0; c < w.N * w.N; ++c) {
            const I64 r = w.region[sz(c)];
            if (r == 0) continue;
            const I64 x = c % w.N, y = c / w.N;
            const auto it = w.bounds.find(r);
            if (it == w.bounds.end()) {
                w.bounds[r] = {x, y, x, y};
            } else {
                it->second = {std::min(it->second[0], x), std::min(it->second[1], y), std::max(it->second[2], x), std::max(it->second[3], y)};
            }
            if (w.rseed.count(r) == 0U) w.rseed[r] = {x, y};
        }
        std::sort(w.holdings.begin(), w.holdings.end(), [](const Holding& a, const Holding& b) { return std::tie(a.artifact, a.seq) < std::tie(b.artifact, b.seq); });
        std::sort(w.ruled.begin(), w.ruled.end(), [](const Ruled& a, const Ruled& b) { return std::tie(a.civ, a.since_event, a.figure) < std::tie(b.civ, b.since_event, b.figure); });
    };
    for (const std::string& raw : lines) {
        if (!block.empty()) {
            rows.push_back(trim(raw));
            if (static_cast<I64>(rows.size()) == out.back().w.N) close_block();
            continue;
        }
        const std::string s = trim(raw.substr(0, raw.find('#')));
        if (s.empty()) continue;
        const auto tok = words_of(s);
        const std::string& head = tok[0];
        if (head == "grid") {
            finish_grid();
            Grid g;
            g.name = tok.at(1);
            g.w.stages = {"history", "routes", "sites"};
            g.t = shipped_tuning();
            out.push_back(std::move(g));
            continue;
        }
        Grid& g = out.back();
        World& w = g.w;
        if (head == "size") {
            w.N = std::stoll(tok.at(1));
        } else if (head == "seed") {
            w.seed = std::stoull(tok.at(1));
        } else if (head == "end") {
            w.E = std::stoll(tok.at(1));
        } else if (head == "regions" || head == "water" || head == "walk" || head == "elev") {
            block = head;
        } else {
            const auto kv = kv_of(tok, 1);
            if (head == "tuning") {
                for (const auto& [k, v] : kv) {
                    REQUIRE_MESSAGE(g.t.count(k) == 1U, "unknown tuning field " << k);
                    g.t[k] = std::stoll(v);
                }
            } else if (head == "region") {
                const auto c = p603_f::split(kv.at("seed"), ',');
                w.rseed[get(kv, "id")] = {std::stoll(c.at(0)), std::stoll(c.at(1))};
            } else if (head == "settlement") {
                const I64 x = get(kv, "x"), y = get(kv, "y");
                w.settlements[get(kv, "id")] = Settlement{x, y, w.region[sz(y * w.N + x)], get(kv, "founded"), opt(kv, "ruined"), get(kv, "ruin_event"),
                                                          get(kv, "owner"), get(kv, "kind", 3)};
            } else if (head == "site") {
                const I64 x = get(kv, "x"), y = get(kv, "y");
                w.sites[get(kv, "id")] = Site{get(kv, "kind"), w.region[sz(y * w.N + x)], x, y, get(kv, "settlement"), get(kv, "civ"), get(kv, "monster"),
                                              get(kv, "origin_year"), get(kv, "origin_event")};
            } else if (head == "pass") {
                const auto c = p603_f::split(kv.at("col"), ',');
                w.passes[get(kv, "id")] = Pass{std::stoll(c.at(0)), std::stoll(c.at(1)), xy_list(kv.count("path") != 0U ? kv.at("path") : "", w.N)};
            } else if (head == "road") {
                w.roads.push_back(Road{get(kv, "id"), get(kv, "kind", 1), get(kv, "built"), opt(kv, "ended"), get(kv, "event"), get(kv, "trace", 1),
                                       xy_list(kv.count("cells") != 0U ? kv.at("cells") : "", w.N)});
            } else if (head == "event") {
                Event e{get(kv, "id"), get(kv, "year"), get(kv, "kind"), get(kv, "region"), {}, {}, {}};
                for (const auto& [k, v] : kv) {
                    if (k.rfind("r.", 0) == 0) {
                        for (const std::string& x : p603_f::split(v, ',')) e.roles[k.substr(2)].push_back(std::stoll(x));
                    } else if (k.rfind("v.", 0) == 0) {
                        e.values[k.substr(2)] = std::stoll(v);
                    } else if (k == "causes") {
                        for (const std::string& x : p603_f::split(v, ',')) e.causes.push_back(std::stoll(x));
                        std::sort(e.causes.begin(), e.causes.end());
                    }
                }
                w.events[e.id] = e;
            } else if (head == "figure") {
                w.figures[get(kv, "id")] = Figure{get(kv, "role"), get(kv, "status"), get(kv, "civ"), opt(kv, "died"), get(kv, "death_event"),
                                                  get(kv, "death_region"), get(kv, "death_settlement")};
            } else if (head == "monster") {
                w.monsters[get(kv, "id")] = Monster{get(kv, "kind", 1), get(kv, "lair"), get(kv, "status"), get(kv, "hoard")};
            } else if (head == "monsterkind") {
                w.wake[get(kv, "id")] = get(kv, "wake");
            } else if (head == "holding") {
                w.holdings.push_back(Holding{get(kv, "artifact"), get(kv, "seq", 1), opt(kv, "to"), get(kv, "state"), get(kv, "type"), get(kv, "holder"),
                                             get(kv, "region"), get(kv, "settlement"), get(kv, "site"), get(kv, "x"), get(kv, "y"), get(kv, "event")});
            } else if (head == "book") {
                w.books[get(kv, "id")] = get(kv, "author");
            } else if (head == "faction") {
                w.factions[get(kv, "id")] = get(kv, "status");
            } else if (head == "artifact") {   // r3
                w.artifact_god[get(kv, "id")] = get(kv, "god");
            } else if (head == "god") {   // r3
                w.god_camp[get(kv, "id")] = get(kv, "camp");
            } else if (head == "ruled") {   // r3: a `relation` row of kind `ruled`
                w.ruled.push_back(Ruled{get(kv, "figure"), get(kv, "civ"), get(kv, "since"), opt(kv, "until"), get(kv, "since_event"), get(kv, "until_event")});
            } else if (head == "probe") {
                g.probes.push_back(Probe{kv});
            } else {
                FAIL("unknown grid line: " << raw);
            }
        }
    }
    finish_grid();
    return out;
}
// A probe's tuning and search (the grid's tuning with the probe's tuning fields replaced).
inline std::pair<Tuning, Search> probe_search(const Grid& g, const Probe& p) {
    Tuning t = g.t;
    for (const auto& [k, v] : p.kv) {
        if (t.count(k) != 0U) t[k] = std::stoll(v);
    }
    Search s;
    const auto a = p603_f::split(p.kv.at("a"), ',');
    s.A = std::stoll(a.at(1)) * g.w.N + std::stoll(a.at(0));
    s.kind = get(p.kv, "kind");
    s.key = get(p.kv, "key");
    s.R = get(p.kv, "region");
    s.rmin = get(p.kv, "rmin");
    s.rmax = get(p.kv, "rmax");
    s.walk = get(p.kv, "walk", 1) == 1;
    s.extra = p.kv.count("extra") != 0U ? p.kv.at("extra") : "none";
    s.f = p.kv.count("f") != 0U ? p.kv.at("f") : "flat";
    s.year = get(p.kv, "year");
    return {t, s};
}
inline std::vector<std::string> probe_lines(const Grid& g, const Probe& p) {
    const auto [t, s] = probe_search(g, p);
    const Masks m(g.w, t);
    const std::string tag = "grid " + g.name + " probe " + p.kv.at("name");
    std::vector<std::string> out;
    for (const Cand& c : candidates(g.w, t, m, s, s.rmin, s.rmax, s.walk, s.extra)) {
        out.push_back(tag + " cand " + d(c.cell % g.w.N) + " " + d(c.cell / g.w.N) + " " + d(c.D) + " " + d(c.w));
    }
    try {
        const Placed pl = place(g.w, t, m, place_key(g.w.seed), s);
        out.push_back(tag + " pick " + d(pl.cell % g.w.N) + " " + d(pl.cell / g.w.N) + " level " + d(pl.level));
    } catch (const Fatal& e) {
        out.push_back(tag + " fatal " + e.what());
    }
    return out;
}
inline std::string join(const std::vector<I64>& v) {
    std::string s;
    for (std::size_t i = 0; i < v.size(); ++i) s += (i == 0 ? "" : " ") + d(v[i]);
    return s;
}
// (r3) the tombs and barrows with nothing inside, the burial ground of each later ruler's tomb and the rule of each
// restless dead: `empty <site>`, `ground <site> <first tomb>`, `restless <site> <rule> <figure>` (the reference's
// `content_lines`).
inline std::vector<std::string> content_lines(const World& w, const Derived& dd) {
    std::vector<std::string> out;
    std::map<I64, const GRow*> rows;
    for (const GRow& r : dd.dungeons) rows[r[0]] = &r;
    const auto sites = all_sites(w, dd);
    const auto FF = resting_in(dd);
    std::map<I64, I64> first;
    for (const DRow& r : dd.rows) {
        if (r[1] == SITE_TOMB && w.figures.at(dd.keys.at(r[0]).second).role == 1) {
            const I64 f0 = first.emplace(r[5], r[0]).first->second;
            if (f0 != r[0]) out.push_back("ground " + d(r[0]) + " " + d(f0));
        }
        if ((r[1] == SITE_TOMB || r[1] == SITE_BARROW) && rows.count(r[0]) == 0U) out.push_back("empty " + d(r[0]));
        if (rows.count(r[0]) != 0U && (*rows.at(r[0]))[2] == 5) {
            const auto [rule, f] = restless(w, dd, r[0], sites.at(r[0]), FF);
            out.push_back("restless " + d(r[0]) + " " + std::string(1, rule) + " " + d(f));
        }
    }
    return out;
}
// The lines of a derived result (the golden's `grid <name> site|fallbacks|rest|dungeon|empty|ground|restless|link|
// layout|report` lines).
inline std::vector<std::string> result_lines(const std::string& name, const World& w, const Derived& dd) {
    const std::string tag = "grid " + name;
    if (!dd.fatal.empty()) return {tag + " fatal " + dd.fatal};
    std::vector<std::string> out;
    for (const DRow& r : dd.rows) {
        const auto& [word, A] = dd.anchor.at(r[0]);
        const auto& lv = dd.level.at(r[0]);
        out.push_back(tag + " site " + join({r.begin(), r.end()}) + " anchor " + word + " " + d(A % w.N) + " " + d(A / w.N) + " level " + (lv ? d(*lv) : "-"));
    }
    out.push_back(tag + " fallbacks " + d(dd.fallbacks));
    for (const auto& [f, s] : dd.rest) out.push_back(tag + " rest " + d(f) + " " + d(s));
    for (const GRow& r : dd.dungeons) out.push_back(tag + " dungeon " + join({r.begin(), r.end()}));
    for (const std::string& l : content_lines(w, dd)) out.push_back(tag + " " + l);
    for (const ERow& r : dd.links) out.push_back(tag + " link " + join({r.begin(), r.end()}));
    for (const LRow& r : dd.layout) out.push_back(tag + " layout " + join({r.begin(), r.end()}));
    for (const std::string& l : derived_lines(w, dd, dd.fallbacks)) out.push_back(tag + " report " + l);
    return out;
}
inline std::vector<std::string> grid_lines(const std::vector<Grid>& grids) {
    std::vector<std::string> out;
    for (const Grid& g : grids) {
        for (const Probe& p : g.probes) {
            for (const auto& l : probe_lines(g, p)) out.push_back(l);
        }
        for (const auto& l : result_lines(g.name, g.w, derive(g.w, g.t))) out.push_back(l);
    }
    return out;
}
// 14 on corrupt copies of a grid's rows (the reference's `corruptions`, in its order).
inline std::vector<std::pair<std::string, Stored>> corruptions(const World& w, const Derived& dd) {
    const Stored base = stored_of(dd);
    std::vector<std::pair<std::string, Stored>> out;
    const auto edit = [&](const std::string& name, const std::function<void(Stored&)>& fn) {
        Stored s = base;
        fn(s);
        out.emplace_back(name, s);
    };
    const auto& ds = base.derived;
    if (!ds.empty()) {
        edit("S1-gap", [](Stored& s) {
            for (DRow& r : s.derived) ++r[0];
        });
        edit("S1-kind", [](Stored& s) { s.derived[0][1] = 16; });
        edit("S1-shared-id", [](Stored& s) { --s.derived[0][0]; });
    }
    if (!w.sites.empty()) {
        const I64 hid = w.sites.begin()->first;
        edit("S2-missing-history-id", [hid](Stored& s) { std::erase_if(s.layout, [hid](const LRow& r) { return r[0] == hid; }); });
    }
    edit("S2-extra", [](Stored& s) { s.layout.push_back({1000000, 0}); });
    edit("S3", [](Stored& s) { s.layout.back()[1] ^= 1; });
    for (std::size_t k = 0; k < ds.size(); ++k) {
        if (ds[k][1] == SITE_RUIN) continue;
        edit("S4-water-or-region", [k](Stored& s) { ++s.derived[k][2]; });
        edit("S5-year", [k](Stored& s) { ++s.derived[k][7]; });
        edit("S5-civ", [k](Stored& s) { ++s.derived[k][6]; });
        break;
    }
    if (ds.size() >= 2) {
        const I64 last = ds.back()[0];
        edit("S6-drop-last", [last](Stored& s) {
            s.derived.pop_back();
            std::erase_if(s.layout, [last](const LRow& r) { return r[0] == last; });
        });
        if (!std::equal(ds[0].begin() + 1, ds[0].end(), ds[1].begin() + 1)) {   // (r3) two alike tombs of one burial ground: no swap
            edit("S7-swap", [](Stored& s) {
                DRow a = s.derived[0], b = s.derived[1];
                std::swap(a[0], b[0]);
                s.derived[0] = b;
                s.derived[1] = a;
            });
        }
    }
    if (!base.dungeon.empty()) {
        edit("D1-gone", [](Stored& s) { s.dungeon.erase(s.dungeon.begin()); });
        edit("D1-neither", [](Stored& s) { s.dungeon.push_back({1000000, 1, 0, 0, 0, 0, 1}); });
        edit("D1-origin", [](Stored& s) { s.dungeon[0][1] = s.dungeon[0][1] % 5 + 1; });
        edit("D2", [](Stored& s) { ++s.dungeon[0][2]; });
        edit("D3", [](Stored& s) { ++s.dungeon[0][4]; });
        edit("D4", [](Stored& s) { ++s.dungeon[0][6]; });
    }
    if (!base.links.empty()) {
        edit("E1-gone", [](Stored& s) { s.links.erase(s.links.begin()); });
        edit("E1-link", [](Stored& s) { s.links[0][2] = s.links[0][2] % 3 + 1; });
        edit("E1-neither", [](Stored& s) { s.links.push_back({s.links.back()[0], 1000000, 1}); });
    }
    // (r3) 14's S8, D1 (L-S7), D1a and D1b (the reference's `r3_corruptions`)
    const auto& dg = base.dungeon;
    const auto kind_of = all_sites(w, dd);
    {
        std::set<I64> firsts;
        for (std::size_t k = 0; k < ds.size(); ++k) {
            const DRow& r = ds[k];
            if (r[1] != SITE_TOMB || w.figures.at(dd.keys.at(r[0]).second).role != 1) continue;
            if (firsts.count(r[5]) == 0U) {
                firsts.insert(r[5]);
                continue;
            }
            std::set<std::pair<I64, I64>> busy;
            for (const DRow& x : ds) busy.insert({x[3], x[4]});
            for (const auto& [id, v] : w.sites) busy.insert({v.x, v.y});
            for (const auto& [id, v] : w.settlements) busy.insert({v.x, v.y});
            I64 c = 0;
            while (!(w.region[sz(c)] == r[2] && w.water[sz(c)] == 0 && busy.count({c % w.N, c / w.N}) == 0U)) ++c;
            edit("S8-off-ground", [k, c, N = w.N](Stored& s) {
                s.derived[k][3] = c % N;
                s.derived[k][4] = c / N;
            });
            break;
        }
    }
    {
        std::set<I64> rows;
        for (const GRow& r : dg) rows.insert(r[0]);
        for (const DRow& r : ds) {
            if ((r[1] == SITE_TOMB || r[1] == SITE_BARROW) && rows.count(r[0]) == 0U) {
                edit("D1-empty-tomb", [sid = r[0]](Stored& s) {
                    s.dungeon.push_back({sid, ORIGIN_TOMB, 0, 0, 0, 0, 1});
                    std::sort(s.dungeon.begin(), s.dungeon.end());
                });
                break;
            }
        }
    }
    for (std::size_t k = 0; k < dg.size(); ++k) {
        if (kind_of.at(dg[k][0]).kind != 1) continue;
        edit("D1a-lair", [k](Stored& s) {
            s.dungeon[k][2] = 5;
            s.dungeon[k][3] = 0;
        });
        break;
    }
    for (std::size_t k = 0; k < dg.size(); ++k) {
        if (kind_of.at(dg[k][0]).kind != SITE_TOMB) continue;
        edit("D1a-tomb-zero", [k](Stored& s) {
            s.dungeon[k][2] = 5;
            s.dungeon[k][3] = 0;
        });
        edit("D1a-unknown", [k](Stored& s) {
            s.dungeon[k][2] = 5;
            s.dungeon[k][3] = 1000000;
        });
        break;
    }
    const GRow* hoard = nullptr;
    for (const GRow& r : dg) {
        if (r[4] == 2) {
            hoard = &r;
            break;
        }
    }
    if (hoard != nullptr) {
        for (std::size_t k = 0; k < dg.size(); ++k) {
            if (dg[k][1] != ORIGIN_MINE) continue;
            edit("D1b-mine", [k, m = (*hoard)[5]](Stored& s) {
                s.dungeon[k][4] = 2;
                s.dungeon[k][5] = m;
            });
            break;
        }
    }
    return out;
}
inline std::vector<std::string> reader_lines(const std::vector<Grid>& grids) {
    std::vector<std::string> out;
    for (const Grid& g : grids) {
        if (g.name != "rest" && g.name != "dungeons" && g.name != "burial" && g.name != "restless" && g.name != "hoard") continue;
        const Derived dd = derive(g.w, g.t);
        for (const auto& [cname, s] : corruptions(g.w, dd)) out.push_back("reader " + g.name + " " + cname + " " + site_tables_problem(g.w, s, g.t));
        World w2 = g.w;
        w2.stages = {"history", "routes"};
        const Stored full = stored_of(dd);
        for (int k = 0; k < 4; ++k) {
            Stored s;
            if (k == 0) s.derived = full.derived;
            if (k == 1) s.layout = full.layout;
            if (k == 2) s.dungeon = full.dungeon;
            if (k == 3) s.links = full.links;
            static const char* names[] = {"derived_site", "site_layout", "dungeon", "event_site"};
            out.push_back("reader " + g.name + " no-sites-" + names[k] + " " + site_tables_problem(w2, s, g.t));
        }
    }
    return out;
}

// --- 20: invariants on a derived result (hard failures, L-S2 included; the history-site notes are returned apart) ----
struct InvariantReport {
    std::vector<std::string> bad, notes;
};
inline InvariantReport invariants(const World& w, const Tuning& t, const Derived& dd) {
    InvariantReport rep;
    std::map<I64, std::vector<const DRow*>> kinds;
    for (const DRow& r : dd.rows) kinds[r[1]].push_back(&r);
    {
        std::set<I64> bf;
        for (const DRow* r : kinds[11]) bf.insert((*r)[8]);
        const auto b = battles(w);
        if (bf != std::set<I64>(b.begin(), b.end()) || kinds[11].size() != bf.size()) rep.bad.push_back("1: battlefields do not cover the battles one each");
    }
    {
        std::set<I64> ru, want;
        for (const DRow* r : kinds[15]) ru.insert((*r)[5]);
        for (const auto& [sid, s] : w.settlements) {
            if (s.ruined) want.insert(sid);
        }
        if (ru != want) rep.bad.push_back("1: ruins do not cover the ruined settlements");
    }
    {
        std::size_t home = 0;
        for (const auto& [fid, f] : w.figures) home += died_at_home(w, fid).empty() ? 0U : 1U;
        if (kinds[13].size() != home) rep.bad.push_back("1: " + d(static_cast<I64>(kinds[13].size())) + " tombs for " + d(static_cast<I64>(home)) + " figures that died at home");
    }
    for (const auto& [f, evs] : buried_events(w)) {
        const auto it = dd.rest.find(f);
        if (it == dd.rest.end() || it->second == 0) rep.bad.push_back("1: figure f" + d(f) + " is named by a 116 and has no resting place");
    }
    for (const Holding& h : w.holdings) {
        if (h.to || h.state != 5) continue;
        const auto it = dd.rest.find(h.holder);
        if (it == dd.rest.end() || it->second == 0) rep.bad.push_back("1 (L-S2): artifact a" + d(h.artifact) + " buried with f" + d(h.holder) + " has no resting place");
    }
    std::set<I64> site_cells, cells;
    for (const auto& [id, s] : w.sites) site_cells.insert(w.cell(s.x, s.y));
    for (const auto& [id, s] : w.settlements) site_cells.insert(w.cell(s.x, s.y));
    for (const DRow& r : dd.rows) {
        const I64 c = w.cell(r[3], r[4]);
        if (r[1] != 15 && (w.water[sz(c)] != 0 || w.region[sz(c)] != r[2])) rep.bad.push_back("2: s" + d(r[0]) + " off dry ground of its region");
        if (w.events.count(r[8]) == 0U) rep.bad.push_back("2: s" + d(r[0]) + " origin e" + d(r[8]) + " does not exist");
        const auto lv = dd.level.count(r[0]) != 0U ? dd.level.at(r[0]) : std::nullopt;
        const bool later = r[1] == SITE_TOMB && dd.anchor.count(r[0]) != 0U && dd.anchor.at(r[0]).first == "ground";   // r3, 6.5
        if (r[1] != 15 && !later && lv && *lv < 3 && (cells.count(c) != 0U || site_cells.count(c) != 0U)) rep.bad.push_back("3: s" + d(r[0]) + " shares its cell");
        if (r[1] != 15 && !later) cells.insert(c);
        if (lv && *lv == 0 && dd.anchor.count(r[0]) != 0U) {
            const auto& [word, A] = dd.anchor.at(r[0]);
            const I64 D = octile5(r[3] - A % w.N, r[4] - A / w.N);
            I64 lo = 1, hi = t.at("grave_max_cells");
            if (r[1] == 11) {
                if (word.rfind("pass:", 0) == 0) {
                    lo = 0;
                    hi = t.at("pass_field_cells");
                } else if (word.rfind("way:", 0) == 0) {
                    lo = 0;
                    hi = t.at("field_max_cells");
                } else {
                    lo = t.at("field_min_cells");
                    hi = t.at("field_max_cells");
                }
            } else if (r[1] == 12) {
                hi = t.at("barrow_max_cells");
            } else if (r[1] == 13) {
                lo = word == "capital" ? t.at("tomb_min_cells") : 1;
                hi = word == "capital" ? t.at("tomb_max_cells") : t.at("caster_tomb_max_cells");
            }
            if (D < 5 * lo || D > 5 * hi) rep.bad.push_back("4: s" + d(r[0]) + " at D " + d(D) + " outside its ring");
            if (word.rfind("landing:", 0) == 0 && !is_beach(w, c)) rep.bad.push_back("4: landing s" + d(r[0]) + " off the beach");
        }
    }
    // 3 and 5 (r3, 6.5): the ruler tombs of one settlement share their first tomb's cell
    std::map<I64, std::vector<const DRow*>> grounds;
    for (const DRow& r : dd.rows) {
        if (r[1] == SITE_TOMB && w.figures.at(dd.keys.at(r[0]).second).role == 1) grounds[r[5]].push_back(&r);
    }
    for (const auto& [sett, rs] : grounds) {
        for (const DRow* x : rs) {
            if ((*x)[2] != (*rs[0])[2] || (*x)[3] != (*rs[0])[3] || (*x)[4] != (*rs[0])[4]) {
                rep.bad.push_back("3/5: the ruler tombs of t" + d(sett) + " are not on one cell");
                break;
            }
        }
    }
    // 10 to 13 (r3)
    if (dd.fatal.empty()) {
        const I64 bmd = t.at("barrow_min_dead");
        const auto sites = all_sites(w, dd);
        std::set<I64> rows;
        for (const GRow& r : dd.dungeons) rows.insert(r[0]);
        for (const GRow& r : contents(w, dd, bmd)) {
            const I64 k = sites.at(r[0]).kind;
            if (k != SITE_TOMB && k != SITE_BARROW) continue;
            const bool has = r[2] != 0 || r[4] != 0;
            if (has != (rows.count(r[0]) != 0U)) rep.bad.push_back("10: s" + d(r[0]) + " content " + d(r[2]) + "/" + d(r[4]) + (has ? " and no row" : " and a row"));
        }
        std::map<I64, I64> hoards;
        for (const GRow& r : dd.dungeons) {
            if (r[4] != 2) continue;
            if (++hoards[r[5]] > 1) rep.bad.push_back("11: the hoard of m" + d(r[5]) + " is the goal of more than one dungeon");
            if (sites.at(r[0]).kind != 1 || w.monsters.at(r[5]).lair != r[0]) rep.bad.push_back("11: s" + d(r[0]) + " holds the hoard of m" + d(r[5]) + " away from its lair_site");
        }
        for (const GRow& r : dd.dungeons) {
            if (r[2] != 5) continue;
            const I64 k = sites.at(r[0]).kind;
            if (k != SITE_TOMB && k != SITE_BARROW) {
                rep.bad.push_back("12: restless dead on s" + d(r[0]) + " of kind " + d(k));
                continue;
            }
            const I64 f = r[3];
            const auto ri = dd.rest.find(f);
            const bool rests = f != 0 && ri != dd.rest.end() && ri->second == r[0];
            bool fell = false;
            if (k == SITE_BARROW && butchers_battle(w, dd.keys.at(r[0]).second)) {
                const auto fl = fallen_in(w, dd.keys.at(r[0]).second);
                fell = f != 0 ? std::find(fl.begin(), fl.end(), f) != fl.end() : fl.empty();
            }
            if (!(rests || fell)) rep.bad.push_back("12: the restless dead f" + d(f) + " of s" + d(r[0]) + " neither rests there nor fell in its battle");
            if (f == 0 && k != SITE_BARROW) rep.bad.push_back("12: inhabitant 0 on s" + d(r[0]));
        }
        std::map<std::pair<I64, I64>, I64> drawn;   // 13: the smallest tomb id on each cell is the one drawn
        for (const DRow& r : dd.rows) {
            if (r[1] == SITE_TOMB) drawn.emplace(std::make_pair(r[3], r[4]), r[0]);
        }
        for (const auto& [sett, rs] : grounds) {
            I64 n = 0;
            for (const DRow* x : rs) n += drawn.at({(*x)[3], (*x)[4]}) == (*x)[0] ? 1 : 0;
            if (n > 1) rep.bad.push_back("13: more than one tomb glyph for t" + d(sett));
        }
    }
    const I64 H = w.sites.empty() ? 0 : w.sites.rbegin()->first;
    for (std::size_t k = 0; k < dd.rows.size(); ++k) {
        if (dd.rows[k][0] != H + 1 + static_cast<I64>(k)) {
            rep.bad.push_back("7: derived ids are not contiguous from H + 1");
            break;
        }
    }
    return rep;
}

// A world file's computation as the stage would make it (a 0.45.0 world: the tables computed; a 0.46.0 world: the same,
// to compare with its stored rows).
inline Derived derive_world(const World& w, const Tuning& t) { return derive(w, t); }

}  // namespace p604_f
