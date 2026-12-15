// P6-04 sites and dungeon records (docs/specs/p6-04-sites-dungeon-records.md r3), 23.1 `worldgen-tests-sites-unit` and
// 23.2 items 3 to 7 and (r3) 12 to 15 on the hand-made grids of worldgen/tests/data/sites/grids.txt: anchors (6.3), the
// four levels of the search (6.2), weights, the gap and the taken mask (6.1), burial grounds (6.5), rest(f) (7.1), the
// links of 7.2, the dungeon rows of 8 (rows only with something inside, the restless dead of 8.2a, one hoard one
// dungeon, the levels of 8.4) and invariants 10 to 13 of 20.
//
// Part 1 (runs now): the port's results on the grids are the values worked out by hand from the spec (each grid's
// comment in grids.txt says what it exercises). Part 2 (after integration): the library's computation on the same grids
// equals the port's, row for row (the golden test ties the port to the reference).

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_04_api.hpp"

namespace {

using namespace p604_f;

const std::vector<Grid>& grids() {
    static const std::vector<Grid> g = parse_grids();
    return g;
}
const Grid& grid(const std::string& name) {
    for (const Grid& g : grids()) {
        if (g.name == name) return g;
    }
    FAIL("no grid " << name);
    throw std::logic_error("unreachable");
}
const Derived& derived(const std::string& name) {
    static std::map<std::string, Derived> cache;
    if (const auto it = cache.find(name); it != cache.end()) return it->second;
    const Grid g = grid(name);
    return cache[name] = derive(g.w, g.t);
}
const Probe& probe(const Grid& g, const std::string& name) {
    for (const Probe& p : g.probes) {
        if (p.kv.at("name") == name) return p;
    }
    FAIL("no probe " << name);
    throw std::logic_error("unreachable");
}
struct At {
    I64 x, y;
    std::string anchor;
    I64 ax, ay;
    std::optional<I64> level;
};
At at(const std::string& gname, I64 id) {
    const Derived dd = derived(gname);
    REQUIRE(dd.fatal.empty());
    const Grid g = grid(gname);
    for (const DRow& r : dd.rows) {
        if (r[0] == id) {
            const auto& [word, A] = dd.anchor.at(id);
            return {r[3], r[4], word, A % g.w.N, A / g.w.N, dd.level.at(id)};
        }
    }
    FAIL("no site " << id << " in grid " << gname);
    throw std::logic_error("unreachable");
}
void anchored(const std::string& gname, I64 id, const std::string& word, I64 ax, I64 ay) {
    CAPTURE(gname);
    CAPTURE(id);
    const At a = at(gname, id);
    CHECK(a.anchor == word);
    CHECK(a.ax == ax);
    CHECK(a.ay == ay);
}
std::vector<std::array<I64, 4>> cands(const std::string& gname, const std::string& pname) {
    const Grid g = grid(gname);
    const auto [t, s] = probe_search(g, probe(g, pname));
    const Masks m(g.w, t);
    std::vector<std::array<I64, 4>> out;
    for (const Cand& c : candidates(g.w, t, m, s, s.rmin, s.rmax, s.walk, s.extra)) out.push_back({c.cell % g.w.N, c.cell / g.w.N, c.D, c.w});
    return out;
}
bool has_cell(const std::vector<std::array<I64, 4>>& v, I64 x, I64 y) {
    return std::any_of(v.begin(), v.end(), [&](const auto& c) { return c[0] == x && c[1] == y; });
}

}  // namespace

