// P6-07b findable floor and hook polish (docs/specs/p6-07b-findable-floor.md r3) 14.4: the golden files p6-07b-floor.txt
// and p6-07b-identity.txt, written by worldgen/tests/reference/p6_07b_floor_reference.py from the spec alone (CTest entry
// `worldgen-tests-floor-golden`; the suite `floor-slow` runs in `worldgen-tests-slow-floor`, 14.1 item 7).
//
// Runs now: the golden's constants, fields, absent values and keys against the spec's (p607b_f), the identity golden's
// form. After integration (UNMAPPED_P607B_API, generator 0.53.0): the world cases floor-small, floor-miss and
// hooks-polish 0 to 2 at 512 (row counts, the four table hashes, both report blocks, the meta lines, the floor counts);
// slow: shipped 0, 1 and 25 at 1024 (world cases), the identity golden on shipped 0, 1 and the F >= 4 seed at 1024, and
// the invariants on shipped 3 at 2048.

#include <doctest/doctest.h>

#include <algorithm>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "p6_07b_api.hpp"

namespace {

using p607b_f::d;
using p607b_f::golden;
using p607b_f::I64;
using p607b_f::with_prefix;

std::string golden_value(const std::string& prefix) {
    const auto v = with_prefix(golden(), prefix);
    REQUIRE_MESSAGE(v.size() == 1U, "golden lines starting '" << prefix << "': " << v.size());
    return v[0].substr(prefix.size());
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

// A golden world case (14.4): the floor counts, row counts, the four table hashes, both report blocks, the meta lines.
void world_case(const std::string& name, const std::string& path) {
    CAPTURE(name);
    const std::string pre = "case " + name + " ";
    const p604a_f::WorldRows w = p604a_f::read_world(path);
    const p607_f::WorldRows h = p607_f::read_world(path);
    REQUIRE(w.pz.has_value());
    REQUIRE(h.hooks.has_value());
    // floor F <F> need <n> added <a> short <s> guarded <g> unguarded <u> applied <0|1>: the stored meta's part
    const auto ft = p607b_f::tokens(golden_value(pre + "floor "));
    REQUIRE(ft.size() == 14U);
    CHECK(d(p607b_f::meta_int(w.meta, "prizes.floor_added")) == ft[5]);
    CHECK(d(p607b_f::meta_int(w.meta, "prizes.floor_short")) == ft[7]);
    CHECK(d(p607b_f::meta_int(w.meta, "prizes.floor_guarded")) == ft[9]);
    CHECK(d(p607b_f::meta_int(w.meta, "prizes.floor_unguarded")) == ft[11]);
    CHECK(d(p607b_f::meta_int(w.meta, "prizes.floor_applied")) == ft[13]);
    CHECK(golden_value(pre + "rows ") == "dungeon " + d(static_cast<I64>(w.dg.size())) + " dungeon_prize " + d(static_cast<I64>(w.pz->size())) +
                                             " quest_hook " + d(static_cast<I64>(h.hooks->size())) + " quest_hook_param " +
                                             d(static_cast<I64>(h.params.size())));
    for (const char* t : {"dungeon", "dungeon_prize", "quest_hook", "quest_hook_param"}) {
        CAPTURE(t);
        const auto hs = p607_f::detail_hash(path, t);
        REQUIRE(hs.has_value());
        CHECK(*hs == golden_value(pre + "table " + t + " "));
    }
    std::vector<std::string> want;
    for (const std::string& l : with_prefix(golden(), pre)) {
        const std::string rest = l.substr(pre.size());
        bool skip = false;
        for (const char* head : {"floor ", "pick ", "guard ", "rows ", "table ", "meta "}) skip = skip || rest.rfind(head, 0) == 0;
        if (!skip) want.push_back(rest);
    }
    const std::string rep = p607_f::report_of(path);
    auto got = p607_f::report_block(rep, "derived_sites");
    const auto hb = p607_f::report_block(rep, "quest_hooks");
    got.insert(got.end(), hb.begin(), hb.end());
    same_lines(got, want, "[derived_sites] and [quest_hooks] of " + name);
    for (const std::string& l : with_prefix(golden(), pre + "meta ")) {
        const auto t = p607b_f::tokens(l);   // case <name> meta <key> <value>
        CAPTURE(l);
        REQUIRE(t.size() == 5U);
        REQUIRE(w.meta.count(t[3]) == 1U);
        CHECK(w.meta.at(t[3]) == t[4]);
    }
    CHECK(p607b_f::floor_count_problems(w).empty());
}

// The identity golden's lines of one case, from a 0.53.0 world (14.4): every `hash --detail` line but file, table meta
// and the four tables (dungeon and dungeon_prize kept for the F >= 4 world), then both history report hashes without the
// generator_version line.
std::vector<std::string> identity_lines(const std::string& name, const std::string& path, bool keep_dungeon) {
    std::vector<std::string> out;
    for (const std::string& l : p607b_f::detail_lines(path)) {
        if (l.rfind("file ", 0) == 0 || l.rfind("schema ", 0) == 0 || l.rfind("table meta ", 0) == 0 || l.rfind("table layer ", 0) == 0 || l.rfind("table rock_district ", 0) == 0 || l.rfind("table plan_kit ", 0) == 0 || l.rfind("table plan_part ", 0) == 0 || l.rfind("table land_mood ", 0) == 0 || l.rfind("table creature_kind ", 0) == 0 || l.rfind("table creature_rule ", 0) == 0 || (l.rfind("table creature_place ", 0) == 0 || (l.rfind("table sky_", 0) == 0 || l.rfind("table structure", 0) == 0)) || l.rfind("table site_plan ", 0) == 0 || l.rfind("layer rock_district ", 0) == 0 || l.rfind("table quest_hook ", 0) == 0 ||
            l.rfind("table quest_hook_param ", 0) == 0)
            continue;
        if (!keep_dungeon && (l.rfind("table dungeon ", 0) == 0 || l.rfind("table dungeon_prize ", 0) == 0)) continue;
        out.push_back(name + " " + l);
    }
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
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
    return out;
}
std::vector<std::string> identity_case_names() {
    std::vector<std::string> names;
    for (const std::string& l : p607b_f::identity_golden()) {
        const std::string n = l.substr(0, l.find(' '));
        if (names.empty() || names.back() != n) names.push_back(n);
    }
    return names;
}

}  // namespace

TEST_SUITE("floor") {

TEST_CASE("P6-07b 7, 8, 10: the golden's constants, fields, absent values and keys are the spec's") {
    CHECK(golden_value("constant version ") == p607b_f::VERSION);
    CHECK(golden_value("constant schema ") == d(p607b_f::SCHEMA));
    CHECK(golden_value("constant report_header ") == p607b_f::REPORT_HEADER);
    CHECK(golden_value("constant streams ") == d(p607b_f::STREAMS));
    CHECK(golden_value("constant prizes_fields ") == d(p607b_f::PRIZES_FIELDS));
    CHECK(golden_value("constant hooks_fields ") == d(p607b_f::HOOKS_FIELDS));
    CHECK(golden_value("constant meta_prizes ") == d(p607b_f::META_PRIZES));
    std::vector<std::string> f, a;
    for (const auto& x : p607b_f::prizes_new_fields()) {
        f.push_back("field prizes " + std::string(x.name) + " " + d(x.lo) + " " + d(x.hi) + " " + d(x.shipped));
        a.push_back("absent prizes " + std::string(x.name) + " 0");
    }
    for (const auto& x : p607b_f::hooks_new_fields()) {
        f.push_back("field hooks " + std::string(x.name) + " " + d(x.lo) + " " + d(x.hi) + " " + d(x.shipped));
        a.push_back("absent hooks " + std::string(x.name) + " 0");
    }
    same_lines(f, with_prefix(golden(), "field "), "fields");
    same_lines(a, with_prefix(golden(), "absent "), "absent values");
    // 8: a prizes.<key> per new field and per count; a hooks.<key> per new field
    const auto keys = with_prefix(golden(), "meta_key ");
    for (const auto& x : p607b_f::prizes_new_fields()) CHECK(std::count(keys.begin(), keys.end(), "meta_key prizes." + std::string(x.name)) == 1);
    for (const auto& k : p607b_f::count_keys()) CHECK(std::count(keys.begin(), keys.end(), "meta_key prizes." + k) == 1);
    for (const auto& x : p607b_f::hooks_new_fields()) CHECK(std::count(keys.begin(), keys.end(), "meta_key hooks." + std::string(x.name)) == 1);
    CHECK(keys.size() == 19U);
    // the shipped lines carry the ten and five fields at their table values
    for (const auto& x : p607b_f::prizes_new_fields()) CHECK(golden_value("shipped prizes " + std::string(x.name) + " ") == d(x.shipped));
    for (const auto& x : p607b_f::hooks_new_fields()) CHECK(golden_value("shipped hooks " + std::string(x.name) + " ") == d(x.shipped));
    CHECK(with_prefix(golden(), "shipped prizes ").size() == static_cast<std::size_t>(p607b_f::PRIZES_FIELDS));
    CHECK(with_prefix(golden(), "shipped hooks ").size() == static_cast<std::size_t>(p607b_f::HOOKS_FIELDS));
    // the world cases of 14.4
    for (const char* c : {"floor-small-0-512", "floor-small-1-512", "floor-small-2-512", "floor-miss-0-512", "floor-miss-1-512", "floor-miss-2-512",
                          "hooks-polish-0-512", "hooks-polish-1-512", "hooks-polish-2-512", "shipped-0-1024", "shipped-1-1024", "shipped-25-1024"}) {
        CAPTURE(c);
        CHECK(with_prefix(golden(), std::string("case ") + c + " floor ").size() == 1U);
    }
}

TEST_CASE("P6-07b 14.4: the identity golden names shipped 0, 1 and one F >= 4 seed at 1024, with dungeon rows only for that one") {
    const auto names = identity_case_names();
    REQUIRE(names.size() == 3U);
    CHECK(names[0] == "shipped-0-1024");
    CHECK(names[1] == "shipped-1-1024");
    for (const std::string& n : names) {
        CAPTURE(n);
        const auto ls = with_prefix(p607b_f::identity_golden(), n + " ");
        const bool f4 = n == names[2];
        CHECK(std::count_if(ls.begin(), ls.end(), [&](const std::string& l) { return l.rfind(n + " table dungeon ", 0) == 0; }) == (f4 ? 1 : 0));
        CHECK(std::count_if(ls.begin(), ls.end(), [&](const std::string& l) { return l.find(" table quest_hook") != std::string::npos; }) == 0);
        CHECK(std::count_if(ls.begin(), ls.end(), [&](const std::string& l) { return l.rfind(n + " history ", 0) == 0; }) == 2);
        CHECK(std::count_if(ls.begin(), ls.end(), [&](const std::string& l) { return l.rfind(n + " file ", 0) == 0 || l.rfind(n + " table meta ", 0) == 0; }) == 0);
    }
}

TEST_CASE("P6-07b 14.4: world cases floor-small and floor-miss 0 to 2 at 512") {
    P607B_REQUIRE_INTEGRATED();
    for (std::uint64_t s = 0; s <= 2; ++s) {
        world_case("floor-small-" + d(static_cast<I64>(s)) + "-512", p607bapi::generated(s, 512, p607bapi::floor_small(), "small-" + d(static_cast<I64>(s))));
        world_case("floor-miss-" + d(static_cast<I64>(s)) + "-512", p607bapi::generated(s, 512, p607bapi::floor_miss(), "miss-" + d(static_cast<I64>(s))));
    }
}

TEST_CASE("P6-07b 14.4: world cases hooks-polish 0 to 2 at 512") {
    P607B_REQUIRE_INTEGRATED();
    for (std::uint64_t s = 0; s <= 2; ++s) {
        world_case("hooks-polish-" + d(static_cast<I64>(s)) + "-512", p607bapi::generated(s, 512, p607bapi::hooks_polish(), "polish-" + d(static_cast<I64>(s))));
    }
}

}  // TEST_SUITE

TEST_SUITE("floor-slow" * doctest::skip()) {

TEST_CASE("P6-07b 14.1 item 7, 14.4: shipped 0, 1 and 25 at 1024: world cases") {
    P607B_REQUIRE_INTEGRATED();
    for (const std::uint64_t s : {0ULL, 1ULL, 25ULL}) {
        world_case("shipped-" + d(static_cast<I64>(s)) + "-1024", p607bapi::generated(s, 1024, p607bapi::shipped(), "shipped-" + d(static_cast<I64>(s)) + "-1024"));
    }
}

TEST_CASE("P6-07b 11 item 1, 14.4: the identity golden on shipped 0, 1 and the F >= 4 seed at 1024") {
    P607B_REQUIRE_INTEGRATED();
    const auto names = identity_case_names();
    REQUIRE(names.size() == 3U);
    for (std::size_t k = 0; k < names.size(); ++k) {
        const std::string& n = names[k];
        const auto seed = static_cast<std::uint64_t>(std::stoll(n.substr(8, n.find('-', 8) - 8)));   // shipped-<seed>-1024
        const std::string path = p607bapi::generated(seed, 1024, p607bapi::shipped(), n);
        // `schema` (P6-07a: 29, P6-08: 30) and `table layer` (P6-07a: the rock_district layer's row) move by design in later
        // stages; identity_lines leaves out `table layer`, and both lines are left out of the 0.51.0 golden here.
        std::vector<std::string> want;
        for (const std::string& l : with_prefix(p607b_f::identity_golden(), n + " ")) {
            const std::string rest = l.substr(n.size() + 1);
            if (rest.rfind("schema ", 0) != 0 && rest.rfind("table layer ", 0) != 0 && rest.rfind("table quest_template ", 0) != 0 && rest.rfind("table quest_template_param ", 0) != 0) want.push_back(l);
        }
        // P6-09a 20.2 step 9 ("identity goldens that do not exclude later tables"): `table quest_template` and `table
        // quest_template_param` moved by design at 0.57.0 (P6-08a: template 26 and its parameters), so they leave this
        // comparison as the two hooks row tables did. Templates 1 to 25 are held by the P6-08a identity (hooks 1 to 25).
        std::vector<std::string> got;
        for (const std::string& l : identity_lines(n, path, k == 2)) {
            if (l.rfind(n + " table quest_template ", 0) != 0 && l.rfind(n + " table quest_template_param ", 0) != 0) got.push_back(l);
        }
        same_lines(p609a_identity::narrowed(got), p609a_identity::narrowed(want), "identity " + n);   // P6-09a 20.2 step 9
    }
}

TEST_CASE("P6-07b 14.1 item 7: invariants on shipped 3 at 2048") {
    P607B_REQUIRE_INTEGRATED();
    const std::string now = p607bapi::generated(3, 2048, p607bapi::shipped(), "shipped-3-2048");
    const std::string old = p607bapi::generated(3, 2048, p607bapi::old_rules(p607bapi::shipped()), "old-3-2048");
    const p604a_f::WorldRows w = p604a_f::read_world(now);
    CHECK(p607b_f::floor_count_problems(w).empty());
    CHECK(p607b_f::identity_problems(now, old).empty());
    CHECK(p607b_f::origin_problems(now, old).empty());
    CHECK(p607b_f::hooked_problems(now, p607_f::shipped_caps().at(25)).empty());
    CHECK(p607b_f::polish_problems(now, p607bapi::hooks_of_content(p607bapi::shipped())).empty());
    CHECK(p607b_f::report_problems(now).empty());
    // 2 with the shipped tuning: at least N findables
    CHECK(p607b_f::findable_count(w) >= p607b_f::meta_int(w.meta, "prizes.floor_findables"));
}

}  // TEST_SUITE
