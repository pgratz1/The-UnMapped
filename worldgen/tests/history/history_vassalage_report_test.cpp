// Spec FA-01 (docs/specs/fa-01-vassalage.md r2) test 20.2 item 13 on fixture H24 (h24-v16.toml, written by
// reference/fa_01_h24_fixture.py from H23 with a hand-written vassalage era): the v16 header at both levels; every line
// of h24-v16.expected.txt in the report of its level (the reference's [vassalage] block with the summary's selection
// of more than eight bonds and `and 1 more`, the realm lines `overlord:` and `vassals:`, the stats of 16.1); the stats
// keys in 16.1's order, appended after P5-11b's; H24's rows pass 15.2 in both readers; and the carried report items
// of 10 on H24's report: F2 (a deed event printed directly after its event 117 at the summary level), F5 (b) (no
// reign tag repeats a temper word), F7 (b) (a battle citing a bearer_corrupted is a summary candidate). Every case
// starts with FA01_REQUIRE_INTEGRATED().
//
// What H24 lacks (printed by the script, named in docs/reviews/fa-01-tests-notes.md): a bond ended with the vassal's
// own end, a foothold surrender (kind 40 citing a 121), a protection call not answered (writes no event).

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <string>
#include <utility>
#include <vector>

#include "../history_report_checks.hpp"
#include "../history_report_fixture.hpp"
#include "fa_01_checks.hpp"
#include "p3_04_engine_api.hpp"
#include "worldgen/history/digest.hpp"

namespace {

namespace fs = std::filesystem;
namespace db = worldgen::db;
using hrtest::HistoryLevel;

const char* const H24 = "h24-v16";

fs::path dir() { return fs::path(UNMAPPED_P3_07_FIXTURE_DIR); }
const std::string& world() {
    static const std::string p = hrtest::fixture_world(H24);
    return p;
}
const std::string& text(HistoryLevel level) {
    static std::map<int, std::string> cache;
    const int k = static_cast<int>(level);
    if (const auto it = cache.find(k); it == cache.end()) cache[k] = hrtest::report_of(world(), level);
    return cache[k];
}
std::vector<std::string> lines(HistoryLevel level) { return hrtest::lines_of(text(level)); }
std::vector<std::pair<std::string, std::string>> expected() {
    std::ifstream in(dir() / "h24-v16.expected.txt", std::ios::binary);
    std::vector<std::pair<std::string, std::string>> out;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        const std::size_t sp = line.find(' ');
        out.emplace_back(line.substr(0, sp), line.substr(sp + 1));
    }
    return out;
}
// The chronicle's event ids in printed order: a line `<year>[-<year>] e<id>[, e<id>...] ...` gives its first id.
std::vector<std::int64_t> chronicle_ids(HistoryLevel level) {
    std::vector<std::int64_t> out;
    bool in = false;
    static const std::regex re("^\\d+(?:-\\d+)? e(\\d+)");
    for (const std::string& l : lines(level)) {
        if (!l.empty() && l[0] == '[') {
            in = l == "[chronicle]";
            continue;
        }
        std::smatch m;
        if (in && std::regex_search(l, m, re)) out.push_back(std::stoll(m[1].str()));
    }
    return out;
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-01 16.1: the v16 header at both levels (H24)") {
    FA01_REQUIRE_INTEGRATED();
    REQUIRE(fs::exists(dir() / "h24-v16.toml"));
    CHECK(lines(HistoryLevel::summary).at(0) == fa01api::REPORT_HEADER_SPEC);
    CHECK(lines(HistoryLevel::full).at(0) == fa01api::REPORT_HEADER_SPEC);
}

TEST_CASE("FA-01 16.1: the reference's expected lines of H24 at both levels") {
    FA01_REQUIRE_INTEGRATED();
    const auto want = expected();
    REQUIRE(want.size() > 50U);
    for (const auto& [level, line] : want) {
        CAPTURE(level);
        CAPTURE(line);
        const HistoryLevel lv = level == "full" ? HistoryLevel::full : HistoryLevel::summary;
        const auto ls = lines(lv);
        CHECK(std::find(ls.begin(), ls.end(), line) != ls.end());
    }
}

