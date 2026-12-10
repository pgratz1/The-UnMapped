// Spec FA-05 (docs/specs/fa-05-stage-close.md r1) 16.1 and 16.2 item 8, part a: orders-small on seeds 0 to 9 and
// orders-forced seed 0 at 512 (the invariants of 14 with FA-04a's and the earlier stages', the golden cases' lines of
// fa-05-close.txt), zero (I0: no order row, no battle names an order), C1's orders-late world (10) and orders-small
// with both fields at 0, and the resume (P3-04 16.3) on worlds whose battles name orders. Every case starts with
// FA05_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>

#include "fa_05_checks.hpp"

TEST_SUITE("history") {

TEST_CASE("FA-05 14, 16.2 item 8: orders-small on seeds 0 to 9 and orders-forced seed 0 at 512") {
    FA05_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (std::uint64_t seed = 0; seed <= 9; ++seed) {
        const std::string path = fa05api::generated(seed, 512, fa05api::small_content(), "small");
        const auto w = fa05_prop::check_world(path, fa05api::small_content(), "orders-small seed " + std::to_string(seed),
                                              seed < 2);
        if (seed <= 4) fa05_prop::golden_case("orders-small-" + std::to_string(seed) + "-512", w);
        for (const std::string& p : fa05_prop::paths_of(w)) seen.insert(p);
    }
    const auto w = fa05_prop::check_world(fa05api::generated(0, 512, fa05api::forced_content(), "forced"),
                                          fa05api::forced_content(), "orders-forced seed 0", false);
    fa05_prop::golden_case("orders-forced-0-512", w);
    for (const std::string& p : fa05_prop::paths_of(w)) seen.insert(p);
    MESSAGE("paths:" << fa04_prop::joined(seen));
    CHECK(seen.count("battle naming one order") + seen.count("battle_led naming one order") +
              seen.count("allied_battle naming one order") + seen.count("battle_at_pass naming one order") >= 1U);
}

TEST_CASE("FA-05 14 (I0): with `zero` no order row or event, and no battle names an order") {
    FA05_REQUIRE_INTEGRATED();
    const std::string path = fa05api::generated(0, 512, fa05api::zero_content(), "zero");
    const fa04_check::World w = fa04_check::rows_of(path);
    CHECK(w.orders.empty());
    CHECK(w.order_events().empty());
    for (const std::int64_t b : fa05_check::battles(w)) {
        CHECK(w.v(b, "ordered") == 0);
        CHECK(fa05_check::battle_orders(w, b).empty());
    }
    fa05_prop::golden_case("zero-0-512", w);
}

TEST_CASE("FA-05 10 (C1): orders-late at 512, seeds 0 to 2; every founding inside its realm's window (14 item 9)") {
    FA05_REQUIRE_INTEGRATED();
    std::int64_t late = 0;
    for (std::uint64_t seed = 0; seed <= 2; ++seed) {
        const auto w = fa05_prop::check_world(fa05api::generated(seed, 512, fa05api::late_content(), "late"),
                                              fa05api::late_content(), "orders-late seed " + std::to_string(seed), false);
        for (const std::int64_t e : w.of("order_founded")) {
            const auto rc = fa05_check::race_of(w, w.one(e, "civilization"));
            if (!rc.has_value()) continue;
            const auto race = w.x.race.find(*rc);
            if (race == w.x.race.end()) continue;
            const std::string key = p508_check::S(*race->second, 1);
            if (key == "human" || key == "orc") ++late;
        }
    }
    MESSAGE("L1, L2: orders founded by human or orc realms in orders-late 0 to 2 at 512: " << late << " (reported)");
}

TEST_CASE("FA-05 10, 11: orders-small with late_window 0 and hunt_seat_only 0 passes 14 without items 9 and 10") {
    FA05_REQUIRE_INTEGRATED();
    const worldgen::data::ContentSet c = fa05api::small_fields_zero();
    for (std::uint64_t seed = 0; seed <= 1; ++seed) {
        const auto w = fa05_prop::check_world(fa05api::generated(seed, 512, c, "small-fields0"), c,
                                              "orders-small fields 0 seed " + std::to_string(seed), false);
        MESSAGE("seed " << seed << ":" << fa05_prop::stats_line(w));
    }
}

TEST_CASE("FA-05 16.2 item 8: resume (P3-04 16.3) equals the generated world with battles naming orders") {
    FA05_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 1; seed <= 2; ++seed) {
        const std::string path = fa05api::generated(seed, 512, fa05api::small_content(), "small");
        const auto w = fa04_check::rows_of(path);
        MESSAGE("seed " << seed << ":" << fa05_prop::stats_line(w));
        fa05_prop::same_tables(path, fa05api::resumed(seed, 512, fa05api::small_content(), "small-resume", 0));
    }
}

}  // TEST_SUITE
