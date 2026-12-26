#pragma once

// P6-05 land marks (docs/specs/p6-05-land-marks.md r1): the C++ port of the test writer's reference
// worldgen/tests/reference/p6_05_land_marks_reference.py. Written from the spec and the reference, never from the
// engine's code. It uses only library API that exists before P6-05 (the world reader, sha256) and the P6-03 port's
// reading helpers, so it compiles and runs before integration: the golden test compares it with the golden file now
// (on 0.46.0 worlds, whose rows are the stage's exact input), and the property tests compare a 0.47.0 world's
// `land_mark` rows with it after integration.
//
// Contents (spec sections): the tuning of 8 (fields, shipped_tuning, small_tuning, tuning_messages, marks_radii),
// isqrt and mark_radius (2, 4.2), the sources M1 to M15 and the intents (4.2, 5), the meta keys (9.3), the reader checks
// L0 to L5 (11), the [land_marks] lines (13), cover and draw_land_marks (10, 14.1), site_groups and the grouped form of
// draw_site_markers (15.1), burial_glyph_offset (15.2), the invariants of 17, the hand-made grids
// (worldgen/tests/data/marks/grids.txt) and the golden's line makers. Readings R-n: docs/reviews/p6-05-tests-notes.md.

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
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
#include "p6_04_checks.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/db/reader.hpp"

