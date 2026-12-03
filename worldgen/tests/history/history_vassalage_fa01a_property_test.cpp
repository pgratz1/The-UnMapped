// Spec FA-01a (docs/specs/fa-01a-vassalage-followups.md r1) tests 7.2 items 6 and 7, and 7.3's formula vectors:
//   - the vectors of worldgen/tests/golden/fa-01a-vassalage.txt (written by the reference's golden-fa01a) recomputed by
//     fa_01a_checks.hpp's port (runs before integration: it checks the port against the reference);
//   - item 6: seeds 0 to 9 at 512 with vassalage-small (FA-01a 3.1's fixture values) and with the shipped tuning:
//     both readers; FA-01's reader checks and invariants of 18 (fa_01_checks.hpp, with 7.4's fixes) and P5-11b's
//     (invariant 15); FA-01a's reader checks V9 and V14 and the invariants 6.1 to 6.6 on rows (fa_01a_checks.hpp);
//     every pinned event of 4.1 in the summary's chronicle; the paths the sample shows printed (releases of each
//     reason, refusals of motive 5, rebellions of motives 3, 6 and 7, crushed rebellions); I0 (6.7) with the zero
//     tuning, the three new fields at 0, against the build without the subsystem; one and four threads;
//   - item 7: the P3-04 16.3 resume (a world resumed from chronology equals the generated one: the replay rebuilds
//     refusals, last_refusal and last_service).
// Slow suite "vassalage-fa01a-slow" (run by slow-vassalage): the shipped tuning on seeds 0 to 19 at 1024. Every case
// but the vectors starts with FA01A_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "../db_test_support.hpp"
#include "../history_report_checks.hpp"
#include "fa_01a_checks.hpp"
#include "p3_04_engine_api.hpp"
#include "p5_11b_property_common.hpp"
#include "worldgen/core/sha256.hpp"
#include "worldgen/history/digest.hpp"

namespace {

namespace db = worldgen::db;
using hrtest::HistoryLevel;

std::set<std::string> paths_of(const fa01_check::World& w) {
    std::set<std::string> seen;
    for (const std::int64_t z : w.of("vassal_freed")) {
        if (w.val(z, "how") != 5) continue;
        for (const std::int64_t c : w.causes(z)) {
            if (w.key(c) == "vassal_joined_war") seen.insert("release for service");
            if (w.key(c) == "war_declared") seen.insert("release for its own wars");
        }
    }
    for (const std::int64_t e : w.of("vassal_refused")) seen.insert("refusal motive " + std::to_string(w.val(e, "motive")));
    for (const std::int64_t e : w.of("vassal_rebelled")) {
        seen.insert("rebellion motive " + std::to_string(w.val(e, "motive")));
        if (fa01a_check::rebellion_outcome(w, e) == "lost") seen.insert("rebellion lost");
    }
    return seen;
}
std::string stats_line(const fa01_check::World& w) {
    std::string s;
    for (const auto& [k, v] : fa01_check::stats(w)) s += " " + k + "=" + v;
    for (const auto& [k, v] : fa01a_check::stats(w)) s += " " + k + "=" + v;
    return s;
}
void check_world(const std::string& path, const worldgen::data::ContentSet& content, const std::string& label) {
    CAPTURE(label);
    const db::WorldReader r = chrono_test::open_world(path);
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(worldgen::history::read_history_tables(r).ok());
    const fa01_check::World w = fa01_check::rows_of(path);
    CHECK(fa01_check::reader_problems(w) == std::vector<std::string>{});
    CHECK(fa01a_check::reader_problems(w) == std::vector<std::string>{});
    CHECK(fa01_check::violations(w, fa01_check::tuning_of(content)) == std::vector<std::string>{});
    CHECK(fa01a_check::violations(w, fa01a_check::tuning_of(content)) == std::vector<std::string>{});
    p511b_prop::check_world(path, content, label);
    // 6.6: every pinned event is in the summary set
    const auto ids = fa01a_check::chronicle_ids(hrtest::lines_of(hrtest::report_of(path, HistoryLevel::summary)));
    for (const std::int64_t x : fa01a_check::pinned(w)) {
        CAPTURE(x);
        CHECK(ids.count(x) == 1U);
    }
    // Lead ruling L-A6: every pinned rebellion whose war has ended has that war's ending in the summary set
    const auto rebellions = w.of("vassal_rebelled");
    for (const std::int64_t x : fa01a_check::pinned(w)) {
        if (std::find(rebellions.begin(), rebellions.end(), x) == rebellions.end()) continue;
        const std::int64_t d = fa01a_check::rebellion_war(w, x);
        std::int64_t end = 0;   // the war row's until_event, of any kind (peace, war_won, truce, a conquest)
        for (const auto& rel : w.base.rows("relation")) {
            if (d != 0 && fa01_check::S(rel, 4) == "war" && fa01_check::I(rel, 7) == d && !fa01_check::null_at(rel, 6)) {
                end = fa01_check::I(rel, 8);
            }
        }
        CAPTURE(x);
        CAPTURE(end);
        if (end != 0) CHECK(ids.count(end) == 1U);
    }
    MESSAGE(label << ":" << stats_line(w));
}
void same_tables(const std::string& a, const std::string& b) {
    for (const char* t : p511b_prop::HISTORY_TABLES) {
        CAPTURE(t);
        CHECK(chrono_test::rows_of(chrono_test::open_world(a), t) == chrono_test::rows_of(chrono_test::open_world(b), t));
    }
    for (const char* t : {"region_name", "book", "beast_population", "race_relation", "settlement_race", "settlement_census"}) {
        CAPTURE(t);
        CHECK(chrono_test::rows_of(chrono_test::open_world(a), t) == chrono_test::rows_of(chrono_test::open_world(b), t));
    }
}
std::vector<std::string> golden_lines() {
    std::ifstream in(history_test::source_root() / "worldgen" / "tests" / "golden" / "fa-01a-vassalage.txt", std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing golden/fa-01a-vassalage.txt");
    std::vector<std::string> out;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line[0] != '#') out.push_back(line);
    }
    return out;
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-01a 7.3: the reference's formula vectors equal the C++ port's") {
    const auto v = fa01a_f::vectors();
    std::int64_t seen = 0;
    for (const std::string& line : golden_lines()) {
        std::istringstream in(line);
        std::string tag, name, count, sha;
        in >> tag >> name >> count >> sha;
        if (tag != "vector") continue;
        CAPTURE(name);
        const auto it = v.find(name);
        REQUIRE(it != v.end());
        std::string text;
        for (const std::string& x : it->second) text += x + "\n";
        CHECK(std::to_string(it->second.size()) == count);
        CHECK(worldgen::sha256_hex(text) == sha);
        ++seen;
    }
    CHECK(seen == static_cast<std::int64_t>(v.size()));
}

