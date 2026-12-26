#pragma once

// P6-07 quest hooks and placed chronicles (docs/specs/p6-07-quest-hooks.md r2): the test side that needs no new library
// API (namespace p607_f): the spec's constants, the compiled catalogue of 6.1, codes, fields and meta keys, the golden
// readers (p6-07-hooks.txt, p6-07-identity.txt, grids.txt), a grid parser for the engine adapter, a reader of a
// world's stored rows through the generic table reader, the invariants of 15 that a stored world shows (2 to 7 as far
// as the stored rows show them), both report blocks of 13 recomputed from stored rows and the identity lines
// (invariant 1). Written from the spec, never from the implementation.

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_03_checks.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/inspect/hashes.hpp"
#include "worldgen/inspect/history_report.hpp"
#include "worldgen/inspect/report.hpp"

namespace p607_f {

using I64 = std::int64_t;
inline std::string d(I64 v) { return std::to_string(v); }

// --- the spec's values --------------------------------------------------------------------------------------------------
inline constexpr const char* VERSION = "0.62.0";   // P6-09b (P6-09a: 0.61.0)   // P6-09a (P6-09d: 0.60.0)   // P6-09d (P6-09: 0.59.0)   // P6-09 (P6-08d: 0.58.0)   // P6-08d (P6-08a: 0.57.0)   // P6-08a (P6-08c: 0.56.0)   // P6-08c (P6-08b: 0.55.0)
inline constexpr I64 SCHEMA = 37;   // P6-09a 10 (L-A2)   // P6-09 17 (P6-08d: 34)   // P6-08d 11 (P6-08a: 33)
inline constexpr const char* REPORT_HEADER = "# worldgen report v22";
inline constexpr const char* SCHEMA_REFUSAL = "world schema version 27, this build reads 37";
inline constexpr I64 STREAMS = 165;           // 17: no draw, no stream
inline constexpr I64 EMPTY_WORLD_PAGES = 69;  // 9.1
inline constexpr I64 DDL_STATEMENTS = 54;     // 9.1
inline constexpr const char* STAGE = "hooks";
inline constexpr I64 STAGE_INDEX = 17;        // P6-08a 3 [r2]: the last stage, after creatures (P6-07: 13, after spellbooks)
inline constexpr int TEMPLATE_COUNT = 25;     // the templates of P6-07 (the hand grids write each of them)
inline constexpr int TEMPLATE_MAX = 26;       // P6-08a 12a [r2]: T26 `creature_sought`, computed from the creature rows
inline constexpr int TYPE_CREATURE_PLACE = 13;   // P6-08a 12a.2
inline constexpr int ANNALS = 1, ROLL = 2;
inline constexpr int KEPT = 1, LEFT = 2, PLUNDERED = 3, CARRIED = 4;
inline constexpr int TYPE_ROAD = 11, TYPE_CHRONICLE = 12, PTYPE_EVENT = 20, PTYPE_PRIZE = 21, PTYPE_BOOK = 22, PTYPE_COPY = 23;

struct Param {
    const char* key;
    int type;
};
struct Template {
    int number;
    const char* key;
    int cls;   // 1 ready, 2 tension, 3 prize talk
    const char* form;
    int target_type;   // 0: varies (T11: 3 or 4; T18: 5 or 4)
    std::vector<Param> params;
    I64 cap;   // shipped
};
// 6.1, ascending number.
inline const std::vector<Template>& catalogue() {
    static const std::vector<Template> c = {
        {1, "relic_lost", 1, "recover", 10, {{"site", 9}, {"cast_out", 0}, {"carried", 0}, {"monster", 8}}, 64},
        {2, "relic_hoarded", 1, "recover", 10, {{"monster", 8}, {"lair", 9}}, 64},
        {3, "regalia_held", 1, "recover", 10, {{"keeper", 3}, {"taken", 20}}, 64},
        {4, "corrupt_court", 1, "recover", 10, {{"ruler", 6}, {"corruption", 20}}, 64},
        {5, "forsworn_hero", 1, "find", 6, {{"artifact", 10}, {"corruption", 20}, {"realm", 3}}, 64},
        {6, "dark_blade_rest", 1, "recover", 9, {{"artifact", 10}, {"buried", 6}, {"corruptions", 0}}, 64},
        {7, "sealed_horror", 1, "clear", 8, {{"lair", 9}, {"hold", 4}, {"warren", 0}}, 64},
        {8, "hidden_cult_town", 1, "find", 4, {{"faction", 7}, {"god", 2}}, 64},
        {9, "hidden_cult_sanctum", 1, "clear", 9, {{"faction", 7}, {"god", 2}}, 64},
        {10, "cult_exiles", 1, "clear", 9, {{"faction", 7}, {"town", 4}, {"refuge", 0}}, 64},
        {11, "dark_deed_wrong", 1, "deliver", 0, {{"deed", 0}, {"corruption", 20}, {"race", 1}}, 64},
        {12, "order_exile", 1, "deliver", 9, {{"host", 3}, {"realm", 3}, {"chronicle", 12}}, 64},
        {13, "order_watch", 1, "deliver", 9, {{"sworn_type", 0}, {"sworn_id", 0}, {"chronicle", 12}}, 64},
        {14, "order_disbanded", 1, "find", 9, {{"order", 7}, {"chronicle", 12}}, 64},
        {15, "guild_barred", 1, "deliver", 3, {{"motive", 0}, {"town", 4}}, 64},
        {16, "lair_near_town", 2, "clear", 8, {{"lair", 9}, {"cells", 0}, {"raid", 20}}, 24},
        {17, "heir_in_exile", 2, "deliver", 3, {{"host", 3}, {"ruler", 6}}, 16},
        {18, "claim_unpressed", 2, "deliver", 0, {{"holder", 3}}, 4},
        {19, "vassal_grievance", 2, "deliver", 3, {{"grievance", 0}, {"submission", 20}}, 12},
        {20, "hero_lost", 2, "find", 9, {{"hero", 6}, {"monster", 8}, {"artifact", 10}}, 16},
        {21, "road_given_up", 1, "find", 11, {{"from", 4}, {"to", 4}, {"bridges", 0}}, 3},
        {22, "chronicle_sought", 1, "recover", 12, {{"state", 0}}, 12},
        {23, "book_sought", 1, "recover", 9, {{"copy", 23}, {"book", 22}, {"author", 6}}, 4},
        {24, "restless_dead", 1, "clear", 9, {{"dead", 6}, {"artifact", 10}}, 4},
        {25, "prize_talk", 3, "recover", 9, {{"prize", 21}}, 6},
        {26, "creature_sought", 1, "find", 13, {{"kind", 0}, {"reason", 0}, {"mood", 0}, {"site", 9}}, 2},   // P6-08a 12a.2 [r2]
    };
    return c;
}
inline const Template& tpl(I64 n) {
    REQUIRE_MESSAGE((n >= 1 && n <= TEMPLATE_MAX), "template " << n);
    return catalogue()[static_cast<std::size_t>(n - 1)];
}
inline const std::vector<std::string>& class_words() {   // 11: hook_class_word(0..3)
    static const std::vector<std::string> w = {"", "ready", "tension", "prize talk"};
    return w;
}
inline const std::vector<std::string>& kind_words() {   // 11: chronicle_kind_word(0..2)
    static const std::vector<std::string> w = {"", "annals", "roll of battles"};
    return w;
}
inline const std::vector<std::string>& state_words() {   // 11: chronicle_state_word(0..4)
    static const std::vector<std::string> w = {"", "kept", "left", "plundered", "carried"};
    return w;
}

struct Field {
    const char* name;
    I64 lo, hi, shipped;
};
inline const std::vector<Field>& fields() {   // 8.2, in file order
    static const std::vector<Field> f = {{"annals", 0, 1, 1},         {"annals_min_years", 0, 12000, 100}, {"rolls", 0, 1, 1},
                                         {"roll_min_battles", 1, 1000, 1}, {"plunder", 0, 1, 1},          {"near_cells", 1, 1024, 128},
                                         {"claim_years", 0, 12000, 500}, {"floor", 0, 1, 1},             {"floor_hooks", 0, 1000, 10},
                                         {"floor_templates", 0, 25, 4},
                                         // P6-07b 7.2 (0.53.0): the five polish fields, absent = 0 in a data root that lacks them
                                         {"relic_cast_out_cult", 0, 1, 1}, {"lair_raid_first", 0, 1, 1}, {"road_one_per_ruin", 0, 1, 1},
                                         {"faction_cap", 0, 1000, 3}, {"books_oldest_first", 0, 1, 1}};
    return f;
}
inline const std::vector<std::string>& count_names() {   // 9.3
    static const std::vector<std::string> c = {"capped", "fallback", "floor_added", "floor_short", "skipped", "variety_short"};
    return c;
}
using Tuning = std::map<std::string, I64>;
inline Tuning shipped_tuning() {
    Tuning t;
    for (const Field& f : fields()) t[f.name] = f.shipped;
    return t;
}
inline std::map<int, I64> shipped_caps() {
    std::map<int, I64> c;
    for (const Template& t : catalogue()) c[t.number] = t.cap;
    return c;
}
inline std::vector<std::string> meta_keys() {   // 9.3: in key (byte) order
    std::vector<std::string> k = {"chronicles.no_place", "chronicles.survived"};
    for (const Field& f : fields()) k.push_back("hooks." + std::string(f.name));
    for (const std::string& c : count_names()) k.push_back("hooks." + c);
    std::sort(k.begin(), k.end());
    return k;
}

// --- files ----------------------------------------------------------------------------------------------------------------
inline std::string source_path(const std::string& rel) { return std::string(UNMAPPED_TEST_SOURCE_ROOT) + "/" + rel; }
inline std::vector<std::string> file_lines(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing " << path);
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) {
        REQUIRE_MESSAGE((l.empty() || l.back() != '\r'), path << " is not LF");
        if (l.empty() || l[0] == '#') continue;
        out.push_back(l);
    }
    return out;
}
inline const std::vector<std::string>& golden() {
    static const std::vector<std::string> g = file_lines(source_path("worldgen/tests/golden/p6-07-hooks.txt"));
    return g;
}
inline const std::vector<std::string>& identity_golden() {
    static const std::vector<std::string> g = file_lines(source_path("worldgen/tests/golden/p6-07-identity.txt"));
    return g;
}
inline std::vector<std::string> with_prefix(const std::vector<std::string>& lines, const std::string& prefix) {
    std::vector<std::string> out;
    for (const auto& l : lines) {
        if (l.rfind(prefix, 0) == 0) out.push_back(l);
    }
    return out;
}
inline std::string golden_value(const std::string& prefix) {
    const auto g = with_prefix(golden(), prefix);
    REQUIRE_MESSAGE(g.size() == 1U, "golden lines with prefix '" << prefix << "': " << g.size());
    return g[0].substr(prefix.size());
}
inline std::vector<std::string> tokens(const std::string& s) {
    std::istringstream in(s);
    std::vector<std::string> out;
    for (std::string t; in >> t;) out.push_back(t);
    return out;
}
inline std::string fixture_root() { return source_path("worldgen/tests/data/hooks"); }
inline std::string fixture_tuning_path() { return fixture_root() + "/derive/hooks.toml"; }
inline std::string shipped_root() { return source_path("game/data"); }
// `name = value` lines of [derive.hooks] in a tuning file, in file order.
inline std::vector<std::pair<std::string, I64>> read_tuning_file(const std::string& path) {
    std::vector<std::pair<std::string, I64>> t;
    bool in_table = false;
    for (const std::string& l : file_lines(path)) {
        if (l.rfind("[", 0) == 0) {
            in_table = l == "[derive.hooks]";
            continue;
        }
        if (!in_table) continue;
        const auto eq = l.find('=');
        REQUIRE(eq != std::string::npos);
        const auto tk = tokens(l.substr(0, eq));
        REQUIRE(tk.size() == 1U);
        t.emplace_back(tk[0], std::stoll(l.substr(eq + 1)));
    }
    return t;
}
// A template file of quest_hooks/: its [quest_hook.<key>] table as (key, number, title, form, cap).
struct TemplateFile {
    std::string key, title, form;
    I64 number = 0, cap = 0;
};
inline TemplateFile read_template_file(const std::string& path) {
    TemplateFile f;
    for (const std::string& l : file_lines(path)) {
        if (l.rfind("[quest_hook.", 0) == 0) {
            f.key = l.substr(12, l.size() - 13);
            continue;
        }
        const auto eq = l.find('=');
        if (eq == std::string::npos) continue;
        const auto k = tokens(l.substr(0, eq));
        std::string v = l.substr(eq + 1);
        v.erase(0, v.find_first_not_of(' '));
        if (k.size() != 1U) continue;
        if (k[0] == "number") f.number = std::stoll(v);
        if (k[0] == "cap") f.cap = std::stoll(v);
        if (k[0] == "title") f.title = v.substr(1, v.size() - 2);
        if (k[0] == "form") f.form = v.substr(1, v.size() - 2);
    }
    return f;
}

