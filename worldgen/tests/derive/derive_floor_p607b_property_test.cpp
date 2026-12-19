// P6-07b findable floor and hook polish (docs/specs/p6-07b-findable-floor.md r3) 14.1 item 6, CTest entry
// `worldgen-tests-floor-property`: the invariants of 11 on shipped seeds 0 to 9 at 512 (each against the same seed
// generated with the ten and five new fields at 0, the 0.51.0 rules) and on the fixtures of 14.3; determinism and
// `--threads 1`.
//
// Every case needs generator 0.53.0 and UNMAPPED_P607B_API; before integration each returns with a MESSAGE. Invariant 4
// (the pick is the minimum of 4.4's key) is checked by the grids (unit test) and by the golden's picks, which the
// reference recomputes; invariant 8 is left to the P6-04a and P6-07 property entries, which run on shipped 0.53.0 worlds
// (their 8.4-based recomputation does not apply to a floor world; see docs/reviews/p6-07b-tests-notes.md).

#include <doctest/doctest.h>

#include <string>

#include "../db_test_support.hpp"
#include "p6_07b_api.hpp"

namespace {

using p607b_f::d;
using p607b_f::I64;

void check_world(const std::string& now, const std::string& old, const std::map<std::string, I64>& hooks, bool shipped) {
    CAPTURE(now);
    const p604a_f::WorldRows w = p604a_f::read_world(now);
    for (const auto& b : p607b_f::floor_count_problems(w)) FAIL_CHECK(b);   // 2, 4.8
    for (const auto& b : p607b_f::identity_problems(now, old)) FAIL_CHECK(b);   // 1, 5
    for (const auto& b : p607b_f::origin_problems(now, old)) FAIL_CHECK(b);   // 6
    for (const auto& b : p607b_f::report_problems(now)) FAIL_CHECK(b);   // 10
    if (shipped) {
        // 2 (hard with shipped tuning): at least N findables, floor_short 0 (FF1)
        CHECK(p607b_f::findable_count(w) >= p607b_f::meta_int(w.meta, "prizes.floor_findables"));
        CHECK(p607b_f::meta_int(w.meta, "prizes.floor_short") == 0);
        for (const auto& b : p607b_f::hooked_problems(now, p607_f::shipped_caps().at(25))) FAIL_CHECK(b);   // 3
        for (const auto& b : p607b_f::polish_problems(now, hooks)) FAIL_CHECK(b);   // 7
    }
}

}  // namespace

TEST_SUITE("floor") {

TEST_CASE("P6-07b 11: invariants on shipped seeds 0 to 9 at 512, against the 0.51.0 rules of the same seed") {
    P607B_REQUIRE_INTEGRATED();
    const auto hooks = p607bapi::hooks_of_content(p607bapi::shipped());
    const auto old_content = p607bapi::old_rules(p607bapi::shipped());
    for (std::uint64_t s = 0; s <= 9; ++s) {
        const std::string tag = d(static_cast<I64>(s)) + "-512";
        check_world(p607bapi::generated(s, 512, p607bapi::shipped(), "shipped-" + tag), p607bapi::generated(s, 512, old_content, "old-" + tag), hooks, true);
    }
}

TEST_CASE("P6-07b 11: invariants on the fixtures of 14.3 (floor-small, floor-miss, hooks-polish 0 to 2 at 512)") {
    P607B_REQUIRE_INTEGRATED();
    for (std::uint64_t s = 0; s <= 2; ++s) {
        const std::string n = d(static_cast<I64>(s));
        check_world(p607bapi::generated(s, 512, p607bapi::floor_small(), "small-" + n),
                    p607bapi::generated(s, 512, p607bapi::old_rules(p607bapi::floor_small()), "small-old-" + n), {}, false);
        check_world(p607bapi::generated(s, 512, p607bapi::floor_miss(), "miss-" + n),
                    p607bapi::generated(s, 512, p607bapi::old_rules(p607bapi::floor_miss()), "miss-old-" + n), {}, false);
        const std::string pol = p607bapi::generated(s, 512, p607bapi::hooks_polish(), "polish-" + n);
        for (const auto& b : p607b_f::polish_problems(pol, p607bapi::hooks_of_content(p607bapi::hooks_polish()))) FAIL_CHECK(b);
    }
}

TEST_CASE("P6-07b 13: determinism, and --threads 1 against the default thread count") {
    P607B_REQUIRE_INTEGRATED();
    const std::string a = p607bapi::generated(2, 512, p607bapi::floor_small(), "det-a", 1);
    const std::string b = p607bapi::generated(2, 512, p607bapi::floor_small(), "det-b", 1);
    const std::string c = p607bapi::generated(2, 512, p607bapi::floor_small(), "det-c", 4);
    CHECK(dbtest::read_file(a) == dbtest::read_file(b));
    CHECK(dbtest::read_file(a) == dbtest::read_file(c));
}

}  // TEST_SUITE
