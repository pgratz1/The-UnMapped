// P6-05 land marks (docs/specs/p6-05-land-marks.md r1), 20.1 `worldgen-tests-marks`: data and `marks_radii` (8), the
// schema-24 refusal of 23 (9.1), the meta keys (9.3), the reader checks L0 to L5 on corrupt copies of a marks-small world
// through LandMarkIndex::load with the exact first error (11), LandMarkIndex's queries (10), the world report v6 (13),
// draw_land_marks on a world (14.1), the grouped form of draw_site_markers and the burial offset against the port
// (15.1, 15.2), and P6-04's audit advisory A6 (15.3).
//
// Every case here but the fixture file's needs the 0.47.0 stage; the expected values come from the port
// (p6_05_checks.hpp), which the golden test ties to the reference.

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "../db_test_support.hpp"
#include "../p3_01_history_support.hpp"
#include "../p6_06a_r2_switch.hpp"
#include "p6_05_api.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/inspect/report.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace {

namespace fs = std::filesystem;
using namespace p605_f;

std::string file_text(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}
fs::path data_root() { return history_test::source_root() / "game" / "data"; }

// A scratch copy of game/data (with the shipped derive/marks.toml at integration).
const fs::path& scratch_root() {
    static dbtest::TempDir dir("p605-data");
    static const fs::path root = [] {
        const fs::path r = dir.path() / "root";
        fs::copy(data_root(), r, fs::copy_options::recursive);
        return r;
    }();
    return root;
}
fs::path marks_file() { return scratch_root() / "derive" / "marks.toml"; }
std::string replace_line(const std::string& text, const std::string& key, const std::string& line) {
    std::istringstream in(text);
    std::string o, l;
    for (; std::getline(in, l);) {
        if (l.rfind(key + " =", 0) == 0) {
            if (!line.empty()) o += line + "\n";
        } else {
            o += l + "\n";
        }
    }
    return o;
}
std::vector<std::string> messages_with(const std::string& text) {
    const std::string saved = file_text(marks_file());
    { std::ofstream(marks_file(), std::ios::binary | std::ios::trunc) << text; }
    const auto ms = p605api::data_messages(scratch_root().string());
    { std::ofstream(marks_file(), std::ios::binary | std::ios::trunc) << saved; }
    return ms;
}
bool any_has(const std::vector<std::string>& ms, const std::string& w) {
    return std::any_of(ms.begin(), ms.end(), [&](const std::string& m) { return m.find(w) != std::string::npos; });
}
std::string all(const std::vector<std::string>& ms) {
    std::string s;
    for (const auto& m : ms) s += "\n  " + m;
    return s;
}

