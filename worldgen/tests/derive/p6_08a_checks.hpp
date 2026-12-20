#pragma once

// P6-08a creatures of place and land moods (docs/specs/p6-08a-creatures-of-place.md r1): the checks that need no new
// API (namespace p608a_f). They read a world file through worldgen::db::WorldReader only:
//   - the golden file worldgen/tests/golden/p6-08a-creatures.txt (written by p6_08a_creatures_reference.py) and the
//     identity golden p6-08a-identity.txt;
//   - the table hash of the reference (rows joined by `|`, NULL for a null, one LF per row; `creature_kind_numeric`
//     without name, plural and noun);
//   - the cover rule of 4.7 (mood_covers, mood_core_covers) and the holding rule of 4.1, ported for the unit tests;
//   - the stored-row checks LD1 to LD4 and the invariants 1 and 3 to 6 of 20 (without recomputing the passes: that is
//     the golden's and the reference's `check-world`).
// The meta key lists follow the reading T-1/T-2 of docs/reviews/p6-08a-tests-notes.md: 26 + 2 moods keys and 25 + 4
// creatures keys (the spec's counts 30 and 31 do not match its own field tables).

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_03_checks.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/db/reader.hpp"

namespace p608a_f {

using I64 = std::int64_t;
using Cells = std::vector<worldgen::db::ColumnValue>;
using Rows = std::vector<Cells>;
namespace dt = p603_f::detail;

inline std::string d(I64 x) { return std::to_string(x); }
inline std::string source_path(const std::string& rel) { return std::string(UNMAPPED_TEST_SOURCE_ROOT) + "/" + rel; }
inline std::vector<std::string> file_lines(const std::string& path, bool keep_comments = false) {
    std::ifstream in(path, std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "cannot read " << path);
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        if (!keep_comments && (l.empty() || l[0] == '#')) continue;
        out.push_back(l);
    }
    return out;
}
inline const std::vector<std::string>& golden_lines() {
    static const std::vector<std::string> g = file_lines(source_path("worldgen/tests/golden/p6-08a-creatures.txt"));
    return g;
}
inline std::vector<std::string> golden_with(const std::string& prefix) {
    std::vector<std::string> out;
    for (const std::string& l : golden_lines()) {
        if (l.rfind(prefix, 0) == 0) out.push_back(l);
    }
    return out;
}
inline std::vector<std::string> words(const std::string& l) {
    std::istringstream in(l);
    std::vector<std::string> w;
    for (std::string x; in >> x;) w.push_back(x);
    return w;
}
inline const std::vector<std::string>& identity_golden_lines() {
    static const std::vector<std::string> g = file_lines(source_path("worldgen/tests/golden/p6-08a-identity.txt"));
    return g;
}

// --- codes (4.1, 9, 10.1, 13.2) ------------------------------------------------------------------------------------------
inline const std::vector<std::string>& mood_words() { static const std::vector<std::string> v = {"", "corrupted", "enchanted", "hallowed"}; return v; }
inline const std::vector<std::string>& source_words() {
    static const std::vector<std::string> v = {"", "blight", "horror's land", "dark sanctum", "hold lost", "cursed relic", "cursed relic at rest",
                                               "restless dead", "fae wood", "fae town", "fae refuge", "tower", "relic at rest", "ring", "grove",
                                               "spring", "sacred shrine", "old temple", "blessing"};
    return v;
}
inline int source_mood(int s) { return s <= 7 ? 1 : s <= 15 ? 2 : 3; }
inline const std::vector<std::string>& nature_words() {
    static const std::vector<std::string> v = {"", "beast", "monster", "undead", "spirit", "fey", "construct", "warped", "holy"};
    return v;
}
inline const std::vector<std::string>& temper_words() { static const std::vector<std::string> v = {"", "hostile", "wary", "friendly"}; return v; }
inline const std::vector<std::string>& anchor_words() {
    static const std::vector<std::string> v = {"", "battlefield", "barrow", "tomb", "fortress", "mine", "lair", "den", "temple", "shrine",
                                               "sanctum", "tower", "relic", "wild", "crossing"};
    return v;
}
inline const std::vector<std::string>& role_words() { static const std::vector<std::string> v = {"", "tenant", "successor", "haunt", "wild", "crossing"}; return v; }

