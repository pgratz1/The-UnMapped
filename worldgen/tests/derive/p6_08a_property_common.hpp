#pragma once

// P6-08a property tests' shared steps (docs/specs/p6-08a-creatures-of-place.md r2, 20, 23.3). Each world is generated
// once per process (p604aapi::generated caches it).
//
// Before integration the checks run on 0.56.0 worlds, which have no P6-08a table: only the absence of rows and keys is
// checked. After integration every stored row must pass the stored checks of p6_08a_checks.hpp (LD1 to LD4, CP1 to CP6
// and invariants 1 and 3 to 6 of 20), the reader must accept the world, the indexes must give the stored rows, the meta
// tunings must echo the data (13.3), every table of 0.56.0 must equal the --until plans run's (invariant 2), and a run
// with four threads must give the same bytes (invariant 7).

#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_08a_api.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/inspect/hashes.hpp"
#include "worldgen/inspect/history_report.hpp"

namespace p608aprop {

using namespace p608a_f;

inline bool new_line(const std::string& l) {
    return l.rfind("table land_mood ", 0) == 0 || l.rfind("table creature_kind ", 0) == 0 || l.rfind("table creature_rule ", 0) == 0 ||
           l.rfind("table creature_place ", 0) == 0 || l.rfind("table matter", 0) == 0;   // P6-09b: the eight matter tables
}
// [r2] 13.4, 28 point 9: the four hooks tables move with T26; the identity compares their rows of templates 1 to 25.
inline bool hook_line(const std::string& l) {
    return l.rfind("table quest_template ", 0) == 0 || l.rfind("table quest_template_param ", 0) == 0 || l.rfind("table quest_hook ", 0) == 0 ||
           l.rfind("table quest_hook_param ", 0) == 0;
}
// `hash --detail` lines of a world without `file`, `schema`, `table meta`, the four new tables and [r2] the four hooks
// tables (13.4).
inline std::vector<std::string> identity_lines(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto det = worldgen::inspect::detail_hashes(opened.value());
    REQUIRE(det.ok());
    std::istringstream in(worldgen::inspect::format_detail(worldgen::Sha256Digest{}, det.value()));
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) {
        // P6-08d (0.58.0): the five sky tables are newer than this identity and leave it too
        if (l.rfind("file ", 0) == 0 || l.rfind("schema ", 0) == 0 || l.rfind("table meta ", 0) == 0 || new_line(l) || hook_line(l) ||
            (l.rfind("table sky_", 0) == 0 || l.rfind("table structure", 0) == 0)) continue;
        out.push_back(l);
    }
    return out;
}
// The identity golden's history line: the report without its generator_version line, lines joined by LF (as the
// reference cut the CLI's output).
inline std::string history_hash(const std::string& path, worldgen::inspect::HistoryLevel level) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto text = worldgen::inspect::build_history_report(opened.value(), level);
    REQUIRE(text.ok());
    const std::string& out = text.value();
    std::string txt;
    bool first = true;
    std::size_t a = 0;
    while (true) {
        const std::size_t b = out.find('\n', a);
        const std::string l = out.substr(a, b == std::string::npos ? std::string::npos : b - a);
        if (l.find("generator_version") == std::string::npos) {
            txt += (first ? "" : "\n") + l;
            first = false;
        }
        if (b == std::string::npos) break;
        a = b + 1;
    }
    return worldgen::sha256_hex(std::string_view(txt));
}
inline std::vector<std::string> identity_case(const std::string& name, const std::string& path) {
    std::vector<std::string> got;
    for (const std::string& l : identity_lines(path)) got.push_back(name + " " + l);
    got.push_back(name + " history summary " + history_hash(path, worldgen::inspect::HistoryLevel::summary));
    got.push_back(name + " history full " + history_hash(path, worldgen::inspect::HistoryLevel::full));
    for (const std::string& l : hook_row_lines(load_world(path))) got.push_back(name + " " + l);   // [r2]
    return got;
}
inline std::vector<std::string> identity_golden(const std::string& name) {
    std::vector<std::string> out;
    for (const std::string& l : identity_golden_lines()) {
        if (l.rfind(name + " ", 0) == 0) out.push_back(l);
    }
    return out;
}