// --- the grids (worldgen/tests/data/hooks/grids.txt) --------------------------------------------------------------------------
inline std::string grids_path() { return fixture_root() + "/grids.txt"; }
inline std::vector<std::string> grid_names() {
    std::vector<std::string> out;
    for (const std::string& l : file_lines(grids_path())) {
        const auto t = tokens(l.substr(0, l.find('#')));
        if (!t.empty() && t[0] == "grid") out.push_back(t.at(1));
    }
    return out;
}
// The hand-worked lines of each grid (`expect`), and of the grid `fate` (`expectfate`), in file order.
inline std::map<std::string, std::vector<std::string>> grid_expects(const std::string& word = "expect") {
    std::map<std::string, std::vector<std::string>> out;
    std::string cur;
    for (const std::string& l : file_lines(grids_path())) {
        const auto t = tokens(l.substr(0, l.find('#')));
        if (t.empty()) continue;
        if (t[0] == "grid") {
            cur = t.at(1);
            out[cur];
        } else if (t[0] == word) {
            std::string s;
            for (std::size_t k = 1; k < t.size(); ++k) s += (k > 1 ? " " : "") + t[k];
            out[cur].push_back(s);
        }
    }
    return out;
}
// The golden's result lines of a grid (`grid <name> <line>`), in order.
inline std::vector<std::string> grid_results(const std::string& grid) {
    std::vector<std::string> out;
    for (const std::string& l : with_prefix(golden(), "grid " + grid + " ")) out.push_back(l.substr(("grid " + grid + " ").size()));
    return out;
}
// The golden's 10.2 lines (`fate ...`, `ruin_site_of ...`), in order.
inline std::vector<std::string> fate_results() {
    std::vector<std::string> out;
    for (const std::string& l : golden()) {
        if (l.rfind("fate ", 0) == 0 || l.rfind("ruin_site_of ", 0) == 0) out.push_back(l);
    }
    return out;
}

