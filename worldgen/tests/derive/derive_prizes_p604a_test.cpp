// P6-04a dungeon prizes (docs/specs/p6-04a-dungeon-prizes.md r1) 20.1 `worldgen-tests-prizes` and 20.2 items 1 and 9:
// the data of derive.prizes (bounds, PrizesTuning{} equal to the shipped file, the id required), the schema S+1 refusal
// of S, the reader checks P1, P2, P5 and the amended S1 and S4 on corrupt copies (exact messages of 14), the meta key
// (12.3), the report v7 (15), the words and accessors of SiteIndex (13) and glyph 33 (16).
//
// Every case needs generator 0.48.0 and UNMAPPED_P604A_API (p6_04a_api.hpp); before integration each returns with a
// MESSAGE. The base world is prizes-small seed 1 at 512 (a den, a denned relic, lesser items and caches).

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "../db_test_support.hpp"
#include "../p3_01_history_support.hpp"
#include "p6_04a_api.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/inspect/report.hpp"

namespace {

namespace fs = std::filesystem;
using p604a_f::d;
using p604a_f::I64;

// --- data ----------------------------------------------------------------------------------------------------------------
const fs::path& scratch_root() {
    static dbtest::TempDir dir("p604a-data");
    static const fs::path root = [] {
        const fs::path r = dir.path() / "root";
        fs::copy(history_test::source_root() / "game" / "data", r, fs::copy_options::recursive);
        return r;
    }();
    return root;
}
fs::path prizes_file() { return scratch_root() / "derive" / "prizes.toml"; }
std::string file_text(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}
std::vector<std::string> messages_with(const std::string& text) {
    const std::string saved = file_text(prizes_file());
    { std::ofstream(prizes_file(), std::ios::binary | std::ios::trunc) << text; }
    const auto ms = p604api::data_messages(scratch_root().string());
    { std::ofstream(prizes_file(), std::ios::binary | std::ios::trunc) << saved; }
    return ms;
}
std::string with_value(const std::string& text, const std::string& key, I64 v) {
    std::istringstream in(text);
    std::string o;
    for (std::string l; std::getline(in, l);) o += (l.rfind(key + " =", 0) == 0 ? key + " = " + d(v) : l) + "\n";
    return o;
}
bool any_has(const std::vector<std::string>& ms, const std::string& w) {
    return std::any_of(ms.begin(), ms.end(), [&](const std::string& m) { return m.find(w) != std::string::npos; });
}

// --- the base world and its corrupt copies ---------------------------------------------------------------------------------
const std::string& base_path() {
    static const std::string p = p604aapi::generated(1, 512, p604aapi::prizes_small(), "small-1");
    return p;
}
std::string corrupt_of(const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("p604a-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(base_path()));
    REQUIRE_MESSAGE(worldgen::db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}
void refused(const std::string& name, const std::string& sql, const std::string& want) {
    CAPTURE(name);
    CAPTURE(sql);
    CHECK(p604api::index_problem(corrupt_of(name, sql)) == want);
}

}  // namespace

TEST_SUITE("prizes") {

TEST_CASE("P6-04a 10, 20.2 item 1: bounds, PrizesTuning{} equal to the shipped file, the id required") {
    P604A_REQUIRE_R2();   // round 2 changed the shipped file (five values, two new fields; audit A1)
    CHECK(p604aapi::prizes_tuning(p604aapi::shipped()) == p604a_f::shipped_tuning());
    CHECK(p604aapi::engine_default_tuning() == p604a_f::shipped_tuning());
    CHECK(p604api::data_messages(scratch_root().string()).empty());
    const std::string text = file_text(prizes_file());
    for (const p604a_f::Field& f : p604a_f::fields()) {
        CAPTURE(f.name);
        for (const I64 v : {f.lo - 1, f.hi + 1}) CHECK(any_has(messages_with(with_value(text, f.name, v)), p604a_f::bound_message(f, v)));
        CHECK(messages_with(with_value(text, f.name, f.lo)).empty());
        CHECK(messages_with(with_value(text, f.name, f.hi)).empty());
    }
    // the id is required: no file at all
    const std::string saved = text;
    fs::remove(prizes_file());
    const auto ms = p604api::data_messages(scratch_root().string());
    { std::ofstream(prizes_file(), std::ios::binary | std::ios::trunc) << saved; }
    CHECK(any_has(ms, "prizes"));
}

TEST_CASE("P6-04a round 2: lure_neighbours and floor_item are optional (absent = 0, the earlier rule)") {
    P604A_REQUIRE_R2();
    const std::string text = file_text(prizes_file());
    std::istringstream in(text);
    std::string without;
    for (std::string l; std::getline(in, l);) {
        if (l.rfind("lure_neighbours =", 0) == 0 || l.rfind("floor_", 0) == 0) continue;   // floor_item and the ten floor fields of P6-07b
        without += l + "\n";
    }
    CHECK(without != text);
    CHECK(messages_with(without).empty());
    // the prizes-small fixture holds neither: its worlds record both as 0
    const p604a_f::WorldRows w = p604a_f::read_world(base_path());
    CHECK(w.meta.at("prizes.lure_neighbours") == "0");
    CHECK(w.meta.at("prizes.floor_item") == "0");
    CHECK(w.meta.at(p604a_f::META_FLOOR_APPLIED) == "0");
}

TEST_CASE("P6-04a round 2: the 36 prizes.* meta keys, and the reader check on prizes.floor_applied") {
    P604A_REQUIRE_R2();
    const p604a_f::WorldRows w = p604a_f::read_world(base_path());
    const p604a_f::Tuning t = p604a_f::with_absent(p604a_f::read_tuning_file(p604a_f::fixture_tuning_path()));
    I64 n = 0;
    for (const auto& [k, v] : w.meta) n += k.rfind("prizes.", 0) == 0 ? 1 : 0;
    CHECK(n == p604a_f::META_PRIZES);
    for (const p604a_f::Field& f : p604a_f::fields()) {
        CAPTURE(f.name);
        const std::string key = "prizes." + std::string(f.name);
        REQUIRE(w.meta.count(key) == 1U);
        CHECK(w.meta.at(key) == d(t.at(f.name)));
    }
    CHECK(p604api::index_problem(base_path()).empty());
    // floor_applied 1 without floor_item 1, or not 0 or 1, is refused
    CHECK_FALSE(p604api::index_problem(corrupt_of("floor-applied", "UPDATE meta SET value = '1' WHERE key = 'prizes.floor_applied'")).empty());
    CHECK_FALSE(p604api::index_problem(corrupt_of("floor-applied-2", "UPDATE meta SET value = '2' WHERE key = 'prizes.floor_applied'")).empty());
    CHECK_FALSE(p604api::index_problem(corrupt_of("floor-applied-gone", "DELETE FROM meta WHERE key = 'prizes.floor_applied'")).empty());
}

TEST_CASE("P6-04a round 2 (L-P11): lure_neighbours 0 on shipped 0 at 512 keeps every carried relic in its own region") {
    P604A_REQUIRE_R2();
    const auto content = p604aapi::with_prizes(p604aapi::shipped(), {{"lure_neighbours", 0}});
    const std::string path = p604aapi::generated(0, 512, content, "shipped-0-own");
    const p604a_f::WorldRows w = p604a_f::read_world(path);
    CHECK(w.meta.at("prizes.lure_neighbours") == "0");
    p604a_f::Tuning t = p604a_f::shipped_tuning();
    t["lure_neighbours"] = 0;
    for (const auto& b : p604a_f::stored_problems(w, t)) FAIL_CHECK(b);
    CHECK(p604api::index_problem(path).empty());
}

TEST_CASE("P6-04a 12.1, 12.3: schema 25, the empty table without sites, the meta key and its refusal") {
    P604A_REQUIRE_INTEGRATED();
    const p604a_f::WorldRows w = p604a_f::read_world(base_path());
    CHECK(w.meta.at("schema_version") == d(p604a_f::SCHEMA));   // P6-06a 2.7: schema 27 (the spec's 25 + spellbook, P6-06 8.1, + the ferry code)
    CHECK(w.meta.at(p604a_f::META_DEN) == "0");
    // a schema-24 copy is refused
    const std::string old = corrupt_of("schema24", "UPDATE meta SET value = '24' WHERE key = 'schema_version'");
    if (auto r = worldgen::db::WorldReader::open(old); r.ok()) CHECK_FALSE(p604api::index_problem(old).empty());
    // the meta key missing or not canonical
    CHECK_FALSE(p604api::index_problem(corrupt_of("meta-gone", "DELETE FROM meta WHERE key = 'sites.den_fallbacks'")).empty());
    CHECK_FALSE(p604api::index_problem(corrupt_of("meta-bad", "UPDATE meta SET value = '00' WHERE key = 'sites.den_fallbacks'")).empty());
    // --until routes: the table exists and is empty
    const std::string routes = p604aapi::generated_until(1, 512, p604aapi::prizes_small(), "small-1-routes", "routes");
    const p604a_f::WorldRows r = p604a_f::read_world(routes);
    REQUIRE(r.pz.has_value());
    CHECK(r.pz->empty());
    CHECK(p604api::index_problem(routes).empty());
    // rows in a world without sites
    const std::string bad = routes + ".rows.db";
    dbtest::write_file(bad, dbtest::read_file(routes));
    REQUIRE(worldgen::db::testing::execute_on_file(bad, "INSERT INTO dungeon_prize VALUES (1, 1, 2, 0, 1, 0, 1, 0, 0, 0)").ok());
    CHECK(p604api::index_problem(bad) == "dungeon_prize: rows in a world without sites");
}

TEST_CASE("P6-04a 14: P1, P2 and P5 and the amended S1 and S4 on corrupt copies, each with its exact first error") {
    P604A_REQUIRE_INTEGRATED();
    const p604a_f::WorldRows w = p604a_f::read_world(base_path());
    REQUIRE(w.pz.has_value());
    REQUIRE_FALSE(w.pz->empty());
    CHECK(p604api::index_problem(base_path()).empty());
    // P1: a quality out of range on the first row
    const auto& p1 = w.pz->front();
    refused("P1-quality", "UPDATE dungeon_prize SET quality = 9 WHERE id = 1", "dungeon_prize: p1 is out of place");
    refused("P1-site", "UPDATE dungeon_prize SET site = 999999 WHERE id = " + d(w.pz->back()[0]),
            "dungeon_prize: p" + d(w.pz->back()[0]) + " is out of place");
    (void)p1;
    // P2: a qualifying artifact moved off its row (ascending artifact id: the original is named first, 0 times).
    // Integration (L-P7): a laid row (subkind 1) may hold an artifact that does not qualify, so take a carried or
    // denned one (subkinds 2 and 3 always qualify).
    const auto art = std::find_if(w.pz->begin(), w.pz->end(), [](const p604a_f::PRow& p) { return p[2] == 1 && p[3] != 1; });
    if (art != w.pz->end()) {
        refused("P2", "UPDATE dungeon_prize SET ref = 9999999 WHERE id = " + d((*art)[0]), "dungeon_prize: artifact a" + d((*art)[4]) + " is a prize 0 times");
    } else {
        MESSAGE("the base world holds no artifact prize: P2 not run");
    }
    // P5: a lesser goal that names another row
    const auto g = std::find_if(w.dg.begin(), w.dg.end(), [](const p604a_f::GRow& r) { return r[4] == 5 || r[4] == 6; });
    REQUIRE(g != w.dg.end());
    refused("P5", "UPDATE dungeon SET goal = goal + 1000 WHERE site = " + d((*g)[0]), "dungeon: s" + d((*g)[0]) + " has a bad lesser goal");
    // S1: a den below a kind 11 to 15 id
    const auto den = std::find_if(w.ds.begin(), w.ds.end(), [](const p604a_f::DRow& r) { return r[1] == p604a_f::SITE_DEN; });
    REQUIRE(den != w.ds.end());
    const I64 first = w.ds.front()[0];
    // Integration: the first row that breaks "every den after every kind 11 to 15 id" is the kind 11 to 15 row after
    // the den (the reference's S1 and the engine's agree).
    REQUIRE(w.ds.size() >= 2U);
    REQUIRE(w.ds[1][1] != p604a_f::SITE_DEN);
    refused("S1", "UPDATE derived_site SET kind = 16 WHERE id = " + d(first), "derived_site: s" + d(first + 1) + " is out of place");
    // S4: a den moved off its region
    I64 off = -1;
    for (I64 c = 0; c < w.N * w.N && off < 0; ++c) {
        if (w.region[static_cast<std::size_t>(c)] != (*den)[2] && w.water[static_cast<std::size_t>(c)] == 0) off = c;
    }
    REQUIRE(off >= 0);
    refused("S4", "UPDATE derived_site SET x = " + d(off % w.N) + ", y = " + d(off / w.N) + " WHERE id = " + d((*den)[0]),
            "derived_site: s" + d((*den)[0]) + " has a bad place");
}

TEST_CASE("P6-04a 15: report v7 and the new [derived_sites] lines in order") {
    P604A_REQUIRE_INTEGRATED();
    auto opened = worldgen::db::WorldReader::open(base_path());
    REQUIRE(opened.ok());
    const auto rep = worldgen::inspect::build_report(opened.value());
    REQUIRE(rep.ok());
    const std::string& t = rep.value();
    CHECK(t.rfind("# worldgen report v15", 0) == 0);   // P6-06 11: the current header (p604a_f::REPORT_HEADER is the spec's v7)
    std::size_t at = t.find("dungeon_levels_p50 = ");
    REQUIRE(at != std::string::npos);
    std::vector<std::string> keys = {"dens = ", "lost_artifacts = ", "fallen_temples = ", "prizes = ", "prizes_by_kind = ", "prize_items_by_class = ",
                                     "prize_items_by_quality = ", "prize_caches_by_kind = ", "prize_cache_worth = ", "dungeons_with_prize = ", "event_site_rows = "};
    if (p604aapi::r2_live()) keys.insert(keys.end() - 1, {"floor_item = ", "findable_prizes = ", "floor_findables = "});   // round 2 (L-P10), reading R2-3
    for (const std::string& k : keys) {
        CAPTURE(k);
        const std::size_t n = t.find(std::string("\n") + k, at);
        CHECK(n != std::string::npos);
        if (n != std::string::npos) at = n + 1;
    }
    // eight inhabitant counts and seven goal counts
    const auto count_of = [&](const std::string& key) {
        const std::size_t s = t.find("\n" + key + " = ");
        REQUIRE(s != std::string::npos);
        const std::string line = t.substr(s + 1, t.find('\n', s + 1) - s - 1);
        return std::count(line.begin(), line.end(), '/') + 1;
    };
    CHECK(count_of("dungeon_inhabitants") == 8);
    CHECK(count_of("dungeon_goals") == 7);
}

TEST_CASE("P6-04a 13: words, SiteIndex accessors and both from_rows overloads") {
    P604A_REQUIRE_INTEGRATED();
    CHECK(p604aapi::word_prize_kind(1) == "artifact");
    CHECK(p604aapi::word_prize_kind(2) == "hoard");
    CHECK(p604aapi::word_prize_kind(3) == "item");
    CHECK(p604aapi::word_prize_kind(4) == "cache");
    const std::vector<std::string> cls = {"arms", "armour", "regalia", "relic", "staff"};
    for (int c = 1; c <= 5; ++c) CHECK(p604aapi::word_item_class(c) == cls[static_cast<std::size_t>(c - 1)]);
    const std::vector<std::string> q = {"", "fine", "rare", "masterwork"};
    for (int k = 0; k <= 3; ++k) CHECK(p604aapi::word_quality(k) == q[static_cast<std::size_t>(k)]);
    const std::vector<std::string> ca = {"coin", "jewels", "plate", "ore", "offerings"};
    for (int k = 1; k <= 5; ++k) CHECK(p604aapi::word_cache(k) == ca[static_cast<std::size_t>(k - 1)]);
    CHECK(p604api::word_inhabitant(6) == "beasts");
    CHECK(p604api::word_inhabitant(7) == "drawn");
    CHECK(p604api::word_goal(5) == "item");
    CHECK(p604api::word_goal(6) == "cache");
    CHECK(p604api::word_site_kind(16) == "den");
    // accessors on the base world against its stored rows
    const p604a_f::WorldRows w = p604a_f::read_world(base_path());
    REQUIRE(w.pz.has_value());
    CHECK(p604aapi::index_prizes(base_path()) == *w.pz);
    for (const auto& p : *w.pz) {
        CHECK(p604aapi::index_prize(base_path(), p[0]) == std::optional<p604a_f::PRow>(p));
        if (p[2] == 1) CHECK(p604aapi::index_dungeon_of_artifact(base_path(), p[4]) == p[1]);
    }
    CHECK_FALSE(p604aapi::index_prize(base_path(), static_cast<I64>(w.pz->size()) + 1).has_value());
    CHECK(p604aapi::index_dungeon_of_artifact(base_path(), 9999999) == 0);
    for (const auto& g : w.dg) {
        std::vector<I64> ids;
        for (const auto& p : *w.pz) {
            if (p[1] == g[0]) ids.push_back(p[0]);
        }
        CHECK(p604aapi::index_prizes_of(base_path(), g[0]) == ids);
    }
    // from_rows: the new overload keeps the rank order per site, the old one holds no prizes
    const std::vector<p604a_f::PRow> rows = {{1, 5, 1, 1, 7, 0, 0, 0, 0, 3}, {2, 5, 2, 0, 2, 0, 40, 0, 0, 4}, {3, 6, 4, 1, 0, 0, 10, 1, 0, 5}};
    CHECK(p604aapi::index_from_rows_prizes(rows, 5) == std::vector<I64>{1, 2});
    CHECK(p604aapi::index_from_rows_prizes(rows, 6) == std::vector<I64>{3});
    CHECK(p604aapi::index_from_rows_prizes(rows, 7).empty());
    CHECK(p604aapi::index_from_rows_old_prizes() == 0U);
}

TEST_CASE("P6-04a 16: glyph 33 is the library's") {
    P604A_REQUIRE_INTEGRATED();
    CHECK(p604aapi::engine_glyph_den() == p604a_f::den_rows());
}

}  // TEST_SUITE