namespace p605_f {

using I64 = std::int64_t;
using U8 = std::uint8_t;
using Tuning = std::map<std::string, I64>;
using Row = std::array<I64, 9>;   // id, kind, region, x, y, radius, year, event, strength
inline std::size_t sz(I64 x) { return static_cast<std::size_t>(x); }
inline std::string d(I64 x) { return std::to_string(x); }

inline constexpr I64 MARK_RADIUS_MAX = 128;
inline constexpr I64 OLD_RUIN_YEARS = 1500;
inline constexpr I64 SITE_GROUP_RADIUS = 6;
inline constexpr I64 SITE_GROUP_MIN = 7;
inline constexpr I64 SITE_GROUP_GLYPH = 32;
inline constexpr I64 BURIAL_CLEAR = 10;   // r_s 6 (P4-04 5: a capital of base 4 or 5) + 3 + 1; the golden ties it to the reference
inline bool is_battle(I64 k) { return k == 22 || k == 23 || k == 71 || k == 85; }

struct Fatal : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// --- 8: tuning -------------------------------------------------------------------------------------------------------
struct Field {
    std::string name;
    I64 lo = 0, hi = 0, value = 0;
};
inline const std::vector<std::string>& groups() {
    // P6-06a 3.2: the group `raid` after `ruin` (its fields follow raid_min_dead; marks_radii checks in field order)
    static const std::vector<std::string> g = {"battle", "plague", "famine", "sack", "ruin", "raid", "ravage", "refuge", "dark", "horror"};
    return g;
}
inline const std::vector<Field>& fields() {
    static const std::vector<Field> v = [] {
        std::vector<Field> f;
        const auto grp = [&](const std::string& g, I64 b, I64 u, I64 m) {
            f.push_back({g + "_base", 1, 64, b});
            f.push_back({g + "_unit", 1, 100000, u});
            f.push_back({g + "_max", 1, 128, m});
        };
        grp("battle", 1, 50, 12);
        grp("plague", 1, 20, 8);
        grp("famine", 1, 20, 8);
        grp("sack", 2, 50, 10);
        grp("ruin", 2, 50, 12);
        f.push_back({"raid_min_dead", 0, 1000000, 1});
        grp("raid", 1, 4, 12);   // P6-06a 3.2: 35 fields
        grp("ravage", 2, 100, 12);
        grp("refuge", 6, 25, 20);
        f.push_back({"blight_radius_1", 1, 128, 30});
        f.push_back({"blight_radius_2", 1, 128, 50});
        f.push_back({"blight_radius_3", 1, 128, 80});
        grp("dark", 6, 50, 24);
        grp("horror", 4, 100, 20);
        f.push_back({"relic_radius", 1, 64, 4});
        return f;
    }();
    return v;
}
inline Tuning shipped_tuning() {
    Tuning t;
    for (const Field& f : fields()) t[f.name] = f.value;
    return t;
}
inline Tuning small_tuning() {   // 20.4 (R-14)
    Tuning t = shipped_tuning();
    for (const auto& [k, v] : std::vector<std::pair<std::string, I64>>{{"battle_max", 4},  {"plague_max", 3},       {"famine_max", 3},
                                                                       {"sack_max", 4},    {"ruin_max", 5},         {"raid_min_dead", 50}, {"raid_max", 5},
                                                                       {"ravage_max", 4},  {"refuge_max", 8},       {"blight_radius_1", 10},
                                                                       {"blight_radius_2", 20}, {"blight_radius_3", 30}, {"dark_max", 9},
                                                                       {"horror_max", 6},  {"relic_radius", 2}}) {
        t[k] = v;
    }
    return t;
}
inline std::string marks_radii(const Tuning& t) {
    std::vector<std::string> ms;
    for (const std::string& g : groups()) {
        if (t.at(g + "_base") > t.at(g + "_max")) ms.push_back(g + "_base " + d(t.at(g + "_base")) + " is above " + g + "_max " + d(t.at(g + "_max")));
    }
    if (t.at("blight_radius_1") > t.at("blight_radius_2"))
        ms.push_back("blight_radius_1 " + d(t.at("blight_radius_1")) + " is above blight_radius_2 " + d(t.at("blight_radius_2")));
    if (t.at("blight_radius_2") > t.at("blight_radius_3"))
        ms.push_back("blight_radius_2 " + d(t.at("blight_radius_2")) + " is above blight_radius_3 " + d(t.at("blight_radius_3")));
    std::string s;
    for (std::size_t i = 0; i < ms.size(); ++i) s += (i ? "; " : "") + ms[i];
    return s;
}
inline std::vector<std::string> tuning_messages(const Tuning& t) {
    std::vector<std::string> out;
    for (const Field& f : fields()) {
        const auto it = t.find(f.name);
        if (it == t.end()) {
            out.push_back("missing required field \"" + f.name + "\"");
        } else if (it->second < f.lo || it->second > f.hi) {
            out.push_back("'derive.marks." + f.name + "' is " + d(it->second) + "; expected an integer from " + d(f.lo) + " to " + d(f.hi));
        }
    }
    if (!out.empty()) return out;
    const std::string r = marks_radii(t);
    if (!r.empty()) out.push_back(r);
    return out;
}
inline Tuning read_tuning_file(const std::string& path) {   // `name = value` lines under [derive.marks]
    std::ifstream in(path);
    REQUIRE_MESSAGE(in.good(), "cannot read " << path);
    Tuning t;
    bool on = false;
    for (std::string l; std::getline(in, l);) {
        if (l.empty() || l[0] == '#') continue;
        if (l[0] == '[') {
            on = l.rfind("[derive.marks]", 0) == 0;
            continue;
        }
        const auto eq = l.find('=');
        if (!on || eq == std::string::npos) continue;
        std::string k = l.substr(0, eq), v = l.substr(eq + 1);
        while (!k.empty() && k.back() == ' ') k.pop_back();
        t[k] = std::stoll(v);
    }
    return t;
}
inline std::string fixture_tuning_path() { return std::string(UNMAPPED_TEST_SOURCE_ROOT) + "/worldgen/tests/data/marks/derive/marks.toml"; }
inline std::string grids_path() { return std::string(UNMAPPED_TEST_SOURCE_ROOT) + "/worldgen/tests/data/marks/grids.txt"; }
inline std::string golden_path() { return std::string(UNMAPPED_TEST_SOURCE_ROOT) + "/worldgen/tests/golden/p6-05-marks.txt"; }
inline std::vector<std::string> meta_keys() {
    std::vector<std::string> k;
    for (const Field& f : fields()) k.push_back("marks." + f.name);
    return k;
}

// --- 2, 4.2: isqrt and the radius rule --------------------------------------------------------------------------------
inline I64 isqrt(I64 n) {   // floor of the square root, exact on int64 (a bit-by-bit integer routine)
    REQUIRE(n >= 0);
    std::uint64_t x = static_cast<std::uint64_t>(n), r = 0, b = std::uint64_t{1} << 62U;
    while (b > x) b >>= 2U;
    while (b != 0) {
        if (x >= r + b) {
            x -= r + b;
            r = (r >> 1U) + b;
        } else {
            r >>= 1U;
        }
        b >>= 2U;
    }
    return static_cast<I64>(r);
}
inline I64 mark_radius(I64 base, I64 unit, I64 mx, I64 s) { return std::min(mx, base + isqrt(s / unit)); }
inline I64 rad(const Tuning& t, const std::string& g, I64 s) { return mark_radius(t.at(g + "_base"), t.at(g + "_unit"), t.at(g + "_max"), s); }
inline I64 blight_radius(const Tuning& t, I64 strength, I64 eid) {
    if (strength < 1 || strength > 3) throw Fatal("marks: e" + d(eid) + " has a bad strength");   // R-11
    return t.at("blight_radius_" + d(strength));
}

// --- the world: the inputs of 2 ------------------------------------------------------------------------------------
struct Part {
    I64 seq = 0;
    std::string role;
    I64 type = 0, id = 0;
};
struct Event {
    I64 id = 0, year = 0, end = 0, kind = 0, region = 0, settlement = 0;
    std::vector<Part> parts;   // ascending seq
    std::map<std::string, I64> values;
    std::vector<I64> causes;   // ascending
    [[nodiscard]] I64 role(const std::string& n) const {
        for (const Part& p : parts) {
            if (p.role == n) return p.id;
        }
        return 0;
    }
    [[nodiscard]] I64 value(const std::string& k) const {   // R-4: a missing value row reads as 0
        const auto it = values.find(k);
        return it == values.end() ? 0 : it->second;
    }
};
struct Settlement {
    I64 x = 0, y = 0;
    std::optional<I64> ruined;
    I64 ruin_event = 0, peak = 0;
};
struct Site {
    I64 kind = 0, x = 0, y = 0, origin_year = 0, origin_event = 0;
    std::optional<I64> ended;
};
struct Holding {
    I64 artifact = 0, seq = 0, from = 0;
    std::optional<I64> to;
    I64 state = 0, x = 0, y = 0, event = 0;
};
struct World {
    I64 N = 0, E = 0;
    std::uint64_t seed = 0;
    bool has_history = false;
    std::vector<std::string> stages;
    std::map<std::string, std::string> meta;
    std::vector<I64> region, water;
    std::map<I64, std::pair<I64, I64>> rseed;
    std::map<I64, Event> events;
    std::map<I64, Settlement> settlements;
    std::map<I64, Site> sites;
    std::map<I64, I64> monster_kind, might, artifact_god, god_camp;
    std::vector<Holding> holdings;
    std::map<I64, std::pair<I64, I64>> battlefield;   // P6-04 battlefield_of: the derived_site of kind 11
    std::optional<std::vector<Row>> stored;
    [[nodiscard]] bool has_stage(const std::string& s) const { return std::find(stages.begin(), stages.end(), s) != stages.end(); }
};

inline World load_world(const std::string& path) {
    namespace dt = p603_f::detail;
    using dt::I;
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE_MESSAGE(opened.ok(), "cannot open " << path);
    const worldgen::db::WorldReader& r = opened.value();
    World w;
    w.N = static_cast<I64>(r.map_size());
    w.seed = r.seed();
    w.stages = r.stages();
    for (const auto& m : r.meta_entries()) w.meta[m.key] = m.value;
    w.region = dt::layer_ints(r, "region");
    w.water = dt::layer_ints(r, "water");
    for (const auto& c : dt::rows(r, "region")) w.rseed[I(c, 0)] = {I(c, 7), I(c, 8)};
    if (dt::has_table(r, "phase")) {   // 2: E from the history tables (R-2: meta history_end_year, one past the last phase's end)
        for (const auto& c : dt::rows(r, "phase")) {
            w.E = w.has_history ? std::max(w.E, I(c, 4) + 1) : I(c, 4) + 1;
            w.has_history = true;
        }
        if (w.meta.count("history_end_year") != 0U) w.E = std::stoll(w.meta.at("history_end_year"));
    }
    if (dt::has_table(r, "event")) {
        std::map<std::pair<I64, I64>, std::string> role, vkey;
        for (const auto& c : dt::rows(r, "event_kind_role")) role[{I(c, 0), I(c, 1)}] = c[2].bytes;
        for (const auto& c : dt::rows(r, "event_kind_value")) vkey[{I(c, 0), I(c, 1)}] = c[2].bytes;
        for (const auto& c : dt::rows(r, "event")) w.events[I(c, 0)] = Event{I(c, 0), I(c, 1), I(c, 2), I(c, 3), I(c, 5), I(c, 6), {}, {}, {}};
        for (const auto& c : dt::rows(r, "event_participant")) {
            Event& e = w.events.at(I(c, 0));
            e.parts.push_back(Part{I(c, 1), role.at({e.kind, I(c, 2)}), I(c, 3), I(c, 4)});
        }
        for (const auto& c : dt::rows(r, "event_value")) {
            Event& e = w.events.at(I(c, 0));
            e.values[vkey.at({e.kind, I(c, 1)})] = I(c, 2);
        }
        for (const auto& c : dt::rows(r, "event_cause")) w.events.at(I(c, 0)).causes.push_back(I(c, 1));
        for (auto& [id, e] : w.events) {
            std::sort(e.causes.begin(), e.causes.end());
            std::sort(e.parts.begin(), e.parts.end(), [](const Part& a, const Part& b) { return a.seq < b.seq; });
        }
    }
    if (dt::has_table(r, "settlement")) {
        std::map<I64, I64> peak;
        for (const auto& c : dt::rows(r, "settlement_census")) {
            const auto it = peak.find(I(c, 0));
            peak[I(c, 0)] = it == peak.end() ? I(c, 5) : std::max(it->second, I(c, 5));
        }
        for (const auto& c : dt::rows(r, "settlement")) {
            const auto it = peak.find(I(c, 0));
            w.settlements[I(c, 0)] = Settlement{I(c, 2), I(c, 3), dt::On(c, 12), I(c, 13), it == peak.end() ? I(c, 11) : it->second};
        }
    }
    if (dt::has_table(r, "site")) {
        for (const auto& c : dt::rows(r, "site")) w.sites[I(c, 0)] = Site{I(c, 2), I(c, 4), I(c, 5), I(c, 9), I(c, 10), dt::On(c, 11)};
    }
    if (dt::has_table(r, "monster")) {
        for (const auto& c : dt::rows(r, "monster")) w.monster_kind[I(c, 0)] = I(c, 2);
        for (const auto& c : dt::rows(r, "monster_kind")) w.might[I(c, 0)] = I(c, 6);
    }
    if (dt::has_table(r, "artifact")) {
        for (const auto& c : dt::rows(r, "artifact")) w.artifact_god[I(c, 0)] = I(c, 6);
    }
    if (dt::has_table(r, "god")) {
        for (const auto& c : dt::rows(r, "god")) w.god_camp[I(c, 0)] = I(c, 2);
    }
    if (dt::has_table(r, "artifact_holding")) {
        for (const auto& c : dt::rows(r, "artifact_holding")) {
            w.holdings.push_back(Holding{I(c, 0), I(c, 1), I(c, 2), dt::On(c, 3), I(c, 4), I(c, 10), I(c, 11), I(c, 12)});
        }
    }
    if (dt::has_table(r, "derived_site")) {
        for (const auto& c : dt::rows(r, "derived_site")) {
            if (I(c, 1) == 11) w.battlefield.emplace(I(c, 8), std::pair<I64, I64>{I(c, 3), I(c, 4)});
        }
    }
    if (dt::has_table(r, "land_mark")) {
        std::vector<Row> st;
        for (const auto& c : dt::rows(r, "land_mark")) st.push_back(Row{I(c, 0), I(c, 1), I(c, 2), I(c, 3), I(c, 4), I(c, 5), I(c, 6), I(c, 7), I(c, 8)});
        std::sort(st.begin(), st.end());
        w.stored = st;
    }
    return w;
}

// --- 4.2, 5: sources, intents, ids -----------------------------------------------------------------------------------
inline I64 source_kind(int s) {
    static const std::array<I64, 16> k{0, 1, 2, 3, 4, 5, 6, 6, 6, 7, 7, 8, 8, 8, 8, 8};
    return k[sz(s)];
}
inline std::string source_group(int s) {   // R-7: M8, M11, M12 and M15 have no rad group
    switch (s) {
        case 1: return "battle";
        case 2: return "plague";
        case 3: return "famine";
        case 4: return "sack";
        case 5: return "ruin";
        case 6: return "raid";   // P6-06a 3.1: a raid is sized by its own group
        case 7: return "ravage";
        case 9:
        case 10: return "refuge";
        case 13: return "dark";
        case 14: return "horror";
        default: return "";
    }
}
inline const std::vector<std::string>& kind_words() {
    static const std::vector<std::string> v = {"", "battlefield", "plague", "famine", "sacked", "ruin", "ravaged", "refuge", "corrupted"};
    return v;
}
inline const std::vector<std::string>& source_words() {
    static const std::vector<std::string> v = {"",           "battle",        "plague",  "famine", "sack",          "ruin",         "raid",     "overrun",
                                               "ravaged land", "hidden refuge", "sanctum", "blight", "horror's land", "dark sanctum", "hold lost", "cursed relic"};
    return v;
}
inline const std::vector<I64>& priority() {
    static const std::vector<I64> v = {8, 6, 1, 4, 2, 3, 5, 7};
    return v;
}
inline std::array<U8, 3> mark_colour(I64 kind) {
    static const std::array<std::array<U8, 3>, 9> c{{{0, 0, 0},
                                                     {170, 30, 30},
                                                     {120, 160, 40},
                                                     {170, 150, 60},
                                                     {120, 40, 20},
                                                     {110, 100, 90},
                                                     {200, 90, 20},
                                                     {20, 110, 60},
                                                     {40, 10, 55}}};   // P6-06a r2 15.1: the corrupted wood (P6-05: 90, 20, 90)
    return c[sz(kind)];
}
// P6-06a r2 15.1: the weights in sixteenths, the corrupted wood's, the ring and its contrast
inline constexpr I64 MARK_TINT = 8, MARK_TINT_OLD = 4, MARK_RING = 12, MARK_RING_OLD = 6, MARK_TINT_CORRUPTED = 9, MARK_TINT_CORRUPTED_OLD = 5,
                     MARK_RING_CONTRAST = 32;

struct Intent {
    I64 event = 0, kind = 0, key = 0;
    int source = 0;
    I64 region = 0, x = 0, y = 0, radius = 0, year = 0, strength = 0;
    [[nodiscard]] std::tuple<I64, I64, I64> sort_key() const { return {event, kind, key}; }
};
inline bool is_evil(const World& w, I64 a) {
    const auto g = w.artifact_god.find(a);
    if (g == w.artifact_god.end() || g->second == 0) return false;
    const auto c = w.god_camp.find(g->second);
    return c != w.god_camp.end() && c->second == 2;
}
inline I64 might_of(const World& w, I64 m) {
    const auto k = w.monster_kind.find(m);
    if (k == w.monster_kind.end()) return 0;
    const auto mi = w.might.find(k->second);
    return mi == w.might.end() ? 0 : mi->second;
}
inline I64 monster_cause(const World& w, const Event& e) {
    for (const I64 c : e.causes) {
        const auto it = w.events.find(c);
        if (it == w.events.end()) continue;
        for (const Part& p : it->second.parts) {
            if (p.type == 8) return p.id;
        }
    }
    return 0;
}
inline I64 camp_of(const World& w, I64 g) {
    const auto it = w.god_camp.find(g);
    return it == w.god_camp.end() ? -1 : it->second;
}

inline std::vector<Intent> intents(const World& w, const Tuning& t) {
    const I64 N = w.N;
    std::vector<Intent> out;
    const auto point = [&](int source, I64 eid, I64 key, I64 x, I64 y, I64 radius, I64 year, I64 strength) {
        if (x < 0 || y < 0 || x >= N || y >= N) throw Fatal("marks: e" + d(eid) + " has no place");
        out.push_back(Intent{eid, source_kind(source), key, source, w.region[sz(y * N + x)], x, y, radius, year, strength});
    };
    const auto region_mark = [&](int source, const Event& e, I64 strength) {
        const auto it = w.rseed.find(e.region);
        if (it == w.rseed.end()) throw Fatal("marks: e" + d(e.id) + " has no place");
        out.push_back(Intent{e.id, source_kind(source), 0, source, e.region, it->second.first, it->second.second, 0, e.year, strength});
    };
    const auto at_settlement = [&](int source, const Event& e, I64 strength, I64 radius) {
        const auto it = w.settlements.find(e.settlement);   // R-3
        if (it == w.settlements.end()) throw Fatal("marks: e" + d(e.id) + " has no place");
        point(source, e.id, 0, it->second.x, it->second.y, radius, e.year, strength);
    };
    for (const auto& [eid, e] : w.events) {
        const I64 k = e.kind;
        if (is_battle(k)) {
            const auto bf = w.battlefield.find(eid);
            if (bf == w.battlefield.end()) throw Fatal("marks: e" + d(eid) + " has no place");
            const I64 D = e.value("winner_dead") + e.value("loser_dead");
            point(1, eid, 0, bf->second.first, bf->second.second, rad(t, "battle", D), e.year, D);
        } else if (k == 37 || k == 13 || k == 12) {
            if (e.value("dead") > 0) at_settlement(2, e, e.value("dead"), rad(t, "plague", e.value("dead")));
        } else if (k == 11) {
            if (e.value("dead") > 0) at_settlement(3, e, e.value("dead"), rad(t, "famine", e.value("dead")));
        } else if (k == 25) {
            at_settlement(4, e, e.value("dead"), rad(t, "sack", e.value("dead")));
        } else if (k == 48) {
            if (e.value("dead") >= t.at("raid_min_dead")) {   // P6-06a 3.1: sized by its dead, like a battlefield
                const I64 dead = e.value("dead");
                at_settlement(6, e, dead, rad(t, "raid", dead));
            }
        } else if (k == 49) {
            const I64 m = might_of(w, e.role("monster"));
            at_settlement(7, e, m, rad(t, "ravage", m));
        } else if (k == 43) {
            const I64 rule = e.value("rule");
            if (rule == 7 || rule == 8) {
                const I64 mc = monster_cause(w, e);
                region_mark(rule == 7 ? 8 : 12, e, mc != 0 ? might_of(w, mc) : 0);
            }
        } else if (k == 42) {
            // P6-06a 3.1 (K-R1): the years its town stood, from the hiding to its ruin, or E when it stands
            const auto st = w.settlements.find(e.settlement);
            const std::optional<I64> ruined = st == w.settlements.end() ? std::nullopt : st->second.ruined;
            const I64 years = std::max<I64>(1, (ruined ? *ruined : w.E) - e.year);
            at_settlement(9, e, years, rad(t, "refuge", years));
        } else if (k == 92) {
            const auto s = w.sites.find(e.role("site"));
            if (s == w.sites.end()) throw Fatal("marks: e" + d(eid) + " has no place");
            point(11, eid, 0, s->second.x, s->second.y, blight_radius(t, e.value("strength"), eid), e.year, e.value("strength"));
        } else if (k == 96) {
            const I64 m = might_of(w, e.role("monster"));
            at_settlement(14, e, m, rad(t, "horror", m));
        }
    }
    for (const auto& [sid, s] : w.settlements) {
        if (s.ruined) point(5, s.ruin_event, sid, s.x, s.y, rad(t, "ruin", s.peak), *s.ruined, s.peak);
    }
    for (const auto& [sid, s] : w.sites) {
        if (s.kind != 7) continue;
        const auto e = w.events.find(s.origin_event);
        const I64 g = e == w.events.end() ? 0 : e->second.role("god");
        if (g == 0) throw Fatal("marks: sanctum s" + d(sid) + " has no god");
        const I64 span = std::max<I64>(1, (s.ended ? *s.ended : w.E) - s.origin_year);
        if (camp_of(w, g) == 2) {
            point(13, s.origin_event, sid, s.x, s.y, rad(t, "dark", span), s.origin_year, span);
        } else {
            point(10, s.origin_event, sid, s.x, s.y, rad(t, "refuge", span), s.origin_year, span);
        }
    }
    for (const Holding& h : w.holdings) {
        if (!h.to && h.state == 4 && is_evil(w, h.artifact) && h.x >= 0 && h.y >= 0 && h.x < N && h.y < N)
            point(15, h.event, h.artifact, h.x, h.y, t.at("relic_radius"), h.from, 0);
    }
    std::sort(out.begin(), out.end(), [](const Intent& a, const Intent& b) { return a.sort_key() < b.sort_key(); });
    for (std::size_t i = 1; i < out.size(); ++i) {
        if (out[i].sort_key() == out[i - 1].sort_key()) throw Fatal("marks: two intents share e" + d(out[i].event));
    }
    return out;
}
inline std::vector<Row> rows_of(const std::vector<Intent>& ints) {
    std::vector<Row> out;
    for (std::size_t i = 0; i < ints.size(); ++i) {
        const Intent& m = ints[i];
        out.push_back(Row{static_cast<I64>(i + 1), m.kind, m.region, m.x, m.y, m.radius, m.year, m.event, m.strength});
    }
    return out;
}
struct Derived {
    std::vector<Intent> intents;
    std::vector<Row> rows;
    std::string fatal;
};
inline Derived derive(const World& w, const Tuning& t) {
    Derived dd;
    try {
        dd.intents = intents(w, t);
        dd.rows = rows_of(dd.intents);
    } catch (const Fatal& f) {
        dd = Derived{};
        dd.fatal = f.what();
    }
    return dd;
}

// --- 10: cover --------------------------------------------------------------------------------------------------------
inline bool mark_covers(const Row& m, I64 x, I64 y, const std::vector<I64>& region_layer, I64 n) {
    if (x < 0 || y < 0 || x >= n || y >= n) return false;
    if (m[5] == 0) return region_layer[sz(y * n + x)] == m[2];
    const I64 dx = x - m[3], dy = y - m[4];
    return dx * dx + dy * dy <= m[5] * m[5];
}
inline std::vector<U8> coverage(const World& w, const std::vector<Row>& rows) {
    const I64 N = w.N;
    std::vector<U8> cov(sz(N * N), 0);
    std::set<I64> regions;
    for (const Row& m : rows) {
        if (m[5] == 0) {
            regions.insert(m[2]);
            continue;
        }
        const I64 r = m[5];
        for (I64 y = std::max<I64>(0, m[4] - r); y <= std::min(N - 1, m[4] + r); ++y) {
            const I64 dy = y - m[4];
            const I64 span = isqrt(r * r - dy * dy);
            for (I64 x = std::max<I64>(0, m[3] - span); x <= std::min(N - 1, m[3] + span); ++x) cov[sz(y * N + x)] = 1;
        }
    }
    if (!regions.empty()) {
        for (std::size_t c = 0; c < cov.size(); ++c) {
            if (regions.count(w.region[c]) != 0U) cov[c] = 1;
        }
    }
    return cov;
}

// --- 11: reader checks --------------------------------------------------------------------------------------------------
inline int source_of_row(const World& w, const Row& m) {
    const auto it = w.events.find(m[7]);
    const I64 k = it == w.events.end() ? 0 : it->second.kind;
    switch (m[1]) {
        case 1: return 1;
        case 2: return 2;
        case 3: return 3;
        case 4: return 4;
        case 5: return 5;
        case 6: return k == 48 ? 6 : k == 49 ? 7 : k == 43 ? 8 : 0;
        case 7: return k == 42 ? 9 : 10;
        case 8: return k == 92 ? 11 : k == 43 ? 12 : k == 96 ? 14 : (k == 108 || k == 131) ? 13 : 15;
        default: return 0;
    }
}
inline I64 event_kind(const World& w, I64 eid) {
    const auto it = w.events.find(eid);
    return it == w.events.end() ? 0 : it->second.kind;
}
// R-9. P6-09a (lead ruling L-A37): a relic mark (M15) is named with M15's own conditions (4.2: evil, lost, open, inside
// the map), and the nth stored row of one event, kind and cell names the nth such artifact in key order.
inline I64 row_key(const World& w, const Row& m, std::size_t nth = 0) {
    const I64 kind = m[1], x = m[3], y = m[4], eid = m[7], ek = event_kind(w, eid);
    if (kind == 5) {
        for (const auto& [s, v] : w.settlements) {
            if (v.ruin_event == eid && v.ruined && v.x == x && v.y == y) return s;
        }
        return 0;
    }
    if ((kind == 7 || kind == 8) && (ek == 108 || ek == 131)) {
        for (const auto& [s, v] : w.sites) {
            if (v.kind == 7 && v.origin_event == eid && v.x == x && v.y == y) return s;
        }
        return 0;
    }
    if (kind == 8 && ek != 43 && ek != 92 && ek != 96) {
        std::set<I64> evil;
        for (const Holding& h : w.holdings) {
            if (!h.to && h.state == 4 && h.event == eid && h.x == x && h.y == y && is_evil(w, h.artifact) && x >= 0 && x < w.N && y >= 0 &&
                y < w.N)
                evil.insert(h.artifact);
        }
        if (nth >= evil.size()) return 0;
        auto it = evil.begin();
        std::advance(it, static_cast<std::ptrdiff_t>(nth));
        return *it;
    }
    return 0;
}
inline std::string subject(I64 kind, I64 event, I64 key, I64 ek) {
    if (kind == 1) return "battle e" + d(event);
    if (kind == 5) return "settlement t" + d(key);
    if ((kind == 7 || kind == 8) && (ek == 108 || ek == 131)) return "site s" + d(key);
    if (kind == 8 && ek != 43 && ek != 92 && ek != 96 && ek != 0) return "artifact a" + d(key);
    return "event e" + d(event);
}
inline bool allowed(const World& w, I64 kind, I64 ek, I64 eid) {
    switch (kind) {
        case 1: return is_battle(ek);
        case 2: return ek == 12 || ek == 13 || ek == 37;
        case 3: return ek == 11;
        case 4: return ek == 25;
        case 5:
            return std::any_of(w.settlements.begin(), w.settlements.end(), [&](const auto& s) { return s.second.ruin_event == eid && s.second.ruined; });
        case 6: return ek == 43 || ek == 48 || ek == 49;
        case 7: return ek == 42 || ek == 108 || ek == 131;
        case 8:
            return ek == 43 || ek == 92 || ek == 96 || ek == 108 || ek == 131 ||
                   std::any_of(w.holdings.begin(), w.holdings.end(), [&](const Holding& h) { return h.state == 4 && h.event == eid; });
        default: return false;
    }
}
inline std::optional<Tuning> tuning_from_meta(const World& w) {
    Tuning t;
    for (const Field& f : fields()) {
        const auto it = w.meta.find("marks." + f.name);
        if (it == w.meta.end()) return std::nullopt;
        try {
            const I64 v = std::stoll(it->second);
            if (d(v) != it->second) return std::nullopt;
            t[f.name] = v;
        } catch (...) {
            return std::nullopt;
        }
    }
    return t;
}
inline std::string land_mark_tables_problem(const World& w, const std::vector<Row>& rows, const Tuning& t) {
    if (!rows.empty() && !w.has_stage("marks")) return "land_mark: rows in a world without marks";
    if (!rows.empty() && !w.has_history) return "land_mark: the table has rows but the world has no history";
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i][0] != static_cast<I64>(i + 1)) return "land_mark: m" + d(rows[i][0]) + " is out of place";
    }
    const I64 N = w.N;
    for (const Row& m : rows) {
        if (m[1] < 1 || m[1] > 8 || m[5] < 0 || m[5] > MARK_RADIUS_MAX || m[8] < 0 || m[3] < 0 || m[4] < 0 || m[3] >= N || m[4] >= N ||
            w.rseed.count(m[2]) == 0U)
            return "land_mark: m" + d(m[0]) + " has a bad value";
    }
    for (const Row& m : rows) {
        const auto it = w.events.find(m[7]);
        if (it == w.events.end() || !allowed(w, m[1], it->second.kind, m[7]) || m[6] != it->second.year)
            return "land_mark: m" + d(m[0]) + " does not fit e" + d(m[7]);
    }
    for (const Row& m : rows) {   // L4 (R-8)
        if (event_kind(w, m[7]) == 43) {
            if (m[5] != 0 || std::pair<I64, I64>{m[3], m[4]} != w.rseed.at(m[2])) return "land_mark: m" + d(m[0]) + " has a bad place";
        } else if (m[5] < 1 || w.region[sz(m[4] * N + m[3])] != m[2]) {
            return "land_mark: m" + d(m[0]) + " has a bad place";
        }
    }
    std::vector<Intent> want;
    try {
        want = intents(w, t);
    } catch (const Fatal& f) {
        return f.what();
    }
    using K = std::tuple<I64, I64, I64>;
    std::vector<K> skeys;
    std::map<K, I64> count, wcount;
    std::map<std::tuple<I64, I64, I64, I64>, std::size_t> nth_of;   // (event, kind, x, y) -> rows seen
    for (const Row& m : rows) {
        skeys.emplace_back(m[7], m[1], row_key(w, m, nth_of[{m[7], m[1], m[3], m[4]}]++));
        ++count[skeys.back()];
    }
    for (const Intent& m : want) ++wcount[m.sort_key()];
    std::set<K> all;
    for (const auto& [k, n] : count) all.insert(k);
    for (const auto& [k, n] : wcount) all.insert(k);
    for (const K& k : all) {   // R-10
        const I64 a = count.count(k) != 0U ? count.at(k) : 0, b = wcount.count(k) != 0U ? wcount.at(k) : 0;
        if (a != b) {
            return "land_mark: " + subject(std::get<1>(k), std::get<0>(k), std::get<2>(k), event_kind(w, std::get<0>(k))) + " has " + d(a) +
                   " marks of kind " + d(std::get<1>(k));
        }
    }
    const std::vector<Row> wrows = rows_of(want);
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (skeys[i] != want[i].sort_key()) return "land_mark: rows out of order at m" + d(rows[i][0]);
        if (rows[i] != wrows[i]) return "land_mark: m" + d(rows[i][0]) + " has bad values";
    }
    return "";
}

