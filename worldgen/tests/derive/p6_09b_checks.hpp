#pragma once

// P6-09b the great matter (docs/specs/p6-09b-great-matter.md r3), as P6-09e amends it (docs/specs/p6-09e-matter-sides.md
// r2: generator 0.63.0, schema 38, report v23, fifteen kinds, forty-seven fields, twenty-five counts, twelve tables; the
// rules of the sides themselves are p6_09e_checks.hpp's): the test writer's own reading of the spec, with no call
// of the stage's API (that goes through p6_09b_api.hpp and p6_09b_api_impl.hpp). Here: the spec's constants (5, 13, 14,
// 16), the golden file's lines (worldgen/tests/golden/p6-09b-matter.txt, written by the Python reference
// worldgen/tests/reference/p6_09b_matter_reference.py), the hand grids (worldgen/tests/data/matter/grids.txt), a world
// file's stored matter rows read through the generic reader, the [great_matter] block of 17 and the dossier's skeleton
// recomputed from those rows, and an independent scan of invariants 2, 3 and 5 to 10 of section 19 as far as the stored
// rows decide them (the part that needs the candidates of 5 and 6 again is the reference's `check-world`; tests notes).

#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_07_checks.hpp"
#include "worldgen/core/sha256.hpp"

namespace p609b_f {

using I64 = std::int64_t;
using p607_f::d;
using p607_f::file_lines;
using p607_f::GridRec;
using p607_f::kv_of;
using p607_f::report_block;
using p607_f::source_path;
using p607_f::tokens;
using p607_f::with_prefix;

// --- the spec's constants ---------------------------------------------------------------------------------------------------
inline constexpr const char* VERSION = "0.63.0";         // P6-09e 0
inline constexpr const char* VERSION_BEFORE = "0.61.0";  // 20
inline constexpr I64 SCHEMA = 38;                        // P6-09e 15
inline constexpr const char* SCHEMA_REFUSAL = "world schema version 37, this build reads 38";
inline constexpr const char* REPORT_HEADER = "# worldgen report v23";   // P6-09e 18
inline constexpr I64 STREAMS = 185;                      // 0: no draw, no stream
inline constexpr const char* STAGE = "matter";
inline constexpr I64 STAGE_INDEX = 20;                   // 3: the twentieth and last stage
inline constexpr int KIND_COUNT = 15;                    // P6-09e 4: K14 and K15 are regular kinds
inline constexpr int ROLE_VOICE = 10;                    // P6-09e 7.1
inline constexpr I64 TITLE_MAX = 96;                     // 10.4
inline constexpr const char* FALLBACK_FORM = "The Matter of {heart}";
inline constexpr int TYPE_STRUCTURE = 24;                // 16
inline constexpr const char* NO_STAGE_MESSAGE = "the world has no great matter record";   // 17
inline constexpr const char* GM0_MESSAGE = "matter: rows in a world without the stage";    // 15

inline std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    std::size_t a = 0;
    while (true) {
        const std::size_t b = s.find(sep, a);
        out.push_back(s.substr(a, b == std::string::npos ? std::string::npos : b - a));
        if (b == std::string::npos) break;
        a = b + 1;
    }
    return out;
}
inline std::string join(const std::vector<std::string>& v, const std::string& sep) {
    std::string out;
    for (std::size_t k = 0; k < v.size(); ++k) out += (k != 0U ? sep : std::string()) + v[k];
    return out;
}
inline std::string tilde(std::string s) {   // `~` in a grid name is a space
    std::replace(s.begin(), s.end(), '~', ' ');
    return s;
}

// 5, 13.1: the compiled kinds with the shipped data.
struct Kind {
    int number;
    std::string key;
    int floor_only;
    I64 base;
    std::string label;
    std::vector<std::string> forms;
};
inline const std::vector<Kind>& kinds() {
    static const std::vector<Kind> k = {
        {1, "horror_awake", 0, 700, "A horror awake", {"{subject} Unbound", "The Dark under {heart}", "The Loss of {heart}"}},
        {2, "horror_sealed", 0, 720, "A horror sealed", {"The Sleeper of {heart}", "The Seal on {subject}", "The Shut Gate of {heart}"}},
        {3, "dark_relic", 0, 680, "A dark relic", {"The Shadow of {subject}", "The Curse on {realm}", "The Bane of {heart}"}},
        {4, "hoard_regalia", 0, 720, "Regalia in a hoard", {"{subject} in the Hoard of {heart}", "The Lost Crown of {realm}", "The Hoard of {heart}"}},
        {5, "scourge", 0, 500, "A scourge", {"{subject}, Scourge of {realm}", "The Terror of {heart}"}},
        {6, "last_refuge", 0, 680, "A last refuge", {"The Last Days of {heart}", "The Twilight of {realm}", "The Last Hearth of {heart}"}},
        {7, "fallen_realm", 0, 420, "A fallen realm", {"The Fall of {subject}", "The Unavenged of {heart}", "The Ashes of {heart}"}},
        {8, "long_war", 0, 940, "An open war", {"The Long War of {realm} and {realm2}", "The War for {heart}"}},
        {9, "dominion", 0, 720, "A dominion", {"The Yoke of {subject}", "The Bound Crowns of {heart}", "The Dominion of {heart}"}},
        {10, "hidden_faith", 0, 880, "A hidden faith", {"The Hidden Fire of {god}", "The Silence of {subject}", "The Whisper in {heart}"}},
        {11, "blighted_land", 0, 1120, "A blighted land", {"The Blight on {heart}", "The Withering of {heart}"}},
        {12, "great_delve", 1, 0, "A great delve", {"The Depths of {heart}"}},
        {13, "elder_seat", 1, 0, "An elder seat", {"The First Seat of {people}", "The Old Seat at {heart}"}},
        // P6-09e 4.1, 4.2, 13, 14.1
        {14, "realm_besieged", 0, 540, "A realm besieged", {"The Long Defeat of {subject}", "{subject} at Bay", "The Narrowing of {heart}"}},
        {15, "old_enmity", 0, 100, "An old enmity",
         {"The Old Hatred of {realm} and {realm2}", "The Feud of {realm} and {realm2}", "The Marches of {heart}"}},
    };
    return k;
}
inline const Kind& kind(int n) {
    REQUIRE(n >= 1);
    REQUIRE(n <= KIND_COUNT);
    return kinds()[static_cast<std::size_t>(n - 1)];
}
inline int kind_number(const std::string& key) {
    for (const Kind& k : kinds()) {
        if (k.key == key) return k.number;
    }
    return 0;
}
// MatterKindData of 16.
struct KindData {
    std::string label;
    I64 base = 0;
    I64 enabled = 1;
    std::vector<std::string> forms;
};
inline std::map<int, KindData> shipped_kind_data() {
    std::map<int, KindData> out;
    for (const Kind& k : kinds()) out[k.number] = KindData{k.label, k.base, 1, k.forms};
    return out;
}