// --- the base world (marks-small seed 0 at 512) and its corrupt copies ----------------------------------------------------
const std::string& base_path() {
    static const std::string p = p605api::generated(0, 512, p605api::marks_small(), "small-0");
    return p;
}
const World& base() {
    static const World w = load_world(base_path());
    return w;
}
const Tuning& base_tuning() {
    static const Tuning t = p605api::marks_tuning(p605api::marks_small());
    return t;
}
std::string corrupt_of(const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("p605-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(base_path()));
    REQUIRE_MESSAGE(worldgen::db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}
// LandMarkIndex::load refuses the copy with exactly `want`, and the port's first error on the copy is `want` too.
void refused(const std::string& name, const std::string& sql, const std::string& want) {
    CAPTURE(name);
    CAPTURE(sql);
    const std::string path = corrupt_of(name, sql);
    const World w = load_world(path);
    REQUIRE(w.stored.has_value());
    CHECK(land_mark_tables_problem(w, *w.stored, base_tuning()) == want);
    CHECK(p605api::index_problem(path) == want);
}
const Row& first_where(bool (*pred)(const Row&)) {
    for (const Row& r : *base().stored) {
        if (pred(r)) return r;
    }
    FAIL("no such mark in the base world");
    throw std::logic_error("unreachable");
}
std::string upd(const Row& r, const std::string& set) { return "UPDATE land_mark SET " + set + " WHERE id = " + d(r[0]); }

}  // namespace

TEST_SUITE("derive") {

// --- 8: data -------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-05 20.4: the fixture file holds the marks-small values, which pass 8") {
    CHECK(read_tuning_file(fixture_tuning_path()) == small_tuning());
    CHECK(tuning_messages(small_tuning()).empty());
    CHECK(tuning_messages(shipped_tuning()).empty());
    CHECK(fields().size() == 35U);   // R-13: 9.3 says 29 keys; 8 lists 32 fields; P6-06a 3.2: 35
}

TEST_CASE("P6-05 8, 20.2 item 1: derive.marks bounds, marks_radii, MarksTuning{} and the id required") {
    P605_REQUIRE_INTEGRATED();
    REQUIRE(fs::exists(marks_file()));
    const std::string base_text = file_text(marks_file());
    CHECK_MESSAGE(p605api::data_messages(scratch_root().string()).empty(), all(p605api::data_messages(scratch_root().string())));
    CHECK(p605api::marks_tuning(p605api::shipped()) == shipped_tuning());
    CHECK(p605api::engine_default_tuning() == shipped_tuning());
    for (const Field& f : fields()) {
        CAPTURE(f.name);
        for (const I64 v : {f.lo - 1, f.hi + 1}) {
            const auto ms = messages_with(replace_line(base_text, f.name, f.name + " = " + d(v)));
            CHECK_MESSAGE(any_has(ms, "'derive.marks." + f.name + "' is " + d(v) + "; expected an integer from " + d(f.lo) + " to " + d(f.hi)), all(ms));
        }
        for (const I64 v : {f.lo, f.hi}) {
            Tuning t = shipped_tuning();
            t[f.name] = v;
            if (!tuning_messages(t).empty()) continue;   // a bound that breaks marks_radii is the next case's
            const auto ms = messages_with(replace_line(base_text, f.name, f.name + " = " + d(v)));
            CHECK_MESSAGE(ms.empty(), all(ms));
        }
        const auto gone = messages_with(replace_line(base_text, f.name, ""));
        CHECK_MESSAGE(any_has(gone, f.name), all(gone));
    }
    // marks_radii: each message alone, then all at once in field order joined by '; '
    std::string all_text = base_text;
    Tuning all_t = shipped_tuning();
    for (const std::string& g : groups()) {
        const I64 mx = shipped_tuning().at(g + "_max");
        Tuning t = shipped_tuning();
        t[g + "_base"] = mx + 1;
        if (mx + 1 > 64) continue;   // beyond the base bound
        const auto ms = messages_with(replace_line(base_text, g + "_base", g + "_base = " + d(mx + 1)));
        CHECK_MESSAGE(any_has(ms, marks_radii(t)), all(ms));
    }
    {
        Tuning t = shipped_tuning();
        t["blight_radius_1"] = 51;
        const auto ms = messages_with(replace_line(base_text, "blight_radius_1", "blight_radius_1 = 51"));
        CHECK_MESSAGE(any_has(ms, "blight_radius_1 51 is above blight_radius_2 50"), all(ms));
        t = shipped_tuning();
        t["blight_radius_2"] = 81;
        const auto ms2 = messages_with(replace_line(base_text, "blight_radius_2", "blight_radius_2 = 81"));
        CHECK_MESSAGE(any_has(ms2, "blight_radius_2 81 is above blight_radius_3 80"), all(ms2));
    }
    for (const std::string& g : groups()) {
        all_text = replace_line(replace_line(all_text, g + "_base", g + "_base = 64"), g + "_max", g + "_max = 1");
        all_t[g + "_base"] = 64;
        all_t[g + "_max"] = 1;
    }
    all_text = replace_line(replace_line(replace_line(all_text, "blight_radius_1", "blight_radius_1 = 100"), "blight_radius_2", "blight_radius_2 = 90"),
                            "blight_radius_3", "blight_radius_3 = 80");
    all_t["blight_radius_1"] = 100;
    all_t["blight_radius_2"] = 90;
    all_t["blight_radius_3"] = 80;
    {
        const auto ms = messages_with(all_text);
        CHECK_MESSAGE(any_has(ms, marks_radii(all_t)), all(ms));
    }
    {   // equal ends are allowed
        const auto ms = messages_with(replace_line(base_text, "battle_base", "battle_base = 12"));
        CHECK_MESSAGE(ms.empty(), all(ms));
    }
    {   // the fixed id `marks` is required
        const std::string saved = file_text(marks_file());
        fs::remove(marks_file());
        const auto ms = p605api::data_messages(scratch_root().string());
        { std::ofstream(marks_file(), std::ios::binary | std::ios::trunc) << saved; }
        CHECK_MESSAGE(any_has(ms, "marks"), all(ms));
    }
}

// --- 9: schema 24 and the meta keys -------------------------------------------------------------------------------------------

TEST_CASE("P6-05 9.1: a schema-23 copy is refused") {
    P605_REQUIRE_INTEGRATED();
    const std::string path = corrupt_of("schema23", "UPDATE meta SET value = '23' WHERE key = 'schema_version'; PRAGMA user_version = 23");
    auto r = worldgen::db::WorldReader::open(path);
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().message.find("world schema version 23, this build reads 38") != std::string::npos);
}