// A parsed grid (the reference's parse_grids): records in file order after `from=`, `drop` and `set`; the tuning is the
// shipped one with floor 0 unless the grid sets it; the caps are 6.1's unless the grid sets them.
struct GridRec {
    std::string head;
    std::vector<std::pair<std::string, std::string>> kv;   // in line order
    [[nodiscard]] std::optional<std::string> get(const std::string& k) const {
        for (const auto& [a, b] : kv) {
            if (a == k) return b;
        }
        return std::nullopt;
    }
    [[nodiscard]] I64 i(const std::string& k, I64 dflt = 0) const {
        const auto v = get(k);
        return v ? std::stoll(*v) : dflt;
    }
    [[nodiscard]] std::optional<I64> opt(const std::string& k) const {   // `-` or absent: NULL
        const auto v = get(k);
        if (!v || *v == "-") return std::nullopt;
        return std::stoll(*v);
    }
    [[nodiscard]] std::string ident() const { return get("id").value_or(get("site").value_or("")); }
};
struct Grid {
    std::string name;
    Tuning tuning;
    std::map<int, I64> caps;
    I64 end = 1000;
    std::vector<GridRec> recs;
};
inline std::vector<std::pair<std::string, std::string>> kv_of(const std::vector<std::string>& t, std::size_t from) {
    std::vector<std::pair<std::string, std::string>> out;
    for (std::size_t k = from; k < t.size(); ++k) {
        const auto eq = t[k].find('=');
        REQUIRE_MESSAGE(eq != std::string::npos, "grid token " << t[k]);
        out.emplace_back(t[k].substr(0, eq), t[k].substr(eq + 1));
    }
    return out;
}
inline std::vector<Grid> parse_grids() {
    std::vector<Grid> grids;
    Grid* cur = nullptr;
    for (const std::string& raw : file_lines(grids_path())) {
        const auto t = tokens(raw.substr(0, raw.find('#')));
        if (t.empty()) continue;
        if (t[0] == "grid") {
            Grid g;
            g.name = t.at(1);
            g.tuning = shipped_tuning();
            g.tuning["floor"] = 0;
            for (const char* n : {"relic_cast_out_cult", "lair_raid_first", "road_one_per_ruin", "faction_cap", "books_oldest_first"}) g.tuning[n] = 0;   // P6-07b: the grids run the 0.51.0 rules
            g.caps = shipped_caps();
            if (t.size() > 2 && t[2].rfind("from=", 0) == 0) {
                const std::string base = t[2].substr(5);
                const auto it = std::find_if(grids.begin(), grids.end(), [&](const Grid& x) { return x.name == base; });
                REQUIRE_MESSAGE(it != grids.end(), "grid base " << base);
                g.tuning = it->tuning;
                g.caps = it->caps;
                g.end = it->end;
                g.recs = it->recs;
            }
            grids.push_back(std::move(g));
            cur = &grids.back();
        } else if (t[0] == "expect" || t[0] == "expectfate") {
            continue;
        } else if (t[0] == "end") {
            cur->end = std::stoll(t.at(1));
        } else if (t[0] == "tuning") {
            for (const auto& [k, v] : kv_of(t, 1)) cur->tuning[k] = std::stoll(v);
        } else if (t[0] == "cap") {
            for (const auto& [k, v] : kv_of(t, 1)) cur->caps[std::stoi(k)] = std::stoll(v);
        } else if (t[0] == "drop" || t[0] == "set") {
            const auto kv = kv_of(t, 1);
            std::string head, id;
            for (const auto& [k, v] : kv) {
                if (k == "head") head = v;
                if (k == "id") id = v;
            }
            if (t[0] == "drop") {
                std::erase_if(cur->recs, [&](const GridRec& r) { return r.head == head && r.ident() == id; });
            } else {
                for (GridRec& r : cur->recs) {
                    if (r.head != head || r.ident() != id) continue;
                    for (const auto& [k, v] : kv) {
                        if (k == "head" || k == "id") continue;
                        auto it = std::find_if(r.kv.begin(), r.kv.end(), [&](const auto& p) { return p.first == k; });
                        if (it != r.kv.end()) {
                            it->second = v;
                        } else {
                            r.kv.emplace_back(k, v);
                        }
                    }
                }
            }
        } else {
            cur->recs.push_back({t[0], kv_of(t, 1)});
        }
    }
    return grids;
}

