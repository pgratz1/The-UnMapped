#pragma once

// P6-04a dungeon prizes (docs/specs/p6-04a-dungeon-prizes.md r1; lead rulings L-P1 to L-P5): the test writer's checks,
// which need no new library API and compile now (namespace p604a_f).
//
//   - the golden files p6-04a-prizes.txt and p6-04a-identity.txt (written by p6_04a_prizes_reference.py from the spec
//     alone) and the hand-made grids' `expect` lines (worldgen/tests/data/prizes/grids.txt);
//   - the spec's constants, the fields of derive.prizes (10) and the fixture's values (20.4);
//   - glyph 33 (16) from its body rule;
//   - the stored tables of a world file and the invariants of 17 that can be checked on them without recomputing the
//     draws (3, 5, 6, 7 and the reader's P1, P2, P3, P5, the amended S1, S4, S5), P6-04's rows of invariant 2 against
//     the P6-04 port (p604_f), and the identity lines of 20.5.
// The exact rows (draws included, reader check P4) are compared with the reference's table hashes in the golden test;
// `p6_04a_prizes_reference.py check-world` compares them on any world.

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

#include "p6_04_checks.hpp"
#include "worldgen/inspect/hashes.hpp"
#include "worldgen/inspect/history_report.hpp"

namespace p604a_f {

using I64 = std::int64_t;
using p604_f::d;

// --- constants (L-P1, 12.2) -----------------------------------------------------------------------------------------
inline constexpr const char* VERSION = "0.62.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)   // P6-08c (P6-08b: 0.55.0)
inline constexpr I64 SCHEMA = 37;   // P6-09a 10 (L-A2)   // P6-09 17 (P6-08d: 34)   // P6-08d 11 (P6-08a: 33)
inline constexpr const char* REPORT_HEADER = "# worldgen report v22";
inline constexpr const char* STREAM_PRIZE = "derive.sites.prize";
inline constexpr I64 STREAM_PRIZE_NUMBER = 165;
inline constexpr I64 SITE_DEN = 16;
inline constexpr I64 GLYPH_DEN = 33;
inline constexpr std::array<int, 3> MARKER_DEN = {139, 90, 43};
inline constexpr const char* META_DEN = "sites.den_fallbacks";
inline constexpr const char* META_FLOOR_APPLIED = "prizes.floor_applied";   // round 2, L-P10
inline constexpr I64 META_PRIZES = 50;   // 36 at 0.51.0; P6-07b adds the ten floor fields and floor_added, _short, _guarded, _unguarded   // L-P9 and round 2: a `prizes.<field>` key per field and prizes.floor_applied
inline constexpr I64 LINK_CARRIED = 4;
inline constexpr I64 LEVELS_MAX = 4;

struct Field {
    const char* name;
    I64 lo, hi, shipped;
};
inline const std::vector<Field>& fields() {   // 10, in file order; shipped: the round-2 rulings (2026-12-15)
    static const std::vector<Field> f = {
        {"lure_cells", 0, 256, 192}, {"lure_neighbours", 0, 1, 1}, {"den_max_cells", 1, 64, 8}, {"den_menace_min", 0, 1000, 10},
        {"ended_temple_relics", 0, 1, 1}, {"lesser_max", 0, 4, 3}, {"cache_sacked", 0, 1000, 500}, {"cache_overrun", 0, 1000, 800},
        {"cache_plague", 0, 1000, 800}, {"cache_famine", 0, 1000, 550}, {"cache_left", 0, 1000, 350}, {"cache_fled", 0, 1000, 650},
        {"order_arms", 0, 1000, 900}, {"tower_staff", 0, 1000, 1000}, {"temple_relic", 0, 1000, 1000}, {"smithwork", 0, 1000, 1000},
        {"leavings", 0, 1000, 800}, {"spoils", 0, 1000, 1000}, {"ore", 0, 1000, 500}, {"ore_lost", 0, 1000, 900},
        {"mine_smith", 0, 1000, 1000}, {"offerings", 0, 1000, 200}, {"sanctum_relic", 0, 1000, 1000}, {"grave_goods", 0, 1000, 100},
        {"regalia", 0, 1000, 1000}, {"caster_staff", 0, 1000, 1000}, {"barrow_arms", 0, 1000, 800}, {"town_worth_permille", 0, 1000, 50},
        {"leavings_worth_permille", 0, 1000, 250}, {"ore_worth_per_level", 1, 100000, 400}, {"offerings_worth", 1, 100000, 150},
        {"grave_worth_permille", 0, 1000, 20}, {"worth_max", 1, 1000000000, 1000000}, {"long_reign_years", 1, 1000, 50},
        {"floor_item", 0, 1, 1},
        // P6-07b 7.1 (0.53.0): the ten fields of the floor of findables; absent = 0 (absent_fields below)
        {"floor_findables", 0, 16, 4}, {"floor_guard", 0, 2, 2}, {"floor_realm_of_record", 0, 1, 1}, {"floor_relic_weight", 0, 1000, 3},
        {"floor_staff_weight", 0, 1000, 3}, {"floor_regalia_weight", 0, 1000, 4}, {"floor_quality", 0, 1, 1},
        {"floor_raid_dead", 0, 1000000, 60}, {"floor_raid_count", 0, 1000, 10}, {"floor_last_resort", 0, 2, 2}};
    return f;
}
// Round 2: the two optional fields and their value when absent (the earlier rule).
inline const std::map<std::string, I64>& absent_fields() {
    static const std::map<std::string, I64> a = {{"lure_neighbours", 0}, {"floor_item", 0},
        // P6-07b 7.1: the ten fields of the floor of findables read 0 when absent (the 0.51.0 rule)
        {"floor_findables", 0}, {"floor_guard", 0}, {"floor_realm_of_record", 0}, {"floor_relic_weight", 0}, {"floor_staff_weight", 0},
        {"floor_regalia_weight", 0}, {"floor_quality", 0}, {"floor_raid_dead", 0}, {"floor_raid_count", 0}, {"floor_last_resort", 0}};
    return a;
}
inline bool is_round2_field(const std::string& name) { return absent_fields().count(name) != 0U; }
using Tuning = std::map<std::string, I64>;
inline Tuning shipped_tuning() {
    Tuning t;
    for (const Field& f : fields()) t[f.name] = f.shipped;
    return t;
}
// A tuning with every absent optional field at its absent value.
inline Tuning with_absent(Tuning t) {
    for (const auto& [k, v] : absent_fields()) t.emplace(k, v);
    return t;
}
// The spec r1 table of 10 with the round-2 fields absent: the base of the hand-made grids (grids.txt).
inline Tuning r1_tuning() {
    return with_absent({{"lure_cells", 48}, {"den_max_cells", 8}, {"den_menace_min", 10}, {"ended_temple_relics", 1}, {"lesser_max", 2},
                        {"cache_sacked", 300}, {"cache_overrun", 700}, {"cache_plague", 800}, {"cache_famine", 400}, {"cache_left", 150},
                        {"cache_fled", 600}, {"order_arms", 600}, {"tower_staff", 500}, {"temple_relic", 500}, {"smithwork", 300},
                        {"leavings", 600}, {"spoils", 700}, {"ore", 500}, {"ore_lost", 900}, {"mine_smith", 300}, {"offerings", 700},
                        {"sanctum_relic", 400}, {"grave_goods", 700}, {"regalia", 300}, {"caster_staff", 600}, {"barrow_arms", 600},
                        {"town_worth_permille", 50}, {"leavings_worth_permille", 250}, {"ore_worth_per_level", 400},
                        {"offerings_worth", 150}, {"grave_worth_permille", 20}, {"worth_max", 1000000}, {"long_reign_years", 50}});
}
// The loader's message for a field outside its bounds (P6-04 10's wording).
inline std::string bound_message(const Field& f, I64 v) {
    return "'derive.prizes." + std::string(f.name) + "' is " + d(v) + "; expected an integer from " + d(f.lo) + " to " + d(f.hi);
}

// --- files ------------------------------------------------------------------------------------------------------------
inline std::string source_path(const std::string& rel) { return std::string(UNMAPPED_TEST_SOURCE_ROOT) + "/" + rel; }
inline std::vector<std::string> file_lines(const std::string& path, bool keep_comments = false) {
    std::ifstream in(path, std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing " << path);
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) {
        REQUIRE_MESSAGE((l.empty() || l.back() != '\r'), path << " is not LF");
        if (!keep_comments && (l.empty() || l[0] == '#')) continue;
        out.push_back(l);
    }
    return out;
}
inline const std::vector<std::string>& golden() {
    static const std::vector<std::string> g = file_lines(source_path("worldgen/tests/golden/p6-04a-prizes.txt"));
    return g;
}
inline const std::vector<std::string>& identity_golden() {
    static const std::vector<std::string> g = file_lines(source_path("worldgen/tests/golden/p6-04a-identity.txt"));
    return g;
}
inline std::vector<std::string> with_prefix(const std::vector<std::string>& lines, const std::string& prefix) {
    std::vector<std::string> out;
    for (const auto& l : lines) {
        if (l.rfind(prefix, 0) == 0) out.push_back(l);
    }
    return out;
}
inline std::vector<std::string> tokens(const std::string& s) {
    std::istringstream in(s);
    std::vector<std::string> out;
    for (std::string t; in >> t;) out.push_back(t);
    return out;
}
// The fixture's derive.prizes values (worldgen/tests/data/prizes/derive/prizes.toml: `name = value` lines).
inline Tuning read_tuning_file(const std::string& path) {
    Tuning t;
    bool in_table = false;
    for (const std::string& l : file_lines(path)) {
        if (l.rfind("[", 0) == 0) {
            in_table = l == "[derive.prizes]";
            continue;
        }
        if (!in_table) continue;
        const auto eq = l.find('=');
        REQUIRE(eq != std::string::npos);
        const auto tk = tokens(l.substr(0, eq));
        REQUIRE(tk.size() == 1U);
        t[tk[0]] = std::stoll(l.substr(eq + 1));
    }
    return t;
}
inline std::string fixture_tuning_path() { return source_path("worldgen/tests/data/prizes/derive/prizes.toml"); }

// --- the grids' expect lines --------------------------------------------------------------------------------------------
struct Expect {
    std::string grid, line;
    bool negative = false;
};
inline std::vector<Expect> grid_expects() {
    std::vector<Expect> out;
    std::string grid;
    for (const std::string& raw : file_lines(source_path("worldgen/tests/data/prizes/grids.txt"))) {
        const std::string l = raw.substr(0, raw.find('#'));
        const auto t = tokens(l);
        if (t.empty()) continue;
        if (t[0] == "grid") grid = t.at(1);
        if (t[0] != "expect") continue;
        std::string rest = l.substr(l.find("expect") + 6);
        rest = rest.substr(rest.find_first_not_of(' '));
        while (!rest.empty() && rest.back() == ' ') rest.pop_back();
        Expect e{grid, rest, false};
        if (!rest.empty() && rest[0] == '!') {
            e.negative = true;
            e.line = rest.substr(1);
        }
        out.push_back(e);
    }
    return out;
}
// A result line against a pattern: tokens equal, `*` matches any one token.
inline bool matches(const std::string& line, const std::string& pattern) {
    const auto a = tokens(line), b = tokens(pattern);
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (b[i] != "*" && a[i] != b[i]) return false;
    }
    return true;
}
// The golden's result lines of one grid, without the `grid <name> ` prefix.
inline std::vector<std::string> grid_results(const std::string& grid) {
    std::vector<std::string> out;
    const std::string p = "grid " + grid + " ";
    for (const auto& l : with_prefix(golden(), p)) out.push_back(l.substr(p.size()));
    return out;
}
// The failures of the expects of every grid against a set of result lines per grid (the golden's, or the engine's).
template <class Results>
inline std::vector<std::string> expect_failures(const Results& results_of) {
    std::vector<std::string> bad;
    for (const Expect& e : grid_expects()) {
        const std::vector<std::string> res = results_of(e.grid);
        if (e.negative) {
            const std::size_t n = tokens(e.line).size();
            for (const auto& r : res) {
                auto t = tokens(r);
                if (t.size() > n) t.resize(n);
                std::string head;
                for (const auto& x : t) head += (head.empty() ? "" : " ") + x;
                if (matches(head, e.line)) bad.push_back("grid " + e.grid + ": '!" + e.line + "' matched by '" + r + "'");
            }
            continue;
        }
        const auto n = std::count_if(res.begin(), res.end(), [&](const std::string& r) { return matches(r, e.line); });
        if (n != 1) bad.push_back("grid " + e.grid + ": '" + e.line + "' matched " + std::to_string(n) + " times");
    }
    return bad;
}