// 13.2, P6-09e 14.2: the forty-seven tuning fields in file order (sixteen appended; keys_bound_max 4).
struct Field {
    std::string name;
    I64 lo, hi, shipped;
};
inline const std::vector<Field>& fields() {
    static const std::vector<Field> f = {
        {"enabled", 0, 1, 1},                {"allow_unredressed", 0, 1, 1},     {"worthy_score", 0, 10000, 300},
        {"lesser_max", 0, 8, 3},             {"lesser_min_score", 0, 10000, 300}, {"events_w", 0, 1000, 10},
        {"events_cap", 0, 5000, 200},        {"realms_w", 0, 1000, 40},          {"realms_cap", 0, 5000, 200},
        {"ruins_w", 0, 1000, 60},            {"ruins_cap", 0, 5000, 240},        {"span_cap", 0, 5000, 100},
        {"bonus_cap", 0, 5000, 300},         {"relic_min_corruptions", 1, 100, 2}, {"scourge_min_raids", 1, 1000, 3},
        {"refuge_max_towns", 1, 100, 2},     {"refuge_min_lost", 1, 1000, 5},    {"fallen_min_towns", 0, 1000, 4},
        {"fallen_min_years", 0, 12000, 800}, {"fallen_window_years", 0, 12000, 300}, {"war_min_years", 0, 12000, 15},
        {"dominion_min_vassals", 1, 100, 2}, {"faith_min_towns", 1, 100, 1},     {"blight_min_strength", 1, 3, 3},
        {"witness_max", 0, 16, 4},           {"seats_max", 0, 16, 3},            {"scars_max", 0, 16, 3},
        {"events_max", 1, 64, 12},           {"keys_bound_max", 0, 16, 4},       {"keys_floor", 0, 16, 2},
        {"great_reach_permille", 0, 1000, 250},
        {"deaths_div", 1, 100000, 20},       {"deaths_cap", 0, 5000, 200},       {"recent_window_years", 1, 12000, 600},
        {"recent_cap", 0, 5000, 150},        {"sides_margin", 0, 10000, 400},    {"besieged_window_years", 1, 12000, 150},
        {"besieged_min_lost", 1, 1000, 3},   {"besieged_permille", 1, 1000, 500}, {"enmity_min_wars", 1, 100, 4},
        {"blight_after_years", 0, 12000, 50}, {"orders_max", 0, 16, 3},          {"keepers_max", 0, 16, 4},
        {"sides_max", 2, 8, 4},              {"endings_max", 2, 8, 4},           {"dark_reach_cells", 0, 4096, 96},
        {"rumours_per_side", 0, 3, 2}};
    return f;
}
using Tuning = std::map<std::string, I64>;
inline Tuning shipped_tuning() {
    Tuning t;
    for (const Field& f : fields()) t[f.name] = f.shipped;
    return t;
}
// 14.3: the fifteen counts of 09b, in key order (a grid's `counts` line), and the ten P6-09e 15.3 adds (`counts2`).
inline const std::vector<std::string>& count_names_09b() {
    static const std::vector<std::string> n = {"candidates", "floor",  "great_free", "great_keyless", "great_tied",
                                               "hooks",      "keys_short", "kind",   "lesser",        "margin",
                                               "score",      "skipped", "thin",      "title_fallback", "widened"};
    return n;
}
inline const std::vector<std::string>& count_names_09e() {
    static const std::vector<std::string> n = {"dark", "endings", "links", "rumour_towns", "rumours", "side_pass", "sideless", "sides",
                                               "two_sided", "voices"};
    return n;
}
// The twenty-five counts, in key order.
inline const std::vector<std::string>& count_names() {
    static const std::vector<std::string> n = [] {
        std::vector<std::string> v = count_names_09b();
        v.insert(v.end(), count_names_09e().begin(), count_names_09e().end());
        std::sort(v.begin(), v.end());
        return v;
    }();
    return n;
}
inline std::vector<std::string> meta_keys() {   // P6-09e 15.3: seventy-two keys in key (byte) order
    std::vector<std::string> out;
    for (const Field& f : fields()) out.push_back("matter." + f.name);
    for (const std::string& n : count_names()) out.push_back("matter." + n);
    std::sort(out.begin(), out.end());
    return out;
}
inline const std::vector<std::string>& tables() {   // 14.1, P6-09e 15.1, in creation order
    static const std::vector<std::string> t = {"matter_kind",  "matter",        "matter_place", "matter_actor",
                                               "matter_event", "matter_key",    "matter_dungeon", "matter_hook",
                                               "matter_side",  "matter_ending", "matter_link",  "matter_rumour"};
    return t;
}
inline std::size_t table_columns(const std::string& t) {
    static const std::map<std::string, std::size_t> n = {{"matter_kind", 7U},  {"matter", 12U},    {"matter_place", 12U},
                                                         {"matter_actor", 14U}, {"matter_event", 3U}, {"matter_key", 10U},
                                                         {"matter_dungeon", 3U}, {"matter_hook", 3U}, {"matter_side", 16U},
                                                         {"matter_ending", 11U}, {"matter_link", 5U}, {"matter_rumour", 8U}};
    return n.at(t);
}
// 16: the word functions.
inline const std::vector<std::string>& state_words() {
    static const std::vector<std::string> w = {"", "at large", "contained", "unredressed"};
    return w;
}
inline const std::vector<std::string>& actor_words() {
    static const std::vector<std::string> w = {"", "threat", "bearer", "heir", "warden", "witness", "patron", "fallen", "people", "party",
                                               "voice", "holder", "keeper", "host", "order"};   // P6-09e 7.1
    return w;
}
inline const std::vector<std::string>& place_words() {
    static const std::vector<std::string> w = {"", "heart", "approach", "stronghold", "key place", "record", "seat", "scar", "court"};   // P6-09e 12.1
    return w;
}
inline const std::vector<std::string>& tie_words() {
    static const std::vector<std::string> w = {"free", "heart", "holds a key", "near", "on its land", "kin"};
    return w;
}

