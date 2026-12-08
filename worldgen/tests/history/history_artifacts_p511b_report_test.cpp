// Spec P5-11b (docs/specs/p5-11b-dark-deed.md r1) test 14 items 4 and 6 on fixture H23 (h23-v14.toml, written by
// reference/p5_11b_h23_fixture.py from the reference's replay in H22's shape: artifacts-small-a with every deed weight
// 1000 on a conflict stress geography, a deed of every kind and the tyranny fallback): the v14 header at both levels;
// every line of h23-v14.expected.txt in the report of its level (cut from p3_report_reference.py's v14 report of the
// fixture: the [artifacts] block with `dark deeds <k>` and 10.4's summary order, the chronicle lines of every event 117
// and of every deed event, the [figures] lines with `, then <word> e<id>` and ` (the Wise before e<id>)`, the twelve
// stats of 10.5); 11 item 7 and 5.4 on the C++ report's own lines at both levels (no epithet before the earning event,
// none at the 117 or 118 that earns it); the stats of 10.5 in order after P5-11a's at full; 8's checks on H23's rows;
// and kind 120 in the browser group `artifacts` (6.1). Every case starts with P511B_REQUIRE_INTEGRATED().
//
// What H23 lacks (printed by the script and named in docs/reviews/p5-11-tests-notes.md, P5-11b): a summary whose
// reservation replaces kept lines (10.4's order is checked by hand in history_artifacts_p511b_unit_test.cpp), a deed
// war that betrays an ally or whose call is joined, a C7 citation, a hero exiled by a deed, a deed claim of kind 39, a
// Q4 wait.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "../history_report_checks.hpp"
#include "../history_report_fixture.hpp"
#include "p5_11_property_common.hpp"
#include "p5_11b_checks.hpp"

namespace {

namespace fs = std::filesystem;
namespace db = worldgen::db;
using hrtest::HistoryLevel;

const char* const H23 = "h23-v14";

fs::path dir() { return fs::path(UNMAPPED_P3_07_FIXTURE_DIR); }
bool present() { return fs::exists(dir() / (std::string(H23) + ".toml")) && fs::exists(dir() / "h23-v14.expected.txt"); }

const std::string& text(HistoryLevel level) {
    static std::map<int, std::string> cache;
    const int k = static_cast<int>(level);
    if (const auto it = cache.find(k); it == cache.end()) cache[k] = hrtest::report_of(hrtest::fixture_world(H23), level);
    return cache[k];
}
std::vector<std::string> lines(HistoryLevel level) { return hrtest::lines_of(text(level)); }

std::vector<std::pair<std::string, std::string>> expected() {
    std::ifstream in(dir() / "h23-v14.expected.txt", std::ios::binary);
    std::vector<std::pair<std::string, std::string>> out;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        const std::size_t sp = line.find(' ');
        out.emplace_back(line.substr(0, sp), line.substr(sp + 1));
    }
    return out;
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("P5-11b 10.1: the v14 header at both levels (H23)") {
    P511B_REQUIRE_INTEGRATED();
    REQUIRE(present());
    CHECK(lines(HistoryLevel::summary).at(0) == p511bapi::REPORT_HEADER_SPEC);
    CHECK(lines(HistoryLevel::full).at(0) == p511bapi::REPORT_HEADER_SPEC);
}

TEST_CASE("P5-11b 10, 5.4, 6.2: the reference's expected lines of H23 at both levels") {
    P511B_REQUIRE_INTEGRATED();
    REQUIRE(present());
    const std::vector<std::string> full = lines(HistoryLevel::full);
    const std::vector<std::string> summary = lines(HistoryLevel::summary);
    std::size_t k = 0, missing = 0, deeds = 0, earlier = 0;
    for (const auto& [level, want] : expected()) {
        ++k;
        const std::vector<std::string>& ls = level == "summary" ? summary : full;
        const bool found = std::find(ls.begin(), ls.end(), want) != ls.end();
        if (want.find(", then ") != std::string::npos) ++deeds;
        if (want.find(" before e") != std::string::npos) ++earlier;
        if (!found && missing++ < 12) {
            CAPTURE(level);
            CAPTURE(want);
            CHECK(found);
        }
    }
    CHECK(k > 100U);
    CHECK(deeds > 0U);
    CHECK(earlier > 0U);
    CHECK(missing == 0U);
}

TEST_CASE("P5-11b 11 item 7, 5.4: no epithet before or at the earning event (H23, both levels)") {
    P511B_REQUIRE_INTEGRATED();
    REQUIRE(present());
    const db::WorldReader r = hrtest::open_world(hrtest::fixture_world(H23));
    const p511_check::World w = p511_check::world_of_file(r);
    for (const HistoryLevel level : {HistoryLevel::full, HistoryLevel::summary}) {
        std::size_t checked = 0;
        CHECK(p511b_check::report_problems(w, lines(level), &checked) == std::vector<std::string>{});
        CHECK(checked > 0U);
    }
    // H23 is the reference's replay: its rows hold to 8 (the reference's check of the same rows)
    CHECK(p511b_check::reader_problems(w) == std::vector<std::string>{});
    for (const std::int64_t d : {1, 2, 3, 4, 5, 6, 7}) {
        CAPTURE(d);
        CHECK(p511b_check::stat(w, "deeds_" + p511bapi::deed_words()[static_cast<std::size_t>(d - 1)]) > 0);
    }
}

TEST_CASE("P5-11b 10.5: the twelve stats in order after P5-11a's (full), none at summary (H23)") {
    P511B_REQUIRE_INTEGRATED();
    REQUIRE(present());
    const std::vector<std::string> full = lines(HistoryLevel::full);
    const auto at = std::find_if(full.begin(), full.end(),
                                 [](const std::string& l) { return l.rfind("battles_by_butchers = ", 0) == 0; });
    REQUIRE(at != full.end());
    auto it = at + 1;
    for (const std::string& key : p511bapi::stats_keys()) {
        CAPTURE(key);
        REQUIRE(it != full.end());
        CHECK(it->rfind(key + " = ", 0) == 0);
        ++it;
    }
    for (const std::string& l : lines(HistoryLevel::summary)) CHECK(l.rfind("dark_deeds = ", 0) != 0);
}

TEST_CASE("P5-11b 6.1: kind 120 in the browser group artifacts; ALL_GROUPS unchanged") {
    P511B_REQUIRE_INTEGRATED();
    CHECK(p511api::event_group_of("tyranny") == p511api::GROUP_ARTIFACTS);
    CHECK(p511api::all_groups() == p511api::ALL_GROUPS);
}

}  // TEST_SUITE