// --- 16: glyph 33 -------------------------------------------------------------------------------------------------------
inline bool den_body(I64 dx, I64 dy) { return ((dx == 2 || dx == -2) && (dy == 0 || dy == 1)) || (dy == -1 && dx >= -1 && dx <= 1); }
// The rows of glyph 33: `.` nothing, `F` fill, `K` ink (P6-04 16.1's outline rule: a class-0 cell with a 4-neighbour
// in the body is ink).
inline std::vector<std::string> den_rows() {
    const I64 r = 3, n = 2 * r + 1;
    std::vector<std::string> out;
    for (I64 j = 0; j < n; ++j) {
        std::string row;
        for (I64 i = 0; i < n; ++i) {
            char c = '.';
            if (den_body(i - r, j - r)) {
                c = 'F';
            } else {
                for (const auto& [a, b] : std::array<std::pair<I64, I64>, 4>{{{-1, 0}, {1, 0}, {0, -1}, {0, 1}}}) {
                    const I64 x = i + a, y = j + b;
                    if (x >= 0 && x < n && y >= 0 && y < n && den_body(x - r, y - r)) c = 'K';
                }
            }
            row += c;
        }
        out.push_back(row);
    }
    return out;
}

// --- stored tables of a world -----------------------------------------------------------------------------------------
using DRow = p604_f::DRow;
using LRow = p604_f::LRow;
using GRow = p604_f::GRow;
using ERow = p604_f::ERow;
using PRow = std::array<I64, 10>;   // id, site, kind, subkind, ref, quality, worth, civ, figure, source_event
struct HSite {
    I64 kind = 0, region = 0, x = 0, y = 0, settlement = 0;
    bool ended = false;
};
struct HMonster {
    I64 kind = 0, lair = 0, status = 0;
};
struct HHolding {
    I64 artifact = 0, state = 0, type = 0, holder = 0, region = 0, settlement = 0, site = 0, x = 0, y = 0, event = 0, from = 0;
};
struct WorldRows {
    I64 N = 0, E = 0;
    std::vector<std::string> stages;
    std::map<std::string, std::string> meta;
    std::vector<I64> water, region;
    std::map<I64, HSite> sites;
    std::map<I64, HMonster> monsters;
    std::map<I64, I64> wake;
    std::map<I64, I64> settlement_kind;
    std::map<I64, std::optional<I64>> settlement_ruined;
    std::map<I64, I64> settlement_founded;
    std::vector<HHolding> open;   // open holdings, ascending artifact
    std::vector<DRow> ds;
    std::vector<LRow> sl;
    std::vector<GRow> dg;
    std::vector<ERow> es;
    std::optional<std::vector<PRow>> pz;
    std::set<std::pair<I64, I64>> borders;   // round 2 (L-P11): region_border (a, b), a < b
    [[nodiscard]] bool has_stage(const std::string& s) const { return std::find(stages.begin(), stages.end(), s) != stages.end(); }
};
inline WorldRows read_world(const std::string& path) {
    namespace dt = p603_f::detail;
    using dt::I;
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE_MESSAGE(opened.ok(), "cannot open " << path);
    const worldgen::db::WorldReader& r = opened.value();
    WorldRows w;
    w.N = static_cast<I64>(r.map_size());
    w.E = std::stoll(r.meta("history_end_year").value_or("0"));
    w.stages = r.stages();
    for (const auto& m : r.meta_entries()) w.meta[m.key] = m.value;
    w.water = dt::layer_ints(r, "water");
    w.region = dt::layer_ints(r, "region");
    for (const auto& c : dt::rows(r, "site")) {
        w.sites[I(c, 0)] = HSite{I(c, 2), I(c, 3), I(c, 4), I(c, 5), I(c, 6), dt::On(c, 11).has_value()};
    }
    for (const auto& c : dt::rows(r, "monster")) w.monsters[I(c, 0)] = HMonster{I(c, 2), I(c, 3), I(c, 9)};
    for (const auto& c : dt::rows(r, "monster_kind")) w.wake[I(c, 0)] = I(c, 5);
    for (const auto& c : dt::rows(r, "settlement")) {
        w.settlement_kind[I(c, 0)] = I(c, 9);
        w.settlement_ruined[I(c, 0)] = dt::On(c, 12);
        w.settlement_founded[I(c, 0)] = I(c, 6);
    }
    for (const auto& c : dt::rows(r, "artifact_holding")) {
        if (dt::On(c, 3).has_value()) continue;
        w.open.push_back(HHolding{I(c, 0), I(c, 4), I(c, 5), I(c, 6), I(c, 7), I(c, 8), I(c, 9), I(c, 10), I(c, 11), I(c, 12), I(c, 2)});
    }
    std::sort(w.open.begin(), w.open.end(), [](const HHolding& a, const HHolding& b) { return a.artifact < b.artifact; });
    if (dt::has_table(r, "derived_site")) {
        for (const auto& c : dt::rows(r, "derived_site")) w.ds.push_back({I(c, 0), I(c, 1), I(c, 2), I(c, 3), I(c, 4), I(c, 5), I(c, 6), I(c, 7), I(c, 8)});
        for (const auto& c : dt::rows(r, "site_layout")) w.sl.push_back({I(c, 0), I(c, 1)});
        for (const auto& c : dt::rows(r, "dungeon")) w.dg.push_back({I(c, 0), I(c, 1), I(c, 2), I(c, 3), I(c, 4), I(c, 5), I(c, 6)});
        for (const auto& c : dt::rows(r, "event_site")) w.es.push_back({I(c, 0), I(c, 1), I(c, 2)});
    }
    if (dt::has_table(r, "region_border")) {
        for (const auto& c : dt::rows(r, "region_border")) w.borders.insert({std::min(I(c, 0), I(c, 1)), std::max(I(c, 0), I(c, 1))});
    }
    if (dt::has_table(r, "dungeon_prize")) {
        std::vector<PRow> pz;
        for (const auto& c : dt::rows(r, "dungeon_prize")) {
            pz.push_back({I(c, 0), I(c, 1), I(c, 2), I(c, 3), I(c, 4), I(c, 5), I(c, 6), I(c, 7), I(c, 8), I(c, 9)});
        }
        w.pz = std::move(pz);
    }
    return w;
}
// L: the largest id of kinds 11 to 15 (else the largest `site` id, reading T-2).
inline I64 L_of(const WorldRows& w) {
    I64 L = w.sites.empty() ? 0 : w.sites.rbegin()->first;
    for (const DRow& r : w.ds) {
        if (r[1] >= 11 && r[1] <= 15) L = std::max(L, r[0]);
    }
    return L;
}