TEST_CASE("FA-01a 6, 7.2 item 6: vassalage-small on seeds 0 to 9 at 512") {
    FA01A_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string path = fa01aapi::generated(seed, 512, fa01aapi::small_content(), "small");
        check_world(path, fa01aapi::small_content(), "fa01a vassalage-small seed " + std::to_string(seed));
        const auto p = paths_of(fa01_check::rows_of(path));
        seen.insert(p.begin(), p.end());
    }
    for (const char* p : {"release for service", "release for its own wars", "refusal motive 5", "rebellion motive 3",
                          "rebellion motive 6", "rebellion motive 7", "rebellion lost"}) {
        if (seen.count(p) == 0U) MESSAGE("vassalage-small seeds 0 to 9 show no '" << std::string(p) << "' (reported, not failed)");
    }
}

TEST_CASE("FA-01a 6, 7.2 item 6: the shipped tuning on seeds 0 to 9 at 512") {
    FA01A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        check_world(fa01aapi::generated(seed, 512, fa01aapi::shipped(), "shipped"), fa01aapi::shipped(),
                    "fa01a shipped seed " + std::to_string(seed));
    }
}

TEST_CASE("FA-01a 6.7 (I0): the zero tuning with the new fields at 0 equals the build without the subsystem") {
    FA01A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 3; ++seed) {
        CAPTURE(seed);
        const std::string a = fa01aapi::generated(seed, 512, fa01aapi::zero_content(), "zero");
        const std::string b = fa01api::world_without_vassalage(seed, 512, fa01aapi::zero_content(), "fa01a-zero-off");
        same_tables(a, b);
        const fa01_check::World w = fa01_check::rows_of(a);
        for (const std::string& k : fa01api::kind_keys()) CHECK(w.of(k).empty());
        CHECK(w.vassal.empty());
    }
}

TEST_CASE("FA-01a 2.2: one and four threads give the same world (vassalage-small)") {
    FA01A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 2; ++seed) {
        const std::string a = fa01aapi::generated(seed, 512, fa01aapi::small_content(), "small", 1);
        const std::string b = fa01aapi::generated(seed, 512, fa01aapi::small_content(), "small", 4);
        CHECK(dbtest::read_file(a) == dbtest::read_file(b));
    }
}

TEST_CASE("FA-01a 1.7, 7.2 item 7: a world resumed from chronology equals the generated one") {
    FA01A_REQUIRE_INTEGRATED();
    // a seed whose history holds a counted refusal, a joined call (last_service) and a rebellion after them
    bool done = false;
    for (std::uint64_t seed = 0; seed < 10 && !done; ++seed) {
        const std::string path = fa01aapi::generated(seed, 512, fa01aapi::small_content(), "small");
        const fa01_check::World w = fa01_check::rows_of(path);
        bool refusal = false, joined = !w.of("vassal_joined_war").empty(), rebel = false;
        for (const std::int64_t e : w.of("vassal_refused")) refusal = refusal || w.val(e, "counted") == 1;
        for (const std::int64_t e : w.of("vassal_rebelled")) rebel = rebel || w.val(e, "motive") == fa01aapi::MOTIVE_DEFIANT;
        if (!(refusal && joined)) continue;
        CAPTURE(seed);
        if (!rebel) MESSAGE("seed " << seed << ": no rebellion of motive 7 (the resume still covers the bond fields)");
        same_tables(path, fa01api::resumed(seed, 512, fa01aapi::small_content(), "fa01a-small-resume", 0));
        done = true;
    }
    if (!done) MESSAGE("vassalage-small seeds 0 to 9 at 512 hold no counted refusal with a joined call: case not run (reported)");
}

}  // TEST_SUITE

TEST_SUITE("vassalage-fa01a-slow" * doctest::skip()) {

TEST_CASE("FA-01a 7.2 item 6 (slow): the shipped tuning on seeds 0 to 19 at 1024") {
    FA01A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 20; ++seed) {
        check_world(fa01aapi::generated(seed, 1024, fa01aapi::shipped(), "shipped"), fa01aapi::shipped(),
                    "fa01a shipped 1024 seed " + std::to_string(seed));
    }
}

}  // TEST_SUITE
