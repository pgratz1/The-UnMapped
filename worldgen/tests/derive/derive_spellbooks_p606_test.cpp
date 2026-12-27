// P6-06 spellbooks (docs/specs/p6-06-spellbooks.md r1) 16.1 items 1, 5 (the world with no book), 7 and 8, CTest entry
// `worldgen-tests-spellbooks`: the data of derive.spellbooks (bounds, SpellbooksTuning{} equal to the shipped file, the
// id required), schema 26 and its refusal of 25, the eight meta keys, the reader checks SP0 to SP8 on corrupt copies
// with their exact first errors (the golden's `reader` lines, from the reference's reader), world report v8's
// [spellbooks] block, SpellbookIndex's accessors and words, and `from_rows`.
//
// Every case but the first needs generator 0.49.0 and UNMAPPED_P606_API (p6_06_api.hpp); before integration each
// returns with a MESSAGE. The base world is spellbooks-small seed 1 at 512 (written, tomb, guild, lore-temple and
// plundered copies; the golden's `reader_base`).

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "../db_test_support.hpp"
#include "../p3_01_history_support.hpp"
#include "p6_06_api.hpp"
#include "worldgen/db/testing.hpp"

namespace {

namespace fs = std::filesystem;
using p606_f::d;
using p606_f::I64;

// --- data ----------------------------------------------------------------------------------------------------------------
const fs::path& scratch_root() {
    static dbtest::TempDir dir("p606-data");
    static const fs::path root = [] {
        const fs::path r = dir.path() / "root";
        fs::copy(history_test::source_root() / "game" / "data", r, fs::copy_options::recursive);
        return r;
    }();
    return root;
}
fs::path tuning_file() { return scratch_root() / "derive" / "spellbooks.toml"; }
std::string file_text(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}
std::vector<std::string> messages_with(const std::string& text) {
    const std::string saved = file_text(tuning_file());
    { std::ofstream(tuning_file(), std::ios::binary | std::ios::trunc) << text; }
    const auto ms = p606api::data_messages(scratch_root().string());
    { std::ofstream(tuning_file(), std::ios::binary | std::ios::trunc) << saved; }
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
std::string bound_message(const p606_f::Field& f, I64 v) {   // 7: "Loader messages as P6-04 10"
    return "'derive.spellbooks." + std::string(f.name) + "' is " + d(v) + "; expected an integer from " + d(f.lo) + " to " + d(f.hi);
}

// --- the base world and its corrupt copies ---------------------------------------------------------------------------------
const std::string& base_path() {
    static const std::string p = p606api::generated(1, 512, p606api::spellbooks_small(), "small-1");
    return p;
}
std::string corrupt_of(const std::string& from, const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("p606-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(from));
    REQUIRE_MESSAGE(worldgen::db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}

}  // namespace

TEST_SUITE("spellbooks") {

TEST_CASE("P6-06 7: the shipped file and the fixture hold the six fields in order with the spec's values") {
    const auto shipped = p606_f::read_tuning_file(p606_f::shipped_tuning_path());
    const auto fixture = p606_f::read_tuning_file(p606_f::fixture_tuning_path());
    REQUIRE(shipped.size() == p606_f::fields().size());
    REQUIRE(fixture.size() == p606_f::fields().size());
    for (std::size_t k = 0; k < shipped.size(); ++k) {
        CAPTURE(k);
        CHECK(shipped[k].first == p606_f::fields()[k].name);
        CHECK(shipped[k].second == p606_f::fields()[k].shipped);
        CHECK(fixture[k].first == p606_f::fields()[k].name);
        CHECK(fixture[k].second == 1);   // 16.3: all switches 1
    }
    // 7: every root with the kind `derive` carries a copy
    for (const char* root : {"worldgen/tests/data/geo", "worldgen/tests/data/geo-small", "worldgen/tests/data/routes", "worldgen/tests/data/sites",
                             "worldgen/tests/data/marks", "worldgen/tests/data/prizes"}) {
        CAPTURE(root);
        CHECK(p606_f::read_tuning_file(p606_f::source_path(std::string(root) + "/derive/spellbooks.toml")) == shipped);
    }
}

TEST_CASE("P6-06 7, 16.1 item 1: bounds, SpellbooksTuning{} equal to the shipped file, the id required") {
    P606_REQUIRE_INTEGRATED();
    CHECK(p606api::spellbooks_tuning(p606api::shipped()) == p606_f::shipped_tuning());
    CHECK(p606api::engine_default_tuning() == p606_f::shipped_tuning());
    std::vector<std::string> names;
    for (const auto& f : p606_f::fields()) names.emplace_back(f.name);
    CHECK(p606api::engine_fields() == names);
    CHECK(p606api::data_messages(scratch_root().string()).empty());
    const std::string text = file_text(tuning_file());
    for (const p606_f::Field& f : p606_f::fields()) {
        CAPTURE(f.name);
        for (const I64 v : {f.lo - 1, f.hi + 1}) CHECK(any_has(messages_with(with_value(text, f.name, v)), bound_message(f, v)));
        CHECK(messages_with(with_value(text, f.name, f.lo)).empty());
        CHECK(messages_with(with_value(text, f.name, f.hi)).empty());
    }
    // the id is required: no file at all
    fs::remove(tuning_file());
    const auto ms = p606api::data_messages(scratch_root().string());
    { std::ofstream(tuning_file(), std::ios::binary | std::ios::trunc) << text; }
    CHECK(any_has(ms, "spellbooks"));
}

TEST_CASE("P6-06 8.1, 8.3: schema 26, the eight meta keys in key order, a schema-25 copy refused") {
    P606_REQUIRE_INTEGRATED();
    const p606_f::WorldRows w = p606_f::read_world(base_path());
    CHECK(w.meta.at("schema_version") == d(p606_f::SCHEMA + 12)); /* P6-09e: schema 38 */ /* P6-09a (L-A2): schema 36 */   // P6-08d schema 34; P6-08 schema 30; P6-07 schema 28; P6-06a 2.7: schema 27 (the ferry code)
    CHECK(w.has_stage(p606_f::STAGE));
    CHECK(w.stages.back() == "matter");   // P6-08a 3 [r2]: hooks runs last;   // P6-07: hooks follows spellbooks   // 3: STAGE_NAMES gains it last
    REQUIRE(w.sb.has_value());
    const p606_f::Tuning t = p606_f::shipped_tuning();
    for (const std::string& k : p606_f::meta_keys()) CHECK_MESSAGE(w.meta.count(k) == 1U, k);
    for (const p606_f::Field& f : p606_f::fields()) CHECK(w.meta.at("spellbooks." + std::string(f.name)) == d(t.at(f.name)));
    I64 n = 0;
    for (const auto& [k, v] : w.meta) n += k.rfind("spellbooks.", 0) == 0 ? 1 : 0;
    CHECK(n == 8);
    CHECK(p606api::index_problem(base_path()).empty());
    const std::string old = corrupt_of(base_path(), "schema25", "UPDATE meta SET value = '25' WHERE key = 'schema_version'; PRAGMA user_version = 25");
    if (auto r = worldgen::db::WorldReader::open(old); r.ok()) CHECK_FALSE(p606api::index_problem(old).empty());
}

TEST_CASE("P6-06 10: SP0 to SP8 on corrupt copies of the base world, each with its exact first error") {
    P606_REQUIRE_INTEGRATED();
    REQUIRE(p606api::index_problem(base_path()).empty());
    // the golden's rows of the base world are the stored rows (otherwise the SQL below names other rows)
    const p606_f::WorldRows w = p606_f::read_world(base_path());
    REQUIRE(w.sb.has_value());
    REQUIRE(p606_f::spellbook_hash(base_path()) == p606_f::golden_value("case " + p606_f::golden_value("reader_base ") + " table spellbook "));
    for (const p606_f::Corruption& c : p606_f::corruptions()) {
        CAPTURE(c.name);
        CAPTURE(c.sql);
        if (c.name == "SP0") continue;   // below, on a --until marks world (16.1 item 7)
        const std::string got = p606api::index_problem(corrupt_of(base_path(), c.name, c.sql));
        if (c.prefix()) {
            CHECK_MESSAGE(got.rfind(c.message, 0) == 0, "got '" << got << "', want a message starting '" << c.message << "'");
        } else {
            CHECK(got == c.message);
        }
    }
}

TEST_CASE("P6-06 3, 10 SP0: --until marks leaves the table empty; a row there is refused") {
    P606_REQUIRE_INTEGRATED();
    const std::string marks = p606api::generated_until(1, 512, p606api::spellbooks_small(), "small-1-marks", "marks");
    const p606_f::WorldRows w = p606_f::read_world(marks);
    CHECK_FALSE(w.has_stage(p606_f::STAGE));
    REQUIRE(w.sb.has_value());
    CHECK(w.sb->empty());
    for (const std::string& k : p606_f::meta_keys()) CHECK(w.meta.count(k) == 0U);
    CHECK(p606api::index_problem(marks).empty());
    CHECK_FALSE(p606api::index_ran(marks));
    const std::string bad = corrupt_of(marks, "sp0", "INSERT INTO spellbook VALUES (1, 1, 1, 1, 1, 0, 0, 1)");
    CHECK(p606api::index_problem(bad) == "spellbook: rows in a world without spellbooks");
    // the report has no [spellbooks] block without the stage
    CHECK(p606_f::report_block(p606_f::report_of(marks), "spellbooks").empty());
}

TEST_CASE("P6-06 11: world report v8 and its [spellbooks] block, after [land_marks]") {
    P606_REQUIRE_INTEGRATED();
    const std::string rep = p606_f::report_of(base_path());
    CHECK(rep.rfind("# worldgen report v23", 0) == 0);   // P6-06a 2.8: the current header (p606_f::REPORT_HEADER is the spec's v8)
    const auto at_marks = rep.find("\n[land_marks]\n");
    const auto at_books = rep.find("\n[spellbooks]\n");
    REQUIRE(at_marks != std::string::npos);
    REQUIRE(at_books != std::string::npos);
    CHECK(at_marks < at_books);
    const p606_f::WorldRows w = p606_f::read_world(base_path());
    CHECK(p606_f::report_block(rep, "spellbooks") == p606_f::block_of(w));
    const auto sec = p606api::section_text(base_path());
    REQUIRE(sec.has_value());
    std::string want;
    for (const std::string& l : p606_f::block_of(w)) want += l + "\n";
    CHECK(*sec == want);   // reading SB-T9: the section is the block's lines, each ended by LF
}

TEST_CASE("P6-06 4.5, 16.1 item 5: a world whose history wrote no book has no row and prints books = 0") {
    P606_REQUIRE_INTEGRATED();
    // shipped seed 8 at 512 writes no book at 0.48.0 (the reference's census of the input worlds); 56 and 124 at 1024
    // are the default worlds without a book (the slow suite takes 56)
    const std::string path = p606api::generated(8, 512, p606api::shipped(), "shipped-8-512");
    const p606_f::WorldRows w = p606_f::read_world(path);
    REQUIRE(w.books.empty());
    REQUIRE(w.sb.has_value());
    CHECK(w.sb->empty());
    CHECK(w.meta.at(p606_f::META_LOST) == "0");
    CHECK(w.meta.at(p606_f::META_REMNANTS) == "0");
    const auto block = p606_f::report_block(p606_f::report_of(path), "spellbooks");
    REQUIRE(block.size() == 9U);
    CHECK(block[1] == "books = 0");
    CHECK(block[2] == "copies = 0");
    CHECK(block[5] == "copies_per_book = 0/0");
    CHECK(block[8] == "most_at_one_site = 0");
    CHECK(p606api::index_problem(path).empty());
}

TEST_CASE("P6-06 9: SpellbookIndex accessors, words and from_rows") {
    P606_REQUIRE_INTEGRATED();
    for (int k = 0; k <= 6; ++k) CHECK(p606api::word_place(k) == p606_f::place_words()[static_cast<std::size_t>(k)]);
    for (int k = 0; k <= 4; ++k) CHECK(p606api::word_state(k) == p606_f::state_words()[static_cast<std::size_t>(k)]);
    const p606_f::WorldRows w = p606_f::read_world(base_path());
    REQUIRE(w.sb.has_value());
    const auto& rows = *w.sb;
    CHECK(p606api::index_rows(base_path()) == rows);
    CHECK(p606api::index_ran(base_path()));
    std::map<I64, std::vector<I64>> of_book, at_site, at_settlement;
    for (const p606_f::CRow& r : rows) {
        of_book[r[1]].push_back(r[0]);
        if (r[4] != 0) at_site[r[4]].push_back(r[0]);
        if (r[4] == 0) at_settlement[r[5]].push_back(r[0]);   // 9: site-0 rows (plundered) by their settlement
    }
    for (const auto& [b, ids] : of_book) CHECK(p606api::index_of_book(base_path(), b) == ids);
    for (const auto& [s, ids] : at_site) CHECK(p606api::index_at_site(base_path(), s) == ids);
    for (const auto& [s, ids] : at_settlement) CHECK(p606api::index_at_settlement(base_path(), s) == ids);
    CHECK_FALSE(at_settlement.empty());   // the base world holds plundered copies
    CHECK(p606api::index_of_book(base_path(), 999999).empty());
    CHECK(p606api::index_at_site(base_path(), 999999).empty());
    CHECK(p606api::index_at_settlement(base_path(), 999999).empty());
    for (const auto& [b, ids] : of_book) CHECK(p606api::index_from_rows_of_book(rows, b) == ids);
    CHECK(p606api::index_from_rows_of_book({}, 1).empty());
}

}  // TEST_SUITE