TEST_CASE("P6-05 9.3: the meta keys marks.<field> echo the run's tuning; a missing or non-canonical key is refused") {
    P605_REQUIRE_INTEGRATED();
    const World& w = base();
    CHECK(w.has_stage("marks"));
    CHECK(w.stages.back() == "matter");   // P6-08a 3 [r2]: hooks runs last;   // P6-07: hooks last; P6-06: the stage spellbooks follows marks
    for (const Field& f : fields()) {
        CAPTURE(f.name);
        REQUIRE(w.meta.count("marks." + f.name) == 1U);
        CHECK(w.meta.at("marks." + f.name) == d(base_tuning().at(f.name)));
    }
    std::size_t keys = 0;
    for (const auto& [k, v] : w.meta) keys += k.rfind("marks.", 0) == 0 ? 1U : 0U;
    CHECK(keys == fields().size());   // R-17: no other key
    CHECK(tuning_from_meta(w) == base_tuning());
    CHECK(p605api::engine_meta_tuning(base_path()) == base_tuning());
    for (const char* sql : {"DELETE FROM meta WHERE key = 'marks.battle_max'", "UPDATE meta SET value = '04' WHERE key = 'marks.battle_max'",
                            "UPDATE meta SET value = '+4' WHERE key = 'marks.sack_max'"}) {
        CAPTURE(sql);
        const std::string path = corrupt_of("meta", sql);
        CHECK_FALSE(p605api::index_problem(path).empty());
        CHECK_FALSE(tuning_from_meta(load_world(path)).has_value());
    }
}

// --- 11: reader checks on corrupt copies ---------------------------------------------------------------------------------------

