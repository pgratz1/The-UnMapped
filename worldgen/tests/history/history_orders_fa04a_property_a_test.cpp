// Spec FA-04a (docs/specs/fa-04a-orders-in-battle.md r1) 14.1 and 14.2 item 14, part a: orders-small on seeds 0 to 9
// and orders-forced seed 0 at 512 (the invariants of 6 and FA-04 16, the golden cases' stats of fa-04a-orders.txt),
// zero (I0, 6 item 12), the four fields of 7.1 at 0 against the world without the orders' view (6 item 1), and the
// resume (P3-04 16.3) on a world whose battles carry an order's term. Every case starts with FA04A_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>

#include "fa_04a_property_common.hpp"

TEST_SUITE("history") {

TEST_CASE("FA-04a 6, 14.2 item 14: orders-small on seeds 0 to 9 and orders-forced seed 0 at 512") {
    FA04A_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (std::uint64_t seed = 0; seed <= 9; ++seed) {
        const std::string path = fa04aapi::generated(seed, 512, fa04aapi::small_content(), "small");
        const auto w = fa04a_prop::check_world(path, fa04aapi::small_content(), "orders-small seed " + std::to_string(seed),
                                               seed < 2);
        if (seed <= 4) fa04a_prop::golden_case("orders-small-" + std::to_string(seed) + "-512", w);
        for (const std::string& p : fa04a_prop::paths_of(w)) seen.insert(p);
    }
    const auto w = fa04a_prop::check_world(fa04aapi::generated(0, 512, fa04aapi::forced_content(), "forced"),
                                           fa04aapi::forced_content(), "orders-forced seed 0", false);
    fa04a_prop::golden_case("orders-forced-0-512", w);
    for (const std::string& p : fa04a_prop::paths_of(w)) seen.insert(p);
    MESSAGE("paths:" << fa04a_prop::joined(seen));
    CHECK(seen.count("battle cites a 136") == 1U);
}

TEST_CASE("FA-04a 6 item 12 (I0): with `zero` no order row or event, and the history equals the world without the view") {
    FA04A_REQUIRE_INTEGRATED();
    const std::string path = fa04aapi::generated(0, 512, fa04aapi::zero_content(), "zero");
    const fa04_check::World w = fa04_check::rows_of(path);
    CHECK(w.orders.empty());
    CHECK(w.order_events().empty());
    CHECK(w.order_rows("serves").empty());
    fa04a_prop::golden_case("zero-0-512", w);
    const std::string without = fa04aapi::world_without_order_view(0, 512, fa04aapi::zero_content(), "zero");
    if (without.empty()) {
        MESSAGE("I0: no world without the orders' view (integration item 2 of fa_04a_api.hpp): comparison not run");
        return;
    }
    fa04a_prop::same_tables(path, without);
}

TEST_CASE("FA-04a 6 item 1: with the four fields at 0 every battle is as with set_orders(nullptr)") {
    FA04A_REQUIRE_INTEGRATED();
    const worldgen::data::ContentSet c = fa04aapi::small_fields_zero();
    for (std::uint64_t seed = 0; seed <= 2; ++seed) {
        const std::string path = fa04aapi::generated(seed, 512, c, "small-fields0");
        const fa04_check::World w = fa04_check::rows_of(path);
        CHECK(w.of("order_fought").empty());   // no term, no record (1.2), no 137 (2)
        for (const std::int64_t b : fa04a_check::battles(w)) {
            for (const std::int64_t x : w.causes(b)) CHECK(w.key(x) != "order_founded");
        }
        const std::string without = fa04aapi::world_without_order_view(seed, 512, c, "small-fields0");
        if (without.empty()) {
            MESSAGE("6 item 1: no world without the orders' view: comparison not run");
            return;
        }
        fa04a_prop::same_tables(path, without);
    }
}

TEST_CASE("FA-04a 14.2 item 14: resume (P3-04 16.3) equals the generated world with orders in battle") {
    FA04A_REQUIRE_INTEGRATED();
    // P3-04 16.3 resumes from a chronology world (the only resume point), so the records of 1.6 are rebuilt with the
    // whole history: a record cannot straddle the resume point (reading T-A9). The worlds here hold battles citing
    // orders and 137s.
    for (std::uint64_t seed = 1; seed <= 2; ++seed) {
        const std::string path = fa04aapi::generated(seed, 512, fa04aapi::small_content(), "small");
        const auto w = fa04_check::rows_of(path);
        MESSAGE("seed " << seed << ":" << fa04a_prop::stats_line(w));
        fa04a_prop::same_tables(path, fa04aapi::resumed(seed, 512, fa04aapi::small_content(), "small-resume", 0));
    }
}

}  // TEST_SUITE
