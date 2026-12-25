// Spec P6-09a (docs/specs/p6-09a-named-monsters.md r1) 20.3 `worldgen-tests-named-monsters-property-b`: the
// identities of section 16 against the identity golden worldgen/tests/golden/p6-09a-identity.txt (recorded from
// 0.60.0 by p6_09a_identity.py before any rule changed; never re-recorded).
//   I-1  shipped data, seeds 0, 1 and 42 at 512: the listed geography, chronology and data tables and every layer are
//        byte-identical; the four sky tables are expected identical (a difference is reported, not failed);
//        monster_kind rows 1 to 9 are equal.
//   I-2  the kinds-off root (the shipped data without the four monster files, floor_after_permille 0; assembled in
//        memory, nothing is written): every `hash --detail` line equals 0.60.0's except file, schema, table meta
//        and the three catalogue tables; the five new [stats] lines read 0.
//   I-3  the fixture roots geo-small and ferry: the identity golden holds shipped worlds only, so "the same lines as
//        I-2" cannot be compared against 0.60.0 here (reading T-11); it is held by the older golden tests of those
//        roots, which still pass, and here by: the roots load, hold none of the four kinds, and a geo-small world
//        has no kind-149 event, no new value and zero stats.
// The suite `named-monsters-slow` holds I-1 and I-2 at 1024, seeds 0 and 7.
// Not compiled by the test writer; see p6_09a_api.hpp.

#include <doctest/doctest.h>

#include <cstdint>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../derive/p6_07b_checks.hpp"
#include "../history_report_checks.hpp"
#include "p6_09a_property_common.hpp"