inline const std::vector<std::string>& moods_fields() {
    static const std::vector<std::string> v = {"blight_core_permille_1", "blight_core_permille_2", "blight_core_permille_3", "relic_rest_radius",
                                               "restless_radius", "fae_wood_years", "fae_wood_cells", "fae_town_years", "fae_town_base",
                                               "fae_town_unit", "fae_town_max", "fae_refuge", "tower_radius", "relic_fair_radius", "focus_cells",
                                               "focus_max", "focus_gap_cells", "focus_radius", "grove_timber_min", "ring_rise_mm", "shrine_radius",
                                               "temple_years", "temple_base", "temple_unit", "temple_max", "bless_radius"};
    return v;
}
inline const std::vector<std::string>& creatures_fields() {
    static const std::vector<std::string> v = {"patch_cells", "town_clear_cells", "kind_gap_cells", "fill_battlefield", "fill_barrow", "fill_tomb",
                                               "fill_fortress", "fill_mine", "fill_lair", "fill_den", "fill_temple", "fill_shrine", "fill_sanctum",
                                               "fill_tower", "fill_crossing", "fill_wild", "successor_permille", "prize_fit_permille",
                                               "new_kind_permille", "river_class_min", "lake_cells_min", "bridge_river_class", "floor_places",
                                               "floor_kinds", "floor_gentle"};
    return v;
}
inline std::vector<std::string> moods_meta_keys() {
    std::vector<std::string> k;
    for (const auto& f : moods_fields()) k.push_back("moods." + f);
    k.push_back("moods.foci_short");
    k.push_back("moods.bless_unplaced");
    std::sort(k.begin(), k.end());
    return k;
}
inline std::vector<std::string> creatures_meta_keys() {
    std::vector<std::string> k;
    for (const auto& f : creatures_fields()) k.push_back("creatures." + f);
    for (const char* x : {"floor_added", "floor_short_places", "floor_short_kinds", "floor_short_gentle"}) k.push_back(std::string("creatures.") + x);
    std::sort(k.begin(), k.end());
    return k;
}
// A derive tuning file (`name = int` lines under one table), as a map.
inline std::map<std::string, I64> read_ints(const std::string& path) {
    std::map<std::string, I64> out;
    for (const std::string& l : file_lines(path)) {
        const auto eq = l.find('=');
        if (l[0] == '[' || eq == std::string::npos) continue;
        std::string k = l.substr(0, eq), v = l.substr(eq + 1);
        k.erase(k.find_last_not_of(' ') + 1);
        v.erase(0, v.find_first_not_of(' '));
        out[k] = std::stoll(v);
    }
    return out;
}

// --- table hash of the reference --------------------------------------------------------------------------------------------
inline std::string cell_text(const worldgen::db::ColumnValue& c) {
    if (c.type == worldgen::db::ValueType::null) return "NULL";
    if (c.type == worldgen::db::ValueType::integer) return d(c.integer);
    return c.bytes;
}
inline std::string table_hash(const Rows& rows, const std::vector<std::size_t>& skip = {}) {
    std::string text;
    for (const Cells& r : rows) {
        bool first = true;
        for (std::size_t k = 0; k < r.size(); ++k) {
            if (std::find(skip.begin(), skip.end(), k) != skip.end()) continue;
            text += (first ? "" : "|") + cell_text(r[k]);
            first = false;
        }
        text += "\n";
    }
    return worldgen::sha256_hex(std::string_view(text));
}
inline Rows table(const worldgen::db::WorldReader& r, const char* name) {
    if (!dt::has_table(r, name)) return {};
    return dt::rows(r, name);
}
// The golden's four table lines of a world file: `<table> <rows> <hash>` (land_mood, creature_kind_numeric, creature_rule,
// creature_place).
inline std::vector<std::string> table_lines(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    const auto& r = opened.value();
    std::vector<std::string> out;
    const Rows lm = table(r, "land_mood"), ck = table(r, "creature_kind"), cr = table(r, "creature_rule"), cp = table(r, "creature_place");
    out.push_back("land_mood " + d(static_cast<I64>(lm.size())) + " " + table_hash(lm));
    out.push_back("creature_kind_numeric " + d(static_cast<I64>(ck.size())) + " " + table_hash(ck, {2, 3, 4}));
    out.push_back("creature_rule " + d(static_cast<I64>(cr.size())) + " " + table_hash(cr));
    out.push_back("creature_place " + d(static_cast<I64>(cp.size())) + " " + table_hash(cp));
    return out;
}