// --- a world's stored rows -------------------------------------------------------------------------------------------------
using KRow = std::array<I64, 12>;   // chronicle: id, kind, subject_type, subject, from_year, to_year, events, state, site, settlement, from_site, event
using HRow = std::array<I64, 15>;   // quest_hook: id, template, giver_type, giver_id, target_type, target_id, site, settlement, region, x, y, year, event, fallback, floor
using PRow = std::array<I64, 3>;    // quest_hook_param: hook, seq, value
struct TRow {                       // quest_template
    I64 id;
    std::string key, title, form;
    I64 cls, target_type, cap;
};
struct Cell {
    I64 region, x, y, settlement;
};
struct Civ {
    I64 capital, founded, home_region;
    bool live;
};
struct WorldRows {
    std::map<std::string, std::string> meta;
    std::vector<std::string> stages;
    I64 end_year = 0;
    std::map<I64, std::pair<I64, I64>> events;    // id -> year, kind
    std::map<std::string, I64> kind_of;           // event kind key -> id
    std::map<I64, Civ> civs;
    std::map<I64, Cell> settlements;
    std::map<I64, bool> standing;
    std::map<I64, std::pair<I64, I64>> regions;   // seed cell
    std::map<I64, Cell> sites;                    // both site tables
    std::map<I64, bool> site_open;                // history `site`: ended_year NULL; derived: true
    std::map<I64, bool> figure_alive;
    std::map<I64, std::pair<I64, bool>> factions; // kind, not ended
    std::map<I64, bool> monster_living;
    std::set<I64> races, gods, books, roads, prizes, copies, artifacts;
    std::set<I64> dungeons;
    std::vector<std::pair<I64, I64>> prize_rows;  // site, kind
    std::vector<I64> copy_sites;                  // spellbook.site of every row
    std::optional<std::vector<TRow>> templates;
    std::vector<std::tuple<I64, I64, std::string, I64>> template_params;
    std::optional<std::vector<KRow>> chronicles;
    std::optional<std::vector<HRow>> hooks;
    std::vector<PRow> params;
    std::map<I64, std::array<I64, 4>> creature_places;   // P6-08a [r2]: id -> kind, region, x, y
    std::map<I64, I64> creature_temper;                  // P6-08a [r2]: kind -> temper
    [[nodiscard]] bool has_stage(const std::string& s) const { return std::find(stages.begin(), stages.end(), s) != stages.end(); }
    [[nodiscard]] I64 kind(const std::string& key) const { return kind_of.count(key) != 0U ? kind_of.at(key) : -1; }
};
inline WorldRows read_world(const std::string& path) {
    namespace dt = p603_f::detail;
    using dt::I;
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE_MESSAGE(opened.ok(), "cannot open " << path);
    const worldgen::db::WorldReader& r = opened.value();
    WorldRows w;
    w.stages = r.stages();
    for (const auto& m : r.meta_entries()) w.meta[m.key] = m.value;
    if (w.meta.count("history_end_year") != 0U) w.end_year = std::stoll(w.meta.at("history_end_year"));
    for (const auto& c : dt::rows(r, "event_kind")) w.kind_of[c[1].bytes] = I(c, 0);
    for (const auto& c : dt::rows(r, "event")) w.events[I(c, 0)] = {I(c, 1), I(c, 3)};
    for (const auto& c : dt::rows(r, "region")) w.regions[I(c, 0)] = {I(c, 7), I(c, 8)};
    for (const auto& c : dt::rows(r, "race")) w.races.insert(I(c, 0));
    for (const auto& c : dt::rows(r, "god")) w.gods.insert(I(c, 0));
    for (const auto& c : dt::rows(r, "civilization")) w.civs[I(c, 0)] = {I(c, 5), I(c, 6), I(c, 4), !dt::On(c, 8).has_value()};
    for (const auto& c : dt::rows(r, "settlement")) {
        w.settlements[I(c, 0)] = {I(c, 4), I(c, 2), I(c, 3), I(c, 0)};
        w.standing[I(c, 0)] = !dt::On(c, 12).has_value();
    }
    for (const auto& c : dt::rows(r, "site")) {
        w.sites[I(c, 0)] = {I(c, 3), I(c, 4), I(c, 5), I(c, 6)};
        w.site_open[I(c, 0)] = !dt::On(c, 11).has_value();
    }
    for (const auto& c : dt::rows(r, "figure")) w.figure_alive[I(c, 0)] = !dt::On(c, 10).has_value();
    for (const auto& c : dt::rows(r, "faction")) w.factions[I(c, 0)] = {I(c, 2), !dt::On(c, 9).has_value()};
    for (const auto& c : dt::rows(r, "monster")) w.monster_living[I(c, 0)] = !dt::On(c, 6).has_value();
    for (const auto& c : dt::rows(r, "book")) w.books.insert(I(c, 0));
    for (const auto& c : dt::rows(r, "artifact")) w.artifacts.insert(I(c, 0));
    for (const auto& c : dt::rows(r, "road")) w.roads.insert(I(c, 0));
    for (const auto& c : dt::rows(r, "derived_site")) {
        w.sites[I(c, 0)] = {I(c, 2), I(c, 3), I(c, 4), I(c, 5)};
        w.site_open[I(c, 0)] = true;
    }
    for (const auto& c : dt::rows(r, "dungeon")) w.dungeons.insert(I(c, 0));
    for (const auto& c : dt::rows(r, "dungeon_prize")) {
        w.prizes.insert(I(c, 0));
        w.prize_rows.emplace_back(I(c, 1), I(c, 2));
    }
    for (const auto& c : dt::rows(r, "spellbook")) {
        w.copies.insert(I(c, 0));
        w.copy_sites.push_back(I(c, 4));
    }
    if (dt::has_table(r, "creature_place")) {   // P6-08a 12a.4 [r2]: H4 and H6 of T26 read the rows
        for (const auto& c : dt::rows(r, "creature_kind")) w.creature_temper[I(c, 0)] = I(c, 6);
        for (const auto& c : dt::rows(r, "creature_place")) w.creature_places[I(c, 0)] = {I(c, 1), I(c, 7), I(c, 8), I(c, 9)};
    }
    if (dt::has_table(r, "quest_template")) {
        std::vector<TRow> v;
        for (const auto& c : dt::rows(r, "quest_template")) v.push_back({I(c, 0), c[1].bytes, c[2].bytes, c[3].bytes, I(c, 4), I(c, 5), I(c, 6)});
        w.templates = std::move(v);
        for (const auto& c : dt::rows(r, "quest_template_param")) w.template_params.emplace_back(I(c, 0), I(c, 1), c[2].bytes, I(c, 3));
    }
    if (dt::has_table(r, "chronicle")) {
        std::vector<KRow> v;
        for (const auto& c : dt::rows(r, "chronicle")) {
            KRow k{};
            for (std::size_t j = 0; j < k.size(); ++j) k[j] = I(c, j);
            v.push_back(k);
        }
        w.chronicles = std::move(v);
    }
    if (dt::has_table(r, "quest_hook")) {
        std::vector<HRow> v;
        for (const auto& c : dt::rows(r, "quest_hook")) {
            HRow h{};
            for (std::size_t j = 0; j < h.size(); ++j) h[j] = I(c, j);
            v.push_back(h);
        }
        w.hooks = std::move(v);
        for (const auto& c : dt::rows(r, "quest_hook_param")) w.params.push_back({I(c, 0), I(c, 1), I(c, 2)});
    }
    return w;
}
inline std::map<I64, std::vector<I64>> params_by_hook(const WorldRows& w) {
    std::map<I64, std::vector<I64>> out;
    for (const PRow& p : w.params) out[p[0]].push_back(p[2]);
    return out;
}

