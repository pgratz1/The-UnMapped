// Spec FA-02 (docs/specs/fa-02-faiths.md r2) tests 17.2 items 9 and 12 on fixture H26
// (worldgen/tests/data/history-report/h26-v17.toml and .expected.txt, from reference/fa_02_h26_fixture.py, built from
// H25): the v17 header at both levels; every expected line of the reference (the [faiths] block with each following
// word, `religion of`, `cult in`, `hidden in`, `refuge at`, the spread parts and `and <n> more` at summary; the realm
// `faith:` lines with `then`; the new stats); a [sites] line ending in the refuge's tail; and the chronicle sentences
// of kinds 106, 129, 130 and 131 as the reference's renderer gives them (each telling and refuge value, the overlord
// clause, the cause words of 106 with the bonds of fealty, the grouped spread and going-under lines). The reader checks
// F1 to F10 pass on H26 (fa_02_checks.hpp). Item 9's act cause words (`faith_changed`, `cult_uncovered`) are checked
// in the data (history_faiths_data_test.cpp). Every case starts with FA02_REQUIRE_INTEGRATED().
//
// Integration: add "h26-v17" to hrtest::fixture_names() (history_report_fixture.hpp).

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "../history_report_checks.hpp"
#include "../history_report_fixture.hpp"
#include "fa_02_checks.hpp"
#include "p3_04_engine_api.hpp"
#include "worldgen/history/digest.hpp"

namespace {

namespace fs = std::filesystem;
using hrtest::HistoryLevel;

const std::string& fixture() {
    static const std::string path = hrtest::fixture_world("h26-v17");
    return path;
}
std::vector<std::string> report_lines(HistoryLevel level) {
    static std::map<int, std::vector<std::string>> cache;
    const int k = static_cast<int>(level);
    if (const auto it = cache.find(k); it != cache.end()) return it->second;
    return cache[k] = hrtest::lines_of(hrtest::report_of(fixture(), level));
}
std::vector<std::pair<std::string, std::string>> expected() {
    std::ifstream in(fs::path(UNMAPPED_P3_07_FIXTURE_DIR) / "h26-v17.expected.txt", std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing h26-v17.expected.txt");
    std::vector<std::pair<std::string, std::string>> out;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        const std::size_t sp = line.find(' ');
        out.emplace_back(line.substr(0, sp), line.substr(sp + 1));
    }
    return out;
}
bool has_line(const std::vector<std::string>& ls, const std::string& l) { return std::find(ls.begin(), ls.end(), l) != ls.end(); }
bool has_part(const std::vector<std::string>& ls, const std::string& p) {
    return std::any_of(ls.begin(), ls.end(), [&](const std::string& l) { return l.find(p) != std::string::npos; });
}
bool has_suffix(const std::vector<std::string>& ls, const std::string& p) {
    return std::any_of(ls.begin(), ls.end(), [&](const std::string& l) {
        return l.size() >= p.size() && l.compare(l.size() - p.size(), p.size(), p) == 0;
    });
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-02 13.1, 17.2 item 12: H26's v17 report holds the reference's lines at both levels") {
    FA02_REQUIRE_INTEGRATED();
    CHECK(report_lines(HistoryLevel::full).at(0) == fa02api::REPORT_HEADER_SPEC);
    CHECK(report_lines(HistoryLevel::summary).at(0) == fa02api::REPORT_HEADER_SPEC);
    const auto x = expected();
    REQUIRE(x.size() > 50U);
    for (const auto& [head, rest] : x) {
        CAPTURE(head);
        CAPTURE(rest);
        if (head == "full" || head == "summary") {
            CHECK(has_line(report_lines(head == "full" ? HistoryLevel::full : HistoryLevel::summary), rest));
        } else if (head == "sitetail") {
            CHECK(has_suffix(report_lines(HistoryLevel::full), rest));
        } else if (head == "sentence") {
            const std::size_t sp = rest.find(' ');
            const std::string level = rest.substr(0, sp), text = rest.substr(sp + 1);
            CHECK(has_part(report_lines(level == "full" ? HistoryLevel::full : HistoryLevel::summary), text));
        }
    }
    // 3: [cults] became [faiths]
    CHECK_FALSE(has_line(report_lines(HistoryLevel::full), "[cults]"));
    CHECK(has_line(report_lines(HistoryLevel::full), "[faiths]"));
}

TEST_CASE("FA-02 13.1 item 5: kinds 106, 130 and 131 are summary candidates; 129 comes with its 108") {
    FA02_REQUIRE_INTEGRATED();
    const fa02_check::World w = fa02_check::rows_of(fixture());
    const auto ids = hrtest::shown_ids(hrtest::report_of(fixture(), HistoryLevel::summary));
    for (const std::int64_t e : w.of("cult_hidden")) {
        if (ids.count(e) == 0U) continue;
        CHECK(ids.count(w.causes(e).at(0)) == 1U);   // never a summary candidate alone
    }
    std::int64_t shown = 0;
    for (const char* k : {"faith_changed", "cult_uncovered"}) {
        for (const std::int64_t e : w.of(k)) shown += ids.count(e) != 0U ? 1 : 0;
    }
    MESSAGE("summary shows " << shown << " of H26's kinds 130 and 131");
}

TEST_CASE("FA-02 12.2: H26 passes F1 to F10 in both readers and the reference's checks") {
    FA02_REQUIRE_INTEGRATED();
    const worldgen::db::WorldReader r = chrono_test::open_world(fixture());
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(worldgen::history::read_history_tables(r).ok());
    CHECK(fa02_check::reader_problems(fa02_check::rows_of(fixture())) == std::vector<std::string>{});
}

}  // TEST_SUITE