TEST_SUITE("derive") {

// --- Part 1: the port against the hand-worked values ------------------------------------------------------------------

TEST_CASE("P6-04 6.3, 23.2 item 3: battlefield anchors (pass, built way, default with 0, 1 and 2 standing towns, landing)") {
    // pass: the col in R; the col outside and the path inside; neither (the default anchor)
    anchored("anchors", 1, "pass:pass-col", 4, 4);
    anchored("anchors", 2, "pass:pass-path", 6, 10);
    anchored("anchors", 3, "pass:town", 2, 10);
    // default: the oldest standing town (founding ties by id), and the region seed when none stands
    anchored("anchors", 4, "town", 2, 13);
    anchored("anchors", 5, "seed", 1, 1);
    anchored("anchors", 10, "town", 13, 13);
    // built way: the entry cell; no entry (first cell in R); a trace-0 road and a battle with no 142 cause fall to the default
    anchored("anchors", 6, "way:way-entry", 7, 8);
    anchored("anchors", 7, "way:way-first", 3, 6);
    anchored("anchors", 8, "way:town", 2, 10);
    anchored("anchors", 9, "way:town", 2, 10);
    // a ruin is its settlement's cell, never searched
    const At ruin = at("anchors", 11);
    CHECK(ruin.x == 2);
    CHECK(ruin.y == 10);
    CHECK_FALSE(ruin.level.has_value());
    // landing: on a beach cell at level 0 when one is in the ring; level 1 without the beach requirement otherwise
    CHECK(at("coast", 1).level == 0);
    CHECK(is_beach(grid("coast").w, grid("coast").w.cell(3, 6)));
    CHECK(at("coast", 1).anchor == "landing:town");
    CHECK(at("coast", 2).level == 1);
    CHECK(derived("coast").fallbacks == 1);
    CHECK(at("coast", 3).anchor == "town");   // not a landing: no beach required
}

TEST_CASE("P6-04 6.1, 6.2, 23.2 item 4: rings, walk, the gap, the road factor and the rise") {
    // ring 2..3 around (8,8): D from 10 to 15 only; weights (W - D) x 1000 with W = 16
    const auto r23 = cands("ring", "ring-2-3");
    REQUIRE_FALSE(r23.empty());
    for (const auto& c : r23) {
        CHECK(c[2] >= 10);
        CHECK(c[2] <= 15);
        CHECK(c[3] == (16 - c[2]) * 1000);
        CHECK(octile5(c[0] - 8, c[1] - 8) == c[2]);
    }
    CHECK(has_cell(r23, 8, 5));         // D = 15: the outer bound is inside
    CHECK(has_cell(r23, 8, 6));         // D = 10: the inner bound is inside
    CHECK_FALSE(has_cell(r23, 8, 7));   // D = 5: below 5 rmin
    // the gap: settlement_gap_cells 2 keeps (11,8) out (Chebyshev 1 from a town); gap 0 lets it in
    CHECK_FALSE(has_cell(r23, 11, 8));
    const auto g0 = cands("ring", "ring-gap0");
    CHECK(has_cell(g0, 11, 8));
    CHECK(g0.size() > r23.size());
    // walk not required: more candidates (the no-walk cells join)
    CHECK(cands("ring", "ring-nowalk").size() > r23.size());
    // the road factor: x road_permille beside a road in force at the year; 1000 before it is built and after it ends
    const auto in = cands("ring", "road-in-force"), ended = cands("ring", "road-ended"), before = cands("ring", "road-before");
    REQUIRE(in.size() == ended.size());
    REQUIRE(in.size() == before.size());
    bool boosted = false;
    for (std::size_t k = 0; k < in.size(); ++k) {
        const I64 W = 5 * 2 + 1;
        CHECK(ended[k][3] == (W - ended[k][2]) * 1000);
        CHECK(before[k][3] == (W - before[k][2]) * 1000);
        CHECK((in[k][3] == (W - in[k][2]) * 1000 || in[k][3] == (W - in[k][2]) * 3000));
        boosted = boosted || in[k][3] == (W - in[k][2]) * 3000;
    }
    CHECK(boosted);
    // rmin 0: the anchor itself is a candidate
    CHECK(has_cell(cands("ring", "rmin0"), 3, 3));
    // the rise: 2000 where the cell is at least as high as the anchor
    for (const auto& c : cands("ring", "rise")) {
        const World w = grid("ring").w;
        const bool up = height_mm(w.elev[sz(w.cell(c[0], c[1]))]) >= height_mm(w.elev[sz(w.cell(8, 9))]);
        CHECK(c[3] == (6 - c[2]) * (up ? 2000 : 1000));
    }
}

TEST_CASE("P6-04 6.2, 23.2 item 4: levels 1, 2 and 3 forced, and the fatal message") {
    CHECK(at("levels", 1).level == 1);
    CHECK(at("levels", 4).level == 1);
    const At l2 = at("levels", 2);
    CHECK(l2.level == 2);
    CHECK(std::pair<I64, I64>{l2.x, l2.y} == std::pair<I64, I64>{10, 11});
    const At l3 = at("levels", 3);
    CHECK(l3.level == 3);
    CHECK(std::pair<I64, I64>{l3.x, l3.y} == std::pair<I64, I64>{11, 0});   // the town's own cell: taken, yet the only dry one
    CHECK(derived("levels").fallbacks == 4);
    CHECK(derived("fatal").fatal == "sites: region 4 has no dry cell");
    const Grid f = grid("fatal");
    const auto [t, s] = probe_search(f, probe(f, "no-dry"));
    const Masks m(f.w, t);
    CHECK_THROWS_WITH_AS(place(f.w, t, m, place_key(f.w.seed), s), "sites: region 4 has no dry cell", Fatal);
}

TEST_CASE("P6-04 7.1, 23.2 item 5: rest(f): tomb before barrow before grave; exile, no tower, an 86 with no battle cause") {
    const Derived dd = derived("rest");
    REQUIRE(dd.fatal.empty());
    const std::map<I64, I64> want = {{1, 9}, {2, 0}, {3, 10}, {4, 16}, {5, 12}, {6, 17}, {7, 18}, {8, 19}, {9, 15}};
    CHECK(dd.rest == want);
}

TEST_CASE("P6-04 7.2, 23.2 item 7: links: origin, resting and laid, and the grave's origin 116 de-duplicated") {
    const Derived dd = derived("rest");
    REQUIRE(dd.fatal.empty());
    const auto has = [&](I64 e, I64 s, I64 link) { return std::find(dd.links.begin(), dd.links.end(), ERow{e, s, link}) != dd.links.end(); };
    CHECK(has(61, 16, 1));           // the grave's origin 116: link 1 only
    CHECK_FALSE(has(61, 16, 3));
    CHECK(has(66, 16, 3));           // a second 116 of the same figure: laid
    CHECK(has(33, 16, 2));           // the figure's death at its grave: resting
    CHECK(has(40, 12, 2));           // a fallen figure at its barrow: resting
    CHECK(has(60, 9, 3));            // an artifact laid in a tomb
    CHECK(std::is_sorted(dd.links.begin(), dd.links.end()));
    for (std::size_t k = 1; k < dd.links.size(); ++k) {
        CHECK(std::make_pair(dd.links[k - 1][0], dd.links[k - 1][1]) != std::make_pair(dd.links[k][0], dd.links[k][1]));
    }
}

TEST_CASE("P6-04 8, 23.2 item 6: dungeon rows (origins, inhabitants, goals, levels)") {
    const Derived dd = derived("dungeons");
    REQUIRE(dd.fatal.empty());
    const std::vector<GRow> want = {{1, 5, 1, 1, 2, 1, 1},  {2, 5, 3, 2, 1, 2, 3},  {3, 2, 0, 0, 0, 0, 3},   {4, 2, 2, 4, 1, 5, 4},
                                    {5, 3, 1, 5, 0, 0, 3},  {6, 4, 4, 1, 0, 0, 2},  {7, 4, 0, 0, 0, 0, 1},   {8, 5, 0, 0, 2, 6, 1},
                                    {9, 5, 1, 7, 1, 1, 1},  {10, 5, 2, 8, 0, 0, 3}, {12, 5, 2, 9, 2, 9, 3},  {14, 2, 3, 2, 1, 2, 2},
                                    {16, 3, 0, 0, 1, 3, 1}, {18, 3, 0, 0, 0, 0, 2}};
    CHECK(dd.dungeons == want);   // r3 (L-S7): the barrows 20 and 22 hold nothing and have no row
    for (const GRow& r : dd.dungeons) {
        CHECK(r[6] >= 1);
        CHECK(r[6] <= LEVELS_MAX);
    }
}

// --- r3 ---------------------------------------------------------------------------------------------------------------

TEST_CASE("P6-04 r3 6.5, 23.2 item 12: burial grounds: one search per settlement, later tombs on its cell, one fallback") {
    const Derived dd = derived("burial");
    REQUIRE(dd.fatal.empty());
    // t1: f1's tomb s3 searched from the capital; f2 (s7) and f3 (s9) on its cell with no level; the battle between them
    // (s5, s6) and the caster's tomb s8 take other cells
    const At first = at("burial", 3);
    CHECK(first.anchor == "capital");
    CHECK(first.level == 0);
    for (const I64 id : {7, 9}) {
        const At a = at("burial", id);
        CHECK(a.anchor == "ground");
        CHECK(std::pair<I64, I64>{a.x, a.y} == std::pair<I64, I64>{first.x, first.y});
        CHECK_FALSE(a.level.has_value());
    }
    for (const I64 id : {5, 6, 8, 11}) {
        const At a = at("burial", id);
        CHECK(std::pair<I64, I64>{a.x, a.y} != std::pair<I64, I64>{first.x, first.y});
    }
    CHECK(at("burial", 8).anchor == "tower");
    // t2: the first tomb falls to level 3 on the town's own cell; the second follows it and is not counted again
    CHECK(at("burial", 4).level == 3);
    CHECK(std::pair<I64, I64>{at("burial", 10).x, at("burial", 10).y} == std::pair<I64, I64>{13, 13});
    CHECK(at("burial", 10).anchor == "ground");
    CHECK(dd.fallbacks == 1);
    // the reports: two grounds, the largest three
    const auto lines = derived_lines(grid("burial").w, dd, dd.fallbacks);
    CHECK(std::find(lines.begin(), lines.end(), "burial_grounds = 2/3") != lines.end());
    // rest-shared: two rulers of one death event: the second tomb is on the first's cell
    CHECK(std::pair<I64, I64>{at("rest-shared", 2).x, at("rest-shared", 2).y} == std::pair<I64, I64>{at("rest-shared", 1).x, at("rest-shared", 1).y});
}

TEST_CASE("P6-04 r3 8.1, 8.4, 23.2 item 13: a tomb or barrow has a row only with something inside; its levels") {
    const Derived dd = derived("burial");
    REQUIRE(dd.fatal.empty());
    // f2's buried artifact (goal, 2 levels), f3 walking with a buried artifact (3 levels), the caster's book (2), the
    // great battle's barrow with a buried relic (1 + great + 0 = 2)
    const std::vector<GRow> want = {{7, 1, 0, 0, 1, 1, 2}, {8, 1, 0, 0, 3, 1, 2}, {9, 1, 5, 3, 1, 2, 3}, {13, 1, 0, 0, 1, 4, 2}};
    CHECK(dd.dungeons == want);
    // empty: f1's tomb, t2's tombs, the barrow of the small battle, the wild tower's caster without a book
    for (const I64 id : {3, 4, 6, 10, 11}) {
        CAPTURE(id);
        CHECK(std::none_of(dd.dungeons.begin(), dd.dungeons.end(), [id](const GRow& r) { return r[0] == id; }));
    }
    const auto lines = derived_lines(grid("burial").w, dd, dd.fallbacks);
    CHECK(std::find(lines.begin(), lines.end(), "dungeons_with_content = 4") != lines.end());
    CHECK(std::find(lines.begin(), lines.end(), "dungeon_inhabitants = 3/0/0/0/0/1") != lines.end());
    // the rest grid: the empty barrows 14 and 15 lost their rows; the others keep theirs (a tomb's artifact: 2 levels)
    const std::vector<GRow> rest = {{7, 5, 1, 1, 0, 0, 1}, {8, 5, 1, 2, 0, 0, 1}, {9, 1, 0, 0, 1, 1, 2}, {10, 1, 0, 0, 3, 2, 2}, {12, 1, 0, 0, 1, 3, 1}};
    CHECK(derived("rest").dungeons == rest);
    CHECK(derived("rest-shared").dungeons.empty());
}

TEST_CASE("P6-04 r3 8.2a, 23.2 item 14: the restless dead by rules a, b and c, first match") {
    const Derived dd = derived("restless");
    REQUIRE(dd.fatal.empty());
    const std::vector<GRow> want = {{2, 1, 5, 1, 0, 0, 2},  {4, 1, 5, 4, 0, 0, 2},  {8, 1, 5, 6, 0, 0, 2},  {9, 1, 5, 8, 1, 8, 3}, {10, 1, 0, 0, 1, 9, 2},
                                    {11, 1, 0, 0, 1, 10, 2}, {12, 1, 0, 0, 1, 11, 2}, {14, 1, 5, 13, 0, 0, 3}, {16, 1, 5, 0, 0, 0, 2}};
    CHECK(dd.dungeons == want);
    const Grid g = grid("restless");
    const auto FF = resting_in(dd);
    const auto sites = all_sites(g.w, dd);
    const auto rule = [&](I64 sid) { return restless(g.w, dd, sid, sites.at(sid), FF); };
    CHECK(rule(2) == std::pair<char, I64>{'a', 1});    // a 117 in the year one reign ended and the next began
    CHECK(rule(1) == std::pair<char, I64>{0, 0});      // f2's reign ended before the 117
    CHECK(rule(4) == std::pair<char, I64>{'a', 4});    // a 118: rule a before rule c (the battle is a Butcher's)
    CHECK(rule(6) == std::pair<char, I64>{0, 0});      // cast out after its corruption
    CHECK(rule(8) == std::pair<char, I64>{'a', 6});    // corrupted again after casting out
    CHECK(rule(9) == std::pair<char, I64>{'b', 8});    // an evil artifact (camp 2)
    for (const I64 sid : {10, 11, 12}) CHECK(rule(sid) == std::pair<char, I64>{0, 0});   // god 0, camp 1, camp 0
    CHECK(rule(14) == std::pair<char, I64>{'c', 13});  // fell in the Butcher's battle
    CHECK(rule(16) == std::pair<char, I64>{'c', 0});   // no figure fell there
    CHECK(ruler_of(g.w, 20) == 1);
    CHECK(walkers(g.w).count(5) == 0U);
    CHECK(walkers(g.w).at(6) == 56);
    const auto lines = derived_lines(g.w, dd, dd.fallbacks);
    CHECK(std::find(lines.begin(), lines.end(), "burial_grounds = 2/4") != lines.end());
    CHECK(std::find(lines.begin(), lines.end(), "dungeon_inhabitants = 3/0/0/0/0/6") != lines.end());
}

TEST_CASE("P6-04 r3 8.3 item 4, 23.2 item 15: one hoard, one dungeon") {
    const Derived dd = derived("hoard");
    REQUIRE(dd.fatal.empty());
    // s1: m1's old lair on t1's ruin (no hoard); s2 its lair_site (hoard); s3 the horror's lair on t2's ruin (hoard, the
    // ruin's row s8 stands and has no dungeon row); s4 the mine it woke under (no hoard); s5 and s6: the dead m3's hoard
    // only at its lair_site s6
    const std::vector<GRow> want = {{1, 3, 0, 0, 0, 0, 2}, {2, 5, 1, 1, 2, 1, 1}, {3, 3, 2, 2, 2, 2, 2},
                                    {4, 2, 2, 2, 0, 0, 3}, {5, 5, 0, 0, 0, 0, 1}, {6, 5, 0, 0, 2, 3, 1}};
    CHECK(dd.dungeons == want);
    CHECK(at("hoard", 8).anchor == "ruin");
}

TEST_CASE("P6-04 r3 20 invariants 1 to 13: hold on every grid") {
    for (const Grid& g : grids()) {
        const Derived dd = derive(g.w, g.t);
        if (!dd.fatal.empty()) continue;
        CAPTURE(g.name);
        const auto rep = invariants(g.w, g.t, dd);
        CHECK_MESSAGE(rep.bad.empty(), (rep.bad.empty() ? std::string() : rep.bad.front()));
    }
}

TEST_CASE("P6-04 r3 16.2: one tomb glyph per cell (the canvas's s10 under s3)") {
    // at 200 only s10 stands on the cell (11,3); at 260 s3 is drawn there and s10 is skipped: the same pixels as
    // without s10
    std::vector<CanvasRow> without = canvas_rows();
    without.pop_back();
    const auto draw = [](const std::vector<CanvasRow>& rows, I64 year) {
        std::vector<U8> rgb(std::size_t{3} * CANVAS_W * CANVAS_H, 0);
        draw_site_markers(rgb, CANVAS_W, CANVAS_H, 1, rows, year, true, true);
        return rgb;
    };
    CHECK(draw(canvas_rows(), 260) == draw(without, 260));
    CHECK(draw(canvas_rows(), 200) != draw(without, 200));
    const auto px = draw(canvas_rows(), 200);
    const std::size_t c = (std::size_t{3} * CANVAS_W + 11) * 3;   // the glyph's centre: fill, MARKER_TOMB
    CHECK(std::array<U8, 3>{px[c], px[c + 1], px[c + 2]} == std::array<U8, 3>{165, 165, 175});
}

TEST_CASE("P6-04 14: the port's reader accepts every grid's own rows") {
    for (const Grid& g : grids()) {
        const Derived dd = derive(g.w, g.t);
        if (!dd.fatal.empty()) continue;
        CAPTURE(g.name);
        CHECK(site_tables_problem(g.w, stored_of(dd), g.t).empty());
    }
}

// --- Part 2: the library on the grids ---------------------------------------------------------------------------------

TEST_CASE("P6-04 5 to 8 (library): the stage's computation on every grid equals the port's") {
    P604_REQUIRE_INTEGRATED();
    for (const Grid& g : grids()) {
        CAPTURE(g.name);
        const Derived mine = derive(g.w, g.t);
        const Derived eng = p604api::engine_derive(g.w, g.t);
        CHECK(eng.fatal == mine.fatal);
        if (!mine.fatal.empty()) continue;
        CHECK(eng.fallbacks == mine.fallbacks);
        if (p604api::engine_has_prizes()) {
            // P6-04a integration (L-P6): the engine also places dens and sets P6-04a's goals and levels; the rows of
            // invariant 2 are P6-04's, the dungeon rows are compared by P6-04a's grid tests
            Stored s;
            s.derived = eng.rows;
            s.layout = eng.layout;
            s.links = eng.links;
            const Stored own = p604_rows(s);
            CHECK(own.derived == mine.rows);
            CHECK(own.layout == mine.layout);
            CHECK(own.links == mine.links);
        } else {
            CHECK(eng.rows == mine.rows);
            for (const auto& [id, lv] : mine.level) {
                if (lv) CHECK(eng.level.at(id) == lv);
            }
            CHECK(eng.layout == mine.layout);
            CHECK(eng.dungeons == mine.dungeons);
            CHECK(eng.links == mine.links);
        }
        for (const auto& [f, s] : mine.rest) CHECK(eng.rest.at(f) == s);
    }
}

TEST_CASE("P6-04 6.2 (library): place_site on every probe equals the port's pick") {
    P604_REQUIRE_INTEGRATED();
    for (const Grid& g : grids()) {
        for (const Probe& p : g.probes) {
            CAPTURE(g.name);
            CAPTURE(p.kv.at("name"));
            const auto [t, s] = probe_search(g, p);
            const Masks m(g.w, t);
            std::string fatal;
            const auto eng = p604api::engine_place(g.w, t, s, fatal);
            try {
                const Placed mine = place(g.w, t, m, place_key(g.w.seed), s);
                REQUIRE(eng.has_value());
                CHECK(eng->cell == mine.cell);
                CHECK(eng->level == mine.level);
            } catch (const Fatal& e) {
                CHECK_FALSE(eng.has_value());
                CHECK(fatal == e.what());
            }
        }
    }
}

}  // TEST_SUITE