// --- 13: the [land_marks] lines ----------------------------------------------------------------------------------------
inline I64 p50(std::vector<I64> xs) {
    if (xs.empty()) return 0;
    std::sort(xs.begin(), xs.end());
    return xs[(xs.size() - 1) / 2];
}
inline std::vector<std::string> land_mark_lines(const World& w, const std::vector<Row>& rows, const Tuning& t) {
    std::vector<int> src;
    for (const Row& m : rows) src.push_back(source_of_row(w, m));
    std::vector<I64> prad;
    I64 at_max = 0, region_all = 0, region6 = 0, region8 = 0, rmax = 0;
    std::array<I64, 9> by_kind{};
    std::array<I64, 16> by_source{};
    std::map<I64, std::set<I64>> marked;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const Row& m = rows[i];
        ++by_kind[sz(m[1])];
        ++by_source[sz(src[i])];
        rmax = std::max(rmax, m[5]);
        marked[m[7]].insert(m[1]);
        if (m[5] == 0) {
            ++region_all;
            region6 += m[1] == 6 ? 1 : 0;
            region8 += m[1] == 8 ? 1 : 0;
        } else {
            prad.push_back(m[5]);
            const std::string g = source_group(src[i]);
            if (!g.empty() && m[5] == t.at(g + "_max")) ++at_max;
        }
    }
    const auto has = [&](I64 e, I64 k) { return marked.count(e) != 0U && marked.at(e).count(k) != 0U; };
    I64 battles = 0, bm = 0, blights = 0, blm = 0, refuges = 0, rm = 0;
    std::map<I64, bool> m2;   // R-12
    for (const auto& [eid, e] : w.events) {
        if (is_battle(e.kind)) {
            ++battles;
            bm += has(eid, 1) ? 1 : 0;
        }
        if ((e.kind == 37 || e.kind == 13 || e.kind == 12) && e.value("dead") > 0) m2[e.settlement] = m2[e.settlement] || has(eid, 2);
        if (e.kind == 92) {
            ++blights;
            blm += has(eid, 8) ? 1 : 0;
        }
        if (e.kind == 42) {
            ++refuges;
            rm += has(eid, 7) ? 1 : 0;
        }
    }
    std::set<std::tuple<I64, I64, I64, I64>> site_rows;
    for (const Row& m : rows) site_rows.insert({m[7], m[3], m[4], m[1]});
    for (const auto& [sid, s] : w.sites) {
        if (s.kind != 7) continue;
        ++refuges;
        rm += site_rows.count({s.origin_event, s.x, s.y, 7}) != 0U || site_rows.count({s.origin_event, s.x, s.y, 8}) != 0U ? 1 : 0;
    }
    I64 m2m = 0;
    for (const auto& [s, v] : m2) m2m += v ? 1 : 0;
    const std::vector<U8> cov = coverage(w, rows);
    I64 land = 0, covered = 0;
    for (std::size_t c = 0; c < cov.size(); ++c) {
        if (w.region[c] > 0) {   // L-K2 (integration, replaces R-6): region layer > 0, lakes included
            ++land;
            covered += cov[c];
        }
    }
    const auto slash = [](const auto& arr, std::size_t from) {
        std::string s;
        for (std::size_t i = from; i < arr.size(); ++i) s += (i > from ? "/" : "") + d(arr[i]);
        return s;
    };
    const I64 np = static_cast<I64>(prad.size());
    return {"[land_marks]",
            "marks = " + d(static_cast<I64>(rows.size())),
            "by_kind = " + slash(by_kind, 1),
            "region_marks = " + d(region_all) + "/" + d(region6) + "/" + d(region8),
            "by_source = " + slash(by_source, 1),
            "radius_p50 = " + d(p50(prad)),
            "radius_max = " + d(rmax),
            "at_max_permille = " + d(np != 0 ? at_max * 1000 / np : 0),
            "battles_marked = " + d(bm) + "/" + d(battles),
            "plague_villages_marked = " + d(m2m) + "/" + d(static_cast<I64>(m2.size())),
            "blights_marked = " + d(blm) + "/" + d(blights),
            "refuges_marked = " + d(rm) + "/" + d(refuges),
            "covered_land_permille = " + d(land != 0 ? covered * 1000 / land : 0)};
}