TEST_CASE("P6-05 11, 20.2 item 5: LandMarkIndex::load gives each check's exact first error") {
    P605_REQUIRE_INTEGRATED();
    const World& w = base();
    REQUIRE(w.stored.has_value());
    REQUIRE(w.stored->size() >= 3U);
    CHECK(land_mark_tables_problem(w, *w.stored, base_tuning()).empty());
    CHECK(p605api::index_problem(base_path()).empty());
    const Row& m1 = w.stored->front();
    // L0
    refused("L0-stages", "UPDATE meta SET value = replace(value, ',marks', '') WHERE key = 'stages'", "land_mark: rows in a world without marks");
    // L1
    refused("L1", "UPDATE land_mark SET id = id + 1000 WHERE id = (SELECT MAX(id) FROM land_mark)",
            "land_mark: m" + d(static_cast<I64>(w.stored->size()) + 1000) + " is out of place");
    // L2
    refused("L2-kind", upd(m1, "kind = 9"), "land_mark: m1 has a bad value");
    refused("L2-radius", upd(m1, "radius = 129"), "land_mark: m1 has a bad value");
    refused("L2-strength", upd(m1, "strength = -1"), "land_mark: m1 has a bad value");
    refused("L2-x", upd(m1, "x = " + d(w.N)), "land_mark: m1 has a bad value");
    refused("L2-region", upd(m1, "region = " + d(w.rseed.rbegin()->first + 1)), "land_mark: m1 has a bad value");
    // L3: an unknown event, a wrong year, a mark kind with a disallowed event
    refused("L3-event", upd(m1, "event = " + d(w.events.rbegin()->first + 1)), "land_mark: m1 does not fit e" + d(w.events.rbegin()->first + 1));
    refused("L3-year", upd(m1, "year = year + 1"), "land_mark: m1 does not fit e" + d(m1[7]));
    const Row& bf = first_where([](const Row& r) { return r[1] == 1; });
    refused("L3-kind", upd(bf, "kind = 2"), "land_mark: m" + d(bf[0]) + " does not fit e" + d(bf[7]));
    // L4: a point mark of radius 0
    const Row& pt = first_where([](const Row& r) { return r[5] > 0; });
    refused("L4-radius0", upd(pt, "radius = 0"), "land_mark: m" + d(pt[0]) + " has a bad place");
    // L5: a wrong radius under the meta tuning; a missing row; two rows swapped
    const Row& rr = first_where([](const Row& r) { return r[5] > 0 && r[5] < MARK_RADIUS_MAX; });
    refused("L5-radius", upd(rr, "radius = radius + 1"), "land_mark: m" + d(rr[0]) + " has bad values");
    {   // the meta tuning, not the shipped one, decides: a radius right under the shipped values is wrong here
        const std::string path = corrupt_of("L5-meta", "UPDATE meta SET value = '12' WHERE key = 'marks.battle_max'");
        const World cw = load_world(path);
        const auto mt = tuning_from_meta(cw);
        REQUIRE(mt.has_value());
        CHECK(p605api::index_problem(path) == land_mark_tables_problem(cw, *cw.stored, *mt));
    }
    {
        const Row& last = w.stored->back();
        const Derived dd = derive(w, base_tuning());
        const Intent& li = dd.intents.back();
        const std::string want = "land_mark: " + subject(last[1], last[7], li.key, event_kind(w, last[7])) + " has 0 marks of kind " + d(last[1]);
        refused("L5-missing", "DELETE FROM land_mark WHERE id = " + d(last[0]), want);
    }
    {
        std::size_t i = 0;
        while (i + 1 < w.stored->size() && std::equal((*w.stored)[i].begin() + 1, (*w.stored)[i].end(), (*w.stored)[i + 1].begin() + 1)) ++i;
        const Row& a = (*w.stored)[i];
        const Row& b = (*w.stored)[i + 1];
        const auto set = [](const Row& r) {
            return "kind = " + d(r[1]) + ", region = " + d(r[2]) + ", x = " + d(r[3]) + ", y = " + d(r[4]) + ", radius = " + d(r[5]) + ", year = " +
                   d(r[6]) + ", event = " + d(r[7]) + ", strength = " + d(r[8]);
        };
        refused("L5-swap", upd(a, set(b)) + "; " + upd(b, set(a)), "land_mark: rows out of order at m" + d(a[0]));
    }
    // L0, second message: rows in a world with no history
    {
        const std::string path = corrupt_of("L0-history", "DELETE FROM phase");
        CHECK_FALSE(p605api::index_problem(path).empty());   // the history reader or L0 refuses it first (no exact text)
    }
}

// --- 10: LandMarkIndex ---------------------------------------------------------------------------------------------------------

TEST_CASE("P6-05 10: LandMarkIndex rows, sources and queries are the port's") {
    P605_REQUIRE_INTEGRATED();
    const World& w = base();
    const Derived dd = derive(w, base_tuning());
    REQUIRE(dd.fatal.empty());
    CHECK(p605api::index_has_marks(base_path()));
    const auto rows = p605api::index_rows(base_path());
    REQUIRE(rows.size() == dd.rows.size());
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto& r = rows[i];
        CHECK(Row{r.id, r.kind, r.region, r.x, r.y, r.radius, r.year, r.event, r.strength} == dd.rows[i]);
        CHECK(r.source == dd.intents[i].source);
    }
    for (const I64 y : {I64{0}, w.E / 2, w.E}) {
        std::vector<I64> want;
        for (const Row& m : dd.rows) {
            if (m[6] <= y) want.push_back(m[0]);
        }
        CHECK(p605api::index_in_year(base_path(), y) == want);
    }
    std::set<I64> evs, regs;
    for (const Row& m : dd.rows) {
        evs.insert(m[7]);
        if (m[5] == 0) regs.insert(m[2]);
    }
    for (const I64 e : evs) {
        std::vector<I64> want;
        for (const Row& m : dd.rows) {
            if (m[7] == e) want.push_back(m[0]);
        }
        CHECK(p605api::index_of_event(base_path(), e) == want);
    }
    CHECK(p605api::index_of_event(base_path(), 0).empty());
    for (const auto& [rid, seed] : w.rseed) {
        std::vector<I64> want;
        for (const Row& m : dd.rows) {
            if (m[5] == 0 && m[2] == rid) want.push_back(m[0]);
        }
        CHECK(p605api::index_of_region(base_path(), rid) == want);
    }
    // at_cell on the centre of every mark and a sample of cells, at E and mid-history
    std::set<I64> cells;
    for (const Row& m : dd.rows) cells.insert(m[4] * w.N + m[3]);
    for (I64 c = 0; c < w.N * w.N; c += 997) cells.insert(c);
    for (const I64 c : cells) {
        for (const I64 y : {w.E / 2, w.E}) {
            std::vector<I64> want;
            for (const Row& m : dd.rows) {
                if (m[6] <= y && mark_covers(m, c % w.N, c / w.N, w.region, w.N)) want.push_back(m[0]);
            }
            CHECK(p605api::index_at_cell(base_path(), static_cast<std::int32_t>(c), y) == want);
        }
    }
    for (int k = 1; k <= 8; ++k) CHECK(p605api::word_kind(k) == kind_words()[sz(k)]);
    for (int s = 1; s <= 15; ++s) CHECK(p605api::word_source(s) == source_words()[sz(s)]);
}

