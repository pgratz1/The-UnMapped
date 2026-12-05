// Spec FA-03 (docs/specs/fa-03-guilds.md r1) test 18.2 item 17, part d: the shipped data on seeds 5 to 9 at 512; guilds-forced; the `renegade` case (guilds-small with --races human,elf); the resume (P3-04 16.3); I0 (15 item 12); and the slow suite "guilds-slow" at 1024 (shipped seeds 0 to 19, civs4, --races human,elf,dwarf,faerie and goblin,orc, seeds 0 to 4 each). Each world: both readers,
// G1 to G12, the invariants of 15 on rows, the draw-level replay (reading F-T1) and the earlier stages' checks of 15
// item 11; the paths each world shows are printed. Every case starts with FA03_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>

#include "fa_03_property_common.hpp"

TEST_SUITE("history") {

TEST_CASE("FA-03 15, 18.2 item 17: shipped on seeds 5 to 9 at 512") {
    FA03_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (std::uint64_t seed = 5; seed <= 9; ++seed) {
        const std::string path = fa03api::generated(seed, 512, fa03api::shipped(), "shipped");
        const auto w = fa03_prop::check_world(path, fa03api::shipped(), "shipped seed " + std::to_string(seed));
        for (const std::string& p : fa03_prop::paths_of(w)) seen.insert(p);
    }
    MESSAGE("paths:" << fa03_prop::joined(seen));
}

TEST_CASE("FA-03 18.3: guilds-forced seed 0 and the renegade case at 512") {
    FA03_REQUIRE_INTEGRATED();
    const auto f = fa03_prop::check_world(fa03api::generated(0, 512, fa03api::forced_content(), "forced"),
                                          fa03api::forced_content(), "guilds-forced seed 0");
    MESSAGE("forced paths:" << fa03_prop::joined(fa03_prop::paths_of(f)));
    fa03_prop::golden_case("guilds-forced-0-512", f);   // 18.3
    // 18.3 `renegade`: no dark race present, so the war band and the coven are renegade (G-R2): founded with renegade
    // 1 among bright realms, and never in the end sweep (8; violations() checks both)
    const std::string path = fa03api::generated_races(0, 512, fa03api::small_content(), "renegade", "human,elf");
    const auto w = fa03_prop::check_world(path, fa03api::small_content(), "renegade seed 0");
    fa03_prop::golden_case("renegade-0-512", w);   // 18.3
    std::int64_t ren = 0;
    for (const std::int64_t e : w.of("guild_founded")) {
        const std::int64_t s = w.val(e, "guild_kind");
        CAPTURE(s);
        CHECK(w.val(e, "renegade") == ((s == 3 || s == 4) ? 1 : 0));
        ren += w.val(e, "renegade");
    }
    CHECK(ren == 2);
}

TEST_CASE("FA-03 18.2 item 17: a world resumed from chronology equals the generated one") {
    FA03_REQUIRE_INTEGRATED();
    bool done = false;
    for (std::uint64_t seed = 0; seed < 10 && !done; ++seed) {
        const std::string path = fa03api::generated(seed, 512, fa03api::small_content(), "small");
        const fa03_check::World w = fa03_check::rows_of(path);
        if (w.of("guild_founded").empty() || w.of("guild_house_moved").empty() || w.of("guild_driven_out").empty()) {
            continue;
        }
        CAPTURE(seed);
        fa03_prop::same_tables(path, fa03api::resumed(seed, 512, fa03api::small_content(), "small-resume", 0));
        done = true;
    }
    if (!done) MESSAGE("guilds-small seeds 0 to 9 at 512 hold no world with a founding, a house move and a bar: not run");
}

TEST_CASE("FA-03 15 item 12 (I0): with `zero` the guilds write nothing and the history equals a run without them") {
    FA03_REQUIRE_INTEGRATED();
    const std::string path = fa03api::generated(0, 512, fa03api::zero_content(), "zero");
    const fa03_check::World w = fa03_check::rows_of(path);
    CHECK(w.guilds().empty());
    CHECK(w.chapters().empty());
    CHECK(w.guild_events().empty());
    for (const auto& [sid, sp] : w.w.site) CHECK(fa03_check::I(*sp, 2) != fa03_check::HOUSE);
    for (const auto& [fid, fr] : w.w.figure) CHECK(fa03_check::I(*fr, 3) != fa03_check::FOUNDER);
    // the guild_kind rows are written whenever the stage runs (12.1)
    CHECK(w.gkind.size() == 6U);
    fa03_prop::golden_case("zero-0-512", w);   // 18.3
    const std::string without = fa03api::world_without_guilds(0, 512, fa03api::zero_content(), "zero-without");
    if (without.empty()) {
        MESSAGE("I0: no world without GuildsSubsystem (integration seam world_without_guilds): comparison not run");
        return;
    }
    fa03_prop::same_tables(path, without);
}

}  // TEST_SUITE

TEST_SUITE("guilds-slow" * doctest::skip()) {

TEST_CASE("FA-03 18.2 item 17 (slow): shipped at 1024, seeds 0 to 9") {
    FA03_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        fa03_prop::check_world(fa03api::generated(seed, 1024, fa03api::shipped(), "shipped"), fa03api::shipped(),
                               "shipped 1024 seed " + std::to_string(seed));
    }
}

TEST_CASE("FA-03 18.3 (slow): the golden case shipped-42-1024") {
    FA03_REQUIRE_INTEGRATED();
    const auto w = fa03_prop::check_world(fa03api::generated(42, 1024, fa03api::shipped(), "shipped"),
                                          fa03api::shipped(), "shipped 1024 seed 42");
    fa03_prop::golden_case("shipped-42-1024", w);
}

TEST_CASE("FA-03 18.2 item 17 (slow): shipped at 1024, seeds 10 to 19") {
    FA03_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 10; seed < 20; ++seed) {
        fa03_prop::check_world(fa03api::generated(seed, 1024, fa03api::shipped(), "shipped"), fa03api::shipped(),
                               "shipped 1024 seed " + std::to_string(seed));
    }
}

}  // TEST_SUITE

// FA-03 integration part 2: a suite of its own, so that the slow cases run as two CTest entries (slow-guilds took
// 906 s under load; worldgen/tests/CMakeLists.txt, slow-guilds and slow-guilds-b).
TEST_SUITE("guilds-b-slow" * doctest::skip()) {

TEST_CASE("FA-03 18.2 item 17 (slow): civs4 and the two one-sided race sets at 1024, seeds 0 to 4") {
    FA03_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        fa03_prop::check_world(fa03api::generated_civs4(seed, 1024, fa03api::shipped(), "civs4"), fa03api::shipped(),
                               "civs4 1024 seed " + std::to_string(seed));
        fa03_prop::check_world(fa03api::generated_races(seed, 1024, fa03api::shipped(), "bright", "human,elf,dwarf,faerie"),
                               fa03api::shipped(), "bright races 1024 seed " + std::to_string(seed));
        fa03_prop::check_world(fa03api::generated_races(seed, 1024, fa03api::shipped(), "dark", "goblin,orc"),
                               fa03api::shipped(), "dark races 1024 seed " + std::to_string(seed));
    }
}

}  // TEST_SUITE
