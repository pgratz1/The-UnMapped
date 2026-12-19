// P6-08 settlement plans (docs/specs/p6-08-settlement-plans.md r3a), 27.1 `worldgen-tests-plans-unit`: the primitives of
// 2, 4, 6, 7.4, 8, 12 and 13 with small hand-checked inputs, the port (p6_08_checks.hpp) against the golden file's vector
// lines, the 26 example, and after integration the engine's plan_off, plan_bearing and blob codec on the same inputs.
// The plan grammar's steps (centre search, ray stops, wall runs, street walk, ring, grid, bridges, slots, the seat
// fallback, floor F1) are covered by the hand grids of worldgen/tests/data/plans/grids.txt, whose hand-worked expects the
// reference checks (`selfcheck`) and whose fact lines are in the golden file (the `grid` lines, compared in the golden
// test against the engine once a grid seam is bound).

#include <algorithm>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_08_api.hpp"

namespace {

using namespace p608_f;

std::string word(const std::string& l) { return l.substr(0, l.find(' ')); }

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-08 2: rnd rounds half away from minus infinity, also for negative numerators") {
    CHECK(rnd(5, 2) == 3);     // 2.5 -> 3
    CHECK(rnd(-5, 2) == -2);   // -2.5 -> -2 (floor(x + 1/2))
    CHECK(rnd(3, 2) == 2);
    CHECK(rnd(-3, 2) == -1);
    CHECK(rnd(-1, 2) == 0);
    CHECK(rnd(-7, 4) == -2);   // -1.75
    CHECK(rnd(-512, 1024) == 0);
    CHECK(rnd(-1536, 1024) == -1);
    CHECK(floordiv(-7, 2) == -4);
    CHECK(floormod(-7, 2) == 1);
}

TEST_CASE("P6-08 2: off at negative radii and the half values of D16") {
    CHECK(off(30, 1) == Pt{11, -28});    // 30*392/1024 = 11.48, -30*946/1024 = -27.7
    CHECK(off(8, 2) == Pt{6, -6});       // 5.66
    CHECK(off(-8, 2) == Pt{-6, 6});
    CHECK(off(1, 1) == Pt{0, -1});       // 0.38 -> 0, -0.92 -> -1
    CHECK(off(-1, 1) == Pt{0, 1});
    CHECK(off(46, 4) == Pt{46, 0});
    CHECK(off(46, 20) == off(46, 4));    // k mod 16
    CHECK(off(46, -12) == off(46, 4));
    for (I64 k = 0; k < 16; ++k) CHECK(off(0, k) == Pt{0, 0});
}

TEST_CASE("P6-08 2: bearing ties go to the smaller k") {
    CHECK(bearing({0, -1}) == 0);
    CHECK(bearing({1, 0}) == 4);
    CHECK(bearing({-1, 0}) == 12);
    // (1, -1) lies between k 1 and k 2 ... the largest dot is D16[2] = (724, -724); (1, 1) is k 6.
    CHECK(bearing({1, -1}) == 2);
    CHECK(bearing({1, 1}) == 6);
    for (int k = 0; k < 16; ++k) CHECK(bearing({DX[static_cast<std::size_t>(k)], DY[static_cast<std::size_t>(k)]}) == k);
    // An exact tie between k 3 and k 4: v perpendicular to D16[3] - D16[4] = (-78, -392) has equal dots; k 3 wins.
    const Pt mid = {392, -78};
    const I64 d3 = mid.first * DX[3] + mid.second * DY[3], d4 = mid.first * DX[4] + mid.second * DY[4];
    REQUIRE(d3 == d4);
    CHECK(bearing(mid) == 3);
}

TEST_CASE("P6-08 6: the river test at the segment ends, inside, L2 = 0 and hw 32 m three cells away") {
    // channel A (0,0) to B (16,0), hw 1.4 m: d2m * 1e6 <= hw^2 * L2
    CHECK(river_channel({0, 0}, {0, 0}, {16, 0}, 1400));
    CHECK(river_channel({8, 1}, {0, 0}, {16, 0}, 1400));        // 1 m off the line
    CHECK_FALSE(river_channel({8, 2}, {0, 0}, {16, 0}, 1400));  // 2 m
    CHECK_FALSE(river_channel({-1, 1}, {0, 0}, {16, 0}, 1400)); // sqrt 2 = 1.4142 m beyond A
    CHECK(river_channel({-1, 1}, {0, 0}, {16, 0}, 1415));
    CHECK_FALSE(river_channel({17, 1}, {0, 0}, {16, 0}, 1414)); // beyond B
    CHECK(river_channel({17, 1}, {0, 0}, {16, 0}, 1415));
    // L2 = 0 (a cell with no downstream cell): a disc of radius hw
    CHECK(river_channel({32, 0}, {0, 0}, {0, 0}, 32000));
    CHECK_FALSE(river_channel({33, 0}, {0, 0}, {0, 0}, 32000));
    // three cells away (48 m) is beyond the widest river; the 7 x 7 window of L-P3 therefore suffices
    CHECK_FALSE(river_channel({48, 0}, {0, 0}, {0, 0}, 32000));
    // hw 0: only points on the line
    CHECK(river_channel({8, 8}, {0, 0}, {16, 16}, 0));
    CHECK_FALSE(river_channel({9, 8}, {0, 0}, {16, 16}, 707));   // 0.7071 m off a diagonal
    CHECK(river_channel({9, 8}, {0, 0}, {16, 16}, 708));
}

