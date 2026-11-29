// Spec P5-11a (docs/specs/p5-11a-artifact-followups.md r1) 16 item 8, part b, and 14, 17: the invariants of 13 on the
// shipped data at 512 (seeds 0 to 9); determinism (artifacts-small-a twice and with 1 and 4 threads); I3 (14: with
// cast_max_permille 0 no event 119 and no cast-out epithet, and the history tables do not depend on the other cast_*
// fields: two worlds that differ only in them are equal table for table); I4 (with corrupt_ruler_sack_permille 0 no
// sacked cites an event 117); resume (P3-04 16.3) of an artifacts-small-a world whose history holds a casting-out; the
// golden file p5-11a-followups.txt (events 119 and the stats of 8.7, written by the reference); and the slow suite
// artifacts-p511a-slow: the shipped data at 1024 on seeds 0 to 19 and `--event-intensity turbulent` on seeds 0 to 4.
// Every case starts with P511A_REQUIRE_INTEGRATED().
//
// The other half of I3 (the tables equal those of the same build with the test removed) needs such a build: the
// reference's I3 replay (p5_11a_followups_reference.py fixtures) checks it.

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "../p3_01_history_support.hpp"
#include "p3_04_engine_api.hpp"
#include "p3_04_engine_support.hpp"
#include "p5_03_relations_runs.hpp"
#include "p5_11_property_common.hpp"
#include "p5_11a_checks.hpp"

namespace {

namespace fs = std::filesystem;

void check_world(const std::string& path, const worldgen::data::ContentSet& content, const std::string& label) {
    CAPTURE(label);
    artifacts_prop::check_world(path, content, label);
    const p511_check::World w = artifacts_prop::rows_of(path);
    CHECK(p511a_check::violations(w, p511a_check::tuning_of(content)) == std::vector<std::string>{});
}
std::string stats_line(const p511_check::World& w) {
    std::string s;
    for (const auto& [k, v] : p511a_check::stats(w)) s += " " + k + "=" + std::to_string(v);
    return s;
}

const char* const HISTORY_TABLES[] = {"event", "event_participant", "event_cause", "event_value", "civilization",
                                      "settlement", "relation", "site", "monster", "figure", "faction", "artifact",
                                      "artifact_holding", "region_control"};

struct GCase {
    std::string name, data;
    std::uint64_t seed = 0;
    std::int64_t size = 0;
    std::map<std::string, std::string> tables;
    std::vector<std::pair<std::string, std::int64_t>> stats;
};
fs::path golden_path() { return history_test::source_root() / "worldgen" / "tests" / "golden" / "p5-11a-followups.txt"; }
std::vector<GCase> golden() {
    std::vector<GCase> out;
    std::ifstream f(golden_path(), std::ios::binary);
    std::string line;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream s(line);
        std::string head;
        s >> head;
        if (head == "case") {
            GCase c;
            s >> c.name >> c.seed >> c.size >> c.data;
            out.push_back(c);
        } else if (head == "table" && !out.empty()) {
            std::string t, hx;
            s >> t >> hx;
            out.back().tables[t] = hx;
        } else if (head == "stat" && !out.empty()) {
            std::string k;
            std::int64_t v = 0;
            s >> k >> v;
            out.back().stats.emplace_back(k, v);
        }
    }
    return out;
}
void check_golden_case(const GCase& c) {
    CAPTURE(c.name);
    const bool small = c.data == "artifacts-small-a";
    const std::string path = small ? p511aapi::generated(c.seed, c.size, p511aapi::artifacts_small_a(), "small-a")
                                   : p503run::world_path(c.seed, c.size);
    const p511_check::World w = artifacts_prop::rows_of(path);
    const auto e119 = w.of("artifact_cast_out");
    const std::set<std::int64_t> ids(e119.begin(), e119.end());
    std::vector<eng::Row> ev, cs;
    for (const auto& r : w.base.rows("event")) {
        if (ids.count(p511_check::I(r, 0)) != 0U) ev.push_back(r);
    }
    for (const auto& r : w.base.rows("event_cause")) {
        if (ids.count(p511_check::I(r, 0)) != 0U) cs.push_back(r);
    }
    CHECK(engine_test::table_hash(engine_test::columns_of("event"), ev) == c.tables.at("event_119"));
    CHECK(engine_test::table_hash(engine_test::columns_of("event_cause"), cs) == c.tables.at("event_cause_119"));
    CHECK(p511a_check::stats(w) == c.stats);
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("P5-11a 13, 16 item 8: the shipped data, seeds 0 to 9 at 512: the invariants") {
    P511A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string path = p503run::world_path(seed, 512);
        check_world(path, conflict_test::shipped(), "shipped seed " + std::to_string(seed));
        MESSAGE("shipped seed " << seed << ":" << stats_line(artifacts_prop::rows_of(path)));
    }
}

TEST_CASE("P5-11a 14: determinism: artifacts-small-a twice and with 1 and 4 threads gives the same tables") {
    P511A_REQUIRE_INTEGRATED();
    const std::string a = p511aapi::generated(4, 512, p511aapi::artifacts_small_a(), "small-a");
    const std::string b = p511aapi::generated(4, 512, p511aapi::artifacts_small_a(), "small-a-again");
    const std::string c = p511aapi::generated(4, 512, p511aapi::artifacts_small_a(), "small-a", 4);
    for (const char* t : HISTORY_TABLES) {
        CAPTURE(t);
        const auto ra = chrono_test::rows_of(chrono_test::open_world(a), t);
        CHECK(ra == chrono_test::rows_of(chrono_test::open_world(b), t));
        CHECK(ra == chrono_test::rows_of(chrono_test::open_world(c), t));
    }
}

