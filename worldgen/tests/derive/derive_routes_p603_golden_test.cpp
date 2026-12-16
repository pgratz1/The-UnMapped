// P6-03 road network (docs/specs/p6-03-road-network.md r1), 24.2 items 2 to 5, 9, 11 and 25: the golden file
// worldgen/tests/golden/p6-03-routes.txt, written by the test writer's reference p6_03_routes_reference.py from the spec
// alone. Part 1 (runs now): the C++ port (p6_03_checks.hpp) gives every vector, grid line, reader line and canvas hash
// of the golden. Part 2 (after integration): the library's pure functions of 13.3 give the same vectors, and the
// golden's world cases are the stored `road` tables of 0.45.0 worlds (rows hash, [routes] lines, draw hashes).

#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_03_api.hpp"

namespace {

using namespace p603_f;

struct Golden {
    std::vector<std::vector<std::string>> lines;   // split at spaces, comments dropped
    std::vector<std::string> raw;
    [[nodiscard]] std::vector<std::vector<std::string>> of(const std::string& w0) const {
        std::vector<std::vector<std::string>> out;
        for (const auto& l : lines) {
            if (!l.empty() && l[0] == w0) out.push_back(l);
        }
        return out;
    }
    [[nodiscard]] std::vector<std::string> raw_of(const std::string& prefix) const {
        std::vector<std::string> out;
        for (const auto& l : raw) {
            if (l.rfind(prefix, 0) == 0) out.push_back(l);
        }
        return out;
    }
};
const Golden& golden() {
    static const Golden g = [] {
        Golden x;
        const std::string path = std::string(UNMAPPED_TEST_SOURCE_ROOT) + "/worldgen/tests/golden/p6-03-routes.txt";
        std::ifstream in(path, std::ios::binary);
        REQUIRE_MESSAGE(in.good(), "missing " << path);
        for (std::string l; std::getline(in, l);) {
            REQUIRE_MESSAGE((l.empty() || l.back() != '\r'), "golden file is not LF");
            if (l.empty() || l[0] == '#') continue;
            x.raw.push_back(l);
            x.lines.push_back(split(l, ' '));
        }
        return x;
    }();
    return g;
}
I64 n(const std::string& s) { return std::stoll(s); }
std::uint64_t u(const std::string& s) { return std::stoull(s); }

// The 32 x 24 canvas of 24.2 item 11 (reference canvas_rows).
struct Canvas {
    I64 W = 32, H = 24;
    std::vector<Row> rows;
    std::vector<I64> water;
};
Canvas canvas() {
    Canvas c;
    const auto chain = [&](I64 x0, I64 x1, I64 y) {
        std::vector<I32> v;
        for (I64 x = x0; x < x1; ++x) v.push_back(static_cast<I32>(y * c.W + x));
        return v;
    };
    const auto row = [&](std::vector<I64> v, const std::vector<I32>& cells, std::optional<I64> ended) {
        Row r;
        r.id = v[0];
        r.kind = v[1];
        r.width = v[2];
        r.from_settlement = v[3];
        r.to_settlement = v[4];
        r.from_site = v[5];
        r.to_site = v[6];
        r.builder = v[7];
        r.partner = v[8];
        r.built_year = v[9];
        r.built_event = v[10];
        r.ended_year = ended;
        r.ending_event = v[11];
        r.trace = 1;
        r.cells = static_cast<I64>(cells.size());
        r.points = encode_points(cells, c.W);
        return r;
    };
    c.rows = {row({1, 1, 2, 1, 2, 0, 0, 1, 0, 10, 5, 9}, chain(2, 21, 5), 50), row({2, 2, 2, 3, 4, 0, 0, 1, 0, 20, 6, 0}, chain(4, 16, 12), {}),
              row({3, 4, 0, 1, 3, 1, 2, 1, 2, 30, 7, 0}, chain(22, 31, 2), {}), row({4, 3, 1, 5, 6, 0, 0, 0, 0, 15, 0, 11}, chain(3, 12, 18), 80)};
    c.water.assign(sz(c.W * c.H), 0);
    for (I64 y = 0; y < c.H; ++y) c.water[sz(y * c.W + 9)] = 1;
    for (I64 x = 21; x < 32; ++x) {
        for (I64 y = 0; y < 4; ++y) c.water[sz(y * c.W + x)] = 3;
    }
    return c;
}
DrawOptions opts_of(const std::string& name) {
    DrawOptions o;
    if (name == "roads") {
        o.trails = o.sea_routes = o.old_roads = false;
    } else if (name == "no-old") {
        o.old_roads = false;
    }
    return o;
}
std::string canvas_hash(const Canvas& c, I64 k, I64 y, const DrawOptions& o) {
    std::vector<U8> buf(sz(3 * c.W * k * c.H * k), 0);
    REQUIRE(draw_routes(buf, c.W, c.H, k, c.rows, c.water, y, o));
    return worldgen::sha256_hex(std::span<const U8>(buf.data(), buf.size()));
}

// The reader's corrupt copies of the network grid (reference corruptions): (label, rows).
std::vector<std::pair<std::string, std::vector<Row>>> corruptions(const Inputs& w, const std::vector<Row>& rows) {
    std::vector<std::pair<std::string, std::vector<Row>>> out;
    std::size_t first = 0;
    while (!((rows[first].kind == 1 || rows[first].kind == 2) && (rows[first].trace == 1 || rows[first].trace == 2))) ++first;
    const auto mut = [&](const std::string& label, std::size_t i, const std::function<void(Row&)>& f) {
        std::vector<Row> rs = rows;
        f(rs[i]);
        out.push_back({label, rs});
    };
    const Row r = rows[first];
    mut("W1-kind", first, [](Row& x) { x.kind = 5; });
    mut("W1-width", first, [](Row& x) { x.width = 1; });
    mut("W1-id", first, [](Row& x) { x.id += 100; });
    mut("W2-cells", first, [](Row& x) { x.cells += 1; });
    mut("W2-blob", first, [](Row& x) { x.points.push_back(0); });
    mut("W2-trace0", first, [](Row& x) { x.trace = 0; });
    mut("W3-year", first, [](Row& x) { x.built_year += 1; });
    mut("W3-builder", first, [](Row& x) { x.builder += 1; });
    mut("W3-kind", first, [](Row& x) { x.kind = 3 - x.kind; });
    mut("W3-site", first, [](Row& x) { x.from_site = 1; });
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].kind != 4) continue;
        mut("W4-site", i, [](Row& x) { x.from_site = x.to_site; });
        mut("W4-partner", i, [](Row& x) { x.partner += 1; });
        break;
    }
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].kind != 3) continue;
        mut("W5-built", i, [](Row& x) { x.built_year += 1; });
        mut("W5-event", i, [](Row& x) { x.built_event = 1; });
        break;
    }
    std::vector<std::size_t> nt;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].kind != 3) nt.push_back(i);
    }
    if (nt.size() >= 2U) {
        std::vector<Row> rs = rows;
        std::swap(rs[nt[0]], rs[nt[1]]);
        rs[nt[0]].id = rows[nt[0]].id;
        rs[nt[1]].id = rows[nt[1]].id;
        out.push_back({"W6-swap", rs});
    }
    if (!nt.empty()) {   // the last non-trail row dropped and the later ids moved down (lead ruling R-1)
        std::vector<Row> rs;
        for (std::size_t i = 0; i < rows.size(); ++i) {
            if (i != nt.back()) rs.push_back(rows[i]);
        }
        for (std::size_t i = 0; i < rs.size(); ++i) rs[i].id = static_cast<I64>(i) + 1;
        out.push_back({"W6-missing", rs});
    }
    std::vector<I32> rv = cells_of(r, w.N);
    std::reverse(rv.begin(), rv.end());
    mut("W7-reversed", first, [&](Row& x) { x.points = encode_points(rv, w.N); });
    return out;
}