// --- 4.1, 4.7: holding and cover --------------------------------------------------------------------------------------------
struct MoodRow {   // land_mood in DDL order
    I64 id = 0;
    int mood = 0, source = 0;
    I64 parent = 0, region = 0, x = 0, y = 0, radius = 0, core = 0;
    int ground = 0;
    I64 from_year = 0;
    std::optional<I64> to_year;
    I64 event = 0, cause = 0, strength = 0;
};
inline MoodRow mood_row(const Cells& c) {
    MoodRow m;
    m.id = dt::I(c, 0);
    m.mood = static_cast<int>(dt::I(c, 1));
    m.source = static_cast<int>(dt::I(c, 2));
    m.parent = dt::I(c, 3);
    m.region = dt::I(c, 4);
    m.x = dt::I(c, 5);
    m.y = dt::I(c, 6);
    m.radius = dt::I(c, 7);
    m.core = dt::I(c, 8);
    m.ground = static_cast<int>(dt::I(c, 9));
    m.from_year = dt::I(c, 10);
    m.to_year = dt::On(c, 11);
    m.event = dt::I(c, 12);
    m.cause = dt::I(c, 13);
    m.strength = dt::I(c, 14);
    return m;
}
inline bool holds(const MoodRow& m, I64 year) { return m.from_year <= year && (!m.to_year || year < *m.to_year); }
inline bool covers(const MoodRow& m, I64 x, I64 y, const std::vector<I64>& region, const std::vector<I64>& woodland, I64 n) {
    if (x < 0 || y < 0 || x >= n || y >= n) return false;
    const auto i = static_cast<std::size_t>(y * n + x);
    if (m.radius == 0) return region[i] == m.region && (m.ground == 0 || woodland[i] != 0);
    const I64 dx = x - m.x, dy = y - m.y;
    return dx * dx + dy * dy <= m.radius * m.radius;
}
inline bool core_covers(const MoodRow& m, I64 x, I64 y) {
    const I64 dx = x - m.x, dy = y - m.y;
    return m.core > 0 && dx * dx + dy * dy <= m.core * m.core;
}
// 18: the shown row of a cell (priority corrupted, hallowed, enchanted; point rows before region rows; smallest id).
inline const MoodRow* shown(const std::vector<MoodRow>& rows, I64 x, I64 y, const std::vector<I64>& region, const std::vector<I64>& woodland,
                            I64 n, I64 year) {
    const MoodRow* best = nullptr;
    std::array<I64, 3> bk{};
    for (const MoodRow& m : rows) {
        if (!holds(m, year) || !covers(m, x, y, region, woodland, n)) continue;
        const std::array<I64, 3> k = {m.mood == 1 ? 0 : m.mood == 3 ? 1 : 2, m.radius == 0 ? 1 : 0, m.id};
        if (best == nullptr || k < bk) {
            best = &m;
            bk = k;
        }
    }
    return best;
}
inline bool hatch(I64 x, I64 y) { return (((x - y) % 4) + 4) % 4 == 0; }
inline bool core_dot(I64 x, I64 y) { return x % 2 == 0 && y % 2 == 0; }
inline std::vector<std::string> glyph_rows(int g) {
    const int r = g == 34 ? 3 : 2;
    std::vector<std::string> out;
    for (int dy = -r; dy <= r; ++dy) {
        std::string row;
        for (int dx = -r; dx <= r; ++dx) {
            const int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
            const bool on = g == 34 ? (ax + ay == 3 || (ax == 0 && ay == 0)) : (std::max(ax, ay) == 2 && ax != ay);
            row += on ? 'F' : '.';
        }
        out.push_back(row);
    }
    return out;
}
inline I64 isqrt(I64 n) {
    I64 r = 0;
    while ((r + 1) * (r + 1) <= n) ++r;
    return r;
}
inline I64 rad(I64 base, I64 unit, I64 mx, I64 s) { return std::min(mx, base + isqrt(s / unit)); }
inline std::optional<I64> cap_of(I64 world_max, I64 n) {
    if (world_max <= 0) return std::nullopt;
    return world_max * std::max<I64>(1, n * n / 1048576);
}