// 2: the sites a stored hook points at: its site, its target when of type 9, every parameter of type 9, and the site
// of the chronicle it targets.
inline std::set<I64> points_at(const WorldRows& w, const HRow& h, const std::vector<I64>& params) {
    std::set<I64> out;
    if (h[6] != 0) out.insert(h[6]);
    if (h[4] == 9) out.insert(h[5]);
    const Template& t = tpl(h[1]);
    for (std::size_t k = 0; k < t.params.size() && k < params.size(); ++k) {
        if (t.params[k].type == 9 && params[k] != 0) out.insert(params[k]);
    }
    if (h[4] == TYPE_CHRONICLE && w.chronicles) {
        for (const KRow& c : *w.chronicles) {
            if (c[0] == h[5] && c[8] != 0) out.insert(c[8]);
        }
    }
    return out;
}
inline std::set<I64> pointed_sites(const WorldRows& w) {
    std::set<I64> s;
    if (!w.hooks) return s;
    const auto pb = params_by_hook(w);
    for (const HRow& h : *w.hooks) {
        const auto p = points_at(w, h, pb.count(h[0]) != 0U ? pb.at(h[0]) : std::vector<I64>{});
        s.insert(p.begin(), p.end());
    }
    return s;
}
inline std::set<I64> prize_dungeons(const WorldRows& w) {
    std::set<I64> s;
    for (const auto& [site, kind] : w.prize_rows) {
        if (w.dungeons.count(site) != 0U) s.insert(site);
    }
    return s;
}
// 16.3 Q3: the sites of the findables.
inline std::vector<I64> findables(const WorldRows& w) {
    std::vector<I64> out;
    for (const auto& [site, kind] : w.prize_rows) {
        if (kind == 1 || kind == 3) out.push_back(site);
    }
    for (I64 s : w.copy_sites) {
        if (w.dungeons.count(s) != 0U) out.push_back(s);
    }
    if (w.chronicles) {
        for (const KRow& c : *w.chronicles) {
            if (c[7] == LEFT && w.dungeons.count(c[8]) != 0U) out.push_back(c[8]);
        }
    }
    return out;
}

// --- both blocks of 13, from stored rows ---------------------------------------------------------------------------------------
inline std::string mv(const WorldRows& w, const std::string& k) { return w.meta.count(k) != 0U ? w.meta.at(k) : std::string("?"); }
inline std::vector<std::string> chronicle_block(const WorldRows& w) {
    const std::vector<KRow> rows = w.chronicles.value_or(std::vector<KRow>{});
    std::array<I64, 3> kind{};
    std::array<I64, 5> state{};
    I64 dun = 0;
    for (const KRow& k : rows) {
        if (k[1] >= 1 && k[1] <= 2) ++kind[static_cast<std::size_t>(k[1])];
        if (k[7] >= 1 && k[7] <= 4) ++state[static_cast<std::size_t>(k[7])];
        dun += w.dungeons.count(k[8]) != 0U ? 1 : 0;
    }
    return {"[chronicles]",
            "chronicles = " + d(static_cast<I64>(rows.size())),
            "by_kind = " + d(kind[1]) + "/" + d(kind[2]),
            "by_state = " + d(state[1]) + "/" + d(state[2]) + "/" + d(state[3]) + "/" + d(state[4]),
            "in_dungeons = " + d(dun),
            "survived = " + mv(w, "chronicles.survived")};
}
inline std::vector<std::string> hooks_block(const WorldRows& w) {
    const std::vector<HRow> rows = w.hooks.value_or(std::vector<HRow>{});
    std::array<I64, TEMPLATE_MAX + 1> by_t{};
    std::array<I64, 4> by_c{};
    std::map<I64, I64> givers;
    for (const HRow& h : rows) {
        if (h[1] >= 1 && h[1] <= TEMPLATE_MAX) {
            ++by_t[static_cast<std::size_t>(h[1])];
            ++by_c[static_cast<std::size_t>(tpl(h[1]).cls)];
        }
        ++givers[h[2]];
    }
    I64 present = 0;
    std::string bt;
    // P6-08a 12a.4 [r2]: by_template has a field per stored template row (26 from 0.57.0)
    const std::size_t nt = w.templates ? w.templates->size() : 25U;
    for (std::size_t k = 1; k <= nt && k <= static_cast<std::size_t>(TEMPLATE_MAX); ++k) {
        present += by_t[k] != 0 ? 1 : 0;
        bt += (k > 1 ? "/" : "") + d(by_t[k]);
    }
    const std::set<I64> ps = pointed_sites(w);
    const std::set<I64> pd = prize_dungeons(w);
    I64 dh = 0, pu = 0, fh = 0;
    for (I64 s : ps) dh += w.dungeons.count(s) != 0U ? 1 : 0;
    for (I64 s : pd) pu += ps.count(s) == 0U ? 1 : 0;
    const auto F = findables(w);
    for (I64 s : F) fh += ps.count(s) != 0U ? 1 : 0;
    I64 fph = 0, fpn = 0;   // P6-07b 10: the findable rows (kinds 1 and 3) at a dungeon pointed at, and all of them
    for (const auto& [site, kind] : w.prize_rows) {
        if (kind == 1 || kind == 3) {
            ++fpn;
            fph += ps.count(site) != 0U ? 1 : 0;
        }
    }
    return {"[quest_hooks]",
            "templates = " + d(static_cast<I64>(w.templates ? w.templates->size() : 0U)),
            "hooks = " + d(static_cast<I64>(rows.size())),
            "templates_present = " + d(present),
            "by_template = " + bt,
            "by_class = " + d(by_c[1]) + "/" + d(by_c[2]) + "/" + d(by_c[3]),
            "givers = " + d(givers[3]) + "/" + d(givers[4]) + "/" + d(givers[7]) + "/" + d(givers[6]),
            "fallback = " + mv(w, "hooks.fallback"),
            "capped = " + mv(w, "hooks.capped"),
            "floor_added = " + mv(w, "hooks.floor_added"),
            "floor_short = " + mv(w, "hooks.floor_short"),
            "variety_short = " + mv(w, "hooks.variety_short"),
            "dungeons_hooked = " + d(dh),
            "prize_dungeons = " + d(static_cast<I64>(pd.size())),
            "prize_dungeons_unhooked = " + d(pu),
            "findables = " + d(static_cast<I64>(F.size())),
            "findables_hooked = " + d(fh),
            "findable_prizes_hooked = " + d(fph) + "/" + d(fpn)};
}
// A block of a report text: the header line and the lines up to the next block or blank line (nothing if absent).
inline std::vector<std::string> report_block(const std::string& text, const std::string& name) {
    std::istringstream in(text);
    std::vector<std::string> out;
    bool on = false;
    for (std::string l; std::getline(in, l);) {
        if (l == "[" + name + "]") {
            on = true;
        } else if (on && (l.empty() || l[0] == '[')) {
            break;
        }
        if (on) out.push_back(l);
    }
    return out;
}
inline std::vector<std::string> block_names(const std::string& text) {
    std::istringstream in(text);
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) {
        if (l.size() > 2 && l.front() == '[' && l.back() == ']') out.push_back(l.substr(1, l.size() - 2));
    }
    return out;
}
inline std::string report_of(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    const auto rep = worldgen::inspect::build_report(opened.value());
    REQUIRE_MESSAGE(rep.ok(), "build_report of " << path);
    return rep.value();
}