const Inputs& network_grid() {
    static const Inputs w = [] {
        for (const GridDef& gd : parse_grids()) {
            if (gd.name == "network") return grid_inputs(gd);
        }
        FAIL("grids.txt has no grid `network`");
        return Inputs{};
    }();
    return w;
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-03 25: the golden's constants, fields, colours and [routes] keys are the spec's") {
    const Golden& g = golden();
    std::map<std::string, std::string> c;
    for (const auto& l : g.raw_of("constant ")) {
        const auto sp = l.find(' ', 9);
        c[l.substr(9, sp - 9)] = l.substr(sp + 1);
    }
    CHECK(c["version"] == p603api::GENERATOR_SPEC);
    CHECK(c["schema"] == std::to_string(p603api::SCHEMA_SPEC));
    CHECK(c["report_header"] == p603api::REPORT_HEADER_SPEC);
    CHECK(c["stream"] == std::to_string(p603api::STREAMS_SPEC) + " " + p603api::STREAM_NAME);
    CHECK(c["streams"] == std::to_string(p603api::STREAMS_SPEC));
    CHECK(c["bridge_class"] == std::to_string(p603api::BRIDGE_CLASS));
    CHECK(c["empty_world_pages"] == std::to_string(p603api::EMPTY_WORLD_PAGES));
    const auto fl = g.of("field");
    REQUIRE(fl.size() == fields().size());
    for (std::size_t k = 0; k < fl.size(); ++k) {
        CAPTURE(fl[k][1]);
        CHECK(fl[k][1] == fields()[k].name);
        CHECK(n(fl[k][2]) == fields()[k].lo);
        CHECK(n(fl[k][3]) == fields()[k].hi);
        CHECK(n(fl[k][4]) == fields()[k].value);
    }
    const std::vector<std::pair<std::string, Rgb>> colours = {{"ROUTE_ROAD_CORE", ROUTE_ROAD_CORE},
                                                              {"ROUTE_ROAD_EDGE", ROUTE_ROAD_EDGE},
                                                              {"ROUTE_BRIDGE_EDGE", ROUTE_BRIDGE_EDGE},
                                                              {"ROUTE_TRAIL", ROUTE_TRAIL},
                                                              {"ROUTE_SEA", ROUTE_SEA},
                                                              {"ROUTE_OLD_ROAD", ROUTE_OLD_ROAD},
                                                              {"ROUTE_OLD_ROAD_EDGE", ROUTE_OLD_ROAD_EDGE}};
    const auto cl = g.of("colour");
    REQUIRE(cl.size() == colours.size());
    for (std::size_t k = 0; k < cl.size(); ++k) {
        CHECK(cl[k][1] == colours[k].first);
        CHECK(n(cl[k][2]) == colours[k].second.r);
        CHECK(n(cl[k][3]) == colours[k].second.g);
        CHECK(n(cl[k][4]) == colours[k].second.b);
    }
    const auto kl = g.of("routes_key");
    REQUIRE(kl.size() == routes_keys().size());
    for (std::size_t k = 0; k < kl.size(); ++k) CHECK(kl[k][1] == routes_keys()[k]);
}