// --- a world's stored rows ------------------------------------------------------------------------------------------------
struct World {
    I64 n = 0, E = 0;
    std::map<std::string, std::string> meta;
    std::vector<std::string> stages;
    std::vector<I64> region, biome, woodland;
    std::map<I64, std::pair<I64, I64>> rseed;
    std::map<I64, std::string> biome_key;
    std::map<I64, int> event_kind;
    std::vector<MoodRow> moods;
    Rows kinds, rules, places, marks, dungeons, sites, dsites, roads;
    bool has_moods_table = false;
    bool has_stage(const std::string& s) const { return std::find(stages.begin(), stages.end(), s) != stages.end(); }
    I64 meta_int(const std::string& k, I64 dflt = -1) const {
        const auto it = meta.find(k);
        return it == meta.end() ? dflt : std::stoll(it->second);
    }
};
inline World load_world(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE_MESSAGE(opened.ok(), "open " << path);
    const auto& r = opened.value();
    World w;
    w.n = r.map_size();
    for (const Cells& c : table(r, "meta")) w.meta[c[0].bytes] = c[1].bytes;
    std::istringstream st(w.meta["stages"]);
    for (std::string s; std::getline(st, s, ',');) w.stages.push_back(s);
    w.E = w.meta_int("history_end_year", 0);
    w.region = dt::layer_ints(r, "region");
    w.biome = dt::layer_ints(r, "biome");
    for (const Cells& c : table(r, "biome")) w.biome_key[dt::I(c, 0)] = c[1].bytes;
    w.woodland.assign(w.biome.size(), 0);
    for (std::size_t i = 0; i < w.biome.size(); ++i) {
        const auto it = w.biome_key.find(w.biome[i]);
        w.woodland[i] = it != w.biome_key.end() && (it->second == "temperate_forest" || it->second == "wet_woodland") ? 1 : 0;
    }
    for (const Cells& c : table(r, "region")) w.rseed[dt::I(c, 0)] = {dt::I(c, 7), dt::I(c, 8)};
    for (const Cells& c : table(r, "event")) w.event_kind[dt::I(c, 0)] = static_cast<int>(dt::I(c, 3));
    w.has_moods_table = dt::has_table(r, "land_mood");
    for (const Cells& c : table(r, "land_mood")) w.moods.push_back(mood_row(c));
    w.kinds = table(r, "creature_kind");
    w.rules = table(r, "creature_rule");
    w.places = table(r, "creature_place");
    w.marks = table(r, "land_mark");
    w.dungeons = table(r, "dungeon");
    w.sites = table(r, "site");
    w.dsites = table(r, "derived_site");
    w.roads = table(r, "road");
    return w;
}

// The source of a stored corrupted mark (P6-05 4.2, 10): 11 blight, 12 horror's land, 13 dark sanctum, 14 hold lost,
// 15 cursed relic; 0 for the other kinds.
inline int mark_source(const World& w, const Cells& m) {
    if (dt::I(m, 1) != 8) return 0;
    const auto it = w.event_kind.find(dt::I(m, 7));
    const int k = it == w.event_kind.end() ? 0 : it->second;
    if (k == 92) return 11;
    if (k == 43) return 12;
    if (k == 96) return 14;
    if (k == 108 || k == 131) return 13;
    return 15;
}

