// P6-03 road network (docs/specs/p6-03-road-network.md r1), 24.2 items 2 to 6: unit tests of each step on small
// hand-checked inputs. The values here are worked by hand from the spec, not taken from the reference; the port
// (p6_03_checks.hpp) is checked against them now, and the library's functions of 13.3 after integration.

#include <algorithm>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_03_api.hpp"

namespace {

using namespace p603_f;

const GridDef& grid_def(const std::string& name) {
    static const std::vector<GridDef> all = parse_grids();
    for (const GridDef& g : all) {
        if (g.name == name) return g;
    }
    FAIL("no grid " << name);
    return all.front();
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-03 13.2: the codec's worked example and edge cases") {
    // (10,5) -> (11,5) E=0 -> (12,6) SE=1 -> (12,7) S=2 on a 16 map: n 4, x 10, y 5, codes 0,1 then 2,pad.
    const std::vector<I32> cells = {5 * 16 + 10, 5 * 16 + 11, 6 * 16 + 12, 7 * 16 + 12};
    CHECK(hex(encode_points(cells, 16)) == "040a051002");
    CHECK(hex(encode_points({}, 16)) == "00");
    CHECK(hex(encode_points({3}, 16)) == "010300");
    // a varint above 127: x 200 on a 1024 map is c8 01
    CHECK(hex(encode_points({200}, 1024)) == "01c80100");
    CHECK(decode_points(unhex("040a051002"), 16).value() == cells);
    CHECK_FALSE(decode_points(unhex("040a0510"), 16).has_value());       // missing byte
    CHECK_FALSE(decode_points(unhex("040a05100200"), 16).has_value());   // trailing byte
    CHECK_FALSE(decode_points(unhex("030a051002"), 16).has_value());     // odd step count: padding nibble must be 0
    CHECK_FALSE(decode_points(unhex("02100500"), 16).has_value());       // first cell outside (x 16)
    CHECK_FALSE(decode_points(unhex("020f0500"), 16).has_value());       // step E off the map
    CHECK_FALSE(decode_points(unhex("020a0508"), 16).has_value());       // code 8 (reading T-2)
    CHECK_FALSE(decode_points(unhex("8100"), 16).has_value());           // non-minimal varint
}

TEST_CASE("P6-03 4.2: the step cost worked by hand at the interim values") {
    const Tuning t = interim();
    // flat orthogonal step: 5 * 1000 * 1000 / 1000
    CHECK(cost_formula(t, false, 10, 10, false, 0, 0, 0, false, false) == 5000);
    // 1 m up an orthogonal step (e 1000 -> 1025 is 1,000 mm): g_raw 1000*1000/16000 = 62; base 5*(1000+62*62*1000/10000) = 5*1384
    CHECK(cost_formula(t, false, 1000, 1025, false, 0, 0, 0, false, false) == 5 * 1384);
    // grade 100 per mille exactly: 1.6 m (40 units) over 16 m: base 5 * 2000
    CHECK(cost_formula(t, false, 1000, 1040, false, 0, 0, 0, false, false) == 10000);
    // and on a beach with wander 150: 10000 * (1000 + 1500 + 150) / 1000
    CHECK(cost_formula(t, false, 1000, 1040, true, 150, 0, 0, false, false) == 26500);
    // diagonal flat: 7000; shared: * 650 / 1000; steep: * 8
    CHECK(cost_formula(t, true, 10, 10, false, 0, 0, 0, false, false) == 7000);
    CHECK(cost_formula(t, true, 10, 10, false, 0, 0, 0, true, false) == 4550);
    CHECK(cost_formula(t, true, 10, 10, false, 0, 0, 0, true, true) == 36400);
    // a ford (class 2) and a bridge (class 3): + 4000 and + 12000 before the shared and steep factors
    CHECK(cost_formula(t, false, 10, 10, false, 0, 1, 2, false, false) == 9000);
    CHECK(cost_formula(t, false, 10, 10, false, 0, 1, 3, false, false) == 17000);
    CHECK(cost_formula(t, false, 10, 10, false, 0, 1, 3, true, true) == 17000 * 650 / 1000 * 8);
    // the grade cap: a cliff of 100 m (2500 units) gives g 6250 -> capped at 2000: base 5 * (1000 + 400000)
    CHECK(cost_formula(t, false, 1000, 3500, false, 0, 0, 0, false, false) == 5 * 401000);
    // below sea level a unit is 100 mm (P1-07): -10 -> -9 is 100 mm, g_raw 6
    CHECK(cost_formula(t, false, -10, -9, false, 0, 0, 0, false, false) == 5 * (1000 + 36 * 1000 / 10000));
}

TEST_CASE("P6-03 4.1: wander is 0 at wander_permille 0 and at most wander_permille") {
    const std::uint64_t key = wander_key(7);
    Tuning t = interim();
    for (I64 y = 0; y < 40; y += 3) {
        for (I64 x = 0; x < 40; x += 5) {
            const I64 w = wander_at(key, x, y, t);
            CHECK(w >= 0);
            CHECK(w <= t.at("wander_permille"));
        }
    }
    t["wander_permille"] = 0;
    CHECK(wander_at(key, 13, 21, t) == 0);
    // on a lattice point the wander is the lattice value scaled
    t["wander_permille"] = 1000;
    CHECK(wander_at(key, 16, 24, t) == lattice(key, 2, 3));
}

TEST_CASE("P6-03 5: the search's tie-break settles on the smaller predecessor") {
    // grid `ties`: flat, no wander. (0,0) -> (2,1): E then SE, or SE then E, both cost 12000; the path through the
    // smaller predecessor cell index is kept, and the cell at the turn decides: (1,0) = 1 < (1,1) = 6.
    Inputs w = grid_inputs(grid_def("ties"));
    const std::vector<U8> shared(sz(w.N * w.N), 0);
    LandRule rule{1, {1}, {}, {}, std::nullopt, 0, {}, nullptr};
    const Trace a = trace_land(w.grid, rule, 0, 1 * w.N + 2, shared);
    CHECK(a.tier == 1);
    CHECK(a.cost == 12000);
    CHECK(a.cells == std::vector<I32>{0, 1, static_cast<I32>(w.N + 2)});
    const Trace b = trace_land(w.grid, rule, 2 * w.N + 0, 1 * w.N + 2, shared);
    CHECK(b.cost == 12000);
    CHECK(b.cells == std::vector<I32>{static_cast<I32>(2 * w.N), static_cast<I32>(w.N + 1), static_cast<I32>(w.N + 2)});
}

TEST_CASE("P6-03 2, 5: the corner rule forbids a diagonal between two water corners") {
    Inputs w = grid_inputs(grid_def("corners"));
    for (const Probe& pr : grid_def("corners").probes) {
        CAPTURE(pr.label);
        const Trace t = run_probe(w, pr);
        if (pr.label == "two-river-corners") {
            REQUIRE(t.tier == 1);
            CHECK(t.cells.size() == 3U);   // no diagonal: two orthogonal steps through a ford
        } else if (pr.label == "one-river-corner") {
            CHECK(t.cells.size() == 2U);   // one corner dry: the diagonal stands
        } else if (pr.label == "max-settled") {
            CHECK(t.tier == 0);            // two settled without the target
        } else if (pr.label == "max-settled-enough") {
            CHECK(t.tier == 1);
        }
    }
}

TEST_CASE("P6-03 7: a sea route needs two ocean corners free of land on a diagonal") {
    Inputs w = grid_inputs(grid_def("seacorner"));
    for (const Probe& pr : grid_def("seacorner").probes) {
        CAPTURE(pr.label);
        const Trace t = run_probe(w, pr);
        CHECK(t.tier == (pr.label == "two-land-corners" ? 0 : 1));
    }
    // the same quay at both ends gives one cell (reading T-4)
    const std::vector<U8> shared(sz(w.N * w.N), 0);
    const Trace one = trace_sea(w.grid, 0, 0, shared);
    CHECK(one.tier == 1);
    CHECK(one.cells.size() == 1U);
}

TEST_CASE("P6-03 6: the tiers: strict, relaxed with the steep factor, the box, none") {
    for (const char* name : {"steep", "split", "lakeoff", "lakewide"}) {
        CAPTURE(name);
        Inputs w = grid_inputs(grid_def(name));
        const Network net = network(w);
        REQUIRE_FALSE(net.rows.empty());
        const Row& r = net.rows.front();
        if (std::string(name) == "steep") {
            CHECK(r.trace == 2);   // a wall of unsound cells: only the relaxed tier crosses
        } else if (std::string(name) == "split") {
            CHECK(r.trace == 3);   // the regions alone do not connect the towns: the box does
        } else {
            // two land bodies and no bridge (bridge_cells 0, or a strait of 9 cells against 8): untraced
            CHECK(r.trace == 0);
            CHECK(r.cells == 0);
            CHECK(hex(r.points) == "00");
        }
        CHECK(invariants(w, net.rows).empty());
    }
}

TEST_CASE("P6-03 impl notes \"Untraced roads\" 1: land bodies under the corner rule") {
    {
        const Inputs w = grid_inputs(grid_def("lakesplit"));   // a lake two columns wide from edge to edge
        const auto& b = w.grid.bodies();
        CHECK(b[sz(8 * w.N + 2)] == 1);
        CHECK(b[sz(8 * w.N + 13)] == 2);
        CHECK(b[sz(8 * w.N + 7)] == 0);   // a lake cell
    }
    {
        const Inputs w = grid_inputs(grid_def("lakesame"));   // the inlet ends at row 12: one body
        const auto& b = w.grid.bodies();
        CHECK(b[sz(2 * w.N + 2)] == b[sz(2 * w.N + 13)]);
    }
    {
        // a diagonal land step whose two corner cells are both water is no link: (0,0) is a body of its own
        GridDef gd = grid_def("ties");
        gd.maps["water"] = {".o...", "o....", ".....", ".....", "....."};
        const Inputs w = grid_inputs(gd);
        const auto& b = w.grid.bodies();
        CHECK(b[sz(0)] == 1);
        CHECK(b[sz(1 * w.N + 1)] == 2);
        CHECK(b[sz(1)] == 0);
    }
}

TEST_CASE("P6-03 L-N5, L-N8: lake strait bridges only between two land bodies, at most bridge_cells") {
    {
        Inputs w = grid_inputs(grid_def("lakesplit"));
        const Network net = network(w);
        const Row& r = net.rows.front();
        CHECK(r.trace == 1);   // the two-cell strait is bridged at the strict tier
        const auto cs = cells_of(r, w.N);
        I64 lake = 0;
        for (const I32 c : cs) lake += w.grid.water[sz(c)] == LAKE ? 1 : 0;
        CHECK(lake == 2);
        CHECK(water_bridges(w.grid, cs, 8).size() == 2U);
        CHECK(road_table_problem(w, net.rows).empty());
        CHECK(invariants(w, net.rows).empty());
        // the reader's limit is the world's (meta), not the data: a limit of 1 refuses the second lake cell
        w.bridge_limit = 1;
        I32 first_lake = -1;
        for (const I32 c : cs) {
            if (w.grid.water[sz(c)] == LAKE && first_lake < 0) first_lake = c;
        }
        CHECK(road_table_problem(w, net.rows) == "road: row r1 leaves its ground at cell " + d(first_lake % w.N) + "," + d(first_lake / w.N));
        w.bridge_limit = 0;   // absent key: no lake cell
        CHECK(road_table_problem(w, net.rows).rfind("road: row r1 leaves its ground at cell", 0) == 0);
        w.bridge_limit = 8;
        const auto routes = routes_lines(w, net.rows, net.untraced);
        CHECK(std::find(routes.begin(), routes.end(), "bridges = 2") != routes.end());   // lake bridge cells count as bridges
    }
    {
        // a run that bends on the lake is no bridge (one step direction from the land cell before to the one after)
        Inputs w = grid_inputs(grid_def("lakesplit"));
        const I64 N = w.N;
        std::vector<I32> cs;
        for (I64 x = 2; x <= 6; ++x) cs.push_back(static_cast<I32>(8 * N + x));
        cs.push_back(static_cast<I32>(8 * N + 7));
        cs.push_back(static_cast<I32>(9 * N + 8));   // diagonal on the lake
        for (I64 x = 9; x <= 13; ++x) cs.push_back(static_cast<I32>(9 * N + x));
        CHECK(water_bridges(w.grid, cs, 8).empty());
        std::vector<I32> straight;
        for (I64 x = 2; x <= 13; ++x) straight.push_back(static_cast<I32>(8 * N + x));
        CHECK(water_bridges(w.grid, straight, 8).size() == 2U);
        CHECK(water_bridges(w.grid, straight, 1).empty());   // a run longer than the limit
        const std::vector<I32> ends_on_lake(straight.begin(), straight.begin() + 7);   // the chain ends on the lake
        CHECK(water_bridges(w.grid, ends_on_lake, 8).empty());
    }
    {
        Inputs w = grid_inputs(grid_def("lakesame"));   // one body: the road bends round, never over the inlet
        const Network net = network(w);
        const Row& r = net.rows.front();
        CHECK(r.trace == 1);
        for (const I32 c : cells_of(r, w.N)) CHECK(w.grid.water[sz(c)] != LAKE);
        CHECK(invariants(w, net.rows).empty());
    }
    {
        // trails never bridge: two towns of the lakesplit grid with no road between them get no trail
        GridDef gd = grid_def("lakesplit");
        gd.roads.clear();
        Inputs w = grid_inputs(gd);
        const Network net = network(w);
        CHECK(net.rows.empty());
        CHECK(net.untraced == 1);
    }
}

TEST_CASE("P6-03 L-N8: long bridges over the sea too, up to bridge_cells, only between two land bodies, never on a trail") {
    {
        // the lakesplit strait as sea: the road bridges it at the strict tier, the two sea cells are a W7 bridge
        GridDef gd = grid_def("lakesplit");
        for (std::string& l : gd.maps["water"]) std::replace(l.begin(), l.end(), 'o', '~');
        Inputs w = grid_inputs(gd);
        const Network net = network(w);
        REQUIRE(net.rows.size() == 1U);
        const Row& r = net.rows.front();
        CHECK(r.trace == 1);
        const auto cs = cells_of(r, w.N);
        I64 sea = 0;
        for (const I32 c : cs) sea += w.grid.water[sz(c)] == OCEAN ? 1 : 0;
        CHECK(sea == 2);
        CHECK(water_bridges(w.grid, cs, 156).size() == 2U);
        CHECK(road_table_problem(w, net.rows).empty());
        CHECK(invariants(w, net.rows).empty());
        const auto routes = routes_lines(w, net.rows, net.untraced);
        CHECK(std::find(routes.begin(), routes.end(), "bridges = 2") != routes.end());   // sea bridge cells count as bridges
        // and no trail crosses it
        gd.roads.clear();
        const Network none = network(grid_inputs(gd));
        CHECK(none.rows.empty());
        CHECK(none.untraced == 1);
    }
    {
        // the strait of nine: refused at bridge_cells 8 (the lakewide grid), bridged at 9
        GridDef gd = grid_def("lakewide");
        gd.set["bridge_cells"] = 9;
        Inputs w = grid_inputs(gd);
        CHECK(w.bridge_limit == 9);
        const Network net = network(w);
        REQUIRE(net.rows.size() == 1U);
        const Row& r = net.rows.front();
        CHECK(r.trace != 0);
        I64 wet = 0;
        for (const I32 c : cells_of(r, w.N)) wet += w.grid.water[sz(c)] >= LAKE ? 1 : 0;
        CHECK(wet >= 1);
        CHECK(wet <= 9);
        CHECK(road_table_problem(w, net.rows).empty());
        CHECK(invariants(w, net.rows).empty());
        w.bridge_limit = 8;   // the reader's limit is the world's meta: 8 refuses the run
        CHECK(road_table_problem(w, net.rows).rfind("road: row r1 leaves its ground at cell", 0) == 0);
    }
    {
        // the limit of the shipped value: a straight run of 156 water cells is a bridge at 156, not at 155
        const std::vector<I32> straight = [] {
            std::vector<I32> v;
            for (I32 x = 0; x < 160; ++x) v.push_back(x);
            return v;
        }();
        Grid g;
        g.N = 200;
        g.water.assign(sz(200 * 200), 0);
        for (I64 x = 2; x < 158; ++x) g.water[sz(x)] = OCEAN;
        CHECK(water_bridges(g, straight, 156).size() == 156U);
        CHECK(water_bridges(g, straight, 155).empty());
        CHECK(water_bridges(g, straight, 160).size() == 156U);
    }
}

TEST_CASE("P6-03 L-N7: realm land lets the strict tier leave the path's regions; an ally counts, a vassal does not") {
    // grid split: the lake cuts region A, so town 1's road to B must cross region D; without realm land only the box
    // (tier 3) finds it
    const auto trace_with = [](const std::vector<Inputs::Control>& control, const std::vector<Inputs::Rel>& rels) {
        GridDef gd = grid_def("split");
        gd.control = control;
        gd.rels = rels;
        Inputs w = grid_inputs(gd);
        const Network net = network(w);
        REQUIRE(net.rows.size() >= 1U);
        CHECK(road_table_problem(w, net.rows).empty());
        CHECK(invariants(w, net.rows).empty());
        return net.rows.front().trace;
    };
    CHECK(trace_with({}, {}) == 3);
    CHECK(trace_with({{4, 0, std::nullopt, 1}}, {}) == 1);                                  // the builder holds D
    CHECK(trace_with({{4, 0, std::nullopt, 2}}, {{"alliance", 2, 1, 0, std::nullopt}}) == 1);   // an ally holds D
    CHECK(trace_with({{4, 0, std::nullopt, 2}}, {{"alliance", 1, 2, 0, std::nullopt}}) == 1);   // either end of the row
    CHECK(trace_with({{4, 0, std::nullopt, 2}}, {{"vassal", 2, 1, 0, std::nullopt}}) == 3);     // a vassal bond does not count
    CHECK(trace_with({{4, 0, std::nullopt, 2}}, {{"vassal", 1, 2, 0, std::nullopt}}) == 3);
    CHECK(trace_with({{4, 0, std::nullopt, 2}}, {{"alliance", 2, 1, 11, std::nullopt}}) == 3);  // allied only after the year
    CHECK(trace_with({{4, 0, std::nullopt, 2}}, {{"alliance", 2, 1, 0, I64{10}}}) == 3);        // the alliance ended that year
    CHECK(trace_with({{4, 0, I64{10}, 1}}, {}) == 3);                                         // D lost in the year built
    CHECK(trace_with({{4, 10, std::nullopt, 1}}, {}) == 1);                                   // D won in the year built
    // W8: the road through D strays without the realm (the control rows taken away from the reader's inputs)
    GridDef gd = grid_def("split");
    gd.control = {{4, 0, std::nullopt, 1}};
    Inputs w = grid_inputs(gd);
    const Network net = network(w);
    CHECK(road_table_problem(w, net.rows).empty());
    Inputs bare = grid_inputs(grid_def("split"));
    CHECK(road_table_problem(bare, net.rows) == "road: row r1 strays from its regions");
}

TEST_CASE("P6-03 L-N9, look round three: a later road rides an earlier road's cells outside its own regions") {
    // grid split with road 1 built through D (path A, D, B) and road 2 from town 1 to a third town in B on the path A, B
    // ten years later: with shared_ground 1 road 2 rides road 1 across D at the strict tier; with 0 only the box finds it
    const auto make = [](I64 ground) {
        GridDef gd = grid_def("split");
        gd.set["shared_ground"] = ground;
        gd.towns.push_back({3, 13, 1});
        gd.roads.front().regions = {1, 4, 2};
        GridDef::RoadLine r2 = gd.roads.front();
        r2.id = 2;
        r2.to = 3;
        r2.regions = {1, 2};
        r2.year = 20;
        gd.roads.push_back(r2);
        return grid_inputs(gd);
    };
    Inputs on = make(1);
    const Network net = network(on);
    REQUIRE(net.rows.size() >= 2U);
    const Row& r1 = net.rows[0];
    const Row& r2 = net.rows[1];
    CHECK(r1.trace == 1);
    CHECK(r2.trace == 1);
    const auto c1 = cells_of(r1, on.N), c2 = cells_of(r2, on.N);
    const std::set<I32> s1(c1.begin(), c1.end());
    bool crossed = false;
    for (const I32 c : c2) {
        if (on.grid.region[sz(c)] != 4) continue;
        crossed = true;
        CHECK_MESSAGE(s1.count(c) != 0U, "road 2 leaves road 1 inside D at " << c);
    }
    CHECK(crossed);
    CHECK(road_table_problem(on, net.rows).empty());
    CHECK(invariants(on, net.rows).empty());
    // the reader without routes.shared_ground (or 0): road 2's cells in D stray
    on.shared_ground = 0;
    CHECK(road_table_problem(on, net.rows) == "road: row r2 strays from its regions");
    // shared_ground 0: the second road is found only by the box
    Inputs off = make(0);
    const Network noff = network(off);
    REQUIRE(noff.rows.size() >= 2U);
    CHECK(noff.rows[1].trace == 3);
    CHECK(road_table_problem(off, noff.rows).empty());
    // the library's trace_land at the strict tier with the same ground is the port's
    if (p603api::INTEGRATED && p603api::engine_is_045()) {
        std::vector<U8> ground(sz(on.N * on.N), 0);
        for (const I32 c : c1) ground[sz(c)] = 1;
        const Event& e = on.events[1];
        const I64 src = on.cell(e.from), dst = on.cell(e.to);
        const LandRule rule{1, e.regions, works_cells(on, e.regions), end_cells(on.grid, {src, dst}), std::nullopt, 0, {}, &ground};
        const Trace want = trace_land(on.grid, rule, src, dst, ground);
        CHECK(want.tier == 1);
        const Trace got = p603api::engine_trace_land(on.grid, rule, static_cast<std::int32_t>(src), static_cast<std::int32_t>(dst), ground);
        CHECK(got.cells == want.cells);
        CHECK(got.cost == want.cost);
    }
}

TEST_CASE("P6-03 look round three J1: shared_wander_permille scales the wander term on shared cells only") {
    const auto grid_with = [](I64 wander, I64 swp) {
        GridDef gd = grid_def("network");
        if (wander >= 0) gd.set["wander_permille"] = wander;
        gd.set["shared_wander_permille"] = swp;
        return grid_inputs(gd);
    };
    const Inputs base = grid_with(-1, 1000), zero = grid_with(-1, 0), nowander = grid_with(0, 1000);
    REQUIRE(base.grid.t.at("wander_permille") > 0);
    I64 differ = 0;
    for (I64 v = 1; v < base.N * base.N; ++v) {
        if (v % base.N == 0 || !base.grid.land(v) || !base.grid.land(v - 1)) continue;
        CAPTURE(v);
        // off a shared cell nothing changes
        CHECK(zero.grid.land_cost(v - 1, v, false, false) == base.grid.land_cost(v - 1, v, false, false));
        // on a shared cell at 0 the wander is gone: the cost of a world without wander
        CHECK(zero.grid.land_cost(v - 1, v, true, false) == nowander.grid.land_cost(v - 1, v, true, false));
        differ += zero.grid.land_cost(v - 1, v, true, false) != base.grid.land_cost(v - 1, v, true, false) ? 1 : 0;
    }
    CHECK(differ > 0);
}

TEST_CASE("P6-03 impl notes \"Untraced roads\" 3, 4: tier 4 over the whole map, stored as trace 3, outside its box") {
    Inputs w = grid_inputs(grid_def("tier4"));
    const Network net = network(w);
    const Row& r = net.rows.front();
    CHECK(r.trace == 3);
    const auto box = tier3_box(w, w.events.front().regions);
    bool outside = false;
    for (const I32 c : cells_of(r, w.N)) {
        outside = outside || c % w.N < box[0] || c % w.N > box[2] || c / w.N < box[1] || c / w.N > box[3];
        CHECK(w.grid.water[sz(c)] != LAKE);
    }
    CHECK(outside);
    // tiers 1 to 3 fail on the same shared cells; tier 4 finds the path
    const std::vector<U8> shared(sz(w.N * w.N), 0);
    const Event& e = w.events.front();
    const I64 src = w.cell(e.from), dst = w.cell(e.to);
    for (I64 tier = 1; tier <= 4; ++tier) {
        LandRule rule{tier, e.regions, works_cells(w, e.regions), end_cells(w.grid, {src, dst}), std::nullopt, 0, {}, nullptr};
        if (tier == 3) rule.box = box;
        CHECK(trace_land(w.grid, rule, src, dst, shared).tier == (tier == 4 ? 4 : 0));
    }
    CHECK(invariants(w, net.rows).empty());
}

TEST_CASE("P6-03 L-N6: smoothing off is the search's chain; on, fixed cells stay and the invariants hold") {
    {
        // smooth_cells 0 (the fixture value): every row is the found chain
        Inputs w = grid_inputs(grid_def("smooth"));
        w.grid.t["smooth_cells"] = 0;
        const Network off = network(w), raw = network(w, false);
        REQUIRE(off.rows.size() == raw.rows.size());
        for (std::size_t k = 0; k < off.rows.size(); ++k) CHECK(off.rows[k] == raw.rows[k]);
        CHECK(smoothing_per_row(w, off.rows).problems.empty());
        CHECK(smoothing_per_row(w, off.rows).changed == 0);
    }
    for (const char* name : {"smooth", "network", "river", "trails", "pass"}) {
        CAPTURE(name);
        Inputs w = grid_inputs(grid_def(name));
        if (w.grid.t.at("smooth_cells") == 0) w.grid.t["smooth_cells"] = 6;
        const Network net = network(w);
        CHECK(road_table_problem(w, net.rows).empty());
        CHECK(invariants(w, net.rows).empty());
        const RowSmoothing sm = smoothing_per_row(w, net.rows);
        CHECK_MESSAGE(sm.problems.empty(), (sm.problems.empty() ? "" : sm.problems.front()));
        if (std::string(name) == "smooth") CHECK(sm.changed > 0);
        // a chain of fewer than three cells is returned as given
        const LandRule rule{1, {1}, {}, {}, std::nullopt, 0, {}, nullptr};
        const std::vector<U8> none(sz(w.N * w.N), 0);
        CHECK(smooth(w.grid, rule, {0, 1}, none, 1).size() == 2U);
    }
}

TEST_CASE("P6-03 6.2: works cells: a pass's path, a cut's disc, none for a walkable border") {
    for (const char* name : {"pass", "cut"}) {
        CAPTURE(name);
        const Inputs w = grid_inputs(grid_def(name));
        REQUIRE_FALSE(w.events.empty());
        const auto works = works_cells(w, w.events.front().regions);
        CHECK_FALSE(works.empty());
        for (const I64 c : works) {
            const I64 r = w.grid.region[sz(c)];
            CHECK((r == w.events.front().regions[0] || r == w.events.front().regions[1]));
        }
        const Network net = network(w);
        CHECK(net.rows.front().trace == 1);   // the works let tier 1 cross the ridge
    }
    const Inputs w = grid_inputs(grid_def("hill"));
    if (!w.events.empty()) CHECK(works_cells(w, w.events.front().regions).empty());
}

TEST_CASE("P6-03 8.3: a trail's years: the later founding, the earlier ruin and its event, the smaller id on a tie") {
    Inputs w;
    w.settlements[1] = Settlement{0, 0, 1, 100, std::nullopt, 0};
    w.settlements[2] = Settlement{1, 0, 1, 300, std::nullopt, 0};
    w.settlements[3] = Settlement{2, 0, 1, 50, 900, 77};
    w.settlements[4] = Settlement{3, 0, 1, 60, 900, 88};
    CHECK(trail_years(w, 1, 2) == Years{300, std::nullopt, 0});
    CHECK(trail_years(w, 1, 3) == Years{100, 900, 77});
    CHECK(trail_years(w, 3, 4) == Years{60, 900, 77});
}

TEST_CASE("P6-03 14.2: in force and old road") {
    Row r;
    r.kind = 1;
    r.built_year = 10;
    r.ended_year = 50;
    CHECK_FALSE(in_force(r, 9));
    CHECK(in_force(r, 10));
    CHECK(in_force(r, 49));
    CHECK_FALSE(in_force(r, 50));
    CHECK_FALSE(old_road(r, 49));
    CHECK(old_road(r, 50));
    r.kind = 3;
    CHECK_FALSE(old_road(r, 60));   // a trail is never an old road
    r.ended_year.reset();
    CHECK(in_force(r, 1000000));
}

TEST_CASE("P6-03 9: the network grid: order, shared discount, trails after roads, the port's invariants") {
    Inputs w = grid_inputs(grid_def("network"));
    const Network net = network(w);
    CHECK(road_table_problem(w, net.rows).empty());
    CHECK(invariants(w, net.rows).empty());
    I64 last_event = 0;
    bool trail_seen = false;
    for (const Row& r : net.rows) {
        if (r.kind == 3) {
            trail_seen = true;
            continue;
        }
        CHECK_FALSE(trail_seen);
        CHECK(r.built_event > last_event);
        last_event = r.built_event;
    }
    // the same network twice is the same bytes (no state between runs)
    CHECK(rows_hash(network(w).rows) == rows_hash(net.rows));
}

// --- the library against the port on the hand grids ----------------------------------------------------------------

TEST_CASE("P6-03 13.3: the library's trace_land is the port's for every tier on the tier grids") {
    P603_REQUIRE_INTEGRATED();
    for (const char* name : {"ties", "corners", "hill", "pass", "cut", "steep", "split", "lakesplit", "river", "coast", "lake", "lakeoff",
                             "lakewide", "lakesame", "tier4", "smooth"}) {
        CAPTURE(name);
        Inputs w = grid_inputs(grid_def(name));
        const std::vector<U8> shared(sz(w.N * w.N), 0);
        for (const Event& e : w.events) {
            if (e.kind != EV_ROAD) continue;
            const I64 src = w.cell(e.from), dst = w.cell(e.to);
            const auto works = works_cells(w, e.regions);
            const auto ends = end_cells(w.grid, {src, dst});
            const auto& body = w.grid.bodies();
            const I64 B = body[sz(src)] != body[sz(dst)] ? w.grid.t.at("bridge_cells") : 0;
            for (I64 tier = 1; tier <= 4; ++tier) {
                LandRule rule{tier, e.regions, works, ends, std::nullopt, B, w.realm(e.builder, e.year), nullptr};
                if (tier == 3) rule.box = tier3_box(w, e.regions);
                const Trace want = trace_land(w.grid, rule, src, dst, shared);
                const Trace got = p603api::engine_trace_land(w.grid, rule, static_cast<std::int32_t>(src), static_cast<std::int32_t>(dst), shared);
                CHECK(got.tier == want.tier);
                CHECK(got.cost == want.cost);
                CHECK(got.cells == want.cells);
            }
        }
    }
}

TEST_CASE("P6-03 L-N6: the library's smooth_land is the port's on every road and trail chain of the hand grids") {
    P603_REQUIRE_INTEGRATED();
    for (const char* name : {"smooth", "network", "river", "trails", "pass", "cut", "tier4", "lakesplit", "coast", "hill"}) {
        CAPTURE(name);
        Inputs w = grid_inputs(grid_def(name));
        for (const I64 n : {I64{6}, I64{24}}) {
            CAPTURE(n);
            w.grid.t["smooth_cells"] = n;
            const Network net = network(w);
            const RowSmoothing sm = smoothing_per_row(
                w, net.rows, [&](const LandRule& rule, const std::vector<I32>& c, const std::vector<U8>& mask, const std::vector<U8>* near, bool trail) {
                    return p603api::engine_smooth(w.grid, rule, c, mask, near, trail);
                });
            CHECK_MESSAGE(sm.problems.empty(), (sm.problems.empty() ? "" : sm.problems.front()));
        }
    }
}

TEST_CASE("P6-03 13.3: the library's trace_sea is the port's on the sea grid, with a shared discount") {
    P603_REQUIRE_INTEGRATED();
    Inputs w = grid_inputs(grid_def("sea"));
    std::vector<U8> shared(sz(w.N * w.N), 0);
    for (const Event& e : w.events) {
        if (e.kind != EV_SEA) continue;
        const Site& a = w.sites.at(e.sites[0]);
        const Site& b = w.sites.at(e.sites[1]);
        const I64 src = a.y * w.N + a.x, dst = b.y * w.N + b.x;
        const Trace want = trace_sea(w.grid, src, dst, shared);
        const Trace got = p603api::engine_trace_sea(w.grid, static_cast<std::int32_t>(src), static_cast<std::int32_t>(dst), shared);
        CHECK(got.cells == want.cells);
        CHECK(got.cost == want.cost);
        for (const I32 c : want.cells) shared[sz(c)] = 1;
    }
}

}  // TEST_SUITE