// --- the golden file ----------------------------------------------------------------------------------------------------------
inline const std::vector<std::string>& golden() {
    static const std::vector<std::string> g = file_lines(source_path("worldgen/tests/golden/p6-09b-matter.txt"));
    return g;
}
inline std::string golden_value(const std::string& prefix) {
    const auto g = with_prefix(golden(), prefix);
    REQUIRE_MESSAGE(g.size() == 1U, "golden lines with prefix '" << prefix << "': " << g.size());
    return g[0].substr(prefix.size());
}
// The identity golden of 20 (validation records it from 0.61.0; until then it holds comments only).
inline const std::vector<std::string>& identity_golden() {
    static const std::vector<std::string> g = file_lines(source_path("worldgen/tests/golden/p6-09b-identity.txt"));
    return g;
}
// A line `a | b | c` cut at " | " (a field may be empty).
inline std::vector<std::string> bar_fields(const std::string& l) {
    std::vector<std::string> out;
    std::size_t a = 0;
    while (true) {
        const std::size_t b = l.find(" | ", a);
        out.push_back(l.substr(a, b == std::string::npos ? std::string::npos : b - a));
        if (b == std::string::npos) break;
        a = b + 3;
    }
    for (std::string& f : out) {   // an empty last field may leave a space or (in a file stripped of trailing blanks) " |"
        while (!f.empty() && f.back() == ' ') f.pop_back();
        while (!f.empty() && f.front() == ' ') f.erase(f.begin());
        if (f == "|") f.clear();
    }
    return out;
}
// `data <case> | <kind key> | <the kind's file, LF as \n> | <message>` (13.1).
struct DataCase {
    std::string name, key, toml, message;
};
inline std::vector<DataCase> data_cases() {
    std::vector<DataCase> out;
    for (const std::string& l : with_prefix(golden(), "data ")) {
        const auto f = bar_fields(l.substr(5));
        REQUIRE_MESSAGE(f.size() == 4U, l);
        std::string toml;
        for (std::size_t k = 0; k < f[2].size(); ++k) {
            if (f[2][k] == '\\' && k + 1 < f[2].size() && f[2][k + 1] == 'n') {
                toml.push_back('\n');
                ++k;
            } else {
                toml.push_back(f[2][k]);
            }
        }
        out.push_back({f[0], f[1], toml, f[3]});
    }
    return out;
}
// `reader <name> | <sql> | <message>` (15): the SQL that corrupts a copy of the reader base (`reader_base`, a shipped
// world) and the first error MatterIndex::load must give, resolved by the reference on that world.
struct ReaderCase {
    std::string name, sql, message;
    [[nodiscard]] bool meta_check() const { return name.rfind("GM1", 0) == 0; }   // 15: meta_value_invalid
};
inline std::vector<ReaderCase> reader_cases() {
    std::vector<ReaderCase> out;
    for (const std::string& l : with_prefix(golden(), "reader ")) {
        const auto f = bar_fields(l.substr(7));
        REQUIRE_MESSAGE(f.size() == 3U, l);
        out.push_back({f[0], f[1], f[2]});
    }
    return out;
}
// `witness <seed> kind <key> floor <f> thin <t> score <S> title <title>` (23, the slow entry): default worlds at 1024.
struct Witness {
    std::uint64_t seed;
    std::string kind;
    I64 floor, thin, score;
    std::string title;
};
inline std::vector<Witness> witnesses() {
    std::vector<Witness> out;
    for (const std::string& l : with_prefix(golden(), "witness ")) {
        const auto t = tokens(l);
        REQUIRE_MESSAGE(t.size() > 11U, l);
        const std::string mark = " title ";
        out.push_back({static_cast<std::uint64_t>(std::stoull(t[1])), t[3], std::stoll(t[5]), std::stoll(t[7]), std::stoll(t[9]),
                       l.substr(l.find(mark) + mark.size())});
    }
    return out;
}
// `witness_lesser <seed> kind <key> rank <matter id> score <S> events <n> title <title>` (lead ruling L-B14): a kind that
// is the great matter of no calibrated world, as a lesser matter of a witness world.
struct LesserWitness {
    std::uint64_t seed;
    std::string kind;
    I64 rank, score, events;
    std::string title;
};
inline std::vector<LesserWitness> lesser_witnesses() {
    std::vector<LesserWitness> out;
    for (const std::string& l : with_prefix(golden(), "witness_lesser ")) {
        const auto t = tokens(l);
        REQUIRE_MESSAGE(t.size() > 11U, l);
        const std::string mark = " title ";
        out.push_back({static_cast<std::uint64_t>(std::stoull(t[1])), t[3], std::stoll(t[5]), std::stoll(t[7]), std::stoll(t[9]),
                       l.substr(l.find(mark) + mark.size())});
    }
    return out;
}
// The world cases of the golden (`world <name> ...`): shipped-<seed>-<size>.
struct WorldCase {
    std::string name;
    std::uint64_t seed;
    I64 size;
};
inline std::vector<WorldCase> world_cases() {
    std::vector<WorldCase> out;
    for (const std::string& l : with_prefix(golden(), "world ")) {
        const auto t = tokens(l);
        if (t.size() < 3U || t[2] != "block") continue;
        const auto p = split(t[1], '-');
        REQUIRE_MESSAGE(p.size() == 3U, l);
        out.push_back({t[1], static_cast<std::uint64_t>(std::stoull(p[1])), static_cast<I64>(std::stoll(p[2]))});
    }
    return out;
}
inline std::string world_value(const std::string& name, const std::string& what) {
    return golden_value("world " + name + " " + what + " ");
}