// --- 17: invariants ------------------------------------------------------------------------------------------------------
inline std::vector<std::string> invariants(const World& w, const Tuning& t, const std::vector<Row>& rows) {
    std::vector<std::string> bad;
    const I64 N = w.N;
    std::map<std::pair<I64, I64>, std::vector<Row>> by;
    for (const Row& m : rows) by[{m[7], m[1]}].push_back(m);
    const auto at = [&](I64 e, I64 k) -> std::vector<Row> {
        const auto it = by.find({e, k});
        return it == by.end() ? std::vector<Row>{} : it->second;
    };
    for (const auto& [eid, e] : w.events) {
        const I64 k = e.kind;
        I64 need = 0;
        if (is_battle(k)) need = 1;
        else if ((k == 37 || k == 13 || k == 12) && e.value("dead") > 0) need = 2;
        else if (k == 11 && e.value("dead") > 0) need = 3;
        else if (k == 25) need = 4;
        else if ((k == 48 && e.value("dead") >= t.at("raid_min_dead")) || k == 49) need = 6;
        else if (k == 42) need = 7;
        else if (k == 92 || k == 96) need = 8;
        else if (k == 43 && (e.value("rule") == 7 || e.value("rule") == 8)) {
            const I64 kk = e.value("rule") == 7 ? 6 : 8;
            I64 n = 0;
            for (const Row& m : at(eid, kk)) n += m[5] == 0 ? 1 : 0;
            if (n != 1) bad.push_back("1: e" + d(eid) + " (43) has no single region mark");
            continue;
        }
        if (need != 0 && at(eid, need).size() != 1U) bad.push_back("1: e" + d(eid) + " (kind " + d(k) + ") has " + d(static_cast<I64>(at(eid, need).size())) + " marks");
    }
    const auto at_cell = [&](I64 e, I64 k, I64 x, I64 y) {
        for (const Row& m : at(e, k)) {
            if (m[3] == x && m[4] == y) return true;
        }
        return false;
    };
    for (const auto& [sid, s] : w.settlements) {
        if (s.ruined && !at_cell(s.ruin_event, 5, s.x, s.y)) bad.push_back("1: ruined t" + d(sid) + " has no ruin mark");
    }
    for (const auto& [sid, s] : w.sites) {
        if (s.kind == 7 && !at_cell(s.origin_event, 7, s.x, s.y) && !at_cell(s.origin_event, 8, s.x, s.y)) bad.push_back("1: kind-7 site s" + d(sid) + " has no mark");
    }
    for (const Holding& h : w.holdings) {
        if (!h.to && h.state == 4 && is_evil(w, h.artifact) && h.x >= 0 && h.y >= 0 && h.x < N && h.y < N && !at_cell(h.event, 8, h.x, h.y))
            bad.push_back("1: lost evil artifact a" + d(h.artifact) + " has no mark");
    }
    const Derived dd = derive(w, t);
    if (!dd.fatal.empty()) bad.push_back("fatal: " + dd.fatal);
    else if (dd.rows.size() != rows.size()) bad.push_back("1: " + d(static_cast<I64>(rows.size())) + " rows, " + d(static_cast<I64>(dd.rows.size())) + " intents");
    for (const Row& m : rows) {
        const auto e = w.events.find(m[7]);
        if (e == w.events.end() || !allowed(w, m[1], e->second.kind, m[7])) bad.push_back("2: m" + d(m[0]) + " event e" + d(m[7]));
        if (m[5] == 0) {
            const auto s = w.rseed.find(m[2]);
            if (s == w.rseed.end() || s->second != std::pair<I64, I64>{m[3], m[4]}) bad.push_back("2: region mark m" + d(m[0]) + " off its seed");
        } else if (!(m[5] >= 1 && m[5] <= MARK_RADIUS_MAX && m[3] >= 0 && m[4] >= 0 && m[3] < N && m[4] < N && w.region[sz(m[4] * N + m[3])] == m[2])) {
            bad.push_back("2: point mark m" + d(m[0]));
        }
        if (m[1] == 1) {
            const auto bf = w.battlefield.find(m[7]);
            if (bf == w.battlefield.end() || bf->second != std::pair<I64, I64>{m[3], m[4]}) bad.push_back("3: m" + d(m[0]) + " off its battlefield");
        }
    }
    const std::string p = land_mark_tables_problem(w, rows, t);
    if (!p.empty()) bad.push_back("4: " + p);
    return bad;
}

