#pragma once

// P6-08a creatures of place and land moods (docs/specs/p6-08a-creatures-of-place.md r2): the checks that need no new
// API (namespace p608a_f). They read a world file through worldgen::db::WorldReader only:
//   - the golden file worldgen/tests/golden/p6-08a-creatures.txt (written by p6_08a_creatures_reference.py) and the
//     identity golden p6-08a-identity.txt;
//   - the table hash of the reference (rows joined by `|`, NULL for a null, one LF per row; `creature_kind_numeric`
//     without name, plural and noun);
//   - the cover rule of 4.7 (mood_covers, mood_core_covers) and the holding rule of 4.1, ported for the unit tests;
//   - the stored-row checks LD1 to LD4 and the invariants 1 and 3 to 6 of 20 (without recomputing the passes: that is
//     the golden's and the reference's `check-world`).
// The meta key lists are r2's (L-1): 31 + 6 moods keys and 30 + 5 creatures keys. The r2 additions: sources 19 to 26,
// anchor 15 and role 6, the quest words, the r2 glyphs, the corrupted floor (LD7), the friendly bound (CP9), the
// heart places, and T26 (12a) computed from the stored tables (`t26_rows`) with the 0.56.0 hooks row lines (23.2 item 7).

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
                                               "spring", "sacred shrine", "old temple", "blessing", "dark sack", "butcher's field", "overrun",
                                               "dark temple", "profane shrine", "curse", "dark court", "lingering evil"};
    return v;
}
inline constexpr int SOURCES = 26;   // 4.1 [r2]
inline int source_mood(int s) { return (s <= 7 || s >= 19) ? 1 : s <= 15 ? 2 : 3; }
inline const std::vector<std::string>& source_keys() {   // 10.2 [r2], index = code
    static const std::vector<std::string> v = {"", "blight", "horror_land", "dark_sanctum", "hold_lost", "cursed_relic", "cursed_relic_rest",
                                               "restless_dead", "fae_wood", "fae_town", "fae_refuge", "tower", "fair_relic", "ring", "grove",
                                               "spring", "sacred_shrine", "old_temple", "blessing", "dark_sack", "butcher_field", "overrun",
                                               "dark_temple", "profane_shrine", "curse", "dark_court", "lingering_evil"};
    return v;
}
inline const std::vector<std::string>& quest_words() { static const std::vector<std::string> v = {"none", "blessing", "cure", "guide", "token"}; return v; }
inline const std::vector<std::string>& nature_words() {
    static const std::vector<std::string> v = {"", "beast", "monster", "undead", "spirit", "fey", "construct", "warped", "holy"};
    return v;
}
inline const std::vector<std::string>& temper_words() { static const std::vector<std::string> v = {"", "hostile", "wary", "friendly"}; return v; }
inline const std::vector<std::string>& anchor_words() {
    static const std::vector<std::string> v = {"", "battlefield", "barrow", "tomb", "fortress", "mine", "lair", "den", "temple", "shrine",
                                               "sanctum", "tower", "relic", "wild", "crossing", "heart"};
    return v;
}
inline const std::vector<std::string>& role_words() {
    static const std::vector<std::string> v = {"", "tenant", "successor", "haunt", "wild", "crossing", "heart"};
    return v;
}

