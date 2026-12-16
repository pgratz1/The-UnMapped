// P6-07 quest hooks and placed chronicles (docs/specs/p6-07-quest-hooks.md r2) 18.1 item 5, CTest entry
// `worldgen-tests-hooks-property-a`: invariants 1 to 7 of 15 on shipped seeds 0 to 9 at 512 (each against the
// `--until spellbooks` run of the same seed), the floor met or its shortfall stated with the shipped tuning, and
// invariant 8 (two runs identical, four threads for the earlier stages identical to one).
//
// Every case needs generator 0.51.0 and UNMAPPED_P607_API; before integration each returns with a MESSAGE.

#include <doctest/doctest.h>

#include <set>
#include <string>

#include "p6_07_property_common.hpp"

using p607_f::I64;

TEST_SUITE("hooks") {

TEST_CASE("P6-07 15 invariants 1 to 7: shipped seeds 0 to 9 at 512") {
    P607_REQUIRE_INTEGRATED();
    const p607_f::Tuning t = p607_f::shipped_tuning();
    for (std::uint64_t s = 0; s <= 9; ++s) {
        const std::string tag = "shipped-" + std::to_string(s) + "-512";
        const std::string path = p607api::generated(s, 512, p607api::shipped(), tag);
        const std::string until = p607api::generated_until(s, 512, p607api::shipped(), tag + "-spellbooks", "spellbooks");
        p607_prop::check_world(path, until, t);
        // 3 with the shipped tuning: at least floor_hooks hooks and floor_templates templates, or the shortfall stated
        const p607_f::WorldRows w = p607_f::read_world(path);
        REQUIRE(w.hooks.has_value());
        std::set<I64> templ;
        for (const auto& h : *w.hooks) templ.insert(h[1]);
        CHECK((static_cast<I64>(w.hooks->size()) >= t.at("floor_hooks") || w.meta.at("hooks.floor_short") != "0"));
        CHECK((static_cast<I64>(templ.size()) >= t.at("floor_templates") || w.meta.at("hooks.variety_short") != "0"));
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
