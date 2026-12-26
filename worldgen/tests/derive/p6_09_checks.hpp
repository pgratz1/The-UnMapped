#pragma once

// P6-09 site plans (docs/specs/p6-09-site-plans.md r2): the test writer's checks, written from the spec and ported from the
// reference (worldgen/tests/reference/p6_09_structures_reference.py). Nothing here names the stage's API, so everything
// in this file runs before integration: the constants and field tables of 13 to 15, the data checks' messages, the
// small formulas of 6 and 7 (the golden's `vector` lines), the blob codec of 17.1, the golden readers, the rows of the
// nine tables of a world file, and the invariants of 25 with the floor SS11 of 26 by an independent scan of the rows.
// Readings of the spec are numbered T-n in docs/reviews/p6-09-tests-notes.md.

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_08d_checks.hpp"   // file_lines, words, d, source_path, read_fields (shared readers of the test files)

namespace p609_f {

using p608d_f::Cells;
using p608d_f::d;
using p608d_f::file_lines;
using p608d_f::I64;
using p608d_f::read_fields;
using p608d_f::Rows;
using p608d_f::source_path;
using p608d_f::words;
namespace dt = p603_f::detail;
using Map = std::map<std::string, I64>;   // a kit, a style or the tuning, by field name
using Pt = std::pair<I64, I64>;
using Rect = std::array<I64, 4>;

// --- constants (3, 16, 17, 21) ------------------------------------------------------------------------------------------------
// P6-09d (docs/specs/p6-09d-richer-holds.md r1): generator 0.60.0, report v19, schema 35 unchanged. The golden
// p6-09-structures.txt is re-recorded by the reference at 0.60.0, so the P6-09 tests run against 0.60.0.
inline constexpr const char* VERSION = "0.62.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)
inline constexpr const char* VERSION_BEFORE = "0.58.0";   // the identity golden p6-09-identity.txt
inline constexpr I64 SCHEMA = 37;   // P6-09a 10 (L-A2)
inline constexpr const char* REPORT_HEADER = "# worldgen report v22";
inline constexpr I64 STREAM_COUNT = 184;
inline constexpr I64 COORD_MAX = 4096;
inline const std::vector<std::pair<I64, std::string>>& streams() {
    static const std::vector<std::pair<I64, std::string>> s = {{181, "derive.structures.shape"}, {182, "derive.structures.grow"},
                                                               {183, "derive.structures.wear"}, {184, "derive.structures.rough"}};
    return s;
}
inline const std::vector<std::string>& new_tables() {
    static const std::vector<std::string> t = {"structure_kit", "structure_style", "structure_digger", "structure", "structure_site", "structure_level", "structure_room", "structure_link", "structure_item"};
    return t;
}
inline const std::vector<std::string>& type_words() {   // index 1..13 (4.3)
    static const std::vector<std::string> w = {"", "tower", "shrine", "temple", "sanctum", "seat", "outpost", "lair", "mine", "undercroft", "tomb", "necropolis", "barrow", "hold"};
    return w;
}
inline I64 type_of(const std::string& word) {
    const auto& w = type_words();
    return static_cast<I64>(std::find(w.begin(), w.end(), word) - w.begin());
}
struct Field {
    std::string name;
    I64 lo = 0, hi = 0, shipped = 0;
};
inline const std::vector<Field>& kit_fields() {   // 13: 30 fields (shipped values are per kit: the fixture files)
    static const std::vector<Field> f = {
        {"family", 1, 5, 0}, {"top", -1, 0, 0}, {"up_min", 0, 6, 0}, {"up_max", 0, 6, 0},
        {"core", 0, 2, 0}, {"cellar", 0, 1, 0}, {"yard", 0, 32, 0}, {"count_min", 0, 12, 0},
        {"count_max", 0, 12, 0}, {"span_min", 0, 60, 0}, {"span_max", 0, 60, 0}, {"sub_min", 0, 8, 0},
        {"sub_max", 0, 8, 0}, {"gap_min", 0, 30, 0}, {"gap_max", 0, 30, 0}, {"room_min", 1, 8, 0},
        {"room_max", 1, 12, 0}, {"main_min", 1, 12, 0}, {"main_max", 1, 16, 0}, {"vault", 1, 4, 0},
        {"branch", 0, 1000, 0}, {"extent", 0, 64, 0}, {"loops_max", 0, 4, 0}, {"loop_permille", 0, 1000, 0},
        {"shape", 1, 5, 0}, {"descent", 0, 3, 0}, {"inhabitant_last", 0, 1, 0}, {"hidden", 0, 1, 0},
        {"sealed_door", 0, 1, 0}, {"burrows", 0, 1, 0},
    };
    return f;
}
inline const std::vector<Field>& style_fields() {   // 14: 6 fields; shipped = the constants of race 0
    static const std::vector<Field> f = {
        {"scale", 400, 1500, 1000}, {"built", 1, 6, 1}, {"descent", 1, 3, 1}, {"storeys_add", -2, 2, 0},
        {"storey_dm", 20, 60, 35}, {"hall_m", 2, 32, 10},
    };
    return f;
}
// 15: the 42 fields of derive.structures at 0.59.0 (39 of r2, great_min of ruling R2-1, great_rank of R3-2 and great_count
// of R4-2), then the eight optional fields of P6-09d 10 (50 fields at r2) and the thirteen of P6-09d r3 10 (63 fields).
inline constexpr std::size_t FIELDS_059 = 42;
inline constexpr std::size_t FIELDS_060 = 50;   // P6-09d r2: a 50-line file is the first 50 fields
inline constexpr std::size_t FIELDS_060_R3 = 63;   // P6-09d r3: a 63-line file (fixture holds-r3) is the first 63 fields
inline const std::vector<Field>& fields() {
    static const std::vector<Field> f = {
        {"entry_search", 0, 64, 64}, {"road_reach_cells", 0, 8, 3}, {"threshold_m", 2, 16, 4},
        {"attempts", 1, 8, 8}, {"split_permille", 0, 1000, 350}, {"split_depth", 1, 5, 4},
        {"niche_permille", 0, 1000, 400}, {"ore_sample_m", 16, 256, 64}, {"quarter_pop_2", 0, 1000000, 1000},   // R4-3 (was 3000)
        {"quarter_pop_3", 0, 1000000, 3000},   // R4-3 (was 8000)
        {"quarter_levels_max", 1, 3, 3}, {"necropolis_spine", 1, 16, 4},
        {"catacomb_tombs", 2, 64, 12}, {"catacomb_pop", 0, 1000000, 15000}, {"catacomb_years", 0, 12000, 12000},
        {"catacomb_levels", 2, 4, 2}, {"catacomb_galleries", 0, 4, 2}, {"collapse_2", 0, 1000, 150},
        {"collapse_3", 0, 1000, 350}, {"collapse_4", 0, 1000, 600}, {"damage_2", 0, 1000, 200},
        {"damage_3", 0, 1000, 400}, {"damage_4", 0, 1000, 600}, {"cavein_2", 0, 1000, 100},
        {"cavein_3", 0, 1000, 250}, {"cavein_4", 0, 1000, 450}, {"storeys_lost_2", 0, 6, 1},
        {"storeys_lost_3", 0, 6, 2}, {"storeys_lost_4", 0, 6, 6}, {"burrow_reach", 0, 16, 8},
        {"burrow_joins", 0, 4, 2}, {"burrow_vault_permille", 0, 1000, 500}, {"burrow_cross", 0, 1, 1},
        {"burrow_mouth_min", 1, 32, 4}, {"burrow_mouth_max", 1, 32, 16}, {"fallen_site_endings", 0, 65535, 816},
        {"veil", 0, 1, 1}, {"floor_great", 0, 1, 1}, {"great_add", 0, 8, 4},
        {"great_min", 0, 64, 12},   // R2-1 (T-31: 0 switches the rule off)
        {"great_rank", 0, 1, 1},    // R3-2: 0 = the order (T, prizes, -owner id), 1 = (prizes, T, -owner id); R4-1: shipped 1
        {"great_count", 1, 8, 3},   // R4-2: the most great dungeons of a world
        // P6-09d 10, in the file's order after great_count; each is optional (absent_060 below)
        {"hold_rich", 0, 1, 1}, {"hold_floor", 0, 1, 1}, {"hold_room_people", 1, 1000000, 1000},
        {"hold_rooms_min", 0, 16, 4}, {"hold_rooms_max", 0, 16, 10}, {"hold_hub_permille", 250, 1000, 600},
        {"hold_hub_search", 0, 32, 16}, {"hold_wear", 0, 2, 2},   // r3 9.1: 2 = plan rows and galleries may collapse
        // P6-09d r3 10, in the file's order after hold_wear; each is optional
        {"hold_forms", 0, 1, 1}, {"hold_reach_permille", 500, 1500, 1000}, {"hold_leg_max", 8, 64, 40},
        {"hold_hub_shift_min", 0, 16, 5}, {"hold_hub_shift_max", 0, 16, 10}, {"hold_rough_loops", 0, 4, 3},
        {"hold_rough_loop_permille", 0, 1000, 600}, {"hold_row_long_max", 2, 32, 16}, {"hold_row_deep_max", 1, 16, 7},   // r4: shipped 7, absent 6
        {"hold_cellars", 0, 1, 1}, {"hold_cellar_rooms", 0, 16, 3}, {"hold_sink_levels", 0, 6, 5}, {"hold_items", 0, 1, 1},
        // P6-09d r4 10, after hold_items; each is optional (65 fields)
        {"hold_join_chain", 0, 1, 1}, {"hold_den_deep_min", 1, 4, 2},
    };
    return f;
}
// P6-09d 10: the value an absent optional field takes (the switches 0, the others their shipped value): the eight
// fields of r2 and the thirteen of r3 (hold_forms, hold_cellars, hold_sink_levels and hold_items are the switches).
inline const Map& absent_060() {
    static const Map m = {{"hold_rich", 0}, {"hold_floor", 0}, {"hold_room_people", 1000}, {"hold_rooms_min", 4}, {"hold_rooms_max", 10},
                          {"hold_hub_permille", 600}, {"hold_hub_search", 16}, {"hold_wear", 0},
                          {"hold_forms", 0}, {"hold_reach_permille", 1000}, {"hold_leg_max", 40}, {"hold_hub_shift_min", 5},
                          {"hold_hub_shift_max", 10}, {"hold_rough_loops", 3}, {"hold_rough_loop_permille", 600},
                          {"hold_row_long_max", 16}, {"hold_row_deep_max", 6}, {"hold_cellars", 0}, {"hold_cellar_rooms", 3},
                          {"hold_sink_levels", 0}, {"hold_items", 0},
                          {"hold_join_chain", 0}, {"hold_den_deep_min", 1}};   // r4: the two fields of 8.2 and 7.4
    return m;
}
inline constexpr std::size_t COUNTERS_059 = 11;
inline constexpr std::size_t COUNTERS_060 = 15;
inline const std::vector<std::string>& counters() {   // 17.3, then the four of P6-09d 12 and the four of P6-09d r3 12
    static const std::vector<std::string> c = {"count", "unplanned", "entry_unplaced", "threshold_wet", "ground_relaxed", "rooms_dropped", "frontier", "great", "catacombs", "burrows", "burrow_unplaced",
                                               "hold_sunk", "hold_unroomed", "hold_bare", "hold_floored",
                                               "hold_joined", "hold_cellar_levels", "hold_wear_floor", "hold_strongrooms"};
    return c;
}
inline std::vector<std::string> meta_keys() {   // 17.3 with R2-1, R3-2 and R4-2 and P6-09d 12 (r4): 65 + 19 = 84 keys in key order
    std::vector<std::string> k;
    for (const Field& f : fields()) k.push_back("structures." + f.name);
    for (const std::string& c : counters()) k.push_back("structures." + c);
    std::sort(k.begin(), k.end());
    return k;
}

// --- fixtures (27.4): worldgen/tests/data/structures/<name>/ --------------------------------------------------------------------
// The P6-09d fixtures (holds-off, holds-nowear, holds-tight) lie under worldgen/tests/data/holds/.
inline std::string fixture_dir(const std::string& name) {
    return source_path((name.rfind("holds-", 0) == 0 ? "worldgen/tests/data/holds/" : "worldgen/tests/data/structures/") + name);
}
inline std::string tuning_path(const std::string& name) { return fixture_dir(name) + "/derive/structures.toml"; }
inline std::string kit_path(const std::string& name, const std::string& word) { return fixture_dir(name) + "/structure_kits/" + word + ".toml"; }
inline Map fields_of(const std::string& path) {
    Map m;
    for (const auto& [k, v] : read_fields(path)) m[k] = v;
    return m;
}
// A fixture's tuning: its file, and for an optional field of P6-09d the file lacks (structures-deep, -dug and -flat keep
// their 42 lines, spec P6-09d 19) the absent value.
inline Map fixture_tuning(const std::string& name) {
    Map m = fields_of(tuning_path(name));
    for (const auto& [k, v] : absent_060()) m.emplace(k, v);
    return m;
}
inline Map fixture_kit(const std::string& name, const std::string& word) { return fields_of(kit_path(name, word)); }
inline Map shipped_tuning() { return fixture_tuning("structures-small"); }
inline Map shipped_kit(const std::string& word) { return fixture_kit("structures-small", word); }
// digs.txt of a fixture: "shipped", "all" or "none" (13.1, 27.4).
inline std::string fixture_digs(const std::string& name) { return file_lines(fixture_dir(name) + "/digs.txt").at(0); }

// --- data checks (13, 15) -------------------------------------------------------------------------------------------------------
inline bool in_range(const std::vector<Field>& fs, const Map& m) {
    for (const Field& f : fs) {
        const auto it = m.find(f.name);
        if (it == m.end() || it->second < f.lo || it->second > f.hi) return false;
    }
    return true;
}
// structure_kit_values: "" or `structure_kit <word>: <messages joined by "; ">` (T-1).
inline std::string kit_problem(const std::string& word, const Map& k) {
    std::vector<std::string> m;
    const auto g = [&k](const char* n) { return k.at(n); };
    for (const char* p : {"up", "count", "span", "sub", "gap", "room", "main"}) {
        const std::string s(p);
        if (k.at(s + "_min") > k.at(s + "_max")) m.push_back(s + "_min above " + s + "_max");
    }
    const I64 fam = g("family");
    const bool storeys = g("up_max") > 0 || g("cellar") == 1;
    if ((fam == 5) != (word == "hold")) m.emplace_back("family 5 is the hold's");
    if (g("core") > 0 && !storeys) m.emplace_back("core without storeys");
    if (storeys && g("core") == 0) m.emplace_back("storeys without core");
    if ((storeys || g("yard") > 0) && fam != 1) m.emplace_back("storeys outside a building");
    if (g("yard") > 0 && g("top") != 0) m.emplace_back("yard below the top");
    if (fam == 1 && g("span_min") < 4) m.emplace_back("footprint too small");
    if (g("yard") > 0 && g("span_max") > g("yard")) m.emplace_back("footprint above the yard");
    bool counts = false;
    for (const char* n : {"count_min", "count_max", "sub_min", "sub_max", "gap_min", "gap_max", "branch", "extent"}) counts = counts || g(n) != 0;
    if (fam == 1 && counts) m.emplace_back("built with counts");
    if ((fam == 2 || fam == 5) && !(g("count_min") >= 1 && g("span_min") >= 1 && g("sub_min") >= 1 && g("gap_min") >= 1))
        m.emplace_back("mine without drifts");
    if (fam == 3 && !(g("count_min") >= 1 && g("extent") >= 4 && g("span_min") == 0 && g("span_max") == 0 && g("sub_min") == 0 && g("sub_max") == 0))
        m.emplace_back("cavern without extent");
    if (fam == 4 && !(g("count_min") >= 1 && g("span_min") >= 2 && g("extent") >= 4)) m.emplace_back("crypt without galleries");
    if (g("sealed_door") == 1 && fam != 4) m.emplace_back("sealed door outside a crypt");
    if (g("shape") != 1 && g("shape") != 2 && g("shape") != 5) m.emplace_back("shape outside {1, 2, 5}");
    if (!(g("yard") == 0 || (g("yard") >= 4 && g("yard") <= 32))) m.emplace_back("yard outside {0, 4..32}");
    if (!(g("extent") == 0 || (g("extent") >= 4 && g("extent") <= 64))) m.emplace_back("extent outside {0, 4..64}");
    if (m.empty()) return "";
    std::string out = "structure_kit " + word + ": ";
    for (std::size_t i = 0; i < m.size(); ++i) out += (i ? "; " : "") + m[i];
    return out;
}
// structures_order: the messages, each with the prefix `structures: ` (15).
inline std::vector<std::string> structures_order(const Map& t) {
    std::vector<std::string> m;
    if (t.at("quarter_pop_2") > t.at("quarter_pop_3")) m.emplace_back("structures: quarter_pop_2 is above quarter_pop_3");
    const std::vector<std::pair<std::string, std::string>> runs = {{"collapse", "collapse chances"}, {"damage", "damage chances"},
                                                                   {"cavein", "cavein chances"}, {"storeys_lost", "lost storeys"}};
    for (const auto& [n, w] : runs) {
        if (!(t.at(n + "_2") <= t.at(n + "_3") && t.at(n + "_3") <= t.at(n + "_4"))) m.push_back("structures: " + w + " descend");
    }
    if (t.at("burrow_mouth_min") > t.at("burrow_mouth_max")) m.emplace_back("structures: burrow_mouth_min is above burrow_mouth_max");
    if (t.at("hold_rooms_min") > t.at("hold_rooms_max")) m.emplace_back("structures: hold_rooms_min is above hold_rooms_max");   // P6-09d 10
    // P6-09d r3 10: the two new messages, after it and in this order; the sink bound is tested only when it is not 0
    if (t.at("hold_hub_shift_min") > t.at("hold_hub_shift_max")) m.emplace_back("structures: hold_hub_shift_min is above hold_hub_shift_max");
    if (t.at("hold_sink_levels") > 0 && t.at("hold_sink_levels") < t.at("quarter_levels_max")) m.emplace_back("structures: hold_sink_levels is below quarter_levels_max");
    return m;
}

// --- the small formulas (6, 7, 9.3, 10, 12.2) --------------------------------------------------------------------------------------
inline I64 fdiv(I64 a, I64 b) { return p608d_f::fdiv(a, b); }
inline I64 rnd(I64 a, I64 n) { return fdiv(2 * a + n, 2 * n); }
inline I64 iabs(I64 x) { return x < 0 ? -x : x; }
inline I64 isqrt(I64 n) {
    I64 r = 0;
    while ((r + 1) * (r + 1) <= n) ++r;
    return r;
}
inline const std::array<Pt, 4>& cardinals() {
    static const std::array<Pt, 4> c = {Pt{0, -1}, Pt{1, 0}, Pt{0, 1}, Pt{-1, 0}};
    return c;
}
inline int card(Pt v) {   // 6: the cardinal of a vector; ties and zero to north-south, zero to north
    if (iabs(v.first) > iabs(v.second)) return v.first > 0 ? 1 : 3;
    return v.second > 0 ? 2 : 0;
}
inline std::pair<Pt, Pt> frame(int facing) {   // (F, R) of facing d: F points in
    const int phi = (facing + 2) % 4;
    return {cardinals()[static_cast<std::size_t>(phi)], cardinals()[static_cast<std::size_t>((phi + 1) % 4)]};
}
inline Pt local_to_plan(Pt en, int facing, I64 a, I64 b) {
    const auto [F, R] = frame(facing);
    return {en.first + a * F.first + b * R.first, en.second + a * F.second + b * R.second};
}
inline Rect room_rect(Pt en, int facing, const Rect& rc) {   // rc in steps of 2 m: (f0, r0, f1, r1)
    const Pt p = local_to_plan(en, facing, 2 * rc[0], 2 * rc[1]), q = local_to_plan(en, facing, 2 * rc[2], 2 * rc[3]);
    return {std::min(p.first, q.first), std::min(p.second, q.second), std::max(p.first, q.first), std::max(p.second, q.second)};
}
inline Rect entry_rect(Pt size, Pt at) {   // 7.2: the entry room centred on the local point `at`
    const I64 f0 = fdiv(at.first - size.first + 1, 2), r0 = fdiv(at.second - size.second + 1, 2);
    return {f0, r0, f0 + size.first, r0 + size.second};
}
inline bool overlap(const Rect& a, const Rect& b) { return a[0] < b[2] && b[0] < a[2] && a[1] < b[3] && b[1] < a[3]; }
inline Pt slide_range(const Rect& p, Pt size, int sigma) {
    return sigma == 0 || sigma == 2 ? Pt{1 - size.second, p[3] - p[1] - 1} : Pt{1 - size.first, p[2] - p[0] - 1};
}
inline I64 centred(const Rect& p, Pt size, int sigma) {
    return sigma == 0 || sigma == 2 ? fdiv(p[3] - p[1] - size.second, 2) : fdiv(p[2] - p[0] - size.first, 2);
}
struct Attached {
    Rect rc{};
    std::optional<Rect> corridor;
    I64 m = 0;
};
inline Attached attach(const Rect& p, Pt size, int sigma, I64 gamma, I64 s) {   // 7.3
    const I64 wf = size.first, wr = size.second;
    I64 f0 = 0, r0 = 0;
    if (sigma == 0) {
        f0 = p[2] + gamma;
        r0 = p[1] + s;
    } else if (sigma == 2) {
        f0 = p[0] - gamma - wf;
        r0 = p[1] + s;
    } else if (sigma == 1) {
        r0 = p[3] + gamma;
        f0 = p[0] + s;
    } else {
        r0 = p[1] - gamma - wr;
        f0 = p[0] + s;
    }
    Attached out;
    out.rc = {f0, r0, f0 + wf, r0 + wr};
    out.m = sigma == 0 || sigma == 2 ? fdiv(std::max(p[1], r0) + std::min(p[3], r0 + wr) - 1, 2)
                                     : fdiv(std::max(p[0], f0) + std::min(p[2], f0 + wf) - 1, 2);
    const I64 m = out.m;
    if (gamma > 0) {
        if (sigma == 0) out.corridor = Rect{p[2], m, f0, m + 1};
        if (sigma == 2) out.corridor = Rect{f0 + wf, m, p[0], m + 1};
        if (sigma == 1) out.corridor = Rect{m, p[3], m + 1, r0};
        if (sigma == 3) out.corridor = Rect{m, r0 + wr, m + 1, p[1]};
    }
    return out;
}
inline Pt door_point(const Rect& p, int sigma, I64 m) {   // local metres, on p's wall
    if (sigma == 0) return {2 * p[2], 2 * m + 1};
    if (sigma == 2) return {2 * p[0], 2 * m + 1};
    if (sigma == 1) return {2 * m + 1, 2 * p[3]};
    return {2 * m + 1, 2 * p[1]};
}
inline Pt far_point(const Rect& c, int sigma, I64 m) {   // the matching point on c's wall
    if (sigma == 0) return {2 * c[0], 2 * m + 1};
    if (sigma == 2) return {2 * c[2], 2 * m + 1};
    if (sigma == 1) return {2 * m + 1, 2 * c[1]};
    return {2 * m + 1, 2 * c[3]};
}
// 7.8: the inner points of a passage of gap gamma; lateral(j) = pick(...) - 1.
inline std::vector<Pt> winding(const Rect& p, int sigma, I64 m, I64 gamma, const std::function<I64(I64)>& lateral) {
    const I64 q = std::max<I64>(1, (gamma + 15) / 16);
    std::vector<Pt> out;
    for (I64 j = 1; j <= (gamma - 1) / q; ++j) {
        const I64 lat = 2 * m + 1 + lateral(j), along = 2 * q * j;
        if (sigma == 0) out.emplace_back(2 * p[2] + along, lat);
        if (sigma == 2) out.emplace_back(2 * p[0] - along, lat);
        if (sigma == 1) out.emplace_back(lat, 2 * p[3] + along);
        if (sigma == 3) out.emplace_back(lat, 2 * p[1] - along);
    }
    return out;
}
// 7.8: the outline of the step rectangle rc in local metres; cut(c, axis, n) = pick(draw, n).
inline std::vector<Pt> outline(const Rect& rc, const std::function<I64(int, int, I64)>& cut) {
    const I64 F0 = 2 * rc[0], R0 = 2 * rc[1], F1 = 2 * rc[2], R1 = 2 * rc[3];
    std::array<I64, 4> cf{}, cr{};
    const I64 S = std::max<I64>(1, std::min(F1 - F0, R1 - R0) / 3);   // R2-3: both cuts are bounded by the shorter side
    for (int c = 0; c < 4; ++c) {
        cf[static_cast<std::size_t>(c)] = 1 + cut(c, 0, S);
        cr[static_cast<std::size_t>(c)] = 1 + cut(c, 1, S);
    }
    const std::array<Pt, 8> pts = {Pt{F0 + cf[0], R0}, Pt{F1 - cf[1], R0}, Pt{F1, R0 + cr[1]}, Pt{F1, R1 - cr[2]},
                                   Pt{F1 - cf[2], R1}, Pt{F0 + cf[3], R1}, Pt{F0, R1 - cr[3]}, Pt{F0, R0 + cr[0]}};
    std::vector<Pt> out;
    for (const Pt& q : pts) {
        if (out.empty() || out.back() != q) out.push_back(q);
    }
    if (out.size() > 1 && out.back() == out.front()) out.pop_back();
    return out;
}
inline I64 junction_count(I64 drifts) { return (2 * drifts + 2) / 3; }   // 7.6
inline I64 quarter_levels(const Map& t, I64 pop, I64 galleries) {   // 10.3
    if (galleries == 0) return 0;
    return std::min<I64>({t.at("quarter_levels_max"), I64{1} + (pop >= t.at("quarter_pop_2") ? 1 : 0) + (pop >= t.at("quarter_pop_3") ? 1 : 0), galleries});
}
inline I64 gate_hall_half(I64 hall_m, I64 m2) { return std::max<I64>(2, (std::min(hall_m, isqrt(m2) * 707 / 1000) / 2) * 2); }   // 10.1
inline I64 decay_band(const std::array<I64, 3>& years, I64 age) {   // P6-08 13
    I64 b = 1;
    for (const I64 y : years) b += y <= age ? 1 : 0;
    return b;
}
inline std::pair<I64, I64> catacomb_rule(const Map& t, I64 tombs, I64 pop, I64 age, I64 T) {   // 9.3: (flag, T_c)
    const bool cat = tombs >= t.at("catacomb_tombs") || (tombs >= 2 && (pop >= t.at("catacomb_pop") || age >= t.at("catacomb_years")));
    if (!cat) return {0, T};
    return {1, std::min<I64>(4, std::max(T, t.at("catacomb_levels") + (tombs >= 2 * t.at("catacomb_tombs") ? 1 : 0)))};
}
// 9.3 with R2-2: the ordinal of each tomb, in the order given; `rows` gives dungeon.levels of the tombs that have a row.
inline std::vector<I64> tomb_ordinals(const std::vector<I64>& tombs, const std::map<I64, I64>& rows, bool catacomb, I64 T, I64 Tc) {
    std::vector<I64> out;
    I64 k = 0;
    for (const I64 tomb : tombs) {
        const auto row = rows.find(tomb);
        if (row != rows.end()) {
            out.push_back(catacomb ? Tc - (T - row->second) : row->second);
        } else {
            out.push_back(catacomb ? 1 + (k % Tc) : 1);   // R2-2: the plain line fills every level, the deepest included
            ++k;
        }
    }
    return out;
}
inline bool level_rough(I64 family, I64 shape) { return family == 3 || ((family == 2 || family == 4 || family == 5) && (shape == 2 || shape == 4)); }

// --- the blob codec (17.1; P6-08 4): a varint count, the first point, then deltas, all zigzag ---------------------------------------
inline std::string encode_points(const std::vector<Pt>& pts) {
    std::string out;
    if (pts.empty()) return out;
    const auto leb = [&out](std::uint64_t v) {
        do {
            const std::uint8_t c = static_cast<std::uint8_t>(v & 0x7FU);
            v >>= 7U;
            out.push_back(static_cast<char>(v != 0 ? (c | 0x80U) : c));
        } while (v != 0);
    };
    const auto zz = [](I64 a) { return static_cast<std::uint64_t>(a >= 0 ? 2 * a : -2 * a - 1); };
    leb(static_cast<std::uint64_t>(pts.size()));
    I64 px = 0, py = 0;
    for (const Pt& p : pts) {
        leb(zz(p.first - px));
        leb(zz(p.second - py));
        px = p.first;
        py = p.second;
    }
    return out;
}
// The strict decoder (T-27): nullopt for a non-minimal varint, a short blob, trailing bytes or a count of 0; zero bytes = no points.
inline std::optional<std::vector<Pt>> decode_points(const std::string& b) {
    std::vector<Pt> pts;
    if (b.empty()) return pts;
    std::size_t pos = 0;
    bool bad = false;
    const auto var = [&]() -> std::uint64_t {
        std::uint64_t v = 0;
        unsigned sh = 0;
        for (;;) {
            if (pos >= b.size() || sh > 56U) {
                bad = true;
                return 0;
            }
            const std::uint8_t c = static_cast<std::uint8_t>(b[pos++]);
            v |= static_cast<std::uint64_t>(c & 0x7FU) << sh;
            sh += 7U;
            if ((c & 0x80U) == 0U) {
                if (c == 0U && sh > 7U) bad = true;
                return v;
            }
        }
    };
    const auto un = [](std::uint64_t z) { return z % 2U == 0U ? static_cast<I64>(z >> 1U) : -static_cast<I64>((z + 1U) >> 1U); };
    const std::uint64_t n = var();
    if (bad || n == 0U || n > 4096U) return std::nullopt;
    I64 px = 0, py = 0;
    for (std::uint64_t i = 0; i < n; ++i) {
        const std::uint64_t zx = var(), zy = var();
        if (bad) return std::nullopt;
        px += un(zx);
        py += un(zy);
        pts.emplace_back(px, py);
    }
    if (pos != b.size()) return std::nullopt;
    return pts;
}
inline std::string hex(const std::string& bytes) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    for (const char ch : bytes) {
        const std::uint8_t c = static_cast<std::uint8_t>(ch);
        out.push_back(digits[c >> 4U]);
        out.push_back(digits[c & 0x0FU]);
    }
    return out;
}
inline std::string pts_text(const std::vector<Pt>& pts) {
    std::string s;
    for (std::size_t i = 0; i < pts.size(); ++i) s += (i ? " " : "") + d(pts[i].first) + " " + d(pts[i].second);
    return s.empty() ? "-" : s;
}
inline std::string rect_text(const Rect& r) { return d(r[0]) + " " + d(r[1]) + " " + d(r[2]) + " " + d(r[3]); }

