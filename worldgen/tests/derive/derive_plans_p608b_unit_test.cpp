// P6-08b richer race kits [B] (docs/specs/p6-08b-richer-race-kits.md r1), 25.1 `worldgen-tests-plans-p608b-unit`: the
// within test at each of its three cases (2), fronting on a line and on the square at the bound and one past it (3), fill
// of a full 16-gon and of a half disc (2), edge midpoints and strictly inside (2), chords merged by bearing, lot geometry
// on both sides and `lot_quads` (7), `split_runs` on a closed line with one sample (9 A2), the worked example of 24, and
// the shipped kits' civic blobs (15.1).
//
// Two layers. (1) The port (p6_08b_checks.hpp) against the golden file's `within`, `fronts_*`, `fill`, `midpoints`,
// `strictly_inside`, `chords`, `lots`, `lot_quads` and `example24` lines, and against the numbers 24 states: these run
// now and pin the port to the reference. (2) The engine's plan_fill, plan_within, plan_fronts_line, plan_fronts_square,
// lot_quads and split_runs against the same vectors: these need UNMAPPED_P608B_API.
//
// What the rest of the unit list of 25.1 asks (recentring, gate_shore at 16 and 32, frontage slots, access lanes,
// tunnels, the 5.5 cut, floor steps, civic order, lot runs) lives in the hand grids of data/plans/grids-p608b.txt, whose
// fact lines are in the golden file and are compared by the golden test when the grid seam is bound, and in the
// reference's selfcheck (notes, "What the C++ side checks").

#include <algorithm>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_08b_api.hpp"