TEST_CASE("FA-01 16.1: the [vassalage] block follows [alliances]; the stats in order after P5-11b's") {
    FA01_REQUIRE_INTEGRATED();
    for (const HistoryLevel lv : {HistoryLevel::full, HistoryLevel::summary}) {
        const auto ls = lines(lv);
        std::size_t al = 0, va = 0;
        for (std::size_t i = 0; i < ls.size(); ++i) {
            if (ls[i] == "[alliances]") al = i;
            if (ls[i] == "[vassalage]") va = i;
        }
        CHECK(al > 0U);
        CHECK(va > al);
        for (std::size_t i = al + 1; i < va; ++i) CHECK(ls[i].rfind("[", 0) != 0);   // the next block
    }
    const auto ls = lines(HistoryLevel::full);
    std::vector<std::string> keys;
    bool in = false;
    for (const std::string& l : ls) {
        if (!l.empty() && l[0] == '[') {
            in = l == "[stats]";
            continue;
        }
        if (in && l.find(" = ") != std::string::npos) keys.push_back(l.substr(0, l.find(" = ")));
    }
    const auto& want = fa01api::stats_keys();
    const auto it = std::find(keys.begin(), keys.end(), want.front());
    REQUIRE(it != keys.end());
    CHECK(std::vector<std::string>(it, it + static_cast<std::ptrdiff_t>(want.size())) == want);
    CHECK(*(it - 1) == p511bapi::stats_keys().back());
}

TEST_CASE("FA-01 15.2: H24 reads in both readers and its rows pass the checks") {
    FA01_REQUIRE_INTEGRATED();
    const db::WorldReader r = chrono_test::open_world(world());
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(worldgen::history::read_history_tables(r).ok());
    const fa01_check::World w = fa01_check::rows_of(world());
    CHECK(fa01_check::reader_problems(w) == std::vector<std::string>{});
    CHECK(fa01_check::violations(w, fa01_check::Tuning{50, 2, 150, 200, 1000}) == std::vector<std::string>{});
}

TEST_CASE("FA-01 10 F2: a deed event is printed directly after its event 117 at the summary level") {
    FA01_REQUIRE_INTEGRATED();
    const fa01_check::World w = fa01_check::rows_of(world());
    const auto ids = chronicle_ids(HistoryLevel::summary);
    std::int64_t shown = 0;
    for (std::size_t i = 0; i < ids.size(); ++i) {
        const std::int64_t e = ids[i];
        if (w.key(e) != "artifact_corrupted" || w.val(e, "deed") <= 0) continue;
        // P5-11b check 8.1: the first event x > e of the same year citing e is its deed event
        std::int64_t x = 0;
        for (const auto& [id, ev] : w.base.ev) {
            if (id > e && ev.year == w.year(e) && w.cites(id, e) && x == 0) x = id;
        }
        if (x == 0) continue;
        CAPTURE(e);
        REQUIRE(i + 1 < ids.size());
        CHECK(ids[i + 1] == x);
        ++shown;
    }
    MESSAGE("FA-01 F2: " << shown << " events 117 with a deed shown at summary in H24");
}

TEST_CASE("FA-01 10 F5 (b): no reign tag repeats a temper word") {
    FA01_REQUIRE_INTEGRATED();
    for (const HistoryLevel lv : {HistoryLevel::full, HistoryLevel::summary}) {
        for (const std::string& l : lines(lv)) {
            for (const std::string& t : fa01api::tempers()) {
                CHECK_MESSAGE(l.find(t + ", " + t + " from ") == std::string::npos, l);
            }
        }
    }
}

TEST_CASE("FA-01 10 F7 (b): a battle citing a bearer_corrupted is a summary candidate") {
    FA01_REQUIRE_INTEGRATED();
    const fa01_check::World w = fa01_check::rows_of(world());
    const auto ids = chronicle_ids(HistoryLevel::summary);
    std::int64_t butchers = 0, shown = 0;
    for (const char* k : {"battle", "battle_at_pass", "allied_battle", "battle_led"}) {
        for (const std::int64_t e : w.of(k)) {
            bool cited = false;
            for (const std::int64_t c : w.causes(e)) cited = cited || w.key(c) == "bearer_corrupted";
            if (!cited) continue;
            ++butchers;
            shown += std::find(ids.begin(), ids.end(), e) != ids.end() ? 1 : 0;
        }
    }
    MESSAGE("FA-01 F7: " << butchers << " Butcher's battles in H24, " << shown << " at summary");
    // Integration (ruling L-V5): F7 (b) makes such a battle a candidate ranked at 55; whether it is shown depends on
    // the summary's threshold (P3-07), so the check is: shown, or the threshold is above 55.
    std::int64_t threshold = 0;
    for (const std::string& l : lines(HistoryLevel::summary)) {
        if (l.rfind("summary_threshold = ", 0) == 0) threshold = std::stoll(l.substr(20));
    }
    MESSAGE("FA-01 F7: summary threshold " << threshold);
    if (butchers > 0) CHECK((shown > 0 || threshold > fa01api::SUMMARY_BUTCHER_SALIENCE));
}

}  // TEST_SUITE