// The golden's `vector` lines other than the keyed draws (`vector draw`, the engine's: p609api::engine_draw), in the
// reference's order and text.
inline std::vector<std::string> vectors() {
    std::vector<std::string> L;
    const std::vector<Pt> rn = {{0, 2}, {1, 2}, {3, 2}, {-1, 2}, {-3, 2}, {7, 4}, {-7, 4}, {5000, 1000}, {-5500, 1000}, {9, 1000}};
    for (const Pt& p : rn) L.push_back("rnd " + d(p.first) + " " + d(p.second) + " : " + d(rnd(p.first, p.second)));
    const std::vector<Pt> cv = {{0, 0}, {0, -5}, {5, 0}, {0, 5}, {-5, 0}, {3, -3}, {3, 3}, {-3, 3}, {-3, -3}, {-4, 3}, {4, -5}, {1, 2}, {-2, -1}};
    for (const Pt& v : cv) L.push_back("card " + d(v.first) + " " + d(v.second) + " : " + d(card(v)));
    for (int f = 0; f < 4; ++f) {
        const auto [F, R] = frame(f);
        L.push_back("frame " + d(f) + " : " + d(F.first) + " " + d(F.second) + " " + d(R.first) + " " + d(R.second));
        for (const Pt& ab : std::vector<Pt>{{0, 0}, {3, 1}, {-2, 5}}) {
            const Pt p = local_to_plan({10, -20}, f, ab.first, ab.second);
            L.push_back("local " + d(f) + " en 10 -20 f " + d(ab.first) + " b " + d(ab.second) + " : " + d(p.first) + " " + d(p.second));
        }
        L.push_back("room_rect " + d(f) + " en 10 -20 steps 0 -2 3 1 : " + rect_text(room_rect({10, -20}, f, {0, -2, 3, 1})));
    }
    for (const Pt& size : std::vector<Pt>{{3, 3}, {4, 4}, {2, 5}, {1, 1}, {6, 2}}) {
        for (const Pt& at : std::vector<Pt>{{0, 0}, {-7, 0}, {5, 3}, {-4, -9}, {1, -1}}) {
            L.push_back("entry_rect " + d(size.first) + " " + d(size.second) + " at " + d(at.first) + " " + d(at.second) + " : " +
                        rect_text(entry_rect(size, at)));
        }
    }
    const Rect prc = {0, -2, 4, 2};
    for (int sigma = 0; sigma < 4; ++sigma) {
        for (const Pt& size : std::vector<Pt>{{2, 2}, {3, 5}}) {
            const Pt lh = slide_range(prc, size, sigma);
            const I64 mid = centred(prc, size, sigma);
            const std::string head = d(sigma) + " size " + d(size.first) + " " + d(size.second);
            L.push_back("slide " + head + " : " + d(lh.first) + " " + d(lh.second) + " centred " + d(mid));
            for (const I64 gamma : {I64{0}, I64{1}, I64{3}}) {
                for (const I64 s : {lh.first, mid, lh.second}) {
                    const Attached a = attach(prc, size, sigma, gamma, s);
                    const Pt dp = door_point(prc, sigma, a.m), fp = far_point(a.rc, sigma, a.m);
                    L.push_back("attach " + head + " gap " + d(gamma) + " s " + d(s) + " : rect " + rect_text(a.rc) + " corridor " +
                                (a.corridor ? rect_text(*a.corridor) : std::string("-")) + " m " + d(a.m) + " door " + d(dp.first) + " " +
                                d(dp.second) + " far " + d(fp.first) + " " + d(fp.second));
                }
            }
        }
    }
    const std::vector<std::pair<Rect, Rect>> ov = {{{0, 0, 2, 2}, {2, 0, 4, 2}}, {{0, 0, 2, 2}, {1, 1, 3, 3}}, {{0, 0, 2, 2}, {0, 2, 2, 4}}, {{0, 0, 4, 4}, {1, 1, 2, 2}}};
    for (const auto& [a, b] : ov) L.push_back("overlap " + rect_text(a) + " / " + rect_text(b) + " : " + d(overlap(a, b) ? 1 : 0));
    for (I64 nd = 1; nd <= 9; ++nd) L.push_back("junctions " + d(nd) + " : " + d(junction_count(nd)));
    const Map t = shipped_tuning();
    for (const I64 pop : {I64{0}, t.at("quarter_pop_2") - 1, t.at("quarter_pop_2"), t.at("quarter_pop_3") - 1, t.at("quarter_pop_3"), I64{100000}}) {
        for (const I64 G : {I64{0}, I64{1}, I64{2}, I64{3}, I64{7}}) {
            L.push_back("quarter_levels pop " + d(pop) + " galleries " + d(G) + " : " + d(quarter_levels(t, pop, G)));
        }
    }
    for (const I64 hall : {I64{10}, I64{14}, I64{6}}) {
        for (const I64 m2 : {I64{0}, I64{16}, I64{100}, I64{400}, I64{900}, I64{10000}}) {
            L.push_back("gate_hall hall_m " + d(hall) + " m2 " + d(m2) + " : " + d(gate_hall_half(hall, m2)));
        }
    }
    for (const I64 age : {I64{0}, I64{299}, I64{300}, I64{999}, I64{1000}, I64{2499}, I64{2500}, I64{9000}}) {
        L.push_back("decay_band 300 1000 2500 age " + d(age) + " : " + d(decay_band({300, 1000, 2500}, age)));
    }
    for (const I64 n : {I64{1}, t.at("catacomb_tombs") - 1, t.at("catacomb_tombs"), I64{20}}) {
        for (const I64 pop : {I64{0}, t.at("catacomb_pop")}) {
            for (const I64 age : {I64{0}, t.at("catacomb_years")}) {
                for (const I64 T : {I64{1}, I64{2}, I64{4}}) {
                    const auto [c, Tc] = catacomb_rule(t, n, pop, age, T);
                    L.push_back("catacomb tombs " + d(n) + " pop " + d(pop) + " years " + d(age) + " levels " + d(T) + " : " + d(c) + " " + d(Tc));
                }
            }
        }
    }
    const std::vector<std::vector<Pt>> blobs = {{}, {{0, 0}}, {{1, 2}, {-3, 4}, {-3, -200}}, {{4096, -4096}, {0, 0}, {63, 64}, {-64, -65}}};
    for (const auto& pts : blobs) {
        const std::string h = hex(encode_points(pts));
        L.push_back("blob " + pts_text(pts) + " : " + (h.empty() ? std::string("-") : h));
    }
    {   // R2-2: eight tombs; `rows` gives dungeon.levels
        struct OrdinalCase {
            bool catacomb;
            I64 T, Tc;
            std::map<I64, I64> rows;
        };
        const std::vector<OrdinalCase> cases = {{false, 1, 1, {}},      {false, 2, 2, {{2, 2}}},        {true, 1, 2, {}},
                                                {true, 1, 2, {{3, 1}}}, {true, 1, 3, {}},               {true, 2, 3, {{1, 2}, {4, 1}}},
                                                {true, 3, 4, {{2, 3}, {5, 1}}}, {true, 4, 4, {{7, 4}}}};
        for (const OrdinalCase& oc : cases) {
            std::string rows_text, ords;
            for (const auto& [tomb, lv] : oc.rows) rows_text += (rows_text.empty() ? "" : " ") + d(tomb) + "=" + d(lv);
            for (const I64 o : tomb_ordinals({1, 2, 3, 4, 5, 6, 7, 8}, oc.rows, oc.catacomb, oc.T, oc.Tc)) ords += (ords.empty() ? "" : " ") + d(o);
            L.push_back("tomb_ordinals catacomb " + d(static_cast<I64>(oc.catacomb ? 1 : 0)) + " levels " + d(oc.T) + " main " + d(oc.Tc) + " rows " +
                        (rows_text.empty() ? std::string("-") : rows_text) + " : " + ords);
        }
    }
    for (const Rect& rc : std::vector<Rect>{{0, 0, 1, 1}, {0, 0, 2, 2}, {-4, 2, 4, 6}, {0, 0, 8, 3}, {0, 0, 20, 1}, {0, 0, 1, 20}, {0, 0, 9, 4}}) {   // the last three: R2-3
        for (const Rect& cuts : std::vector<Rect>{{0, 0, 0, 0}, {1, 0, 1, 0}, {1, 1, 1, 1}, {2, 1, 0, 2}}) {
            const auto o = outline(rc, [&cuts](int c, int axis, I64 n) { return (cuts[static_cast<std::size_t>(c)] + axis) % n; });
            L.push_back("outline " + rect_text(rc) + " picks (cut_c+axis)%n with cut " + rect_text(cuts) + " : " + pts_text(o));
        }
    }
    for (const I64 gamma : {I64{1}, I64{2}, I64{8}, I64{40}}) {
        for (const int sigma : {0, 3}) {
            const auto w = winding({0, -2, 4, 2}, sigma, 0, gamma, [](I64 j) { return (j % 3) - 1; });
            L.push_back("winding sigma " + d(sigma) + " gap " + d(gamma) + " laterals j%3-1 : " + pts_text(w));
        }
    }
    return L;
}