// --- invariants of 15 on stored rows ------------------------------------------------------------------------------------------
inline bool giver_ok(const WorldRows& w, I64 type, I64 id) {
    if (type == 3) return w.civs.count(id) != 0U && w.civs.at(id).live;
    if (type == 4) return w.standing.count(id) != 0U && w.standing.at(id);
    if (type == 6) return w.figure_alive.count(id) != 0U && w.figure_alive.at(id);
    if (type == 7) return w.factions.count(id) != 0U && w.factions.at(id).second;
    return false;
}
inline bool resolves(const WorldRows& w, I64 type, I64 v) {
    switch (type) {
    case 1: return w.races.count(v) != 0U;
    case 2: return w.gods.count(v) != 0U;
    case 3: return w.civs.count(v) != 0U;
    case 4: return w.settlements.count(v) != 0U;
    case 5: return w.regions.count(v) != 0U;
    case 6: return w.figure_alive.count(v) != 0U;
    case 7: return w.factions.count(v) != 0U;
    case 8: return w.monster_living.count(v) != 0U;
    case 9: return w.sites.count(v) != 0U;
    case 10: return w.artifacts.count(v) != 0U;
    case TYPE_ROAD: return w.roads.count(v) != 0U;
    case TYPE_CHRONICLE:
        if (!w.chronicles) return false;
        return std::any_of(w.chronicles->begin(), w.chronicles->end(), [&](const KRow& k) { return k[0] == v; });
    case TYPE_CREATURE_PLACE: return w.creature_places.count(v) != 0U;   // P6-08a 12a.4 [r2]
    case PTYPE_EVENT: return w.events.count(v) != 0U;
    case PTYPE_PRIZE: return w.prizes.count(v) != 0U;
    case PTYPE_BOOK: return w.books.count(v) != 0U;
    case PTYPE_COPY: return w.copies.count(v) != 0U;
    default: return type == 0;
    }
}
// Invariants 2 (the parts a stored row shows: C3, C4, H4's cells and years, H5), 3, 4 (annals), 5, 6, 7 and 9.3's keys.
// caps: the stored quest_template caps.
inline std::vector<std::string> stored_problems(const WorldRows& w, const Tuning& t) {
    std::vector<std::string> bad;
    if (!w.chronicles || !w.hooks || !w.templates) return {"no hook tables"};
    const std::vector<KRow>& ch = *w.chronicles;
    const std::vector<HRow>& hk = *w.hooks;
    std::map<I64, I64> caps;
    for (const TRow& r : *w.templates) caps[r.id] = r.cap;
    // 9.3
    for (const std::string& k : meta_keys()) {
        if (w.meta.count(k) == 0U) bad.push_back("9.3: meta " + k + " missing");
    }
    for (const Field& f : fields()) {
        const std::string k = "hooks." + std::string(f.name);
        if (w.meta.count(k) != 0U && w.meta.at(k) != d(t.at(f.name))) bad.push_back("9.3: " + k + " is not the tuning's");
    }
    if (!bad.empty()) return bad;
    // 5, C3, C4: chronicles
    for (std::size_t k = 0; k < ch.size(); ++k) {
        const KRow& c = ch[k];
        if (c[0] != static_cast<I64>(k) + 1) bad.push_back("5: chronicle ids not contiguous at k" + d(c[0]));
        if (k > 0 && std::make_pair(ch[k - 1][1], ch[k - 1][3]) >= std::make_pair(c[1], c[3])) bad.push_back("5: k" + d(c[0]) + " out of order");
        if (!(c[1] == ANNALS && c[2] == 3) && !(c[1] == ROLL && c[2] == 7)) bad.push_back("C3: k" + d(c[0]) + " kind and subject type");
        if (c[7] < 1 || c[7] > 4) bad.push_back("C3: k" + d(c[0]) + " state");
        if (c[7] == PLUNDERED && (c[1] != ROLL || c[8] != 0 || c[10] == 0)) bad.push_back("C4: k" + d(c[0]) + " plundered");   // L-H7: rolls only
        if (c[7] == CARRIED && (c[1] != ROLL || c[8] != 0 || c[10] == 0)) bad.push_back("C4: k" + d(c[0]) + " carried");
        if ((c[7] == KEPT || c[7] == LEFT) && c[10] != 0) bad.push_back("9.2: k" + d(c[0]) + " from_site on a kept or left chronicle");
        if (c[8] != 0 && w.sites.count(c[8]) == 0U) bad.push_back("C3: k" + d(c[0]) + " site");
        if (c[9] != 0 && w.settlements.count(c[9]) == 0U) bad.push_back("C3: k" + d(c[0]) + " settlement");
        if (w.events.count(c[11]) == 0U) bad.push_back("C3: k" + d(c[0]) + " event");
        if (c[1] == ANNALS && c[7] != KEPT && c[7] != LEFT) bad.push_back("4: annals k" + d(c[0]) + " neither kept nor left");   // L-H7
    }
    // 4: one annals per realm meeting 4.1
    for (const auto& [id, c] : w.civs) {
        I64 n = 0;
        for (const KRow& k : ch) n += (k[1] == ANNALS && k[3] == id) ? 1 : 0;
        if (n > 1) bad.push_back("4: c" + d(id) + " has " + d(n) + " annals");
        if (t.at("annals") == 0 && n != 0) bad.push_back("4: annals with annals 0");
        if (c.capital == 0 && n != 0) bad.push_back("4: annals of c" + d(id) + " with no capital");
    }
    for (const KRow& k : ch) {
        if (k[1] == ANNALS && k[5] - k[4] < t.at("annals_min_years")) bad.push_back("4: k" + d(k[0]) + " shorter than annals_min_years");
        if (k[1] == ANNALS && w.civs.count(k[3]) != 0U && k[4] != w.civs.at(k[3]).founded) bad.push_back("4: k" + d(k[0]) + " from_year");
        if (k[1] == ROLL && (t.at("rolls") == 0 || k[6] < t.at("roll_min_battles"))) bad.push_back("4: roll k" + d(k[0]));
    }
    // a live realm with a capital founded at least annals_min_years before E has its annals (an ended realm's span
    // needs its ended_year, which C5 of the reader covers)
    for (const auto& [id, c] : w.civs) {
        if (t.at("annals") != 1 || c.capital == 0 || !c.live || w.end_year - c.founded < t.at("annals_min_years")) continue;
        I64 n = 0;
        for (const KRow& k : ch) n += (k[1] == ANNALS && k[3] == id) ? 1 : 0;
        if (n != 1) bad.push_back("4: live realm c" + d(id) + " has " + d(n) + " annals");
    }
    // 5, H3: hooks
    const auto pb = params_by_hook(w);
    std::map<I64, I64> regular;
    for (std::size_t k = 0; k < hk.size(); ++k) {
        const HRow& h = hk[k];
        if (h[0] != static_cast<I64>(k) + 1) bad.push_back("5: hook ids not contiguous at h" + d(h[0]));
        if (k > 0) {
            const HRow& p = hk[k - 1];
            if (std::make_tuple(p[1], p[4], p[5], p[2], p[3]) >= std::make_tuple(h[1], h[4], h[5], h[2], h[3])) bad.push_back("5: h" + d(h[0]) + " out of order");
        }
        if (h[1] < 1 || h[1] > TEMPLATE_MAX) {
            bad.push_back("H4: h" + d(h[0]) + " template");
            continue;
        }
        const Template& tp = tpl(h[1]);
        if (h[13] < 0 || h[13] > 1 || h[14] < 0 || h[14] > 1) bad.push_back("5: h" + d(h[0]) + " flags");
        if (h[14] == 0) ++regular[h[1]];
        const auto& ps = pb.count(h[0]) != 0U ? pb.at(h[0]) : std::vector<I64>{};
        if (ps.size() != tp.params.size()) bad.push_back("H3: h" + d(h[0]) + " has " + d(static_cast<I64>(ps.size())) + " params");
        // H4: types and resolution
        if (h[2] != 3 && h[2] != 4 && h[2] != 6 && h[2] != 7) bad.push_back("H4: h" + d(h[0]) + " giver type");
        const bool tt_ok = tp.target_type != 0 ? h[4] == tp.target_type : (h[1] == 11 ? (h[4] == 3 || h[4] == 4) : (h[4] == 5 || h[4] == 4));
        if (!tt_ok || !resolves(w, h[4], h[5])) bad.push_back("H4: h" + d(h[0]) + " target");
        if (!resolves(w, h[2], h[3])) bad.push_back("H4: h" + d(h[0]) + " giver");
        if (w.events.count(h[12]) == 0U || w.events.at(h[12]).first != h[11]) bad.push_back("H4: h" + d(h[0]) + " year is not its event's");
        if (w.regions.count(h[8]) == 0U) bad.push_back("H4: h" + d(h[0]) + " region");
        for (std::size_t j = 0; j < tp.params.size() && j < ps.size(); ++j) {
            if (ps[j] != 0 && !resolves(w, tp.params[j].type, ps[j])) bad.push_back("H4: h" + d(h[0]) + " param " + tp.params[j].key);
        }
        // the place's cell (H4): its site's, else its settlement's, else its region's seed cell (T1 with no site lies
        // at the holding's cell, not read here)
        std::optional<std::array<I64, 3>> cell;
        if (h[6] != 0 && w.sites.count(h[6]) != 0U) {
            const Cell& c = w.sites.at(h[6]);
            cell = std::array<I64, 3>{c.region, c.x, c.y};
            if (c.settlement != h[7]) bad.push_back("H4: h" + d(h[0]) + " settlement is not its site's");
        } else if (h[6] == 0 && h[7] != 0 && w.settlements.count(h[7]) != 0U && h[1] != 1) {
            const Cell& c = w.settlements.at(h[7]);
            cell = std::array<I64, 3>{c.region, c.x, c.y};
        } else if (h[6] == 0 && h[1] == 26 && w.creature_places.count(h[5]) != 0U) {   // P6-08a 12a.4 [r2]: the place's cell
            const auto& p = w.creature_places.at(h[5]);
            cell = std::array<I64, 3>{p[1], p[2], p[3]};
        } else if (h[6] == 0 && h[7] == 0 && h[1] != 1 && w.regions.count(h[8]) != 0U) {
            cell = std::array<I64, 3>{h[8], w.regions.at(h[8]).first, w.regions.at(h[8]).second};
        }
        if (cell && *cell != std::array<I64, 3>{h[8], h[9], h[10]}) bad.push_back("H4: h" + d(h[0]) + " cell is not its place's");
        // H5
        if (!giver_ok(w, h[2], h[3])) bad.push_back("H5: h" + d(h[0]) + " giver gone at E");
        // H6 of T26 (P6-08a 12a.4 [r2]): the target is a place of a friendly kind; the giver is a standing town
        if (h[1] == 26) {
            const auto p = w.creature_places.find(h[5]);
            if (p == w.creature_places.end() || w.creature_temper.count(p->second[0]) == 0U || w.creature_temper.at(p->second[0]) != 3)
                bad.push_back("H6: T26 h" + d(h[0]) + " targets no friendly place");
            if (h[2] != 4 || h[13] != 0 || h[14] != 0) bad.push_back("12a.2: T26 h" + d(h[0]) + " giver type, fallback or floor");
        }
        if (h[2] == h[4] && h[3] == h[5]) bad.push_back("5.2: h" + d(h[0]) + " gives to itself");
    }
    // 5: caps
    for (const auto& [n, c] : regular) {
        if (c > caps[n]) bad.push_back("5: t" + d(n) + " has " + d(c) + " regular rows over its cap " + d(caps[n]));
    }
    // 5: unique on the five
    std::set<std::array<I64, 5>> uniq;
    for (const HRow& h : hk) {
        if (!uniq.insert({h[1], h[4], h[5], h[2], h[3]}).second) bad.push_back("5: h" + d(h[0]) + " repeated");
    }
    // 3: the floor (P6-08a 12a.1 [r2]: T26 is not counted in n or K)
    I64 n = 0;
    std::set<I64> present;
    for (const HRow& h : hk) {
        if (h[1] == 26) continue;
        ++n;
        present.insert(h[1]);
    }
    if (t.at("floor") == 1) {
        if (n < t.at("floor_hooks") && mv(w, "hooks.floor_short") == "0") bad.push_back("3: " + d(n) + " hooks and floor_short 0");
        if (static_cast<I64>(present.size()) < t.at("floor_templates") && mv(w, "hooks.variety_short") == "0") bad.push_back("3: few templates and variety_short 0");
    } else {
        for (const HRow& h : hk) {
            if (h[14] == 1) bad.push_back("3: h" + d(h[0]) + " a floor row with floor 0");
        }
    }
    I64 floors = 0, fbs = 0;
    for (const HRow& h : hk) {
        floors += h[14];
        fbs += h[13];
    }
    if (mv(w, "hooks.floor_added") != d(floors)) bad.push_back("9.3: hooks.floor_added is not the floor rows");
    if (mv(w, "hooks.fallback") != d(fbs)) bad.push_back("9.3: hooks.fallback is not the fallback rows");
    // 6, 7: prize dungeons
    const std::set<I64> ps = pointed_sites(w);
    const std::set<I64> pd = prize_dungeons(w);
    I64 hooked = 0;
    for (I64 s : pd) hooked += ps.count(s) != 0U ? 1 : 0;
    const I64 kappa = caps.count(25) != 0U ? caps.at(25) : 0;
    if (hooked < std::min(static_cast<I64>(pd.size()), kappa) && mv(w, "hooks.skipped") == "0") {
        bad.push_back("6: " + d(hooked) + " of " + d(static_cast<I64>(pd.size())) + " prize dungeons hooked (cap " + d(kappa) + ")");
    }
    std::set<I64> others, t25;
    for (const HRow& h : hk) {
        const auto p = points_at(w, h, pb.count(h[0]) != 0U ? pb.at(h[0]) : std::vector<I64>{});
        if (h[1] <= 24) {
            others.insert(p.begin(), p.end());
        } else if (h[1] == 25 && !t25.insert(h[5]).second) {   // P6-08a [r2]: T26 rows are neither
            bad.push_back("7: two T25 rows at s" + d(h[5]));
        }
    }
    for (I64 s : t25) {
        if (others.count(s) != 0U) bad.push_back("7: T25 at s" + d(s) + " that another row points at");
        if (pd.count(s) == 0U) bad.push_back("7: T25 at s" + d(s) + " that is no prize dungeon");
    }
    return bad;
}