inline const std::vector<std::string>& moods_fields() {
    static const std::vector<std::string> v = {"blight_core_permille_1", "blight_core_permille_2", "blight_core_permille_3", "relic_rest_radius",
                                               "restless_radius", "fae_wood_years", "fae_wood_cells", "fae_town_years", "fae_town_base",
                                               "fae_town_unit", "fae_town_max", "fae_refuge", "tower_radius", "relic_fair_radius", "focus_cells",
                                               "focus_max", "focus_gap_cells", "focus_radius", "grove_timber_min", "ring_rise_mm", "shrine_radius",
                                               "temple_years", "temple_base", "temple_unit", "temple_max", "bless_radius", "dark_temple_years",
                                               "profane_radius", "curse_radius", "court_radius", "corrupt_floor"};
    return v;
}
inline const std::vector<std::string>& creatures_fields() {
    static const std::vector<std::string> v = {"patch_cells", "town_clear_cells", "kind_gap_cells", "fill_battlefield", "fill_barrow", "fill_tomb",
                                               "fill_fortress", "fill_mine", "fill_lair", "fill_den", "fill_temple", "fill_shrine", "fill_sanctum",
                                               "fill_tower", "fill_crossing", "fill_wild", "successor_permille", "prize_fit_permille",
                                               "new_kind_permille", "river_class_min", "lake_cells_min", "bridge_river_class", "floor_places",
                                               "floor_kinds", "floor_gentle", "fill_heart_corrupted", "fill_heart_enchanted",
                                               "fill_heart_hallowed", "friendly_min", "friendly_max"};
    return v;
}
inline std::vector<std::string> moods_meta_keys() {
    std::vector<std::string> k;
    for (const auto& f : moods_fields()) k.push_back("moods." + f);
    for (const char* x : {"foci_short", "bless_unplaced", "curse_unplaced", "court_unplaced", "corrupt_floor_added", "corrupt_floor_short"})
        k.push_back(std::string("moods.") + x);
    std::sort(k.begin(), k.end());
    return k;
}
inline std::vector<std::string> creatures_meta_keys() {
    std::vector<std::string> k;
    for (const auto& f : creatures_fields()) k.push_back("creatures." + f);
    for (const char* x : {"floor_added", "floor_short_places", "floor_short_kinds", "floor_short_gentle", "friendly_short"})
        k.push_back(std::string("creatures.") + x);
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
// 18 [r2]: the fill cells of glyphs 34 (hostile), 35 (focus), 36 (wary), 37 (friendly).
inline bool glyph_fill(int g, int dx, int dy) {
    const int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    if (g == 34) return (dy == -2 && ax <= 3) || (dy == -1 && ax <= 2) || (dy == 0 && ax <= 1) || (dy == 1 && dx == 0);
    if (g == 35) return std::max(ax, ay) == 2 && ax != ay;
    if (g == 36) return ax <= 3 && ay <= 3 && 4 <= dx * dx + dy * dy && dx * dx + dy * dy <= 9;
    if (g == 37) return (dx == 0 && ay <= 3) || (dy == 0 && ax <= 3) || (ax == 1 && ay == 1);
    return false;
}
// Rows with the outline (the 8-neighbours of the shape not in it): F fill, O outline, . nothing; radius 3 for the
// focus, 4 for the creature glyphs (the reference's `glyph` lines).
inline std::vector<std::string> glyph_rows(int g) {
    const int r = g == 35 ? 3 : 4;
    std::vector<std::string> out;
    for (int dy = -r; dy <= r; ++dy) {
        std::string row;
        for (int dx = -r; dx <= r; ++dx) {
            bool ol = false;
            for (int ey = -1; ey <= 1 && !ol; ++ey) {
                for (int ex = -1; ex <= 1; ++ex) {
                    if (glyph_fill(g, dx + ex, dy + ey)) ol = true;
                }
            }
            row += glyph_fill(g, dx, dy) ? 'F' : ol ? 'O' : '.';
        }
        out.push_back(row);
    }
    return out;
}
// 18 [r2]: blend, luma and the contrast rule of the edge ring.
using Rgb = std::array<I64, 3>;
inline Rgb blend(const Rgb& c, const Rgb& base, I64 a) { return {(c[0] * a + base[0] * (16 - a)) / 16, (c[1] * a + base[1] * (16 - a)) / 16, (c[2] * a + base[2] * (16 - a)) / 16}; }
inline I64 luma(const Rgb& c) { return (299 * c[0] + 587 * c[1] + 114 * c[2]) / 1000; }
inline Rgb ring_colour(const Rgb& base, const Rgb& c) {
    const I64 dl = luma(base) - luma(c);
    return (dl < 0 ? -dl : dl) < 48 ? Rgb{c[0] / 2, c[1] / 2, c[2] / 2} : c;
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
    std::map<I64, I64> event_year;
    std::map<I64, std::vector<I64>> causes;   // event -> cited events (event_cause)
    Rows settlements, hooks, hook_params, templates, template_params;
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
    for (const Cells& c : table(r, "event")) {
        w.event_kind[dt::I(c, 0)] = static_cast<int>(dt::I(c, 3));
        w.event_year[dt::I(c, 0)] = dt::I(c, 1);
    }
    for (const Cells& c : table(r, "event_cause")) w.causes[dt::I(c, 0)].push_back(dt::I(c, 1));
    w.settlements = table(r, "settlement");
    w.hooks = table(r, "quest_hook");
    w.hook_params = table(r, "quest_hook_param");
    w.templates = table(r, "quest_template");
    w.template_params = table(r, "quest_template_param");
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
        const bool bad = m.source < 1 || m.source > SOURCES || m.mood != source_mood(m.source) || m.radius < 0 || m.radius > 128 || m.core < 0 ||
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
// 15.1 [r2] LD7 on stored rows: "" or `land_mood: fewer than <n> corrupted moods`.
inline I64 corrupted_at_e(const World& w) {
    I64 k = 0;
    for (const MoodRow& m : w.moods) k += m.mood == 1 && holds(m, w.E) ? 1 : 0;
    return k;
}
inline std::string corrupt_floor_problem(const World& w) {
    if (!w.has_stage("moods")) return "";
    const I64 floor = w.meta_int("moods.corrupt_floor", 0);
    if (corrupted_at_e(w) < floor && w.meta_int("moods.corrupt_floor_short", 0) == 0) return "land_mood: fewer than " + d(floor) + " corrupted moods";
    return "";
}
inline bool cites_kind(const World& w, I64 event, int kind) {
    const auto it = w.causes.find(event);
    if (it == w.causes.end()) return false;
    for (const I64 c : it->second) {
        const auto k = w.event_kind.find(c);
        if (k != w.event_kind.end() && k->second == kind) return true;
    }
    return false;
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
            dt::I(k, 10) < 0 || dt::I(k, 10) > 64 || k.size() < 12 || dt::I(k, 11) < 0 || dt::I(k, 11) > 4 || ((dt::I(k, 11) != 0) != (dt::I(k, 6) == 3)))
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
        if (role < 1 || role > 6) bad.push_back("CP3: " + pn + " has role " + d(role));
        const Cells& k = kind[kid];
        if (count < dt::I(k, 8) || count > dt::I(k, 9) || (floor == 1 && count != dt::I(k, 8))) bad.push_back("CP3: " + pn + " count " + d(count));
        if (x < 0 || y < 0 || x >= w.n || y >= w.n || w.region[static_cast<std::size_t>(y * w.n + x)] != dt::I(p, 7)) bad.push_back("CP4: " + pn + " has a bad place");
        if ((anchor == 13 || anchor == 14 || anchor == 15) != (site == 0)) bad.push_back("CP4: " + pn + " has a bad site");
        if (anchor == 15) {   // [r2] 6.3a, CP4, invariant 4: a heart place names its heart row
            const MoodRow* h = dt::I(p, 6) >= 1 && dt::I(p, 6) <= static_cast<I64>(w.moods.size()) ? &w.moods[static_cast<std::size_t>(dt::I(p, 6) - 1)] : nullptr;
            if (h == nullptr || h->radius < 1 || !holds(*h, w.E) || h->source == 6 || h->source == 7 || h->source == 9 || h->source == 12 ||
                h->x != x || h->y != y || mood != h->id || event != h->event)
                bad.push_back("CP4: heart " + pn + " does not name its heart");
        }
        if (site != 0 && site_ids.count(site) == 0U) bad.push_back("CP4: " + pn + " names no site");
        if (event == 0 ? !(anchor == 13 && mood == 0) : w.event_kind.count(event) == 0U) bad.push_back("inv3: " + pn + " has a bad event");
        if (mood != 0 && anchor != 15) {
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
        } else if (role != (anchor == 13 ? 4 : anchor == 15 ? 6 : 5)) {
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
        // [r2] 7 (CP9): friendly places within [friendly_min, friendly_max], the lower bound waived by friendly_short
        I64 friendly = 0;
        std::map<I64, I64> per_kind;
        for (const Cells& p : w.places) {
            if (dt::I(kind[dt::I(p, 1)], 6) == 3) {
                ++friendly;
                ++per_kind[dt::I(p, 1)];
            }
        }
        if (friendly > w.meta_int("creatures.friendly_max") ||
            (friendly < w.meta_int("creatures.friendly_min") && w.meta_int("creatures.friendly_short") == 0))
            bad.push_back("inv7: " + d(friendly) + " friendly creatures");
        for (const auto& [kid, c] : per_kind) {
            // L-10: at most one place per friendly kind at any size (supersedes T-31)
            if (c > 1) bad.push_back("inv7: friendly kind k" + d(kid) + " placed " + d(c) + " times");
        }
        if (friendly > 0 && corrupted_at_e(w) <= friendly && w.meta_int("moods.corrupt_floor_short", 0) == 0)
            bad.push_back("inv7: corrupted rows do not outnumber friendly places");
    }
    // [r2] 2: corrupted ground; C15 only on a shortfall, no core; a mark the cause of at most one C8, C9, C15
    if (w.has_stage("moods")) {
        const I64 K = corrupted_at_e(w), floor = w.meta_int("moods.corrupt_floor", 0);
        if (K < floor && w.meta_int("moods.corrupt_floor_short", 0) == 0) bad.push_back("inv2: " + d(K) + " corrupted rows below corrupt_floor");
        I64 c15 = 0;
        std::map<I64, int> used;
        for (const MoodRow& m : w.moods) {
            if (m.source == 26) {
                ++c15;
                if (m.core != 0) bad.push_back("inv2: C15 md" + d(m.id) + " has a core");
            }
            if (m.source == 19 || m.source == 20 || m.source == 26) {
                if (++used[m.cause] > 1) bad.push_back("inv2: mark " + d(m.cause) + " is the cause of two rows of C8, C9, C15");
            }
        }
        if (c15 > 0 && K - c15 >= floor) bad.push_back("inv2: C15 rows without a shortfall");
        if (w.meta_int("moods.corrupt_floor_added", 0) != c15) bad.push_back("inv2: corrupt_floor_added is not the C15 count");
        // [r2] 1: every M4 mark citing a 117 has a C8, every M1 citing a 118 a C9, every M7 a C10
        for (const Cells& m : w.marks) {
            const I64 mid = dt::I(m, 0), mk = dt::I(m, 1), ev = dt::I(m, 7);
            const auto ek = w.event_kind.find(ev);
            const int k = ek == w.event_kind.end() ? 0 : ek->second;
            const int want = (mk == 4 && k == 25 && cites_kind(w, ev, 117)) ? 19 : (mk == 1 && cites_kind(w, ev, 118)) ? 20 : (mk == 6 && k == 49) ? 21 : 0;
            if (want == 0) continue;
            int got = 0;
            for (const MoodRow& r : w.moods) got += r.source == want && r.cause == mid ? 1 : 0;
            if (got != 1) bad.push_back("inv1: mark " + d(mid) + " has " + d(got) + " rows of source " + d(want));
        }
    }
    return bad;
}

// --- 12a [r2]: T26 from the stored tables -----------------------------------------------------------------------------------
// One row per friendly place, ascending id: (26, 4, N, 13, place, site, settlement, region, x, y, year, event, 0, 0) and the
// params (kind, reason, mood, site). N = the nearest standing settlement by (d2, id); none drops the row.
struct T26Row {
    std::array<I64, 14> row{};   // quest_hook without the id
    std::array<I64, 4> params{};
};
inline std::vector<T26Row> t26_rows(const World& w) {
    std::map<I64, std::pair<I64, I64>> kind;   // id -> temper, quest
    for (const Cells& k : w.kinds) kind[dt::I(k, 0)] = {dt::I(k, 6), k.size() > 11 ? dt::I(k, 11) : 0};
    std::map<I64, std::array<I64, 4>> site_of;   // site -> settlement, region, x, y (P6-07 place_site)
    for (const Cells& s : w.sites) site_of[dt::I(s, 0)] = {dt::I(s, 6), dt::I(s, 3), dt::I(s, 4), dt::I(s, 5)};
    for (const Cells& s : w.dsites) site_of[dt::I(s, 0)] = {dt::I(s, 5), dt::I(s, 2), dt::I(s, 3), dt::I(s, 4)};
    std::vector<T26Row> out;
    for (const Cells& p : w.places) {
        if (kind[dt::I(p, 1)].first != 3) continue;
        const I64 x = dt::I(p, 8), y = dt::I(p, 9);
        // N(p, other): the nearest standing settlement that is not `other` (0: any)
        const auto nearest = [&](I64 other, I64& fe) {
            I64 best = 0, bd = 0;
            for (const Cells& s : w.settlements) {
                if (s[12].type != worldgen::db::ValueType::null) continue;   // ruined_year
                if (dt::I(s, 0) == other) continue;
                const I64 dx = dt::I(s, 2) - x, dy = dt::I(s, 3) - y, dd = dx * dx + dy * dy;
                if (best == 0 || dd < bd) {   // settlements in id order, so ties keep the smaller id
                    best = dt::I(s, 0);
                    bd = dd;
                    fe = dt::I(s, 7);
                }
            }
            return best;
        };
        I64 fe = 0, best = 0;
#if defined(UNMAPPED_P608A_R4)
        // [r4] L-18 (c): every row after the first takes the nearest standing town other than the first row's giver;
        // with no other standing town it keeps that one (engine reading E-21, integration r4)
        if (!out.empty()) best = nearest(out[0].row[2], fe);
#endif
        if (best == 0) best = nearest(0, fe);
        if (best == 0) continue;
        const I64 site = dt::I(p, 5);
        T26Row t;
        const I64 ev = dt::I(p, 11) != 0 ? dt::I(p, 11) : fe;
        I64 sett = 0, reg = dt::I(p, 7), sx = x, sy = y;
        if (site != 0) {
            const std::array<I64, 4>& so = site_of[site];
            sett = so[0];
            reg = so[1];
            sx = so[2];
            sy = so[3];
        }
        t.row = {26, 4, best, 13, dt::I(p, 0), site, sett, reg, sx, sy, w.event_year.count(ev) != 0U ? w.event_year.at(ev) : -1, ev, 0, 0};
        t.params = {dt::I(p, 1), kind[dt::I(p, 1)].second, dt::I(p, 12), site};
        out.push_back(t);
    }
    if (out.size() > 2U) out.resize(2U);   // 12a.2: cap 2
    return out;
}
// [r4] L-18 (a), (d) CP10: no two friendly places share a region (the stored `region` of creature_place).
inline std::vector<std::string> friendly_region_problems(const World& w) {
    std::map<I64, I64> temper, seen;   // kind -> temper; region -> first friendly place
    for (const Cells& k : w.kinds) temper[dt::I(k, 0)] = dt::I(k, 6);
    std::vector<std::string> bad;
    for (const Cells& p : w.places) {
        if (temper[dt::I(p, 1)] != 3) continue;
        const I64 r = dt::I(p, 7);
        if (seen.count(r) != 0U) bad.push_back("friendly places p" + d(seen[r]) + " and p" + d(dt::I(p, 0)) + " share region " + d(r));
        else seen[r] = dt::I(p, 0);
    }
    return bad;
}
// [r4] L-18 (c): two stored T26 rows never share a giver unless the world has one standing settlement.
inline std::vector<std::string> t26_giver_problems(const World& w) {
    I64 standing = 0;
    for (const Cells& s : w.settlements) standing += s[12].type == worldgen::db::ValueType::null ? 1 : 0;
    std::vector<std::string> bad;
    std::set<I64> givers;
    for (const Cells& h : w.hooks) {
        if (dt::I(h, 1) != 26) continue;
        if (!givers.insert(dt::I(h, 3)).second && standing > 1)
            bad.push_back("T26 rows share giver " + d(dt::I(h, 3)) + " with " + d(standing) + " standing settlements");
    }
    return bad;
}
// The stored T26 rows (quest_hook rows of template 26 without the id, and their params).
inline std::vector<T26Row> stored_t26(const World& w) {
    std::vector<T26Row> out;
    for (const Cells& h : w.hooks) {
        if (dt::I(h, 1) != 26) continue;
        T26Row t;
        for (std::size_t k = 0; k < 14; ++k) t.row[k] = dt::I(h, k + 1);
        std::size_t j = 0;
        for (const Cells& p : w.hook_params) {
            if (dt::I(p, 0) == dt::I(h, 0) && j < 4) t.params[j++] = dt::I(p, 2);
        }
        out.push_back(t);
    }
    return out;
}
inline std::string t26_text(const std::vector<T26Row>& v) {
    std::string s;
    for (const T26Row& t : v) {
        for (const I64 x : t.row) s += d(x) + " ";
        s += "|";
        for (const I64 x : t.params) s += " " + d(x);
        s += "\n";
    }
    return s;
}
// 23.2 item 7 [r2]: `rows <table> <n> <sha256>` of the four hooks tables with templates 1 to 25 (the identity golden's lines).
inline std::vector<std::string> hook_row_lines(const World& w) {
    std::set<I64> early;
    Rows qt, qtp, qh, qhp;
    for (const Cells& r : w.templates) {
        if (dt::I(r, 0) <= 25) qt.push_back(r);
    }
    for (const Cells& r : w.template_params) {
        if (dt::I(r, 0) <= 25) qtp.push_back(r);
    }
    for (const Cells& r : w.hooks) {
        if (dt::I(r, 1) <= 25) {
            qh.push_back(r);
            early.insert(dt::I(r, 0));
        }
    }
    for (const Cells& r : w.hook_params) {
        if (early.count(dt::I(r, 0)) != 0U) qhp.push_back(r);
    }
    const auto line = [](const char* t, const Rows& rows) { return std::string("rows ") + t + " " + d(static_cast<I64>(rows.size())) + " " + table_hash(rows); };
    return {line("quest_template", qt), line("quest_template_param", qtp), line("quest_hook", qh), line("quest_hook_param", qhp)};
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