// 4.1: the qualifying artifacts (an open holding of state 4, or of state 6 at a fallen temple with the switch on).
inline std::vector<I64> qualifying(const WorldRows& w, I64 ended_temple_relics) {
    std::vector<I64> out;
    for (const HHolding& h : w.open) {
        bool q = h.state == 4;
        if (h.state == 6 && ended_temple_relics == 1) {
            const auto it = w.sites.find(h.site);
            q = it != w.sites.end() && it->second.kind == 6 && it->second.ended;
        }
        if (q) out.push_back(h.artifact);
    }
    return out;
}

// The invariants of 17 that need no draw (3 in its coverage, the lair and den distances; 5; 6; 7) and the reader's
// P1, P2, P3, P5 and the amended S1, S4, S5 (dens) on the stored rows; every failure, "" none.
inline std::vector<std::string> stored_problems(const WorldRows& w, const Tuning& t) {
    std::vector<std::string> bad;
    if (!w.pz) return {"no dungeon_prize table"};
    const auto& pz = *w.pz;
    const I64 L = L_of(w);
    const I64 H = w.sites.empty() ? 0 : w.sites.rbegin()->first;
    // S1 (amended): ids from H + 1, kinds 11 to 16, every den above every kind 11 to 15 id
    bool den_seen = false;
    for (std::size_t k = 0; k < w.ds.size(); ++k) {
        const DRow& r = w.ds[k];
        den_seen = den_seen || r[1] == SITE_DEN;
        if (r[0] != H + 1 + static_cast<I64>(k) || r[1] < 11 || r[1] > 16 || (den_seen && r[1] != SITE_DEN)) bad.push_back("S1 s" + d(r[0]));
    }
    std::map<I64, const HHolding*> open;
    for (const HHolding& h : w.open) open[h.artifact] = &h;
    std::map<I64, const DRow*> dens;
    for (const DRow& r : w.ds) {
        if (r[1] != SITE_DEN) continue;
        dens[r[0]] = &r;
        const I64 c = r[4] * w.N + r[3];
        if (r[3] < 0 || r[3] >= w.N || r[4] < 0 || r[4] >= w.N || w.water[static_cast<std::size_t>(c)] != 0 || w.region[static_cast<std::size_t>(c)] != r[2]) {
            bad.push_back("S4 den s" + d(r[0]) + " off dry ground of its region");
        }
        if (r[5] != 0 || r[6] != 0) bad.push_back("S5 den s" + d(r[0]) + " settlement or founder_civ");
    }
    // site_layout and event_site carry every den
    std::set<I64> laid_out;
    for (const LRow& r : w.sl) laid_out.insert(r[0]);
    for (const auto& [id, r] : dens) {
        if (!laid_out.count(id)) bad.push_back("den s" + d(id) + " has no site_layout row");
        if (std::find(w.es.begin(), w.es.end(), ERow{(*r)[8], id, 1}) == w.es.end()) bad.push_back("den s" + d(id) + " has no origin link");
    }
    std::map<I64, const GRow*> dg;
    for (const GRow& r : w.dg) dg[r[0]] = &r;
    // P1: ids, sites, ranges, rank order
    std::optional<std::array<I64, 3>> prev;
    for (std::size_t k = 0; k < pz.size(); ++k) {
        const PRow& p = pz[k];
        const I64 kind = p[2], sub = p[3], q = p[5], worth = p[6];
        bool ok = p[0] == static_cast<I64>(k) + 1 && dg.count(p[1]) && kind >= 1 && kind <= 4;
        ok = ok && ((kind == 1 && sub >= 1 && sub <= 3) || (kind == 2 && sub == 0) || ((kind == 3 || kind == 4) && sub >= 1 && sub <= 5));
        ok = ok && ((kind == 3 && q >= 1 && q <= 3) || (kind != 3 && q == 0));
        ok = ok && (((kind == 2 || kind == 4) && worth >= 1 && worth <= t.at("worth_max")) || ((kind == 1 || kind == 3) && worth == 0));
        const std::array<I64, 3> key = {p[1], std::min<I64>(kind, 3), kind == 1 ? p[4] : 0};
        ok = ok && (!prev || key > *prev || ((kind == 3 || kind == 4) && key[0] == (*prev)[0] && key[1] == (*prev)[1]));
        if (!ok) bad.push_back("P1 p" + d(p[0]));
        prev = key;
    }
    // P2 and invariant 3: every qualifying artifact a kind-1 prize exactly once; no artifact twice
    std::map<I64, std::vector<const PRow*>> art;
    for (const PRow& p : pz) {
        if (p[2] == 1) art[p[4]].push_back(&p);
    }
    for (const I64 a : qualifying(w, t.at("ended_temple_relics"))) {
        if (art[a].size() != 1U) {
            bad.push_back("P2 a" + d(a) + " is a prize " + std::to_string(art[a].size()) + " times");
            continue;
        }
        const PRow& p = *art[a][0];
        const HHolding& h = *open.at(a);
        if (p[3] == 2) {   // carried: a living monster's lair within lure_cells in the region
            const auto it = w.sites.find(p[1]);
            bool living = false;
            for (const auto& [m, mo] : w.monsters) {
                living = living || (mo.lair == p[1] && (mo.status == 1 || mo.status == 2) && w.wake.count(mo.kind) && w.wake.at(mo.kind) != 3);
            }
            // round 2 (L-P11): with lure_neighbours 1 the lair may lie in a region sharing a region_border row
            const I64 lr = it == w.sites.end() ? -1 : it->second.region;
            const bool near = lr == h.region || (t.count("lure_neighbours") != 0U && t.at("lure_neighbours") == 1 &&
                                                 w.borders.count({std::min(lr, h.region), std::max(lr, h.region)}) != 0U);
            if (it == w.sites.end() || it->second.kind != 1 || it->second.ended || !near || !living ||
                p604_f::octile5(it->second.x - h.x, it->second.y - h.y) > 5 * t.at("lure_cells")) {
                bad.push_back("3 carried a" + d(a) + " not at a living monster's lair within lure_cells");
            }
            if (std::find(w.es.begin(), w.es.end(), ERow{h.event, p[1], LINK_CARRIED}) == w.es.end() &&
                std::none_of(w.es.begin(), w.es.end(), [&](const ERow& e) { return e[0] == h.event && e[1] == p[1]; })) {
                bad.push_back("E1 carried a" + d(a) + " has no event_site row");
            }
        } else if (p[3] == 3) {   // denned: a den of the artifact's region, origin its key's holding
            const auto it = dens.find(p[1]);
            if (it == dens.end() || (*it->second)[2] != h.region) bad.push_back("3 denned a" + d(a) + " not in a den of its region");
        }
    }
    for (const auto& [a, ps] : art) {
        if (ps.size() != 1U) bad.push_back("6 artifact a" + d(a) + " in " + std::to_string(ps.size()) + " rows");
        if (!open.count(a)) bad.push_back("P2 a" + d(a) + " has no open holding");
    }
    // every den holds its group: the open holding of each denned artifact has the den's origin event or year
    for (const auto& [id, r] : dens) {
        bool any = false;
        for (const PRow& p : pz) {
            if (p[1] == id && p[2] == 1 && p[3] == 3) {
                any = true;
                const HHolding& h = *open.at(p[4]);
                if (h.region != (*r)[2]) bad.push_back("S5 den s" + d(id) + " holds a" + d(p[4]) + " of another region");
            }
        }
        if (!any) bad.push_back("S6 den s" + d(id) + " holds no artifact");
    }
    // P3 and invariant 6: one hoard, one dungeon, at its monster's lair
    std::map<I64, int> hoards;
    for (const PRow& p : pz) {
        if (p[2] != 2) continue;
        ++hoards[p[4]];
        const auto it = w.monsters.find(p[4]);
        if (it == w.monsters.end() || it->second.lair != p[1]) bad.push_back("P3 p" + d(p[0]));
    }
    for (const auto& [m, n] : hoards) {
        if (n != 1) bad.push_back("6 hoard of m" + d(m) + " in " + std::to_string(n) + " rows");
    }
    // P5 and invariant 5: lesser prizes only where no artifact or hoard is, at most lesser_max, the goal the smallest
    for (const GRow& r : w.dg) {
        std::vector<const PRow*> less, other;
        for (const PRow& p : pz) {
            if (p[1] != r[0]) continue;
            (p[2] >= 3 ? less : other).push_back(&p);
        }
        if (static_cast<I64>(less.size()) > t.at("lesser_max")) bad.push_back("5 s" + d(r[0]) + " holds " + std::to_string(less.size()) + " lesser prizes");
        if (!less.empty() && (!other.empty() || (r[4] != 5 && r[4] != 6))) bad.push_back("5 s" + d(r[0]) + " lesser prizes beside a goal");
        if ((r[4] == 5 || r[4] == 6) && (less.empty() || r[5] != (*less[0])[0] || (r[4] == 5) != ((*less[0])[2] == 3))) {
            bad.push_back("P5 s" + d(r[0]) + " has a bad lesser goal");
        }
        if (r[4] == 1) {   // the artifact goal is the smallest artifact prize
            I64 m = -1;
            for (const PRow* p : other) {
                if ((*p)[2] == 1 && (m < 0 || (*p)[4] < m)) m = (*p)[4];
            }
            if (m != r[5]) bad.push_back("D3 s" + d(r[0]) + " artifact goal");
        }
        if (!less.empty()) {   // held dungeons hold none (2)
            const auto it = w.sites.find(r[0]);
            if (it != w.sites.end() && it->second.kind == 3 && !it->second.ended) bad.push_back("5 held mine s" + d(r[0]) + " holds lesser prizes");
        }
        // 7: ranges
        if (r[6] < 1 || r[6] > LEVELS_MAX || r[2] < 0 || r[2] > 7 || r[4] < 0 || r[4] > 6) bad.push_back("7 s" + d(r[0]) + " codes or levels");
    }
    // every den and every fallen temple with a relic has a dungeon row
    for (const auto& [id, r] : dens) {
        const auto it = dg.find(id);
        if (it == dg.end() || (*it->second)[1] != 5) bad.push_back("D1 den s" + d(id) + " has no lair row");
    }
    // meta
    if (!w.meta.count(META_DEN)) bad.push_back("meta sites.den_fallbacks missing");
    // round 2 (L-P10), when the world carries the key: floor_applied is 0 or 1, 1 only with floor_item 1 and then the
    // world holds exactly one item row and no artifact row; with floor_item 1 and no artifact or item row it is 0 (no
    // eligible pair)
    if (const auto fa = w.meta.find(META_FLOOR_APPLIED); fa != w.meta.end()) {
        const auto fi = w.meta.find("prizes.floor_item");
        const std::string item = fi == w.meta.end() ? "" : fi->second;
        std::size_t arts = 0, items = 0;
        for (const PRow& p : pz) {
            arts += p[2] == 1 ? 1U : 0U;
            items += p[2] == 3 ? 1U : 0U;
        }
        if (fa->second != "0" && fa->second != "1") bad.push_back("meta prizes.floor_applied is " + fa->second);
        // P6-07b: under floor_findables >= 1 (8.5) the floor adds up to four items and the 8.4 shape does not apply
        const auto ff = w.meta.find("prizes.floor_findables");
        const bool r084 = ff == w.meta.end() || ff->second == "0";
        if (r084 && fa->second == "1" && (item != "1" || arts != 0U || items != 1U)) bad.push_back("floor applied beside " + std::to_string(arts) + " artifacts and " + std::to_string(items) + " items");
        // L-P10a (the floor's second step): with floor_item 1 a world holding no artifact and no item row has no
        // fallen-fortress dungeon (origin 3) with goal none or a cache goal below lesser_max (reading R2a-1)
        if (r084 && item == "1" && arts == 0U && items == 0U && t.count("lesser_max") != 0U) {
            for (const GRow& g : w.dg) {
                if (g[1] != 3 || (g[4] != 0 && g[4] != 6)) continue;
                I64 lesser = 0;
                for (const PRow& p : pz) lesser += (p[1] == g[0] && (p[2] == 3 || p[2] == 4)) ? 1 : 0;
                if (lesser < t.at("lesser_max")) bad.push_back("floor: fallen fortress s" + std::to_string(g[0]) + " below lesser_max and no item laid (L-P10a)");
            }
        }
    }
    (void)L;
    return bad;
}

