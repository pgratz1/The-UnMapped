// P6-07 quest hooks and placed chronicles (docs/specs/p6-07-quest-hooks.md r2), CTest entry
// `worldgen-tests-hooks-property-c` (split from property_a and property_b for time, 18.5): 18.1 item 6, each switch at
// 0 removing its rows (annals, rolls, plunder, floor) on hooks-small seed 1 at 512, and 18.1 item 5, invariant 8 (two
// runs identical, four threads for the earlier stages identical to one).
//
// Every case needs generator 0.51.0 and UNMAPPED_P607_API; before integration each returns with a MESSAGE.

#include <doctest/doctest.h>

#include <map>
#include <string>

#include "p6_07_property_common.hpp"

using p607_f::I64;

TEST_SUITE("hooks") {

TEST_CASE("P6-07 8.2: each switch at 0 removes its rows") {
    P607_REQUIRE_INTEGRATED();
    for (const char* field : {"annals", "rolls", "plunder", "floor"}) {
        CAPTURE(field);
        const auto content = p607api::with_hooks(p607api::hooks_small(), {{field, 0}});
        const std::string tag = std::string("small-1-") + field + "-0";
        const std::string path = p607api::generated(1, 512, content, tag);
        const std::string until = p607api::generated_until(1, 512, content, tag + "-spellbooks", "spellbooks");
        const p607_f::Tuning t = p607api::hooks_tuning(content);
        p607_prop::check_world(path, until, t);
        const p607_f::WorldRows w = p607_f::read_world(path);
        REQUIRE(w.chronicles.has_value());
        REQUIRE(w.hooks.has_value());
        const std::string f = field;
        for (const auto& k : *w.chronicles) {
            if (f == "annals") CHECK(k[1] != p607_f::ANNALS);
            if (f == "rolls") CHECK(k[1] != p607_f::ROLL);
            if (f == "plunder") CHECK(k[7] != p607_f::PLUNDERED);
        }
        if (f == "floor") {
            for (const auto& h : *w.hooks) CHECK(h[14] == 0);
            CHECK(w.meta.at("hooks.floor_added") == "0");
            CHECK(w.meta.at("hooks.floor_short") == "0");
            CHECK(w.meta.at("hooks.variety_short") == "0");
        }
    }
}

TEST_CASE("P6-07 15 invariant 8: two runs identical; four threads for the earlier stages change nothing") {
    P607_REQUIRE_INTEGRATED();
    const std::string a = p607api::generated(3, 512, p607api::shipped(), "det-a");
    const std::string b = p607api::generated(3, 512, p607api::shipped(), "det-b");
    const std::string c = p607api::generated(3, 512, p607api::shipped(), "det-c", 4);
    p607_prop::check_determinism(a, b);
    p607_prop::check_determinism(a, c);
}

}  // TEST_SUITE