// 15.1 LD1 to LD4 on stored rows: the first message, or "".
inline std::string mood_value_problem(const World& w) {
    if (!w.moods.empty() && !w.has_stage("moods")) return "land_mood: rows in a world without moods";
    for (std::size_t i = 0; i < w.moods.size(); ++i) {
        if (w.moods[i].id != static_cast<I64>(i) + 1) return "land_mood: md" + d(w.moods[i].id) + " is out of place";
    }
    for (const MoodRow& m : w.moods) {
        const bool bad = m.source < 1 || m.source > 18 || m.mood != source_mood(m.source) || m.radius < 0 || m.radius > 128 || m.core < 0 ||
                         m.core > m.radius || (m.core > 0 && m.source != 1) || (m.ground == 1 && m.source != 8) || (m.ground != 0 && m.ground != 1) ||
                         w.rseed.count(m.region) == 0U || m.x < 0 || m.y < 0 || m.x >= w.n || m.y >= w.n ||
                         (m.to_year && *m.to_year <= m.from_year) || m.strength < 0;
        if (bad) return "land_mood: md" + d(m.id) + " has a bad value";
    }
    for (const MoodRow& m : w.moods) {
        if (m.source >= 13 && m.source <= 15) {
            if (m.parent <= 0 || m.parent >= m.id || w.moods[static_cast<std::size_t>(m.parent - 1)].source != 8 ||
                w.moods[static_cast<std::size_t>(m.parent - 1)].region != m.region)
                return "land_mood: md" + d(m.id) + " has a bad parent";
        } else if (m.parent != 0) {
            return "land_mood: md" + d(m.id) + " has a bad parent";
        }
    }
    for (const MoodRow& m : w.moods) {
        if (m.radius >= 1) {
            if (w.region[static_cast<std::size_t>(m.y * w.n + m.x)] != m.region) return "land_mood: md" + d(m.id) + " has a bad place";
        } else if (w.rseed.at(m.region) != std::make_pair(m.x, m.y)) {
            return "land_mood: md" + d(m.id) + " has a bad place";
        }
    }
    return "";
}