namespace {

using I64 = std::int64_t;
using p508_check::I;
using p508_check::Row;
using p508_check::S;

// case -> (`table x` / `layer x` / `schema` / `file`) -> the whole detail line
const std::map<std::string, std::map<std::string, std::string>>& identity() {
    static const std::map<std::string, std::map<std::string, std::string>> g = [] {
        std::map<std::string, std::map<std::string, std::string>> out;
        std::ifstream in(history_test::source_root() / "worldgen" / "tests" / "golden" / "p6-09a-identity.txt", std::ios::binary);
        REQUIRE_MESSAGE(in.good(), "missing golden/p6-09a-identity.txt (recorded by the lead's branch, spec 20.2 step 1)");
        for (std::string l; std::getline(in, l);) {
            if (l.empty() || l[0] == '#') continue;
            const std::size_t sp = l.find(' ');
            const std::string line = l.substr(sp + 1);
            out[l.substr(0, sp)][line.substr(0, line.rfind(' '))] = line;
        }
        return out;
    }();
    return g;
}
std::map<std::string, std::string> detail_of(const std::string& path) {
    std::map<std::string, std::string> out;
    for (const std::string& l : p607b_f::detail_lines(path)) out[l.substr(0, l.rfind(' '))] = l;
    return out;
}
const std::set<std::string>& i1_tables() {   // 16 I-1
    static const std::set<std::string> v = {"pass", "climate", "biome", "region", "region_border", "region_biome", "rock_district",
                                            "race", "race_biome", "culture", "god", "age", "beast", "artifact_kind", "guild_kind",
                                            "quest_template", "quest_template_param", "plan_kit", "structure_kit",
                                            "structure_style", "creature_kind", "creature_rule", "sky_day"};
    return v;
}
const std::set<std::string>& i1_expected() {
    static const std::set<std::string> v = {"sky_tide", "sky_constellation", "sky_star", "sky_line"};
    return v;
}
const std::set<std::string>& i2_free() {   // 16 I-2: the lines that may differ
    static const std::set<std::string> v = {"file", "schema", "table meta", "table event_kind", "table event_kind_role",
                                            "table event_kind_value"};
    return v;
}
std::string case_name(std::uint64_t seed, I64 size) { return "shipped-" + std::to_string(seed) + "-" + std::to_string(size); }

void check_i1(std::uint64_t seed, I64 size) {
    CAPTURE(seed);
    CAPTURE(size);
    const auto& old = identity().at(case_name(seed, size));
    const std::string path = p609aapi::generated(seed, size, p609aapi::shipped(), "shipped");
    const auto now = detail_of(path);
    for (const auto& [key, line] : old) {
        CAPTURE(key);
        if (key.rfind("layer ", 0) == 0) {
            REQUIRE(now.count(key) == 1U);
            CHECK(now.at(key) == line);
        } else if (key.rfind("table ", 0) == 0 && i1_tables().count(key.substr(6)) != 0U) {
            REQUIRE(now.count(key) == 1U);
            CHECK(now.at(key) == line);
        } else if (key.rfind("table ", 0) == 0 && i1_expected().count(key.substr(6)) != 0U) {
            if (now.count(key) == 0U || now.at(key) != line) MESSAGE("I-1 (reported, 16): " << key << " moved in " << case_name(seed, size));
        }
    }
    for (const std::string& t : i1_tables()) CHECK_MESSAGE(old.count("table " + t) == 1U, "the identity golden lacks table " << t);
    // no table or layer appears or disappears (schema 36 has no DDL change)
    std::set<std::string> ko, kn;
    for (const auto& [k, l] : old) ko.insert(k);
    for (const auto& [k, l] : now) kn.insert(k);
    ko.erase("file");
    kn.erase("file");
    CHECK(ko == kn);
    const std::vector<Row> kinds = p609a_check::table_rows(path, "monster_kind");
    REQUIRE(kinds.size() == 13U);
    for (std::size_t i = 0; i < 9U; ++i) {
        CHECK(I(kinds[i], 0) == static_cast<I64>(i + 1U));
        CHECK(S(kinds[i], 1) == p609aapi::old_kind_keys()[i]);
    }
}
void check_i2(std::uint64_t seed, I64 size) {
    CAPTURE(seed);
    CAPTURE(size);
    const auto& old = identity().at(case_name(seed, size));
    const std::string path = p609aapi::generated(seed, size, p609aapi::kinds_off_content(), "kinds-off");
    const auto now = detail_of(path);
    for (const auto& [key, line] : old) {
        if (i2_free().count(key) != 0U) continue;
        CAPTURE(key);
        REQUIRE(now.count(key) == 1U);
        CHECK(now.at(key) == line);
    }
    CHECK(now.size() == old.size());
    // the catalogue tables do move (149 kinds), or the control proves nothing about the engine under test
    CHECK(now.at("table event_kind") != old.at("table event_kind"));
    CHECK(p609a_check::table_rows(path, "monster_kind").size() == 9U);
    const std::string full = hrtest::report_of(path, hrtest::HistoryLevel::full);
    CHECK(full.rfind(std::string(p609aapi::REPORT_HEADER_SPEC) + "\n", 0) == 0);
    for (const std::string& key : {"monsters_moved", "monsters_maimed", "wastings_laid", "monster_floor"}) {
        CHECK_MESSAGE(("\n" + full).find("\n" + key + " = 0\n") != std::string::npos, key);
    }
    // "read 0" (16 I-2): the reference prints monsters_new_kinds as one count per new kind of the data, so with no
    // new kind it has no counts; the spec does not give the text (tests notes, ambiguity A-2). Either form passes.
    const bool zero = ("\n" + full).find("\nmonsters_new_kinds = 0\n") != std::string::npos;
    const bool four = ("\n" + full).find("\nmonsters_new_kinds = 0/0/0/0\n") != std::string::npos;
    CHECK_MESSAGE((zero || four), "monsters_new_kinds does not read 0");
    const p602_check::World W = p602_check::rows_of(path);
    for (const auto& [id, s] : W.w().site) CHECK(I(*s, 13) != p609aapi::SITE_ENDING_MOVED_ON);
    CHECK(W.of("monster_moved").empty());
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("P6-09a 16: the identity golden holds the five shipped cases, each with every table of I-1") {
    for (const auto& [seed, size] : std::vector<std::pair<std::uint64_t, I64>>{{0, 512}, {1, 512}, {42, 512}, {0, 1024}, {7, 1024}}) {
        CAPTURE(seed);
        REQUIRE(identity().count(case_name(seed, size)) == 1U);
        const auto& c = identity().at(case_name(seed, size));
        for (const std::string& t : i1_tables()) CHECK(c.count("table " + t) == 1U);
        for (const std::string& k : i2_free()) CHECK(c.count(k) == 1U);
    }
}

TEST_CASE("P6-09a 16 I-1: shipped seeds 0, 1 and 42 at 512 against 0.60.0") {
    P609A_REQUIRE_INTEGRATED();
    for (const std::uint64_t seed : {0U, 1U, 42U}) check_i1(seed, 512);
}

TEST_CASE("P6-09a 16 I-2: the kinds-off root, seeds 0, 1 and 42 at 512: every line but six equals 0.60.0's") {
    P609A_REQUIRE_INTEGRATED();
    for (const std::uint64_t seed : {0U, 1U, 42U}) check_i2(seed, 512);
}

TEST_CASE("P6-09a 16 I-2: the kinds-off root holds nine monster kinds and no floor") {
    P609A_REQUIRE_INTEGRATED();
    const auto myths = p609aapi::myths_of(p609aapi::kinds_off_content());
    CHECK(myths.size() == 9U);
    for (const auto& [key, m] : myths) CHECK(m == p609aapi::Myth{});
    CHECK(p609aapi::monsters_tuning(p609aapi::kinds_off_content()).at("floor_after_permille") == 0);
}

TEST_CASE("P6-09a 16 I-3: geo-small and ferry load with every new field absent; a geo-small world shows no new rule") {
    P609A_REQUIRE_INTEGRATED();
    for (const char* root : {"geo-small", "ferry"}) {
        CAPTURE(root);
        const worldgen::data::ContentSet c = chrono_test::load_root(history_test::source_root() / "worldgen" / "tests" / "data" / root);
        for (const auto& [key, m] : p609aapi::myths_of(c)) {
            CAPTURE(key);
            CHECK(m == p609aapi::Myth{});
        }
        for (const p609aapi::TuningField& f : p609aapi::tuning_fields()) CHECK(p609aapi::monsters_tuning(c).at(f.name) == f.absent);
    }
    const worldgen::data::ContentSet& small = chrono_test::fixture_geo_small();
    const std::string path = p609aapi::generated(0, 512, small, "geo-small");
    const p602_check::World W = p602_check::rows_of(path);
    CHECK(W.of("monster_moved").empty());
    for (const I64 e : W.of("monster_appeared")) CHECK_FALSE(W.val(e, "floor").has_value());
    for (const I64 e : W.of("monster_raid")) CHECK_FALSE(W.val(e, "curse").has_value());
    for (const I64 e : W.of("monster_driven_off")) CHECK_FALSE(W.val(e, "maimed").has_value());
    for (const auto& [id, s] : W.w().site) CHECK(I(*s, 13) != p609aapi::SITE_ENDING_MOVED_ON);
    CHECK(p609a_check::meta_of(path, "creatures.kin").empty());
    CHECK(p609a_check::meta_of(path, "creatures.kin_removed") == "0");
    p609a_prop::scan(path, small, false);
}

}  // TEST_SUITE

TEST_SUITE("named-monsters-slow" * doctest::skip()) {

TEST_CASE("P6-09a 16 I-1: shipped seeds 0 and 7 at 1024 against 0.60.0") {
    P609A_REQUIRE_INTEGRATED();
    for (const std::uint64_t seed : {0U, 7U}) check_i1(seed, 1024);
}

TEST_CASE("P6-09a 16 I-2: the kinds-off root, seeds 0 and 7 at 1024") {
    P609A_REQUIRE_INTEGRATED();
    for (const std::uint64_t seed : {0U, 7U}) check_i2(seed, 1024);
}

}  // TEST_SUITE
