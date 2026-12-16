// P6-05 land marks (docs/specs/p6-05-land-marks.md r1), 20.1 `worldgen-tests-marks-unit`: each source M1 to M15 on the
// hand-made grids (worldgen/tests/data/marks/grids.txt, the hand-worked `expect` rows), isqrt and mark_radius at their
// edges, order and keys (5), the reader checks on corrupt grid rows (11), and cover (10). The port's cases run now; the
// library's (isqrt_u64, mark_radius, mark_covers, LandMarkIndex::from_rows, draw_land_marks) after integration.

#include <algorithm>
#include <array>
#include <cstdlib>
#include <map>
#include <cstdint>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "../p6_06a_r2_switch.hpp"
#include "p6_05_api.hpp"

namespace {

using namespace p605_f;

const std::vector<Grid>& grids() {
    static const std::vector<Grid> g = parse_grids();
    return g;
}
const Grid& grid(const char* name) {
    for (const Grid& g : grids()) {
        if (g.name == name) return g;
    }
    FAIL("no grid " << name);
    throw std::logic_error("unreachable");
}
const Row& row_of(const std::vector<Row>& rows, I64 event, I64 kind, I64 x = -1) {
    for (const Row& r : rows) {
        if (r[7] == event && r[1] == kind && (x < 0 || r[3] == x)) return r;
    }
    FAIL("no mark of e" << event << " kind " << kind);
    throw std::logic_error("unreachable");
}
bool has_mark(const std::vector<Row>& rows, I64 event) {
    return std::any_of(rows.begin(), rows.end(), [&](const Row& r) { return r[7] == event; });
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-05 2, 4.2, 20.2 item 2: isqrt and mark_radius at their edges") {
    CHECK(isqrt(0) == 0);
    CHECK(isqrt(1) == 1);
    CHECK(isqrt(3) == 1);
    CHECK(isqrt(4) == 2);
    CHECK(isqrt(I64{1} << 62) == I64{1} << 31);
    CHECK(isqrt((I64{1} << 62) - 1) == (I64{1} << 31) - 1);
    CHECK(isqrt(INT64_MAX) == 3037000499LL);
    for (I64 n = 0; n < 5000; ++n) {
        const I64 r = isqrt(n);
        CHECK((r * r <= n && (r + 1) * (r + 1) > n));
    }
    // mark_radius at s = 0, at the cap and one below (shipped battle: 1, 50, 12; the cap is first reached at 121 * 50)
    CHECK(mark_radius(1, 50, 12, 0) == 1);
    CHECK(mark_radius(1, 50, 12, 121 * 50 - 1) == 11);
    CHECK(mark_radius(1, 50, 12, 121 * 50) == 12);
    CHECK(mark_radius(1, 50, 12, INT64_MAX) == 12);
    CHECK(mark_radius(5, 1, 5, 1000000) == 5);   // base equal to max
    // 6's worked example and 8's examples
    const Tuning t = shipped_tuning();
    CHECK(rad(t, "battle", 380 + 620) == 5);
    CHECK(rad(t, "battle", 9000) == 12);
    CHECK(rad(t, "plague", 100) == 3);
    CHECK(rad(t, "ruin", 200) == 4);
    CHECK(rad(t, "ruin", 5000) == 12);
    CHECK(rad(t, "ravage", 200) == 3);
    CHECK(rad(t, "refuge", 100) == 8);
    CHECK(rad(t, "horror", 7000) == 12);
    if (!p605api::live()) {
        MESSAGE("P6-05 not integrated: the library's isqrt_u64 and mark_radius not compared");
        return;
    }
    for (const I64 n : {I64{0}, I64{1}, I64{2}, I64{3}, I64{4}, I64{15}, I64{16}, I64{1} << 62, (I64{1} << 62) + 1, INT64_MAX}) CHECK(p605api::engine_isqrt(n) == isqrt(n));
    for (const std::string& g : groups()) {
        const I64 b = t.at(g + "_base"), u = t.at(g + "_unit"), mx = t.at(g + "_max");
        const I64 need = (mx - b) * (mx - b) * u;
        for (const I64 s : {I64{0}, I64{1}, u - 1, u, need - 1, need, I64{1000000000}}) CHECK(p605api::engine_mark_radius(b, u, mx, s) == rad(t, g, s));
    }
}

TEST_CASE("P6-05 4.2, 20.2 item 3: the sources grid's rows are the hand-worked ones") {
    const Grid& g = grid("sources");
    const Derived dd = derive(g.w, g.t);
    REQUIRE_MESSAGE(dd.fatal.empty(), dd.fatal);
    REQUIRE(g.expect.size() == 27U);
    CHECK(dd.rows == g.expect);
    // the edges, one by one
    CHECK_FALSE(has_mark(dd.rows, 6));    // M2: dead 0
    CHECK(row_of(dd.rows, 7, 2)[5] == 1);  // M2: dead 1
    CHECK(row_of(dd.rows, 9, 2)[5] == 8);  // M2: the retired kind 12, capped
    CHECK_FALSE(has_mark(dd.rows, 10));   // M3: famine without dead
    CHECK(row_of(dd.rows, 12, 4)[8] == 0); // M4: a sack marks with no dead
    CHECK_FALSE(has_mark(dd.rows, 14));   // M6: below raid_min_dead
    CHECK(row_of(dd.rows, 15, 6)[8] == 1);   // P6-06a 3.1: a raid's strength is its dead (0.47.0: might 200)
    CHECK_FALSE(has_mark(dd.rows, 17));   // a 43 of rule 6
    CHECK(row_of(dd.rows, 18, 6)[5] == 0); // M8: a region mark at the seed, its cause's monster
    CHECK(row_of(dd.rows, 18, 6)[8] == 200);
    CHECK(row_of(dd.rows, 19, 6)[8] == 0); // M8 with no monster cause
    CHECK(row_of(dd.rows, 36, 8)[8] == 7000);   // M12: the first cause with a monster (e17 names none)
    CHECK(row_of(dd.rows, 37, 8)[8] == 0);      // M12 with no cause
    CHECK(row_of(dd.rows, 21, 8)[2] == 2);      // M11: the tower's region, not the event's
    CHECK(g.w.events.at(21).region == 1);
    CHECK(row_of(dd.rows, 40, 7)[8] == 4000);   // M10: a good god's sanctum, open: E - origin
    CHECK(row_of(dd.rows, 41, 7)[8] == 100);    // M10: a neutral god's refuge (131), ended
    CHECK(row_of(dd.rows, 42, 8)[8] == 1);      // M13: a dark sanctum, span at least 1
    // M5: one ruin event of two settlements, keyed by settlement; a hold_lost that is also a ruin event gives two marks
    CHECK(row_of(dd.rows, 30, 5, 10)[0] + 1 == row_of(dd.rows, 30, 5, 12)[0]);
    CHECK(row_of(dd.rows, 35, 5)[0] + 1 == row_of(dd.rows, 35, 8)[0]);
    // M15: only the evil artifacts lost at a cell inside the map with the holding open; two on one event, by artifact
    std::vector<Row> relics;
    for (const Row& r : dd.rows) {
        if (r[7] == 50) relics.push_back(r);
    }
    REQUIRE(relics.size() == 2U);
    CHECK(relics[0][3] == 9);
    CHECK(relics[1][3] == 30);
    // sources decided from the event's kind and the god's camp
    std::vector<int> src;
    for (const Row& r : dd.rows) src.push_back(source_of_row(g.w, r));
    for (std::size_t i = 0; i < dd.rows.size(); ++i) CHECK(src[i] == dd.intents[i].source);
    std::set<int> seen(src.begin(), src.end());
    CHECK(seen.size() == 15U);   // every source M1 to M15 occurs
}

TEST_CASE("P6-05 4.2, 8: raid_min_dead and the small caps (raid-min grid)") {
    const Grid& g = grid("raid-min");
    const Derived dd = derive(g.w, g.t);
    REQUIRE(dd.fatal.empty());
    CHECK(dd.rows == g.expect);
    CHECK_FALSE(has_mark(dd.rows, 1));
}

TEST_CASE("P6-05 4.2: the fatal messages") {
    for (const char* n : {"no-god", "no-place"}) {
        const Grid& g = grid(n);
        CAPTURE(n);
        CHECK(derive(g.w, g.t).fatal == g.fatal);
    }
}

TEST_CASE("P6-05 5, 20.2 item 4: ids follow (event, kind, key); ties of (event, kind) broken by key") {
    const Grid& g = grid("sources");
    const Derived dd = derive(g.w, g.t);
    for (std::size_t i = 1; i < dd.intents.size(); ++i) CHECK(dd.intents[i - 1].sort_key() < dd.intents[i].sort_key());
    for (std::size_t i = 0; i < dd.rows.size(); ++i) CHECK(dd.rows[i][0] == static_cast<I64>(i + 1));
    // the same intents shuffled sort to the same ids
    std::vector<Intent> sh = dd.intents;
    std::reverse(sh.begin(), sh.end());
    std::sort(sh.begin(), sh.end(), [](const Intent& a, const Intent& b) { return a.sort_key() < b.sort_key(); });
    CHECK(rows_of(sh) == dd.rows);
    // keys: settlement for M5, site for M10 and M13, artifact for M15, 0 otherwise
    for (const Intent& m : dd.intents) {
        CAPTURE(m.event);
        if (m.source == 5 || m.source == 10 || m.source == 13 || m.source == 15) {
            CHECK(m.key != 0);
        } else {
            CHECK(m.key == 0);
        }
        CHECK(row_key(g.w, dd.rows[sz(&m - dd.intents.data())]) == m.key);
    }
}

TEST_CASE("P6-05 11, 20.2 item 5: every reader check refuses its corrupt grid copy, with the reference's first error") {
    for (const char* n : {"sources", "raid-min"}) {
        const Grid& g = grid(n);
        CAPTURE(n);
        const Derived dd = derive(g.w, g.t);
        CHECK(land_mark_tables_problem(g.w, dd.rows, g.t).empty());
        CHECK(invariants(g.w, g.t, dd.rows).empty());
        std::set<std::string> checks;
        for (const Corruption& c : corruptions(g.w, dd.rows)) {
            CAPTURE(c.name);
            World w = g.w;
            if (c.stages) w.stages = *c.stages;
            const std::string p = land_mark_tables_problem(w, c.rows, g.t);
            CHECK_FALSE(p.empty());
            checks.insert(c.name.substr(0, 2));
        }
        CHECK(checks == std::set<std::string>{"L0", "L1", "L2", "L3", "L4", "L5"});
    }
    // the exact texts on the sources grid
    const Grid& g = grid("sources");
    const Derived dd = derive(g.w, g.t);
    std::map<std::string, std::string> got;
    for (const Corruption& c : corruptions(g.w, dd.rows)) {
        World w = g.w;
        if (c.stages) w.stages = *c.stages;
        got[c.name] = land_mark_tables_problem(w, c.rows, g.t);
    }
    CHECK(got.at("L0-no-marks") == "land_mark: rows in a world without marks");
    CHECK(got.at("L1-gap") == "land_mark: m28 is out of place");
    CHECK(got.at("L2-kind") == "land_mark: m1 has a bad value");
    CHECK(got.at("L3-event") == "land_mark: m1 does not fit e52");
    CHECK(got.at("L3-kind") == "land_mark: m1 does not fit e2");
    CHECK(got.at("L4-radius0") == "land_mark: m1 has a bad place");
    CHECK(got.at("L4-seed") == "land_mark: m13 has a bad place");
    CHECK(got.at("L5-radius") == "land_mark: m1 has bad values");
    CHECK(got.at("L5-missing") == "land_mark: battle e2 has 0 marks of kind 1");
    CHECK(got.at("L5-swap") == "land_mark: rows out of order at m1");
    {   // a second missing mark: a ruin of t3 (keyed by settlement)
        std::vector<Row> rows;
        for (const Row& r : dd.rows) {
            if (!(r[7] == 30 && r[3] == 12)) rows.push_back(r);
        }
        for (std::size_t i = 0; i < rows.size(); ++i) rows[i][0] = static_cast<I64>(i + 1);
        CHECK(land_mark_tables_problem(g.w, rows, g.t) == "land_mark: settlement t3 has 0 marks of kind 5");
    }
    {   // an extra mark: a second blight mark of e21
        std::vector<Row> rows = dd.rows;
        Row extra = row_of(dd.rows, 21, 8);
        rows.insert(rows.begin() + extra[0], extra);
        for (std::size_t i = 0; i < rows.size(); ++i) rows[i][0] = static_cast<I64>(i + 1);
        CHECK(land_mark_tables_problem(g.w, rows, g.t) == "land_mark: event e21 has 2 marks of kind 8");
    }
}

TEST_CASE("P6-05 10, 20.2 item 3: cover: a clipped disc for a point mark, the region for a region mark") {
    const Grid& g = grid("sources");
    const Derived dd = derive(g.w, g.t);
    const World& w = g.w;
    const Row& r5 = row_of(dd.rows, 2, 1);   // radius 5 at (5, 8)
    CHECK(mark_covers(r5, 10, 8, w.region, w.N));
    CHECK(mark_covers(r5, 8, 12, w.region, w.N));    // 9 + 16 = 25
    CHECK_FALSE(mark_covers(r5, 9, 12, w.region, w.N));
    CHECK_FALSE(mark_covers(r5, -1, 8, w.region, w.N));
    const Row& rg = row_of(dd.rows, 18, 6);  // the whole of region 1
    CHECK(mark_covers(rg, 0, 0, w.region, w.N));
    CHECK(mark_covers(rg, 15, 27, w.region, w.N));
    CHECK_FALSE(mark_covers(rg, 16, 0, w.region, w.N));
    CHECK_FALSE(mark_covers(rg, 0, 28, w.region, w.N));
    if (!p605api::live()) {
        MESSAGE("P6-05 not integrated: mark_covers and LandMarkIndex::from_rows not compared");
        return;
    }
    for (const Row& m : dd.rows) {
        for (I64 y = 0; y < w.N; ++y) {
            for (I64 x = 0; x < w.N; ++x) {
                if (p605api::engine_covers(m, x, y, w.region, w.N) != mark_covers(m, x, y, w.region, w.N)) {
                    FAIL_CHECK("cover m" << m[0] << " at " << x << "," << y);
                }
            }
        }
    }
    for (const I64 year : {I64{0}, I64{2000}, I64{3500}, w.E}) {
        std::vector<I64> in;
        for (const Row& m : dd.rows) {
            if (m[6] <= year) in.push_back(m[0]);
        }
        CHECK(p605api::rows_in_year(dd.rows, w.region, w.N, year) == in);
        for (I64 c = 0; c < w.N * w.N; ++c) {
            std::vector<I64> want;
            for (const Row& m : dd.rows) {
                if (m[6] <= year && mark_covers(m, c % w.N, c / w.N, w.region, w.N)) want.push_back(m[0]);
            }
            if (p605api::rows_at_cell(dd.rows, w.region, w.N, static_cast<std::int32_t>(c), year) != want) FAIL_CHECK("at_cell " << c << " year " << year);
        }
    }
}

TEST_CASE("P6-05 14.1, 20.2 item 7: draw_land_marks: tint, priority, hatching, old marks, the sea untouched") {
    // the port's own arithmetic, by hand; P6-06a r2 15.1: fill 8/16, old 4/16, the corrupted wood (40, 10, 55) at 9/16
    // and 5/16, and an edge ring on point marks of radius 2 or more (none of the cells below but 2,10 is a ring cell)
    CHECK(tint(64, 170, 8) == (64 * 8 + 170 * 8 + 8) / 16);
    CHECK(tint(255, 0, 4) == (255 * 12 + 8) / 16);
    const std::vector<U8> c100 = lm_canvas(100), c1600 = lm_canvas(1600);
    const auto px = [](const std::vector<U8>& img, I64 x, I64 y) { return std::array<U8, 3>{img[sz((y * LM_W + x) * 3)], img[sz((y * LM_W + x) * 3 + 1)], img[sz((y * LM_W + x) * 3 + 2)]}; };
    const auto tinted = [](I64 kind, I64 a) {
        const auto c = mark_colour(kind);
        return std::array<U8, 3>{static_cast<U8>(tint(LM_BASE, c[0], a)), static_cast<U8>(tint(LM_BASE, c[1], a)), static_cast<U8>(tint(LM_BASE, c[2], a))};
    };
    CHECK(mark_colour(8) == std::array<U8, 3>{40, 10, 55});
    CHECK(px(c100, 4, 4) == tinted(7, 8));      // the refuge alone at 100
    CHECK(px(lm_canvas(300), 6, 4) == tinted(6, 8));   // ravaged over battlefield over refuge at 300
    CHECK(px(lm_canvas(300), 5, 5) == tinted(1, 8));   // battlefield over refuge
    CHECK(px(c1600, 18, 6) == tinted(8, 5));    // an old corrupted mark at 5/16
    CHECK(px(c100, 18, 6) == tinted(8, 9));
    CHECK(px(c100, 18, 15) == std::array<U8, 3>{64, 64, 64});   // the sea row is never tinted
    CHECK(px(c100, 9, 9) == tinted(4, 8));      // sacked (priority 4) over famine (priority 3) of smaller id
    CHECK(px(c100, 12, 0) == tinted(6, 8));     // a region mark hatches (x + y) mod 4 = 0
    CHECK(px(c100, 13, 0) == std::array<U8, 3>{64, 64, 64});
    CHECK(px(c100, 2, 12) == std::array<U8, 3>{64, 64, 64});    // a mark of a later year is absent
    CHECK(px(lm_canvas(1700), 2, 12) == tinted(5, 8));
    // P6-06a r2 15.1: the ruin's ring at 2,10: (99, 91, 84) at 12/16 is 28 of luma from the base 64, under 32, and the
    // base is dark: c + (255 - c) x 8 div 16
    CHECK(px(lm_canvas(1700), 2, 10) == std::array<U8, 3>{177, 173, 169});
    CHECK(lm_canvas(1600, 1, false) == std::vector<U8>(sz(3 * LM_W * LM_H), static_cast<U8>(LM_BASE)));
    if (!p605api::live()) {
        MESSAGE("P6-05 not integrated: draw_land_marks not compared");
        return;
    }
    P606A_REQUIRE_R2();   // the port draws by P6-06a r2 15.1
    for (const I64 y : lm_years()) {
        for (const I64 k : {I64{1}, I64{3}}) {
            for (const bool on : {true, false}) {
                std::vector<U8> eng(sz(3 * LM_W * k * LM_H * k), static_cast<U8>(LM_BASE));
                REQUIRE(p605api::engine_draw_rows(eng, LM_W, LM_H, k, lm_rows(), lm_region(), y, on));
                std::vector<U8> port(eng.size(), static_cast<U8>(LM_BASE));
                draw_land_marks(port, LM_W, LM_H, k, lm_rows(), lm_region(), y, on);
                CHECK(sha(eng) == sha(port));
            }
        }
    }
}

TEST_CASE("P6-05 15.1, 15.2, 17 invariant 7: groups on the canvas; the burial offset at d = 0, 1, C - 1, C") {
    const auto g0 = site_groups(gr_rows(), 0);
    REQUIRE(g0.size() == 2U);
    CHECK(g0[0].seed == 8);   // s7 alone gathers 6 (s13 is 7 cells away); s8 then gathers 7, s7 among them
    CHECK(g0[0].members == std::vector<I64>{7, 8, 9, 10, 11, 12, 13});
    CHECK(g0[0].cx == 17);    // floor(120 / 7)
    CHECK(g0[0].cy == 2);     // floor(20 / 7)
    CHECK(g0[1].seed == 14);  // two overlapping candidates: the smaller id takes the first seven
    CHECK(g0[1].members == std::vector<I64>{14, 15, 16, 17, 18, 19, 20});
    const auto g500 = site_groups(gr_rows(), 500);
    REQUIRE(g500.size() == 3U);   // the seventh barrow of E arrives at 500
    CHECK(g500[2].seed == 31);
    CHECK(site_groups(gr_rows(), 500, false, true).size() == 2U);   // without battlefields B has six left
    CHECK(site_groups(gr_rows(), 500, true, false).empty());
    for (const I64 y : gr_years()) {   // invariant 7
        std::set<I64> seen;
        for (const Group& g : site_groups(gr_rows(), y)) {
            CHECK(static_cast<I64>(g.members.size()) >= SITE_GROUP_MIN);
            const GRow* s = nullptr;
            for (const GRow& r : gr_rows()) s = r.id == g.seed ? &r : s;
            REQUIRE(s != nullptr);
            for (const I64 m : g.members) {
                CHECK(seen.insert(m).second);
                for (const GRow& r : gr_rows()) {
                    if (r.id == m) CHECK(std::max(std::abs(r.x - s->x), std::abs(r.y - s->y)) <= SITE_GROUP_RADIUS);
                }
            }
        }
    }
    // the group glyph: a framed cross, radius 4
    const auto gg = group_glyph();
    CHECK(gg.radius == 4);
    CHECK(gg.cells[sz(4 * 9 + 4)] == 2);   // the centre
    CHECK(gg.cells[sz(1 * 9 + 1)] == 2);   // the frame
    CHECK(gg.cells[sz(0)] == 0);
    // the burial offset (C = 10)
    CHECK(burial_glyph_offset({50, 50}, {50, 50}) == std::pair<I64, I64>{40, 60});   // d = 0: (-C, +C)
    CHECK(burial_glyph_offset({51, 50}, {50, 50}) == std::pair<I64, I64>{60, 50});   // d = 1
    CHECK(burial_glyph_offset({59, 50}, {50, 50}) == std::pair<I64, I64>{60, 50});   // d = C - 1
    CHECK(burial_glyph_offset({60, 50}, {50, 50}) == std::pair<I64, I64>{60, 50});   // d = C: at its cell
    CHECK(burial_glyph_offset({41, 52}, {50, 50}) == std::pair<I64, I64>{40, 52});   // q(2) = (20 + 4) div 9
}

}  // TEST_SUITE