TEST_CASE("P6-03 4.1, 4.2, 13.2: the port gives the golden's cost, wander and codec vectors") {
    const Golden& g = golden();
    const Tuning t = interim();
    const auto costs = g.of("cost");
    REQUIRE(costs.size() >= 8U);
    for (const auto& l : costs) {
        CAPTURE(l[1]);
        CHECK(cost_formula(t, n(l[2]) != 0, n(l[3]), n(l[4]), n(l[5]) != 0, n(l[6]), n(l[7]), n(l[8]), n(l[9]) != 0, n(l[10]) != 0) ==
              n(l[11]));
    }
    // 11: the bound of w at the shipped values before the steep factor: 7 * (1000 + cap^2/ref^2 * 1000) * (1000 +
    // shore + wander max) / 1000 + bridge.
    const I64 G = t.at("grade_ref_permille"), cap = t.at("grade_cap_permille");
    CHECK(7 * (1000 + cap * cap * 1000 / (G * G)) * (1000 + t.at("shore_permille") + t.at("wander_permille")) / 1000 + t.at("bridge_cost") ==
          n(g.of("cost_bound_shipped").at(0)[1]));
    const auto wk = g.of("wander_key").at(0);
    const std::uint64_t key = wander_key(u(wk[1]));
    CHECK(key == u(wk[2]));
    for (const auto& l : g.of("lattice")) CHECK(lattice(key, n(l[1]), n(l[2])) == n(l[3]));
    const std::vector<std::pair<I64, I64>> xy = {{0, 0}, {1, 0}, {7, 7}, {8, 8}, {10, 3}, {511, 511}, {1023, 0}, {1023, 1023}, {100, 900}};
    for (const auto& l : g.of("wander")) {
        Tuning tw = t;
        tw["wander_cells"] = n(l[1]);
        tw["wander_permille"] = n(l[2]);
        REQUIRE(l.size() == 3 + xy.size());
        for (std::size_t k = 0; k < xy.size(); ++k) CHECK(wander_at(key, xy[k].first, xy[k].second, tw) == n(l[3 + k]));
    }
    for (const auto& l : g.of("interp")) CHECK(interp(n(l[1]), n(l[2]), n(l[3]), n(l[4]), n(l[5]), n(l[6]), n(l[7])) == n(l[8]));
    for (const auto& l : g.of("codec")) {
        CAPTURE(l[1]);
        const I64 N = n(l[2]);
        std::vector<I32> cells;
        if (l[3] != "-") {
            for (const std::string& p : split(l[3], ';')) {
                const auto c = split(p, ',');
                cells.push_back(static_cast<I32>(n(c[1]) * N + n(c[0])));
            }
        }
        CHECK(hex(encode_points(cells, N)) == l[4]);
        const auto back = decode_points(unhex(l[4]), N);
        REQUIRE(back.has_value());
        CHECK(*back == cells);
    }
    for (const auto& l : g.of("decode")) {
        CAPTURE(l[1]);
        const bool accepted = decode_points(unhex(l[3] == "-" ? "" : l[3]), n(l[2])).has_value();
        CHECK((accepted ? "accepted" : "refused") == l[4]);
    }
}