// --- golden files -------------------------------------------------------------------------------------------------------------------
inline const std::vector<std::string>& golden_lines() {
    static const std::vector<std::string> g = file_lines(source_path("worldgen/tests/golden/p6-09-structures.txt"));
    return g;
}
inline std::vector<std::string> golden_with(const std::string& prefix) {
    std::vector<std::string> out;
    for (const std::string& l : golden_lines()) {
        if (l.rfind(prefix, 0) == 0) out.push_back(l);
    }
    return out;
}
// The lines with the prefix, without it.
inline std::vector<std::string> golden_after(const std::string& prefix) {
    std::vector<std::string> out;
    for (const std::string& l : golden_with(prefix)) out.push_back(l.substr(prefix.size()));
    return out;
}
inline std::vector<std::string> case_lines(const std::string& name, const std::string& kind) {
    return golden_after("case " + name + " " + kind + " ");
}
inline const std::vector<std::string>& identity_golden_lines() {
    static const std::vector<std::string> g = file_lines(source_path("worldgen/tests/golden/p6-09-identity.txt"));
    return g;
}
inline std::string grids_path() { return source_path("worldgen/tests/data/structures/grids.txt"); }
// A hand grid of grids.txt: its lines as words (the format is in the file's head).
struct Grid {
    std::string name;
    std::vector<std::vector<std::string>> lines;
};
inline std::vector<Grid> grids() {
    std::vector<Grid> out;
    for (const std::string& l : file_lines(grids_path())) {
        const auto w = words(l);
        if (w.empty()) continue;
        if (w[0] == "grid") {
            out.push_back(Grid{w.at(1), {}});
        } else if (w[0] != "end") {
            REQUIRE(!out.empty());
            out.back().lines.push_back(w);
        }
    }
    return out;
}

