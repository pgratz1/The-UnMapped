// Spec FA-03 (docs/specs/fa-03-guilds.md r1) tests 18.2 items 12, 14, 15 and 16:
//   - item 14 on fixture H27 (worldgen/tests/data/history-report/h27-v19.toml and .expected.txt, from
//     reference/fa_03_h27_fixture.py, built from H26): the v18 header at both levels; every expected line of the
//     reference (the [guilds] block with its chapter lines at full and without them at summary, the realm `guilds:`
//     lines, the stats of 13.1 item 7, the [sites] heads of the houses); the [figures] word `founder`; kind 133 never
//     a summary candidate; G1 to G12 on H27;
//   - item 12: the chronicle sentences of kinds 132 to 135 as the reference's renderer gives them with 11.2's
//     templates (each fit H27 holds, each `how` of 133 it holds with and without the cause clause, the grouped 133 line,
//     motive 0 of 134, how 2 of 135); the template structure of every value is checked in the data
//     (history_guilds_data_test.cpp);
//   - the renegade mark of the [guilds] line on a generated `renegade` world (H27 has both sides, notes F-T14);
//   - item 15: the timeline reads of 13.2 on H27 at the edges of its rows, guild_side_word, the browser's guild block;
//   - item 16: glyph 25 at (+7, -7) and draw_markers' order of 9 item 1 (from the bottom: temples and shrines, guild
//     houses, artifacts, towers).
// Every case starts with FA03_REQUIRE_INTEGRATED().
//
// Integration: add "h27-v19" to hrtest::fixture_names() (history_report_fixture.hpp).

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "../history_report_checks.hpp"
#include "../history_report_fixture.hpp"
#include "fa_03_checks.hpp"
#include "fa_03a_api.hpp"
#include "p3_04_engine_api.hpp"
#include "worldgen/history/digest.hpp"
#include "worldgen/inspect/markers.hpp"

