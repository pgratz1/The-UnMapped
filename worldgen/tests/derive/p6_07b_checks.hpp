#pragma once

// P6-07b findable floor and hook polish (docs/specs/p6-07b-findable-floor.md r3): the checks of the tests that need no
// new library API (namespace p607b_f): the spec's fields and keys, the golden files, the hand-worked expect lines of the
// two grid files, the hook grids parsed for the engine, and the invariants of 11 on stored rows.
//
// The golden files are written by worldgen/tests/reference/p6_07b_floor_reference.py from the spec alone, never from C++
// output.

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_04a_checks.hpp"
#include "p6_07_checks.hpp"
#include "worldgen/inspect/hashes.hpp"

namespace p607b_f {

using I64 = std::int64_t;
inline std::string d(I64 v) { return std::to_string(v); }

// --- 7, 8, 10: the spec's constants ---------------------------------------------------------------------------------------
inline constexpr const char* VERSION = "0.63.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)   // P6-08c (P6-08b: 0.55.0)
inline constexpr I64 SCHEMA = 38;   // P6-09a 10 (L-A2)   // P6-09 17 (P6-08d: 34)   // P6-08d 11 (P6-08a: 33)                               // 8: no DDL change
inline constexpr const char* REPORT_HEADER = "# worldgen report v23";
inline constexpr I64 STREAMS = 165;                             // 8: no new stream
inline constexpr I64 PRIZES_FIELDS = 45;                        // 7.1
inline constexpr I64 HOOKS_FIELDS = 15;                         // 7.2
inline constexpr I64 META_PRIZES = 50;                          // 45 fields, floor_applied, the four counts
struct Field {
    const char* name;
    I64 lo, hi, shipped;
};
inline const std::vector<Field>& prizes_new_fields() {   // 7.1, appended after floor_item in this order
    static const std::vector<Field> f = {
        {"floor_findables", 0, 16, 4},       {"floor_guard", 0, 2, 2},          {"floor_realm_of_record", 0, 1, 1},
        {"floor_relic_weight", 0, 1000, 3},  {"floor_staff_weight", 0, 1000, 3}, {"floor_regalia_weight", 0, 1000, 4},
        {"floor_quality", 0, 1, 1},          {"floor_raid_dead", 0, 1000000, 60}, {"floor_raid_count", 0, 1000, 10},
        {"floor_last_resort", 0, 2, 2}};
    return f;
}
inline const std::vector<Field>& hooks_new_fields() {   // 7.2, appended after floor_templates in this order
    static const std::vector<Field> f = {{"relic_cast_out_cult", 0, 1, 1}, {"lair_raid_first", 0, 1, 1}, {"road_one_per_ruin", 0, 1, 1},
                                         {"faction_cap", 0, 1000, 3},      {"books_oldest_first", 0, 1, 1}};
    return f;
}
inline const std::vector<std::string>& count_keys() {   // 4.8, 8: prizes.<key>, in this order (the report's order)
    static const std::vector<std::string> k = {"floor_added", "floor_short", "floor_guarded", "floor_unguarded"};
    return k;
}
inline std::map<std::string, I64> old_prizes_edits() {   // the ten fields at 0: the 0.51.0 rules (7.1)
    std::map<std::string, I64> m;
    for (const Field& f : prizes_new_fields()) m[f.name] = 0;
    return m;
}
inline std::map<std::string, I64> old_hooks_edits() {   // the five fields at 0: the 0.51.0 rules (7.2)
    std::map<std::string, I64> m;
    for (const Field& f : hooks_new_fields()) m[f.name] = 0;
    return m;
}
// 7.1: every item chance of P6-04a 8.2, set to 0 (floor-small) or 1 (floor-miss) in the fixtures of 14.3.
inline const std::vector<std::string>& item_chances() {
    static const std::vector<std::string> c = {"order_arms", "tower_staff", "temple_relic", "smithwork", "spoils",
                                               "mine_smith", "sanctum_relic", "regalia", "caster_staff", "barrow_arms"};
    return c;
}
inline std::string bound_message(const std::string& kind, const Field& f, I64 v) {   // the loader's form (P6-04 10)
    return "'derive." + kind + "." + std::string(f.name) + "' is " + d(v) + "; expected an integer from " + d(f.lo) + " to " + d(f.hi);
}

// --- files -----------------------------------------------------------------------------------------------------------------
inline std::string source_path(const std::string& rel) { return std::string(UNMAPPED_TEST_SOURCE_ROOT) + "/" + rel; }
inline std::vector<std::string> file_lines(const std::string& path) { return p604a_f::file_lines(path); }
inline const std::vector<std::string>& golden() {
    static const std::vector<std::string> g = file_lines(source_path("worldgen/tests/golden/p6-07b-floor.txt"));
    return g;
}
inline const std::vector<std::string>& identity_golden() {
    static const std::vector<std::string> g = file_lines(source_path("worldgen/tests/golden/p6-07b-identity.txt"));
    return g;
}
inline std::vector<std::string> with_prefix(const std::vector<std::string>& lines, const std::string& prefix) {
    return p604a_f::with_prefix(lines, prefix);
}
inline std::vector<std::string> tokens(const std::string& s) { return p604a_f::tokens(s); }
inline std::string data_root() { return source_path("worldgen/tests/data/floor"); }
inline std::string small_tuning_path() { return data_root() + "/derive/prizes.toml"; }
inline std::string miss_tuning_path() { return data_root() + "/miss/derive/prizes.toml"; }
inline std::string polish_tuning_path() { return data_root() + "/hooks-polish/derive/hooks.toml"; }
// `key = value` lines of a [derive.<kind>] fixture file, in file order.
inline std::vector<std::pair<std::string, I64>> read_fields(const std::string& path) {
    std::vector<std::pair<std::string, I64>> out;
    for (const std::string& l : file_lines(path)) {
        const auto eq = l.find('=');
        if (l.empty() || l[0] == '#' || l[0] == '[' || eq == std::string::npos) continue;
        std::string k = l.substr(0, eq);
        while (!k.empty() && k.back() == ' ') k.pop_back();
        out.emplace_back(k, std::stoll(l.substr(eq + 1)));
    }
    return out;
}

// --- the grids' expect lines (floor/grids.txt: `grid`; floor/hooks-grids.txt: `hgrid`) ----------------------------------
struct Expect {
    std::string grid, line;
    bool negative = false;
};
inline std::vector<Expect> grid_expects(const std::string& file) {
    std::vector<Expect> out;
    std::string grid;
    for (const std::string& raw : file_lines(file)) {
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
inline std::string floor_grids_path() { return data_root() + "/grids.txt"; }
inline std::string hook_grids_path() { return data_root() + "/hooks-grids.txt"; }
inline std::vector<std::string> grid_names(const std::string& file) {
    std::vector<std::string> out;
    for (const std::string& raw : file_lines(file)) {
        const auto t = tokens(raw.substr(0, raw.find('#')));
        if (!t.empty() && t[0] == "grid") out.push_back(t.at(1));
    }
    return out;
}
// The golden's result lines of one grid (`grid` or `hgrid`), without the prefix.
inline std::vector<std::string> golden_results(const std::string& head, const std::string& grid) {
    std::vector<std::string> out;
    const std::string p = head + " " + grid + " ";
    for (const auto& l : with_prefix(golden(), p)) out.push_back(l.substr(p.size()));
    return out;
}
template <class Results>
inline std::vector<std::string> expect_failures(const std::string& file, const Results& results_of) {
    std::vector<std::string> bad;
    for (const Expect& e : grid_expects(file)) {
        const std::vector<std::string> res = results_of(e.grid);
        if (e.negative) {
            const std::size_t n = tokens(e.line).size();
            for (const auto& r : res) {
                auto t = tokens(r);
                if (t.size() > n) t.resize(n);
                std::string head;
                for (const auto& x : t) head += (head.empty() ? "" : " ") + x;
                if (p604a_f::matches(head, e.line)) bad.push_back(e.grid + ": '!" + e.line + "' matched by '" + r + "'");
            }
            continue;
        }
        const auto n = std::count_if(res.begin(), res.end(), [&](const std::string& r) { return p604a_f::matches(r, e.line); });
        if (n != 1) bad.push_back(e.grid + ": '" + e.line + "' matched " + std::to_string(n) + " times");
    }
    return bad;
}

// --- the hook grids, parsed as P6-07's (p607_f::Grid), from floor/hooks-grids.txt ---------------------------------------
// The grid tuning is p607_f::shipped_tuning() (the ten fields of P6-07) plus the five fields of 7.2 at their shipped values,
// with floor = 0.
inline std::vector<p607_f::Grid> parse_hook_grids() {
    std::vector<p607_f::Grid> grids;
    p607_f::Grid* cur = nullptr;
    for (const std::string& raw : file_lines(hook_grids_path())) {
        const auto t = tokens(raw.substr(0, raw.find('#')));
        if (t.empty()) continue;
        if (t[0] == "grid") {
            p607_f::Grid g;
            g.name = t.at(1);
            g.tuning = p607_f::shipped_tuning();
            for (const Field& f : hooks_new_fields()) g.tuning[f.name] = f.shipped;
            g.tuning["floor"] = 0;
            g.caps = p607_f::shipped_caps();
            if (t.size() > 2 && t[2].rfind("from=", 0) == 0) {
                const std::string base = t[2].substr(5);
                const auto it = std::find_if(grids.begin(), grids.end(), [&](const p607_f::Grid& x) { return x.name == base; });
                REQUIRE_MESSAGE(it != grids.end(), "grid base " << base);
                g.tuning = it->tuning;
                g.caps = it->caps;
                g.end = it->end;
                g.recs = it->recs;
            }
            grids.push_back(std::move(g));
            cur = &grids.back();
        } else if (t[0] == "expect") {
            continue;
        } else if (t[0] == "end") {
            cur->end = std::stoll(t.at(1));
        } else if (t[0] == "tuning") {
            for (const auto& [k, v] : p607_f::kv_of(t, 1)) cur->tuning[k] = std::stoll(v);
        } else if (t[0] == "cap") {
            for (const auto& [k, v] : p607_f::kv_of(t, 1)) cur->caps[std::stoi(k)] = std::stoll(v);
        } else if (t[0] == "drop" || t[0] == "set") {
            const auto kv = p607_f::kv_of(t, 1);
            std::string head, id;
            for (const auto& [k, v] : kv) {
                if (k == "head") head = v;
                if (k == "id") id = v;
            }
            if (t[0] == "drop") {
                std::erase_if(cur->recs, [&](const p607_f::GridRec& r) { return r.head == head && r.ident() == id; });
            } else {
                for (p607_f::GridRec& r : cur->recs) {
                    if (r.head != head || r.ident() != id) continue;
                    for (const auto& [k, v] : kv) {
                        if (k == "head" || k == "id") continue;
                        auto it = std::find_if(r.kv.begin(), r.kv.end(), [&](const auto& p) { return p.first == k; });
                        if (it != r.kv.end()) it->second = v;
                        else r.kv.emplace_back(k, v);
                    }
                }
            }
        } else {
            cur->recs.push_back({t[0], p607_f::kv_of(t, 1)});
        }
    }
    return grids;
}

// --- invariants of 11 on stored rows -------------------------------------------------------------------------------------
inline I64 meta_int(const std::map<std::string, std::string>& m, const std::string& k) {
    const auto it = m.find(k);
    return it == m.end() ? 0 : std::stoll(it->second);   // 8: a missing new key reads as 0
}
inline I64 findable_count(const p604a_f::WorldRows& w) {
    I64 n = 0;
    if (w.pz) {
        for (const auto& p : *w.pz) n += (p[2] == 1 || p[2] == 3) ? 1 : 0;
    }
    return n;
}
inline bool undead(const p604a_f::WorldRows& w, I64 itype, I64 inh) {
    if (itype == 5) return true;
    if (itype == 1) return w.monsters.count(inh) != 0U && w.wake.count(w.monsters.at(inh).kind) != 0U && w.wake.at(w.monsters.at(inh).kind) == 2;
    if (itype == 7) return w.wake.count(inh) != 0U && w.wake.at(inh) == 2;
    return false;
}
// 2, 4.8, F1: the counts against the stored rows of one world.
inline std::vector<std::string> floor_count_problems(const p604a_f::WorldRows& w) {
    std::vector<std::string> bad;
    const I64 N = meta_int(w.meta, "prizes.floor_findables");
    const I64 added = meta_int(w.meta, "prizes.floor_added"), shortv = meta_int(w.meta, "prizes.floor_short");
    const I64 guarded = meta_int(w.meta, "prizes.floor_guarded"), unguarded = meta_int(w.meta, "prizes.floor_unguarded");
    const I64 applied = meta_int(w.meta, "prizes.floor_applied"), item = meta_int(w.meta, "prizes.floor_item");
    const I64 F = findable_count(w);
    if (N >= 1 && item == 1) {
        if (shortv != std::max<I64>(0, N - F)) bad.push_back("4.8: floor_short " + d(shortv) + " with " + d(F) + " findables, N " + d(N));
        if (F < N && shortv == 0) bad.push_back("2: " + d(F) + " findables and floor_short 0");
        if (applied != (added > 0 ? 1 : 0)) bad.push_back("4.8: floor_applied " + d(applied) + " with floor_added " + d(added));
        if (guarded + unguarded > added) bad.push_back("4.8: guarded + unguarded > added");
    }
    if (item != 1 && (applied != 0 || added != 0 || guarded != 0 || unguarded != 0)) bad.push_back("F1: floor counts with floor_item 0");
    return bad;
}
// 1, 5: the world `now` against the same world generated with the ten and five fields at 0 (the 0.51.0 rules): every
// `hash --detail` line but file, meta and the four tables equal; dungeon and dungeon_prize equal when F >= N; a dungeon the
// floor changed differs only in its goal, levels and (from 0) an inhabitant of type 6; the undead count equal.
inline std::vector<std::string> detail_lines(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto det = worldgen::inspect::detail_hashes(opened.value());
    REQUIRE(det.ok());
    std::istringstream in(worldgen::inspect::format_detail(worldgen::Sha256Digest{}, det.value()));
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) out.push_back(l);
    return out;
}
inline bool moved_table_line(const std::string& l, bool with_dungeon) {
    for (const char* t : {"table quest_hook ", "table quest_hook_param "}) {
        if (l.rfind(t, 0) == 0) return true;
    }
    if (with_dungeon) {
        for (const char* t : {"table dungeon ", "table dungeon_prize "}) {
            if (l.rfind(t, 0) == 0) return true;
        }
    }
        // P6-09b (0.62.0): the stage matter runs last, so the eight matter tables are left out with the other later stages' tables
    return l.rfind("file ", 0) == 0 || l.rfind("table meta ", 0) == 0 || l.rfind("table layer ", 0) == 0 || l.rfind("table rock_district ", 0) == 0 || l.rfind("table plan_kit ", 0) == 0 || l.rfind("table plan_part ", 0) == 0 || l.rfind("table land_mood ", 0) == 0 || l.rfind("table creature_kind ", 0) == 0 || l.rfind("table creature_rule ", 0) == 0 || (l.rfind("table creature_place ", 0) == 0 || (l.rfind("table sky_", 0) == 0 || l.rfind("table structure", 0) == 0)) || l.rfind("table site_plan ", 0) == 0 || (l.rfind("layer rock_district ", 0) == 0 || l.rfind("table matter", 0) == 0);
}
inline std::vector<std::string> identity_problems(const std::string& now, const std::string& old) {
    std::vector<std::string> bad;
    const p604a_f::WorldRows a = p604a_f::read_world(now), b = p604a_f::read_world(old);
    const I64 N = meta_int(a.meta, "prizes.floor_findables");
    // F: findables after pass 1 = the old world's findables less its 8.4 item
    const I64 F = findable_count(b) - meta_int(b.meta, "prizes.floor_applied");
    const bool floor_ran = F < N && meta_int(a.meta, "prizes.floor_item") == 1;
    const auto la = detail_lines(now), lb = detail_lines(old);
    std::vector<std::string> fa, fb;
    for (const auto& l : la) {
        if (!moved_table_line(l, floor_ran)) fa.push_back(l);
    }
    for (const auto& l : lb) {
        if (!moved_table_line(l, floor_ran)) fb.push_back(l);
    }
    if (fa != fb) {
        for (std::size_t i = 0; i < std::min(fa.size(), fb.size()); ++i) {
            if (fa[i] != fb[i]) {
                bad.push_back("1: '" + fa[i] + "' against '" + fb[i] + "'");
                break;
            }
        }
        if (bad.empty()) bad.push_back("1: detail line counts differ");
    }
    if (!floor_ran && meta_int(a.meta, "prizes.floor_added") != 0) bad.push_back("4.1: F >= N and floor_added > 0");
    std::map<I64, p604a_f::GRow> old_rows;
    for (const auto& r : b.dg) old_rows[r[0]] = r;
    I64 ua = 0, ub = 0;
    for (const auto& r : a.dg) ua += undead(a, r[2], r[3]) ? 1 : 0;
    for (const auto& r : b.dg) ub += undead(b, r[2], r[3]) ? 1 : 0;
    if (ua != ub) bad.push_back("5: the undead count moved from " + d(ub) + " to " + d(ua));
    if (a.dg.size() != b.dg.size()) bad.push_back("1: dungeon row count moved");
    for (const auto& r : a.dg) {
        if (old_rows.count(r[0]) == 0U) {
            bad.push_back("1: s" + d(r[0]) + " is a new dungeon");
            continue;
        }
        const auto& o = old_rows.at(r[0]);
        if (r[1] != o[1]) bad.push_back("1: s" + d(r[0]) + " origin moved");
        if (r[2] != o[2] && !(o[2] == 0 && r[2] == 6)) bad.push_back("5: s" + d(r[0]) + " inhabitant_type " + d(o[2]) + " -> " + d(r[2]));
        if (r[2] == o[2] && r[3] != o[3]) bad.push_back("5: s" + d(r[0]) + " inhabitant moved");
    }
    return bad;
}
// 3 (5's (a) to (c)) on a world with the stage's tables, given T25's cap.
inline std::vector<std::string> hooked_problems(const std::string& path, I64 kappa) {
    std::vector<std::string> bad;
    const p604a_f::WorldRows a = p604a_f::read_world(path);
    const p607_f::WorldRows h = p607_f::read_world(path);
    const I64 N = meta_int(a.meta, "prizes.floor_findables");
    if (N < 1 || kappa < N || !h.hooks || h.hooks->empty() || !a.pz) return bad;
    const std::set<I64> ps = p607_f::pointed_sites(h);
    I64 fh = 0, fn = 0;
    std::set<I64> dsites;
    for (const auto& p : *a.pz) {
        if (p[2] != 1 && p[2] != 3) continue;
        ++fn;
        fh += ps.count(p[1]) != 0U ? 1 : 0;
        dsites.insert(p[1]);
    }
    I64 dfh = 0;
    for (I64 s : dsites) dfh += ps.count(s) != 0U ? 1 : 0;
    if (dfh < std::min<I64>(static_cast<I64>(dsites.size()), kappa)) bad.push_back("3a: " + d(dfh) + " of " + d(static_cast<I64>(dsites.size())) + " findable dungeons hooked");
    if (meta_int(a.meta, "prizes.floor_added") > 0 && fh != fn) bad.push_back("3b: " + d(fh) + " of " + d(fn) + " findables hooked in a floor world");
    if (fh < std::min<I64>(fn, 4)) bad.push_back("3c: " + d(fh) + " findables hooked of " + d(fn));
    return bad;
}
// 6 on the stored prize rows that are not in the old world (the floor's rows): source_event set, quality in 1 to 3.
inline std::vector<std::string> origin_problems(const std::string& now, const std::string& old) {
    std::vector<std::string> bad;
    const p604a_f::WorldRows a = p604a_f::read_world(now), b = p604a_f::read_world(old);
    if (!a.pz || !b.pz) return bad;
    std::multiset<std::tuple<I64, I64, I64, I64, I64, I64, I64, I64, I64>> was;   // the row without its id
    for (const auto& p : *b.pz) was.insert({p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9]});
    for (const auto& p : *a.pz) {
        const auto k = std::make_tuple(p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9]);
        const auto it = was.find(k);
        if (it != was.end()) {
            was.erase(it);
            continue;
        }
        if (p[2] != 3) continue;   // a cache recomputed by 4.5 is no floor item; 8.4's item gone is fine
        if (p[9] == 0) bad.push_back("6: p" + d(p[0]) + " has source_event 0");
        if (p[5] < 1 || p[5] > 3) bad.push_back("6: p" + d(p[0]) + " quality " + d(p[5]));
        if (p[3] < 1 || p[3] > 5) bad.push_back("6: p" + d(p[0]) + " subkind " + d(p[3]));
        if (p[3] != 5 && p[8] != 0 && p[3] != 1 && p[3] != 2) bad.push_back("6: p" + d(p[0]) + " of class " + d(p[3]) + " names a figure");
        if (p[3] == 5 && p[8] == 0) bad.push_back("6: p" + d(p[0]) + " a staff with no caster");
    }
    return bad;
}
// 7 on a world with the stage's tables and the five fields of tuning `t`.
inline std::vector<std::string> polish_problems(const std::string& path, const std::map<std::string, I64>& t) {
    std::vector<std::string> bad;
    const p607_f::WorldRows w = p607_f::read_world(path);
    if (!w.hooks) return bad;
    const auto pb = p607_f::params_by_hook(w);
    const auto params = [&](const p607_f::HRow& h) { return pb.count(h[0]) != 0U ? pb.at(h[0]) : std::vector<I64>{}; };
    if (t.at("relic_cast_out_cult") == 1) {
        for (const auto& h : *w.hooks) {
            const auto ps = params(h);
            if (h[1] == 1 && ps.size() > 1 && ps[1] == 1 && h[2] == 3) bad.push_back("7: T1 cast-out h" + d(h[0]) + " given by a realm");
        }
    }
    if (t.at("road_one_per_ruin") == 1) {
        std::set<I64> ruins, events;
        for (const auto& h : *w.hooks) {
            if (h[1] != 21) continue;
            const auto ps = params(h);
            REQUIRE(ps.size() >= 2U);
            const bool sa = w.standing.count(ps[0]) != 0U && w.standing.at(ps[0]);
            const bool sb = w.standing.count(ps[1]) != 0U && w.standing.at(ps[1]);
            const I64 ruin = (sa && sb) ? 0 : (sa ? ps[1] : ps[0]);
            if ((ruin != 0 && !ruins.insert(ruin).second) || !events.insert(h[12]).second) bad.push_back("7: T21 h" + d(h[0]) + " shares a ruin or an event");
        }
    }
    if (t.at("faction_cap") >= 1) {
        std::map<I64, I64> n;
        for (const auto& h : *w.hooks) {
            if (h[14] == 1) continue;
            std::set<I64> fs;
            if (h[2] == 7) fs.insert(h[3]);
            const auto ps = params(h);
            const auto& tp = p607_f::tpl(h[1]);
            for (std::size_t k = 0; k < tp.params.size() && k < ps.size(); ++k) {
                if (tp.params[k].type == 7 && ps[k] != 0) fs.insert(ps[k]);
            }
            for (I64 f : fs) ++n[f];
        }
        for (const auto& [f, c] : n) {
            if (c > t.at("faction_cap")) bad.push_back("7: faction f" + d(f) + " named by " + d(c) + " regular rows");
        }
    }
    return bad;
}