// 20: invariants 1 and 3 to 6 on the stored rows (and CP1 to CP3 of 15.2), as messages.
inline std::vector<std::string> invariants(const World& w) {
    std::vector<std::string> bad;
    // 1: one C1 to C5 per M11 to M15 mark; a blight's core >= 1
    for (const Cells& m : w.marks) {
        const int s = mark_source(w, m);
        if (s == 0) continue;
        int got = 0;
        I64 core = 0;
        for (const MoodRow& r : w.moods) {
            if (r.source == s - 10 && r.cause == dt::I(m, 0)) {
                ++got;
                core = r.core;
            }
        }
        if (got != 1) bad.push_back("inv1: mark " + d(dt::I(m, 0)) + " has " + d(got) + " moods");
        if (got == 1 && s == 11 && core < 1) bad.push_back("inv1: the blight of mark " + d(dt::I(m, 0)) + " has no core");
    }
    // CP1, CP2
    std::map<I64, Cells> kind;
    for (std::size_t i = 0; i < w.kinds.size(); ++i) {
        const Cells& k = w.kinds[i];
        if (dt::I(k, 0) != static_cast<I64>(i) + 1 || (i > 0 && !(w.kinds[i - 1][1].bytes < k[1].bytes))) bad.push_back("CP1: kind k" + d(dt::I(k, 0)) + " is out of place");
        if (dt::I(k, 5) < 1 || dt::I(k, 5) > 8 || dt::I(k, 6) < 1 || dt::I(k, 6) > 3 || dt::I(k, 8) < 1 || dt::I(k, 8) > dt::I(k, 9) || dt::I(k, 9) > 64 ||
            dt::I(k, 10) < 0 || dt::I(k, 10) > 64)
            bad.push_back("CP1: kind k" + d(dt::I(k, 0)) + " has a bad value");
        kind[dt::I(k, 0)] = k;
    }
    std::map<std::pair<I64, I64>, Cells> rule;
    std::map<I64, I64> nrules;
    for (const Cells& r : w.rules) {
        const I64 k = dt::I(r, 0), s = dt::I(r, 1);
        if (s != nrules[k] + 1) bad.push_back("CP2: rule k" + d(k) + "." + d(s) + " has a bad value");
        nrules[k] = s;
        rule[{k, s}] = r;
    }
    for (const auto& [k, _c] : kind) {
        if (nrules[k] < 1 || nrules[k] > 8) bad.push_back("CP2: kind k" + d(k) + " has " + d(nrules[k]) + " rules");
    }
    // 3 to 6 on the places
    std::map<I64, std::pair<I64, I64>> dungeon;   // site -> (origin, inhabitant_type)
    for (const Cells& c : w.dungeons) dungeon[dt::I(c, 0)] = {dt::I(c, 1), dt::I(c, 2)};
    std::set<I64> site_ids;
    for (const Cells& c : w.sites) site_ids.insert(dt::I(c, 0));
    for (const Cells& c : w.dsites) site_ids.insert(dt::I(c, 0));
    std::set<I64> seen_site;
    std::set<std::pair<I64, I64>> seen_cell;
    std::map<I64, std::vector<std::pair<I64, I64>>> by_kind;
    const I64 gap = w.meta_int("creatures.kind_gap_cells", 0);
    for (std::size_t i = 0; i < w.places.size(); ++i) {
        const Cells& p = w.places[i];
        const I64 id = dt::I(p, 0), kid = dt::I(p, 1), role = dt::I(p, 2), anchor = dt::I(p, 3), seq = dt::I(p, 4), site = dt::I(p, 5);
        const I64 x = dt::I(p, 8), y = dt::I(p, 9), count = dt::I(p, 10), event = dt::I(p, 11), mood = dt::I(p, 12), floor = dt::I(p, 13);
        const std::string pn = "p" + d(id);
        if (id != static_cast<I64>(i) + 1) bad.push_back("CP3: " + pn + " is out of place");
        if (kind.count(kid) == 0U) {
            bad.push_back("CP3: " + pn + " names no kind");
            continue;
        }
        const auto rit = rule.find({kid, seq});
        if (rit == rule.end() || dt::I(rit->second, 2) != anchor) bad.push_back("inv3: " + pn + " names no rule of its kind with its anchor");
        if (role < 1 || role > 5) bad.push_back("CP3: " + pn + " has role " + d(role));
        const Cells& k = kind[kid];
        if (count < dt::I(k, 8) || count > dt::I(k, 9) || (floor == 1 && count != dt::I(k, 8))) bad.push_back("CP3: " + pn + " count " + d(count));
        if (x < 0 || y < 0 || x >= w.n || y >= w.n || w.region[static_cast<std::size_t>(y * w.n + x)] != dt::I(p, 7)) bad.push_back("CP4: " + pn + " has a bad place");
        if ((anchor == 13 || anchor == 14) != (site == 0)) bad.push_back("CP4: " + pn + " has a bad site");
        if (site != 0 && site_ids.count(site) == 0U) bad.push_back("CP4: " + pn + " names no site");
        if (event == 0 ? !(anchor == 13 && mood == 0) : w.event_kind.count(event) == 0U) bad.push_back("inv3: " + pn + " has a bad event");
        if (mood != 0) {
            if (mood < 1 || mood > static_cast<I64>(w.moods.size()) ||
                !covers(w.moods[static_cast<std::size_t>(mood - 1)], x, y, w.region, w.woodland, w.n))
                bad.push_back("CP6: " + pn + " names a mood that does not cover it");
            else if (anchor == 13 && w.moods[static_cast<std::size_t>(mood - 1)].event != event)
                bad.push_back("CP6: wild " + pn + " has not its mood's event");
        }
        if (site != 0) {
            const auto dg = dungeon.find(site);
            if (dg != dungeon.end() && dg->second.second >= 1 && dg->second.second <= 5) bad.push_back("inv4: " + pn + " sits on a history-grounded inhabitant");
            const I64 want = dg == dungeon.end() ? 3 : dg->second.second == 0 ? 1 : 2;
            if (role != want) bad.push_back("inv4: " + pn + " has role " + d(role) + ", want " + d(want));
            if (!seen_site.insert(site).second) bad.push_back("inv4: two places at site s" + d(site));
        } else if (role != (anchor == 13 ? 4 : 5)) {
            bad.push_back("inv4: " + pn + " has role " + d(role));
        }
        if (role == 2 && dt::I(k, 5) == 3) bad.push_back("inv4: " + pn + " is an undead successor");
        if (!seen_cell.insert({x, y}).second) bad.push_back("inv4: two places in cell (" + d(x) + ", " + d(y) + ")");
        for (const auto& [px, py] : by_kind[kid]) {
            if (std::max(std::abs(px - x), std::abs(py - y)) <= gap) bad.push_back("inv6: " + pn + " is within kind_gap_cells of a place of k" + d(kid));
        }
        by_kind[kid].push_back({x, y});
    }
    for (const auto& [kid, ps] : by_kind) {
        const auto c = cap_of(dt::I(kind[kid], 10), w.n);
        if (c && static_cast<I64>(ps.size()) > *c) bad.push_back("inv6: k" + d(kid) + " has " + d(static_cast<I64>(ps.size())) + " places above its cap");
    }
    // 5: the floor
    if (w.has_stage("creatures")) {
        std::set<I64> kinds_placed;
        I64 gentle = 0;
        for (const Cells& p : w.places) {
            kinds_placed.insert(dt::I(p, 1));
            gentle += dt::I(kind[dt::I(p, 1)], 6) != 1 ? 1 : 0;
        }
        if (w.meta_int("creatures.floor_short_places") == 0 && static_cast<I64>(w.places.size()) < w.meta_int("creatures.floor_places"))
            bad.push_back("inv5: places below floor_places with no shortfall");
        if (w.meta_int("creatures.floor_short_kinds") == 0 && static_cast<I64>(kinds_placed.size()) < w.meta_int("creatures.floor_kinds"))
            bad.push_back("inv5: kinds below floor_kinds with no shortfall");
        if (w.meta_int("creatures.floor_short_gentle") == 0 && gentle < w.meta_int("creatures.floor_gentle"))
            bad.push_back("inv5: gentle places below floor_gentle with no shortfall");
    }
    return bad;
}

// 13.3: every meta key present and canonical decimal (the keys of a stage present only when it ran).
inline std::vector<std::string> meta_problems(const World& w) {
    std::vector<std::string> bad;
    const auto canonical = [](const std::string& v) {
        if (v.empty()) return false;
        std::size_t i = v[0] == '-' ? 1 : 0;
        if (i >= v.size() || (v[i] == '0' && v.size() > i + 1) || (i == 1 && v == "-0")) return false;
        for (; i < v.size(); ++i) {
            if (v[i] < '0' || v[i] > '9') return false;
        }
        return true;
    };
    for (const auto& [stage, keys] : {std::make_pair(std::string("moods"), moods_meta_keys()), std::make_pair(std::string("creatures"), creatures_meta_keys())}) {
        for (const std::string& k : keys) {
            const auto it = w.meta.find(k);
            if (w.has_stage(stage) != (it != w.meta.end())) bad.push_back("meta " + k + (it == w.meta.end() ? " missing" : " present without its stage"));
            else if (it != w.meta.end() && !canonical(it->second)) bad.push_back("meta " + k + " not canonical: " + it->second);
        }
    }
    return bad;
}

}  // namespace p608a_f