// --- the nine tables of a world file --------------------------------------------------------------------------------------------------
inline std::string cell_text(const worldgen::db::ColumnValue& c) {   // a blob as lower-case hex
    if (c.type == worldgen::db::ValueType::null) return "NULL";
    if (c.type == worldgen::db::ValueType::integer) return d(c.integer);
    if (c.type == worldgen::db::ValueType::blob) return hex(c.bytes);
    return c.bytes;
}
inline std::string row_text(const Cells& r) {
    std::string text;
    for (std::size_t k = 0; k < r.size(); ++k) text += (k ? "|" : "") + cell_text(r[k]);
    return text;
}
inline std::string table_hash(const Rows& rows) {
    std::string text;
    for (const Cells& r : rows) text += row_text(r) + "\n";
    return worldgen::sha256_hex(std::string_view(text));
}
inline Rows table(const worldgen::db::WorldReader& r, const std::string& name) {
    if (!dt::has_table(r, name)) return {};
    return dt::rows(r, name.c_str());
}
// `<table> <rows> <hash>` for the nine tables (the golden's `case <name> table` lines).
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

using IRow = std::vector<I64>;   // the integer columns of a row, in column order (a blob or text column reads 0)
struct World {
    std::map<std::string, std::string> meta;
    std::vector<IRow> st, sites, levels, rooms, links, items;   // structure, structure_site, _level, _room, _link, _item
    std::vector<std::string> outlines, points;                  // the blobs of rooms and links, by row
    std::vector<IRow> kits, styles, diggers;
    // earlier tables (2)
    std::map<I64, IRow> site;        // site and derived_site by id: (kind, settlement, x, y)
    std::map<I64, IRow> dungeon;     // by site: (inhabitant_type, inhabitant, goal_type, goal, levels)
    std::map<I64, I64> prizes, books, chronicles;   // counts by site
    std::map<I64, std::pair<I64, I64>> tenant;   // site -> (creature place, its role): the place of smallest id (CreatureIndex::of_site; L-1)
    std::map<I64, I64> warren_depth; // settlement -> depth (events of kind 98)
    std::set<I64> warren_sealed, settlements;
    bool ran() const {
        const auto it = meta.find("stages");
        return it != meta.end() && ("," + it->second + ",").find(",structures,") != std::string::npos;
    }
    I64 meta_int(const std::string& key) const {
        const auto it = meta.find(key);
        REQUIRE_MESSAGE(it != meta.end(), "no meta key " << key);
        return std::stoll(it->second);
    }
};
inline std::vector<IRow> ints(const Rows& rs) {
    std::vector<IRow> out;
    for (const Cells& r : rs) {
        IRow v;
        for (const auto& c : r) v.push_back(c.type == worldgen::db::ValueType::integer ? c.integer : 0);
        out.push_back(std::move(v));
    }
    return out;
}
inline World load_world(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    const auto& r = opened.value();
    World w;
    for (const Cells& c : table(r, "meta")) w.meta[c[0].bytes] = c[1].bytes;
    const Rows rooms = table(r, "structure_room"), links = table(r, "structure_link");
    w.st = ints(table(r, "structure"));
    w.sites = ints(table(r, "structure_site"));
    w.levels = ints(table(r, "structure_level"));
    w.rooms = ints(rooms);
    w.links = ints(links);
    w.items = ints(table(r, "structure_item"));
    for (const Cells& c : rooms) w.outlines.push_back(c.at(12).bytes);
    for (const Cells& c : links) w.points.push_back(c.at(12).bytes);
    w.kits = ints(table(r, "structure_kit"));
    w.styles = ints(table(r, "structure_style"));
    w.diggers = ints(table(r, "structure_digger"));
    for (const IRow& s : ints(table(r, "site"))) w.site[s[0]] = {s[2], s[6], s[4], s[5]};           // id, name, kind, region, x, y, settlement
    for (const IRow& s : ints(table(r, "derived_site"))) w.site[s[0]] = {s[1], s[5], s[3], s[4]};   // id, kind, region, x, y, settlement
    for (const IRow& s : ints(table(r, "dungeon"))) w.dungeon[s[0]] = {s[2], s[3], s[4], s[5], s[6]};
    for (const IRow& s : ints(table(r, "dungeon_prize"))) ++w.prizes[s[1]];
    for (const IRow& s : ints(table(r, "spellbook"))) {
        if (s[4] > 0) ++w.books[s[4]];
    }
    for (const IRow& s : ints(table(r, "chronicle"))) {
        if (s[8] > 0) ++w.chronicles[s[8]];
    }
    for (const IRow& s : ints(table(r, "creature_place"))) {
        if (s[5] > 0 && !w.tenant.count(s[5])) w.tenant[s[5]] = {s[0], s[2]};
    }
    for (const IRow& s : ints(table(r, "settlement"))) w.settlements.insert(s[0]);
    I64 depth_seq = 0;
    for (const Cells& c : table(r, "event_kind_value")) {
        if (c[0].integer == 98 && c[2].bytes == "depth") depth_seq = c[1].integer;
    }
    std::map<I64, I64> delved;   // event -> settlement
    for (const IRow& e : ints(table(r, "event"))) {
        if (e[3] == 98) delved[e[0]] = e[6];
        if (e[3] == 99) w.warren_sealed.insert(e[6]);
    }
    if (!delved.empty()) {
        for (const IRow& v : ints(table(r, "event_value"))) {
            const auto it = delved.find(v[0]);
            if (it != delved.end() && v[1] == depth_seq) w.warren_depth[it->second] = std::max(w.warren_depth[it->second], v[2]);
        }
    }
    return w;
}