TEST_CASE("P6-08 7.4: the inside test on a ring with degenerate triangles") {
    // A square ring of 16 points (4 corners, 3 points on each side): triangles C, V_k, V_k+1 with collinear sides.
    std::vector<Pt> V;
    for (I64 i = 0; i < 4; ++i) V.push_back({-8 + 4 * i, -8});
    for (I64 i = 0; i < 4; ++i) V.push_back({8, -8 + 4 * i});
    for (I64 i = 0; i < 4; ++i) V.push_back({8 - 4 * i, 8});
    for (I64 i = 0; i < 4; ++i) V.push_back({-8, 8 - 4 * i});
    REQUIRE(V.size() == 16U);
    CHECK(inside(V, {0, 0}, {0, 0}));
    CHECK(inside(V, {0, 0}, {8, 8}));     // a vertex
    CHECK(inside(V, {0, 0}, {8, 3}));     // on an edge
    CHECK_FALSE(inside(V, {0, 0}, {9, 0}));
    // A ring whose rays 4 to 12 are all zero: those triangles have area 0 and are skipped
    std::vector<Pt> W;
    for (I64 k = 0; k < 16; ++k) W.push_back(k >= 4 && k <= 12 ? Pt{0, 0} : off(20, k));
    CHECK(inside(W, {0, 0}, {0, -10}));
    CHECK_FALSE(inside(W, {0, 0}, {0, 10}));
    CHECK(on_ring(W, {0, 0}));
}

TEST_CASE("P6-08 8: samples of a polyline, with a repeated point") {
    const Sampled a = samples({{0, 0}, {3, 7}});
    CHECK(a.s.size() == 8U);
    CHECK(a.s[1] == Pt{0, 1});   // rnd(3, 7) = 0
    CHECK(a.s[2] == Pt{1, 2});   // rnd(6, 7) = 1
    CHECK(a.s.back() == Pt{3, 7});
    const Sampled b = samples({{0, 0}, {0, 0}, {2, -2}});
    CHECK(b.s == std::vector<Pt>{{0, 0}, {1, -1}, {2, -2}});
    CHECK(b.idx == std::vector<std::size_t>{0, 0, 2});
}

TEST_CASE("P6-08 4: blob round trips and the strict decoder") {
    CHECK(hex(encode_points({{-3, 5}, {4, 5}})) == "02050a0e00");
    CHECK(hex(encode_points({})) == "00");
    CHECK(hex(encode_points({{63, -64}})) == "017e7f");
    CHECK(hex(encode_points({{64, -65}})) == "0180018101");
    std::uint64_t s = 12345;
    for (int trial = 0; trial < 200; ++trial) {   // fixed sequence, no RNG of the library
        std::vector<Pt> p;
        const int n = trial % 9;
        for (int i = 0; i < n; ++i) {
            s = s * 6364136223846793005ULL + 1442695040888963407ULL;
            p.push_back({static_cast<I64>((s >> 33) % 1201) - 600, static_cast<I64>((s >> 13) % 1201) - 600});
        }
        const auto r = decode_points(encode_points(p));
        REQUIRE(r.has_value());
        CHECK(*r == p);
    }
    CHECK_FALSE(decode_points(unhex("0205")).has_value());             // short
    CHECK_FALSE(decode_points(unhex("02050a0e0000")).has_value());     // trailing byte
    CHECK_FALSE(decode_points(unhex("01800000")).has_value());         // 0x80 0x00 is not minimal
    CHECK_FALSE(decode_points(unhex("0180")).has_value());             // unterminated
    CHECK(decode_points(unhex("00")) == std::vector<Pt>{});
    CHECK(decode_points(unhex("0100")).has_value() == false);          // one point but no second coordinate
}

