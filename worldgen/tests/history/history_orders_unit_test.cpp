// Spec FA-04 (docs/specs/fa-04-knightly-orders.md r1) 19.2 items 2 to 10 as the spec's arithmetic on hand-made values
// (run now, through fa_04_checks.hpp's port of the reference): the windows and the great war (2), the founding draw at
// u = p - 1 and u = p (3), the seat places of 5.1 and 5.2 and the col cell with seat_spacing (4), the names of 4.6
// with their fallbacks (6), W and the fate draw at the class edges and the host classes (7), the quiet chance of 8 and
// 9.1, the tellings, the pins of 12.2; and item 10's seams through the adapter (integration). The rules that need a
// state (the founding test's skips, the writes of 4.3, a realm fallen, a seat lost, fought, masters, chapters) are
// checked on generated worlds by the property files and by the reference's whole-world replay (reading R-T18).

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "fa_04_checks.hpp"
#include "worldgen/inspect/markers.hpp"

namespace {
using fa04_f::Fate;
using fa04_f::U;
U at_pm(std::int64_t p) { return static_cast<U>(p * fa04_f::ONE / 1000) << 32U; }   // the first u that fails p
}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-04 1, 19.2 item 2: Y_open, Y_close and the great war") {
    CHECK(fa04_f::windows(6000, 200, 800) == std::make_pair(std::int64_t{1200}, std::int64_t{4800}));
    CHECK(fa04_f::windows(12000, 200, 800) == std::make_pair(std::int64_t{2400}, std::int64_t{9600}));
    CHECK(fa04_f::windows(2000, 0, 1000) == std::make_pair(std::int64_t{0}, std::int64_t{2000}));
    CHECK(fa04_f::great_war(4, 0, 4, 25));        // by battles
    CHECK(fa04_f::great_war(0, 25, 4, 25));       // by years
    CHECK_FALSE(fa04_f::great_war(3, 24, 4, 25)); // neither
}

TEST_CASE("FA-04 4.2, 19.2 item 3: the founding draw at u = p - 1 and u = p") {
    for (const std::int64_t p : {60, 120, 250, 600}) {
        CAPTURE(p);
        CHECK(fa04_f::chance_pm(at_pm(p) - (U{1} << 32U), p));
        CHECK_FALSE(fa04_f::chance_pm(at_pm(p), p));
    }
    CHECK_FALSE(fa04_f::chance_pm(0, 0));
    CHECK(fa04_f::chance_pm(~U{0}, 1000));
    // 4.2: a quiet step does not scale the founding chance; 8 and 9.1 do (min(1000, p x L))
    CHECK(fa04_f::quiet_p(100, 7) == 700);
    CHECK(fa04_f::quiet_p(100, 11) == 1000);
    CHECK(fa04_f::quiet_p(10, fa04_f::NONE_L) == 10);
}

TEST_CASE("FA-04 5.1, 5.2, 19.2 item 4: seat places") {
    const fa04_f::Towns towns = {{11, 300}, {12, 900}, {13, 900}};
    CHECK(fa04_f::realm_seat_place(11, towns) == 11);   // the capital when free
    CHECK(fa04_f::realm_seat_place(0, towns) == 12);    // else the most populous free town, smallest id on a tie
    CHECK(fa04_f::realm_seat_place(0, {}) == 0);        // else none
    // ch 1: the first region of w.fought (ascending) owned by c holding a free town of c
    CHECK(fa04_f::border_place({5, 2}, {{2, true}, {5, true}}, {{2, {{21, 10}}}, {5, {{51, 99}}}}, 11, towns) == 21);
    CHECK(fa04_f::border_place({5, 2}, {{2, false}, {5, true}}, {{2, {{21, 10}}}, {5, {{51, 99}}}}, 11, towns) == 51);
    CHECK(fa04_f::border_place({5}, {{5, true}}, {}, 11, towns) == 11);   // no free town in it: the capital
    // ch 2: the col cell in r, not taken, farther than seat_spacing (Chebyshev) from every open seat
    CHECK(fa04_f::col_ok({10, 10}, 3, 3, false, {{41, 10}}, 30));
    CHECK_FALSE(fa04_f::col_ok({10, 10}, 3, 3, false, {{40, 10}}, 30));   // at the spacing: not farther
    CHECK_FALSE(fa04_f::col_ok({10, 10}, 4, 3, false, {}, 30));           // outside the battle's region
    CHECK_FALSE(fa04_f::col_ok({10, 10}, 3, 3, true, {}, 30));            // taken
}