// --- invariant 1: the identity lines (18.4) ------------------------------------------------------------------------------------
inline bool new_table_line(const std::string& l) {
    for (const char* t : {"table quest_template ", "table quest_template_param ", "table chronicle ", "table quest_hook ", "table quest_hook_param "}) {
        if (l.rfind(t, 0) == 0) return true;
    }
    return l.rfind("table matter", 0) == 0;   // P6-09b (0.62.0): the eight matter tables are newer than every identity
}
// P6-07b 11.1 and 14.4: the lines the floor of findables may move on the thin roads-sea world (the stage's own golden
// holds them): the dungeon and dungeon_prize tables and the [derived_sites] block hash. The identity golden is not re-recorded.
inline bool moved_by_p607b(const std::string& l) {
    return l.find(" table dungeon ") != std::string::npos || l.find(" table dungeon_prize ") != std::string::npos ||
           l.find(" block derived_sites ") != std::string::npos;
}
inline std::vector<std::string> identity_lines(const std::string& name, const std::string& path, const std::vector<std::string>& blocks) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto det = worldgen::inspect::detail_hashes(opened.value());
    REQUIRE(det.ok());
    std::istringstream in(worldgen::inspect::format_detail(worldgen::Sha256Digest{}, det.value()));
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) {
        if (l.rfind("file ", 0) == 0 || l.rfind("schema ", 0) == 0 || l.rfind("table meta ", 0) == 0 || l.rfind("table layer ", 0) == 0 || l.rfind("table rock_district ", 0) == 0 || l.rfind("table plan_kit ", 0) == 0 || l.rfind("table plan_part ", 0) == 0 || l.rfind("table land_mood ", 0) == 0 || l.rfind("table creature_kind ", 0) == 0 || l.rfind("table creature_rule ", 0) == 0 || (l.rfind("table creature_place ", 0) == 0 || (l.rfind("table sky_", 0) == 0 || l.rfind("table structure", 0) == 0)) || l.rfind("table site_plan ", 0) == 0 || l.rfind("layer rock_district ", 0) == 0 || new_table_line(l)) continue;
        if (moved_by_p607b(name + " " + l)) continue;
        out.push_back(name + " " + l);
    }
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
    const std::string rep = report_of(path);
    for (const std::string& blk : blocks) {
        std::string text;
        for (const std::string& l : report_block(rep, blk)) text += l + "\n";
        if (blk == "derived_sites") continue;   // P6-07b: moves with the floor of findables
        out.push_back(name + " block " + blk + " " + worldgen::sha256_hex(std::string_view(text)));
    }
    return out;
}
// The identity golden's block names of a case, in order.
inline std::vector<std::string> identity_blocks(const std::string& name) {
    std::vector<std::string> out;
    for (const std::string& l : with_prefix(identity_golden(), name + " block ")) out.push_back(tokens(l).at(2));
    return out;
}