// Column positions of the nine tables (17.1).
namespace col {
inline constexpr std::size_t S_ID = 0, S_TYPE = 1, S_FAMILY = 2, S_OWNER_TYPE = 3, S_OWNER = 4, S_PARENT = 5, S_PLAN = 7, S_PART = 8,
                             S_ENTRY = 16, S_ROAD = 18, S_STATE = 19, S_DECAY = 20, S_LOST = 21, S_SHAPE = 22, S_GREAT = 29,
                             S_CATACOMB = 30;
inline constexpr std::size_t R_SEQ = 1, R_LEVEL = 2, R_ROLE = 3, R_STATE = 4, R_U0 = 5, R_V0 = 6, R_U1 = 7, R_V1 = 8, R_PART = 10;
inline constexpr std::size_t L_SEQ = 1, L_KIND = 2, L_STATE = 3, L_LEVEL = 4, L_TO_LEVEL = 5, L_A = 6, L_B = 7, L_TO_STRUCTURE = 8,
                             L_TO_ROOM = 9, L_WIDTH = 10;
}  // namespace col

inline bool site_kind_planned(I64 kind) { return (kind >= 1 && kind <= 10) || kind == 12 || kind == 13 || kind == 15 || kind == 16; }
// The occupant of a site (2): a creature tenant or successor, else the dungeon's inhabitant; (0, 0) none.
inline std::pair<I64, I64> occupant(const World& w, I64 site) {
    // L-1: a tenant or successor place; with no dungeon row any place at the site (a haunt)
    const auto t = w.tenant.find(site);
    const auto g = w.dungeon.find(site);
    if (t != w.tenant.end() && (t->second.second == 1 || t->second.second == 2 || g == w.dungeon.end())) return {8, t->second.first};
    if (g != w.dungeon.end() && g->second[0] != 0) return {g->second[0], g->second[1]};
    return {0, 0};
}

