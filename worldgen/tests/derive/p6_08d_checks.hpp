#pragma once

// P6-08d the sky table (docs/specs/p6-08d-sky-table.md r1): the test writer's checks, a port of the parts of the
// reference (worldgen/tests/reference/p6_08d_sky_reference.py) that the C++ tests need: the integer sine of 2.1, the day
// row of 4, the 36 tuning fields and the 45 meta keys of 8 and 11.3 (round 2: `bands` and `band_step_su`), the bands of
// 6.2 (docs/reviews/p6-08d-round2-notes.md 1), the golden file, the table lines, and the invariants of 19 on stored rows
// (H1 to H5, hearts, connected figures, the separation of 7, each centre in its tide's band, the floor SY5, the height SY6
// with culmination at least 40 degrees, and figures of the asterisms' star counts). It uses only library API that exists before P6-08d (the world reader, sha256), so it compiles now;
// the golden test ties the port to the reference. Never edit expected values here to make a C++ test pass.

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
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

namespace p608d_f {

using I64 = std::int64_t;
using Cells = std::vector<worldgen::db::ColumnValue>;
using Rows = std::vector<Cells>;
using Tuning = std::map<std::string, I64>;
namespace dt = p603_f::detail;

inline std::string d(I64 x) { return std::to_string(x); }
inline std::string source_path(const std::string& rel) { return std::string(UNMAPPED_TEST_SOURCE_ROOT) + "/" + rel; }

// --- constants (2, 8, 10, 11) ---------------------------------------------------------------------------------------------
inline constexpr const char* VERSION = "0.59.0";   // P6-09 (P6-08d: 0.58.0)
inline constexpr I64 SCHEMA = 35;   // P6-09 17 (P6-08d: 34)
inline constexpr const char* REPORT_HEADER = "# worldgen report v18";
inline constexpr I64 STREAM_COUNT = 180;
inline constexpr I64 HALF_PI_Q30 = 1686629713;
inline constexpr I64 Q30 = I64{1} << 30;
inline constexpr I64 TURN = 25200, DAYS = 210, TIDES = 15, TIDE_DAYS = 14;
inline const std::vector<std::string>& new_tables() {
    static const std::vector<std::string> t = {"sky_day", "sky_tide", "sky_constellation", "sky_star", "sky_line", "structure_kit", "structure_style", "structure_digger", "structure", "structure_site", "structure_level", "structure_room", "structure_link", "structure_item"};
    return t;
}
inline const std::vector<std::pair<I64, std::string>>& streams() {
    static const std::vector<std::pair<I64, std::string>> s = {
        {177, "derive.sky.tides"}, {178, "derive.sky.stars"}, {179, "derive.sky.moon"}, {180, "derive.sky.field"}};
    return s;
}

// --- 2: integer functions (div and mod written out) ------------------------------------------------------------------------
inline I64 fdiv(I64 a, I64 b) {
    const I64 q = a / b;
    return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q;
}
inline I64 fmod(I64 a, I64 b) { return a - fdiv(a, b) * b; }
inline I64 rdiv(I64 a, I64 b) { return fdiv(2 * a + b, 2 * b); }
inline I64 series(I64 x) {
    I64 s = x, t = x;
    for (I64 k = 1; k <= 6; ++k) {
        t = fdiv(fdiv(t * x, Q30) * x, Q30);
        t = fdiv(t, (2 * k) * (2 * k + 1));
        s = (k % 2 == 0) ? s + t : s - t;
    }
    return s;
}
inline I64 sin_q30(I64 n, I64 m) {
    const I64 n1 = fmod(n, m), q = fdiv(4 * n1, m), r = 4 * n1 - q * m;
    const auto S = [m](I64 rr) { return series(fdiv(rr * HALF_PI_Q30, m)); };
    if (q == 0) return S(r);
    if (q == 1) return S(m - r);
    if (q == 2) return -S(r);
    return -S(m - r);
}
inline I64 cos_q30(I64 n, I64 m) { return sin_q30(4 * n + m, 4 * m); }
inline I64 sin_q14(I64 n, I64 m) { return fdiv(sin_q30(n, m) + (I64{1} << 15), I64{1} << 16); }
inline I64 cos_q14(I64 n, I64 m) { return fdiv(cos_q30(n, m) + (I64{1} << 15), I64{1} << 16); }
inline I64 lst(I64 day, I64 minute) { return fmod(120 * (day - 1) + 12660 + fdiv(minute * 25320, 1440), TURN); }

// --- 8: the tuning (36 fields: r1's table and, after dec_max_su, bands and band_step_su; round 2 notes 1) -----------------------
struct Field {
    std::string name;
    I64 lo, hi, shipped;
};
inline const std::vector<Field>& fields() {
    static const std::vector<Field> f = {
        {"latitude_su", 0, 5600, 3640}, {"tilt_su", 0, 3500, 1494}, {"day_amp_min", 0, 360, 240}, {"warm_lag_days", 0, 52, 12},
        {"moon_period", 0, 60, 30}, {"moon_new", 0, 60, 0}, {"spread", 0, 1, 1},
        {"dec_min_su", -2000, 4200, 140}, {"dec_max_su", -2000, 4200, 420}, {"bands", 1, 3, 3}, {"band_step_su", 0, 3000, 1960},
        {"rot_max", 0, 180, 25},
        {"scale_min", 500, 1000, 850}, {"scale_max", 500, 1000, 1000}, {"unit_su", 10, 120, 105}, {"jitter_su", 0, 30, 8},
        {"heart_mag_min", 0, 60, 5}, {"heart_mag_max", 0, 60, 15}, {"star_mag_min", 0, 60, 16}, {"star_mag_max", 0, 60, 40},
        {"loose_mag_min", 0, 60, 35}, {"loose_mag_max", 0, 60, 55},
        {"loose_good_min", 0, 8, 1}, {"loose_good_max", 0, 8, 2}, {"loose_neutral_min", 0, 8, 2}, {"loose_neutral_max", 0, 8, 3},
        {"loose_evil_min", 0, 8, 3}, {"loose_evil_max", 0, 8, 5}, {"loose_r_units", 1, 9, 8},
        {"star_gap_su", 1, 100, 14}, {"gap_min_su", 0, 700, 105},
        {"field_stars", 0, 2000, 0}, {"field_mag_min", 0, 60, 40}, {"field_mag_max", 0, 60, 60}, {"field_gap_su", 0, 700, 35},
        {"field_dec_min_su", -6300, 0, -2660}};
    return f;
}
inline Tuning shipped_tuning() {
    Tuning t;
    for (const Field& f : fields()) t[f.name] = f.shipped;
    return t;
}
// --- 6.2 (round 2 notes 1): the band of a tide is tide mod bands; its centres lie in [dec_min_su, dec_max_su] + band x step
inline constexpr I64 DEC_TOP_MAX_SU = 4900;
inline I64 band_of(const Tuning& t, I64 tide) { return fmod(tide, t.at("bands")); }
inline I64 band_dec_min(const Tuning& t, I64 tide) { return t.at("dec_min_su") + band_of(t, tide) * t.at("band_step_su"); }
inline I64 band_dec_max(const Tuning& t, I64 tide) { return t.at("dec_max_su") + band_of(t, tide) * t.at("band_step_su"); }
inline I64 dec_top(const Tuning& t) { return t.at("dec_max_su") + (t.at("bands") - 1) * t.at("band_step_su"); }
inline const std::vector<std::string>& extra_meta() {
    static const std::vector<std::string> e = {"pantheon_full", "order_level", "order_skeletons", "order_pick", "creator_gap_min",
                                               "creator_gap_max", "moon_new_day", "loose_dropped", "field_dropped"};
    return e;
}
inline const std::vector<std::string>& meta_keys() {   // 11.3, in key order
    static const std::vector<std::string> k = [] {
        std::vector<std::string> out;
        for (const Field& f : fields()) out.push_back("sky." + f.name);
        for (const std::string& e : extra_meta()) out.push_back("sky." + e);
        std::sort(out.begin(), out.end());
        return out;
    }();
    return k;
}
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
inline std::string fixture_path(const std::string& name) { return source_path("worldgen/tests/data/sky/" + name + "/derive/sky.toml"); }
inline std::vector<std::pair<std::string, I64>> read_fields(const std::string& path) {
    std::vector<std::pair<std::string, I64>> out;
    for (const std::string& l : file_lines(path)) {
        const auto eq = l.find('=');
        if (l[0] == '[' || eq == std::string::npos) continue;
        std::string k = l.substr(0, eq);
        while (!k.empty() && k.back() == ' ') k.pop_back();
        out.emplace_back(k, std::stoll(l.substr(eq + 1)));
    }
    return out;
}
inline Tuning fixture_tuning(const std::string& name) {
    Tuning t = shipped_tuning();
    for (const auto& [k, v] : read_fields(fixture_path(name))) t[k] = v;
    return t;
}

// --- 4: the day row ----------------------------------------------------------------------------------------------------------
using DayRow = std::array<I64, 12>;
inline DayRow day_row(const Tuning& t, I64 dd, I64 M) {
    const I64 P = t.at("moon_period");
    const I64 sun = sin_q14(dd, DAYS);
    const I64 sun_dec = rdiv(t.at("tilt_su") * sun, 16384);
    const I64 age = P > 0 ? fmod(dd - M, P) : 0;
    const I64 lit = P > 0 ? fdiv(1000 * (16384 - cos_q14(age, P)) + 16384, 32768) : 0;
    return {dd, fdiv(dd - 1, TIDE_DAYS) + 1, fmod(dd - 1, TIDE_DAYS) + 1, fdiv(2 * dd - 1, 105) + 1, sun, sun_dec,
            (6300 - t.at("latitude_su")) + sun_dec, 720 + rdiv(t.at("day_amp_min") * sun, 16384),
            sin_q14(dd - t.at("warm_lag_days"), DAYS), fmod(120 * dd + 12660, TURN), age, lit};
}

// --- golden ------------------------------------------------------------------------------------------------------------------
inline const std::vector<std::string>& golden_lines() {
    static const std::vector<std::string> g = file_lines(source_path("worldgen/tests/golden/p6-08d-sky.txt"));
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
inline std::vector<I64> ints_of(const std::string& s, char sep = '/') {
    std::vector<I64> out;
    std::string cur;
    for (const char c : s + sep) {
        if (c == sep) {
            out.push_back(std::stoll(cur));
            cur.clear();
        } else {
            cur += c;
        }
    }
    return out;
}
inline const std::vector<std::string>& identity_golden_lines() {
    static const std::vector<std::string> g = file_lines(source_path("worldgen/tests/golden/p6-08d-identity.txt"));
    return g;
}
// The world case's golden lines of one kind (`table`, `meta`, `report`, `render`), without "case <name> <kind> ".
inline std::vector<std::string> case_lines(const std::string& name, const std::string& kind) {
    std::vector<std::string> out;
    const std::string prefix = "case " + name + " " + kind + " ";
    for (const std::string& l : golden_with(prefix)) out.push_back(l.substr(prefix.size()));
    return out;
}

// --- tables of a world file ---------------------------------------------------------------------------------------------------
inline std::string cell_text(const worldgen::db::ColumnValue& c) {
    if (c.type == worldgen::db::ValueType::null) return "NULL";
    if (c.type == worldgen::db::ValueType::integer) return d(c.integer);
    return c.bytes;
}
inline std::string table_hash(const Rows& rows) {
    std::string text;
    for (const Cells& r : rows) {
        for (std::size_t k = 0; k < r.size(); ++k) text += (k ? "|" : "") + cell_text(r[k]);
        text += "\n";
    }
    return worldgen::sha256_hex(std::string_view(text));
}
inline Rows table(const worldgen::db::WorldReader& r, const std::string& name) {
    if (!dt::has_table(r, name)) return {};
    return dt::rows(r, name.c_str());
}
// `<table> <rows> <hash>` for the five tables (the golden's `case <name> table` lines).
inline std::vector<std::string> table_lines(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    std::vector<std::string> out;
    for (const std::string& t : new_tables()) {
        const Rows rs = table(opened.value(), t);
        out.push_back(t + " " + d(static_cast<I64>(rs.size())) + " " + table_hash(rs));
    }
    return out;
}

struct God {
    I64 id = 0;
    int camp = 0, domain = 0;
    I64 race = 0;
};
struct Race {
    I64 id = 0;
    std::string key;
    int present = 0;
    std::optional<I64> awakening;
};
struct Star {
    I64 id = 0, god = 0;
    int role = 0, seq = 0;
    I64 gx = 0, gy = 0, ra = 0, dec = 0, mag = 0;
    int colour = 0;
};
struct World {
    std::map<std::string, std::string> meta;
    std::vector<God> gods;
    std::map<I64, Race> races;
    std::vector<DayRow> days;
    std::vector<std::array<I64, 5>> tides;   // tide, god, first_day, camp, kind
    Rows constellations;                      // god, tide, asterism, name, ra, dec, rotation, scale, stars, lines
    std::vector<Star> stars;
    std::vector<std::array<I64, 3>> lines;    // a, b, god
    I64 meta_int(const std::string& k) const {
        const auto it = meta.find(k);
        REQUIRE_MESSAGE(it != meta.end(), "meta " << k << " missing");
        return std::stoll(it->second);
    }
    bool ran_sky() const {
        const auto it = meta.find("stages");
        if (it == meta.end()) return false;
        std::istringstream in(it->second);
        for (std::string s; std::getline(in, s, ',');) {
            if (s == "sky") return true;
        }
        return false;
    }
};
inline int Ii(const Cells& c, std::size_t k) { return static_cast<int>(c[k].integer); }
inline World load_world(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE_MESSAGE(opened.ok(), "open " << path);
    const auto& r = opened.value();
    World w;
    for (const Cells& c : table(r, "meta")) w.meta[cell_text(c[0])] = cell_text(c[1]);
    for (const Cells& c : table(r, "god")) w.gods.push_back({c[0].integer, Ii(c, 2), Ii(c, 3), c[5].integer});
    for (const Cells& c : table(r, "race")) {
        Race x{c[0].integer, c[1].bytes, Ii(c, 9), std::nullopt};
        if (c[10].type != worldgen::db::ValueType::null) x.awakening = c[10].integer;
        w.races[x.id] = x;
    }
    for (const Cells& c : table(r, "sky_day")) {
        DayRow x{};
        for (std::size_t k = 0; k < 12; ++k) x[k] = c[k].integer;
        w.days.push_back(x);
    }
    for (const Cells& c : table(r, "sky_tide")) w.tides.push_back({c[0].integer, c[1].integer, c[2].integer, c[3].integer, c[4].integer});
    w.constellations = table(r, "sky_constellation");
    for (const Cells& c : table(r, "sky_star")) {
        w.stars.push_back({c[0].integer, c[1].integer, Ii(c, 2), Ii(c, 3), c[4].integer, c[5].integer, c[6].integer, c[7].integer,
                           c[8].integer, Ii(c, 9)});
    }
    for (const Cells& c : table(r, "sky_line")) w.lines.push_back({c[0].integer, c[1].integer, c[2].integer});
    return w;
}

// --- 7: separation ---------------------------------------------------------------------------------------------------------------
struct Vec3 {
    I64 x, y, z;
};
inline Vec3 unit_vec(I64 ra, I64 dec) {
    const I64 cd = cos_q30(dec, TURN), sd = sin_q30(dec, TURN);
    return {fdiv(cd * cos_q30(ra, TURN), Q30), fdiv(cd * sin_q30(ra, TURN), Q30), sd};
}
inline bool closer(const Vec3& a, const Vec3& b, I64 theta) { return a.x * b.x + a.y * b.y + a.z * b.z > cos_q30(theta, TURN) * Q30; }

// --- 5 and 19: invariants on stored rows --------------------------------------------------------------------------------------
inline std::vector<const God*> ordered_creators(const World& w) {
    std::vector<const God*> cs;
    for (const God& g : w.gods) {
        const auto it = w.races.find(g.race);
        if (g.domain == 1 && it != w.races.end() && it->second.present == 1) cs.push_back(&g);
    }
    std::sort(cs.begin(), cs.end(), [&](const God* a, const God* b) {
        const I64 ya = w.races.at(a->race).awakening.value_or(0), yb = w.races.at(b->race).awakening.value_or(0);
        return ya != yb ? ya < yb : a->race < b->race;
    });
    return cs;
}
inline bool full_pantheon(const World& w) {
    if (w.gods.size() != 15U) return false;
    std::map<int, int> n;
    for (const God& g : w.gods) ++n[g.domain];
    return n[4] == 1 && n[3] == 1 && n[9] == 1 && n[2] == 2;
}
inline bool connected(const std::vector<I64>& nodes, const std::vector<std::pair<I64, I64>>& edges) {
    if (nodes.empty()) return true;
    std::set<I64> seen = {nodes[0]};
    std::vector<I64> stack = {nodes[0]};
    while (!stack.empty()) {
        const I64 v = stack.back();
        stack.pop_back();
        for (const auto& [a, b] : edges) {
            const I64 o = a == v ? b : (b == v ? a : -1);
            if (o >= 0 && !seen.count(o)) {
                seen.insert(o);
                stack.push_back(o);
            }
        }
    }
    return seen.size() == nodes.size();
}
// Invariants 1 and 3 of 19 and the separations of 7 (19 invariant 4, the recomputation, is SK1, SK5 and SK10 of the
// reader and the reference's check-world). Every message names what failed.
inline std::vector<std::string> invariants(const World& w, const Tuning& t) {
    std::vector<std::string> bad;
    if (w.days.size() != static_cast<std::size_t>(DAYS)) bad.push_back("day rows " + d(static_cast<I64>(w.days.size())));
    const I64 M = w.meta_int("sky.moon_new_day");
    for (std::size_t i = 0; i < w.days.size(); ++i) {
        if (w.days[i] != day_row(t, static_cast<I64>(i) + 1, M)) {
            bad.push_back("day " + d(static_cast<I64>(i) + 1) + " differs from 4");
            break;
        }
    }
    if (!full_pantheon(w)) {
        if (!w.tides.empty() || !w.stars.empty()) bad.push_back("tide or star rows without a full pantheon");
        return bad;
    }
    if (w.tides.size() != static_cast<std::size_t>(TIDES)) {
        bad.push_back("tide rows " + d(static_cast<I64>(w.tides.size())));
        return bad;
    }
    std::map<I64, const God*> gid;
    for (const God& g : w.gods) gid[g.id] = &g;
    std::array<I64, 16> god_of{};
    std::array<int, 16> camp{};
    std::set<I64> seen;
    for (std::size_t i = 0; i < w.tides.size(); ++i) {
        const auto& r = w.tides[i];
        const I64 tt = static_cast<I64>(i) + 1;
        if (r[0] != tt || r[2] != TIDE_DAYS * (tt - 1) + 1 || !gid.count(r[1]) || r[3] != gid.at(r[1])->camp) {
            bad.push_back("tide " + d(tt) + " row");
            continue;
        }
        god_of[static_cast<std::size_t>(tt)] = r[1];
        camp[static_cast<std::size_t>(tt)] = static_cast<int>(r[3]);
        seen.insert(r[1]);
    }
    if (seen.size() != gid.size()) bad.push_back("H3: not every god once");
    if (!bad.empty()) return bad;
    const auto dom = [&](I64 tt) { return gid.at(god_of[static_cast<std::size_t>(tt)])->domain; };
    if (dom(8) != 4 || dom(12) != 3 || dom(13) != 9) bad.push_back("H1");
    for (I64 tt = 1; tt <= TIDES; ++tt) {
        if (dom(tt) == 2 && (tt < 4 || tt > 7)) bad.push_back("H2 at tide " + d(tt));
    }
    const I64 level = w.meta_int("sky.order_level");
    if (level <= 2) {
        for (I64 tt = 1; tt <= TIDES; ++tt) {
            const auto c = [&](I64 k) { return camp[static_cast<std::size_t>(fmod(tt - 1 + k, TIDES) + 1)]; };
            if (c(0) == c(1) && c(1) == c(2)) bad.push_back("H5 at tide " + d(tt));
        }
    }
    if (level == 1) {
        I64 last = 0;
        for (const God* g : ordered_creators(w)) {
            I64 at = 0;
            for (I64 tt = 1; tt <= TIDES; ++tt) {
                if (god_of[static_cast<std::size_t>(tt)] == g->id) at = tt;
            }
            if (at < last) bad.push_back("H4 at tide " + d(at));
            last = at;
        }
    }
    // figures: at least 3 stars, one heart brighter than every figure star, connected through its lines
    for (const God& g : w.gods) {
        std::vector<I64> nodes;
        I64 hearts = 0, heart_mag = 0, min_star_mag = 1000;
        for (const Star& s : w.stars) {
            if (s.god != g.id || (s.role != 1 && s.role != 2)) continue;
            nodes.push_back(s.id);
            if (s.role == 1) {
                ++hearts;
                heart_mag = s.mag;
            } else {
                min_star_mag = std::min(min_star_mag, s.mag);
            }
        }
        std::vector<std::pair<I64, I64>> edges;
        for (const auto& l : w.lines) {
            if (l[2] == g.id) edges.emplace_back(l[0], l[1]);
        }
        if (nodes.size() < 3U || hearts != 1 || heart_mag >= min_star_mag || !connected(nodes, edges)) {
            bad.push_back("figure of god " + d(g.id));
        }
    }
    // 7
    std::vector<Vec3> v;
    for (const Star& s : w.stars) v.push_back(unit_vec(s.ra, s.dec));
    for (std::size_t i = 0; i < w.stars.size(); ++i) {
        for (std::size_t j = i + 1; j < w.stars.size(); ++j) {
            const Star &a = w.stars[i], &b = w.stars[j];
            if (a.role == 4 || b.role == 4) continue;
            if (a.god == b.god && closer(v[i], v[j], t.at("star_gap_su"))) bad.push_back("stars s" + d(a.id) + " and s" + d(b.id) + " too close");
            if (a.god != b.god && closer(v[i], v[j], t.at("gap_min_su"))) bad.push_back("s" + d(a.id) + " and s" + d(b.id) + " overlap");
        }
    }
    // 6.2 (round 2): every centre in its tide's band (SK6 as amended)
    for (const Cells& c : w.constellations) {
        const I64 tide = c[1].integer, dec = c[5].integer;
        if (dec < band_dec_min(t, tide) || dec > band_dec_max(t, tide)) {
            bad.push_back("god " + d(c[0].integer) + " dec " + d(dec) + " outside the band of tide " + d(tide));
        }
    }
    return bad;
}
// Round 2 notes 4: the golden's `asterism shape <id> <stars> <lines> <heart>` (from the reference, which holds the notes'
// table and reads game/data/asterisms).
struct Shape {
    I64 stars = 0, lines = 0, heart = 0;
};
inline const std::map<std::string, Shape>& shapes() {
    static const std::map<std::string, Shape> m = [] {
        std::map<std::string, Shape> out;
        for (const std::string& l : golden_with("asterism shape ")) {
            const auto w = words(l);
            out[w[2]] = {std::stoll(w[3]), std::stoll(w[4]), std::stoll(w[5])};
        }
        return out;
    }();
    return m;
}
// Every constellation of a world with the shipped asterisms: its figure (roles 1 and 2) has the asterism's star count, its
// heart is star seq `heart`, and it has the asterism's line count.
inline std::vector<std::string> figure_problems(const World& w) {
    std::vector<std::string> bad;
    for (const Cells& c : w.constellations) {
        const I64 g = c[0].integer;
        const auto it = shapes().find(c[2].bytes);
        if (it == shapes().end()) {
            bad.push_back("god " + d(g) + ": asterism " + c[2].bytes + " not in the golden");
            continue;
        }
        I64 fig = 0, heart_seq = 0, nl = 0;
        for (const Star& s : w.stars) {
            if (s.god != g || (s.role != 1 && s.role != 2)) continue;
            ++fig;
            if (s.role == 1) heart_seq = s.seq;
        }
        for (const auto& l : w.lines) nl += l[2] == g ? 1 : 0;
        if (fig != it->second.stars || heart_seq != it->second.heart || nl != it->second.lines) {
            bad.push_back("god " + d(g) + " (" + c[2].bytes + "): figure " + d(fig) + " heart " + d(heart_seq) + " lines " + d(nl));
        }
    }
    return bad;
}
// SY5 (floor) and SY6 (height) with the shipped data.
inline std::vector<std::string> floor_problems(const World& w) {
    std::vector<std::string> bad;
    if (w.constellations.size() != 15U) bad.push_back("constellations " + d(static_cast<I64>(w.constellations.size())));
    std::set<std::string> names;
    I64 con_stars = 0;
    for (const Cells& c : w.constellations) {
        names.insert(c[3].bytes);
        const I64 g = c[0].integer;
        I64 fig = 0, loose = 0, nl = 0;
        for (const Star& s : w.stars) {
            if (s.god != g) continue;
            fig += (s.role == 1 || s.role == 2) ? 1 : 0;
            loose += s.role == 3 ? 1 : 0;
        }
        for (const auto& l : w.lines) nl += l[2] == g ? 1 : 0;
        if (fig < 5 || nl < 5 || loose < 1) bad.push_back("god " + d(g) + ": figure " + d(fig) + " lines " + d(nl) + " loose " + d(loose));
        // SY6 (round 2 notes 1, 2): the centre in its tide's shipped band, culminating at least 40 degrees (2800 su) at the
        // shipped latitude
        const Tuning st = shipped_tuning();
        const I64 tide = c[1].integer, dec = c[5].integer;
        if (dec < band_dec_min(st, tide) || dec > band_dec_max(st, tide)) bad.push_back("god " + d(g) + " dec " + d(dec));
        if (6300 - std::abs(st.at("latitude_su") - dec) < 2800) bad.push_back("god " + d(g) + " culminates below 40 degrees");
    }
    for (const Star& s : w.stars) con_stars += s.role != 4 ? 1 : 0;
    if (con_stars < 90) bad.push_back("constellation stars " + d(con_stars));
    if (names.size() != 15U) bad.push_back("distinct names " + d(static_cast<I64>(names.size())));
    return bad;
}

// --- 15: the [sky] block of a report text -------------------------------------------------------------------------------------
inline std::vector<std::string> sky_block(const std::string& report) {
    std::istringstream in(report);
    std::vector<std::string> out;
    bool on = false;
    for (std::string l; std::getline(in, l);) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        if (l == "[sky]") on = true;
        else if (on && !l.empty() && l[0] == '[') break;
        if (on && !l.empty()) out.push_back(l);
    }
    return out;
}

}  // namespace p608d_f