TEST_CASE("P6-05 10: a world run --until sites has an empty land_mark and loads without history checks") {
    P605_REQUIRE_INTEGRATED();
    const std::string p = p605api::generated_until(0, 512, p605api::marks_small(), "small-0-sites", "sites");
    const World w = load_world(p);
    CHECK_FALSE(w.has_stage("marks"));
    REQUIRE(w.stored.has_value());
    CHECK(w.stored->empty());
    CHECK(p605api::index_problem(p).empty());
    CHECK_FALSE(p605api::index_has_marks(p));
}

// --- 13: the world report v6 ---------------------------------------------------------------------------------------------------

TEST_CASE("P6-05 13, 20.2 item 6: report v6's [land_marks] block is the port's, after [derived_sites]; absent under --until sites") {
    P605_REQUIRE_INTEGRATED();
    const auto report_of = [](const std::string& path) {
        auto r = worldgen::db::WorldReader::open(path);
        REQUIRE(r.ok());
        auto t = worldgen::inspect::build_report(r.value());
        REQUIRE(t.ok());
        return t.value();
    };
    const std::string full = report_of(base_path());
    CHECK(full.rfind(std::string(p605api::REPORT_HEADER_NOW) + "\n", 0) == 0);
    const std::size_t sites = full.find("\n[derived_sites]\n");
    const std::size_t at = full.find("\n[land_marks]\n");
    REQUIRE(sites != std::string::npos);
    REQUIRE(at != std::string::npos);
    CHECK(sites < at);
    const World& w = base();
    std::string want;
    for (const std::string& l : land_mark_lines(w, *w.stored, base_tuning())) want += l + "\n";
    CHECK(full.substr(at + 1, want.size()) == want);
    const std::string r = report_of(p605api::generated_until(0, 512, p605api::marks_small(), "small-0-sites", "sites"));
    CHECK(r.rfind(std::string(p605api::REPORT_HEADER_NOW) + "\n", 0) == 0);
    CHECK(r.find("[land_marks]") == std::string::npos);
    CHECK(r.find("\n[derived_sites]\n") != std::string::npos);
}

// --- 14.1: draw_land_marks on a world -------------------------------------------------------------------------------------------

TEST_CASE("P6-05 14.1, 20.2 item 7: draw_land_marks on a world equals the port's drawing; off draws nothing; scale 2") {
    P605_REQUIRE_INTEGRATED();
    P606A_REQUIRE_R2();   // the port draws by P6-06a r2 15.1
    const World& w = base();
    for (const I64 y : {w.E / 3, w.E}) {
        for (const I64 k : {I64{1}, I64{2}}) {
            CAPTURE(y);
            CAPTURE(k);
            std::vector<U8> port(sz(3 * w.N * k * w.N * k), 90), eng = port;
            draw_land_marks(port, w.N, w.N, k, *w.stored, w.region, y);
            REQUIRE(p605api::engine_draw_world(eng, base_path(), k, y, true));
            CHECK(sha(eng) == sha(port));
        }
    }
    std::vector<U8> off(sz(3 * w.N * w.N), 90);
    const std::vector<U8> blank = off;
    REQUIRE(p605api::engine_draw_world(off, base_path(), 1, w.E, false));
    CHECK(off == blank);
}

