// P6-06 spellbooks (docs/specs/p6-06-spellbooks.md r1) 16.4: the golden files p6-06-spellbooks.txt and
// p6-06-identity.txt, written by worldgen/tests/reference/p6_06_spellbooks_reference.py from the spec alone (CTest entry
// `worldgen-tests-spellbooks-golden`; the suite `spellbooks-slow` runs in `worldgen-tests-slow-spellbooks`).
//
// Runs now: the golden's constants, codes, fields and meta keys against the spec's (p606_f). After integration: the
// world cases spellbooks-small 0 to 4 at 512 (rows, the table hash, the [spellbooks] block, the meta lines), the
// identity golden (invariant 1) on roads-sea 8 at 512; slow: shipped 0 and 1 at 1024 (world cases and identity), the
// world with a tomb whose goal is an artifact (shipped 42 at 1024) and a default world with no book (shipped 56).

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "p6_06_property_common.hpp"

namespace {

using p606_f::d;
using p606_f::golden;
using p606_f::golden_value;
using p606_f::I64;
using p606_f::with_prefix;

// P6-06a 9: older identity tests drop `table land_mark`, and the report blocks `[routes]` (v9) and `[land_marks]`
// (new radii), from the comparison (the golden file does not move).
std::vector<std::string> without_land_mark(std::vector<std::string> v) {
    std::erase_if(v, [](const std::string& l) {
        return l.find(" table land_mark ") != std::string::npos || l.find(" table layer ") != std::string::npos || l.find(" block routes ") != std::string::npos ||
               l.find(" block land_marks ") != std::string::npos ||
               l.find(" table dungeon ") != std::string::npos || l.find(" table dungeon_prize ") != std::string::npos ||
               l.find(" block derived_sites ") != std::string::npos;   // P6-07b 11.1: the floor of findables moves them on roads-sea 8
    });
    return v;
}
void same_lines(const std::vector<std::string>& got, const std::vector<std::string>& want, const std::string& what) {
    CAPTURE(what);
    CHECK(got.size() == want.size());
    for (std::size_t k = 0; k < std::min(got.size(), want.size()); ++k) {
        if (got[k] != want[k]) {
            FAIL_CHECK("line " << k << ": got '" << got[k] << "' golden '" << want[k] << "'");
            return;
        }
    }
}

// A golden world case: the stored rows' count and table hash, the report block and the eight meta lines.
void world_case(const std::string& name, const std::string& path) {
    CAPTURE(name);
    const p606_f::WorldRows w = p606_f::read_world(path);
    REQUIRE(w.sb.has_value());
    CHECK(golden_value("case " + name + " rows ") == d(static_cast<I64>(w.sb->size())));
    CHECK(p606_f::spellbook_hash(path) == golden_value("case " + name + " table spellbook "));
    std::vector<std::string> want;
    for (const std::string& l : with_prefix(golden(), "case " + name + " ")) {
        const std::string rest = l.substr(("case " + name + " ").size());
        if (rest.rfind("rows ", 0) == 0 || rest.rfind("table ", 0) == 0 || rest.rfind("meta ", 0) == 0) continue;
        want.push_back(rest);
    }
    same_lines(p606_f::report_block(p606_f::report_of(path), "spellbooks"), want, "[spellbooks] of " + name);
    const auto metas = with_prefix(golden(), "case " + name + " meta ");
    CHECK(metas.size() == 8U);
    for (const std::string& l : metas) {
        const auto t = p606_f::tokens(l);
        CAPTURE(l);
        REQUIRE(t.size() == 5U);
        REQUIRE(w.meta.count(t[3]) == 1U);
        CHECK(w.meta.at(t[3]) == t[4]);
    }
}
void identity_case(const std::string& name, const std::string& path) {
    CAPTURE(name);
    same_lines(p609a_identity::narrowed(without_land_mark(p606_f::identity_lines(name, path))), p609a_identity::narrowed(without_land_mark(with_prefix(p606_f::identity_golden(), name + " "))),   // P6-09a 20.2 step 9
               "identity " + name);
}

}  // namespace