// --- the hand grids --------------------------------------------------------------------------------------------------------------
inline std::string fixture_root() { return source_path("worldgen/tests/data/matter"); }
inline std::string grids_path() { return fixture_root() + "/grids.txt"; }
struct Grid {
    std::string name;
    Tuning tuning;
    std::map<int, KindData> data;
    I64 end = 1000;
    I64 size = 1000;
    std::vector<GridRec> recs;
    std::vector<std::string> expects;
};
inline std::vector<Grid> parse_grids(const std::string& path = grids_path()) {   // as the reference's parse_grids
    std::vector<Grid> grids;
    for (const std::string& raw : file_lines(path)) {
        const auto t = tokens(raw.substr(0, raw.find('#')));
        if (t.empty()) continue;
        if (t[0] == "grid") {
            Grid g;
            g.name = t.at(1);
            g.tuning = shipped_tuning();
            g.data = shipped_kind_data();
            if (t.size() > 2U && t[2].rfind("from=", 0) == 0) {
                const std::string base = t[2].substr(5);
                const auto it = std::find_if(grids.begin(), grids.end(), [&](const Grid& x) { return x.name == base; });
                REQUIRE_MESSAGE(it != grids.end(), "grid base " << base);
                g.tuning = it->tuning;
                g.data = it->data;
                g.end = it->end;
                g.size = it->size;
                g.recs = it->recs;
            }
            grids.push_back(std::move(g));
            continue;
        }
        REQUIRE_MESSAGE(!grids.empty(), "a record before the first grid");
        Grid& cur = grids.back();
        if (t[0] == "expect") {
            std::string s;
            for (std::size_t k = 1; k < t.size(); ++k) s += (k > 1U ? " " : "") + t[k];
            cur.expects.push_back(s);
        } else if (t[0] == "end") {
            cur.end = std::stoll(t.at(1));
        } else if (t[0] == "size") {
            cur.size = std::stoll(t.at(1));
        } else if (t[0] == "tuning") {
            for (const auto& item : kv_of(t, 1)) {
                REQUIRE_MESSAGE(cur.tuning.count(item.first) != 0U, "grid " << cur.name << ": no tuning field " << item.first);
                cur.tuning[item.first] = std::stoll(item.second);
            }
        } else if (t[0] == "kind") {
            int n = 0;
            for (const auto& [k, v] : kv_of(t, 1)) {
                if (k == "key") n = kind_number(v);
            }
            REQUIRE_MESSAGE(n != 0, "grid " << cur.name << ": a kind line without a known key");
            KindData& rec = cur.data[n];
            for (const auto& [k, v] : kv_of(t, 1)) {
                if (k == "base") rec.base = std::stoll(v);
                if (k == "enabled") rec.enabled = std::stoll(v);
                if (k == "forms") {
                    rec.forms.clear();
                    for (const std::string& f : split(v, '|')) rec.forms.push_back(tilde(f));
                }
            }
        } else if (t[0] == "drop" || t[0] == "set") {
            const auto kv = kv_of(t, 1);
            std::string head, id;
            for (const auto& [k, v] : kv) {
                if (k == "head") head = v;
                if (k == "id") id = v;
            }
            if (t[0] == "drop") {
                std::erase_if(cur.recs, [&](const GridRec& r) { return r.head == head && r.ident() == id; });
            } else {
                bool hit = false;
                for (GridRec& r : cur.recs) {
                    if (r.head != head || r.ident() != id) continue;
                    hit = true;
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
                REQUIRE_MESSAGE(hit, "grid " << cur.name << ": set finds no " << head << " " << id);
            }
        } else {
            cur.recs.push_back({t[0], kv_of(t, 1)});
        }
    }
    return grids;
}
inline const std::vector<Grid>& grids() {
    static const std::vector<Grid> g = parse_grids();
    return g;
}
inline const Grid& grid(const std::string& name) {
    const auto it = std::find_if(grids().begin(), grids().end(), [&](const Grid& x) { return x.name == name; });
    REQUIRE_MESSAGE(it != grids().end(), "no grid " << name);
    return *it;
}
// The golden's result lines of a grid (`grid <name> <line>`; not its `lines <n>` count), in order.
inline std::vector<std::string> grid_results(const std::string& name) {
    std::vector<std::string> out;
    const std::string p = "grid " + name + " ";
    for (const std::string& l : with_prefix(golden(), p)) {
        if (l.rfind(p + "lines ", 0) == 0) continue;
        out.push_back(l.substr(p.size()));
    }
    return out;
}
inline std::vector<std::string> lines_with(const std::vector<std::string>& lines, const std::string& prefix, bool strip = false) {
    std::vector<std::string> out;
    for (const std::string& l : lines) {
        if (l.rfind(prefix, 0) == 0) out.push_back(strip ? l.substr(prefix.size()) : l);
    }
    return out;
}
// The problems of a list of result lines against a grid's hand-worked `expect` lines (the reference's check_grids):
// `no <prefix>`: no line starts with the prefix; `order k<kind>:<type>:<id> ...`: the `cand` lines in order; any other:
// the line is present.
inline std::vector<std::string> expect_problems(const Grid& g, const std::vector<std::string>& lines) {
    std::vector<std::string> out;
    for (const std::string& e : g.expects) {
        if (e.rfind("order ", 0) == 0 || e == "order") {
            std::string have = "order";
            for (const std::string& l : lines_with(lines, "cand ")) {
                const auto t = tokens(l);
                have += " " + t.at(1) + ":" + t.at(2);
            }
            if (have != e) out.push_back(g.name + ": order: have " + have);
        } else if (e.rfind("no ", 0) == 0) {
            if (!lines_with(lines, e.substr(3)).empty()) out.push_back(g.name + ": unexpected: " + e.substr(3));
        } else if (std::find(lines.begin(), lines.end(), e) == lines.end()) {
            out.push_back(g.name + ": missing: " + e);
        }
    }
    return out;
}

// --- a world's stored rows -------------------------------------------------------------------------------------------------------
using Cells = std::vector<worldgen::db::ColumnValue>;
inline std::string cell_text(const worldgen::db::ColumnValue& c) {
    if (c.type == worldgen::db::ValueType::integer) return d(c.integer);
    if (c.type == worldgen::db::ValueType::null) return "None";
    return c.bytes;
}
using Row = std::vector<std::string>;   // a stored row as text cells (integers in decimal)
inline I64 num(const Row& r, std::size_t k) { return std::stoll(r.at(k)); }
struct Cell3 {
    I64 region = 0, x = 0, y = 0;
    friend bool operator==(const Cell3&, const Cell3&) = default;
};
struct World {
    bool ran = false;      // the stage `matter` is among meta.stages
    bool has_tables = false;
    I64 n = 0;
    std::vector<std::string> stages;
    std::map<std::string, std::string> meta;            // the `matter.*` keys present, and schema_version, generator_version
    std::map<std::string, std::vector<Row>> t;          // the eight tables in stored (key) order
    // what the scan of 19 resolves against
    std::map<int, std::set<I64>> ids;                   // entity type (1 to 10, 12, 20, 21, 23, 24) -> ids
    std::map<I64, Cell3> site_cell, town_cell, region_cell;   // sites of `site` and `derived_site`; the region's seed cell
    std::map<I64, I64> event_year;
    std::map<I64, I64> structure_of_site;               // structure_site
    std::vector<I64> great;                             // structures with great = 1, ascending
    I64 civilizations = 0;
    std::map<I64, I64> monster_status;                  // P6-09e 18.1 W5: 1 awake, 2 asleep, 3 slain, 4 died

    [[nodiscard]] const std::vector<Row>& rows(const std::string& table) const {
        static const std::vector<Row> none;
        const auto it = t.find(table);
        return it != t.end() ? it->second : none;
    }
    [[nodiscard]] std::vector<Row> of(const std::string& table, I64 matter) const {
        std::vector<Row> out;
        for (const Row& r : rows(table)) {
            if (num(r, 0) == matter) out.push_back(r);
        }
        return out;
    }
    [[nodiscard]] I64 meta_int(const std::string& k) const {
        const auto it = meta.find(k);
        REQUIRE_MESSAGE(it != meta.end(), "meta key " << k);
        return std::stoll(it->second);
    }
    [[nodiscard]] Tuning tuning() const {   // 13.2: the reader takes the tuning from meta
        Tuning out;
        for (const Field& f : fields()) out[f.name] = meta_int("matter." + f.name);
        return out;
    }
};
inline World read_world(const std::string& path) {
    using p603_f::detail::I;
    using p603_f::detail::rows;
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE_MESSAGE(opened.ok(), "cannot open " << path);
    const worldgen::db::WorldReader& r = opened.value();
    World w;
    w.n = static_cast<I64>(r.map_size());
    w.stages = r.stages();
    w.ran = std::find(w.stages.begin(), w.stages.end(), std::string(STAGE)) != w.stages.end();
    for (const std::string& k : meta_keys()) {
        if (const auto v = r.meta(k)) w.meta[k] = *v;
    }
    for (const char* k : {"schema_version", "generator_version", "stream_count", "structures.great", "history_end_year"}) {
        if (const auto v = r.meta(k)) w.meta[k] = *v;
    }
    w.has_tables = p603_f::detail::has_table(r, "matter");
    if (w.has_tables) {
        for (const std::string& name : tables()) {
            std::vector<Row>& out = w.t[name];
            for (const Cells& c : rows(r, name.c_str())) {
                REQUIRE_MESSAGE(c.size() == table_columns(name), "columns of " << name);
                Row x;
                for (const auto& v : c) x.push_back(cell_text(v));
                out.push_back(std::move(x));
            }
        }
    }
    const auto ids_of = [&](int type, const char* table) {
        if (!p603_f::detail::has_table(r, table)) return;
        for (const Cells& c : rows(r, table)) w.ids[type].insert(I(c, 0));
    };
    ids_of(1, "race"), ids_of(2, "god"), ids_of(3, "civilization"), ids_of(6, "figure"), ids_of(7, "faction"), ids_of(8, "monster");
    ids_of(10, "artifact"), ids_of(12, "chronicle"), ids_of(21, "dungeon_prize"), ids_of(23, "spellbook"), ids_of(25, "quest_hook");
    w.civilizations = static_cast<I64>(w.ids[3].size());
    if (p603_f::detail::has_table(r, "monster")) {
        for (const Cells& c : rows(r, "monster")) w.monster_status[I(c, 0)] = I(c, 9);   // 9 status
    }
    for (const Cells& c : rows(r, "region")) {
        w.ids[5].insert(I(c, 0));
        w.region_cell[I(c, 0)] = Cell3{I(c, 0), I(c, 7), I(c, 8)};
    }
    for (const Cells& c : rows(r, "settlement")) {
        w.ids[4].insert(I(c, 0));
        w.town_cell[I(c, 0)] = Cell3{I(c, 4), I(c, 2), I(c, 3)};
    }
    for (const Cells& c : rows(r, "site")) {
        w.ids[9].insert(I(c, 0));
        w.site_cell[I(c, 0)] = Cell3{I(c, 3), I(c, 4), I(c, 5)};
    }
    if (p603_f::detail::has_table(r, "derived_site")) {
        for (const Cells& c : rows(r, "derived_site")) {
            w.ids[9].insert(I(c, 0));
            w.site_cell[I(c, 0)] = Cell3{I(c, 2), I(c, 3), I(c, 4)};
        }
    }
    for (const Cells& c : rows(r, "event")) {
        w.ids[20].insert(I(c, 0));
        w.event_year[I(c, 0)] = I(c, 1);
    }
    if (p603_f::detail::has_table(r, "structure")) {
        for (const Cells& c : rows(r, "structure")) {
            w.ids[TYPE_STRUCTURE].insert(I(c, 0));
            if (I(c, 29) == 1) w.great.push_back(I(c, 0));
        }
        for (const Cells& c : rows(r, "structure_site")) w.structure_of_site[I(c, 0)] = I(c, 1);
    }
    return w;
}

// --- hashes of the golden's world lines ----------------------------------------------------------------------------------------------
// A table's hash: SHA-256 of one line per row, the columns as text joined by '|', each line ended by LF.
inline std::string table_hash(const std::vector<Row>& rows) {
    std::string text;
    for (const Row& r : rows) text += join(r, "|") + "\n";
    return worldgen::sha256_hex(std::string_view(text));
}
inline std::string lines_hash(const std::vector<std::string>& lines) {
    std::string text;
    for (const std::string& l : lines) text += l + "\n";
    return worldgen::sha256_hex(std::string_view(text));
}

// --- 17: the [great_matter] block and the dossier's skeleton, from the stored rows -------------------------------------------------
inline std::string slashed(const std::vector<I64>& v) {
    std::string out;
    for (std::size_t k = 0; k < v.size(); ++k) out += (k != 0U ? "/" : "") + d(v[k]);
    return out;
}
inline std::vector<std::string> block_lines(const World& w) {
    const auto g = [&](const std::string& k) { return w.meta.at("matter." + k); };
    const std::vector<Row>& ms = w.rows("matter");
    const Row* m1 = ms.empty() ? nullptr : &ms[0];
    const auto places = w.of("matter_place", 1), actors = w.of("matter_actor", 1), events = w.of("matter_event", 1),
               keys = w.of("matter_key", 1), hooks = w.of("matter_hook", 1), sides = w.of("matter_side", 1),
               endings = w.of("matter_ending", 1), rumours = w.of("matter_rumour", 1);
    const auto by = [](const std::vector<Row>& rows, std::size_t col, I64 lo, I64 hi) {
        std::vector<I64> out;
        for (I64 k = lo; k <= hi; ++k) {
            out.push_back(static_cast<I64>(std::count_if(rows.begin(), rows.end(), [&](const Row& r) { return num(r, col) == k; })));
        }
        return out;
    };
    std::set<I64> regions, realms, holders;
    for (const Row& r : places) regions.insert(num(r, 6));
    for (const Row& r : actors) {
        if (num(r, 3) == 3) realms.insert(num(r, 4));
    }
    for (const Row& r : keys) {
        if (num(r, 6) != 0) holders.insert(num(r, 6));
    }
    std::string ties, lesser_kinds;
    for (const Row& r : w.rows("matter_dungeon")) ties += (ties.empty() ? "" : ",") + r[0] + ":" + r[1] + ":" + r[2];
    for (std::size_t k = 1; k < ms.size(); ++k) lesser_kinds += (k > 1U ? "," : "") + kind(static_cast<int>(num(ms[k], 1))).key;
    const auto n_open = [&](I64 type) {
        return static_cast<I64>(std::count_if(sides.begin(), sides.end(), [&](const Row& r) { return num(r, 9) == type; }));
    };
    const I64 uncommitted = static_cast<I64>(
        std::count_if(actors.begin(), actors.end(), [](const Row& r) { return num(r, 6) == 0 && (num(r, 3) == 3 || num(r, 3) == 7); }));
    I64 lesser_full = 0;
    for (std::size_t k = 1; k < ms.size(); ++k) lesser_full += w.of("matter_event", num(ms[k], 0)).size() >= 3U ? 1 : 0;
    // [integration] an empty value is printed `<key> =` with no trailing space (P0-04 7; replaces T-18's second half)
    std::vector<std::string> block = {"[great_matter]",
            "kind = " + (m1 != nullptr ? kind(static_cast<int>(num(*m1, 1))).key : std::string("none")),
            "title = " + (m1 != nullptr ? (*m1)[7] : std::string()),
            "state = " + (m1 != nullptr ? state_words().at(static_cast<std::size_t>(num(*m1, 2))) : std::string()),
            "floor = " + g("floor"),
            "score = " + (m1 != nullptr ? (*m1)[4] : std::string("0")),
            "margin = " + g("margin"),
            "candidates = " + g("candidates"),
            "subject = " + (m1 != nullptr ? (*m1)[5] + "/" + (*m1)[6] : std::string("0/0")),
            "places = " + d(static_cast<I64>(places.size())) + "/" + d(static_cast<I64>(regions.size())),
            "places_by_role = " + slashed(by(places, 2, 1, 8)),
            "actors = " + d(static_cast<I64>(actors.size())),
            "actors_by_role = " + slashed(by(actors, 2, 1, 14)),
            "realms = " + d(static_cast<I64>(realms.size())),
            "events = " + d(static_cast<I64>(events.size())),
            "keys = " + d(static_cast<I64>(keys.size())),
            "keys_by_class = " + slashed(by(keys, 4, 1, 3)),
            "key_holders = " + d(static_cast<I64>(holders.size())),
            "keys_short = " + g("keys_short"),
            "great = " + g("great_tied") + "/" + g("great_free"),
            "great_ties = " + ties,
            "hooks = " + g("hooks"),
            "hooks_by_tie = " + slashed(by(hooks, 2, 1, 3)),
            "lesser = " + d(static_cast<I64>(ms.empty() ? 0U : ms.size() - 1U)),
            "lesser_kinds = " + lesser_kinds,
            "thin = " + g("thin"),
            "widened = " + g("widened"),
            // P6-09e 18: world report v23
            "sides = " + g("sides"),
            "sides_by_rule = " + slashed(by(sides, 2, 1, 11)),
            "two_sided = " + g("two_sided"),
            "side_pass = " + g("side_pass"),
            "dark = " + g("dark"),
            "endings = " + g("endings"),
            "endings_by_outcome = " + slashed(by(endings, 2, 1, 12)),
            "voices = " + g("voices"),
            "openers = " + slashed({n_open(3), n_open(7), n_open(6), n_open(0)}),
            "services = " + slashed(by(sides, 11, 0, 7)),
            "stances = " + slashed(by(actors, 7, 0, 10)),
            "uncommitted = " + d(uncommitted),
            "keys_by_reason = " + slashed(by(keys, 7, 1, 8)),
            "links = " + g("links"),
            "lesser_full = " + d(lesser_full),
            "rumours = " + g("rumours"),
            "rumour_towns = " + g("rumour_towns"),
            "rumours_by_source = " + slashed(by(rumours, 3, 1, 3))};
    for (std::string& l : block) {
        while (!l.empty() && l.back() == ' ') l.pop_back();
    }
    return block;
}
// `report --matter` without the texts this header cannot render (reading T-21): per matter the heading, the line of label,
// state and score, and each block's header with its number of rows.
inline std::vector<std::string> dossier_skeleton(const World& w) {
    std::map<I64, std::string> label;
    for (const Row& r : w.rows("matter_kind")) label[num(r, 0)] = r[2];
    std::vector<std::string> out;
    for (const Row& m : w.rows("matter")) {
        const I64 mid = num(m, 0);
        out.push_back(mid == 1 ? "great matter: " + m[7] : "lesser matter " + m[0] + ": " + m[7]);
        // P6-09e 18.1 W5 (L-E43, D-2): in a matter of kind 1 or 5 whose subject monster (type 8) is asleep at E, state 1
        // is printed `asleep`; the stored state is unchanged
        std::string state = state_words().at(static_cast<std::size_t>(num(m, 2)));
        const auto asleep = w.monster_status.find(num(m, 6));
        if ((num(m, 1) == 1 || num(m, 1) == 5) && num(m, 2) == 1 && num(m, 5) == 8 && asleep != w.monster_status.end() &&
            asleep->second == 2) {
            state = "asleep";
        }
        out.push_back(label[num(m, 1)] + "; " + state + "; score " + m[4] +
                      (num(m, 3) != 0 ? "; floor " + m[3] : std::string()));
        // P6-09e 18: `sides:` and `rumours:` after the label line, `endings:` after `events:`, `crosses:` after `hooks:`
        // for matter 1 (reading T-25: every block header is printed, also with no row)
        out.push_back("sides: " + d(static_cast<I64>(w.of("matter_side", mid).size())));
        out.push_back("rumours: " + d(static_cast<I64>(w.of("matter_rumour", mid).size())));
        out.push_back("actors: " + d(static_cast<I64>(w.of("matter_actor", mid).size())));
        out.push_back("places: " + d(static_cast<I64>(w.of("matter_place", mid).size())));
        out.push_back("events: " + d(static_cast<I64>(w.of("matter_event", mid).size())));
        out.push_back("endings: " + d(static_cast<I64>(w.of("matter_ending", mid).size())));
        if (mid == 1) {
            out.push_back("keys: " + d(static_cast<I64>(w.rows("matter_key").size())));
            out.push_back("great dungeons: " + d(static_cast<I64>(w.rows("matter_dungeon").size())));
        }
        out.push_back("hooks: " + d(static_cast<I64>(w.of("matter_hook", mid).size())));
        if (mid == 1) out.push_back("crosses: " + d(static_cast<I64>(w.of("matter_link", 1).size())));
    }
    return out;
}
// The same skeleton read from the dossier's text: a block header is one of the six words with ':' at column 0, its rows
// the indented lines after it; every other non-empty line at column 0 is kept.
inline std::vector<std::string> skeleton_of_text(const std::string& text) {
    static const std::set<std::string> heads = {"actors:", "places:", "events:", "keys:", "great dungeons:", "hooks:",
                                              "sides:", "rumours:", "endings:", "crosses:"};
    std::vector<std::string> out, lines = split(text, '\n');
    lines.emplace_back();
    std::string head;
    bool open = false;
    I64 n = 0;
    for (const std::string& line : lines) {
        const bool blank = line.find_first_not_of(" \t") == std::string::npos;
        if (!blank && (line[0] == ' ' || line[0] == '\t')) {
            ++n;
            continue;
        }
        if (open) {
            out.push_back(head + " " + d(n));
            open = false;
        }
        if (blank) continue;
        if (heads.count(line) != 0U) {
            head = line;
            open = true;
            n = 0;
        } else {
            out.push_back(line);
        }
    }
    return out;
}

// --- 19: the scan of the stored rows -------------------------------------------------------------------------------------------------
// The place key of 9.1 (two places are equal when their keys are).
inline std::tuple<I64, I64, I64, I64, I64> place_key(const Row& p) {
    const I64 form = num(p, 3);
    if (form == 1) return {1, num(p, 4), 0, 0, 0};
    if (form == 2) return {2, num(p, 5), 0, 0, 0};
    if (form == 3) return {3, num(p, 6), 0, 0, 0};
    return {4, num(p, 6), num(p, 7), num(p, 8), 0};
}
inline bool resolves(const World& w, I64 type, I64 id) {
    const auto it = w.ids.find(static_cast<int>(type));
    return it != w.ids.end() && it->second.count(id) != 0U;
}
// Invariants 2, 3, 5, 6, 7, 8 (rows and the heart tie), 9 and 10 (codes) of section 19, and the code ranges of 14.2, on a
// world that ran the stage. Each problem starts with its invariant's number.
inline std::vector<std::string> stored_problems(const World& w) {
    std::vector<std::string> out;
    const auto bad = [&](const std::string& s) { out.push_back(s); };
    const auto in = [](I64 v, std::initializer_list<I64> set) { return std::find(set.begin(), set.end(), v) != set.end(); };
    if (!w.ran) return {"the stage did not run"};
    for (const std::string& k : meta_keys()) {
        if (w.meta.count(k) == 0U) bad("14.3: meta key " + k + " is missing");
    }
    if (!out.empty()) return out;
    const Tuning t = w.tuning();
    for (const Field& f : fields()) {
        if (t.at(f.name) < f.lo || t.at(f.name) > f.hi) bad("13.2: matter." + f.name + " out of range");
    }
    // matter_kind: the catalogue (14.2)
    const std::vector<Row>& ks = w.rows("matter_kind");
    if (ks.size() != static_cast<std::size_t>(KIND_COUNT)) {
        bad("14.2: matter_kind has " + d(static_cast<I64>(ks.size())) + " rows");
    } else {
        for (const Kind& k : kinds()) {
            const Row& r = ks[static_cast<std::size_t>(k.number - 1)];
            if (num(r, 0) != k.number || r[1] != k.key || num(r, 5) != k.floor_only) bad("14.2: matter_kind k" + d(k.number));
        }
    }
    const std::vector<Row>& ms = w.rows("matter");
    if (t.at("enabled") == 0) {   // 13.2: the stage writes matter_kind only
        for (const std::string& name : tables()) {
            if (name != "matter_kind" && !w.rows(name).empty()) bad("13.2: rows in " + name + " with enabled 0");
        }
        return out;
    }
    if (w.civilizations > 0 && (ms.empty() || num(ms[0], 0) != 1)) bad("2: no great matter");
    for (std::size_t k = 0; k < ms.size(); ++k) {
        if (num(ms[k], 0) != static_cast<I64>(k + 1U)) bad("2: matter ids are not 1.." + d(static_cast<I64>(ms.size())));
    }
    if (ms.empty()) {
        for (const std::string& name : tables()) {
            if (name != "matter_kind" && name != "matter_dungeon" && !w.rows(name).empty()) bad("2: rows in " + name + " without a matter");
        }
        return out;
    }
    const Row& m1 = ms[0];
    const I64 floor = num(m1, 3);
    // the counts that restate rows (GM8 by scan)
    if (w.meta_int("matter.floor") != floor) bad("14.3: matter.floor");
    if (w.meta_int("matter.kind") != num(m1, 1)) bad("14.3: matter.kind");
    if (w.meta_int("matter.score") != num(m1, 4)) bad("14.3: matter.score");
    if (w.meta_int("matter.lesser") != static_cast<I64>(ms.size() - 1U)) bad("14.3: matter.lesser");
    if (w.meta_int("matter.hooks") != static_cast<I64>(w.of("matter_hook", 1).size())) bad("14.3: matter.hooks");
    {
        I64 tied = 0, free_rows = 0;
        for (const Row& r : w.rows("matter_dungeon")) {
            tied += num(r, 1) == 1 ? 1 : 0;
            free_rows += num(r, 1) == 0 ? 1 : 0;
        }
        if (w.meta_int("matter.great_tied") != tied) bad("14.3: matter.great_tied");
        if (w.meta_int("matter.great_free") != free_rows) bad("14.3: matter.great_free");
    }
    // 4, as far as the stored rows decide it: on the regular path the great matter is worthy; step 1 is below the bar
    if (floor == 0 && num(m1, 4) < t.at("worthy_score")) bad("4: floor 0 with a score below worthy_score");
    if (floor == 0 && w.meta_int("matter.candidates") == 0) bad("4: floor 0 with no candidate");
    if (floor == 1 && t.at("allow_unredressed") == 1 && num(m1, 4) >= t.at("worthy_score")) bad("4: floor 1 with a worthy score");
    if (floor == 3 && num(m1, 1) != 12) bad("4: floor 3 is not a great delve");
    if (floor == 4 && num(m1, 1) != 13) bad("4: floor 4 is not an elder seat");
    if (floor < 3 && (num(m1, 1) == 12 || num(m1, 1) == 13)) bad("4: a floor kind off the ladder steps 3 and 4");
    if (floor >= 2 && w.meta_int("matter.margin") != 0) bad("14.3: a margin on ladder steps 2 to 4");
    // 5
    if (static_cast<I64>(ms.size()) - 1 > t.at("lesser_max")) bad("5: more lesser matters than lesser_max");
    std::set<I64> kinds_seen;
    std::set<std::tuple<I64, I64, I64, I64, I64>> hearts;
    std::map<I64, I64> heart_site;
    for (const Row& m : ms) {
        const I64 mid = num(m, 0);
        const std::string M = "m" + d(mid);
        if (!kinds_seen.insert(num(m, 1)).second) bad("5: " + M + " repeats a kind");
        if (mid > 1 && (num(m, 1) == 12 || num(m, 1) == 13)) bad("5: " + M + " is of a floor kind");
        if (mid > 1 && num(m, 3) != 0) bad("14.2: " + M + " has a floor");
        if (mid > 1 && num(m, 4) < t.at("lesser_min_score")) bad("5: " + M + " is below lesser_min_score");
        if (num(m, 1) < 1 || num(m, 1) > KIND_COUNT || num(m, 2) < 1 || num(m, 2) > 3 || num(m, 3) < 0 || num(m, 3) > 4 ||
            !in(num(m, 5), {1, 3, 7, 8, 10, 20, 24})) {
            bad("14.2: " + M + " codes");
        }
        if (m[7].empty() || static_cast<I64>(m[7].size()) > TITLE_MAX) bad("10.4: " + M + " title length");
        if (!resolves(w, num(m, 5), num(m, 6))) bad("3: " + M + " subject does not resolve");
        if (!resolves(w, 20, num(m, 9)) || !resolves(w, 20, num(m, 10))) bad("3: " + M + " events do not resolve");
        if (resolves(w, 20, num(m, 9)) && w.event_year.at(num(m, 9)) != num(m, 8)) bad("14.2: " + M + " year is not its event's");
        if (num(m, 11) != 0 && !resolves(w, 12, num(m, 11))) bad("3: " + M + " chronicle does not resolve");
        const auto places = w.of("matter_place", mid), actors = w.of("matter_actor", mid), events = w.of("matter_event", mid),
                   keys = w.of("matter_key", mid);
        // 6
        if (places.empty() || num(places[0], 2) != 1) {
            bad("6: " + M + " place 1 is not the heart");
            continue;
        }
        if (!hearts.insert(place_key(places[0])).second) bad("5: " + M + " shares a heart");
        heart_site[mid] = num(places[0], 4);
        std::set<std::tuple<I64, I64, I64, I64, I64>> pk;
        for (std::size_t k = 0; k < places.size(); ++k) {
            const Row& p = places[k];
            const std::string P = M + " place " + p[1];
            if (num(p, 1) != static_cast<I64>(k + 1U)) bad("14.2: " + P + " seq");
            if (num(p, 2) < 1 || num(p, 2) > 8 || num(p, 3) < 1 || num(p, 3) > 4) bad("14.2: " + P + " codes");
            if (k > 0U && num(p, 2) == 1) bad("6: " + P + " is a second heart");
            if (!pk.insert(place_key(p)).second) bad("6: " + P + " equals an earlier place");
            // 3 (GM4): the cell is the entity's
            const I64 form = num(p, 3);
            const Cell3 have{num(p, 6), num(p, 7), num(p, 8)};
            if (form == 1 && (w.site_cell.count(num(p, 4)) == 0U || !(w.site_cell.at(num(p, 4)) == have))) bad("3: " + P + " site cell");
            if (form == 2 && (num(p, 4) != 0 || w.town_cell.count(num(p, 5)) == 0U || !(w.town_cell.at(num(p, 5)) == have))) bad("3: " + P + " settlement cell");
            if (form == 3 && (num(p, 4) != 0 || num(p, 5) != 0 || w.region_cell.count(num(p, 6)) == 0U || !(w.region_cell.at(num(p, 6)) == have))) bad("3: " + P + " region cell");
            if (form == 4 && (num(p, 4) != 0 || num(p, 5) != 0 || !resolves(w, 5, num(p, 6)))) bad("3: " + P + " cell");
            if (num(p, 9) != 0 && !resolves(w, TYPE_STRUCTURE, num(p, 9))) bad("3: " + P + " structure");
        }
        std::set<std::pair<I64, I64>> seen;
        for (std::size_t k = 0; k < actors.size(); ++k) {
            const Row& a = actors[k];
            const std::string A = M + " actor " + a[1];
            if (num(a, 1) != static_cast<I64>(k + 1U)) bad("14.2: " + A + " seq");
            if (num(a, 2) < 1 || num(a, 2) > 14 || !in(num(a, 3), {1, 2, 3, 6, 7, 8})) bad("14.2: " + A + " codes");
            if (!seen.insert({num(a, 3), num(a, 4)}).second) bad("6: " + A + " is an actor twice");
            if (!resolves(w, num(a, 3), num(a, 4))) bad("3: " + A + " does not resolve");
            if (num(a, 5) != 0 && !resolves(w, 20, num(a, 5))) bad("3: " + A + " event");
        }
        const I64 widened = mid == 1 ? w.meta_int("matter.widened") : 0;
        if (events.empty()) bad("6: " + M + " has no event");
        if (static_cast<I64>(events.size()) > t.at("events_max") + (widened == 1 ? 3 : 0)) bad("6: " + M + " has more events than events_max");
        bool defining = false;
        for (std::size_t k = 0; k < events.size(); ++k) {
            if (k > 0U && num(events[k], 1) <= num(events[k - 1U], 1)) bad("6: " + M + " events do not ascend");
            if (num(events[k], 2) < 1 || num(events[k], 2) > 4) bad("14.2: " + M + " event role");
            if (!resolves(w, 20, num(events[k], 1))) bad("3: " + M + " event " + events[k][1] + " does not resolve");
            defining = defining || num(events[k], 1) == num(m, 9);
        }
        if (!defining) bad("6: " + M + " defining event is not among its events");
        if (mid > 1 && !keys.empty()) bad("7: keys on " + M);
        for (std::size_t k = 0; k < keys.size(); ++k) {
            const Row& key = keys[k];
            const std::string K = M + " key " + key[1];
            if (num(key, 1) != static_cast<I64>(k + 1U)) bad("14.2: " + K + " seq");
            if (!in(num(key, 2), {10, 12, 21, 23}) || num(key, 4) < 1 || num(key, 4) > 3) bad("14.2: " + K + " codes");
            if (!resolves(w, num(key, 2), num(key, 3))) bad("3: " + K + " does not resolve");
            if (num(key, 6) != 0 && !resolves(w, 3, num(key, 6))) bad("3: " + K + " holder");
            if (num(key, 5) < 1 || num(key, 5) > static_cast<I64>(places.size())) {
                bad("6: " + K + " has no place");
            } else if (num(places[static_cast<std::size_t>(num(key, 5) - 1)], 2) == 5) {
                bad("6: " + K + " lies at the record");   // role 4, or an earlier row the place equalled (9.1)
            }
        }
    }
    // 7
    const auto keys = w.of("matter_key", 1);
    std::set<std::pair<I64, I64>> items;
    I64 bound_great = 0, prev_class = 0;
    for (const Row& k : keys) {
        if (!items.insert({num(k, 2), num(k, 3)}).second) bad("7: key " + k[1] + " repeats an item");
        if (num(k, 2) == num(m1, 5) && num(k, 3) == num(m1, 6)) bad("7: the subject is a key");
        bound_great += num(k, 4) <= 2 ? 1 : 0;
        if (num(k, 4) < prev_class) bad("7: keys are not in the order taken (classes 1, 2, 3)");
        prev_class = num(k, 4);
    }
    if (static_cast<I64>(keys.size()) < t.at("keys_floor") && w.meta_int("matter.keys_short") == 0) bad("7: fewer keys than keys_floor with keys_short 0");
    if (static_cast<I64>(keys.size()) > bound_great && bound_great >= t.at("keys_floor")) bad("7: a floor key beside enough bound and great keys");
    // 8
    std::vector<I64> have;
    for (const Row& r : w.rows("matter_dungeon")) {
        const I64 x = num(r, 0), rank = num(r, 1), tie = num(r, 2);
        have.push_back(x);
        const std::string X = "x" + d(x);
        if (rank < 0 || rank > static_cast<I64>(ms.size()) || (rank == 0) != (tie == 0) || tie < 0 || tie > 5 || (rank >= 2 && tie != 1)) {
            bad("8: " + X + " codes");
            continue;
        }
        const auto covers = [&](I64 site) {
            const auto it = w.structure_of_site.find(site);
            return site != 0 && it != w.structure_of_site.end() && it->second == x;
        };
        if (rank >= 1 && tie == 1 && !covers(heart_site[rank])) bad("8: " + X + " tie 1 without the heart of m" + d(rank));
        if (rank != 1 && covers(heart_site[1])) bad("8: " + X + " covers the great matter's heart and is not tied to it");
        if (rank == 1 && tie != 1 && covers(heart_site[1])) bad("8: " + X + " covers the heart with a larger tie");
        if (rank == 0) {
            for (const auto& [mid, site] : heart_site) {
                if (mid >= 2 && covers(site)) bad("8: " + X + " is free at the heart of m" + d(mid));
            }
        }
    }
    if (have != w.great) bad("8: matter_dungeon is not one row per great structure");
    // 9
    {
        const auto places = w.of("matter_place", 1);
        std::set<I64> regions;
        for (const Row& p : places) regions.insert(num(p, 6));
        // P6-09e 7.2: the floor test counts the actors without the voices (role 10)
        const auto actors1 = w.of("matter_actor", 1);
        const auto solid = std::count_if(actors1.begin(), actors1.end(), [](const Row& a) { return num(a, 2) != ROLE_VOICE; });
        const bool rich = places.size() >= 3U && regions.size() >= 2U && solid >= 2 && keys.size() >= 2U &&
                          w.of("matter_event", 1).size() >= 3U;
        const I64 thin = w.meta_int("matter.thin"), widened = w.meta_int("matter.widened");
        if ((thin == 1) == rich || thin < 0 || thin > 1) bad("9: matter.thin " + d(thin) + " does not fit the rows");
        if (floor >= 1 && floor <= 3 && !rich) bad("9: floor " + d(floor) + " below the floor of richness");
        // lead ruling L-B3: the regular choice (floor 0) is widened when no eligible candidate passes the floor test
        if (widened != 0 && (widened != 1 || (floor != 4 && floor != 0))) bad("9: widened without floor 0 or 4");
        if (floor == 0 && !rich && widened != 1) bad("9: a regular choice below the floor of richness that was not widened");
    }
    // 10 (codes; the tie itself is the reference's check)
    std::pair<I64, I64> prev{0, 0};
    for (const Row& h : w.rows("matter_hook")) {
        const std::pair<I64, I64> at{num(h, 0), num(h, 1)};
        if (!(prev < at)) bad("14.2: matter_hook order");
        prev = at;
        if (at.first < 1 || at.first > static_cast<I64>(ms.size()) || num(h, 2) < 1 || num(h, 2) > 3) bad("10: hook " + h[1] + " codes");
        if (!resolves(w, 25, at.second)) bad("3: hook " + h[1] + " does not resolve");
    }
    return out;
}
// The floor of richness' five counts of matter 1 (invariant 9): places, regions, actors, keys, events.
inline std::array<I64, 5> richness(const World& w) {
    std::set<I64> regions;
    const auto places = w.of("matter_place", 1);
    for (const Row& p : places) regions.insert(num(p, 6));
    const auto actors = w.of("matter_actor", 1);
    const I64 solid = static_cast<I64>(std::count_if(actors.begin(), actors.end(), [](const Row& a) { return num(a, 2) != ROLE_VOICE; }));
    return {static_cast<I64>(places.size()), static_cast<I64>(regions.size()), solid,
            static_cast<I64>(w.of("matter_key", 1).size()), static_cast<I64>(w.of("matter_event", 1).size())};
}

// --- 20: identity ------------------------------------------------------------------------------------------------------------------
// The `hash --detail` lines of 14.4 that move against 0.61.0: file, schema, table meta and the eight new tables.
inline bool moved_line(const std::string& l) {
    if (l.rfind("file ", 0) == 0 || l.rfind("schema ", 0) == 0 || l.rfind("table meta ", 0) == 0) return true;
    for (const std::string& t : tables()) {
        if (l.rfind("table " + t + " ", 0) == 0) return true;
    }
    return false;
}
// The identity golden's lines of one case (`<name> <hash --detail line>`), the moved ones left out.
inline std::vector<std::string> identity_lines(const std::string& name) {
    std::vector<std::string> out;
    const std::string p = name + " ";
    for (const std::string& l : with_prefix(identity_golden(), p)) {
        if (!moved_line(l.substr(p.size()))) out.push_back(l.substr(p.size()));
    }
    return out;
}

}  // namespace p609b_f
