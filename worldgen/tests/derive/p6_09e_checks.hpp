#pragma once

// P6-09e matter, sides and choice (docs/specs/p6-09e-matter-sides.md r2): the constants of the spec, the golden file
// p6-09e-sides.txt, the hand fixtures grids-sides.txt, a world's twelve stored matter tables, and an independent scan of
// invariants 13 to 22 (section 20) over the stored rows. It needs no name the stage adds to the library (those go through
// p6_09e_api.hpp).
//
// NOT COMPILED. Written in part 1 of the tests, when another agent held the one C++ build slot: nothing in this file has
// been through a compiler. Part 2 compiles it and runs it (docs/reviews/p6-09e-tests-notes.md, "What waits for part 2").
//
// The helpers of p6_09b_checks.hpp that carry no constant of 0.62.0 are used as they are (split, join, bar_fields,
// cell_text, Row, num, table_hash, lines_hash); its constants, kinds, fields, tables and golden are 0.62.0's until that
// header has its own pass in part 2, so nothing here reads them.

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_07_checks.hpp"
#include "p6_09b_checks.hpp"

namespace p609e_f {

using I64 = std::int64_t;
using p607_f::d;
using p607_f::file_lines;
using p607_f::report_block;
using p607_f::source_path;
using p607_f::tokens;
using p607_f::with_prefix;
using p609b_f::bar_fields;
using p609b_f::Cells;
using p609b_f::cell_text;
using p609b_f::join;
using p609b_f::lines_hash;
using p609b_f::num;
using p609b_f::Row;
using p609b_f::split;
using p609b_f::table_hash;

// --- the constants of the spec ---------------------------------------------------------------------------------------------
inline constexpr const char* VERSION = "0.63.0";          // 0
inline constexpr const char* VERSION_BEFORE = "0.62.0";   // 21
inline constexpr I64 SCHEMA = 38;                         // 15
inline constexpr const char* SCHEMA_REFUSAL = "world schema version 37, this build reads 38";   // 16
inline constexpr const char* REPORT_HEADER = "# worldgen report v23";                           // 18
inline constexpr const char* STAGE = "matter";
inline constexpr int KIND_COUNT = 15;        // 4: K14 realm_besieged and K15 old_enmity are regular kinds
inline constexpr std::size_t FIELD_COUNT = 47U;    // 14.2
inline constexpr std::size_t COUNT_COUNT = 25U;    // 15.3
inline constexpr std::size_t META_KEY_COUNT = 72U; // 15.3: 47 fields and 25 counts
inline constexpr std::size_t TABLE_COUNT = 12U;    // 15.1
// codes (8, 9, 10, 11, 12)
inline constexpr I64 ROLE_VOICE = 10, ROLE_HOLDER = 11, ROLE_KEEPER = 12, ROLE_HOST = 13, ROLE_ORDER = 14;   // 7.1
inline constexpr I64 PLACE_COURT = 8;                                                                       // 12.1
inline constexpr I64 RULE_FALLBACK = 10, RULE_DARK = 11;                                                    // 9.3, 9.6
inline constexpr I64 WANT_DESTROY = 1, WANT_KEEP_SEALED = 2, WANT_REOPEN = 3, WANT_RECOVER = 4, WANT_RESTORE = 5, WANT_KEEP = 6,
                     WANT_THROW_OFF = 7, WANT_POSSESS = 8, WANT_EXPOSE = 9, WANT_KEEP_HIDDEN = 10, WANT_RECONCILE = 11,
                     WANT_UNLEASH = 12;                                                                     // 10.1
inline constexpr I64 STANCE_SPEAKS = 9;                                                                     // 8
inline constexpr I64 T_CIV = 3, T_TOWN = 4, T_REGION = 5, T_FIGURE = 6, T_FACTION = 7, T_MONSTER = 8, T_SITE = 9;

// 15.1: the twelve tables in creation order, with the number of columns of each
inline const std::vector<std::pair<std::string, std::size_t>>& tables() {
    static const std::vector<std::pair<std::string, std::size_t>> t = {
        {"matter_kind", 7U},  {"matter", 12U},        {"matter_place", 12U}, {"matter_actor", 14U},
        {"matter_event", 3U}, {"matter_key", 10U},    {"matter_dungeon", 3U}, {"matter_hook", 3U},
        {"matter_side", 16U}, {"matter_ending", 11U}, {"matter_link", 5U},   {"matter_rumour", 8U}};
    return t;
}
// Column positions used below (15.2).
//   matter:        0 id, 1 kind, 2 state, 3 floor, 4 score, 5 subject_type, 6 subject, 7 title
//   matter_place:  0 matter, 1 seq, 2 role, 3 form, 4 site, 5 settlement, 6 region, 7 x, 8 y
//   matter_actor:  0 matter, 1 seq, 2 role, 3 type, 4 ref, 5 event, 6 side, 7 stance, 8 toward_type, 9 toward, 10 want,
//                  11 want_type, 12 want_ref, 13 ending
//   matter_key:    0 matter, 1 seq, 2 type, 3 ref, 4 class, 5 place, 6 holder_civ, 7 reason, 8 reason_type, 9 reason_ref
//   matter_side:   0 matter, 1 seq, 2 rule, 3 lead, 4 want, 5 want_type, 6 want_ref, 7 ending, 8 voice, 9 open_type,
//                  10 open_ref, 11 service, 12 service_type, 13 service_ref, 14 service_hook, 15 place
//   matter_ending: 0 matter, 1 seq, 2 outcome, 3 object_type, 4 object, 5 gainer_type, 6 gainer, 7 loser_type, 8 loser,
//                  9 seal, 10 side
//   matter_link:   0 a, 1 b, 2 tie, 3 type, 4 ref
//   matter_rumour: 0 matter, 1 seq, 2 side, 3 source, 4 settlement, 5 point_type, 6 point_ref, 7 place

// 9.4 MATTER_OPPOSED: twenty unordered pairs, and recover, restore and possess each against itself (rivals for one thing)
inline bool opposed_wants(I64 a, I64 b) {
    static const std::set<std::pair<I64, I64>> pairs = {
        {1, 6}, {1, 8}, {1, 4}, {1, 5}, {1, 10}, {1, 2}, {2, 3}, {2, 8}, {2, 4}, {4, 6},
        {4, 8}, {5, 6}, {5, 8}, {6, 7}, {6, 8},  {9, 10}, {1, 12}, {2, 12}, {4, 12}, {5, 12}};
    if (a == b) return a == WANT_RECOVER || a == WANT_RESTORE || a == WANT_POSSESS;
    return pairs.count({std::min(a, b), std::max(a, b)}) == 1U;
}

// --- the golden file p6-09e-sides.txt ------------------------------------------------------------------------------------------
inline const std::vector<std::string>& golden() {
    static const std::vector<std::string> g = file_lines(source_path("worldgen/tests/golden/p6-09e-sides.txt"));
    return g;
}
inline std::string golden_value(const std::string& prefix) {
    const auto g = with_prefix(golden(), prefix);
    REQUIRE_MESSAGE(g.size() == 1U, "golden lines with prefix '" << prefix << "': " << g.size());
    return g[0].substr(prefix.size());
}
// The identity golden of 21 (validation records it from 0.62.0; until then it holds comments only).
inline const std::vector<std::string>& identity_golden() {
    static const std::vector<std::string> g = file_lines(source_path("worldgen/tests/golden/p6-09e-identity.txt"));
    return g;
}
struct ReaderCase {
    std::string name, sql, message;
    [[nodiscard]] bool meta_check() const { return name.rfind("GM1", 0) == 0 || name.rfind("GM8", 0) == 0; }
};
// `reader <case> | <SQL; several statements separated by "; "> | <message>`
inline std::vector<ReaderCase> reader_cases() {
    std::vector<ReaderCase> out;
    for (const std::string& l : with_prefix(golden(), "reader ")) {
        const auto f = bar_fields(l.substr(7));
        REQUIRE_MESSAGE(f.size() == 3U, l);
        out.push_back({f[0], f[1], f[2]});
    }
    return out;
}
inline const std::vector<std::string>& world_names() {
    static const std::vector<std::string> n = {"shipped-0-512", "shipped-1-512", "shipped-2-512",  "shipped-3-512", "shipped-4-512",
                                               "shipped-0-1024", "shipped-1-1024", "shipped-7-1024", "shipped-42-1024"};
    return n;
}
inline std::string world_value(const std::string& name, const std::string& what) {
    return golden_value("world " + name + " " + what + " ");
}

// --- the hand fixtures grids-sides.txt -------------------------------------------------------------------------------------------
inline std::string grids_path() { return source_path("worldgen/tests/data/matter/grids-sides.txt"); }
struct Grid {
    std::string name;
    std::vector<std::string> expects;
};
// The names and the hand-worked `expect` lines only: the records are read by the engine seam (p6_09e_api.hpp).
inline const std::vector<Grid>& grids() {
    static const std::vector<Grid> g = [] {
        std::vector<Grid> out;
        for (std::string l : file_lines(grids_path())) {
            const std::size_t hash = l.find('#');
            if (hash != std::string::npos) l.erase(hash);
            const auto t = tokens(l);
            if (t.empty()) continue;
            if (t[0] == "grid") {
                REQUIRE(t.size() >= 2U);
                out.push_back({t[1], {}});
            } else if (t[0] == "expect") {
                REQUIRE(!out.empty());
                std::string e;
                for (std::size_t k = 1; k < t.size(); ++k) e += (k == 1 ? "" : " ") + t[k];
                out.back().expects.push_back(e);
            }
        }
        return out;
    }();
    return g;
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
// A line against an expect line in which a `*` token stands for any one token; `prefix`: the line may be longer.
inline bool matches(const std::string& expect, const std::string& line, bool prefix) {
    const auto e = tokens(expect);
    const auto l = tokens(line);
    if (prefix ? l.size() < e.size() : l.size() != e.size()) return false;
    for (std::size_t k = 0; k < e.size(); ++k) {
        if (e[k] != "*" && e[k] != l[k]) return false;
    }
    return true;
}
// The problems of a list of result lines against a grid's hand-worked `expect` lines (the reference's check_grids):
// `no <tokens>`: no line starts with those tokens; `order k<kind>:<type>:<id> ...`: the `cand` lines in order; any
// other: the line is present. A title holds spaces, so a line without `*` is compared whole.
inline std::vector<std::string> expect_problems(const Grid& g, const std::vector<std::string>& lines) {
    std::vector<std::string> out;
    for (const std::string& e : g.expects) {
        const auto et = tokens(e);
        const bool star = std::find(et.begin(), et.end(), std::string("*")) != et.end();
        if (e.rfind("order ", 0) == 0 || e == "order") {
            std::string have = "order";
            for (const std::string& l : lines) {
                if (l.rfind("cand ", 0) != 0) continue;
                const auto t = tokens(l);
                have += " " + t.at(1) + ":" + t.at(2);
            }
            if (have != e) out.push_back(g.name + ": order: have " + have);
        } else if (e.rfind("no ", 0) == 0) {
            const std::string rest = e.substr(3);
            const bool hit = std::any_of(lines.begin(), lines.end(), [&](const std::string& l) { return matches(rest, l, true); });
            if (hit) out.push_back(g.name + ": unexpected: " + rest);
        } else if (star) {
            const bool hit = std::any_of(lines.begin(), lines.end(), [&](const std::string& l) { return matches(e, l, false); });
            if (!hit) out.push_back(g.name + ": missing: " + e);
        } else if (std::find(lines.begin(), lines.end(), e) == lines.end()) {
            out.push_back(g.name + ": missing: " + e);
        }
    }
    return out;
}

// --- a world's stored rows -----------------------------------------------------------------------------------------------------
struct World {
    bool ran = false;
    std::map<std::string, std::string> meta;       // every `matter.*` key, schema_version, generator_version
    std::map<std::string, std::vector<Row>> t;     // the twelve tables in stored (key) order
    std::set<I64> standing;                        // settlements with ruined_year NULL
    std::set<I64> towns;
    std::set<I64> alive;                           // figures with died NULL
    std::set<I64> live_realms;                     // civilizations with ended_year NULL
    std::set<I64> evil_realms;                     // civilizations whose race has camp 2
    std::map<I64, I64> faction_kind;               // 1 cult, 3 order
    std::set<I64> open_factions;                   // factions with ended_year NULL
    std::set<I64> evil_cults;                      // cults whose god has camp 2
    std::map<I64, I64> monster_status;             // 1 awake, 2 asleep, 3 slain, 4 died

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
};
inline World read_world(const std::string& path) {
    using p603_f::detail::I;
    using p603_f::detail::rows;
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE_MESSAGE(opened.ok(), "cannot open " << path);
    const worldgen::db::WorldReader& r = opened.value();
    World w;
    const auto stages = r.stages();
    w.ran = std::find(stages.begin(), stages.end(), std::string(STAGE)) != stages.end();
    for (const std::string& l : with_prefix(golden(), "meta_key ")) {
        const std::string k = l.substr(9);
        if (const auto v = r.meta(k)) w.meta[k] = *v;
    }
    for (const char* k : {"schema_version", "generator_version"}) {
        if (const auto v = r.meta(k)) w.meta[k] = *v;
    }
    for (const auto& [name, columns] : tables()) {
        if (!p603_f::detail::has_table(r, name)) continue;
        std::vector<Row>& out = w.t[name];
        for (const Cells& c : rows(r, name.c_str())) {
            REQUIRE_MESSAGE(c.size() == columns, "columns of " << name);
            Row x;
            for (const auto& v : c) x.push_back(cell_text(v));
            out.push_back(std::move(x));
        }
    }
    const auto null_at = [](const Cells& c, std::size_t k) { return c.at(k).type == worldgen::db::ValueType::null; };
    std::map<I64, I64> race_camp, god_camp;
    for (const Cells& c : rows(r, "race")) race_camp[I(c, 0)] = I(c, 5);       // race.camp
    for (const Cells& c : rows(r, "god")) god_camp[I(c, 0)] = I(c, 2);         // god.camp
    for (const Cells& c : rows(r, "settlement")) {                             // 12 ruined_year
        w.towns.insert(I(c, 0));
        if (null_at(c, 12)) w.standing.insert(I(c, 0));
    }
    for (const Cells& c : rows(r, "figure")) {                                 // 10 died
        if (null_at(c, 10)) w.alive.insert(I(c, 0));
    }
    for (const Cells& c : rows(r, "civilization")) {                           // 2 race, 8 ended_year
        if (null_at(c, 8)) w.live_realms.insert(I(c, 0));
        if (race_camp[I(c, 2)] == 2) w.evil_realms.insert(I(c, 0));
    }
    for (const Cells& c : rows(r, "faction")) {                                // 2 kind, 4 god, 9 ended_year
        w.faction_kind[I(c, 0)] = I(c, 2);
        if (null_at(c, 9)) w.open_factions.insert(I(c, 0));
        if (I(c, 2) == 1 && god_camp[I(c, 4)] == 2) w.evil_cults.insert(I(c, 0));
    }
    for (const Cells& c : rows(r, "monster")) w.monster_status[I(c, 0)] = I(c, 9);   // 9 status
    return w;
}

// The heart entity of a matter (0): the site, the settlement or the region of its place row 1.
inline std::pair<I64, I64> heart_entity(const Row& place) {
    const I64 form = num(place, 3);
    if (form == 1) return {T_SITE, num(place, 4)};
    if (form == 2) return {T_TOWN, num(place, 5)};
    return {T_REGION, num(place, 6)};
}

// --- 20: invariants 13 to 22 by a scan of the stored rows -----------------------------------------------------------------------
// What the rows must satisfy without recomputing the rules that built them (the exact sides, stances, links and rumour
// rows are the reader's GM7 and the Python reference's check-world). Invariants 12 (the choice) and 19, 20 (the exact
// links and services) need the candidates and the history again and are the reference's.
inline std::vector<std::string> stored_problems(const World& w) {
    std::vector<std::string> out;
    const auto bad = [&](const std::string& s) { out.push_back(s); };
    const I64 sides_max = w.meta_int("matter.sides_max");
    const I64 endings_max = w.meta_int("matter.endings_max");
    const I64 per_side = w.meta_int("matter.rumours_per_side");
    std::set<I64> ids;
    for (const Row& m : w.rows("matter")) ids.insert(num(m, 0));
    for (const Row& m : w.rows("matter")) {
        const I64 mid = num(m, 0), kind = num(m, 1), state = num(m, 2);
        const std::string tag = "m" + d(mid) + ": ";
        const auto actors = w.of("matter_actor", mid), sides = w.of("matter_side", mid), endings = w.of("matter_ending", mid),
                   rumours = w.of("matter_rumour", mid), places = w.of("matter_place", mid), keys = w.of("matter_key", mid);
        if (places.empty()) {
            bad(tag + "no place");
            continue;
        }
        const std::pair<I64, I64> subject{num(m, 5), num(m, 6)}, heart = heart_entity(places[0]);
        const auto equivalent = [&](const std::pair<I64, I64>& a, const std::pair<I64, I64>& b) {
            return a == b || ((a == subject || a == heart) && (b == subject || b == heart));
        };
        const auto in_range = [](I64 v, std::size_t n) { return v >= 1 && v <= static_cast<I64>(n); };
        const auto entity = [&](I64 seq) { return std::pair<I64, I64>{num(actors.at(static_cast<std::size_t>(seq - 1)), 3), num(actors.at(static_cast<std::size_t>(seq - 1)), 4)}; };
        // 13: two endings at least, endings_max at most, no two with one outcome, object and gainer
        if (endings.size() < 2U || static_cast<I64>(endings.size()) > endings_max) bad(tag + "13: " + d(static_cast<I64>(endings.size())) + " endings");
        std::set<std::array<I64, 5>> seen_endings;
        for (const Row& e : endings) {
            if (!seen_endings.insert({num(e, 2), num(e, 3), num(e, 4), num(e, 5), num(e, 6)}).second) bad(tag + "13: an ending twice");
        }
        // 14: the sides: sides_max and one fallback at most, distinct leads, each want an ending of the matter
        std::set<I64> leads;
        I64 fallbacks = 0, darks = 0, dark_seq = -1, openers = 0;
        bool sides_ok = true;
        for (const Row& s : sides) {
            fallbacks += num(s, 2) == RULE_FALLBACK ? 1 : 0;
            if (num(s, 2) == RULE_DARK) ++darks, dark_seq = num(s, 1);
            openers += num(s, 9) != 0 ? 1 : 0;
            if (!in_range(num(s, 3), actors.size()) || !in_range(num(s, 7), endings.size())) {
                bad(tag + "14: side " + s[1] + " lead or ending out of range");
                sides_ok = false;
                continue;
            }
            if (!leads.insert(num(s, 3)).second) bad(tag + "14: two sides share a lead");
            const Row& e = endings[static_cast<std::size_t>(num(s, 7) - 1)];
            if (num(e, 2) != num(s, 4) || num(e, 3) != num(s, 5) || num(e, 4) != num(s, 6)) bad(tag + "14: side " + s[1] + ": its ending is not its want");
            if (num(s, 4) < 1 || num(s, 4) > 12 || num(s, 4) == WANT_RECONCILE) bad(tag + "14: side " + s[1] + " want");
        }
        if (!sides_ok) continue;
        if (static_cast<I64>(sides.size()) - fallbacks > sides_max || fallbacks > 1) bad(tag + "14: " + d(static_cast<I64>(sides.size())) + " sides");
        if (mid == 1 && w.meta_int("matter.sideless") != (openers > 0 ? 0 : 1)) bad(tag + "14: matter.sideless");
        if (mid == 1 && !w.live_realms.empty() && openers == 0) bad(tag + "14: no side with an opener in a world with a live realm");
        // 15: voices and openers
        std::map<I64, int> voiced;
        for (const Row& s : sides) {
            const auto [t, i] = entity(num(s, 3));
            const bool opens = (t == T_CIV && w.live_realms.count(i) == 1U) || (t == T_FIGURE && w.alive.count(i) == 1U) ||
                               (t == T_FACTION && w.faction_kind.count(i) == 1U && (w.faction_kind.at(i) == 1 || w.faction_kind.at(i) == 3));
            if (opens ? (num(s, 9) != t || num(s, 10) != i) : (num(s, 9) != 0 || num(s, 10) != 0)) bad(tag + "15: side " + s[1] + " opener");
            if (num(s, 8) != 0) {
                if (!in_range(num(s, 8), actors.size())) {
                    bad(tag + "15: side " + s[1] + " voice out of range");
                    continue;
                }
                ++voiced[num(s, 8)];
                const auto [vt, v] = entity(num(s, 8));
                if (vt != T_FIGURE || w.alive.count(v) != 1U) bad(tag + "15: side " + s[1] + ": its voice is no living figure");
                if (num(s, 9) == 0) bad(tag + "15: side " + s[1] + ": a voice without an opener");
            }
        }
        for (const Row& a : actors) {
            if (num(a, 2) == ROLE_VOICE && (voiced[num(a, 1)] != 1 || num(a, 7) != STANCE_SPEAKS)) bad(tag + "15: actor " + a[1] + ": a voice of no one side");
        }
        // 16: an actor of a side has its side's want and ending; an actor of no side names an ending of its own want
        for (const Row& a : actors) {
            const I64 side = num(a, 6);
            if (side < 0 || side > static_cast<I64>(sides.size()) || num(a, 13) < 0 || num(a, 13) > static_cast<I64>(endings.size())) {
                bad(tag + "16: actor " + a[1] + " side or ending out of range");
                continue;
            }
            if (side != 0) {
                const Row& s = sides[static_cast<std::size_t>(side - 1)];
                if (num(a, 10) != num(s, 4) || num(a, 11) != num(s, 5) || num(a, 12) != num(s, 6) || num(a, 13) != num(s, 7)) {
                    bad(tag + "16: actor " + a[1] + " has not its side's want");
                }
            } else if (num(a, 13) != 0) {
                const Row& e = endings[static_cast<std::size_t>(num(a, 13) - 1)];
                if (num(e, 2) != num(a, 10) || num(e, 3) != num(a, 11) || num(e, 4) != num(a, 12)) bad(tag + "16: actor " + a[1] + ": its ending is not its want");
            }
            if ((num(a, 7) == 0) != (num(a, 8) == 0 && num(a, 9) == 0)) bad(tag + "16: actor " + a[1] + ": a stance without a target, or a target without a stance");
            if ((num(a, 10) == 0) != (num(a, 11) == 0 && num(a, 12) == 0)) bad(tag + "16: actor " + a[1] + ": a want without an object");
        }
        for (std::size_t k = 0; k < sides.size(); ++k) {   // a lead is on its own side
            if (num(actors[static_cast<std::size_t>(num(sides[k], 3) - 1)], 6) != num(sides[k], 1)) bad(tag + "16: the lead of side " + sides[k][1] + " is not on it");
        }
        // 17: matter.two_sided from the stored sides (9.4, 6.1)
        if (mid == 1) {
            bool two = false;
            for (std::size_t a = 0; a < sides.size(); ++a) {
                for (std::size_t b = a + 1; b < sides.size(); ++b) {
                    if (num(sides[a], 9) == 0 || num(sides[b], 9) == 0) continue;
                    two = two || (equivalent({num(sides[a], 5), num(sides[a], 6)}, {num(sides[b], 5), num(sides[b], 6)}) &&
                                  opposed_wants(num(sides[a], 4), num(sides[b], 4)));
                }
            }
            if (w.meta_int("matter.two_sided") != (two ? 1 : 0)) bad(tag + "17: matter.two_sided");
        }
        // 18: every key has a reason; reason 8 alone carries no reference; reason 7 is a great key's structure
        for (const Row& k : keys) {
            const I64 reason = num(k, 7);
            if (reason < 1 || reason > 8 || ((reason == 8) != (num(k, 8) == 0 && num(k, 9) == 0))) bad(tag + "18: key " + k[1] + " reason");
            if (reason == 7 && (num(k, 4) != 2 || num(k, 8) != 24)) bad(tag + "18: key " + k[1] + ": reason 7 on a key that is no great key");
        }
        // 21: the dark side
        if (darks > 1 || (darks == 1 && kind != 1 && kind != 2 && kind != 3 && kind != 5)) bad(tag + "21: a dark side out of place");
        for (const Row& s : sides) {
            if (num(s, 2) != RULE_DARK) {
                if (num(s, 4) == WANT_UNLEASH) bad(tag + "21: side " + s[1] + " wants unleash and is not the dark side");
                continue;
            }
            const auto [t, i] = entity(num(s, 3));
            const bool cult = t == T_FACTION && w.evil_cults.count(i) == 1U && w.open_factions.count(i) == 1U;
            const bool realm = t == T_CIV && w.evil_realms.count(i) == 1U && w.live_realms.count(i) == 1U;
            if (!cult && !realm) bad(tag + "21: the dark lead is neither a cult of an evil god nor an evil realm");
            if (num(s, 9) == 0) bad(tag + "21: the dark side has no opener");
            // a contained thing: unleash; at large: keep (a monster) or possess (a relic)
            const bool monster = subject.first == T_MONSTER;
            const auto st = w.monster_status.find(subject.second);
            const bool contained = kind == 2 || (kind == 3 && state == 2) || (kind == 5 && st != w.monster_status.end() && st->second == 2);
            const I64 want = contained ? WANT_UNLEASH : monster ? WANT_KEEP : WANT_POSSESS;
            if (num(s, 4) != want || num(s, 5) != subject.first || num(s, 6) != subject.second) bad(tag + "21: the dark side's want");
        }
        for (const Row& a : actors) {
            if (num(a, 10) == WANT_UNLEASH && num(a, 6) != dark_seq) bad(tag + "21: actor " + a[1] + " wants unleash off the dark side");
        }
        for (const Row& e : endings) {
            if (num(e, 2) == WANT_UNLEASH && (num(e, 10) != dark_seq || num(e, 9) != 2 || num(e, 5) == 0)) bad(tag + "21: an unleash ending");
        }
        // 22: the rumours
        std::set<std::pair<I64, I64>> seen;
        std::map<I64, I64> rows_of_side;
        bool approach = false;
        for (const Row& p : places) approach = approach || num(p, 2) == 2;
        for (const Row& r : rumours) {
            const I64 side = num(r, 2), town = num(r, 4);
            if (w.standing.count(town) != 1U) bad(tag + "22: rumour " + r[1] + ": the settlement does not stand");
            if (!seen.insert({side, town}).second) bad(tag + "22: rumour " + r[1] + ": (side, settlement) twice");
            if (side < 0 || side > static_cast<I64>(sides.size())) {
                bad(tag + "22: rumour " + r[1] + " side out of range");
                continue;
            }
            ++rows_of_side[side];
            const std::pair<I64, I64> point{num(r, 5), num(r, 6)};
            if (side == 0) {
                if (num(r, 3) != 3 || point != heart) bad(tag + "22: rumour " + r[1] + ": the matter's own row");
            } else {
                const Row& s = sides[static_cast<std::size_t>(side - 1)];
                const std::pair<I64, I64> want = num(r, 3) == 2 ? std::pair<I64, I64>{num(s, 5), num(s, 6)} : std::pair<I64, I64>{num(s, 9), num(s, 10)};
                if (point != want) bad(tag + "22: rumour " + r[1] + " pointer");
            }
            if (num(r, 7) != 0) {
                if (!in_range(num(r, 7), places.size()) || num(places[static_cast<std::size_t>(num(r, 7) - 1)], 5) != town) bad(tag + "22: rumour " + r[1] + " place");
            }
        }
        for (const Row& s : sides) {
            const I64 n = rows_of_side[num(s, 1)];
            if (num(s, 9) == 0 && n != 0) bad(tag + "22: side " + s[1] + " has no opener and a rumour");
            if (n > per_side) bad(tag + "22: side " + s[1] + " has more rows than rumours_per_side");
            if (num(s, 9) != 0 && per_side >= 1 && (num(s, 15) != 0 || approach) && n < 1) bad(tag + "22: side " + s[1] + " is heard of nowhere");
        }
        if (mid == 1) {
            std::set<I64> heard;
            for (const Row& r : rumours) heard.insert(num(r, 4));
            if (w.meta_int("matter.rumours") != static_cast<I64>(rumours.size())) bad(tag + "22: matter.rumours");
            if (w.meta_int("matter.rumour_towns") != static_cast<I64>(heard.size())) bad(tag + "22: matter.rumour_towns");
            if (w.meta_int("matter.sides") != static_cast<I64>(sides.size())) bad(tag + "14: matter.sides");
            if (w.meta_int("matter.endings") != static_cast<I64>(endings.size())) bad(tag + "13: matter.endings");
            if (w.meta_int("matter.dark") != darks) bad(tag + "21: matter.dark");
            I64 voices = 0;
            for (const Row& s : sides) voices += num(s, 8) != 0 ? 1 : 0;
            if (w.meta_int("matter.voices") != voices) bad(tag + "15: matter.voices");
        }
    }
    // 19 (shape): a < b, both stored, ascending and distinct; matter.links counts the rows of matter 1
    std::vector<std::array<I64, 5>> links;
    I64 of_first = 0;
    for (const Row& l : w.rows("matter_link")) {
        links.push_back({num(l, 0), num(l, 1), num(l, 2), num(l, 3), num(l, 4)});
        of_first += num(l, 0) == 1 ? 1 : 0;
        if (!(num(l, 0) < num(l, 1)) || ids.count(num(l, 0)) != 1U || ids.count(num(l, 1)) != 1U) bad("19: a link between matters that are not stored in order");
        if (num(l, 2) < 1 || num(l, 2) > 5 || ((num(l, 2) == 4) != (num(l, 3) == 0))) bad("19: a link's tie");
    }
    if (!std::is_sorted(links.begin(), links.end()) || std::adjacent_find(links.begin(), links.end()) != links.end()) bad("19: matter_link order");
    if (!w.rows("matter").empty() && w.meta_int("matter.links") != of_first) bad("19: matter.links");
    return out;
}

// 18: the lines the world report v23 adds to [great_matter], from the stored rows (after `widened`, in this order).
inline std::vector<std::string> block_lines_added(const World& w) {
    const auto slashed = [](const std::vector<I64>& v) {
        std::string s;
        for (std::size_t k = 0; k < v.size(); ++k) s += (k == 0 ? "" : "/") + d(v[k]);
        return s;
    };
    const auto count = [&](const std::string& table, std::size_t col, I64 lo, I64 hi) {
        std::vector<I64> v(static_cast<std::size_t>(hi - lo + 1), 0);
        for (const Row& r : w.of(table, 1)) {
            if (num(r, col) >= lo && num(r, col) <= hi) ++v[static_cast<std::size_t>(num(r, col) - lo)];
        }
        return v;
    };
    const auto g = [&](const char* k) { return w.meta.at(std::string("matter.") + k); };
    std::vector<I64> openers(4, 0);
    for (const Row& s : w.of("matter_side", 1)) ++openers[num(s, 9) == 3 ? 0U : num(s, 9) == 7 ? 1U : num(s, 9) == 6 ? 2U : 3U];
    I64 uncommitted = 0;
    for (const Row& a : w.of("matter_actor", 1)) uncommitted += (num(a, 6) == 0 && (num(a, 3) == T_CIV || num(a, 3) == T_FACTION)) ? 1 : 0;
    I64 lesser_full = 0;
    for (const Row& m : w.rows("matter")) lesser_full += (num(m, 0) >= 2 && w.of("matter_event", num(m, 0)).size() >= 3U) ? 1 : 0;
    return {"sides = " + g("sides"),
            "sides_by_rule = " + slashed(count("matter_side", 2, 1, 11)),
            "two_sided = " + g("two_sided"),
            "side_pass = " + g("side_pass"),
            "dark = " + g("dark"),
            "endings = " + g("endings"),
            "endings_by_outcome = " + slashed(count("matter_ending", 2, 1, 12)),
            "voices = " + g("voices"),
            "openers = " + slashed(openers),
            "services = " + slashed(count("matter_side", 11, 0, 7)),
            "stances = " + slashed(count("matter_actor", 7, 0, 10)),
            "uncommitted = " + d(uncommitted),
            "keys_by_reason = " + slashed(count("matter_key", 7, 1, 8)),
            "links = " + g("links"),
            "lesser_full = " + d(lesser_full),
            "rumours = " + g("rumours"),
            "rumour_towns = " + g("rumour_towns"),
            "rumours_by_source = " + slashed(count("matter_rumour", 3, 1, 3))};
}
// 18: the dossier's block headers with their row counts, in the order printed (reading T-25: every header is printed).
inline std::vector<std::string> dossier_headers(const World& w) {
    std::vector<std::string> out;
    for (const Row& m : w.rows("matter")) {
        const I64 mid = num(m, 0);
        const auto n = [&](const char* t) { return d(static_cast<I64>(w.of(t, mid).size())); };
        out.push_back("sides: " + n("matter_side"));
        out.push_back("rumours: " + n("matter_rumour"));
        out.push_back("actors: " + n("matter_actor"));
        out.push_back("places: " + n("matter_place"));
        out.push_back("events: " + n("matter_event"));
        out.push_back("endings: " + n("matter_ending"));
        if (mid == 1) {
            out.push_back("keys: " + n("matter_key"));
            out.push_back("great dungeons: " + d(static_cast<I64>(w.rows("matter_dungeon").size())));
        }
        out.push_back("hooks: " + n("matter_hook"));
        if (mid == 1) out.push_back("crosses: " + n("matter_link"));
    }
    return out;
}
// The same headers read from a dossier's text (18): a block starts with a line `<name>:` and holds the lines after it
// that begin with two spaces; the count is the number of those lines. (A block with no row prints its header alone:
// reading T-25.)
inline std::vector<std::string> headers_of_text(const std::string& text) {
    static const std::set<std::string> names = {"sides", "rumours", "actors", "places", "events", "endings", "keys", "great dungeons", "hooks", "crosses"};
    std::vector<std::string> out;
    std::string open;
    I64 rows = 0;
    const auto close = [&] {
        if (!open.empty()) out.push_back(open + ": " + d(rows));
        open.clear();
        rows = 0;
    };
    for (const std::string& l : split(text, '\n')) {
        if (!l.empty() && l.back() == ':' && names.count(l.substr(0, l.size() - 1U)) == 1U) {
            close();
            open = l.substr(0, l.size() - 1U);
        } else if (l.rfind("  ", 0) == 0) {
            rows += open.empty() ? 0 : 1;
        } else {
            close();
        }
    }
    close();
    return out;
}

}  // namespace p609e_f
