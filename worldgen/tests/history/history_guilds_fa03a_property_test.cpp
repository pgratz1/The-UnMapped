// Spec FA-03a (docs/specs/fa-03a-guild-followups.md r1) 7.2 item 11, part a, and the engine parts of items 2 to 7:
// guilds-small on seeds 0 to 9 at 512 and guilds-forced seed 0. Each world: both readers, G1 to G13, FA-03 15 and
// FA-03a 6 on rows (6.3 occasions recomputed from the log, 6.5 returns, 6.6 house towns, 6.7 pins, 6.8 names), the
// draw-level replay (streams 143 to 152, the record year of 1.2, chance_ppm of 1.4) and the earlier stages' checks; the
// golden stats of fa-03-guilds.txt's world cases. Item 2's edges (span 0 and margin 0 give FA-03's late year), 1.1 and
// 1.3 switched off, and the paths each world shows. Every case starts with FA03A_REQUIRE_INTEGRATED().
//
// The tables of each world are compared whole by the reference: UNMAPPED_FA03_KEEP_WORLDS=<dir>, then
// `fa_03_guilds_reference.py check-world <dir>/fa03a-small-<seed>-512.db --tuning guilds-small --replay` (0 differences).

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>

#include "fa_03a_property_common.hpp"

TEST_SUITE("history") {

TEST_CASE("FA-03a 6, 7.2 item 11: guilds-small on seeds 0 to 9 at 512") {
    FA03A_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (std::uint64_t seed = 0; seed <= 9; ++seed) {
        const std::string path = fa03aapi::generated(seed, 512, fa03aapi::small_content(), "small");
        const auto w = fa03a_prop::check_world(path, fa03aapi::small_content(), "guilds-small seed " + std::to_string(seed),
                                               seed < 3);
        fa03_prop::golden_case("guilds-small-" + std::to_string(seed) + "-512", w);   // FA-03 18.3 at 0.38.0
        for (const std::string& p : fa03a_prop::paths_of(w)) seen.insert(p);
    }
    // 3.1: guilds-small is made so that the new paths occur: required are the commonest, the rest printed
    for (const char* p : {"how 5", "towns 1", "fit recorded"}) {
        CAPTURE(p);
        CHECK(seen.count(p) == 1U);
    }
    MESSAGE("paths:" << fa03a_prop::joined(seen));
}

TEST_CASE("FA-03a 6: guilds-forced seed 0 at 512 (every driving-out and every return certain)") {
    FA03A_REQUIRE_INTEGRATED();
    const std::string path = fa03aapi::generated(0, 512, fa03aapi::forced_content(), "forced");
    const auto w = fa03a_prop::check_world(path, fa03aapi::forced_content(), "guilds-forced seed 0");
    fa03_prop::golden_case("guilds-forced-0-512", w);
    // 1.3 with return_permille 1000: every 134 whose bar ends before E - 1 and whose realm still lives unreached is
    // returned; reported as counts (a realm reached otherwise drops the entry)
    std::int64_t n134 = 0, n5 = 0;
    for (const std::int64_t e : w.of("guild_driven_out")) n134 += w.year(e) + 50 < w.E() - 1 ? 1 : 0;
    for (const std::int64_t e : w.of("chapter_opened")) n5 += w.val(e, "how") == 5 ? 1 : 0;
    MESSAGE("guilds-forced: 134 with a bar ending before E - 1: " << n134 << ", returns: " << n5);
    CHECK(n5 <= n134);
}

TEST_CASE("FA-03a 1.2, 7.2 item 2: span 0 and margin 0 give FA-03's late year; occasions and returns off") {
    FA03A_REQUIRE_INTEGRATED();
    const auto c = fa03aapi::small_with({{"record_span_permille", 0}, {"record_margin_years", 0}, {"occasion_years", 0},
                                         {"return_permille", 0}});
    for (std::uint64_t seed = 0; seed <= 2; ++seed) {
        const std::string path = fa03aapi::generated(seed, 512, c, "small-neutral");
        const auto w = fa03a_prop::check_world(path, c, "guilds-small neutral seed " + std::to_string(seed), false);
        const fa03_check::Limits l = fa03_check::limits_of(c);
        for (const std::int64_t e : w.of("guild_founded")) {
            CAPTURE(e);
            const std::int64_t s = w.val(e, "guild_kind");
            const std::int64_t yl = fa03_f::windows(w.E(), l.win.at(s).first, l.win.at(s).second).second;
            CHECK(l.rec_year(w.seed, s, w.E()) == yl);   // 1.2: Y_rec = Y_late
            if (w.val(e, "fit") == 8) CHECK(w.year(e) >= yl);
            CHECK(w.val(e, "occasion") == 0);             // 1.1 off
        }
        for (const std::int64_t e : w.of("chapter_opened")) CHECK(w.val(e, "how") != 5);   // 1.3 off
    }
}

TEST_CASE("FA-03a 1.2, 7.2 item 2: the record year is drawn once (a world resumed from chronology equals the generated one)") {
    FA03A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed <= 1; ++seed) {
        const std::string path = fa03aapi::generated(seed, 512, fa03aapi::small_content(), "small");
        fa03_prop::same_tables(path, fa03aapi::resumed(seed, 512, fa03aapi::small_content(), "small-resume", 0));
    }
}

}  // TEST_SUITE