// Invariant 2: P6-04's rows (derived_site ids <= L, site_layout sites <= L, event_site links 1 to 3) as P6-04's port
// computes them from the world's history.
inline std::vector<std::string> p604_identity_problems(const std::string& path, const p604_f::Tuning& ts) {
    std::vector<std::string> bad;
    p604_f::World w = p604_f::load_world(path);
    const p604_f::Derived dd = p604_f::derive(w, ts);
    if (!dd.fatal.empty()) return {"P6-04 port: " + dd.fatal};
    const WorldRows wr = read_world(path);
    const I64 L = L_of(wr);
    std::vector<DRow> ds;
    std::vector<LRow> sl;
    std::vector<ERow> es;
    for (const DRow& r : wr.ds) {
        if (r[0] <= L) ds.push_back(r);
    }
    for (const LRow& r : wr.sl) {
        if (r[0] <= L) sl.push_back(r);
    }
    for (const ERow& r : wr.es) {
        if (r[2] >= 1 && r[2] <= 3 && r[1] <= L) es.push_back(r);   // reading R-8
    }
    if (ds != dd.rows) bad.push_back("2: derived_site rows <= L differ from P6-04's");
    if (sl != dd.layout) bad.push_back("2: site_layout rows <= L differ from P6-04's");
    if (es != dd.links) bad.push_back("2: event_site rows of links 1 to 3 differ from P6-04's");
    return bad;
}