namespace {

namespace fs = std::filesystem;
namespace wi = worldgen::inspect;
using hrtest::HistoryLevel;

const std::string& fixture() {
    static const std::string path = hrtest::fixture_world("h27-v19");
    return path;
}
std::vector<std::string> report_lines(HistoryLevel level) {
    static std::map<int, std::vector<std::string>> cache;
    const int k = static_cast<int>(level);
    if (const auto it = cache.find(k); it != cache.end()) return it->second;
    return cache[k] = hrtest::lines_of(hrtest::report_of(fixture(), level));
}
std::vector<std::pair<std::string, std::string>> expected() {
    std::ifstream in(fs::path(UNMAPPED_P3_07_FIXTURE_DIR) / "h27-v19.expected.txt", std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing h27-v19.expected.txt");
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
bool has_head(const std::vector<std::string>& ls, const std::string& p) {
    return std::any_of(ls.begin(), ls.end(), [&](const std::string& l) {
        const std::size_t a = l.find_first_not_of(' ');
        return a != std::string::npos && l.compare(a, p.size(), p) == 0;
    });
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-03 13.1, 18.2 items 12 and 14: H27's v18 report holds the reference's lines at both levels") {
    FA03_REQUIRE_INTEGRATED();
    // FA-03a: H27 at v19 (h27-v19); the header is v19's at 0.38.0.
    const std::string header = fa03aapi::engine_is_038() ? fa03aapi::REPORT_HEADER_SPEC : fa03api::REPORT_HEADER_SPEC;
    CHECK(report_lines(HistoryLevel::full).at(0) == header);
    CHECK(report_lines(HistoryLevel::summary).at(0) == header);
    const auto x = expected();
    REQUIRE(x.size() > 60U);
    for (const auto& [head, rest] : x) {
        CAPTURE(head);
        CAPTURE(rest);
        if (head == "full" || head == "summary") {
            CHECK(has_line(report_lines(head == "full" ? HistoryLevel::full : HistoryLevel::summary), rest));
        } else if (head == "sitehead") {
            CHECK(has_head(report_lines(HistoryLevel::full), rest));
        } else if (head == "sentence") {
            const std::size_t sp = rest.find(' ');
            const std::string level = rest.substr(0, sp), text = rest.substr(sp + 1);
            CHECK(has_part(report_lines(level == "full" ? HistoryLevel::full : HistoryLevel::summary), text));
        }
    }
    // 13.1 item 2: [guilds] directly after [faiths]
    const auto& full = report_lines(HistoryLevel::full);
    const auto fa = std::find(full.begin(), full.end(), "[faiths]");
    const auto gu = std::find(full.begin(), full.end(), "[guilds]");
    REQUIRE(fa != full.end());
    REQUIRE(gu != full.end());
    CHECK(std::find_if(fa + 1, gu, [](const std::string& l) { return !l.empty() && l[0] == '['; }) == gu);
}

TEST_CASE("FA-03 13.1 items 5, 6: the founders' word and the summary's candidates") {
    FA03_REQUIRE_INTEGRATED();
    const fa03_check::World w = fa03_check::rows_of(fixture());
    // [figures]: role 9's word is `founder`
    for (const auto& [f, fr] : w.w.figure) {
        if (fa03_check::I(*fr, 3) != fa03_check::FOUNDER) continue;
        const std::string tag = "f" + std::to_string(f) + " ";
        bool found = false;
        for (const std::string& l : report_lines(HistoryLevel::full)) {
            found = found || (l.find(tag) != std::string::npos && l.find("founder") != std::string::npos &&
                              l.find("founded") == std::string::npos);
        }
        CAPTURE(tag);
        CHECK(found);
    }
    // 133 is never a summary candidate and not a companion; 132, 134 and 135 may be
    const auto ids = hrtest::shown_ids(hrtest::report_of(fixture(), HistoryLevel::summary));
    for (const std::int64_t e : w.of("chapter_opened")) CHECK(ids.count(e) == 0U);
    std::int64_t shown = 0;
    for (const char* k : {"guild_founded", "guild_driven_out", "guild_house_moved"}) {
        for (const std::int64_t e : w.of(k)) shown += ids.count(e) != 0U ? 1 : 0;
    }
    MESSAGE("summary shows " << shown << " of H27's kinds 132, 134 and 135");
}

TEST_CASE("FA-03 12.2: H27 passes G1 to G12 in both readers and the reference's checks") {
    FA03_REQUIRE_INTEGRATED();
    const worldgen::db::WorldReader r = chrono_test::open_world(fixture());
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(worldgen::history::read_history_tables(r).ok());
    CHECK(fa03_check::reader_problems(fa03_check::rows_of(fixture())) == std::vector<std::string>{});
}

TEST_CASE("FA-03 13.2, 18.2 item 15: the timeline reads on H27 at the edges of its rows") {
    FA03_REQUIRE_INTEGRATED();
    const std::string p = fixture();
    const fa03_check::World w = fa03_check::rows_of(p);
    for (const std::int64_t y : {9849, 9850, 9869, 9870, 9999, 10000}) {
        CAPTURE(y);
        CHECK(fa03api::timeline_guilds_at(p, y) == fa03_check::guilds_at(w, y));
    }
    for (const fa03_check::Row* q : w.chapters()) {
        const std::int64_t g = fa03_check::I(*q, 1), u = fa03_check::I(*q, 3), since = fa03_check::I(*q, 5);
        const std::int64_t until = fa03_check::open(*q) ? 9999 : fa03_check::I(*q, 6);
        for (const std::int64_t y : {since - 1, since, until - 1, until}) {
            CAPTURE(g);
            CAPTURE(u);
            CAPTURE(y);
            CHECK(fa03api::timeline_chapters_at(p, u, y) == fa03_check::chapters_at(w, u, y));
            CHECK(fa03api::timeline_chapter_places_at(p, g, y) == fa03_check::chapter_places_at(w, g, y));
            CHECK(fa03api::timeline_guild_house_at(p, g, y) == fa03_check::guild_house_at(w, g, y));
        }
    }
    for (const fa03_check::Row* f : w.guilds()) {
        CHECK(fa03api::timeline_guild_kind_of(p, fa03_check::I(*f, 0)) == w.subkind(fa03_check::I(*f, 0)));
    }
    CHECK(fa03api::timeline_guild_kind_of(p, 1) == 0);   // a cult
    CHECK(fa03api::side_word(0) == "both");
    CHECK(fa03api::side_word(1) == "bright");
    CHECK(fa03api::side_word(2) == "dark");
}

TEST_CASE("FA-03 13.3, 18.2 item 15: the browser's block of a guild is its [guilds] line with its chapter lines") {
    FA03_REQUIRE_INTEGRATED();
    for (const auto& [head, rest] : expected()) {
        if (head != "full" || rest.rfind("  fa", 0) != 0) continue;
        const std::int64_t g = std::stoll(rest.substr(4, rest.find(' ', 4) - 4));
        CAPTURE(g);
        const std::string block = fa03api::guild_block(fixture(), g);
        CHECK(block.find(rest.substr(2)) != std::string::npos);
    }
}

TEST_CASE("FA-03 11.1, 13.3, 18.2 item 15: browser group 11 holds kinds 132 to 135; search finds guilds by name") {
    FA03_REQUIRE_INTEGRATED();
    CHECK(fa03api::group_word(fa03api::GROUP_FACTIONS) == "factions");
    std::size_t guild_events = 0;
    for (const auto& [id, kind, group] : fa03api::browser_groups(fixture())) {
        CAPTURE(id);
        const bool guild = kind >= fa03api::K_FOUNDED && kind <= fa03api::K_MOVED;
        CHECK(guild == (group == fa03api::GROUP_FACTIONS));
        guild_events += guild ? 1U : 0U;
    }
    CHECK(guild_events > 0U);
    std::size_t guilds = 0;
    for (const auto& [ik, name] : fa03api::factions(fixture())) {
        if (ik.second != fa03api::FACTION_GUILD) continue;
        CAPTURE(name);
        ++guilds;
        const auto ms = fa03api::search(fixture(), name);
        CHECK(std::find(ms.begin(), ms.end(), std::pair<std::int64_t, std::int64_t>{7, ik.first}) != ms.end());
    }
    CHECK(guilds == 6U);
}

TEST_CASE("FA-03 13.1 item 2: the renegade mark on a generated renegade world") {
    FA03_REQUIRE_INTEGRATED();
    const std::string path = fa03api::generated_races(0, 512, fa03api::small_content(), "renegade", "human,elf");
    const fa03_check::World w = fa03_check::rows_of(path);
    const auto lines = hrtest::lines_of(hrtest::report_of(path, HistoryLevel::full));
    for (const std::int64_t e : w.of("guild_founded")) {
        const std::int64_t g = w.one(e, "guild");
        const std::string head = "  fa" + std::to_string(g) + " ";
        bool marked = false, found = false;
        for (const std::string& l : lines) {
            if (l.rfind(head, 0) != 0) continue;
            found = true;
            marked = l.find(", renegade:") != std::string::npos;
        }
        CAPTURE(g);
        CHECK(found);
        CHECK(marked == (w.val(e, "renegade") == 1));
    }
}

TEST_CASE("FA-03 13.4, 9 item 1, 18.2 item 16: glyph 25 and the draw order of draw_markers") {
    FA03_REQUIRE_INTEGRATED();
    wi::SiteMarker house;
    house.site = 1;
    house.kind = fa03api::SITE_HOUSE;
    house.settlement = 5;
    house.x = 40;
    house.y = 40;
    CHECK(static_cast<std::int64_t>(wi::site_glyph_base(house)) == fa03api::GLYPH_HOUSE);
    CHECK(wi::site_glyph_offset(house) == std::array<std::int64_t, 2>{7, -7});
    // From the bottom: temples and shrines, guild houses, artifacts, towers (9 item 1). Each pair is drawn alone and
    // together at one place; wherever the upper one alone has a pixel, the pair shows the upper one's.
    const std::uint32_t W = 64, H = 64;
    const std::array<std::uint8_t, 3> bg = {10, 200, 10};
    const std::vector<wi::Rgb> colours = {wi::Rgb{200, 0, 0}, wi::Rgb{0, 0, 200}};
    const auto draw = [&](const wi::YearMarkers& m) {
        std::vector<std::uint8_t> px(static_cast<std::size_t>(W) * H * 3U);
        for (std::size_t i = 0; i < px.size(); i += 3) {
            px[i] = bg[0];
            px[i + 1] = bg[1];
            px[i + 2] = bg[2];
        }
        wi::draw_markers(px, W, H, 1, m, colours);
        return px;
    };
    // At (47, 33): the house of a settlement at (40, 40); a sanctum (kind 7) at its own cell; a tower in the wild at
    // its own cell; an artifact with no settlement at its own cell.
    wi::SiteMarker sanctum;
    sanctum.site = 2;
    sanctum.kind = 7;
    sanctum.x = 47;
    sanctum.y = 33;
    wi::SiteMarker tower;
    tower.site = 3;
    tower.kind = 4;
    tower.x = 47;
    tower.y = 33;
    wi::ArtifactMarker art;
    art.artifact = 1;
    art.x = 47;
    art.y = 33;
    art.state = 4;
    const auto one = [](std::vector<wi::SiteMarker> s, std::vector<wi::ArtifactMarker> a) {
        wi::YearMarkers m;
        m.sites = std::move(s);
        std::sort(m.sites.begin(), m.sites.end(), [](const auto& x, const auto& y) { return x.site < y.site; });
        m.artifacts = std::move(a);
        return m;
    };
    struct Pair {
        const char* what;
        wi::YearMarkers lower, upper, both;
    };
    const std::vector<Pair> pairs = {
        {"house over sanctum", one({sanctum}, {}), one({house}, {}), one({house, sanctum}, {})},
        {"artifact over house", one({house}, {}), one({}, {art}), one({house}, {art})},
        {"tower over artifact", one({}, {art}), one({tower}, {}), one({tower}, {art})},
    };
    for (const Pair& p : pairs) {
        CAPTURE(p.what);
        const auto up = draw(p.upper);
        const auto both = draw(p.both);
        std::int64_t n = 0, bad = 0;
        for (std::size_t i = 0; i < up.size(); i += 3) {
            if (up[i] == bg[0] && up[i + 1] == bg[1] && up[i + 2] == bg[2]) continue;
            ++n;
            if (up[i] != both[i] || up[i + 1] != both[i + 1] || up[i + 2] != both[i + 2]) ++bad;
        }
        CHECK(n > 0);
        CHECK(bad == 0);
    }
}

}  // TEST_SUITE
