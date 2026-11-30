// Spec P5-11b (docs/specs/p5-11b-dark-deed.md r1) 14 item 7, part a: the invariants of 11 (items 1, 3 to 5, 7's death
// causes and 8 on rows: p5_11b_checks.hpp, with P5-11's and P5-11a's checks as amended) on artifacts-small (P5-11 4.6
// with every deed weight 1000, 7) at 512, seeds 0 to 9, and the paths the stage must show over them. Items 2 and 6
// (the replays of streams 131, 132 and the rising q) are the reference's (p5_11b_dark_deed_reference.py fixtures and
// golden). Every case starts with P511B_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "p5_11b_property_common.hpp"

TEST_SUITE("history") {

TEST_CASE("P5-11b 11, 14 item 7: artifacts-small, seeds 0 to 9 at 512: the invariants and the paths") {
    P511B_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    std::int64_t deeds = 0;
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string path = p511bapi::generated(seed, 512, p511bapi::artifacts_small(), "small");
        p511b_prop::check_world(path, p511bapi::artifacts_small(), "artifacts-small seed " + std::to_string(seed));
        const p511_check::World w = artifacts_prop::rows_of(path);
        for (const std::string& p : p511b_prop::paths_of(w)) seen.insert(p);
        deeds += p511b_check::stat(w, "dark_deeds");
        // 11 item 1: every 117 has a deed (deeds are on for both tempers); dark_deeds counts every 117
        CHECK(p511b_check::stat(w, "dark_deeds") == static_cast<std::int64_t>(w.of("artifact_corrupted").size()));
        MESSAGE("artifacts-small seed " << seed << ":" << p511b_prop::stats_line(w));
    }
    CHECK(deeds > 0);
    std::size_t kinds = 0;
    for (const std::string& d : p511bapi::deed_words()) kinds += seen.count("deed " + d);
    CHECK(seen.count("deed tyranny") == 1U);
    CHECK(kinds >= 4U);   // with every weight 1000 most deeds occur in ten worlds; the rest are reported
    for (const std::string& d : p511bapi::deed_words()) {
        if (seen.count("deed " + d) == 0U) MESSAGE("artifacts-small seeds 0 to 9 show no deed " << d << " (reported)");
    }
    for (const char* p : {"deed exile of a general", "deed exile of a hero", "deed claim kind claim",
                          "deed claim kind claim_settlements", "deed war general appointed", "deed war call joined",
                          "deed war betrays an ally", "deed war fought", "deed in a quiet step",
                          "deed of a faith corruption", "tyranny act 1 or 2", "tyranny act 3 or 4"}) {
        if (seen.count(p) == 0U) MESSAGE("artifacts-small seeds 0 to 9 show no '" << p << "' (reported, not failed)");
    }
}

TEST_CASE("P5-11b 6.1: the catalogue rows of kind 120 and the appended values (an artifacts-small world)") {
    P511B_REQUIRE_INTEGRATED();
    const p511_check::World w =
        artifacts_prop::rows_of(p511bapi::generated(0, 512, p511bapi::artifacts_small(), "small"));
    REQUIRE(w.base.kid.count("tyranny") == 1U);
    CHECK(w.base.kid.at("tyranny") == p511bapi::K_TYRANNY);
    const std::int64_t k = p511bapi::K_TYRANNY;
    CHECK(w.base.role_seq.at(k) == std::map<std::string, std::int64_t>{{"civilization", 1}, {"ruler", 2}, {"artifact", 3}});
    CHECK(w.base.value_seq.at(k) == std::map<std::string, std::int64_t>{{"act", 1}});
    CHECK(w.base.value_seq.at(117).at("deed") == 2);
    CHECK(w.base.value_seq.at(82).at("driven") == 2);
    CHECK(w.base.value_seq.at(62).at("turned") == 4);
    CHECK(static_cast<std::int64_t>(w.base.key.size()) == p511bapi::KINDS_SPEC);
    for (const auto& r : w.base.rows("event_kind_role")) {
        if (p511_check::I(r, 0) != k) continue;
        const std::string role = p511_check::S(r, 2);
        CAPTURE(role);
        CHECK(p511_check::I(r, 4) == (role == "ruler" ? 0 : 1));   // min
        CHECK(p511_check::I(r, 5) == 1);                           // max
    }
}

}  // TEST_SUITE