// --- 14.1, 15.1, 15.2: drawing ---------------------------------------------------------------------------------------------
inline I64 tint(I64 c, I64 t, I64 a) { return (c * (16 - a) + t * a + 8) / 16; }
inline const Row* shown_mark(const std::vector<Row>& rows, I64 x, I64 y, const std::vector<I64>& region_layer, I64 n, I64 year) {
    if (region_layer[sz(y * n + x)] == 0) return nullptr;   // R-5
    const auto rank = [](I64 k) { return static_cast<I64>(std::find(priority().begin(), priority().end(), k) - priority().begin()); };
    const Row* best = nullptr;
    for (int pass = 0; pass < 2 && best == nullptr; ++pass) {
        if (pass == 1 && (x + y) % 4 != 0) break;
        for (const Row& m : rows) {
            if (m[6] > year || (pass == 0) != (m[5] > 0) || !mark_covers(m, x, y, region_layer, n)) continue;
            // P6-06a 4: (priority, larger year, larger id), the youngest of a stack shown
            if (best == nullptr || std::tuple<I64, I64, I64>{rank(m[1]), -m[6], -m[0]} < std::tuple<I64, I64, I64>{rank((*best)[1]), -(*best)[6], -(*best)[0]})
                best = &m;
        }
    }
    return best;
}
// --- P6-06a r2 15.1: the shown marks with their edge ring, and the pixel rule ------------------------------------------------
using Rgb3 = std::array<U8, 3>;
inline I64 luma(const Rgb3& c) { return (77 * I64{c[0]} + 150 * I64{c[1]} + 29 * I64{c[2]}) / 256; }   // P4-03 r4 7.5
inline Rgb3 blend(const Rgb3& c, const Rgb3& t, I64 a) {
    return {static_cast<U8>(tint(c[0], t[0], a)), static_cast<U8>(tint(c[1], t[1], a)), static_cast<U8>(tint(c[2], t[2], a))};
}
// land_mark_pixel(base, kind, old, ring); the ring branch as written for any kind (reading R2-3)
inline Rgb3 land_mark_pixel(const Rgb3& base, I64 kind, bool old, bool ring) {
    const Rgb3 t = mark_colour(kind);
    if (!ring) return blend(base, t, kind == 8 ? (old ? MARK_TINT_CORRUPTED_OLD : MARK_TINT_CORRUPTED) : (old ? MARK_TINT_OLD : MARK_TINT));
    const Rgb3 p = blend(base, t, old ? MARK_RING_OLD : MARK_RING);
    const I64 dl = luma(p) - luma(base);
    if (dl >= MARK_RING_CONTRAST || -dl >= MARK_RING_CONTRAST) return p;
    Rgb3 q{};
    for (std::size_t i = 0; i < 3; ++i) q[i] = static_cast<U8>(luma(base) >= 128 ? I64{p[i]} * 8 / 16 : I64{p[i]} + (255 - I64{p[i]}) * 8 / 16);
    return q;
}
struct Shown {
    std::vector<I64> id;    // per cell, row-major; 0: none
    std::vector<U8> ring;   // 1 on a ring cell
};
// shown_land_marks(rows, region_layer, width, height, year): id is shown_mark's (4); ring as 15.1 (a point mark of
// radius 2 or more, not of kind 8, with a 4-neighbour on the map that its disc does not cover; off the map counts as
// covered)
inline Shown shown_land_marks(const std::vector<Row>& rows, const std::vector<I64>& region_layer, I64 width, I64 height, I64 year) {
    Shown s;
    s.id.assign(sz(width * height), 0);
    s.ring.assign(sz(width * height), 0);
    const auto disc = [](const Row& m, I64 x, I64 y) {
        const I64 dx = x - m[3], dy = y - m[4];
        return dx * dx + dy * dy <= m[5] * m[5];
    };
    for (I64 y = 0; y < height; ++y) {
        for (I64 x = 0; x < width; ++x) {
            const Row* m = shown_mark(rows, x, y, region_layer, width, year);
            if (m == nullptr) continue;
            const std::size_t c = sz(y * width + x);
            s.id[c] = (*m)[0];
            if ((*m)[5] < 2 || (*m)[1] == 8) continue;
            for (const auto& [nx, ny] : std::vector<std::pair<I64, I64>>{{x + 1, y}, {x - 1, y}, {x, y + 1}, {x, y - 1}}) {
                if (nx >= 0 && nx < width && ny >= 0 && ny < height && !disc(*m, nx, ny)) {
                    s.ring[c] = 1;
                    break;
                }
            }
        }
    }
    return s;
}
// 14.1 as P6-06a r2 15.1 draws it: every cell with a shown mark, ascending cell index, every pixel of its block becomes
// land_mark_pixel(pixel, kind, old, ring), read and written once
inline void draw_land_marks(std::vector<U8>& rgb, I64 width, I64 height, I64 k, const std::vector<Row>& rows, const std::vector<I64>& region_layer,
                            I64 year, bool on = true) {
    REQUIRE(rgb.size() == sz(3 * width * k * height * k));
    if (!on) return;
    const I64 W = width * k;
    const Shown s = shown_land_marks(rows, region_layer, width, height, year);
    std::map<I64, const Row*> by_id;
    for (const Row& m : rows) by_id[m[0]] = &m;
    for (I64 y = 0; y < height; ++y) {
        for (I64 x = 0; x < width; ++x) {
            const std::size_t c = sz(y * width + x);
            if (s.id[c] == 0) continue;
            const Row& m = *by_id.at(s.id[c]);
            const bool old = year - m[6] >= OLD_RUIN_YEARS;
            for (I64 py = y * k; py < (y + 1) * k; ++py) {
                for (I64 px = x * k; px < (x + 1) * k; ++px) {
                    const std::size_t at = sz((py * W + px) * 3);
                    const Rgb3 v = land_mark_pixel(Rgb3{rgb[at], rgb[at + 1], rgb[at + 2]}, m[1], old, s.ring[c] != 0);
                    for (std::size_t q = 0; q < 3; ++q) rgb[at + q] = v[q];
                }
            }
        }
    }
}
struct GRow {   // a derived site for the grouped drawing: id, kind, cell, origin year, burial settlement cell (or none)
    I64 id = 0, kind = 0, x = 0, y = 0, origin_year = 0;
    std::optional<std::pair<I64, I64>> burial;
};
struct Group {
    I64 seed = 0, cx = 0, cy = 0;
    std::vector<I64> members;
};
inline std::vector<Group> site_groups(std::vector<GRow> rows, I64 year, bool battlefields = true, bool tombs = true) {
    std::sort(rows.begin(), rows.end(), [](const GRow& a, const GRow& b) { return a.id < b.id; });
    std::vector<GRow> S;
    for (const GRow& r : rows) {
        if (r.origin_year <= year && ((r.kind == 11 && battlefields) || ((r.kind == 12 || r.kind == 14) && tombs))) S.push_back(r);
    }
    std::set<I64> grouped;
    std::vector<Group> out;
    for (const GRow& s : S) {
        if (grouped.count(s.id) != 0U) continue;
        std::vector<const GRow*> G;
        for (const GRow& t : S) {
            if (grouped.count(t.id) == 0U && std::max(std::abs(t.x - s.x), std::abs(t.y - s.y)) <= SITE_GROUP_RADIUS) G.push_back(&t);
        }
        if (static_cast<I64>(G.size()) < SITE_GROUP_MIN) continue;
        Group g{s.id, 0, 0, {}};
        I64 sx = 0, sy = 0;
        for (const GRow* t : G) {
            grouped.insert(t->id);
            g.members.push_back(t->id);
            sx += t->x;
            sy += t->y;
        }
        g.cx = sx / static_cast<I64>(G.size());
        g.cy = sy / static_cast<I64>(G.size());
        out.push_back(g);
    }
    return out;
}
inline p604_f::Glyph group_glyph() {
    p604_f::Glyph g;
    g.radius = 4;
    const I64 r = 4, n = 9;
    std::vector<int> c(sz(n * n), 0);
    for (I64 j = 0; j < n; ++j) {
        for (I64 i = 0; i < n; ++i) {
            const I64 ax = std::abs(i - r), ay = std::abs(j - r);
            c[sz(j * n + i)] = (std::max(ax, ay) == 3 || (ax == ay && ax <= 2)) ? 2 : 0;
        }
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
inline std::pair<I64, I64> burial_glyph_offset(std::pair<I64, I64> tomb, std::pair<I64, I64> settlement) {
    const I64 C = BURIAL_CLEAR, dx = tomb.first - settlement.first, dy = tomb.second - settlement.second;
    const I64 dd = std::max(std::abs(dx), std::abs(dy));
    if (dd >= C) return tomb;
    if (dd == 0) return {settlement.first - C, settlement.second + C};
    const auto q = [&](I64 v) { return (v > 0 ? 1 : v < 0 ? -1 : 0) * ((std::abs(v) * C + dd / 2) / dd); };
    return {settlement.first + q(dx), settlement.second + q(dy)};
}
inline void stamp(std::vector<U8>& rgb, I64 width, I64 height, I64 k, I64 cx, I64 cy, const p604_f::Glyph& g, std::array<U8, 3> fill) {
    const I64 W = width * k, n = 2 * g.radius + 1;
    for (I64 j = 0; j < n; ++j) {
        for (I64 i = 0; i < n; ++i) {
            const int c = g.cells[sz(j * n + i)];
            if (c == 0) continue;
            const I64 x = cx + i - g.radius, y = cy + j - g.radius;
            if (x < 0 || y < 0 || x >= width || y >= height) continue;
            const std::array<U8, 3> col = c == 1 ? std::array<U8, 3>{240, 240, 240} : c == 3 ? std::array<U8, 3>{0, 0, 0} : fill;
            for (I64 py = y * k; py < (y + 1) * k; ++py) {
                for (I64 px = x * k; px < (x + 1) * k; ++px) {
                    for (std::size_t q = 0; q < 3; ++q) rgb[sz((py * W + px) * 3) + q] = col[q];
                }
            }
        }
    }
}
inline std::array<U8, 3> site_fill(I64 kind) {
    return kind == 11 ? std::array<U8, 3>{170, 30, 30} : kind == 12 ? std::array<U8, 3>{112, 132, 82} : std::array<U8, 3>{165, 165, 175};
}
inline void draw_site_markers_grouped(std::vector<U8>& rgb, I64 width, I64 height, I64 k, std::vector<GRow> rows, I64 year, bool battlefields = true,
                                      bool tombs = true, bool grouped = true) {
    REQUIRE(rgb.size() == sz(3 * width * k * height * k));
    std::sort(rows.begin(), rows.end(), [](const GRow& a, const GRow& b) { return a.id < b.id; });
    std::set<I64> member;
    if (grouped) {
        const p604_f::Glyph gg = group_glyph();
        for (const Group& g : site_groups(rows, year, battlefields, tombs)) {
            bool battle = false;
            for (const I64 m : g.members) {
                member.insert(m);
                for (const GRow& r : rows) battle = battle || (r.id == m && r.kind == 11);
            }
            stamp(rgb, width, height, k, g.cx, g.cy, gg, battle ? site_fill(11) : site_fill(12));
        }
    }
    std::set<std::pair<I64, I64>> tomb_cells;
    for (const GRow& r : rows) {
        if (r.kind < 11 || r.kind > 14 || r.origin_year > year || member.count(r.id) != 0U) continue;
        if (r.kind == 13 && !tomb_cells.insert({r.x, r.y}).second) continue;
        if (r.kind == 11 && !battlefields) continue;
        if (r.kind != 11 && !tombs) continue;
        std::pair<I64, I64> at{r.x, r.y};
        if (r.kind == 13 && r.burial) at = burial_glyph_offset(at, *r.burial);
        stamp(rgb, width, height, k, at.first, at.second, p604_f::glyph(static_cast<int>(r.kind) + 17), site_fill(r.kind));
    }
}

// The reference's canvases (LM_* and GR_*).
inline constexpr I64 LM_W = 24, LM_H = 16, LM_BASE = 64, GR_W = 64, GR_H = 24;
inline const std::vector<I64>& lm_region() {
    static const std::vector<I64> v = [] {
        std::vector<I64> r;
        for (I64 y = 0; y < LM_H; ++y) {
            for (I64 x = 0; x < LM_W; ++x) r.push_back(y == LM_H - 1 ? 0 : x < 12 ? 1 : 2);
        }
        return r;
    }();
    return v;
}
inline const std::vector<Row>& lm_rows() {
    static const std::vector<Row> v = {{1, 7, 1, 4, 4, 3, 100, 1, 0},  {2, 1, 1, 5, 5, 2, 200, 2, 0},   {3, 6, 1, 6, 4, 1, 300, 3, 0},
                                       {4, 8, 2, 18, 6, 4, 0, 4, 0},   {5, 2, 2, 18, 14, 3, 100, 5, 0}, {6, 6, 2, 12, 0, 0, 50, 6, 0},
                                       {7, 5, 1, 2, 12, 2, 1700, 7, 0}, {8, 3, 1, 9, 9, 2, 100, 8, 0},  {9, 4, 1, 10, 9, 2, 100, 9, 0}};
    return v;
}
inline const std::vector<I64>& lm_years() {
    static const std::vector<I64> v = {0, 100, 300, 1600, 1700};
    return v;
}
inline std::vector<U8> lm_canvas(I64 year, I64 k = 1, bool on = true) {
    std::vector<U8> rgb(sz(3 * LM_W * k * LM_H * k), static_cast<U8>(LM_BASE));
    draw_land_marks(rgb, LM_W, LM_H, k, lm_rows(), lm_region(), year, on);
    return rgb;
}
inline const std::vector<GRow>& gr_rows() {
    using P = std::pair<I64, I64>;
    static const std::vector<GRow> v = {
        {1, 12, 2, 2, 0, {}},     {2, 12, 3, 3, 0, {}},     {3, 12, 4, 2, 0, {}},     {4, 14, 5, 4, 0, {}},     {5, 12, 6, 2, 0, {}},
        {6, 12, 7, 3, 0, {}},     {7, 11, 14, 2, 0, {}},    {8, 12, 15, 3, 0, {}},    {9, 12, 16, 2, 0, {}},    {10, 14, 17, 4, 0, {}},
        {11, 12, 18, 2, 0, {}},   {12, 12, 19, 3, 0, {}},   {13, 12, 21, 4, 0, {}},   {14, 12, 30, 12, 0, {}},  {15, 12, 31, 12, 0, {}},
        {16, 12, 32, 13, 0, {}},  {17, 12, 33, 12, 0, {}},  {18, 14, 34, 13, 0, {}},  {19, 12, 35, 12, 0, {}},  {20, 12, 36, 12, 0, {}},
        {21, 12, 37, 12, 0, {}},  {22, 12, 38, 13, 0, {}},  {23, 12, 39, 12, 0, {}},  {24, 14, 40, 12, 0, {}},  {25, 12, 41, 13, 0, {}},
        {26, 12, 42, 12, 0, {}},  {27, 13, 54, 12, 0, P{54, 12}}, {28, 13, 55, 13, 10, P{54, 12}}, {29, 13, 54, 21, 20, P{54, 12}},
        {30, 13, 44, 2, 30, P{54, 12}}, {31, 12, 2, 18, 0, {}}, {32, 12, 3, 18, 0, {}}, {33, 12, 4, 19, 0, {}}, {34, 12, 5, 18, 0, {}},
        {35, 12, 6, 19, 0, {}},   {36, 12, 7, 18, 0, {}},   {37, 12, 8, 20, 500, {}}};
    return v;
}
inline const std::vector<I64>& gr_years() {
    static const std::vector<I64> v = {0, 100, 500};
    return v;
}
inline std::vector<U8> gr_canvas(I64 year, I64 k = 1, bool battlefields = true, bool tombs = true, bool grouped = true) {
    std::vector<U8> rgb(sz(3 * GR_W * k * GR_H * k), 0);
    draw_site_markers_grouped(rgb, GR_W, GR_H, k, gr_rows(), year, battlefields, tombs, grouped);
    return rgb;
}
inline std::string sha(const std::vector<U8>& b) { return worldgen::sha256_hex(std::span<const U8>(b)); }

// --- table hash (the `hash --detail` convention) -----------------------------------------------------------------------
inline std::string table_hash(const std::vector<Row>& rows) { return p604_f::table_hash<9>(rows); }

// --- the hand-made grids ---------------------------------------------------------------------------------------------------
struct Grid {
    std::string name;
    World w;
    Tuning t;
    std::vector<Row> expect;
    std::string fatal;
};
inline std::vector<std::string> split(const std::string& s, char c) {
    std::vector<std::string> out;
    std::string cur;
    for (const char ch : s) {
        if (ch == c) {
            out.push_back(cur);
            cur.clear();
        } else {
            cur += ch;
        }
    }
    out.push_back(cur);
    return out;
}
inline std::vector<Grid> parse_grids(const std::string& path = grids_path()) {
    std::ifstream in(path);
    REQUIRE_MESSAGE(in.good(), "cannot read " << path);
    std::vector<Grid> out;
    for (std::string raw; std::getline(in, raw);) {
        std::string line = raw.substr(0, raw.find('#'));
        std::istringstream ls(line);
        std::vector<std::string> tok;
        for (std::string x; ls >> x;) tok.push_back(x);
        if (tok.empty()) continue;
        const std::string head = tok[0];
        std::map<std::string, std::string> kv;
        std::vector<Part> parts;
        for (std::size_t i = 1; i < tok.size(); ++i) {
            const auto eq = tok[i].find('=');
            if (eq == std::string::npos) continue;
            const std::string k = tok[i].substr(0, eq), v = tok[i].substr(eq + 1);
            if (k == "p") {
                const auto f = split(v, ':');
                parts.push_back(Part{static_cast<I64>(parts.size() + 1), f[0], std::stoll(f[1]), std::stoll(f[2])});
            } else {
                kv[k] = v;
            }
        }
        const auto opt = [&](const std::string& k) -> std::optional<I64> {
            const auto it = kv.find(k);
            if (it == kv.end() || it->second == "-") return std::nullopt;
            return std::stoll(it->second);
        };
        const auto num = [&](const std::string& k, I64 def = 0) { return kv.count(k) != 0U ? std::stoll(kv.at(k)) : def; };
        const auto xy = [&](const std::string& k) {
            const auto f = split(kv.at(k), ',');
            std::vector<I64> v;
            for (const auto& s : f) v.push_back(std::stoll(s));
            return v;
        };
        if (head == "canvas") break;   // P6-06a r2 15.6: the drawing canvases close the file (parse_canvases)
        if (head == "grid") {
            Grid g;
            g.name = tok[1];
            g.w.N = num("N");
            g.w.E = num("E");
            g.w.has_history = true;
            g.w.stages = {"elevation", "history", "routes", "sites", "marks"};
            g.w.region.assign(sz(g.w.N * g.w.N), 0);
            g.w.water.assign(sz(g.w.N * g.w.N), 0);
            g.t = kv.count("tuning") != 0U && kv.at("tuning") == "small" ? small_tuning() : shipped_tuning();
            out.push_back(g);
            continue;
        }
        REQUIRE(!out.empty());
        Grid& g = out.back();
        World& w = g.w;
        const I64 N = w.N;
        if (head == "set") {
            for (const auto& [k, v] : kv) g.t[k] = std::stoll(v);
        } else if (head == "region") {
            const auto r = xy("rect");
            for (I64 y = r[1]; y <= r[3]; ++y) {
                for (I64 x = r[0]; x <= r[2]; ++x) w.region[sz(y * N + x)] = std::stoll(tok[1]);
            }
            const auto s = xy("seed");
            w.rseed[std::stoll(tok[1])] = {s[0], s[1]};
        } else if (head == "water") {
            const auto f = split(tok[1], ',');
            for (I64 y = std::stoll(f[1]); y <= std::stoll(f[3]); ++y) {
                for (I64 x = std::stoll(f[0]); x <= std::stoll(f[2]); ++x) w.water[sz(y * N + x)] = 1;
            }
        } else if (head == "settlement") {
            I64 peak = num("pop");
            if (kv.count("census") != 0U) {
                peak = 0;
                for (const auto& c : split(kv.at("census"), ';')) peak = std::max(peak, static_cast<I64>(std::stoll(c)));
            }
            w.settlements[std::stoll(tok[1])] = Settlement{num("x"), num("y"), opt("ruined"), num("ruin_event"), peak};
        } else if (head == "site") {
            w.sites[std::stoll(tok[1])] = Site{num("kind"), num("x"), num("y"), num("oy"), num("oe"), opt("ended")};
        } else if (head == "mkind") {
            w.might[std::stoll(tok[1])] = num("might");
        } else if (head == "monster") {
            w.monster_kind[std::stoll(tok[1])] = num("kind");
        } else if (head == "god") {
            w.god_camp[std::stoll(tok[1])] = num("camp");
        } else if (head == "artifact") {
            w.artifact_god[std::stoll(tok[1])] = num("god");
        } else if (head == "holding") {
            w.holdings.push_back(Holding{num("a"), num("seq"), num("from"), opt("to"), num("state"), num("x"), num("y"), num("event")});
        } else if (head == "battlefield") {
            w.battlefield[std::stoll(tok[1])] = {num("x"), num("y")};
        } else if (head == "event") {
            Event e;
            e.id = std::stoll(tok[1]);
            e.year = num("year");
            e.end = num("end", e.year);
            e.kind = num("kind");
            e.region = num("region");
            e.settlement = num("settlement");
            e.parts = parts;
            for (const auto& [k, v] : kv) {
                if (k.rfind("v.", 0) == 0) e.values[k.substr(2)] = std::stoll(v);
            }
            if (kv.count("causes") != 0U) {
                for (const auto& c : split(kv.at("causes"), ';')) e.causes.push_back(std::stoll(c));
                std::sort(e.causes.begin(), e.causes.end());
            }
            w.events[e.id] = e;
        } else if (head == "expect") {
            Row r{};
            for (std::size_t i = 0; i < 9; ++i) r[i] = std::stoll(tok[i + 1]);
            g.expect.push_back(r);
        } else if (head == "fatal") {
            g.fatal = line.substr(line.find(' ') + 1);
            while (!g.fatal.empty() && g.fatal.back() == ' ') g.fatal.pop_back();
        } else {
            FAIL("unknown grid line: " << line);
        }
    }
    return out;
}

// --- P6-06a r2 15.6: the mark canvases at the end of grids.txt (format at the file's head) --------------------------------
struct MarkCanvas {
    std::string name;
    I64 W = 0, H = 0, year = 0;
    std::vector<I64> region;
    std::vector<Rgb3> base;
    std::vector<Row> rows;
    std::optional<std::set<std::pair<I64, I64>>> ring;
    std::optional<I64> ringcount;
    std::vector<std::pair<std::pair<I64, I64>, I64>> shown;
    std::vector<std::pair<std::pair<I64, I64>, Rgb3>> pixel;
};
inline std::vector<MarkCanvas> parse_canvases(const std::string& path = grids_path()) {
    std::ifstream in(path);
    REQUIRE_MESSAGE(in.good(), "cannot read " << path);
    std::vector<MarkCanvas> out;
    const auto pair_of = [](const std::string& t) {
        const auto f = split(t, ',');
        return std::pair<I64, I64>{std::stoll(f[0]), std::stoll(f[1])};
    };
    const auto rgb_of = [](const std::string& t) {
        const auto f = split(t, ',');
        return Rgb3{static_cast<U8>(std::stoll(f[0])), static_cast<U8>(std::stoll(f[1])), static_cast<U8>(std::stoll(f[2]))};
    };
    for (std::string raw; std::getline(in, raw);) {
        std::istringstream ls(raw.substr(0, raw.find('#')));
        std::vector<std::string> tok;
        for (std::string x; ls >> x;) tok.push_back(x);
        if (tok.empty()) continue;
        std::map<std::string, std::string> kv;
        for (std::size_t i = 1; i < tok.size(); ++i) {
            const auto eq = tok[i].find('=');
            if (eq != std::string::npos) kv[tok[i].substr(0, eq)] = tok[i].substr(eq + 1);
        }
        const std::string& head = tok[0];
        if (head == "canvas") {
            MarkCanvas c;
            c.name = tok[1];
            c.W = std::stoll(kv.at("W"));
            c.H = std::stoll(kv.at("H"));
            c.year = std::stoll(kv.at("year"));
            c.region.assign(sz(c.W * c.H), 1);
            c.base.assign(sz(c.W * c.H), rgb_of(kv.at("base")));
            out.push_back(c);
            continue;
        }
        if (out.empty()) continue;   // the grids before the first canvas
        MarkCanvas& c = out.back();
        if (head == "sea" || head == "colour") {
            const auto f = split(tok[1], ',');
            for (I64 y = std::stoll(f[1]); y <= std::stoll(f[3]); ++y) {
                for (I64 x = std::stoll(f[0]); x <= std::stoll(f[2]); ++x) {
                    if (head == "sea") {
                        c.region[sz(y * c.W + x)] = 0;
                    } else {
                        c.base[sz(y * c.W + x)] = rgb_of(tok[2]);
                    }
                }
            }
        } else if (head == "mark") {
            const I64 id = std::stoll(tok[1]);
            c.rows.push_back(Row{id, std::stoll(kv.at("kind")), kv.count("region") != 0U ? std::stoll(kv.at("region")) : 1, std::stoll(kv.at("x")),
                                 std::stoll(kv.at("y")), std::stoll(kv.at("radius")), std::stoll(kv.at("year")), id, 0});
        } else if (head == "ring") {
            if (!c.ring) c.ring.emplace();
            for (std::size_t i = 1; i < tok.size(); ++i) c.ring->insert(pair_of(tok[i]));
        } else if (head == "ringcount") {
            c.ringcount = std::stoll(tok[1]);
        } else if (head == "shown") {
            c.shown.emplace_back(pair_of(tok[1]), std::stoll(tok[2]));
        } else if (head == "pixel") {
            c.pixel.emplace_back(pair_of(tok[1]), rgb_of(tok[2]));
        } else {
            FAIL("grids.txt: unknown canvas line " << raw);
        }
    }
    return out;
}
// The canvas's base colours at scale k (the buffer draw_land_marks draws on).
inline std::vector<U8> canvas_base(const MarkCanvas& c, I64 k) {
    std::vector<U8> rgb(sz(3 * c.W * k * c.H * k), 0);
    for (I64 y = 0; y < c.H * k; ++y) {
        for (I64 x = 0; x < c.W * k; ++x) {
            const Rgb3& b = c.base[sz((y / k) * c.W + x / k)];
            for (std::size_t q = 0; q < 3; ++q) rgb[sz((y * c.W * k + x) * 3) + q] = b[q];
        }
    }
    return rgb;
}
inline std::vector<U8> canvas_buffer(const MarkCanvas& c, I64 k) {
    std::vector<U8> rgb = canvas_base(c, k);
    draw_land_marks(rgb, c.W, c.H, k, c.rows, c.region, c.year);
    return rgb;
}
// The golden's `canvas <name> ...` lines (p6_05_land_marks_reference.canvas_lines).
inline std::vector<std::string> canvas_lines(const std::vector<MarkCanvas>& cs) {
    std::vector<std::string> L;
    for (const MarkCanvas& c : cs) {
        const Shown s = shown_land_marks(c.rows, c.region, c.W, c.H, c.year);
        I64 n = 0;
        for (const U8 v : s.ring) n += v;
        std::string ids;
        for (std::size_t i = 0; i < s.id.size(); ++i) ids += (i ? " " : "") + d(s.id[i]);
        L.push_back("canvas " + c.name + " rings " + d(n) + " " + sha(s.ring));
        L.push_back("canvas " + c.name + " shown " + sha(std::vector<U8>(ids.begin(), ids.end())));
        L.push_back("canvas " + c.name + " scale 1 " + sha(canvas_buffer(c, 1)));
        L.push_back("canvas " + c.name + " scale 2 " + sha(canvas_buffer(c, 2)));
    }
    return L;
}

inline std::string row_text(const Row& r) {
    std::string s;
    for (std::size_t i = 0; i < r.size(); ++i) s += (i ? " " : "") + d(r[i]);
    return s;
}
// P6-06a 9: the grids of P6-06a (in its golden, p6-06a-ferries.txt) and the P6-05 ones (p6-05-marks.txt).
inline bool is_p606a_grid(const std::string& name) { return name == "raid-dead" || name == "refuge-years" || name == "stack"; }
inline std::vector<std::string> grid_lines(const std::vector<Grid>& grids, bool p606a = false) {
    std::vector<std::string> L;
    for (const Grid& g : grids) {
        if (is_p606a_grid(g.name) != p606a) continue;
        const Derived dd = derive(g.w, g.t);
        if (!dd.fatal.empty()) {
            L.push_back("grid " + g.name + " fatal " + dd.fatal);
            continue;
        }
        for (const Row& r : dd.rows) L.push_back("grid " + g.name + " row " + row_text(r) + " source " + d(source_of_row(g.w, r)));
        const auto rep = land_mark_lines(g.w, dd.rows, g.t);
        for (std::size_t i = 1; i < rep.size(); ++i) L.push_back("grid " + g.name + " report " + rep[i]);
        L.push_back("grid " + g.name + " table " + table_hash(dd.rows));
    }
    return L;
}
struct Corruption {
    std::string name;
    std::vector<Row> rows;
    std::optional<std::vector<std::string>> stages;
};
inline std::vector<Corruption> corruptions(const World& w, const std::vector<Row>& rows) {
    std::vector<Corruption> out;
    if (rows.empty()) return out;
    const auto mod = [&](std::size_t i, std::size_t col, I64 v) {
        std::vector<Row> c = rows;
        c[i][col] = v;
        return c;
    };
    std::vector<std::string> st;
    for (const auto& s : w.stages) {
        if (s != "marks") st.push_back(s);
    }
    out.push_back({"L0-no-marks", rows, st});
    {
        std::vector<Row> c(rows.begin(), rows.end() - 1);
        Row last = rows.back();
        last[0] += 1;
        c.push_back(last);
        out.push_back({"L1-gap", c, {}});
    }
    out.push_back({"L2-kind", mod(0, 1, 9), {}});
    out.push_back({"L2-radius", mod(0, 5, MARK_RADIUS_MAX + 1), {}});
    out.push_back({"L2-strength", mod(0, 8, -1), {}});
    out.push_back({"L2-x", mod(0, 3, w.N), {}});
    out.push_back({"L2-region", mod(0, 2, w.rseed.rbegin()->first + 1), {}});
    out.push_back({"L3-event", mod(0, 7, w.events.rbegin()->first + 1), {}});
    out.push_back({"L3-year", mod(0, 6, rows[0][6] + 1), {}});
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i][1] == 1) {
            out.push_back({"L3-kind", mod(i, 1, 2), {}});
            break;
        }
    }
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i][5] > 0) {
            out.push_back({"L4-radius0", mod(i, 5, 0), {}});
            break;
        }
    }
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i][5] == 0) {
            out.push_back({"L4-seed", mod(i, 3, (rows[i][3] + 1) % w.N), {}});
            break;
        }
    }
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i][5] >= 1 && rows[i][5] < MARK_RADIUS_MAX) {
            out.push_back({"L5-radius", mod(i, 5, rows[i][5] + 1), {}});
            break;
        }
    }
    out.push_back({"L5-strength", mod(0, 8, rows[0][8] + 1), {}});
    {
        std::vector<Row> c;
        for (std::size_t i = 1; i < rows.size(); ++i) {
            Row r = rows[i];
            r[0] = static_cast<I64>(i);
            c.push_back(r);
        }
        out.push_back({"L5-missing", c, {}});
    }
    for (std::size_t i = 0; i + 1 < rows.size(); ++i) {
        if (!std::equal(rows[i].begin() + 1, rows[i].end(), rows[i + 1].begin() + 1)) {
            std::vector<Row> c = rows;
            for (std::size_t col = 1; col < 9; ++col) std::swap(c[i][col], c[i + 1][col]);
            out.push_back({"L5-swap", c, {}});
            break;
        }
    }
    return out;
}
inline std::vector<std::string> reader_lines(const std::vector<Grid>& grids, bool p606a = false) {
    std::vector<std::string> L;
    for (const Grid& g : grids) {
        if (is_p606a_grid(g.name) != p606a) continue;
        const Derived dd = derive(g.w, g.t);
        if (!dd.fatal.empty()) continue;
        for (const Corruption& c : corruptions(g.w, dd.rows)) {
            World w = g.w;
            if (c.stages) w.stages = *c.stages;
            L.push_back("reader " + g.name + " " + c.name + " " + land_mark_tables_problem(w, c.rows, g.t));
        }
        World w = g.w;
        w.has_history = false;
        L.push_back("reader " + g.name + " L0-no-history " + land_mark_tables_problem(w, dd.rows, g.t));
    }
    return L;
}