// --- 10: report v12 ----------------------------------------------------------------------------------------------------------
inline std::vector<std::string> report_problems(const std::string& path) {
    std::vector<std::string> bad;
    const std::string rep = p607_f::report_of(path);
    if (rep.rfind(REPORT_HEADER, 0) != 0) bad.push_back("10: header is not the current one");
    const p604a_f::WorldRows w = p604a_f::read_world(path);
    const auto ds = p607_f::report_block(rep, "derived_sites");
    const auto fi = std::find_if(ds.begin(), ds.end(), [](const std::string& l) { return l.rfind("floor_item = ", 0) == 0; });
    if (fi == ds.end() || ds.end() - fi < 3) {
        bad.push_back("10: [derived_sites] has no floor_item line followed by two lines");
    } else {
        std::string counts;
        for (const auto& k : count_keys()) counts += (counts.empty() ? "" : "/") + d(meta_int(w.meta, "prizes." + k));
        if (*(fi + 1) != "findable_prizes = " + d(findable_count(w))) bad.push_back("10: '" + *(fi + 1) + "'");
        if (*(fi + 2) != "floor_findables = " + counts) bad.push_back("10: '" + *(fi + 2) + "'");
    }
    const auto qh = p607_f::report_block(rep, "quest_hooks");
    const auto fh = std::find_if(qh.begin(), qh.end(), [](const std::string& l) { return l.rfind("findables_hooked = ", 0) == 0; });
    const p607_f::WorldRows h = p607_f::read_world(path);
    const std::set<I64> ps = p607_f::pointed_sites(h);
    I64 hooked = 0;
    for (const auto& [site, kind] : h.prize_rows) hooked += ((kind == 1 || kind == 3) && ps.count(site) != 0U) ? 1 : 0;
    if (fh == qh.end() || fh + 1 == qh.end()) {
        bad.push_back("10: [quest_hooks] has no findables_hooked line followed by one");
    } else if (*(fh + 1) != "findable_prizes_hooked = " + d(hooked) + "/" + d(findable_count(w))) {
        bad.push_back("10: '" + *(fh + 1) + "'");
    }
    return bad;
}

}  // namespace p607b_f