TEST_CASE("FA-04 6.1, 6.3, 19.2 item 7: W, the fate draw at the class edges, the host classes") {
    const Fate f{400, 400, 200};
    CHECK(fa04_f::fate_weights(true, 5, f) == 1000);
    CHECK(fa04_f::fate_weights(false, 0, f) == 200);
    CHECK(fa04_f::fate_outcome(false, 0, f, 12345) == std::make_pair(std::int64_t{2}, false));   // no draw
    CHECK(fa04_f::fate_outcome(true, 5, f, 399) == std::make_pair(std::int64_t{0}, true));
    CHECK(fa04_f::fate_outcome(true, 5, f, 400) == std::make_pair(std::int64_t{1}, true));
    CHECK(fa04_f::fate_outcome(true, 5, f, 799) == std::make_pair(std::int64_t{1}, true));
    CHECK(fa04_f::fate_outcome(true, 5, f, 800) == std::make_pair(std::int64_t{2}, true));
    CHECK(fa04_f::fate_outcome(true, 5, f, 1399) == std::make_pair(std::int64_t{0}, true));   // u mod W
    CHECK(fa04_f::fate_outcome(false, 5, f, 399) == std::make_pair(std::int64_t{1}, true));   // W = 600
    CHECK(fa04_f::fate_outcome(false, 5, f, 400) == std::make_pair(std::int64_t{2}, true));
    CHECK(fa04_f::fate_outcome(true, 0, f, 400) == std::make_pair(std::int64_t{2}, true));    // W = 600, no host
    const Fate forced{1000, 1000, 1};
    CHECK(fa04_f::fate_outcome(true, 3, forced, 2000).first == 2);
    CHECK(fa04_f::fate_outcome(true, 3, forced, 1999).first == 1);
    const std::map<std::int64_t, std::int64_t> pop = {{3, 800}, {4, 800}, {5, 100}, {9, 0}};
    CHECK(fa04_f::host_of({{{}, {}, {}}}, pop) == 0);
    CHECK(fa04_f::host_of({{{}, {4, 3}, {5}}}, pop) == 3);   // most populous, then the smallest id
    CHECK(fa04_f::host_of({{{9}, {4, 3}, {5}}}, pop) == 9);  // class 1 first, whatever its population
    CHECK(fa04_f::host_of({{{}, {}, {9, 5}}}, pop) == 5);
}

TEST_CASE("FA-04 4.6, 19.2 item 6: names, their fallbacks and the numerals") {
    CHECK(fa04_f::fill("The Knights of {god}", "", "", "Aumar") == "The Knights of Aumar");
    CHECK(fa04_f::fill("{emblem} Keep", "Grey Tower", "", "") == "Grey Tower Keep");
    CHECK(fa04_f::repeats_word("The Grey Tower of the Grey Tower"));
    CHECK(fa04_f::repeats_word("The Order of the Order"));       // a word of four letters or more twice
    CHECK_FALSE(fa04_f::repeats_word("The Den of the Den"));     // three letters: not counted
    const std::set<std::string> reg = {"The Grey Tower", "The Grey Tower of Harl"};
    CHECK(fa04_f::pick_plain({{"The Grey Tower", "Grey Tower"}}, "Harl", reg).first == "The Grey Tower of Harl II");
    CHECK(fa04_f::pick_plain({{"The Order of Aumar", "Open Hand"}}, "Esk", {"The Order of Aumar"}).first ==
          "The Order of Aumar at Esk");   // FA-03a 1.6 item 2: " at " after a name holding "of"
    CHECK(fa04_f::roman(2) == "II");
    CHECK(fa04_f::roman(14) == "XIV");
}

