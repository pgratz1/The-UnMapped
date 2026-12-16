// P6-07 quest hooks and placed chronicles (docs/specs/p6-07-quest-hooks.md r2) 18.1 item 6, CTest entry
// `worldgen-tests-hooks-property-b`: invariants 1 to 7 of 15 on hooks-small seeds 0 to 9 at 512 (floor_hooks 200 and
// floor_templates 25, so every floor step runs and both shortfalls are stated; caps 2 on T16, T18 and T25 so caps
// bite), and each switch at 0 removing its rows (annals, rolls, plunder, floor).
//
// Every case needs generator 0.51.0 and UNMAPPED_P607_API; before integration each returns with a MESSAGE.

#include <doctest/doctest.h>

#include <map>
#include <string>

#include "p6_07_property_common.hpp"

using p607_f::I64;

TEST_SUITE("hooks") {

TEST_CASE("P6-07 15 invariants 1 to 7, 7.2: hooks-small seeds 0 to 9 at 512, the floor's steps and shortfalls") {
    P607_REQUIRE_INTEGRATED();
    const p607_f::Tuning t = p607api::hooks_tuning(p607api::hooks_small());
    REQUIRE(t.at("floor_hooks") == 200);
    REQUIRE(t.at("floor_templates") == 25);
    I64 short_hooks = 0, short_variety = 0, floor_rows = 0, capped = 0;
    for (std::uint64_t s = 0; s <= 9; ++s) {
        const std::string tag = "small-" + std::to_string(s);
        const std::string path = p607api::generated(s, 512, p607api::hooks_small(), tag);
        const std::string until = p607api::generated_until(s, 512, p607api::hooks_small(), tag + "-spellbooks", "spellbooks");
        p607_prop::check_world(path, until, t);
        const p607_f::WorldRows w = p607_f::read_world(path);
        short_hooks += std::stoll(w.meta.at("hooks.floor_short")) > 0 ? 1 : 0;
        short_variety += std::stoll(w.meta.at("hooks.variety_short")) > 0 ? 1 : 0;
        floor_rows += std::stoll(w.meta.at("hooks.floor_added"));
        capped += std::stoll(w.meta.at("hooks.capped"));
        // the stored caps are the fixture's
        REQUIRE(w.templates.has_value());
        for (const p607_f::TRow& r : *w.templates) CHECK(r.cap == (r.id == 16 || r.id == 18 || r.id == 25 ? 2 : p607_f::tpl(r.id).cap));
    }
    CHECK(short_hooks == 10);     // 200 hooks are out of reach at 512
    CHECK(short_variety == 10);   // so are 25 templates
    CHECK(floor_rows > 0);
    CHECK(capped > 0);
}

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

}  // TEST_SUITE