// Every check of a 0.57.0 world that needs no recomputation of the passes. `tuned` the content's tunings (13.3).
inline void check_world(const std::string& path, const worldgen::data::ContentSet& content) {
    const World w = load_world(path);
    CHECK(w.has_stage("moods"));
    CHECK(w.has_stage("creatures"));
    CHECK(w.has_stage("hooks"));
    // [r2] 3: hooks runs last
    CHECK((!w.stages.empty() && w.stages.back() == "matter"));
    CHECK(mood_value_problem(w) == "");
    CHECK(corrupt_floor_problem(w) == "");
    for (const std::string& b : invariants(w)) FAIL_CHECK(b);
    for (const std::string& b : meta_problems(w)) FAIL_CHECK(b);
    CHECK(p608aapi::index_problem(path) == "");
    // 13.3: the meta tunings echo the data
    const auto mm = p608aapi::meta_moods(path), mc = p608aapi::meta_creatures(path);
    REQUIRE(mm.has_value());
    REQUIRE(mc.has_value());
    CHECK(*mm == p608aapi::moods_tuning(content));
    CHECK(*mc == p608aapi::creatures_tuning(content));
    // 14.1, 14.2: the indexes give the stored rows
    const std::vector<MoodRow> im = p608aapi::index_moods(path);
    REQUIRE(im.size() == w.moods.size());
    for (std::size_t i = 0; i < im.size(); ++i) {
        CAPTURE(i);
        CHECK(im[i].id == w.moods[i].id);
        CHECK(im[i].source == w.moods[i].source);
        CHECK(im[i].x == w.moods[i].x);
        CHECK(im[i].radius == w.moods[i].radius);
        CHECK(im[i].to_year == w.moods[i].to_year);
    }
    std::vector<I64> foci;
    for (const MoodRow& m : w.moods) {
        if (m.source >= 13 && m.source <= 15) foci.push_back(m.id);
    }
    CHECK(p608aapi::index_foci(path) == foci);
    for (const MoodRow& m : w.moods) {
        if (m.source <= 5) CHECK(p608aapi::index_of_cause(path, m.source, m.cause) == std::vector<I64>{m.id});
    }
    // [r2] 12a: the stored T26 rows are those of the stored creature rows
    CHECK(t26_text(stored_t26(w)) == t26_text(t26_rows(w)));
    // [r2] 9: quest codes in the index are the stored ones
    {
        std::map<std::string, I64> q;
        for (const Cells& k : w.kinds) q[k[1].bytes] = k.size() > 11 ? k[11].integer : -1;
        CHECK(p608aapi::index_kind_quest(path) == q);
    }
    // at_cell at E at each row's own cell: every holding row covering it, ascending id
    for (std::size_t i = 0; i < w.moods.size(); i += 1 + w.moods.size() / 16) {
        const MoodRow& m = w.moods[i];
        std::vector<I64> want;
        for (const MoodRow& r : w.moods) {
            if (holds(r, w.E) && covers(r, m.x, m.y, w.region, w.woodland, w.n)) want.push_back(r.id);
        }
        CHECK(p608aapi::index_mood_at(path, static_cast<std::int32_t>(m.x), static_cast<std::int32_t>(m.y), w.E) == want);
    }
    const std::vector<p608aapi::Place> ip = p608aapi::index_places(path);
    REQUIRE(ip.size() == w.places.size());
    for (std::size_t i = 0; i < ip.size(); ++i) {
        for (std::size_t k = 0; k < 14; ++k) CHECK(ip[i][k] == w.places[i][k].integer);
    }
    std::vector<std::string> keys;
    for (const Cells& k : w.kinds) keys.push_back(k[1].bytes);
    CHECK(p608aapi::index_kind_keys(path) == keys);
    // occupant_of (14.2): a tenant or successor place, else the dungeon's inhabitant, else none
    for (const Cells& dg : w.dungeons) {
        const I64 site = dt::I(dg, 0);
        I64 place = 0;
        for (const Cells& p : w.places) {
            if (dt::I(p, 5) == site && (dt::I(p, 2) == 1 || dt::I(p, 2) == 2)) place = dt::I(p, 0);
        }
        const auto occ = p608aapi::index_occupant(path, site);
        if (place != 0) {
            CHECK(occ == std::make_pair(8, place));
        } else {
            CHECK(occ == std::make_pair(static_cast<int>(dt::I(dg, 2)), dt::I(dg, 2) == 0 ? I64{0} : dt::I(dg, 3)));
        }
    }
    for (const Cells& p : w.places) {
        if (dt::I(p, 5) != 0) CHECK(p608aapi::index_of_site(path, dt::I(p, 5)) == dt::I(p, 0));
    }
    // 14.3 [r2]: the why text starts with the count, holds the temper word and no tag; a floor place ends in " (floor)"
    std::map<I64, Cells> kind;
    for (const Cells& k : w.kinds) kind[dt::I(k, 0)] = k;
    for (std::size_t i = 0; i < w.places.size(); i += 1 + w.places.size() / 24) {
        const Cells& p = w.places[i];
        const std::string why = p608aapi::index_why(path, dt::I(p, 0));
        CAPTURE(why);
        // integration r2: 14.3's subject is the noun for count 1 (upper-cased), `<count> <plural>` for 2 or more
        if (dt::I(p, 10) >= 2) {
            CHECK(why.rfind(d(dt::I(p, 10)) + " ", 0) == 0);
        } else {
            CHECK((!why.empty() && why[0] >= 'A' && why[0] <= 'Z'));
        }
        CHECK(why.find("(" + temper_words()[static_cast<std::size_t>(dt::I(kind[dt::I(p, 1)], 6))] + ")") != std::string::npos);
        CHECK(why.find(" md") == std::string::npos);
        if (dt::I(p, 5) != 0) CHECK(why.find(" s" + d(dt::I(p, 5))) == std::string::npos);
        const std::string tail = " (floor).";   // integration r2: the line ends with "." (14.3)
        CHECK((dt::I(p, 13) == 1) == (why.size() >= tail.size() && why.compare(why.size() - tail.size(), tail.size(), tail) == 0));
    }
}