TEST_CASE("FA-04 7, 8, 9.1, 12.2: tellings and pins") {
    CHECK(fa04_f::telling_founded(17) == 2);
    CHECK(fa04_f::telling_pair(17, 5) == 1);
    CHECK(fa04_f::summary_pins_of({{9, "order_seat_lost", -1, 1}, {3, "order_bereft", -1, -1},
                                   {5, "order_founded", 2, -1}, {8, "order_founded", 0, -1},
                                   {7, "order_seat_lost", -1, 0}}) == std::vector<std::int64_t>{3, 5, 9});
    std::vector<fa04_f::PinEv> many;
    for (std::int64_t i = 1; i <= 9; ++i) many.push_back({i, "order_bereft", -1, -1});
    CHECK(fa04_f::summary_pins_of(many).size() == static_cast<std::size_t>(fa04api::SUMMARY_ORDER_PINNED));
}

TEST_CASE("FA-04 11.3: the data checks of the port (the reference's messages)") {
    fa04_f::OT t = fa04_f::shipped_ot();
    CHECK(fa04_f::tuning_messages(t).empty());
    t.rec["fate"]["end"] = 0;
    CHECK(fa04_f::tuning_messages(t) == std::vector<std::string>{"orders fate end is 0"});
    t.i["enabled"] = 0;
    CHECK(fa04_f::tuning_messages(t).empty());   // O-R6: only when enabled
}

TEST_CASE("FA-04 2.2 r2, 19.2 item 3: the hunt order's founder is the slayer only (run now)") {
    const std::vector<std::string> both = {"hero", "champion"};
    CHECK(fa04_f::hunt_founder(both, 7, 7, 0, true, 1, false, false) == 1);    // the realm's hero: fit 1
    CHECK(fa04_f::hunt_founder(both, 7, 0, 7, true, 1, false, false) == 2);    // its champion: fit 2
    CHECK(fa04_f::hunt_founder(both, 7, 3, 5, true, 1, false, false) == -1);   // neither (another realm's figure)
    CHECK(fa04_f::hunt_founder(both, 7, 7, 0, false, 1, false, false) == -1);  // died by the pass
    CHECK(fa04_f::hunt_founder(both, 7, 7, 0, true, 2, false, false) == -1);   // exiled or outlawed by the pass
    CHECK(fa04_f::hunt_founder(both, 7, 7, 0, true, 1, true, false) == -1);    // corrupted by the pass
    CHECK(fa04_f::hunt_founder(both, 7, 0, 7, true, 1, false, true) == -1);    // already a master
    CHECK(fa04_f::hunt_founder({"hero"}, 7, 0, 7, true, 1, false, false) == -1);       // `champion` not listed
    CHECK(fa04_f::hunt_founder({"champion"}, 7, 7, 0, true, 1, false, false) == -1);   // `hero` not listed
    CHECK(fa04_f::hunt_founder(both, 0, 0, 0, true, 1, false, false) == -1);   // no slayer
}

TEST_CASE("FA-04 11.3 r2: the port's data checks of the hunt fields (run now)") {
    fa04_f::OT t = fa04_f::shipped_ot();
    CHECK(t.founders.at("hunt") == std::vector<std::string>{"hero", "champion"});
    CHECK(t.rec.at("found_permille").at("hunt") == 1000);   // calibration round 2 (900 interim)
    t.founders["hunt"] = {"ruler"};
    CHECK(fa04_f::tuning_messages(t) == std::vector<std::string>{"orders founders hunt word ruler is unknown"});
    t.founders["hunt"] = {"hero", "hero"};
    CHECK(fa04_f::tuning_messages(t) == std::vector<std::string>{"orders founders hunt word hero is unknown"});
    t.founders["hunt"] = {};
    CHECK(fa04_f::tuning_messages(t) == std::vector<std::string>{"history.orders founders hunt holds 0 words"});
    t = fa04_f::shipped_ot();
    t.rec["found_permille"].erase("hunt");
    CHECK(fa04_f::tuning_messages(t) == std::vector<std::string>{"history.orders found_permille lacks hunt"});
    CHECK(fa04api::emblems().at("hunt").size() == 12U);
    CHECK(fa04api::charges().size() == 6U);
    CHECK(fa04api::charges().at(fa04api::HUNT - 1) == "hunt");
}

