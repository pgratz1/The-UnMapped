// P6-07 quest hooks and placed chronicles (docs/specs/p6-07-quest-hooks.md r2) 18.4: the golden files p6-07-hooks.txt
// and p6-07-identity.txt, written by worldgen/tests/reference/p6_07_hooks_reference.py from the spec alone (CTest entry
// `worldgen-tests-hooks-golden`; the suite `hooks-slow` runs in `worldgen-tests-slow-hooks`).
//
// Runs now: the golden's constants, codes, fields, meta keys and catalogue against the spec's (p607_f), and the identity
// golden on roads-sea 8 at 512 (recorded from 0.50.0, which this build is until integration; invariant 1 says 0.51.0
// leaves every line of it unchanged). After integration: the world cases hooks-small 0 to 4 at 512 (row counts, the five
// table hashes, both blocks, the eighteen meta lines); slow: shipped 0 and 1 at 1024 (world cases and identity) and the
// invariants on shipped 3 at 2048 (18.1 item 7).

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "p6_07_api.hpp"

namespace {

using p607_f::d;
using p607_f::golden;
using p607_f::golden_value;
using p607_f::I64;
using p607_f::with_prefix;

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
std::string underscored(std::string s) {
    std::replace(s.begin(), s.end(), ' ', '_');
    return s;
}

// A golden world case: row counts, the five table hashes, both blocks and the eighteen meta lines; for hooks-small the
// template lines' key and form (the titles are the fixture's in the golden and the shipped data's in the C++ fixture).
void world_case(const std::string& name, const std::string& path) {
    CAPTURE(name);
    const p607_f::WorldRows w = p607_f::read_world(path);
    REQUIRE(w.chronicles.has_value());
    REQUIRE(w.hooks.has_value());
    REQUIRE(w.templates.has_value());
    const std::string pre = "case " + name + " ";
    CHECK(golden_value(pre + "rows ") == "chronicle " + d(static_cast<I64>(w.chronicles->size())) + " quest_hook " +
                                             d(static_cast<I64>(w.hooks->size())) + " quest_hook_param " + d(static_cast<I64>(w.params.size())));
    for (const char* t : {"chronicle", "quest_hook", "quest_hook_param"}) {
        CAPTURE(t);
        const auto h = p607_f::detail_hash(path, t);
        REQUIRE(h.has_value());
        CHECK(*h == golden_value(pre + "table " + t + " "));
    }
    std::vector<std::vector<I64>> tr, tp;
    for (const p607_f::TRow& r : *w.templates) tr.push_back({r.id, r.cls, r.target_type, r.cap});
    for (const auto& [templ, seq, key, type] : w.template_params) tp.push_back({templ, seq, type});
    CHECK(p607_f::int_table_hash(4, tr) == golden_value(pre + "table quest_template_ints "));
    CHECK(p607_f::int_table_hash(3, tp) == golden_value(pre + "table quest_template_param_ints "));
    for (const std::string& l : with_prefix(golden(), pre + "template ")) {
        const auto t = p607_f::tokens(l);   // case <name> template <n> <key> <form> <title>
        REQUIRE(t.size() == 7U);
        const I64 n = std::stoll(t[3]);
        REQUIRE(n >= 1);
        REQUIRE(n <= static_cast<I64>(w.templates->size()));
        const p607_f::TRow& r = (*w.templates)[static_cast<std::size_t>(n - 1)];
        CHECK(r.id == n);
        CHECK(r.key == t[4]);
        CHECK(r.form == t[5]);
    }
    std::vector<std::string> want;
    for (const std::string& l : with_prefix(golden(), pre)) {
        const std::string rest = l.substr(pre.size());
        if (rest.rfind("rows ", 0) == 0 || rest.rfind("table ", 0) == 0 || rest.rfind("meta ", 0) == 0 || rest.rfind("template ", 0) == 0) continue;
        want.push_back(rest);
    }
    const std::string rep = p607_f::report_of(path);
    auto got = p607_f::report_block(rep, "chronicles");
    const auto hb = p607_f::report_block(rep, "quest_hooks");
    got.insert(got.end(), hb.begin(), hb.end());
    same_lines(got, want, "[chronicles] and [quest_hooks] of " + name);
    auto mine = p607_f::chronicle_block(w);
    const auto mh = p607_f::hooks_block(w);
    mine.insert(mine.end(), mh.begin(), mh.end());
    same_lines(mine, want, "blocks recomputed from the stored rows of " + name);
    const auto metas = with_prefix(golden(), pre + "meta ");
    CHECK(metas.size() == p607_f::meta_keys().size());
    for (const std::string& l : metas) {
        const auto t = p607_f::tokens(l);
        CAPTURE(l);
        REQUIRE(t.size() == 5U);
        REQUIRE(w.meta.count(t[3]) == 1U);
        CHECK(w.meta.at(t[3]) == t[4]);
    }
}
void identity_case(const std::string& name, const std::string& path) {
    CAPTURE(name);
    auto want = with_prefix(p607_f::identity_golden(), name + " ");
    std::erase_if(want, [](const std::string& l) { return p607_f::moved_by_p607b(l) || l.find(" table layer ") != std::string::npos; });   // P6-07a: table layer holds the new layer   // P6-07b 11.1: the golden is not re-recorded
    same_lines(p609a_identity::narrowed(p607_f::identity_lines(name, path, p607_f::identity_blocks(name))), p609a_identity::narrowed(want), "identity " + name);   // P6-09a 20.2 step 9
}

}  // namespace