// The invariants of 25 (1, 3 to 10) by an independent scan of the stored rows; each problem is one string.
inline std::vector<std::string> invariants(const World& w, const Map& t) {
    using namespace col;
    std::vector<std::string> P;
    std::map<I64, const IRow*> st;
    for (const IRow& s : w.st) st[s[S_ID]] = &s;
    std::map<I64, const IRow*> ss;
    std::map<I64, std::vector<I64>> covered;
    for (const IRow& r : w.sites) {
        ss[r[0]] = &r;
        if (r[1] != 0) covered[r[1]].push_back(r[0]);
    }
    // 1 coverage and 8 nothing planned twice
    for (const auto& [x, site] : w.site) {
        const auto it = ss.find(x);
        if (site_kind_planned(site[0])) {
            if (it == ss.end()) {
                P.push_back("1: s" + d(x) + " has no structure_site row");
            } else if (w.dungeon.count(x) && (((*it->second)[2] != 1 && (*it->second)[2] != 2) || (*it->second)[1] == 0)) {
                P.push_back("1: dungeon s" + d(x) + " has no structure");
            } else if ((*it->second)[2] == 3 && (*it->second)[1] != 0) {
                P.push_back("8: plot-only s" + d(x) + " has a structure");
            }
        } else if (it != ss.end()) {
            P.push_back("1: s" + d(x) + " has a row against its kind");
        }
    }
    std::set<I64> hold_of;
    for (const IRow& s : w.st) {
        if (s[S_OWNER_TYPE] == 4) {
            if (!w.settlements.count(s[S_OWNER]) || !hold_of.insert(s[S_OWNER]).second) P.push_back("1: x" + d(s[S_ID]) + " is not its settlement's one hold");
        }
    }
    std::map<I64, std::vector<std::size_t>> rooms, links, items, levels;
    for (std::size_t i = 0; i < w.rooms.size(); ++i) rooms[w.rooms[i][0]].push_back(i);
    for (std::size_t i = 0; i < w.links.size(); ++i) links[w.links[i][0]].push_back(i);
    for (std::size_t i = 0; i < w.items.size(); ++i) items[w.items[i][0]].push_back(i);
    for (std::size_t i = 0; i < w.levels.size(); ++i) levels[w.levels[i][0]].push_back(i);
    std::map<I64, std::vector<I64>> burrows_into;   // structure -> rooms entered by a neighbour's burrow
    for (const IRow& l : w.links) {
        if (l[L_TO_STRUCTURE] != 0) burrows_into[l[L_TO_STRUCTURE]].push_back(l[L_TO_ROOM]);
    }
    for (const IRow& s : w.st) {
        const I64 sid = s[S_ID];
        const std::string x = "x" + d(sid);
        const auto& rm = rooms[sid];
        const auto& lk = links[sid];
        std::map<I64, const IRow*> byseq;
        for (const std::size_t i : rm) byseq[w.rooms[i][R_SEQ]] = &w.rooms[i];
        // 3 levels
        std::vector<I64> main;
        I64 delving = 0;
        for (const std::size_t i : levels[sid]) {
            if (w.levels[i][3] > 0) main.push_back(w.levels[i][3]);
            delving += w.levels[i][2] == 9 ? 1 : 0;
        }
        std::sort(main.begin(), main.end());
        if (levels[sid].empty()) P.push_back("3: " + x + " has no level");
        if (s[S_OWNER_TYPE] == 9) {
            I64 T = 1;
            if (s[S_TYPE] == 11) {
                for (const I64 y : covered[sid]) {
                    const auto g = w.dungeon.find(y);
                    if (g != w.dungeon.end()) T = std::max(T, g->second[4]);
                }
            } else if (w.dungeon.count(s[S_OWNER])) {
                T = w.dungeon.at(s[S_OWNER])[4];
            }
            const I64 n = static_cast<I64>(main.size());
            bool gapless = true;
            for (I64 k = 0; k < n; ++k) gapless = gapless && main[static_cast<std::size_t>(k)] == k + 1;
            if (s[S_CATACOMB] == 1) {
                if (!gapless || n < std::max(T, t.at("catacomb_levels")) || n > std::max<I64>(4, T)) P.push_back("3: " + x + " catacomb levels");
                // R2-2: with at least T_c tombs that have no dungeon row, every main level holds a burial chamber
                I64 plain = 0;
                for (const I64 tomb : covered[sid]) plain += w.dungeon.count(tomb) ? 0 : 1;
                if (plain >= n) {
                    std::set<I64> with_burial;
                    for (const std::size_t ri : rm) {
                        if (w.rooms[ri][R_ROLE] == 9) with_burial.insert(w.rooms[ri][R_LEVEL]);
                    }
                    for (const std::size_t li : levels[sid]) {
                        if (w.levels[li][3] > 0 && !with_burial.count(w.levels[li][1])) P.push_back("R2-2: " + x + " catacomb level " + d(w.levels[li][1]) + " has no burial chamber");
                    }
                }
            } else if (!gapless || n != T) {
                P.push_back("3: " + x + " has " + d(n) + " main levels against " + d(T));
            }
        } else {
            const auto wd = w.warren_depth.find(s[S_OWNER]);
            if (delving != (wd == w.warren_depth.end() ? 0 : wd->second)) P.push_back("3: " + x + " delving levels against its warren depth");
        }
        // 4 no overlap, outlines
        for (std::size_t i = 0; i < rm.size(); ++i) {
            const IRow& a = w.rooms[rm[i]];
            for (std::size_t j = i + 1; j < rm.size(); ++j) {
                const IRow& b = w.rooms[rm[j]];
                if (a[R_LEVEL] == b[R_LEVEL] && a[R_PART] == 0 && b[R_PART] == 0 &&
                    overlap({a[R_U0], a[R_V0], a[R_U1], a[R_V1]}, {b[R_U0], b[R_V0], b[R_U1], b[R_V1]}))
                    P.push_back("4: " + x + " rooms " + d(a[R_SEQ]) + " and " + d(b[R_SEQ]) + " overlap");
            }
            const std::string& blob = w.outlines[rm[i]];
            if (!blob.empty()) {
                const auto pts = decode_points(blob);
                bool ok = pts.has_value() && pts->size() >= 4 && pts->size() <= 8;
                if (ok) {
                    bool pos = true, neg = true;
                    const std::size_t n = pts->size();
                    for (std::size_t k = 0; k < n; ++k) {
                        const Pt& p0 = (*pts)[k];
                        const Pt& p1 = (*pts)[(k + 1) % n];
                        const Pt& p2 = (*pts)[(k + 2) % n];
                        ok = ok && p0.first >= a[R_U0] && p0.first <= a[R_U1] && p0.second >= a[R_V0] && p0.second <= a[R_V1] && p0 != p1;
                        const I64 cr = (p1.first - p0.first) * (p2.second - p1.second) - (p1.second - p0.second) * (p2.first - p1.first);
                        pos = pos && cr >= 0;
                        neg = neg && cr <= 0;
                    }
                    ok = ok && (pos || neg);
                }
                if (!ok) P.push_back("4: " + x + " room " + d(a[R_SEQ]) + " has a bad outline");
            }
        }
        if (lk.empty() || w.links[lk[0]][L_KIND] != 1 || w.links[lk[0]][L_B] == 0) {
            P.push_back("4: " + x + " has no entrance link 1");
            continue;
        }
        const IRow& first = w.links[lk[0]];
        // reach from link 1 over links other than burrows, in which rooms and links may be closed (pass decides)
        const auto reach = [&](const std::vector<I64>& from, I64 without, bool with_burrows, bool open_only) {
            std::set<I64> seen;
            std::vector<I64> todo;
            for (const I64 f : from) {
                if (f != without && seen.insert(f).second) todo.push_back(f);
            }
            while (!todo.empty()) {
                const I64 a = todo.back();
                todo.pop_back();
                for (const std::size_t i : lk) {
                    const IRow& l = w.links[i];
                    if (l[L_KIND] == 1 || l[L_A] == 0 || l[L_B] == 0) continue;
                    if (l[L_KIND] == 8 && !with_burrows) continue;
                    if (open_only && l[L_STATE] == 3) continue;
                    for (const auto& [u, v] : {std::pair<I64, I64>{l[L_A], l[L_B]}, std::pair<I64, I64>{l[L_B], l[L_A]}}) {
                        if (u != a || v == without || seen.count(v)) continue;
                        const auto rv = byseq.find(v);
                        if (open_only && (rv == byseq.end() || (*rv->second)[R_STATE] == 2)) continue;
                        seen.insert(v);
                        todo.push_back(v);
                    }
                }
            }
            return seen;
        };
        const std::set<I64> all = reach({first[L_B]}, 0, false, false);
        for (const std::size_t i : rm) {
            if (!all.count(w.rooms[i][R_SEQ])) P.push_back("4: " + x + " room " + d(w.rooms[i][R_SEQ]) + " cannot be reached");
        }
        // 5 the way to every item is passable
        const std::set<I64> open = reach({first[L_B]}, 0, false, true);
        std::array<I64, 9> got{};
        for (const std::size_t i : items[sid]) {
            const IRow& it = w.items[i];
            if (it[3] >= 1 && it[3] <= 8) ++got[static_cast<std::size_t>(it[3])];
            const auto room = byseq.find(it[2]);
            if (room == byseq.end()) {
                P.push_back("6: " + x + " item " + d(it[1]) + " names no room");
            } else if ((*room->second)[R_STATE] == 2 || !open.count(it[2])) {
                P.push_back("5: " + x + " item " + d(it[1]) + " is cut off");
            }
        }
        // 5 guards, with the way-in burrows and the burrows from neighbours
        std::vector<I64> ways = {first[L_B]};
        I64 way_in = 0, burrow_count = 0;
        for (const std::size_t i : lk) {
            const IRow& l = w.links[i];
            if (l[L_KIND] != 8) continue;
            ++burrow_count;
            if (l[L_A] == 0 && l[L_B] != 0) {
                ways.push_back(l[L_B]);
                ++way_in;
            }
            if (l[L_WIDTH] != 1 || l[L_STATE] != 0) P.push_back("10: " + x + " link " + d(l[L_SEQ]) + " is a bad burrow");
            for (const I64 e : {l[L_A], l[L_B]}) {
                const auto re = byseq.find(e);
                if (e != 0 && re != byseq.end() && ((*re->second)[R_STATE] == 2 || (*re->second)[R_PART] > 0))
                    P.push_back("10: " + x + " burrow " + d(l[L_SEQ]) + " ends in a closed room");
            }
        }
        const auto bi = burrows_into.find(sid);
        if (bi != burrows_into.end()) ways.insert(ways.end(), bi->second.begin(), bi->second.end());
        for (std::size_t k = 1; k < lk.size(); ++k) {
            const IRow& l = w.links[lk[k]];
            if ((l[L_STATE] == 1 || l[L_STATE] == 2) && l[L_KIND] != 1 && l[L_A] != 0 && l[L_B] != 0) {
                if (reach(ways, l[L_A], true, false).count(l[L_B])) P.push_back("5: " + x + " room " + d(l[L_A]) + " is not guarded");
            }
        }
        // 10 burrows
        if (burrow_count > 0) {
            if (s[S_OWNER_TYPE] != 9) P.push_back("10: " + x + " is a hold with a burrow");
            for (std::size_t k = lk.size() - static_cast<std::size_t>(burrow_count); k < lk.size(); ++k) {
                if (w.links[lk[k]][L_KIND] != 8) P.push_back("10: " + x + " burrows are not its last links");
            }
        }
        if (way_in > (first[L_STATE] == 2 ? 1 : 0)) P.push_back("10: " + x + " has a way-in burrow beside an open entrance");
        // 9 a built floor is tiled by its rooms; one stair point for the storeys
        if (s[S_FAMILY] == 1) {
            std::map<I64, std::array<I64, 5>> box;   // level -> u0, v0, u1, v1, area
            for (const std::size_t i : rm) {
                const IRow& a = w.rooms[i];
                auto ins = box.emplace(a[R_LEVEL], std::array<I64, 5>{a[R_U0], a[R_V0], a[R_U1], a[R_V1], 0});
                auto& b = ins.first->second;
                b = {std::min(b[0], a[R_U0]), std::min(b[1], a[R_V0]), std::max(b[2], a[R_U1]), std::max(b[3], a[R_V1]),
                     b[4] + (a[R_U1] - a[R_U0]) * (a[R_V1] - a[R_V0])};
            }
            for (const auto& [lv, b] : box) {
                if ((b[2] - b[0]) * (b[3] - b[1]) != b[4]) P.push_back("9: " + x + " floor " + d(lv) + " is not tiled by its rooms");
            }
            std::set<std::string> stair;
            for (const std::size_t i : lk) {
                const IRow& l = w.links[i];
                if (l[L_KIND] >= 4 && l[L_KIND] <= 6 && l[L_LEVEL] >= 0 && l[L_TO_LEVEL] >= 1) stair.insert(w.points[i]);
            }
            if (stair.size() > 1) P.push_back("9: " + x + " storeys do not share one stair point");
        }
        // 6 items of kinds 1 to 6 by count, from the earlier tables (kind 7 burials and kind 8 keys: the reference's check-world)
        std::array<I64, 9> want{};
        for (const I64 y : covered[sid]) {
            const auto q = occupant(w, y);
            want[1] += q.first >= 1 && q.first <= 7 ? 1 : 0;
            want[2] += q.first == 8 ? 1 : 0;
            const auto count = [y](const std::map<I64, I64>& m) {
                const auto it = m.find(y);
                return it == m.end() ? I64{0} : it->second;
            };
            want[3] += count(w.prizes);
            want[4] += count(w.books);
            want[5] += count(w.chronicles);
            const auto g = w.dungeon.find(y);
            want[6] += g != w.dungeon.end() && g->second[2] == 4 ? 1 : 0;
        }
        if (s[S_OWNER_TYPE] == 4 && w.warren_sealed.count(s[S_OWNER])) ++want[6];
        // P6-09d r3 9.2 (integration): with hold_items 1 a hold also holds the books and chronicles of items 1 and 2,
        // which lie at no covered site; their exact count is invariant 15 of p6_09d_r3_checks.hpp, here a lower bound
        const bool kept_more = s[S_OWNER_TYPE] == 4 && w.meta.count("structures.hold_items") && w.meta_int("structures.hold_items") == 1;
        for (std::size_t k = 1; k <= 6; ++k) {
            if (kept_more && (k == 4 || k == 5) && got[k] >= want[k]) continue;
            if (got[k] != want[k]) P.push_back("6: " + x + " has " + d(got[k]) + " items of kind " + d(static_cast<I64>(k)) + " against " + d(want[k]));
        }
    }
    return P;
}

