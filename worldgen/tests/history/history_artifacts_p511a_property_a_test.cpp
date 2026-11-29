// Spec P5-11a (docs/specs/p5-11a-artifact-followups.md r1) 16 item 8, part a: the invariants of 13 (items 1, 2, 4, 5,
// 6 and 11's checks from rows: p5_11a_checks.hpp; item 8 through P5-11's and P5-08's checks, as amended) on
// artifacts-small-a (P5-11 4.6 with 9's three edits) at 512, seeds 0 to 9, the paths the stage must show over them,
// and 4a's place reads: Timeline::artifact_at and artifacts_placed give a cast-out artifact's definite place from its
// event to E. Item 3 (the replay of stream 130) and the height cell of 5.3 are the reference's replay
// (p5_11a_followups_reference.py fixtures and golden). Every case starts with P511A_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "p5_11_property_common.hpp"
#include "p5_11a_checks.hpp"

namespace p511a_prop {

// 13 items 1 to 8 on rows: P5-11's (as amended for 119), P5-08's and P5-11a's.
inline void check_world(const std::string& path, const worldgen::data::ContentSet& content, const std::string& label) {
    CAPTURE(label);
    artifacts_prop::check_world(path, content, label);
    const p511_check::World w = artifacts_prop::rows_of(path);
    CHECK(p511a_check::violations(w, p511a_check::tuning_of(content)) == std::vector<std::string>{});
}

inline std::set<std::string> paths_of(const p511_check::World& w) {
    std::set<std::string> seen;
    for (const std::int64_t e : w.of("artifact_cast_out")) {
        const std::int64_t r = w.val(e, "role");
        seen.insert(r == 1 ? "cast out ruler" : r == 3 ? "cast out general" : r == 4 ? "cast out hero" : "cast out ?");
        if (r == 3 || r == 4) seen.insert("cast out bearer");
        seen.insert(p511a_check::corruptions_of(w, w.one(e, "artifact"), e).empty() ? "cast out first"
                                                                                     : "cast out after corruption");
    }
    for (const auto& [k, v] : p511a_check::stats(w)) {
        if (k == "sacks_by_corrupted_rulers" && v > 0) seen.insert("C3 sack");
        if (k == "spoils_by_corrupted" && v > 0) seen.insert("C4 or C5 spoils");
        if (k == "betrayals_by_corrupted" && v > 0) seen.insert("C6 betrayal");
        if (k == "corruption_chain_max" && v >= 2) seen.insert("chain of two or more");
    }
    for (const std::int64_t e : w.of("artifact_made")) seen.insert("gift " + std::to_string(w.val(e, "gift")));
    for (const p511_check::Row& q : w.base.rows("relation")) {
        if (p511_check::S(q, 4) == "ruled" && w.key(p511_check::I(q, 7)) == "artifact_cast_out") {
            seen.insert("ruler named by the casting-out");
        }
    }
    return seen;
}

}  // namespace p511a_prop

TEST_SUITE("history") {

TEST_CASE("P5-11a 13, 16 item 8: artifacts-small-a, seeds 0 to 9 at 512: the invariants and the paths") {
    P511A_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string path = p511aapi::generated(seed, 512, p511aapi::artifacts_small_a(), "small-a");
        p511a_prop::check_world(path, p511aapi::artifacts_small_a(), "artifacts-small-a seed " + std::to_string(seed));
        const p511_check::World w = artifacts_prop::rows_of(path);
        for (const std::string& p : p511a_prop::paths_of(w)) seen.insert(p);
        std::string s;
        for (const auto& [k, v] : p511a_check::stats(w)) s += " " + k + "=" + std::to_string(v);
        MESSAGE("artifacts-small-a seed " << seed << ":" << s);
    }
    for (const char* p : {"cast out ruler", "cast out bearer", "cast out first", "cast out after corruption", "C3 sack",
                          "gift 1", "gift 2", "gift 3"}) {
        CAPTURE(p);
        CHECK(seen.count(p) == 1U);
    }
    for (const char* p : {"cast out general", "cast out hero", "C4 or C5 spoils", "C6 betrayal", "chain of two or more",
                          "ruler named by the casting-out"}) {
        if (seen.count(p) == 0U) MESSAGE("artifacts-small-a seeds 0 to 9 show no '" << p << "' (reported, not failed)");
    }
}

TEST_CASE("P5-11a 5.3, 16 item 4a: a cast-out artifact's place in the timeline from its event to E") {
    P511A_REQUIRE_INTEGRATED();
    std::size_t checked = 0;
    for (std::uint64_t seed = 0; seed < 3; ++seed) {
        CAPTURE(seed);
        const std::string path = p511aapi::generated(seed, 512, p511aapi::artifacts_small_a(), "small-a");
        const worldgen::db::WorldReader r = chrono_test::open_world(path);
        const p511_check::World w = p511_check::world_of_file(r);
        auto lh = worldgen::history::load_history(r);
        REQUIRE_MESSAGE(lh.ok(), (lh.ok() ? "" : lh.error().message));
        const worldgen::history::Timeline& t = lh.value().timeline;
        const std::int64_t E = w.base.end_year;
        for (const std::int64_t e : w.of("artifact_cast_out")) {
            const std::int64_t a = w.one(e, "artifact"), y = w.year(e);
            CAPTURE(a);
            const p511_check::Row* h1 = p511a_check::opened_by(w, a, e);
            REQUIRE(h1 != nullptr);
            for (const std::int64_t yy : {y, (y + E) / 2, E - 1}) {
                CAPTURE(yy);
                const p511api::Place got = p511api::artifact_at(t, a, yy);
                const p511api::Place want{p511api::LOST, p511api::ENTITY_REGION, p511_check::I(*h1, 6),
                                          p511_check::I(*h1, 7), p511_check::I(*h1, 8), p511_check::I(*h1, 9),
                                          p511_check::I(*h1, 10), p511_check::I(*h1, 11), y, e};
                CHECK(got == want);
                const auto placed = p511api::artifacts_placed(t, yy);
                CHECK(std::find(placed.begin(), placed.end(), a) != placed.end());
            }
            ++checked;
        }
    }
    CHECK(checked > 0U);
}

}  // TEST_SUITE