TEST_CASE("P6-03 5 to 10, 15, 16: the port gives the golden's grid lines (probes, works, candidates, rows, reader, routes, draw)") {
    const auto want = golden().raw_of("");
    std::vector<std::string> g;
    for (const std::string& l : want) {
        static const std::vector<std::string> kinds = {"probe ", "works ", "candidates ", "row ", "untraced ", "problem ", "routes ", "draw "};
        for (const std::string& k : kinds) {
            if (l.rfind(k, 0) == 0) g.push_back(l);
        }
    }
    const std::vector<std::string> got = grid_lines();
    REQUIRE(got.size() == g.size());
    for (std::size_t k = 0; k < got.size(); ++k) CHECK(got[k] == g[k]);
}

TEST_CASE("P6-03 15: the port's first error on each corrupt copy of the network grid is the golden's") {
    const Inputs& w = network_grid();
    const Network net = network(w);
    REQUIRE(road_table_problem(w, net.rows).empty());
    const auto want = golden().of("reader");
    const auto cs = corruptions(w, net.rows);
    REQUIRE(cs.size() == want.size());
    for (std::size_t k = 0; k < cs.size(); ++k) {
        CAPTURE(cs[k].first);
        CHECK(want[k][2] == cs[k].first);
        const std::string line = golden().raw_of("reader network " + cs[k].first + " ").at(0);
        CHECK(road_table_problem(w, cs[k].second) == line.substr(("reader network " + cs[k].first + " ").size()));
    }
}

