// Spec FA-04 (docs/specs/fa-04-knightly-orders.md r2) 19.2 items 13 and 14: report v20 on fixture H29
// (h29-v20.toml, from reference/fa_04_h29_fixture.py): the reference's lines at both levels (the header, the [orders]
// block with its seat lines at full only, the realm `orders:` lines, the [stats] lines), the [sites] heads of the
// seats, the chronicle sentences, the summary pins of 12.2, and H29 through both readers and the port's O1 to O13; the
// timeline's reads of 14.2 and the browser's group and faction block (14.3) against the port on a generated world.
// Every case starts with FA04_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../history_report_checks.hpp"
#include "../history_report_fixture.hpp"
#include "fa_04_checks.hpp"
#include "fa_04a_checks.hpp"
#include "p3_04_engine_api.hpp"
#include "worldgen/history/digest.hpp"

namespace {

namespace fs = std::filesystem;
namespace wh = worldgen::history;
using hrtest::HistoryLevel;
using p508_check::I;
using p508_check::null_at;

const std::string& h29() {
    static const std::string path = hrtest::fixture_world("h29-v20");
    return path;
}
std::vector<std::string> report_lines(HistoryLevel level) {
    static std::map<int, std::vector<std::string>> cache;
    const int k = static_cast<int>(level);
    if (const auto it = cache.find(k); it != cache.end()) return it->second;
    return cache[k] = hrtest::lines_of(hrtest::report_of(h29(), level));
}
bool has_line(const std::vector<std::string>& ls, const std::string& l) { return std::find(ls.begin(), ls.end(), l) != ls.end(); }
bool has_part(const std::vector<std::string>& ls, const std::string& p) {
    return std::any_of(ls.begin(), ls.end(), [&](const std::string& l) { return l.find(p) != std::string::npos; });
}
bool has_start(const std::vector<std::string>& ls, const std::string& p) {
    return std::any_of(ls.begin(), ls.end(), [&](const std::string& l) { return l.rfind(p, 0) == 0; });
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-04 14.1, 19.2 item 13: H29's v20 report holds the reference's lines at both levels") {
    FA04_REQUIRE_INTEGRATED();
    CHECK(report_lines(HistoryLevel::full).at(0) == fa04api::REPORT_HEADER_SPEC);
    CHECK(report_lines(HistoryLevel::summary).at(0) == fa04api::REPORT_HEADER_SPEC);
    std::ifstream in(fs::path(UNMAPPED_P3_07_FIXTURE_DIR) / "h29-v20.expected.txt", std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing h29-v20.expected.txt");
    std::string line;
    std::int64_t n = 0;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        const std::size_t sp = line.find(' ');
        const std::string head = line.substr(0, sp), rest = line.substr(sp + 1);
        CAPTURE(line);
        ++n;
        if (head == "full" || head == "summary") {
            CHECK(has_line(report_lines(head == "full" ? HistoryLevel::full : HistoryLevel::summary), rest));
        } else if (head == "sitehead") {
            CHECK(has_start(report_lines(HistoryLevel::full), "  " + rest));   // a [sites] line, indented as the block
        } else if (head == "sentence") {
            const std::size_t s2 = rest.find(' ');
            const std::string level = rest.substr(0, s2), text = rest.substr(s2 + 1);
            const bool ok = has_part(report_lines(level == "full" ? HistoryLevel::full : HistoryLevel::summary), text);
            if (!ok) MESSAGE("sentence not found (the words are taste, reading R-T4; the structure is checked by the template case): " << text);
        } else if (head == "absent") {
            const std::size_t s2 = rest.find(' ');
            const std::string level = rest.substr(0, s2), text = rest.substr(s2 + 1);
            CHECK_FALSE(has_start(report_lines(level == "full" ? HistoryLevel::full : HistoryLevel::summary), text));
        } else if (head == "pinned") {
            const auto ids = hrtest::shown_ids(hrtest::report_of(h29(), HistoryLevel::summary));
            CHECK(ids.count(std::stoll(rest)) == 1U);
        }
    }
    CHECK(n > 60);
}

TEST_CASE("FA-04 13.2, 19.2 item 13: H29 passes both readers and the port's O1 to O13") {
    FA04_REQUIRE_INTEGRATED();
    const worldgen::db::WorldReader r = chrono_test::open_world(h29());
    if (const auto ve = eng::view_error(r)) MESSAGE("DBG " << ve->message);
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(wh::read_history_tables(r).ok());
    const fa04_check::World w = fa04_check::rows_of(h29());
    CHECK(fa04_check::reader_problems(w) == std::vector<std::string>{});
    CHECK(fa04_check::summary_pins(w).size() == 6U);   // r2: four 139 and the two 136 with fit 1 or 2 (the cap)
    CHECK(fa04a_check::summary_pins(w).size() == 12U);  // FA-04a 3.2 at 0.41.0: four 139, then eight 136 (the cap 12)
    std::int64_t hunts = 0;
    for (const auto& [o, f] : w.orders) hunts += I(*f, 13) == fa04api::HUNT ? 1 : 0;
    CHECK(hunts == 1);   // r2: fa32, a hunt order keeping watch
}

TEST_CASE("FA-04 14.2, 19.2 item 14: the timeline's reads against the rows on a generated world") {
    FA04_REQUIRE_INTEGRATED();
    const std::string path = fa04api::generated(1, 512, fa04api::small_content(), "small");
    const fa04_check::World w = fa04_check::rows_of(path);
    const std::int64_t E = w.x.E();
    std::set<std::int64_t> years = {0, E - 1, E};
    for (const std::int64_t e : w.order_events()) {
        const std::int64_t y = w.year(e).value_or(0);
        years.insert(y - 1);
        years.insert(y);
    }
    for (const std::int64_t y : years) {
        CAPTURE(y);
        std::vector<std::int64_t> want;
        for (const auto& [o, f] : w.orders) {
            if (I(*f, 7) <= y && (null_at(*f, 9) || I(*f, 9) >= y)) want.push_back(o);
        }
        CHECK(fa04api::timeline_orders_at(path, y) == want);
        for (const auto& [o, f] : w.orders) {
            CAPTURE(o);
            CHECK(fa04api::timeline_order_serves_at(path, o, y) == w.serves_at(o, y));
            std::int64_t seat = 0;
            for (const auto& [sid, s] : w.seats) {
                if (w.seat_order(sid) == o && I(*s, 9) <= y && (null_at(*s, 11) || I(*s, 11) > y)) seat = sid;
            }
            CHECK(fa04api::timeline_order_seat_at(path, o, y) == seat);
            std::vector<std::int64_t> ch;
            for (const auto* q : w.order_rows("chapter", o)) {
                if (fa04_check::World::in_force_year(*q, y)) ch.push_back(I(*q, 3));
            }
            std::sort(ch.begin(), ch.end());
            CHECK(fa04api::timeline_order_chapters_at(path, o, y) == ch);
        }
    }
    for (const auto& [o, f] : w.orders) CHECK(fa04api::timeline_order_charge_of(path, o) == I(*f, 13));
    for (std::int64_t ch = 1; ch <= 6; ++ch) CHECK(fa04api::charge_word(ch) == fa04api::charges().at(static_cast<std::size_t>(ch - 1)));
    CHECK(fa04api::state_word(1) == "serving");
    CHECK(fa04api::state_word(4) == "in exile");
    CHECK(fa04api::state_word(5) == "keeping watch");
    CHECK(fa04api::state_word(3) == "disbanded");
}

TEST_CASE("FA-04 12.1, 14.3: kinds 136 to 141 in the browser's group factions; an order's block") {
    FA04_REQUIRE_INTEGRATED();
    const std::string path = fa04api::generated(1, 512, fa04api::small_content(), "small");
    const fa04_check::World w = fa04_check::rows_of(path);
    for (const auto& g : fa03api::browser_groups(path)) {
        if (g[1] >= fa04api::K_FOUNDED && g[1] <= fa04api::K_CHAPTER) CHECK(g[2] == fa04api::GROUP_FACTIONS);
    }
    for (const auto& [o, f] : w.orders) {
        CAPTURE(o);
        const std::string block = fa04api::faction_block(path, o);
        CHECK(block.find("fa" + std::to_string(o) + " " + p508_check::S(*f, 1)) != std::string::npos);
    }
}

}  // TEST_SUITE