TEST_CASE("P5-11a 14 I3: cast_max_permille 0: no 119, no cast-out epithet; the other cast_* fields change nothing") {
    P511A_REQUIRE_INTEGRATED();
    using p511aapi::V;
    const auto off = p511aapi::artifacts_small_a_with({{"cast_max_permille", V(0)}});
    const auto off2 = p511aapi::artifacts_small_a_with(
        {{"cast_max_permille", V(0)}, {"cast_out_permille", p511aapi::cast_roles(1000, 1000, 1000)},
         {"cast_reign_permille", V(1000)}, {"cast_skill_permille", V(1000)}, {"cast_slayer_permille", V(1000)}});
    for (const std::uint64_t seed : {0U, 3U}) {
        CAPTURE(seed);
        const std::string a = p511aapi::generated(seed, 512, off, "i3-off");
        const std::string b = p511aapi::generated(seed, 512, off2, "i3-off2");
        const p511_check::World w = artifacts_prop::rows_of(a);
        CHECK(w.of("artifact_cast_out").empty());
        for (const auto& [f, r] : w.base.figure) {
            const std::string ep = p511_check::S(*r, 2);
            CHECK((ep != "the Wise" && ep != "the Unbowed" && ep != "the Steadfast"));
        }
        CHECK(w.base.kid.count("artifact_cast_out") == 1U);   // the catalogue row is written
        for (const char* t : HISTORY_TABLES) {
            CAPTURE(t);
            CHECK(chrono_test::rows_of(chrono_test::open_world(a), t) == chrono_test::rows_of(chrono_test::open_world(b), t));
        }
        // the corruptions still happen where the test would have been made
        CHECK_FALSE(w.of("artifact_corrupted").empty());
    }
}

TEST_CASE("P5-11a 14 I4: corrupt_ruler_sack_permille 0: no sacked cites an event 117") {
    P511A_REQUIRE_INTEGRATED();
    using p511aapi::V;
    const auto off = p511aapi::artifacts_small_a_with({{"corrupt_ruler_sack_permille", V(0)}});
    for (const std::uint64_t seed : {0U, 1U, 2U}) {
        CAPTURE(seed);
        const p511_check::World w = artifacts_prop::rows_of(p511aapi::generated(seed, 512, off, "i4-off"));
        CHECK(p511a_check::stat(w, "sacks_by_corrupted_rulers") == 0);
        CHECK(p511a_check::violations(w, p511a_check::tuning_of(off)) == std::vector<std::string>{});
    }
}

TEST_CASE("P5-11a 16 item 8: resume (P3-04 16.3) gives the same world with a casting-out in its history") {
    P511A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string full = p511aapi::generated(seed, 512, p511aapi::artifacts_small_a(), "small-a");
        const p511_check::World w = artifacts_prop::rows_of(full);
        if (w.of("artifact_cast_out").empty()) continue;
        CAPTURE(seed);
        const std::string part = p511aapi::generated(seed, 512, p511aapi::artifacts_small_a(), "small-a", 1, "chronology");
        const eng::Tables resumed = eng::history_stage(
            p511aapi::artifacts_small_a(), eng::inputs_from_world(chrono_test::open_world(part), p511aapi::artifacts_small_a()));
        const eng::Tables stored = engine_test::tables_of_world(chrono_test::open_world(full));
        CHECK(resumed.event == stored.event);
        CHECK(resumed == stored);
        return;
    }
    FAIL("no artifacts-small-a seed 0 to 9 at 512 holds a casting-out: resume not run");
}

TEST_CASE("P5-11a 17: the artifacts-small-a cases of p5-11a-followups.txt (seeds 0 to 9 at 512)") {
    P511A_REQUIRE_INTEGRATED();
    if (!fs::exists(golden_path())) {
        MESSAGE("p5-11a-followups.txt absent (recorded at integration): skipped");
        return;
    }
    std::size_t k = 0;
    for (const GCase& c : golden()) {
        if (c.data != "artifacts-small-a" || c.size == 0) continue;
        ++k;
        check_golden_case(c);
    }
    if (k == 0U) MESSAGE("p5-11a-followups.txt holds no world case yet (fixture lines only before integration)");
}

}  // TEST_SUITE

TEST_SUITE("artifacts-p511a-slow" * doctest::skip()) {

TEST_CASE("P5-11a 13 (slow): the shipped data at 1024, seeds 0 to 19") {
    P511A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 20; ++seed) {
        const std::string path = p503run::world_path(seed, 1024);
        check_world(path, conflict_test::shipped(), "shipped 1024 seed " + std::to_string(seed));
        MESSAGE("shipped 1024 seed " << seed << ":" << stats_line(artifacts_prop::rows_of(path)));
    }
}

TEST_CASE("P5-11a 13 (slow): --event-intensity turbulent at 1024, seeds 0 to 4") {
    P511A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const std::string path =
            p511api::generated(seed, 1024, conflict_test::shipped(), "turbulent", 1, "", "turbulent");
        check_world(path, conflict_test::shipped(), "turbulent 1024 seed " + std::to_string(seed));
    }
}

TEST_CASE("P5-11a 17 (slow): the shipped case of p5-11a-followups.txt (seed 42 at 1024)") {
    P511A_REQUIRE_INTEGRATED();
    if (!fs::exists(golden_path())) return;
    for (const GCase& c : golden()) {
        if (c.data == "shipped") check_golden_case(c);
    }
}

}  // TEST_SUITE
