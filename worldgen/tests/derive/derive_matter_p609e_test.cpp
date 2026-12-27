// P6-09e matter, sides and choice (docs/specs/p6-09e-matter-sides.md r2), 24 `worldgen-tests-matter-sides`: the data and
// tuning of 14 (fifteen kinds, forty-seven fields, the `endings_max` load check), schema 38 with its twelve tables and
// their codes (15), the reader checks GM9 and GM10 and the widened GM1 to GM8 on corrupt copies of the golden's reader
// base (16), the lines the world report v23 adds to [great_matter] and the dossier's new blocks (18).
//
// Written in part 1 with no build; compiled and run in part 2 (docs/reviews/p6-09e-tests-notes.md). The first three
// cases need no stage (the golden against the spec's constants); the rest start with P609E_REQUIRE_INTEGRATED().

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "../db_test_support.hpp"
#include "p6_09e_api.hpp"
#include "worldgen/db/testing.hpp"

namespace {

using namespace p609e_f;

std::string all(const std::vector<std::string>& ms) {
    std::string s;
    for (const auto& m : ms) s += "\n  " + m;
    return s;
}
const std::string& base_path() {
    static const std::string p = p609eapi::shipped_world(0, 512);
    return p;
}
// A copy of the reader base with the case's SQL applied. A case may hold several statements separated by "; ".
std::string copy_of(const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("p609e-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(base_path()));
    std::size_t a = 0;
    while (a < sql.size()) {
        const std::size_t b = sql.find("; ", a);
        const std::string one = sql.substr(a, b == std::string::npos ? std::string::npos : b - a);
        REQUIRE_MESSAGE(worldgen::db::testing::execute_on_file(path, one).ok(), "SQL rejected: " << one);
        if (b == std::string::npos) break;
        a = b + 2;
    }
    return path;
}

}  // namespace

TEST_SUITE("matter-sides") {

TEST_CASE("P6-09e 14, 15: the golden holds the spec's constants") {
    CHECK(golden_value("constant version ") == VERSION);
    CHECK(golden_value("constant schema ") == d(SCHEMA));
    CHECK(golden_value("constant report_header ") == REPORT_HEADER);
    CHECK(golden_value("constant kinds ") == d(KIND_COUNT));
    CHECK(with_prefix(golden(), "kind ").size() == static_cast<std::size_t>(KIND_COUNT));
    CHECK(with_prefix(golden(), "field ").size() == FIELD_COUNT);
    CHECK(with_prefix(golden(), "meta_key ").size() == META_KEY_COUNT);
    CHECK(golden_value("constant counts ") == d(static_cast<I64>(COUNT_COUNT)));
    std::string names;
    for (const auto& [name, columns] : tables()) names += (names.empty() ? "" : " ") + name;
    CHECK(golden_value("tables ") == names);
    for (const auto& [name, columns] : tables()) {
        const auto g = with_prefix(golden(), "columns " + name + " ");
        if (!g.empty()) CHECK_MESSAGE(tokens(g[0]).size() == columns + 2U, name);   // the four new tables
    }
    // 4: the two new kinds are regular, numbers 14 and 15; the floor kinds keep 12 and 13. The bases are the calibrated
    // ones (docs/reviews/p6-09e-calibration.md section 1, lead ruling L-E20)
    CHECK(with_prefix(golden(), "kind 14 realm_besieged floor_only 0 base 540 ").size() == 1U);
    CHECK(with_prefix(golden(), "kind 15 old_enmity floor_only 0 base 100 ").size() == 1U);
    CHECK(with_prefix(golden(), "kind 12 great_delve floor_only 1 ").size() == 1U);
    CHECK(with_prefix(golden(), "kind 13 elder_seat floor_only 1 ").size() == 1U);
    // 14.2: the sixteen appended fields, in order, with their shipped values; keys_bound_max is 4
    const std::vector<std::string> added = {"deaths_div 1 100000 20",        "deaths_cap 0 5000 200",        "recent_window_years 1 12000 600",
                                            "recent_cap 0 5000 150",          "sides_margin 0 10000 400",     "besieged_window_years 1 12000 150",
                                            "besieged_min_lost 1 1000 3",     "besieged_permille 1 1000 500", "enmity_min_wars 1 100 4",
                                            "blight_after_years 0 12000 50",  "orders_max 0 16 3",            "keepers_max 0 16 4",
                                            "sides_max 2 8 4",                "endings_max 2 8 4",            "dark_reach_cells 0 4096 96",
                                            "rumours_per_side 0 3 2"};
    const auto fields = with_prefix(golden(), "field ");
    REQUIRE(fields.size() == FIELD_COUNT);
    for (std::size_t k = 0; k < added.size(); ++k) CHECK(fields[31U + k] == "field " + added[k]);
    CHECK(tokens(with_prefix(golden(), "field keys_bound_max ").at(0)).at(4) == "4");
}

TEST_CASE("P6-09e 9.4: MATTER_OPPOSED in the golden is the spec's table, and symmetric") {
    std::set<std::string> gold;
    for (const std::string& l : with_prefix(golden(), "opposed ")) gold.insert(l.substr(8));
    std::set<std::string> want;
    for (I64 a = 1; a <= 12; ++a) {
        for (I64 b = a; b <= 12; ++b) {
            CHECK(opposed_wants(a, b) == opposed_wants(b, a));
            if (opposed_wants(a, b)) want.insert(d(a) + " " + d(b));
        }
    }
    CHECK(gold == want);
    CHECK(want.size() == 23U);   // twenty pairs and recover, restore, possess against themselves
    // the four unleash pairs; unleash against reopen and against keep is not opposed; reconcile opposes nothing
    for (const I64 w : {WANT_DESTROY, WANT_KEEP_SEALED, WANT_RECOVER, WANT_RESTORE}) CHECK(opposed_wants(WANT_UNLEASH, w));
    CHECK_FALSE(opposed_wants(WANT_UNLEASH, WANT_REOPEN));
    CHECK_FALSE(opposed_wants(WANT_UNLEASH, WANT_KEEP));
    CHECK_FALSE(opposed_wants(WANT_UNLEASH, WANT_UNLEASH));
    for (I64 w = 1; w <= 12; ++w) CHECK_FALSE(opposed_wants(WANT_RECONCILE, w));
}

TEST_CASE("P6-09e 16, 24: the golden's reader cases cover GM9, GM10 and the corruptions the spec lists") {
    const auto cases = reader_cases();
    std::set<std::string> names;
    for (const ReaderCase& c : cases) names.insert(c.name);
    for (const char* n : {"GM9-endings", "GM9-side-ending", "GM9-toward", "GM9-voice", "GM9-lead", "GM9-link", "GM10-ruined", "GM10-repeat",
                          "GM10-no-opener", "GM10-pointer", "GM10-place", "GM10-second-dark", "GM10-good-god", "GM10-want-12"}) {
        CHECK_MESSAGE(names.count(n) == 1U, n);
    }
    for (const ReaderCase& c : cases) {
        if (c.name.rfind("GM9", 0) == 0) CHECK_MESSAGE(c.message.find(" breaks the sides") != std::string::npos, c.name);
        if (c.name.rfind("GM10", 0) == 0) {
            CHECK_MESSAGE((c.message == "matter_rumour: m1 breaks the rumours" || c.message == "matter_side: m1 breaks the dark side"), c.name);
        }
    }
}

TEST_CASE("P6-09e 14: the engine's kinds, fields, counts, words and MATTER_OPPOSED are the golden's") {
    P609E_REQUIRE_INTEGRATED();
    for (const auto& [name, value] : p609eapi::engine_counts()) CHECK_MESSAGE(golden_value("constant " + name + " ") == d(value), name);
    std::vector<std::string> fields, kinds, opposed;
    for (const std::string& l : with_prefix(golden(), "field ")) fields.push_back(l.substr(6));
    for (const std::string& l : with_prefix(golden(), "kind ")) kinds.push_back(l.substr(5));
    for (const std::string& l : with_prefix(golden(), "opposed ")) opposed.push_back(l.substr(8));
    CHECK(p609eapi::engine_fields() == fields);
    CHECK(p609eapi::engine_kind_data(p609eapi::shipped()) == kinds);
    CHECK(p609eapi::engine_opposed() == opposed);
    // 17: the word lists. The spec fixes the words of stances (8), wants (10.1), reasons (12.2), services (11.2) and
    // rumour sources (12.5); want 0 reads "none" and stance 0 "" (readings T-23, T-28).
    for (const auto& [name, list] : p609eapi::words()) CHECK_MESSAGE(golden_value("words " + name + " ") == list, name);
}

TEST_CASE("P6-09e 14.2: endings_max below sides_max is refused at load with the spec's message") {
    P609E_REQUIRE_INTEGRATED();
    // 14.2 gives `data: derive.matter: endings_max below sides_max`. The loader prints every check failure in its own
    // fixed form, `check '<check>' failed for '<definition>': <text>` (as built: check `matter_endings`), so the test
    // holds the definition and the text and not the spec's prefix (tests notes part 2, P-4).
    const std::string spec = golden_value("load_message ");
    const std::string prefix = "data: derive.matter: ";
    REQUIRE(spec.rfind(prefix, 0) == 0);
    const std::string text = spec.substr(prefix.size());
    const std::string got = p609eapi::tuning_message("[derive.matter]\nsides_max = 5\nendings_max = 4\n");
    CAPTURE(got);
    CHECK(got.find("derive.matter") != std::string::npos);
    REQUIRE(got.size() >= text.size() + 2U);
    CHECK(got.compare(got.size() - text.size() - 2U, text.size() + 2U, ": " + text) == 0);
    CHECK(p609eapi::tuning_message("[derive.matter]\nsides_max = 4\nendings_max = 4\n").empty());
    CHECK(p609eapi::tuning_message("[derive.matter]\n").empty());   // every field absent: the shipped values
}

TEST_CASE("P6-09e 15: a shipped world has schema 38, the twelve tables, the 72 meta keys and codes in range") {
    P609E_REQUIRE_INTEGRATED();
    const World w = read_world(base_path());
    REQUIRE(w.ran);
    CHECK(w.meta.at("schema_version") == d(SCHEMA));
    CHECK(w.meta.at("generator_version") == VERSION);
    for (const auto& [name, columns] : tables()) CHECK_MESSAGE(w.t.count(name) == 1U, name);
    for (const std::string& l : with_prefix(golden(), "meta_key ")) CHECK_MESSAGE(w.meta.count(l.substr(9)) == 1U, l);
    for (const std::string& l : with_prefix(golden(), "field ")) {   // the shipped tuning is what the world records
        const auto t = tokens(l);
        CHECK_MESSAGE(w.meta.at("matter." + t.at(1)) == t.at(4), t.at(1));
    }
    const auto bad = stored_problems(w);
    CHECK_MESSAGE(bad.empty(), all(bad));
    CHECK(p609eapi::index(base_path()).error.empty());
}

TEST_CASE("P6-09e 16: a world of schema 37 is refused by the schema check") {
    P609E_REQUIRE_INTEGRATED();
    const std::string path = copy_of("schema-37", "UPDATE meta SET value = '37' WHERE key = 'schema_version'; PRAGMA user_version = 37");
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE_FALSE(opened.ok());
    CHECK(opened.error().message.find(SCHEMA_REFUSAL) != std::string::npos);
}

TEST_CASE("P6-09e 16, 24: MatterIndex::load gives each check's exact first error on the corrupt copies of the golden") {
    P609E_REQUIRE_INTEGRATED();
    REQUIRE(golden_value("reader_base ") == "shipped-0-512");
    const World w = read_world(base_path());
    for (const auto& [name, columns] : tables()) {   // the rows the golden's SQL and messages were made for
        const auto g = tokens(world_value("shipped-0-512", "table " + name));
        REQUIRE(g.size() == 2U);
        REQUIRE_MESSAGE(table_hash(w.rows(name)) == g[1], "table " << name << " differs from the golden: the reader cases do not apply");
    }
    CHECK(p609eapi::index(base_path()).error.empty());
    const auto cases = reader_cases();
    REQUIRE(cases.size() >= 40U);
    std::set<std::string> checks;
    for (const ReaderCase& c : cases) {
        CAPTURE(c.name);
        CAPTURE(c.sql);
        checks.insert(c.name.substr(0, c.name.find('-')));
        const p609eapi::Index x = p609eapi::index(copy_of(c.name, c.sql));
        CHECK(x.error == c.message);
        CHECK(x.code == (c.name.rfind("GM1-", 0) == 0 ? 1 : 2));   // meta_value_invalid for GM1, corrupt_layer for the rest
    }
    for (const char* g : {"GM1", "GM2", "GM3", "GM4", "GM7", "GM8", "GM9", "GM10"}) CHECK_MESSAGE(checks.count(g) == 1U, g);
}

TEST_CASE("P6-09e 18: the world report v23 adds its lines to [great_matter] and the dossier prints the new blocks") {
    P609E_REQUIRE_INTEGRATED();
    const World w = read_world(base_path());
    const std::string report = p609eapi::world_report(base_path());
    CHECK(report.rfind(REPORT_HEADER, 0) == 0);
    const auto block = report_block(report, "great_matter");
    const auto added = block_lines_added(w);
    REQUIRE(block.size() >= added.size());
    // the added lines close the block, after `widened`, in the order of 18
    CHECK(std::vector<std::string>(block.end() - static_cast<std::ptrdiff_t>(added.size()), block.end()) == added);
    CHECK(d(static_cast<I64>(block.size())) == tokens(world_value("shipped-0-512", "block")).at(0));
    CHECK(lines_hash(block) == tokens(world_value("shipped-0-512", "block")).at(1));
    const auto [text, error] = p609eapi::dossier(base_path());
    REQUIRE(error.empty());
    CHECK(headers_of_text(text) == dossier_headers(w));
}

}  // TEST_SUITE