TEST_SUITE("spellbooks") {

TEST_CASE("P6-06 7, 8: the golden's constants, codes, fields and meta keys are the spec's") {
    CHECK(golden_value("constant version ") == p606_f::VERSION);
    CHECK(golden_value("constant schema ") == d(p606_f::SCHEMA));
    CHECK(golden_value("constant report_header ") == p606_f::REPORT_HEADER);
    CHECK(golden_value("constant streams ") == d(p606_f::STREAMS));
    CHECK(golden_value("constant empty_world_pages ") == d(p606_f::EMPTY_WORLD_PAGES));
    CHECK(golden_value("constant ddl_statements ") == d(p606_f::DDL_STATEMENTS));
    CHECK(golden_value("constant stage ") == p606_f::STAGE);
    CHECK(golden_value("constant stage_index ") == d(p606_f::STAGE_INDEX));
    std::vector<std::string> codes;
    for (int k = 1; k <= 6; ++k) {
        std::string w = p606_f::place_words()[static_cast<std::size_t>(k)];
        std::replace(w.begin(), w.end(), ' ', '_');
        codes.push_back("code place " + std::to_string(k) + " " + w);
    }
    same_lines(codes, with_prefix(golden(), "code place "), "places");
    codes.clear();
    for (int k = 1; k <= 4; ++k) codes.push_back("code state " + std::to_string(k) + " " + p606_f::state_words()[static_cast<std::size_t>(k)]);
    same_lines(codes, with_prefix(golden(), "code state "), "states");
    std::vector<std::string> f;
    for (const auto& x : p606_f::fields()) f.push_back("field " + std::string(x.name) + " " + d(x.lo) + " " + d(x.hi) + " " + d(x.shipped));
    same_lines(f, with_prefix(golden(), "field "), "fields");
    std::vector<std::string> m;
    for (const auto& k : p606_f::meta_keys()) m.push_back("meta_key " + k);
    same_lines(m, with_prefix(golden(), "meta_key "), "meta keys");
    // every reader check has a corrupt copy
    std::vector<std::string> checks;
    for (const auto& c : p606_f::corruptions()) checks.push_back(c.name.substr(0, 3));
    for (int k = 0; k <= 8; ++k) CHECK_MESSAGE(std::count(checks.begin(), checks.end(), "SP" + std::to_string(k)) >= 1, "SP" << k);
}

TEST_CASE("P6-06 16.4: world cases spellbooks-small 0 to 4 at 512") {
    P606_REQUIRE_INTEGRATED();
    for (std::uint64_t s = 0; s <= 4; ++s) {
        const std::string name = "spellbooks-small-" + std::to_string(s) + "-512";
        world_case(name, p606api::generated(s, 512, p606api::spellbooks_small(), "small-" + std::to_string(s)));
    }
}

TEST_CASE("P6-06 13 invariant 1, 16.4: the identity golden on roads-sea 8 at 512") {
    P606_REQUIRE_INTEGRATED();
    identity_case("roads-sea-8-512", p606api::generated(8, 512, p606api::sea_content(), "sea-8-512"));
}

}  // TEST_SUITE

TEST_SUITE("spellbooks-slow" * doctest::skip()) {

TEST_CASE("P6-06 16.4: world cases and identity of shipped 0 and 1 at 1024") {
    P606_REQUIRE_INTEGRATED();
    for (std::uint64_t s = 0; s <= 1; ++s) {
        const std::string name = "shipped-" + std::to_string(s) + "-1024";
        const std::string path = p606api::generated(s, 1024, p606api::shipped(), name);
        world_case(name, path);
        identity_case(name, path);
        for (const auto& bad : p606_f::stored_problems(p606_f::read_world(path), p606_f::shipped_tuning())) FAIL_CHECK(bad);
    }
}

TEST_CASE("P6-06 4.1: a tomb whose dungeon goal is an artifact still holds its caster's last book (shipped 42 at 1024)") {
    P606_REQUIRE_INTEGRATED();
    // the reference's census of the 0.48.0 sweep: seed 42 holds such a tomb (seed 99 another)
    const std::string path = p606api::generated(42, 1024, p606api::shipped(), "shipped-42-1024");
    const p606_f::WorldRows w = p606_f::read_world(path);
    REQUIRE(w.sb.has_value());
    bool found = false;
    for (const auto& r : *w.sb) {
        if (r[2] != p606_f::PLACE_TOMB) continue;
        const auto it = w.dungeons.find(r[4]);
        found = found || (it != w.dungeons.end() && it->second.first == 1);
    }
    CHECK(found);
    for (const auto& bad : p606_f::stored_problems(w, p606_f::shipped_tuning())) FAIL_CHECK(bad);
    CHECK(p606api::index_problem(path).empty());
}

TEST_CASE("P6-06 4.5: a default world with no book (shipped 56 at 1024) writes no row and prints books = 0") {
    P606_REQUIRE_INTEGRATED();
    const std::string path = p606api::generated(56, 1024, p606api::shipped(), "shipped-56-1024");
    const p606_f::WorldRows w = p606_f::read_world(path);
    CHECK(w.books.empty());
    REQUIRE(w.sb.has_value());
    CHECK(w.sb->empty());
    const auto block = p606_f::report_block(p606_f::report_of(path), "spellbooks");
    REQUIRE(block.size() == 9U);
    CHECK(block[1] == "books = 0");
    CHECK(p606api::index_problem(path).empty());
}

}  // TEST_SUITE