// --- 15.1, 15.2: the grouped form and the burial offset on the port's canvases ------------------------------------------------------

TEST_CASE("P6-05 15.1, 15.2, 20.2 item 7: site_groups and the grouped drawing equal the port's; the burial offset; constants") {
    P605_REQUIRE_INTEGRATED();
    CHECK(p605api::engine_constant("MARK_RADIUS_MAX") == MARK_RADIUS_MAX);
    CHECK(p605api::engine_constant("SITE_GROUP_RADIUS") == SITE_GROUP_RADIUS);
    CHECK(p605api::engine_constant("SITE_GROUP_MIN") == SITE_GROUP_MIN);
    CHECK(p605api::engine_constant("BURIAL_CLEAR") == BURIAL_CLEAR);
    CHECK(p605api::engine_constant("OLD_RUIN_YEARS") == OLD_RUIN_YEARS);
    // rows without a burial settlement (R-16): the burial ground is covered by engine_burial_offset below
    std::vector<GRow> rows;
    for (const GRow& r : gr_rows()) {
        if (!r.burial) rows.push_back(r);
    }
    for (const I64 y : gr_years()) {
        CAPTURE(y);
        const auto eg = p605api::engine_site_groups(rows, GR_W, y, true, true);
        const auto pg = site_groups(rows, y);
        REQUIRE(eg.size() == pg.size());
        for (std::size_t i = 0; i < eg.size(); ++i) {
            CHECK(eg[i].seed == pg[i].seed);
            CHECK(eg[i].cx == pg[i].cx);
            CHECK(eg[i].cy == pg[i].cy);
            CHECK(eg[i].members == pg[i].members);
        }
        for (const bool grouped : {true, false}) {
            std::vector<U8> port(sz(3 * GR_W * GR_H), 0), eng = port;
            draw_site_markers_grouped(port, GR_W, GR_H, 1, rows, y, true, true, grouped);
            REQUIRE(p605api::engine_draw_sites(eng, GR_W, GR_H, 1, rows, y, true, true, grouped));
            CHECK(sha(eng) == sha(port));
        }
    }
    const I64 C = BURIAL_CLEAR;
    for (const auto& tomb : std::vector<std::pair<I64, I64>>{{50, 50}, {51, 50}, {50, 51}, {51, 51}, {50 + C - 1, 50}, {50 - C + 1, 52}, {50 + C, 50},
                                                             {50 + C, 50 + C}, {53, 47}, {49, 52}}) {
        CHECK(p605api::engine_burial_offset(tomb, {50, 50}) == burial_glyph_offset(tomb, {50, 50}));
    }
}

// --- 15.3: P6-04's audit advisory A6 --------------------------------------------------------------------------------------------

TEST_CASE("P6-05 15.3, 20.2 item 9: SiteIndex::from_rows with burial tombs out of order gives the same index") {
    P605_REQUIRE_INTEGRATED();
    std::vector<worldgen::inspect::SiteRow> rows;
    const auto tomb = [](I64 id, I64 x, I64 settlement, I64 oy) {
        worldgen::inspect::SiteRow r{};
        r.id = id;
        r.kind = 13;
        r.x = x;
        r.y = 5;
        r.settlement = settlement;
        r.origin_year = oy;
        return r;
    };
    rows = {tomb(1, 5, 3, 10), tomb(2, 5, 3, 20), tomb(3, 9, 4, 30), tomb(4, 5, 3, 40), tomb(5, 12, 2, 50)};
    std::vector<worldgen::inspect::SiteRow> rev(rows.rbegin(), rows.rend());
    const auto a = worldgen::inspect::SiteIndex::from_rows(rows, {}, {}, 16);
    const auto b = worldgen::inspect::SiteIndex::from_rows(rev, {}, {}, 16);
    for (I64 id = 1; id <= 5; ++id) CHECK(a.burial_settlement(id) == b.burial_settlement(id));
    // Integration: tombs_at is not compared on the reversed input, since from_rows takes its rows "in id order"
    // (site_index.hpp; row() searches them), which A6 does not change; burial_settlement is the A6 seam.
    CHECK(a.tombs_at(5 * 16 + 5, 100) == std::vector<std::int64_t>{1, 2, 4});
}

}  // TEST_SUITE
