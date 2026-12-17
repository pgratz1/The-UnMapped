// P6-07b findable floor and hook polish (docs/specs/p6-07b-findable-floor.md r3) 14.1 items 1, 4 and 5, CTest entry
// `worldgen-tests-floor`: the data (the ten prizes and five hooks fields, bounds, absent = 0, shipped values,
// PrizesTuning{} and HooksTuning{} equal to the shipped files, the fixture files of 14.3), the reader (F1 to F3, C1 with
// missing keys, a 0.51.0-rules world read without error) and world report v11's three lines.
//
// The fixture case runs now. Every other case needs generator 0.52.0 and UNMAPPED_P607B_API (p6_07b_api.hpp); before
// integration each returns with a MESSAGE.

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "../db_test_support.hpp"
#include "../p3_01_history_support.hpp"
#include "p6_07b_api.hpp"
#include "worldgen/db/testing.hpp"

namespace {

namespace fs = std::filesystem;
using p607b_f::d;
using p607b_f::I64;

// --- data ----------------------------------------------------------------------------------------------------------------
const fs::path& scratch_root() {
    static dbtest::TempDir dir("p607b-data");
    static const fs::path root = [] {
        const fs::path r = dir.path() / "root";
        fs::copy(history_test::source_root() / "game" / "data", r, fs::copy_options::recursive);
        return r;
    }();
    return root;
}
std::string file_text(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}
std::vector<std::string> messages_with(const fs::path& p, const std::string& text) {
    const std::string saved = file_text(p);
    { std::ofstream(p, std::ios::binary | std::ios::trunc) << text; }
    const auto ms = p607api::data_messages(scratch_root().string());
    { std::ofstream(p, std::ios::binary | std::ios::trunc) << saved; }
    return ms;
}
std::string with_line(const std::string& text, const std::string& key, const std::string& value) {
    std::istringstream in(text);
    std::string o;
    for (std::string l; std::getline(in, l);) o += (l.rfind(key + " =", 0) == 0 ? key + " = " + value : l) + "\n";
    return o;
}
std::string without_line(const std::string& text, const std::string& key) {
    std::istringstream in(text);
    std::string o;
    for (std::string l; std::getline(in, l);) {
        if (l.rfind(key + " =", 0) != 0) o += l + "\n";
    }
    return o;
}
bool any_has(const std::vector<std::string>& ms, const std::string& w) {
    return std::any_of(ms.begin(), ms.end(), [&](const std::string& m) { return m.find(w) != std::string::npos; });
}
std::map<std::string, I64> golden_shipped(const std::string& kind) {
    std::map<std::string, I64> m;
    for (const std::string& l : p607b_f::with_prefix(p607b_f::golden(), "shipped " + kind + " ")) {
        const auto t = p607b_f::tokens(l);
        m[t.at(2)] = std::stoll(t.at(3));
    }
    return m;
}
std::vector<std::string> golden_shipped_names(const std::string& kind) {
    std::vector<std::string> v;
    for (const std::string& l : p607b_f::with_prefix(p607b_f::golden(), "shipped " + kind + " ")) v.push_back(p607b_f::tokens(l).at(2));
    return v;
}

// --- worlds and corrupt copies ---------------------------------------------------------------------------------------------
const std::string& floor_world() {   // floor-small seed 1 at 512: the floor ran (golden `case floor-small-1-512 floor`)
    static const std::string p = p607bapi::generated(1, 512, p607bapi::floor_small(), "small-1");
    return p;
}
std::string corrupt_of(const std::string& from, const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("p607b-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(from));
    REQUIRE_MESSAGE(worldgen::db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}
std::string first_problem(const std::string& path) {
    const std::string a = p604api::index_problem(path);
    return a.empty() ? p607api::index_problem(path) : a;
}

}  // namespace

TEST_SUITE("floor") {

TEST_CASE("P6-07b 14.3: the fixture files hold the reference's values in field order") {
    const auto file_lines_of = [](const std::string& path, const std::string& name) {
        std::vector<std::string> out;
        for (const auto& [k, v] : p607b_f::read_fields(path)) out.push_back("fixture " + name + " " + k + " " + d(v));
        return out;
    };
    CHECK(file_lines_of(p607b_f::small_tuning_path(), "floor-small") == p607b_f::with_prefix(p607b_f::golden(), "fixture floor-small "));
    CHECK(file_lines_of(p607b_f::miss_tuning_path(), "floor-miss") == p607b_f::with_prefix(p607b_f::golden(), "fixture floor-miss "));
    CHECK(file_lines_of(p607b_f::polish_tuning_path(), "hooks-polish") == p607b_f::with_prefix(p607b_f::golden(), "fixture hooks-polish "));
    // 14.3's own words: floor-small every item chance 0 and N 16; floor-miss every item chance 1 and N 6; hooks-polish
    // the five fields shipped but faction_cap 1
    const auto small = p607b_f::read_fields(p607b_f::small_tuning_path());
    const auto miss = p607b_f::read_fields(p607b_f::miss_tuning_path());
    const auto pol = p607b_f::read_fields(p607b_f::polish_tuning_path());
    const auto val = [](const std::vector<std::pair<std::string, I64>>& f, const std::string& k) {
        const auto it = std::find_if(f.begin(), f.end(), [&](const auto& p) { return p.first == k; });
        REQUIRE_MESSAGE(it != f.end(), "missing " << k);
        return it->second;
    };
    CHECK(small.size() == static_cast<std::size_t>(p607b_f::PRIZES_FIELDS));
    CHECK(miss.size() == static_cast<std::size_t>(p607b_f::PRIZES_FIELDS));
    CHECK(pol.size() == static_cast<std::size_t>(p607b_f::HOOKS_FIELDS));
    for (const std::string& c : p607b_f::item_chances()) {
        CHECK(val(small, c) == 0);
        CHECK(val(miss, c) == 1);
    }
    CHECK(val(small, "floor_findables") == 16);
    CHECK(val(miss, "floor_findables") == 6);
    for (const auto& f : p607b_f::hooks_new_fields()) CHECK(val(pol, f.name) == (std::string(f.name) == "faction_cap" ? 1 : f.shipped));
    // 7.1, 7.2: the test roots' copies carry none of the new fields
    for (const char* root : {"prizes", "sites", "spellbooks"}) {   // not "ferry": since P6-07b its tuning files are copies of game/data
        CAPTURE(root);
        const std::string pz = p607b_f::source_path(std::string("worldgen/tests/data/") + root + "/derive/prizes.toml");
        if (fs::exists(pz)) {
            for (const auto& [k, v] : p607b_f::read_fields(pz)) {
                for (const auto& f : p607b_f::prizes_new_fields()) CHECK(k != f.name);
            }
        }
        const std::string hk = p607b_f::source_path(std::string("worldgen/tests/data/") + root + "/derive/hooks.toml");
        if (fs::exists(hk)) {
            for (const auto& [k, v] : p607b_f::read_fields(hk)) {
                for (const auto& f : p607b_f::hooks_new_fields()) CHECK(k != f.name);
            }
        }
    }
}

TEST_CASE("P6-07b 7, 14.1 item 1: the fields in order, PrizesTuning{} and HooksTuning{} equal the shipped files") {
    P607B_REQUIRE_INTEGRATED();
    CHECK(p607bapi::prizes_field_names() == golden_shipped_names("prizes"));
    CHECK(p607bapi::hooks_field_names() == golden_shipped_names("hooks"));
    CHECK(p607bapi::prizes_default() == golden_shipped("prizes"));
    CHECK(p607bapi::hooks_default() == golden_shipped("hooks"));
    CHECK(p607bapi::prizes_of_content(p607bapi::shipped()) == golden_shipped("prizes"));
    CHECK(p607bapi::hooks_of_content(p607bapi::shipped()) == golden_shipped("hooks"));
    // the shipped files hold the new fields last, in the spec's order
    const auto pz = p607b_f::read_fields(p607b_f::source_path("game/data/derive/prizes.toml"));
    const auto hk = p607b_f::read_fields(p607b_f::source_path("game/data/derive/hooks.toml"));
    REQUIRE(pz.size() == static_cast<std::size_t>(p607b_f::PRIZES_FIELDS));
    REQUIRE(hk.size() == static_cast<std::size_t>(p607b_f::HOOKS_FIELDS));
    for (std::size_t k = 0; k < p607b_f::prizes_new_fields().size(); ++k) {
        CHECK(pz[35 + k].first == p607b_f::prizes_new_fields()[k].name);
        CHECK(pz[35 + k].second == p607b_f::prizes_new_fields()[k].shipped);
    }
    for (std::size_t k = 0; k < p607b_f::hooks_new_fields().size(); ++k) {
        CHECK(hk[10 + k].first == p607b_f::hooks_new_fields()[k].name);
        CHECK(hk[10 + k].second == p607b_f::hooks_new_fields()[k].shipped);
    }
    // absent = 0: a content set whose files lack the new fields reads them as 0 (the test roots)
    for (const auto& [k, v] : p607bapi::prizes_of_content(p604aapi::prizes_small())) {
        for (const auto& f : p607b_f::prizes_new_fields()) {
            if (k == f.name) CHECK(v == 0);
        }
    }
}

TEST_CASE("P6-07b 7: loader messages: the bounds of the ten and five fields; a missing new field is accepted") {
    P607B_REQUIRE_INTEGRATED();
    CHECK(p607api::data_messages(scratch_root().string()).empty());
    const fs::path pf = scratch_root() / "derive" / "prizes.toml";
    const fs::path hf = scratch_root() / "derive" / "hooks.toml";
    const std::string pt = file_text(pf), ht = file_text(hf);
    for (const std::string& l : p607b_f::with_prefix(p607b_f::golden(), "data prizes ")) {
        const auto t = p607b_f::tokens(l);   // data prizes <name> <v> <message>
        const std::string msg = l.substr(l.find('\''));
        CAPTURE(l);
        CHECK(any_has(messages_with(pf, with_line(pt, t[2], t[3])), msg));
    }
    for (const auto& f : p607b_f::prizes_new_fields()) {
        CAPTURE(f.name);
        CHECK(messages_with(pf, with_line(pt, f.name, d(f.lo))).empty());
        CHECK(messages_with(pf, with_line(pt, f.name, d(f.hi))).empty());
        CHECK(messages_with(pf, without_line(pt, f.name)).empty());
    }
    for (const auto& f : p607b_f::hooks_new_fields()) {
        CAPTURE(f.name);
        for (const I64 v : {f.lo - 1, f.hi + 1}) CHECK(any_has(messages_with(hf, with_line(ht, f.name, d(v))), p607b_f::bound_message("hooks", f, v)));
        CHECK(messages_with(hf, with_line(ht, f.name, d(f.hi))).empty());
        CHECK(messages_with(hf, without_line(ht, f.name)).empty());
    }
}

TEST_CASE("P6-07b 9.1 F1 to F3: corrupt copies of a floor world, each with the spec's first error") {
    P607B_REQUIRE_INTEGRATED();
    REQUIRE(first_problem(floor_world()).empty());
    const p604a_f::WorldRows w = p604a_f::read_world(floor_world());
    REQUIRE(p607b_f::meta_int(w.meta, "prizes.floor_added") > 0);
    // F3: each count off by one (in key order the first changed key is named)
    for (const std::string& k : p607b_f::count_keys()) {
        CAPTURE(k);
        const I64 v = p607b_f::meta_int(w.meta, "prizes." + k) + 1;
        const std::string path = corrupt_of(floor_world(), "f3-" + k, "UPDATE meta SET value = '" + d(v) + "' WHERE key = 'prizes." + k + "'");
        const std::string got = first_problem(path);
        if (k == "floor_added" || k == "floor_guarded" || k == "floor_unguarded" || k == "floor_short") {
            CHECK(got.find("meta: prizes." + k + " is " + d(v) + " and does not fit the prizes") != std::string::npos);
        }
    }
    // F2: floor_applied 0 in a world whose recomputed floor added items
    CHECK(!first_problem(corrupt_of(floor_world(), "f2", "UPDATE meta SET value = '0' WHERE key = 'prizes.floor_applied'")).empty());
    // F1: floor_item 0 in a world with floor_applied 1
    // (9.1 lists floor_applied first, the reader walks floor_added, floor_applied, floor_guarded, floor_unguarded: any of
    // the F1 keys may be named first; the integration notes report the order)
    const std::string f1 = first_problem(corrupt_of(floor_world(), "f1", "UPDATE meta SET value = '0' WHERE key = 'prizes.floor_item'"));
    CHECK(f1.find(" while prizes.floor_item is 0") != std::string::npos);
    CHECK(f1.rfind("meta: prizes.floor_", 0) == 0U);
    // D2: a guard taken away from a floor dungeon (inhabitant_type 6 -> 0)
    const auto gd = std::find_if(w.dg.begin(), w.dg.end(), [](const p604a_f::GRow& r) { return r[2] == 6; });
    if (gd != w.dg.end()) {
        CHECK(!first_problem(corrupt_of(floor_world(), "d2", "UPDATE dungeon SET inhabitant_type = 0, inhabitant = 0 WHERE site = " + d((*gd)[0]))).empty());
    }
    // a floor item removed
    CHECK(!first_problem(corrupt_of(floor_world(), "p-del", "DELETE FROM dungeon_prize WHERE id = (SELECT MAX(id) FROM dungeon_prize)")).empty());
}

TEST_CASE("P6-07b 8, 9.2 C1, 11 item 1: a world with the 0.51.0 rules and without the new meta keys reads without error") {
    P607B_REQUIRE_INTEGRATED();
    const std::string old = p607bapi::generated(1, 512, p607bapi::old_rules(p607bapi::shipped()), "old-1");
    std::string sql;
    for (const auto& f : p607b_f::prizes_new_fields()) sql += "DELETE FROM meta WHERE key = 'prizes." + std::string(f.name) + "'; ";
    for (const auto& k : p607b_f::count_keys()) sql += "DELETE FROM meta WHERE key = 'prizes." + k + "'; ";
    for (const auto& f : p607b_f::hooks_new_fields()) sql += "DELETE FROM meta WHERE key = 'hooks." + std::string(f.name) + "'; ";
    const std::string stripped = corrupt_of(old, "c1-missing", sql);
    CHECK(first_problem(old).empty());
    CHECK(first_problem(stripped).empty());
    // 10: a 0.51.0 world printed by 0.52.0 shows 0/0/0/0
    const auto ds = p607_f::report_block(p607_f::report_of(stripped), "derived_sites");
    CHECK(std::count(ds.begin(), ds.end(), "floor_findables = 0/0/0/0") == 1);
}

TEST_CASE("P6-07b 10: world report v11, the three new lines from the stored rows") {
    P607B_REQUIRE_INTEGRATED();
    for (const std::string& path : {floor_world(), p607bapi::generated(1, 512, p607bapi::hooks_polish(), "polish-1")}) {
        CAPTURE(path);
        for (const auto& b : p607b_f::report_problems(path)) FAIL_CHECK(b);
    }
}

}  // TEST_SUITE
