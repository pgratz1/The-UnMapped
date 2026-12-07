// Spec FA-04 (docs/specs/fa-04-knightly-orders.md r1) 19.2 item 16, part b: orders-small on seeds 5 to 9 at 512,
// orders-forced seed 0 and zero seed 0 (with the golden stats of fa-04-orders.txt), the I0 case (16 item 14: with
// `zero` the orders write nothing and the history equals a run without OrdersSubsystem), and the same world with 1 and
// 4 threads. Every case starts with FA04_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>

#include "fa_04_property_common.hpp"

TEST_SUITE("history") {

TEST_CASE("FA-04 16, 19.2 item 16: orders-small on seeds 5 to 9 at 512") {
    FA04_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (std::uint64_t seed = 5; seed <= 9; ++seed) {
        const std::string path = fa04api::generated(seed, 512, fa04api::small_content(), "small");
        const auto w = fa04_prop::check_world(path, fa04api::small_content(), "orders-small seed " + std::to_string(seed),
                                              false);
        for (const std::string& p : fa04_prop::paths_of(w)) seen.insert(p);
    }
    MESSAGE("paths:" << fa04_prop::joined(seen));
}

TEST_CASE("FA-04 16, 20: orders-forced seed 0 at 512, with the golden stats") {
    FA04_REQUIRE_INTEGRATED();
    const std::string path = fa04api::generated(0, 512, fa04api::forced_content(), "forced");
    const auto w = fa04_prop::check_world(path, fa04api::forced_content(), "orders-forced seed 0", false);
    fa04_prop::golden_case("orders-forced-0-512", w);
    // r2: the forced tuning founds a hunt order here (the reference's replay: one, fit 1); invariant 16 is checked by
    // check_world's violations
    std::int64_t hunts = 0;
    for (const std::int64_t e : w.of("order_founded")) hunts += w.v(e, "charge") == fa04api::HUNT ? 1 : 0;
    CHECK(hunts >= 1);
    MESSAGE("paths:" << fa04_prop::joined(fa04_prop::paths_of(w)));
}

TEST_CASE("FA-04 16 item 14 (I0): with `zero` the orders write nothing and the history equals a run without them") {
    FA04_REQUIRE_INTEGRATED();
    const std::string path = fa04api::generated(0, 512, fa04api::zero_content(), "zero");
    const fa04_check::World w = fa04_check::rows_of(path);
    CHECK(w.order_events().empty());
    CHECK(w.orders.empty());
    CHECK(w.seats.empty());
    CHECK(w.order_rows("sworn").empty());
    CHECK(w.order_rows("serves").empty());
    fa04_prop::golden_case("zero-0-512", w);
    // the catalogue rows of 136 to 141 are written whatever the tuning (16 item 14)
    for (const auto& [id, key] : fa04api::new_kinds()) {
        CAPTURE(key);
        CHECK(w.x.w.kid.count(key) == 1U);
        CHECK(w.x.w.kid.at(key) == id);
    }
    const std::string without = fa04api::world_without_orders(0, 512, fa04api::zero_content(), "fa04-zero-without");
    if (without.empty()) {
        MESSAGE("I0: no world without OrdersSubsystem (integration seam world_without_orders): comparison not run");
        return;
    }
    fa04_prop::same_tables(path, without);
}

TEST_CASE("FA-04 18: the same world with 1 and 4 threads") {
    FA04_REQUIRE_INTEGRATED();
    fa04_prop::same_tables(fa04api::generated(1, 512, fa04api::small_content(), "small"),
                           fa04api::generated(1, 512, fa04api::small_content(), "small", 4));
}

}  // TEST_SUITE