TEST_CASE("P6-03 17.4: the port's canvas hashes are the golden's") {
    const Canvas c = canvas();
    const auto want = golden().of("canvas");
    std::size_t seen = 0;
    for (const auto& l : want) {
        if (l[2] == "scale3") {
            CHECK(canvas_hash(c, 3, n(l[1]), {}) == l[3]);
        } else {
            CHECK(canvas_hash(c, 1, n(l[1]), opts_of(l[2])) == l[3]);
        }
        ++seen;
    }
    CHECK(seen == 34U);
}

TEST_CASE("P6-03 17.4: hand-checked pixels of the canvas (24.2 item 11)") {
    const Canvas c = canvas();
    const auto px = [&](const std::vector<U8>& b, I64 x, I64 y) {
        const std::size_t o = sz((y * c.W + x) * 3);
        return std::array<int, 3>{b[o], b[o + 1], b[o + 2]};
    };
    const auto col = [](Rgb x) { return std::array<int, 3>{x.r, x.g, x.b}; };
    const std::array<int, 3> black{0, 0, 0};
    std::vector<U8> b(sz(3 * c.W * c.H), 0);
    REQUIRE(draw_routes(b, c.W, c.H, 1, c.rows, c.water, 40));
    CHECK(px(b, 2, 5) == col(ROUTE_ROAD_CORE));
    CHECK(px(b, 2, 4) == col(ROUTE_ROAD_EDGE));
    CHECK(px(b, 9, 4) == col(ROUTE_BRIDGE_EDGE));   // look round two: the bridge case on the river beside a bridge cell
    CHECK(px(b, 9, 13) == col(ROUTE_BRIDGE_EDGE));
    CHECK(px(b, 9, 3) == black);
    CHECK(px(b, 9, 12) == col(ROUTE_ROAD_CORE));
    CHECK(px(b, 3, 18) == col(ROUTE_TRAIL));
    CHECK(px(b, 4, 18) == black);   // trails dotted: every second cell, uncased
    CHECK(px(b, 3, 17) == black);
    CHECK(px(b, 25, 2) == col(ROUTE_SEA));
    CHECK(px(b, 26, 2) == black);   // sea: four of every six cells
    CHECK(px(b, 22, 3) == col(ROUTE_SEA));   // the ends run down to the harbour glyph, k = 1 to 6
    CHECK(px(b, 30, 8) == col(ROUTE_SEA));
    CHECK(px(b, 30, 9) == black);
    std::vector<U8> b50(sz(3 * c.W * c.H), 0);
    REQUIRE(draw_routes(b50, c.W, c.H, 1, c.rows, c.water, 50));
    CHECK(px(b50, 2, 5) == col(ROUTE_OLD_ROAD));   // ended in 50: an old road, cased in its own colour
    CHECK(px(b50, 2, 4) == col(ROUTE_OLD_ROAD_EDGE));
    std::vector<U8> bad(sz(3 * c.W * c.H), 0);
    CHECK_FALSE(draw_routes(bad, c.W, c.H, 0, c.rows, c.water, 40));
    CHECK_FALSE(draw_routes(bad, c.W, c.H, 2, c.rows, c.water, 40));
}

// --- Part 2: the library -----------------------------------------------------------------------------------------

TEST_CASE("P6-03 13.3: the library's encode_points, decode_points and wander_at give the golden's vectors") {
    P603_REQUIRE_INTEGRATED();
    const Golden& g = golden();
    for (const auto& l : g.of("codec")) {
        CAPTURE(l[1]);
        const auto N = static_cast<std::int32_t>(n(l[2]));
        const auto cells = decode_points(unhex(l[4]), N).value();
        CHECK(hex(p603api::engine_encode_points(cells, N)) == l[4]);
        const auto back = p603api::engine_decode_points(unhex(l[4]), N);
        REQUIRE(back.has_value());
        CHECK(*back == cells);
    }
    for (const auto& l : g.of("decode")) {
        CAPTURE(l[1]);
        const bool accepted = p603api::engine_decode_points(unhex(l[3] == "-" ? "" : l[3]), static_cast<std::int32_t>(n(l[2]))).has_value();
        CHECK((accepted ? "accepted" : "refused") == l[4]);
    }
    const std::uint64_t key = wander_key(u(g.of("wander_key").at(0)[1]));
    const std::vector<std::pair<std::int32_t, std::int32_t>> xy = {{0, 0}, {1, 0}, {7, 7}, {8, 8}, {10, 3}, {511, 511}, {1023, 0}, {1023, 1023}, {100, 900}};
    for (const auto& l : g.of("wander")) {
        Tuning tw = interim();
        tw["wander_cells"] = n(l[1]);
        tw["wander_permille"] = n(l[2]);
        for (std::size_t k = 0; k < xy.size(); ++k) CHECK(p603api::engine_wander_at(key, xy[k].first, xy[k].second, tw) == n(l[3 + k]));
    }
}

