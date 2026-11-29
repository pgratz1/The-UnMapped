// Spec P5-11a (docs/specs/p5-11a-artifact-followups.md r1) test 16 items 4 and 7 on fixture H22 (h22-v13.toml, written
// by reference/p5_11a_h22_fixture.py from the reference's replay in H21's shape, artifacts-small-a on a conflict stress
// geography): the v13 header at both levels; every line of h22-v13.expected.txt in the report of its level (cut from
// p3_report_reference.py's v13 report of the fixture: the [artifacts] block with the count `cast out <k>`, the seats,
// the cast-out lines, the summary order of every rank and the full `corrupted:` lines with the 119s; the grouped
// chronicle lines of kinds 112, 114 and 115 (groups of 2, 3 and 6 or more); the realm lines with the collapsed
// `x<n> e<first> to e<last>` part and the `cast out` part; the [figures] lines with the reign tag of two corruptions
// and the deeds `corrupted by` and `cast out`; the chronicle lines of every 119 and of a 111 of each gift; the lines
// of events before a figure's epithet_event (6.2); the ten stats of 8.7); 13 item 7 (no epithet before the earning
// event; every grouped line of one kind and year) on the C++ report's own lines at both levels; and kind 119 in the
// browser group `artifacts` (10.1). Every case starts with P511A_REQUIRE_INTEGRATED().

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
#include "p5_11a_checks.hpp"

namespace {

namespace fs = std::filesystem;
namespace db = worldgen::db;
using hrtest::HistoryLevel;

const char* const H22 = "h22-v13";

fs::path dir() { return fs::path(UNMAPPED_P3_07_FIXTURE_DIR); }
bool present() { return fs::exists(dir() / (std::string(H22) + ".toml")) && fs::exists(dir() / "h22-v13.expected.txt"); }

const std::string& text(HistoryLevel level) {
    static std::map<int, std::string> cache;
    const int k = static_cast<int>(level);
    if (const auto it = cache.find(k); it == cache.end()) cache[k] = hrtest::report_of(hrtest::fixture_world(H22), level);
    return cache[k];
}
std::vector<std::string> lines(HistoryLevel level) { return hrtest::lines_of(text(level)); }

std::vector<std::pair<std::string, std::string>> expected() {
    std::ifstream in(dir() / "h22-v13.expected.txt", std::ios::binary);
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

TEST_CASE("P5-11a 8.1: the v13 header at both levels (H22)") {
    P511A_REQUIRE_INTEGRATED();
    REQUIRE(present());
    CHECK(lines(HistoryLevel::summary).at(0) == p511aapi::REPORT_HEADER_SPEC);
    CHECK(lines(HistoryLevel::full).at(0) == p511aapi::REPORT_HEADER_SPEC);
}

TEST_CASE("P5-11a 8, 6.2, 6.3: the reference's expected lines of H22 at both levels") {
    P511A_REQUIRE_INTEGRATED();
    REQUIRE(present());
    const std::vector<std::string> full = lines(HistoryLevel::full);
    const std::vector<std::string> summary = lines(HistoryLevel::summary);
    std::size_t k = 0, missing = 0, groups = 0;
    for (const auto& [level, want] : expected()) {
        ++k;
        const std::vector<std::string>& ls = level == "summary" ? summary : full;
        const bool found = std::find(ls.begin(), ls.end(), want) != ls.end();
        if (want.find(", e") != std::string::npos && want.find(" e") < want.find(", e")) ++groups;
        if (!found && missing++ < 12) {
            CAPTURE(level);
            CAPTURE(want);
            CHECK(found);
        }
    }
    CHECK(k > 100U);
    CHECK(groups > 0U);
    CHECK(missing == 0U);
}

TEST_CASE("P5-11a 13 item 7: no epithet before the earning event; grouped lines of one kind and year (H22)") {
    P511A_REQUIRE_INTEGRATED();
    REQUIRE(present());
    const db::WorldReader r = hrtest::open_world(hrtest::fixture_world(H22));
    const p511_check::World w = p511_check::world_of_file(r);
    CHECK_FALSE(p511a_check::epithet_events(w).empty());
    for (const HistoryLevel level : {HistoryLevel::full, HistoryLevel::summary}) {
        std::size_t checked = 0;
        CHECK(p511a_check::report_problems(w, lines(level), &checked) == std::vector<std::string>{});
        CHECK(checked > 0U);
    }
    // H22 is the reference's replay: its rows hold to 11 and 13 (the reference's check of the same rows)
    CHECK(p511a_check::reader_problems(w) == std::vector<std::string>{});
}

TEST_CASE("P5-11a 10.1: kind 119 in the browser group artifacts; ALL_GROUPS unchanged") {
    P511A_REQUIRE_INTEGRATED();
    CHECK(p511api::event_group_of("artifact_cast_out") == p511api::GROUP_ARTIFACTS);
    CHECK(p511api::all_groups() == p511api::ALL_GROUPS);
}

}  // TEST_SUITE
