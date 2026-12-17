// P6-06 spellbooks (docs/specs/p6-06-spellbooks.md r1) 13 invariants on the fixture world spellbooks-small seeds 0 to 9
// at 512 and on each switch at 0 (16.1 items 2 and 9, CTest entry `worldgen-tests-spellbooks-property-b`); the slow
// suite `spellbooks-slow` adds shipped 3 at 2048 (16.5). Needs generator 0.49.0.

#include <doctest/doctest.h>

#include <set>
#include <string>

#include "p6_06_property_common.hpp"

TEST_SUITE("spellbooks") {

TEST_CASE("P6-06 13 invariants 1 to 6: spellbooks-small seeds 0 to 9 at 512") {
    P606_REQUIRE_INTEGRATED();
    const p606_f::Tuning t = p606api::spellbooks_tuning(p606api::spellbooks_small());
    for (std::uint64_t seed = 0; seed <= 9; ++seed) {
        const std::string tag = "small-" + std::to_string(seed);
        p606_prop::check_world(p606api::generated(seed, 512, p606api::spellbooks_small(), tag),
                               p606api::generated_until(seed, 512, p606api::spellbooks_small(), tag + "-marks", "marks"), t);
    }
}

TEST_CASE("P6-06 7, 16.1 item 2: each switch at 0 removes its place (spellbooks-small seed 1 at 512)") {
    P606_REQUIRE_INTEGRATED();
    const std::string base = p606api::generated(1, 512, p606api::spellbooks_small(), "small-1");
    const p606_f::WorldRows w0 = p606_f::read_world(base);
    REQUIRE(w0.sb.has_value());
    std::set<p606_f::I64> places, states;
    for (const auto& r : *w0.sb) {
        places.insert(r[2]);
        states.insert(r[3]);
    }
    // the base world holds places 1 to 4 and a plundered copy (the reference's dump of the 0.48.0 input)
    for (const int p : {1, 2, 3, 4}) CHECK(places.count(p) == 1U);
    CHECK(states.count(p606_f::COPY_PLUNDERED) == 1U);
    const std::vector<std::pair<std::string, int>> switches = {{"tomb_copy", p606_f::PLACE_TOMB}, {"guild_copy", p606_f::PLACE_GUILD},
                                                               {"lore_temple_copy", p606_f::PLACE_LORE_TEMPLE}, {"sanctum_copy", p606_f::PLACE_SANCTUM}};
    for (const auto& [field, place] : switches) {
        CAPTURE(field);
        const auto content = p606api::with_spellbooks(p606api::spellbooks_small(), {{field, 0}});
        const std::string path = p606api::generated(1, 512, content, "small-1-no-" + field);
        const p606_f::WorldRows w = p606_f::read_world(path);
        REQUIRE(w.sb.has_value());
        CHECK(w.meta.at("spellbooks." + field) == "0");
        for (const auto& r : *w.sb) CHECK(r[2] != place);
        p606_f::Tuning t = p606_f::shipped_tuning();
        t[field] = 0;
        // lead ruling L-B1: with tomb_copy 0 SP6 and invariant 3 are skipped and no place-2 row exists; the world must
        // hold a tomb whose dungeon goal is a book, so that the load below meets the case (audit A1)
        if (field == "tomb_copy") {
            bool book_goal = false;
            for (const auto& [site_id, goal] : w.dungeons) book_goal = book_goal || (site_id != 0 && goal.first == 3);
            CHECK_MESSAGE(book_goal, "spellbooks-small 1 at 512 with tomb_copy 0 has no tomb with a book goal");
        }
        for (const auto& bad : p606_f::stored_problems(w, t)) FAIL_CHECK(bad);
        CHECK(p606api::index_problem(path).empty());
    }
    // plunder 0: no plundered copy; remnant 0 with plunder 1 changes nothing here (no book loses every copy)
    const std::string np = p606api::generated(1, 512, p606api::with_spellbooks(p606api::spellbooks_small(), {{"plunder", 0}}), "small-1-no-plunder");
    const p606_f::WorldRows wp = p606_f::read_world(np);
    REQUIRE(wp.sb.has_value());
    for (const auto& r : *wp.sb) CHECK(r[3] != p606_f::COPY_PLUNDERED);
    CHECK(wp.meta.at(p606_f::META_LOST) == "0");
    CHECK(p606api::index_problem(np).empty());
    const std::string nr = p606api::generated(1, 512, p606api::with_spellbooks(p606api::spellbooks_small(), {{"remnant", 0}}), "small-1-no-remnant");
    const p606_f::WorldRows wr = p606_f::read_world(nr);
    REQUIRE(wr.sb.has_value());
    CHECK(*wr.sb == *w0.sb);
    CHECK(wr.meta.at("spellbooks.remnant") == "0");
}

}  // TEST_SUITE

TEST_SUITE("spellbooks-slow" * doctest::skip()) {

TEST_CASE("P6-06 13: shipped 3 at 2048") {
    P606_REQUIRE_INTEGRATED();
    const p606_f::Tuning t = p606api::spellbooks_tuning(p606api::shipped());
    p606_prop::check_world(p606api::generated(3, 2048, p606api::shipped(), "shipped-3-2048"),
                           p606api::generated_until(3, 2048, p606api::shipped(), "shipped-3-2048-marks", "marks"), t);
}

}  // TEST_SUITE