TEST_SUITE("hooks") {

TEST_CASE("P6-07 6.1, 8, 9.3, 11: the golden's constants, codes, fields, meta keys and catalogue are the spec's") {
    CHECK(golden_value("constant version ") == p607_f::VERSION);
    CHECK(golden_value("constant schema ") == d(p607_f::SCHEMA));
    CHECK(golden_value("constant report_header ") == p607_f::REPORT_HEADER);
    CHECK(golden_value("constant streams ") == d(p607_f::STREAMS));
    CHECK(golden_value("constant empty_world_pages ") == d(p607_f::EMPTY_WORLD_PAGES));
    CHECK(golden_value("constant ddl_statements ") == d(p607_f::DDL_STATEMENTS));
    CHECK(golden_value("constant stage ") == p607_f::STAGE);
    CHECK(golden_value("constant stage_index ") == d(p607_f::STAGE_INDEX));
    CHECK(golden_value("constant template_count ") == d(p607_f::TEMPLATE_MAX));   // P6-08a [r2]: 26
    CHECK(golden_value("constant schema_refusal ") == p607_f::SCHEMA_REFUSAL);
    std::vector<std::string> codes;
    for (int k = 1; k <= 3; ++k) codes.push_back("code class " + d(k) + " " + underscored(p607_f::class_words()[static_cast<std::size_t>(k)]));
    for (int k = 1; k <= 2; ++k) codes.push_back("code chronicle_kind " + d(k) + " " + underscored(p607_f::kind_words()[static_cast<std::size_t>(k)]));
    for (int k = 1; k <= 4; ++k) codes.push_back("code chronicle_state " + d(k) + " " + p607_f::state_words()[static_cast<std::size_t>(k)]);
    for (const auto& [n, w] : std::vector<std::pair<int, const char*>>{{11, "road"}, {12, "chronicle"}, {20, "event"}, {21, "prize"}, {22, "book"}, {23, "copy"}}) {
        codes.push_back("code type " + d(n) + " " + w);
    }
    same_lines(codes, with_prefix(golden(), "code "), "codes");
    std::vector<std::string> f;
    for (const auto& x : p607_f::fields()) f.push_back("field " + std::string(x.name) + " " + d(x.lo) + " " + d(x.hi) + " " + d(x.shipped));
    same_lines(f, with_prefix(golden(), "field "), "fields");
    std::vector<std::string> m;
    for (const auto& k : p607_f::meta_keys()) m.push_back("meta_key " + k);
    same_lines(m, with_prefix(golden(), "meta_key "), "meta keys");
    std::vector<std::string> t;
    for (const p607_f::Template& x : p607_f::catalogue()) {
        std::string ps;
        for (const auto& p : x.params) ps += (ps.empty() ? "" : ",") + std::string(p.key) + ":" + d(p.type);
        t.push_back("template " + d(x.number) + " " + x.key + " class " + d(x.cls) + " form " + x.form + " target " + d(x.target_type) + " cap " +
                    d(x.cap) + " params " + ps);
    }
    same_lines(t, with_prefix(golden(), "template "), "catalogue");
    // every reader check of 12 has a corrupt copy
    std::vector<std::string> checks;
    for (const auto& c : p607_f::corruptions()) checks.push_back(c.name.substr(0, 2));
    for (int k = 0; k <= 6; ++k) CHECK_MESSAGE(std::count(checks.begin(), checks.end(), "C" + d(k)) >= 1, "C" << k);
    for (int k = 0; k <= 9; ++k) CHECK_MESSAGE(std::count(checks.begin(), checks.end(), "H" + d(k)) >= 1, "H" << k);
    // the world cases of 18.4
    for (const char* c : {"hooks-small-0-512", "hooks-small-1-512", "hooks-small-2-512", "hooks-small-3-512", "hooks-small-4-512", "shipped-0-1024",
                          "shipped-1-1024"}) {
        CHECK_MESSAGE(with_prefix(golden(), "case " + std::string(c) + " rows ").size() == 1U, c);
    }
}

TEST_CASE("P6-07 15 invariant 1, 18.4: the identity golden on roads-sea 8 at 512") {
    // runs on 0.50.0 (the recording's generator) and, after integration, on 0.51.0: the lines must not move
    identity_case("roads-sea-8-512", p607api::generated(8, 512, p607api::sea_content(), "sea-8-512"));
}

TEST_CASE("P6-07 18.4: world cases hooks-small 0 to 4 at 512") {
    P607_REQUIRE_INTEGRATED();
    for (std::uint64_t s = 0; s <= 4; ++s) {
        const std::string name = "hooks-small-" + std::to_string(s) + "-512";
        world_case(name, p607api::generated(s, 512, p607api::hooks_small(), "small-" + std::to_string(s)));
    }
}

}  // TEST_SUITE