// SS11, the floor for the poorest world (26), as the golden's `case <name> floor` words.
struct Floor {
    I64 structures = 0, types = 0, families = 0, great_rooms = 0, levels = 0, vault_items = 0;
    std::string text() const {
        return "families " + d(families) + " great_rooms " + d(great_rooms) + " levels " + d(levels) + " structures " + d(structures) +
               " types " + d(types) + " vault_items " + d(vault_items);
    }
};
inline Floor floor_of(const World& w) {
    using namespace col;
    std::map<I64, I64> count, nlev;
    std::set<std::pair<I64, I64>> vault;
    for (const IRow& r : w.rooms) {
        if (r[R_ROLE] != 15) ++count[r[0]];
        if (r[R_ROLE] == 8) vault.insert({r[0], r[R_SEQ]});
    }
    for (const IRow& l : w.levels) ++nlev[l[0]];
    Floor f;
    std::set<I64> types, fams;
    const I64 first_great = w.meta.count("structures.great") ? w.meta_int("structures.great") : 0;
    for (const IRow& s : w.st) {
        if (count[s[S_ID]] > 0) {
            ++f.structures;
            types.insert(s[S_TYPE]);
            if (s[S_FAMILY] >= 1 && s[S_FAMILY] <= 4) fams.insert(s[S_FAMILY]);
        }
        if (s[S_GREAT] == 1 && (s[S_ID] == first_great || first_great == 0)) f.great_rooms = count[s[S_ID]];   // R4-2: the first great dungeon
        f.levels = std::max(f.levels, nlev[s[S_ID]]);
    }
    f.types = static_cast<I64>(types.size());
    f.families = static_cast<I64>(fams.size());
    for (const IRow& it : w.items) f.vault_items += (it[3] == 3 || it[3] == 4) && vault.count({it[0], it[2]}) ? 1 : 0;
    return f;
}