TEST_CASE("P6-08 12: sector races by largest remainder, ties to the earlier share") {
    CHECK(sector_races({{5, 610}, {1, 390}}, 4) == std::vector<I64>{5, 5, 1, 1});   // 2.44 and 1.56: one more to race 1
    CHECK(sector_races({{1, 500}, {2, 500}}, 4) == std::vector<I64>{1, 1, 2, 2});
    CHECK(sector_races({{3, 334}, {1, 333}, {2, 333}}, 4) == std::vector<I64>{3, 3, 1, 2});
    CHECK(sector_races({{1, 600}, {2, 200}}, 4) == std::vector<I64>{1, 1, 1, 2});   // shares summing below 1000
}

TEST_CASE("P6-08 13: decay bands at the shipped years") {
    CHECK(decay_band(100, 500, 1500, 0) == 1);
    CHECK(decay_band(100, 500, 1500, 99) == 1);
    CHECK(decay_band(100, 500, 1500, 100) == 2);
    CHECK(decay_band(100, 500, 1500, 1499) == 3);
    CHECK(decay_band(100, 500, 1500, 1500) == 4);
}

TEST_CASE("P6-08 6.2: separation at D = 16 with the shipped gap") {
    // f = |P - O_t|^2 - |P - O_s|^2 >= gap * D: the strip around the bisector of two anchors 16 m apart is 2 m wide.
    const Pt Os = {0, 0}, Ot = {16, 0};
    const I64 D = 16, gap = 4;
    const auto ok = [&](Pt P) { return norm2(sub(P, Ot)) - norm2(sub(P, Os)) >= gap * D; };
    CHECK(ok({6, 0}));        // 100 - 36 = 64 = 4 * 16
    CHECK_FALSE(ok({7, 0}));  // 81 - 49 = 32
    CHECK(ok({6, 40}));       // the strip is a straight band
}

TEST_CASE("P6-08 26: the worked example with injected draws") {
    const std::vector<std::string> L = example_lines();
    REQUIRE(L.size() == 10U);
    CHECK(L[0] == "example26 R0 46 isqrt 47 R 46 Rcap 49");   // isqrt(2291) = 47, clamped to r_max_village 46
    CHECK(L[2] == "example26 spike r1 30 r9 28");
    CHECK(L[3] == "example26 fieldgate 13");
    CHECK(L[5] == "example26 street keys 400 235 235 P1 33,3");   // spec 26's text has turn_mm 300 (450, P1 32,0); calibrated turn_mm 85 gives 150 + 85
    CHECK(L[6] == "example26 straight 576 576");
    CHECK(L[7] == "example26 lane r0 36 ring 22");
    CHECK(L[9] == "example26 blob 02050a0e00");
    CHECK(L == golden_with("example26 "));
}

TEST_CASE("P6-08 27.3: for every vector kind the port writes, the golden file's lines are the port's, in order") {
    std::map<std::string, std::vector<std::string>> pk, gk;
    for (const std::string& l : vector_lines()) pk[word(l)].push_back(l);
    for (const std::string& l : golden_lines()) gk[word(l)].push_back(l);
    REQUIRE(pk.size() == 15U);
    for (const auto& [k, lines] : pk) {
        CAPTURE(k);
        const std::vector<std::string>& g = gk[k];
        CHECK(lines.size() == g.size());
        std::size_t bad = 0;
        for (std::size_t i = 0; i < std::min(lines.size(), g.size()) && bad < 10; ++i) {
            if (lines[i] != g[i]) {
                ++bad;
                FAIL_CHECK("line " << i << "\n  port:   " << lines[i] << "\n  golden: " << g[i]);
            }
        }
    }
}

TEST_CASE("P6-08 27.3: the golden's constant, stream, d16, kit_field, kit, field and meta_key lines") {
    CHECK(golden_with("constant ") == std::vector<std::string>{"constant version " + std::string(VERSION), "constant schema " + d(SCHEMA),
                                                               "constant report_header " + std::string(REPORT_HEADER),
                                                               "constant streams " + d(STREAM_COUNT)});
    std::vector<std::string> s, d16, kf, kl, f, mk;
    for (const auto& [n, id] : streams()) s.push_back("stream " + n + " " + d(id));
    for (std::size_t k = 0; k < 16; ++k) d16.push_back("d16 " + d(static_cast<I64>(k)) + " " + d(DX[k]) + " " + d(DY[k]));
    for (const Field& x : kit_fields()) kf.push_back("kit_field " + x.name + " " + d(x.lo) + " " + d(x.hi));
    const auto kits = shipped_kits();
    for (const std::string& key : race_keys()) {
        std::string l = "kit " + key;
        for (const Field& x : kit_fields()) l += " " + d(kits.at(key).at(x.name));
        kl.push_back(l);
    }
    for (const Field& x : tuning_fields()) f.push_back("field " + x.name + " " + d(x.lo) + " " + d(x.hi) + " " + d(x.value));
    for (const std::string& k : meta_keys()) mk.push_back("meta_key " + k);
    CHECK(golden_with("stream ") == s);
    CHECK(golden_with("d16 ") == d16);
    CHECK(golden_with("kit_field ") == kf);
    CHECK(golden_with("kit ") == kl);
    CHECK(golden_with("field ") == f);
    CHECK(golden_with("meta_key ") == mk);
    CHECK(tuning_fields().size() == 74U);   // 15 (r3): 63 and 11 new
    CHECK(kit_fields().size() == 33U);      // 14 (r3): 32 and `lanes`
    CHECK(meta_keys().size() == 78U);       // 16 (r3): 74 fields and four counters
    CHECK(plans_order(shipped_tuning()).empty());
}