// Invariant 2 (13.4) [r2]: a world's lines but the new tables, the hooks tables and meta equal its --until plans run's;
// `--until moods` writes land_mood and the moods keys only, `--until creatures` the creature tables and no hooks; the
// full world's T26 rows are those of its stored creature rows (12a.1).
inline void check_until(std::uint64_t seed, std::int64_t size, const worldgen::data::ContentSet& content, const std::string& tag) {
    const std::string full = p608aapi::generated(seed, size, content, tag);
    const std::string plans = p608aapi::generated_until(seed, size, content, tag, "plans");
    const std::string moods = p608aapi::generated_until(seed, size, content, tag, "moods");
    const std::string creatures = p608aapi::generated_until(seed, size, content, tag, "creatures");
    // integration r2: `hooks` runs last (12a.1), so an `--until` run before it also leaves `chronicle` empty; the
    // comparison leaves out that fifth hooks table too.
    const auto cut = [](const std::string& path) {
        std::vector<std::string> out;
        for (const std::string& l : identity_lines(path)) {
            // P6-08d: the sky stage runs after creatures, so an --until run before it leaves the sky tables empty
            if (l.rfind("table chronicle ", 0) != 0 && l.rfind("table sky_", 0) != 0 && l.rfind("table structure", 0) != 0 && l.rfind("table matter", 0) != 0) out.push_back(l);
        }
        return out;
    };
    CHECK(cut(full) == cut(plans));
    CHECK(cut(full) == cut(moods));
    CHECK(cut(full) == cut(creatures));
    const World wp = load_world(plans), wm = load_world(moods), wc = load_world(creatures), wf = load_world(full);
    CHECK_FALSE(wp.has_stage("moods"));
    CHECK_FALSE(wp.has_stage("hooks"));
    CHECK(wp.moods.empty());
    CHECK(wp.places.empty());
    CHECK(wp.hooks.empty());
    CHECK(meta_problems(wp).empty());
    CHECK(wm.has_stage("moods"));
    CHECK_FALSE(wm.has_stage("creatures"));
    CHECK_FALSE(wm.has_stage("hooks"));
    CHECK(wm.places.empty());
    CHECK(wm.kinds.empty());
    CHECK(meta_problems(wm).empty());
    CHECK(wc.has_stage("creatures"));
    CHECK_FALSE(wc.has_stage("hooks"));
    CHECK(wc.hooks.empty());
    CHECK(meta_problems(wc).empty());
    // the moods of a --until moods world, and the creatures of a --until creatures world, are the full world's
    REQUIRE(wm.moods.size() == wf.moods.size());
    CHECK(table_lines(moods)[0] == table_lines(full)[0]);
    CHECK(table_lines(creatures) == table_lines(full));
    // 12a.1: T26 holds exactly t26_rows
    CHECK(t26_text(stored_t26(wf)) == t26_text(t26_rows(wf)));
}

}  // namespace p608aprop