// The rooms of structure `id` that are not collapsed (every stored room counts, junctions too: T-32).
inline I64 uncollapsed_of(const World& w, I64 id) {
    using namespace col;
    I64 n = 0;
    for (const IRow& r : w.rooms) n += (id != 0 && r[0] == id && r[R_STATE] != 2) ? 1 : 0;
    return n;
}
// R4-2: the ids of the rows with great = 1, ascending.
inline std::vector<I64> great_ids(const World& w) {
    using namespace col;
    std::vector<I64> out;
    for (const IRow& s : w.st) {
        if (s[S_GREAT] == 1) out.push_back(s[S_ID]);
    }
    std::sort(out.begin(), out.end());
    return out;
}
// R2-1: the rooms of the great dungeon that are not collapsed; 0 with none. R4-2: of the first one, which
// `structures.great` names.
inline I64 great_uncollapsed(const World& w) { return uncollapsed_of(w, w.meta_int("structures.great")); }
// A `greatrule <grid|case> <name> chosen C stored N candidates <ids|-> tried <id:rooms ...|-> worthy <ids|-> also
// <ids|->` line of the golden (R2-1, R3-1, R4-2): the reference's first choice, the candidates in the order of 9.5 (as
// great_rank gives it, R3-2), the rooms of each one it tried with great = 1, the worthy candidates in the same order,
// and the further great dungeons in the order chosen.
struct GreatRule {
    std::string kind, name;
    I64 chosen = 0, stored = 0;
    std::vector<I64> candidates;
    std::vector<std::pair<I64, I64>> tried;
    std::vector<I64> worthy;
    std::vector<I64> also;   // R4-2: the further great dungeons, in the order chosen
    // every great dungeon, the first one first
    std::vector<I64> all() const {
        std::vector<I64> a;
        if (chosen != 0) a.push_back(chosen);
        a.insert(a.end(), also.begin(), also.end());
        return a;
    }
    I64 tried_rooms(I64 id) const {   // -1 when `id` was not tried
        for (const std::pair<I64, I64>& tr : tried) {
            if (tr.first == id) return tr.second;
        }
        return -1;
    }
    // R3-1: the candidates the choice is made over: the worthy ones when there is one, else all of them
    const std::vector<I64>& pass() const { return worthy.empty() ? candidates : worthy; }
};
inline std::vector<GreatRule> great_rules() {
    std::vector<GreatRule> out;
    for (const std::string& l : golden_after("greatrule ")) {
        const auto w = words(l);
        REQUIRE(w.size() >= 14U);
        REQUIRE(w[2] == "chosen");
        REQUIRE(w[4] == "stored");
        REQUIRE(w[6] == "candidates");
        GreatRule g;
        g.kind = w[0];
        g.name = w[1];
        g.chosen = std::stoll(w[3]);
        g.stored = std::stoll(w[5]);
        std::size_t k = 7;
        for (; k < w.size() && w[k] != "tried"; ++k) {
            if (w[k] != "-") g.candidates.push_back(std::stoll(w[k]));
        }
        REQUIRE(k < w.size());
        for (++k; k < w.size() && w[k] != "worthy"; ++k) {
            if (w[k] == "-") continue;
            const auto colon = w[k].find(':');
            REQUIRE(colon != std::string::npos);
            const I64 id = std::stoll(w[k].substr(0, colon)), kept = std::stoll(w[k].substr(colon + 1));
            g.tried.emplace_back(id, kept);
        }
        REQUIRE(k < w.size());   // R3-1: every line names its worthy candidates
        for (++k; k < w.size() && w[k] != "also"; ++k) {
            if (w[k] != "-") g.worthy.push_back(std::stoll(w[k]));
        }
        REQUIRE(k < w.size());   // R4-2: every line names its further great dungeons
        for (++k; k < w.size(); ++k) {
            if (w[k] != "-") g.also.push_back(std::stoll(w[k]));
        }
        out.push_back(std::move(g));
    }
    return out;
}

// The [structures] block of a world report (21): its lines from the header to the line before the next block.
inline std::vector<std::string> structures_block(const std::string& report) {
    std::vector<std::string> out;
    std::istringstream in(report);
    bool on = false;
    for (std::string l; std::getline(in, l);) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        if (l == "[structures]") {
            on = true;
        } else if (on && (l.empty() || l[0] == '[')) {
            break;
        }
        if (on) out.push_back(l);
    }
    return out;
}

}  // namespace p609_f