TEST_SUITE("hooks-slow" * doctest::skip()) {

TEST_CASE("P6-07 18.1 item 7: world cases and identity of shipped 0 and 1 at 1024") {
    for (std::uint64_t s = 0; s <= 1; ++s) {
        const std::string name = "shipped-" + std::to_string(s) + "-1024";
        const std::string path = p607api::generated(s, 1024, p607api::shipped(), name);
        identity_case(name, path);   // also before integration (0.50.0 is the recording's generator)
        if (!p607api::live()) continue;
        world_case(name, path);
        for (const auto& bad : p607_f::stored_problems(p607_f::read_world(path), p607_f::shipped_tuning())) FAIL_CHECK(bad);
    }
}

TEST_CASE("P6-07 18.1 item 7: the invariants on shipped 3 at 2048") {
    P607_REQUIRE_INTEGRATED();
    const std::string path = p607api::generated(3, 2048, p607api::shipped(), "shipped-3-2048", 4);
    const p607_f::WorldRows w = p607_f::read_world(path);
    for (const auto& bad : p607_f::stored_problems(w, p607_f::shipped_tuning())) FAIL_CHECK(bad);
    CHECK(p607api::index_problem(path).empty());
    const std::string rep = p607_f::report_of(path);
    CHECK(p607_f::report_block(rep, "chronicles") == p607_f::chronicle_block(w));
    CHECK(p607_f::report_block(rep, "quest_hooks") == p607_f::hooks_block(w));
}

}  // TEST_SUITE