TEST_CASE("FA-04 19.2 item 10: the seams (integration)") {
    FA04_REQUIRE_INTEGRATED();
    const auto ps = fa04api::seam_problems(fa04api::shipped());
    if (!ps.empty() && ps[0].rfind("not testable", 0) == 0) {
        MESSAGE(ps[0]);
        return;
    }
    CHECK(ps == std::vector<std::string>{});
}

TEST_CASE("FA-04 14.4, 19.2 item 15: glyph 26, the seat's corner and the draw order") {
    namespace wi = worldgen::inspect;
    // The grid of p4_markers_reference.py glyph(26) at --version 0.39.0 (reading I-10: a shield filled from dx -1 to 1
    // and dy -2 to 1 with the point (0, 2), inked around it, then the halo rule).
    const std::vector<std::string> want = {"1333331", "1322231", "1322231", "1322231",
                                           "1322231", "1332331", "1133311"};
    const wi::Glyph g = wi::marker_glyph(wi::GlyphKey{wi::GLYPH_ORDER_SEAT, false, false});
    REQUIRE(g.radius == 3);
    std::vector<std::string> got;
    for (std::size_t j = 0; j < 7; ++j) {
        std::string row;
        for (std::size_t i = 0; i < 7; ++i) row += static_cast<char>('0' + g.cells[j * 7 + i]);
        got.push_back(row);
    }
    CHECK(got == want);
    CHECK_THROWS((void)wi::marker_glyph(wi::GlyphKey{wi::GLYPH_ORDER_SEAT, true, false}));
    // A town seat at the free corner (+7, +7) of its settlement, a wild seat on its own cell.
    const wi::SiteMarker town{1, 10, 10, 9, 1, 5}, wild{2, 10, 10, 9, 1, 0};
    CHECK(wi::site_glyph_base(town) == wi::GLYPH_ORDER_SEAT);
    CHECK(wi::site_glyph_offset(town) == std::array<std::int64_t, 2>{7, 7});
    CHECK(wi::site_glyph_offset(wild) == std::array<std::int64_t, 2>{0, 0});
    // Draw order: a seat over a guild house, an artifact over a seat (14.4).
    const auto centre = [](const wi::YearMarkers& m) {
        std::vector<std::uint8_t> rgb(3U * 64U * 64U, 0);
        wi::draw_markers(rgb, 64, 64, 1, m, {});
        const std::size_t i = 3U * (20U * 64U + 27U);
        return std::array<std::uint8_t, 3>{rgb[i], rgb[i + 1], rgb[i + 2]};
    };
    const auto rgb_of = [](wi::Rgb c) { return std::array<std::uint8_t, 3>{c.r, c.g, c.b}; };
    wi::YearMarkers m;
    m.sites.push_back(wi::SiteMarker{1, 20, 27, 8, 1, 3});   // a guild house of the town at (20, 27): drawn at (27, 20)
    CHECK(centre(m) == rgb_of(wi::MARKER_GUILD_HOUSE));
    m.sites.push_back(wi::SiteMarker{2, 27, 20, 9, 1, 0});   // a wild seat at (27, 20)
    CHECK(centre(m) == rgb_of(wi::MARKER_ORDER_SEAT));
    m.artifacts.push_back(wi::ArtifactMarker{1, 27, 20, 4, 0, 0});   // a lost artifact in the wild at (27, 20)
    CHECK(centre(m) == rgb_of(wi::MARKER_ARTIFACT));
}

}  // TEST_SUITE