TEST_CASE("P6-08 27.4: the fixture files differ from the shipped values exactly by the golden's fixture edits") {
    std::vector<std::string> want;
    const Tuning ship = shipped_tuning();
    const auto ship_kits = shipped_kits();
    for (const std::string fx : {"crowd", "nowall", "r2"}) {
        const auto t = read_ints(fixture_dir(fx) + "/derive/plans.toml");
        CHECK(t.size() == tuning_fields().size());
        for (const auto& [k, v] : t) {
            if (ship.at(k) != v) want.push_back("fixture " + fx + " " + k + " " + d(v));
        }
        for (const std::string& key : race_keys()) {
            const auto k2 = read_ints(fixture_dir(fx) + "/plan_kits/" + key + ".toml");
            CHECK(k2.size() == kit_fields().size());
            for (const auto& [k, v] : k2) {
                if (ship_kits.at(key).at(k) != v) want.push_back("fixture " + fx + " kit " + key + " " + k + " " + d(v));
            }
        }
    }
    // every difference from the shipped values is a golden edit, and every golden edit holds in the files (an edit may
    // equal the shipped value: nowall sets every kit's walled to 0, the faerie's already is)
    const std::vector<std::string> g = golden_with("fixture ");
    for (const std::string& l : want) CHECK_MESSAGE(std::find(g.begin(), g.end(), l) != g.end(), l);
    for (const std::string& l : g) {
        std::istringstream in(l);
        std::string w0, fx, a, b, c;
        in >> w0 >> fx >> a >> b;
        if (a == "kit") {
            in >> c;
            CHECK_MESSAGE(read_ints(fixture_dir(fx) + "/plan_kits/" + b + ".toml").at(c) == std::stoll(l.substr(l.rfind(' ') + 1)), l);
        } else {
            CHECK_MESSAGE(read_ints(fixture_dir(fx) + "/derive/plans.toml").at(a) == std::stoll(b), l);
        }
    }
    // crowd: neighbours bind (r_min raised to r_max), gap 2; nowall: every kit unwalled, so floor F1 has work
    const auto t = p608api::fixture_tuning("crowd");
    for (const std::string& k : kinds()) CHECK(t.at("r_min_" + k) == t.at("r_max_" + k));
    CHECK(t.at("gap_m") == 2);
    for (const auto& [key, kit] : p608api::fixture_kits("nowall")) CHECK(kit.at("walled") == 0);
    // r2: every field new in r3 at 0, every kit's lanes 0 and the human ring 0 (27.4)
    const auto t2 = p608api::fixture_tuning("r2");
    for (std::size_t i = 63; i < tuning_fields().size(); ++i) CHECK(t2.at(tuning_fields()[i].name) == 0);
    for (const auto& [key, kit] : p608api::fixture_kits("r2")) CHECK(kit.at("lanes") == 0);
    CHECK(p608api::fixture_kits("r2").at("human").at("ring") == 0);
}

TEST_CASE("P6-08 17: the engine's plan_off, plan_bearing and blob codec on the port's inputs") {
    P608A_REQUIRE_INTEGRATED();
    for (const I64 r : {0, 1, 2, 3, 8, 30, -8, -30, 46, 151, -151}) {
        for (I64 k = 0; k < 16; ++k) CHECK(p608api::engine_off(r, k) == off(r, k));
    }
    for (I64 u = -12; u <= 12; ++u) {
        for (I64 v = -12; v <= 12; ++v) {
            if (u != 0 || v != 0) CHECK(p608api::engine_bearing(u, v) == bearing({u, v}));
        }
    }
    for (const std::vector<Pt>& p : std::vector<std::vector<Pt>>{{}, {{0, 0}}, {{-3, 5}, {4, 5}}, {{64, -65}}, {{0, 0}, {8, 0}, {8, 8}, {-120, 300}}}) {
        CHECK(p608api::engine_encode(p) == encode_points(p));
        CHECK(p608api::engine_decode(encode_points(p)) == decode_points(encode_points(p)));
    }
    for (const std::string b : {"0205", "02050a0e0000", "01800000", "0100", "0180"}) CHECK_FALSE(p608api::engine_decode(unhex(b)).has_value());
}

}  // TEST_SUITE