// --- the golden's line makers (the reference's data_lines, vector_lines, drawing_lines) ------------------------------------
inline std::vector<std::string> data_lines() {
    std::vector<std::string> L;
    const Tuning t = shipped_tuning();
    L.push_back("data shipped " + std::string(tuning_messages(t).empty() ? "ok" : "bad"));
    L.push_back("data small " + std::string(tuning_messages(small_tuning()).empty() ? "ok" : "bad"));
    for (const std::string& g : groups()) {
        Tuning u = t;
        u[g + "_base"] = t.at(g + "_max") + 1;
        L.push_back("data radii " + g + " " + marks_radii(u));
    }
    {
        Tuning u = t;
        u["blight_radius_1"] = 51;
        L.push_back("data radii blight12 " + marks_radii(u));
    }
    {
        Tuning u = t;
        u["blight_radius_2"] = 81;
        L.push_back("data radii blight23 " + marks_radii(u));
    }
    {
        Tuning u = t;
        for (const std::string& g : groups()) {
            u[g + "_base"] = 64;
            u[g + "_max"] = 1;
        }
        u["blight_radius_1"] = 100;
        u["blight_radius_2"] = 90;
        u["blight_radius_3"] = 80;
        L.push_back("data radii all " + marks_radii(u));
    }
    for (const Field& f : fields()) {
        for (const I64 v : {f.hi + 1, f.lo - 1}) {
            Tuning u = t;
            u[f.name] = v;
            L.push_back("data bound " + f.name + " " + tuning_messages(u).at(0));
        }
    }
    return L;
}
inline std::vector<std::string> vector_lines() {
    std::vector<std::string> L;
    for (const I64 n : std::vector<I64>{0, 1, 2, 3, 4, 8, 9, 15, 16, 24, 25, 99, 100, 1000000000000LL, I64{1} << 62, (I64{1} << 62) + 1, INT64_MAX})
        L.push_back("isqrt " + d(n) + " " + d(isqrt(n)));
    for (const auto& [tag, t] : std::vector<std::pair<std::string, Tuning>>{{"shipped", shipped_tuning()}, {"small", small_tuning()}}) {
        for (const std::string& g : groups()) {
            const I64 b = t.at(g + "_base"), u = t.at(g + "_unit"), mx = t.at(g + "_max");
            const I64 need = (mx - b) * (mx - b) * u;
            std::set<I64> ss{0, 1, std::max<I64>(0, u - 1), u, std::max<I64>(0, need - 1), need, 1000000000};
            for (const I64 s : ss) L.push_back("radius " + tag + " " + g + " " + d(s) + " " + d(rad(t, g, s)));
        }
    }
    for (const auto& [tag, t] : std::vector<std::pair<std::string, Tuning>>{{"shipped", shipped_tuning()}, {"small", small_tuning()}}) {
        for (I64 s = 1; s <= 3; ++s) L.push_back("blight " + tag + " " + d(s) + " " + d(blight_radius(t, s, 0)));
    }
    const Tuning t = shipped_tuning();
    L.push_back("example battle 1000 " + d(rad(t, "battle", 1000)));
    L.push_back("example battle 9000 " + d(rad(t, "battle", 9000)));
    L.push_back("example blight 2 " + d(blight_radius(t, 2, 0)));
    std::vector<std::tuple<I64, I64, I64>> o{{7, 8, 3}, {7, 8, 1}, {5, 5, 9}, {5, 5, 2}, {7, 2, 0}, {3, 1, 0}, {7, 8, 2}, {5, 1, 0}};
    std::sort(o.begin(), o.end());
    for (std::size_t i = 0; i < o.size(); ++i)
        L.push_back("order " + d(static_cast<I64>(i + 1)) + " " + d(std::get<0>(o[i])) + " " + d(std::get<1>(o[i])) + " " + d(std::get<2>(o[i])));
    return L;
}
inline std::vector<std::string> drawing_lines() {
    std::vector<std::string> L;
    const p604_f::Glyph g = group_glyph();
    L.push_back("glyph 32 radius " + d(g.radius));
    int c1 = 0, c2 = 0, c3 = 0;
    for (I64 j = 0; j < 9; ++j) {
        std::string s;
        for (I64 i = 0; i < 9; ++i) s += ".hFK"[g.cells[sz(j * 9 + i)]];
        L.push_back("glyph 32 row " + s);
    }
    for (const int c : g.cells) {
        c1 += c == 1;
        c2 += c == 2;
        c3 += c == 3;
    }
    L.push_back("glyph 32 counts " + d(c1) + " " + d(c2) + " " + d(c3));
    L.push_back("burial r_s " + d(BURIAL_CLEAR - 4) + " clear " + d(BURIAL_CLEAR));
    const I64 C = BURIAL_CLEAR;
    for (const auto& tb : std::vector<std::pair<I64, I64>>{{50, 50}, {51, 50}, {50, 51}, {51, 51}, {50 + C - 1, 50}, {50 - C + 1, 52}, {50 + C, 50},
                                                           {50 + C, 50 + C}, {53, 47}, {49, 52}}) {
        const auto o = burial_glyph_offset(tb, {50, 50});
        L.push_back("burial " + d(tb.first) + " " + d(tb.second) + " " + d(o.first) + " " + d(o.second));
    }
    for (const I64 y : lm_years()) L.push_back("landmarks canvas " + d(y) + " scale 1 " + sha(lm_canvas(y)));
    L.push_back("landmarks canvas 1600 scale 3 " + sha(lm_canvas(1600, 3)));
    L.push_back("landmarks canvas 1600 off " + sha(lm_canvas(1600, 1, false)));
    for (const auto& [x, y] : std::vector<std::pair<I64, I64>>{{5, 5}, {4, 4}, {6, 4}, {3, 4}, {18, 6}, {18, 14}, {18, 15}, {13, 3}, {14, 3}, {9, 9}, {2, 12}, {0, 0}}) {
        for (const I64 year : {100, 1600, 1700}) {
            const Row* m = shown_mark(lm_rows(), x, y, lm_region(), LM_W, year);
            L.push_back("landmarks shown " + d(x) + " " + d(y) + " " + d(year) + " " + (m == nullptr ? std::string("-") : "m" + d((*m)[0])));
        }
    }
    for (const I64 y : gr_years()) {
        for (const Group& gp : site_groups(gr_rows(), y)) {
            std::string ms;
            for (std::size_t i = 0; i < gp.members.size(); ++i) ms += (i ? "," : "") + d(gp.members[i]);
            L.push_back("groups " + d(y) + " seed " + d(gp.seed) + " centre " + d(gp.cx) + " " + d(gp.cy) + " members " + ms);
        }
        L.push_back("groups canvas " + d(y) + " scale 1 " + sha(gr_canvas(y)));
    }
    L.push_back("groups canvas 500 scale 2 " + sha(gr_canvas(500, 2)));
    L.push_back("groups canvas 500 nobattlefields " + sha(gr_canvas(500, 1, false, true)));
    L.push_back("groups canvas 500 notombs " + sha(gr_canvas(500, 1, true, false)));
    L.push_back("groups canvas 500 ungrouped " + sha(gr_canvas(500, 1, true, true, false)));
    return L;
}
inline std::vector<std::string> world_lines(const std::string& name, World w, const Tuning& t) {
    if (!w.has_stage("marks")) w.stages.push_back("marks");
    const Derived dd = derive(w, t);
    REQUIRE_MESSAGE(dd.fatal.empty(), dd.fatal);
    std::vector<std::string> out = {"case " + name + " rows " + d(static_cast<I64>(dd.rows.size())), "case " + name + " table land_mark " + table_hash(dd.rows)};
    const auto rep = land_mark_lines(w, dd.rows, t);
    for (std::size_t i = 1; i < rep.size(); ++i) out.push_back("case " + name + " " + rep[i]);
    return out;
}
inline std::vector<std::string> golden_lines() {
    std::ifstream in(golden_path());
    REQUIRE_MESSAGE(in.good(), "cannot read " << golden_path());
    std::vector<std::string> L;
    for (std::string l; std::getline(in, l);) {
        if (!l.empty() && l[0] != '#') L.push_back(l);
    }
    return L;
}
inline std::vector<std::string> golden_with(const std::string& prefix) {
    std::vector<std::string> out;
    for (const std::string& l : golden_lines()) {
        if (l.rfind(prefix, 0) == 0) out.push_back(l);
    }
    return out;
}
inline std::vector<std::string> with_prefix(const std::vector<std::string>& lines, const std::string& prefix) {
    std::vector<std::string> out;
    for (const std::string& l : lines) {
        if (l.rfind(prefix, 0) == 0) out.push_back(l);
    }
    return out;
}

}  // namespace p605_f