// --- table hashes ----------------------------------------------------------------------------------------------------------------
// The integer-table hash of the goldens (the encoding of `hash --detail` for an integer table): SHA-256 of the column count
// (u64 LE), then per cell 0x01 and the value (i64 LE).
inline std::string int_table_hash(std::size_t ncols, const std::vector<std::vector<I64>>& rows) {
    std::string bytes;
    auto put = [&](std::uint64_t v) {
        for (int k = 0; k < 8; ++k) bytes.push_back(static_cast<char>((v >> (8 * k)) & 0xFFU));
    };
    put(static_cast<std::uint64_t>(ncols));
    for (const auto& r : rows) {
        REQUIRE(r.size() == ncols);
        for (I64 v : r) {
            bytes.push_back('\x01');
            put(static_cast<std::uint64_t>(v));
        }
    }
    return worldgen::sha256_hex(std::string_view(bytes));
}
// The `hash --detail` digest of a stored table (nullopt when absent).
inline std::optional<std::string> detail_hash(const std::string& path, const std::string& table) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto det = worldgen::inspect::detail_hashes(opened.value());
    REQUIRE(det.ok());
    for (const auto& h : det.value().tables) {
        if (h.name == table) return worldgen::to_hex(h.digest);
    }
    return std::nullopt;
}

// The reader corruptions of the golden (`reader <name> | <sql> | <message>`).
struct Corruption {
    std::string name, sql, message;
    [[nodiscard]] bool meta_check() const { return name.rfind("C1", 0) == 0 || name.rfind("H1", 0) == 0; }   // 12: meta_value_invalid
};
inline std::vector<Corruption> corruptions() {
    std::vector<Corruption> out;
    for (const std::string& l : with_prefix(golden(), "reader ")) {
        if (l.rfind("reader_base ", 0) == 0) continue;
        const auto a = l.find(" | ");
        const auto b = l.find(" | ", a + 3);
        REQUIRE(a != std::string::npos);
        REQUIRE(b != std::string::npos);
        out.push_back({l.substr(7, a - 7), l.substr(a + 3, b - a - 3), l.substr(b + 3)});
    }
    return out;
}

}  // namespace p607_f