TEST_CASE("P6-03 13.3: the library's trace_land, trace_sea and trail_candidates give the golden's grid probes and candidates") {
    P603_REQUIRE_INTEGRATED();
    const Golden& g = golden();
    for (const GridDef& gd : parse_grids()) {
        if (is_ferry_grid(gd)) continue;   // P6-06a: the ferry grids live in p6-06a-ferries.txt
        Inputs w = grid_inputs(gd);
        for (const Probe& pr : gd.probes) {
            CAPTURE(gd.name);
            CAPTURE(pr.label);
            const auto want = g.raw_of("probe " + gd.name + " " + pr.label + " ").at(0);
            const I64 N = w.N;
            const auto src = static_cast<std::int32_t>(pr.sy * N + pr.sx), dst = static_cast<std::int32_t>(pr.ty * N + pr.tx);
            const Tuning saved = w.grid.t;
            if (pr.max) w.grid.t["max_settled"] = *pr.max;
            const std::vector<U8> shared(sz(N * N), 0);
            Trace t;
            if (pr.sea) {
                t = p603api::engine_trace_sea(w.grid, src, dst, shared);
            } else {
                const LandRule rule{pr.tier, pr.regions, {}, end_cells(w.grid, {src, dst}), std::nullopt, 0, {}, nullptr};
                t = p603api::engine_trace_land(w.grid, rule, src, dst, shared);
            }
            w.grid.t = saved;
            CHECK("probe " + gd.name + " " + pr.label + " " + d(t.tier) + " " + d(t.cost) + " " + hex(encode_points(t.cells, N)) == want);
        }
        const Network net = network(w);
        std::vector<Row> roads;
        for (const Row& r : net.rows) {
            if (r.kind == 1 || r.kind == 2) roads.push_back(r);
        }
        std::string cs;
        for (const Candidate& c : p603api::engine_trail_candidates(w, roads)) cs += (cs.empty() ? "" : ";") + d(c.o) + "," + d(c.s) + "," + d(c.t);
        CHECK("candidates " + gd.name + " " + (cs.empty() ? "-" : cs) == g.raw_of("candidates " + gd.name + " ").at(0));
    }
}

TEST_CASE("P6-03 13.3: the library's step_cost is the port's on every step of the hill and river grids") {
    P603_REQUIRE_INTEGRATED();
    for (const GridDef& gd : parse_grids()) {
        if (gd.name != "hill" && gd.name != "river" && gd.name != "coast") continue;
        const Inputs w = grid_inputs(gd);
        const Grid& g = w.grid;
        for (I64 v = 0; v < w.N * w.N; ++v) {
            if (!g.land(v)) continue;
            g.each_nbr(v, [&](I64 u) {
                if (!g.land(u)) return;
                for (const bool shared : {false, true}) {
                    for (const bool steep : {false, true}) {
                        CHECK(p603api::engine_step_cost(g, static_cast<std::int32_t>(u), static_cast<std::int32_t>(v), shared, steep) ==
                              g.land_cost(u, v, shared, steep));
                    }
                }
            });
        }
    }
}