// The identity golden's lines of a world (20.5): `hash --detail` without `file`, `schema`, `table meta` and the five
// tables this stage writes; the row ranges of invariant 2; L; both history reports' SHA-256 without their
// generator_version line.
inline std::vector<std::string> identity_lines(const std::string& name, const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto det = worldgen::inspect::detail_hashes(opened.value());
    REQUIRE(det.ok());
    std::istringstream in(worldgen::inspect::format_detail(worldgen::Sha256Digest{}, det.value()));
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) {
        if (l.rfind("file ", 0) == 0 || l.rfind("schema ", 0) == 0 || l.rfind("table meta ", 0) == 0 || l.rfind("table layer ", 0) == 0 || l.rfind("table rock_district ", 0) == 0 || l.rfind("table plan_kit ", 0) == 0 || l.rfind("table plan_part ", 0) == 0 || l.rfind("table land_mood ", 0) == 0 || l.rfind("table creature_kind ", 0) == 0 || l.rfind("table creature_rule ", 0) == 0 || (l.rfind("table creature_place ", 0) == 0 || (l.rfind("table sky_", 0) == 0 || l.rfind("table structure", 0) == 0)) || l.rfind("table site_plan ", 0) == 0 || l.rfind("layer rock_district ", 0) == 0) continue;
        bool moved = false;
        for (const char* t : {"derived_site", "site_layout", "dungeon", "dungeon_prize", "event_site", "spellbook", "quest_template", "quest_template_param", "chronicle", "quest_hook", "quest_hook_param"}) moved = moved || l.rfind("table " + std::string(t) + " ", 0) == 0;
        if (!moved && l.rfind("table matter", 0) != 0) out.push_back(name + " " + l);   // P6-09b: the matter tables are newer than this identity
    }
    const WorldRows w = read_world(path);
    const I64 L = L_of(w);
    std::vector<DRow> ds;
    std::vector<LRow> sl;
    std::vector<ERow> es;
    for (const DRow& r : w.ds) {
        if (r[0] <= L) ds.push_back(r);
    }
    for (const LRow& r : w.sl) {
        if (r[0] <= L) sl.push_back(r);
    }
    for (const ERow& r : w.es) {
        if (r[2] >= 1 && r[2] <= 3 && r[1] <= L) es.push_back(r);   // reading R-8
    }
    out.push_back(name + " range derived_site " + p604_f::table_hash(ds));
    out.push_back(name + " range site_layout " + p604_f::table_hash(sl));
    out.push_back(name + " range event_site " + p604_f::table_hash(es));
    out.push_back(name + " L " + d(L));
    for (const auto& [word, level] : {std::pair{"summary", worldgen::inspect::HistoryLevel::summary}, std::pair{"full", worldgen::inspect::HistoryLevel::full}}) {
        const auto rep = worldgen::inspect::build_history_report(opened.value(), level);
        REQUIRE(rep.ok());
        std::string kept;
        std::istringstream rin(rep.value());
        bool first = true;
        for (std::string l; std::getline(rin, l, '\n');) {
            if (l.find("generator_version") != std::string::npos) continue;
            kept += (first ? "" : "\n") + l;
            first = false;
        }
        if (!rep.value().empty() && rep.value().back() == '\n') kept += "\n";
        out.push_back(name + " history " + word + " " + worldgen::sha256_hex(std::string_view(kept)));
    }
    return out;
}

// A world case's table hashes in the `hash --detail` convention.
inline std::map<std::string, std::string> table_hashes(const WorldRows& w) {
    std::map<std::string, std::string> out;
    out["derived_site"] = p604_f::table_hash(w.ds);
    out["site_layout"] = p604_f::table_hash(w.sl);
    out["dungeon"] = p604_f::table_hash(w.dg);
    out["event_site"] = p604_f::table_hash(w.es);
    if (w.pz) out["dungeon_prize"] = p604_f::table_hash(*w.pz);
    return out;
}

}  // namespace p604a_f