namespace {

using namespace p608b_f;

std::vector<std::string> golden_vectors() {
    std::vector<std::string> out;
    for (const char* p : {"within ", "fronts_line ", "fronts_square ", "fill ", "midpoints ", "strictly_inside ", "chords ", "lots ", "lot_quads "}) {
        for (const std::string& l : golden_b(p)) out.push_back(l);
    }
    return out;
}
std::vector<std::string> port_vectors() {
    std::vector<std::string> out;
    for (const std::string& l : vector_lines_b()) out.push_back(l);
    return out;
}
std::vector<Pt> parse_pts(const std::string& s) {
    std::vector<Pt> out;
    std::istringstream in(s);
    std::string t;
    while (std::getline(in, t, ';')) {
        const std::size_t c = t.find(',');
        out.push_back({std::stoll(t.substr(0, c)), std::stoll(t.substr(c + 1))});
    }
    return out;
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-08b 2, 3, 7 (port): the port's vector lines are the golden's") {
    const auto want = golden_vectors();
    const auto got = port_vectors();
    REQUIRE(want.size() == 45U);
    // the golden file groups lines by kind; the port's order is the reference's
    std::multiset<std::string> a(want.begin(), want.end()), b(got.begin(), got.end());
    CHECK(a == b);
    for (const std::string& l : got) {
        if (a.count(l) == 0U) FAIL_CHECK("port line not in the golden: " << l);
    }
}

TEST_CASE("P6-08b 2: within at each of its three cases; fill of a full 16-gon near 974 and of a half disc near half") {
    CHECK(within({-3, 4}, {0, 0}, {10, 0}, 10));   // t <= 0: |P - A| = 5, D = 5
    CHECK_FALSE(within({-3, 4}, {0, 0}, {10, 0}, 9));
    CHECK(within({13, 4}, {0, 0}, {10, 0}, 10));   // t >= L2: |P - B| = 5
    CHECK_FALSE(within({13, 4}, {0, 0}, {10, 0}, 9));
    CHECK(within({5, 3}, {0, 0}, {10, 0}, 6));     // between: distance 3
    CHECK_FALSE(within({5, 3}, {0, 0}, {10, 0}, 5));
    CHECK(within({7, 7}, {0, 0}, {0, 0}, 20));     // a zero segment: the point case
    for (const I64 R : {16, 46, 80, 140}) {
        std::vector<Pt> full, half;
        for (I64 k = 0; k < 16; ++k) {
            full.push_back(off(R, k));
            half.push_back(off(k <= 8 ? R : 0, k));
        }
        const I64 f = plan_fill({0, 0}, full, R), h = plan_fill({0, 0}, half, R);
        CHECK(f >= 960);
        CHECK(f <= 985);   // about 974 for a full 16-gon (2)
        CHECK(h * 2 >= f - 2);
        CHECK(h * 2 <= f + 2);
        CHECK(plan_fill({0, 0}, full, 0) == 1000);
    }
}

TEST_CASE("P6-08b 24: the worked example's stated numbers") {
    const auto ex = example24_lines();
    for (const char* want : {"example24 samples n 40 q0 60,0 q20 40,0 q39 21,0 last 20,0",
                             "example24 slot d 12 e 12 off 0,-12 S 40,-12 corners 32,-20;32,-4;48,-4;48,-20",
                             "example24 offs -8,0 8,0 0,-8 0,8",
                             "example24 fronting L2 256 t 128 cross 64 lhs 16384 rhs 36864 fronts 1 clear 1",
                             "example24 lots L 40 ns 5 e 4 o1 0,4 o2 0,18 lot0 60,4;52,4;52,18;60,18",
                             "example24 row1 60,4;44,4;44,18;60,18 row2 36,4;20,4;20,18;36,18 fronts 1 within 1",
                             "example24 blob 04 78 08 1F 00 00 1C 20 00 bytes 9",
                             "example24 lot_quads 60,4;52,4;52,18;60,18 52,4;44,4;44,18;52,18"}) {
        CAPTURE(want);
        CHECK(std::find(ex.begin(), ex.end(), std::string(want)) != ex.end());
    }
    CHECK(ex == golden_b("example24 "));
}

TEST_CASE("P6-08b 7: chords merge equal bearings; lots on both sides; a short street has none; lot_quads split front and back") {
    const auto c = chords({{0, 0}, {8, 0}, {16, 0}, {16, 8}});
    REQUIRE(c.size() == 2U);
    CHECK(c[0] == std::pair<Pt, Pt>{{0, 0}, {16, 0}});
    CHECK(chords({{4, 4}}).empty());
    const LotGeometry l = lot_geometry({60, 0}, {20, 0}, 8, 14, 6, -4), r = lot_geometry({60, 0}, {20, 0}, 8, 14, 6, 4);
    CHECK(l.lots.size() == 5U);
    CHECK(r.lots.size() == 5U);
    CHECK(l.o1 == Pt{0, 4});
    CHECK(r.o1 == Pt{0, -4});
    CHECK(lot_geometry({0, 0}, {7, 0}, 8, 10, 4, 4).lots.empty());
    // shared edges: consecutive lots share an edge
    const auto q = lot_quads({{0, 0}, {-25, 0}, {-25, 12}, {0, 12}}, 3);
    REQUIRE(q.size() == 3U);
    for (std::size_t i = 0; i + 1 < q.size(); ++i) {
        CHECK(q[i][1] == q[i + 1][0]);
        CHECK(q[i][2] == q[i + 1][3]);
    }
    CHECK(q.front()[0] == Pt{0, 0});
    CHECK(q.back()[1] == Pt{-25, 0});
}

TEST_CASE("P6-08b 15.1: the shipped kits' civic blobs are the six civic_i as u16 little-endian") {
    const std::map<std::string, std::vector<I64>> civic = {{"dwarf", {18, 21, 17, 22, 20, 19}}, {"elf", {18, 20, 17, 23, 19, 0}},
                                                           {"faerie", {20, 18, 23, 17, 0, 0}},  {"goblin", {17, 21, 22, 20, 18, 0}},
                                                           {"human", {17, 18, 19, 21, 20, 22}}, {"orc", {18, 21, 17, 20, 22, 19}}};
    for (const std::string& l : golden_b("kit_civic ")) {
        std::istringstream in(l.substr(10));
        std::string key, hx;
        in >> key >> hx;
        CAPTURE(key);
        CHECK(civic_of_blob(unhex(hx)) == civic.at(key));
    }
}

TEST_CASE("P6-08b 2, 3, 7, 9 A2 (engine): plan_fill, plan_within, plan_fronts_line, plan_fronts_square, lot_quads, split_runs") {
    P608B_REQUIRE_INTEGRATED();
    for (const std::string& l : golden_b("within ")) {
        std::istringstream in(l.substr(7));
        std::string P, A, B;
        I64 n = 0, want = 0;
        in >> P >> A >> B >> n >> want;
        CAPTURE(l);
        CHECK(p608bapi::engine_within(parse_pts(P)[0], parse_pts(A)[0], parse_pts(B)[0], n) == (want == 1));
    }
    const std::vector<Pt> st = samples({{60, 0}, {20, 0}}).s;
    for (const I64 y : {4, 6, 7}) {
        const auto cs = plot_corners({40, -(y + 8)}, 8, 12);
        CHECK(p608bapi::engine_fronts_line(cs, st, 6, 3) == fronts_line(cs, st, 6, 3));
    }
    const auto sq = plot_corners({0, 0}, 4, 0);
    for (const I64 gap : {2, 3, 4}) {
        const auto cs = plot_corners({4 + gap + 4, 0}, 4, 0);
        CHECK(p608bapi::engine_fronts_square(cs, sq, 3) == fronts_square(cs, sq, 3));
    }
    for (const I64 R : {0, 16, 46, 80, 140}) {
        std::vector<Pt> full, half;
        for (I64 k = 0; k < 16; ++k) {
            full.push_back(off(R, k));
            half.push_back(off(k <= 8 ? R : 0, k));
        }
        CHECK(p608bapi::engine_fill({0, 0}, full, R) == plan_fill({0, 0}, full, R));
        CHECK(p608bapi::engine_fill({0, 0}, half, R) == plan_fill({0, 0}, half, R));
    }
    for (const auto& [pts, n] : std::vector<std::pair<std::vector<Pt>, I64>>{{{{60, 4}, {44, 4}, {44, 18}, {60, 18}}, 2},
                                                                             {{{0, 0}, {-25, 0}, {-25, 12}, {0, 12}}, 3},
                                                                             {{{0, 0}, {17, 7}, {13, 17}, {-4, 10}}, 4}})
        CHECK(p608bapi::engine_lot_quads(pts, n) == lot_quads(pts, n));
    CHECK(p608bapi::engine_split_closed_one_sample());
}

}  // TEST_SUITE