TEST_CASE("P6-03 17.4: the library's draw_routes gives the golden's canvas hashes and refuses a bad scale") {
    P603_REQUIRE_INTEGRATED();
    const Canvas c = canvas();
    std::vector<U8> water;
    for (const I64 x : c.water) water.push_back(static_cast<U8>(x));
    for (const auto& l : golden().of("canvas")) {
        const std::uint32_t k = l[2] == "scale3" ? 3U : 1U;
        std::vector<U8> buf(sz(3 * c.W * k * c.H * k), 0);
        REQUIRE(p603api::engine_draw_rows(buf, 32, 24, k, c.rows, water, n(l[1]), l[2] == "scale3" ? DrawOptions{} : opts_of(l[2])));
        CHECK(worldgen::sha256_hex(std::span<const U8>(buf.data(), buf.size())) == l[3]);
    }
    std::vector<U8> buf(sz(3 * c.W * c.H), 0);
    CHECK_FALSE(p603api::engine_draw_rows(buf, 32, 24, 0, c.rows, water, 40, {}));
    CHECK_FALSE(p603api::engine_draw_rows(buf, 32, 24, 17, c.rows, water, 40, {}));
    CHECK_FALSE(p603api::engine_draw_rows(buf, 32, 24, 2, c.rows, water, 40, {}));
}

TEST_CASE("P6-03 25: the golden's world cases are the stored road tables of 0.45.0 worlds") {
    P603_REQUIRE_INTEGRATED();
    struct Case {
        std::string name;
        const worldgen::data::ContentSet* content;
        std::uint64_t seed;
        std::int64_t size;
    };
    // The slow suite holds the 1024 cases; here the 512 ones.
    const std::vector<Case> cases = {{"roads-small-0-512", &p603api::small_content(), 0, 512}, {"roads-small-1-512", &p603api::small_content(), 1, 512},
                                     {"roads-small-2-512", &p603api::small_content(), 2, 512}, {"roads-small-3-512", &p603api::small_content(), 3, 512},
                                     {"roads-small-4-512", &p603api::small_content(), 4, 512}, {"roads-sea-8-512", &p603api::sea_content(), 8, 512}};
    for (const Case& c : cases) {
        CAPTURE(c.name);
        const std::string path = p603api::generated(c.seed, c.size, *c.content, c.name);
        const Inputs w = load_world(path, p603api::routes_tuning(*c.content));
        REQUIRE(w.stored.has_value());
        const auto want = golden().raw_of("case " + c.name + " ");
        REQUIRE_FALSE(want.empty());
        CHECK("case " + c.name + " rows " + d(static_cast<I64>(w.stored->size())) + " " + rows_hash(*w.stored) == want[0]);
        const Network net = network(w);
        const auto rl = routes_lines(w, *w.stored, net.untraced);
        for (std::size_t k = 1; k < rl.size(); ++k) CHECK("case " + c.name + " " + rl[k] == want[k]);
        std::size_t at = rl.size();
        for (const I64 y : draw_years(w.E)) {
            REQUIRE(at < want.size());
            CHECK("case " + c.name + " draw " + d(y) + " " + draw_hash(w, *w.stored, y) == want[at++]);
        }
    }
}

}  // TEST_SUITE

TEST_SUITE("routes-slow" * doctest::skip()) {

TEST_CASE("P6-03 25 (slow): the golden's 1024 world cases are the stored road tables of 0.45.0 worlds") {
    P603_REQUIRE_INTEGRATED();
    for (const std::uint64_t seed : {0U, 1U}) {
        const std::string name = "shipped-" + std::to_string(seed) + "-1024";
        CAPTURE(name);
        const std::string path = p603api::generated(seed, 1024, p603api::shipped(), name);
        const Inputs w = load_world(path, p603api::routes_tuning(p603api::shipped()));
        REQUIRE(w.stored.has_value());
        const auto want = golden().raw_of("case " + name + " ");
        REQUIRE_FALSE(want.empty());
        CHECK("case " + name + " rows " + d(static_cast<I64>(w.stored->size())) + " " + rows_hash(*w.stored) == want[0]);
    }
}

}  // TEST_SUITE
