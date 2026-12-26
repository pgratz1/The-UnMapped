#pragma once

// P6-06 spellbooks (docs/specs/p6-06-spellbooks.md r1): the test side that needs no new library API (namespace
// p606_f): the spec's constants, codes, fields and meta keys, the golden readers (p6-06-spellbooks.txt,
// p6-06-identity.txt, grids.txt), a reader of a world's stored rows through the generic table reader, the invariants of
// 13 that a stored world shows (2 to 6), the [spellbooks] block recomputed from stored rows (11) and the identity lines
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
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_03_checks.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/inspect/hashes.hpp"
#include "worldgen/inspect/history_report.hpp"
#include "worldgen/inspect/report.hpp"

namespace p606_f {

using I64 = std::int64_t;
inline std::string d(I64 v) { return std::to_string(v); }

// --- the spec's values --------------------------------------------------------------------------------------------------
inline constexpr const char* VERSION = "0.49.0";
inline constexpr I64 SCHEMA = 26;
inline constexpr const char* REPORT_HEADER = "# worldgen report v8";
inline constexpr I64 STREAMS = 165;          // 15: no stream added
inline constexpr I64 EMPTY_WORLD_PAGES = 63;   // 8.1 (the stage as built, schema 26; the golden holds it)
inline constexpr I64 DDL_STATEMENTS = 49;     // 8.1
inline constexpr const char* STAGE = "spellbooks";
inline constexpr I64 STAGE_INDEX = 12;        // 3: the twelfth stage, last
inline constexpr const char* META_LOST = "spellbooks.lost";
inline constexpr const char* META_REMNANTS = "spellbooks.remnants";
inline constexpr int PLACE_WRITTEN = 1, PLACE_TOMB = 2, PLACE_GUILD = 3, PLACE_LORE_TEMPLE = 4, PLACE_SANCTUM = 5, PLACE_REMNANT = 6;
inline constexpr int COPY_KEPT = 1, COPY_LEFT = 2, COPY_PLUNDERED = 3, COPY_ENTOMBED = 4;
inline const std::vector<std::string>& place_words() {   // 9: copy_place_word(0..6)
    static const std::vector<std::string> w = {"", "written", "tomb", "guild", "lore temple", "sanctum", "remnant"};
    return w;
}
inline const std::vector<std::string>& state_words() {   // 9: copy_state_word(0..4)
    static const std::vector<std::string> w = {"", "kept", "left", "plundered", "entombed"};
    return w;
}

struct Field {
    const char* name;
    I64 lo, hi, shipped;
};
inline const std::vector<Field>& fields() {   // 7, in file order
    static const std::vector<Field> f = {{"tomb_copy", 0, 1, 1}, {"guild_copy", 0, 1, 1}, {"lore_temple_copy", 0, 1, 1},
                                         {"sanctum_copy", 0, 1, 1}, {"plunder", 0, 1, 1},   {"remnant", 0, 1, 1}};
    return f;
}
using Tuning = std::map<std::string, I64>;
inline Tuning shipped_tuning() {
    Tuning t;
    for (const Field& f : fields()) t[f.name] = f.shipped;
    return t;
}
inline std::vector<std::string> meta_keys() {   // 8.3: in key order
    std::vector<std::string> k = {META_LOST, META_REMNANTS};
    for (const Field& f : fields()) k.push_back("spellbooks." + std::string(f.name));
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
    static const std::vector<std::string> g = file_lines(source_path("worldgen/tests/golden/p6-06-spellbooks.txt"));
    return g;
}
inline const std::vector<std::string>& identity_golden() {
    static const std::vector<std::string> g = file_lines(source_path("worldgen/tests/golden/p6-06-identity.txt"));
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
inline std::string fixture_tuning_path() { return source_path("worldgen/tests/data/spellbooks/derive/spellbooks.toml"); }
inline std::string shipped_tuning_path() { return source_path("game/data/derive/spellbooks.toml"); }
// `name = value` lines of [derive.spellbooks] in a tuning file, in file order.
inline std::vector<std::pair<std::string, I64>> read_tuning_file(const std::string& path) {
    std::vector<std::pair<std::string, I64>> t;
    bool in_table = false;
    for (const std::string& l : file_lines(path)) {
        if (l.rfind("[", 0) == 0) {
            in_table = l == "[derive.spellbooks]";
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

// --- the grids (worldgen/tests/data/spellbooks/grids.txt) --------------------------------------------------------------------
inline std::vector<std::string> grid_names() {
    std::vector<std::string> out;
    for (const std::string& l : file_lines(source_path("worldgen/tests/data/spellbooks/grids.txt"))) {
        const auto t = tokens(l.substr(0, l.find('#')));
        if (!t.empty() && t[0] == "grid") out.push_back(t.at(1));
    }
    return out;
}
// The hand-worked `expect` lines of each grid, in file order.
inline std::map<std::string, std::vector<std::string>> grid_expects() {
    std::map<std::string, std::vector<std::string>> out;
    std::string cur;
    for (const std::string& l : file_lines(source_path("worldgen/tests/data/spellbooks/grids.txt"))) {
        const auto t = tokens(l.substr(0, l.find('#')));
        if (t.empty()) continue;
        if (t[0] == "grid") {
            cur = t.at(1);
            out[cur];
        } else if (t[0] == "expect") {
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

// --- a world's stored rows -------------------------------------------------------------------------------------------------
using CRow = std::array<I64, 8>;   // id, book, place, state, site, settlement, from_site, event
struct Book {
    I64 id, author, site, year, event;
};
struct WorldRows {
    std::map<std::string, std::string> meta;
    std::vector<std::string> stages;
    std::map<std::string, I64> kind_of;               // event kind key -> id
    std::map<I64, I64> event_kind;                     // event -> kind
    std::vector<Book> books;
    std::map<I64, I64> death_event;                    // figure -> death_event
    std::map<I64, std::pair<I64, bool>> sites;         // site: settlement, open at E
    std::map<I64, std::pair<I64, I64>> dsites;         // derived_site: kind, settlement
    std::map<I64, bool> settlement_standing;
    std::map<I64, std::pair<I64, bool>> civs;          // capital, live (ended_year NULL)
    std::map<I64, std::pair<I64, I64>> dungeons;       // site -> goal_type, goal
    std::optional<std::vector<CRow>> sb;               // the stored spellbook rows (nullopt: no table)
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
    for (const auto& c : dt::rows(r, "event_kind")) w.kind_of[c[1].bytes] = I(c, 0);
    for (const auto& c : dt::rows(r, "event")) w.event_kind[I(c, 0)] = I(c, 3);
    for (const auto& c : dt::rows(r, "book")) w.books.push_back({I(c, 0), I(c, 2), I(c, 3), I(c, 4), I(c, 5)});
    for (const auto& c : dt::rows(r, "figure")) w.death_event[I(c, 0)] = I(c, 11);
    for (const auto& c : dt::rows(r, "site")) w.sites[I(c, 0)] = {I(c, 6), !dt::On(c, 11).has_value()};
    for (const auto& c : dt::rows(r, "settlement")) w.settlement_standing[I(c, 0)] = !dt::On(c, 12).has_value();
    for (const auto& c : dt::rows(r, "civilization")) w.civs[I(c, 0)] = {I(c, 5), !dt::On(c, 8).has_value()};
    if (dt::has_table(r, "derived_site")) {
        for (const auto& c : dt::rows(r, "derived_site")) w.dsites[I(c, 0)] = {I(c, 1), I(c, 5)};
        for (const auto& c : dt::rows(r, "dungeon")) w.dungeons[I(c, 0)] = {I(c, 4), I(c, 5)};
    }
    if (dt::has_table(r, "spellbook")) {
        std::vector<CRow> v;
        for (const auto& c : dt::rows(r, "spellbook")) v.push_back({I(c, 0), I(c, 1), I(c, 2), I(c, 3), I(c, 4), I(c, 5), I(c, 6), I(c, 7)});
        w.sb = std::move(v);
    }
    return w;
}

// --- the [spellbooks] block of 11, from stored rows ----------------------------------------------------------------------------
inline I64 p50(std::vector<I64> xs) {   // P6-04's percentile: element (n - 1) * 50 / 100 of the ascending list
    if (xs.empty()) return 0;
    std::sort(xs.begin(), xs.end());
    return xs[(xs.size() - 1) * 50 / 100];
}
inline std::vector<std::string> block_of(const WorldRows& w) {
    const std::vector<CRow> rows = w.sb.value_or(std::vector<CRow>{});
    std::map<I64, I64> per;
    for (const Book& b : w.books) per[b.id] = 0;
    std::array<I64, 7> place{};
    std::array<I64, 5> state{};
    std::map<I64, I64> at;
    for (const CRow& r : rows) {
        ++per[r[1]];
        if (r[2] >= 1 && r[2] <= 6) ++place[static_cast<std::size_t>(r[2])];
        if (r[3] >= 1 && r[3] <= 4) ++state[static_cast<std::size_t>(r[3])];
        if (r[4] != 0) ++at[r[4]];   // SB-T6: a plundered row (site 0) lies at no site
    }
    std::vector<I64> counts;
    I64 one = 0, mx = 0, most = 0;
    for (const auto& [b, n] : per) {
        counts.push_back(n);
        one += n == 1 ? 1 : 0;
        mx = std::max(mx, n);
    }
    for (const auto& [s, n] : at) most = std::max(most, n);
    return {"[spellbooks]",
            "books = " + d(static_cast<I64>(w.books.size())),
            "copies = " + d(static_cast<I64>(rows.size())),
            "copies_by_place = " + d(place[1]) + "/" + d(place[2]) + "/" + d(place[3]) + "/" + d(place[4]) + "/" + d(place[5]) + "/" + d(place[6]),
            "copies_by_state = " + d(state[1]) + "/" + d(state[2]) + "/" + d(state[3]) + "/" + d(state[4]),
            "copies_per_book = " + d(p50(counts)) + "/" + d(mx),
            "books_with_one_copy = " + d(one),
            "lost = " + (w.meta.count(META_LOST) != 0U ? w.meta.at(META_LOST) : std::string("?")),
            "most_at_one_site = " + d(most)};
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
inline std::string report_of(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    const auto rep = worldgen::inspect::build_report(opened.value());
    REQUIRE_MESSAGE(rep.ok(), "build_report of " << path);
    return rep.value();
}

// --- invariants of 13 on stored rows (2 to 6; 4 and 5 as far as the stored rows show them) -------------------------------------
inline std::vector<std::string> stored_problems(const WorldRows& w, const Tuning& t) {
    std::vector<std::string> bad;
    if (!w.sb) return {"no spellbook table"};
    const std::vector<CRow>& rows = *w.sb;
    std::map<I64, const Book*> books;
    for (const Book& b : w.books) books[b.id] = &b;
    // 6: ranges and order
    std::set<std::array<I64, 3>> uniq;
    for (std::size_t k = 0; k < rows.size(); ++k) {
        const CRow& r = rows[k];
        if (r[0] != static_cast<I64>(k) + 1) bad.push_back("6: ids not contiguous at c" + d(r[0]));
        if (k > 0) {
            const CRow& p = rows[k - 1];
            if (std::make_tuple(p[1], p[2], p[4], p[5]) >= std::make_tuple(r[1], r[2], r[4], r[5])) bad.push_back("6: c" + d(r[0]) + " out of order");
        }
        if (!uniq.insert({r[1], r[4], r[5]}).second) bad.push_back("6: (book, site, settlement) repeated at c" + d(r[0]));
        if (r[2] < 1 || r[2] > 6 || r[3] < 1 || r[3] > 4) bad.push_back("6: c" + d(r[0]) + " codes");
        if (books.count(r[1]) == 0U) bad.push_back("6: c" + d(r[0]) + " names no book");
    }
    // 2: every book has a copy
    if (t.at("remnant") == 1) {
        std::set<I64> have;
        for (const CRow& r : rows) have.insert(r[1]);
        for (const Book& b : w.books) {
            if (have.count(b.id) == 0U) bad.push_back("2: b" + d(b.id) + " has no copy");
        }
    }
    // 3: tomb agreement (SP6 and 4.1); with tomb_copy 0 the dungeon side is not required (reading SB-T8)
    if (t.at("tomb_copy") == 1) {
        for (const auto& [s, g] : w.dungeons) {
            if (g.first != 3) continue;
            I64 n = 0;
            for (const CRow& r : rows) n += (r[1] == g.second && r[4] == s && r[2] == PLACE_TOMB) ? 1 : 0;
            if (n != 1) bad.push_back("3: the tomb s" + d(s) + " with book goal b" + d(g.second) + " holds " + d(n) + " place-2 rows");
        }
    }
    for (const CRow& r : rows) {
        if (r[2] != PLACE_TOMB) continue;
        const auto it = w.dungeons.find(r[4]);
        if (it != w.dungeons.end() && it->second.first == 3 && it->second.second != r[1]) bad.push_back("3: c" + d(r[0]) + " at a tomb whose goal is another book");
        if (w.dsites.count(r[4]) == 0U || w.dsites.at(r[4]).first != 13) bad.push_back("3: c" + d(r[0]) + " place 2 not at a tomb");
    }
    // 4: traceable
    for (const CRow& r : rows) {
        if (books.count(r[1]) == 0U) continue;
        const Book& b = *books.at(r[1]);
        const I64 k = w.event_kind.count(r[7]) != 0U ? w.event_kind.at(r[7]) : -1;
        bool ok = false;
        if (r[3] == COPY_PLUNDERED) {
            ok = k == w.kind("sacked");
        } else if (r[2] == PLACE_WRITTEN || r[2] == PLACE_REMNANT) {
            ok = k == w.kind("book_written") && (r[2] == PLACE_WRITTEN || r[7] == b.event);
        } else if (r[2] == PLACE_TOMB) {
            ok = w.death_event.count(b.author) != 0U && r[7] == w.death_event.at(b.author);
        } else if (r[2] == PLACE_GUILD) {
            ok = k == w.kind("guild_founded") || k == w.kind("chapter_opened");
        } else if (r[2] == PLACE_LORE_TEMPLE) {
            ok = k == w.kind("cult_adopted") || k == w.kind("faith_changed");
        } else if (r[2] == PLACE_SANCTUM) {
            ok = k == w.kind("cult_suppressed") || k == w.kind("cult_uncovered");
        }
        if (!ok) bad.push_back("4: c" + d(r[0]) + " event e" + d(r[7]) + " of kind " + d(k));
    }
    // 5: states; SP4's shape
    for (const CRow& r : rows) {
        const bool site0 = r[4] == 0;
        if ((r[3] == COPY_PLUNDERED) != (site0 && r[6] != 0)) bad.push_back("5: c" + d(r[0]) + " state 3 iff site 0 and from_site");
        if ((r[3] == COPY_ENTOMBED) != (r[2] == PLACE_TOMB)) bad.push_back("5: c" + d(r[0]) + " entombed iff place 2");
        if (r[2] == PLACE_REMNANT && (r[3] != COPY_LEFT || books.count(r[1]) == 0U || r[4] != books.at(r[1])->site)) bad.push_back("5: c" + d(r[0]) + " remnant");
        if (r[3] == COPY_KEPT) {
            const bool open = w.dsites.count(r[4]) != 0U || (w.sites.count(r[4]) != 0U && w.sites.at(r[4]).second);
            const bool town = r[5] == 0 || (w.settlement_standing.count(r[5]) != 0U && w.settlement_standing.at(r[5]));
            if (!open || !town) bad.push_back("5: c" + d(r[0]) + " kept at a closed site or in a fallen town");
        }
        if (r[3] == COPY_PLUNDERED) {
            bool capital = false;
            for (const auto& [c, v] : w.civs) capital = capital || (v.first == r[5] && v.second);
            if (!capital || w.settlement_standing.count(r[5]) == 0U || !w.settlement_standing.at(r[5])) bad.push_back("5: c" + d(r[0]) + " plundered off a standing capital");
        }
        if (r[3] != COPY_PLUNDERED && r[4] != 0 && w.sites.count(r[4]) != 0U && w.sites.at(r[4]).first != r[5]) bad.push_back("5: c" + d(r[0]) + " settlement is not its site's");
    }
    // 8.3: the meta keys
    for (const std::string& k : meta_keys()) {
        if (w.meta.count(k) == 0U) bad.push_back("8.3: meta " + k + " missing");
    }
    I64 remnants = 0;
    for (const CRow& r : rows) remnants += r[2] == PLACE_REMNANT ? 1 : 0;
    if (w.meta.count(META_REMNANTS) != 0U && w.meta.at(META_REMNANTS) != d(remnants)) bad.push_back("8.3: spellbooks.remnants");
    for (const Field& f : fields()) {
        const std::string k = "spellbooks." + std::string(f.name);
        if (w.meta.count(k) != 0U && w.meta.at(k) != d(t.at(f.name))) bad.push_back("8.3: " + k + " is not the tuning's");
    }
    return bad;
}

// --- invariant 1: the identity lines (16.4) ------------------------------------------------------------------------------------
inline std::vector<std::string> identity_lines(const std::string& name, const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto det = worldgen::inspect::detail_hashes(opened.value());
    REQUIRE(det.ok());
    std::istringstream in(worldgen::inspect::format_detail(worldgen::Sha256Digest{}, det.value()));
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) {
        // P6-09b (0.62.0): the stage matter runs last, so the eight matter tables are left out with the other later stages' tables
        if (l.rfind("file ", 0) == 0 || l.rfind("schema ", 0) == 0 || l.rfind("table meta ", 0) == 0 || l.rfind("table layer ", 0) == 0 || l.rfind("table rock_district ", 0) == 0 || l.rfind("table plan_kit ", 0) == 0 || l.rfind("table plan_part ", 0) == 0 || l.rfind("table land_mood ", 0) == 0 || l.rfind("table creature_kind ", 0) == 0 || l.rfind("table creature_rule ", 0) == 0 || (l.rfind("table creature_place ", 0) == 0 || (l.rfind("table sky_", 0) == 0 || l.rfind("table structure", 0) == 0)) || l.rfind("table site_plan ", 0) == 0 || (l.rfind("layer rock_district ", 0) == 0 || l.rfind("table matter", 0) == 0) || l.rfind("table spellbook ", 0) == 0 || l.rfind("table chronicle ", 0) == 0 || l.rfind("table quest_", 0) == 0) continue;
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
    for (const char* blk : {"routes", "derived_sites", "land_marks"}) {
        std::string text;
        for (const std::string& l : report_block(rep, blk)) text += l + "\n";
        out.push_back(name + " block " + blk + " " + worldgen::sha256_hex(std::string_view(text)));
    }
    return out;
}

// The `hash --detail` digest of the stored spellbook table (nullopt when the table is absent).
inline std::optional<std::string> spellbook_hash(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto det = worldgen::inspect::detail_hashes(opened.value());
    REQUIRE(det.ok());
    for (const auto& h : det.value().tables) {
        if (h.name == "spellbook") return worldgen::to_hex(h.digest);
    }
    return std::nullopt;
}

// The reader corruptions of the golden (`reader <name> | <sql> | <message>`).
struct Corruption {
    std::string name, sql, message;
    [[nodiscard]] bool prefix() const { return name.rfind("SP1", 0) == 0; }   // 10: `meta: <key> ...`
};
inline std::vector<Corruption> corruptions() {
    std::vector<Corruption> out;
    for (const std::string& l : with_prefix(golden(), "reader ")) {
        const auto a = l.find(" | ");
        const auto b = l.find(" | ", a + 3);
        REQUIRE(a != std::string::npos);
        REQUIRE(b != std::string::npos);
        out.push_back({l.substr(7, a - 7), l.substr(a + 3, b - a - 3), l.substr(b + 3)});
    }
    return out;
}

}  // namespace p606_f
