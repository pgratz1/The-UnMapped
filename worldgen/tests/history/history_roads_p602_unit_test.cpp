// Spec P6-02 (docs/specs/p6-02-roads-passes-sea.md r2) 19.1 `worldgen-tests-roads-unit`: the C++ port of the
// reference's rules (p6_02_checks.hpp) reproduces every formula vector of golden/p6-02-roads.txt (run before
// integration: two independent readings of the spec agree), and, once integrated, the engine's own functions agree
// with the port on the same inputs (6.4 search and refusals, 7.1 quay and lanes, 5.2 merge, 9.7 gate), the timeline's
// reads of 14.2, and the resume of P3-04 16.3 on a roads world.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "fa_05_checks.hpp"
#include "p6_02_checks.hpp"
#include "worldgen/core/sha256.hpp"

namespace {

using I64 = std::int64_t;
using p602_f::d;

std::map<std::string, std::string> golden_vectors() {
    std::ifstream in(history_test::source_root() / "worldgen" / "tests" / "golden" / "p6-02-roads.txt", std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "missing golden/p6-02-roads.txt");
    std::map<std::string, std::string> out;
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("vector ", 0) != 0) continue;
        const std::string rest = line.substr(7);
        const std::size_t sp = rest.find(' ');
        out[rest.substr(0, sp)] = rest.substr(sp + 1);
    }
    return out;
}
std::string lines_hash(const std::vector<std::string>& xs) {
    std::string s;
    for (const std::string& x : xs) s += x + "\n";
    return worldgen::sha256_hex(std::vector<std::uint8_t>(s.begin(), s.end()));
}
const std::map<std::string, std::vector<std::string>>& port() {
    static const auto v = p602_f::vectors();
    return v;
}

p602api::Search to_search(const p602_f::SearchCase& c) {
    p602api::Search s;
    for (const auto& [k, b] : c.borders) s.borders.push_back({k.first, k.second, b.length_m, b.low_dm, b.walk_pairs, b.river_pairs, b.pass_id});
    s.owner = c.owner;
    s.allowed.assign(c.allowed.begin(), c.allowed.end());
    s.S.assign(c.S.begin(), c.S.end());
    s.T.assign(c.T.begin(), c.T.end());
    s.built.assign(c.B.begin(), c.B.end());
    s.tuning = c.t;
    return s;
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("P6-02 20: the port reproduces every formula vector of the golden file") {
    const auto want = golden_vectors();
    REQUIRE_FALSE(want.empty());
    for (const auto& [name, lines] : port()) {
        CAPTURE(name);
        REQUIRE_MESSAGE(want.count(name) == 1U, "vector " << name << " is not in the golden");
        CHECK(want.at(name) == d(static_cast<I64>(lines.size())) + " " + lines_hash(lines));
    }
    CHECK(want.size() == port().size());
}

TEST_CASE("P6-02 6.4: hand-checked paths (ties, refusals, works)") {
    const auto& ties = port().at("ties");
    CHECK(ties.at(0) == "diamond -> ok path 1 2 4 cost 2 borders 2 bridges 0 passes 0 cuts 0 works 0");
    CHECK(ties.at(4).rfind("two-sources -> ok path 1 3 4", 0) == 0);
    CHECK(ties.at(5).rfind("two-targets -> ok path 1 2 3", 0) == 0);
    const auto t = p602_f::defaults();
    const p602_f::Bd river{1000, 0, 5, 32, 0}, pas{1000, 0, 0, 0, 9}, cut{1000, 12500, 0, 0, 0}, wall{1000, 12501, 0, 0, 0};
    CHECK(p602_f::build_arc(river, false, t, 500)->work == "bridge");
    CHECK(p602_f::build_arc(river, true, t, 500)->w == t.at("road_cost"));
    CHECK(p602_f::build_arc(pas, false, t, 500)->w == t.at("pass_build"));
    CHECK(p602_f::build_arc(cut, false, t, 500)->work == "cut");
    CHECK_FALSE(p602_f::build_arc(wall, false, t, 500).has_value());
    CHECK(p602_f::works_of(1, 1, 1) == 3);
    CHECK(p602_f::works_of(0, 0, 2) == 1);
}

TEST_CASE("P6-02 9.7: the gate's floor never lets the gate lower the attacker below min(p0, floor)") {
    for (const std::string& l : port().at("gate_grid")) {
        std::istringstream s(l.substr(l.find("-> ") + 3));
        I64 p0 = 0, pg = 0, F = 0;
        s >> p0 >> pg >> F;
        CHECK(F >= pg);
        CHECK(F <= std::max(p0, pg));
    }
}

// --- integrated: the engine's functions against the port -----------------------------------------------------------

TEST_CASE("P6-02 6.4: the engine's search equals the port on every search case (adapter guess)") {
    P602_REQUIRE_INTEGRATED();
    for (const p602_f::SearchCase& c : p602_f::search_cases()) {
        CAPTURE(c.label);
        const auto want = p602_f::search(c.borders, c.owner, c.allowed, c.S, c.T, c.B, c.t, 500);
        const p602api::Path got = p602api::engine_search(to_search(c));
        CHECK(got.refused == want.refused);
        if (want.refused == "none") continue;
        CHECK(got.regions == want.path);
        CHECK(got.cost == want.cost);
        CHECK(got.bridges == want.bridges);
        CHECK(got.passes == want.passes);
        CHECK(got.cuts == want.cuts);
        CHECK(got.works == want.works);
    }
}

TEST_CASE("P6-02 7.1: the engine's quay and lane list equal the port on the lane map (adapter guess)") {
    P602_REQUIRE_INTEGRATED();
    const auto m = p602_f::lane_map();
    std::set<I64> coastal;
    for (const auto& [r, n] : p602_f::lane_coast(m)) {
        if (n >= 8 && r != 5) coastal.insert(r);
    }
    for (I64 cell = 0; cell < p602_f::LANE_N * p602_f::LANE_N; cell += 7) {
        if (m.water[static_cast<std::size_t>(cell)] != 0) continue;
        const I64 q = p602_f::quay(p602_f::LANE_N, m.water, cell, 3);
        CHECK(p602api::engine_quay(p602_f::LANE_N, m.water, cell, 3) == q);
        if (q < 0) continue;
        for (const I64 sail : {1, 4, 12}) {
            CHECK(p602api::engine_lanes(p602_f::LANE_N, m.water, m.region, q, sail, std::vector<I64>(coastal.begin(), coastal.end())) ==
                  p602_f::lane_list(p602_f::LANE_N, m.water, m.region, q, sail, coastal));
        }
    }
}

TEST_CASE("P6-02 5.2: the engine's open-graph merge equals the port (adapter guess)") {
    P602_REQUIRE_INTEGRATED();
    for (I64 k = 0; k < 8; ++k) {
        std::vector<p602api::Edge> es;
        for (const auto& [u, v, c, kd, e] : p602_f::merge_edges(k)) es.push_back({u, v, c, kd, e});
        const auto got = p602api::engine_merge(es);
        for (const auto& [u, list] : p602_f::merge_graph(p602_f::merge_edges(k))) {
            CAPTURE(u);
            REQUIRE(got.count(u) == 1U);
            REQUIRE(got.at(u).size() == list.size());
            for (std::size_t i = 0; i < list.size(); ++i) {
                CHECK(got.at(u)[i].v == std::get<0>(list[i]));
                CHECK(got.at(u)[i].cost == std::get<1>(list[i]));
                CHECK(got.at(u)[i].kind == std::get<2>(list[i]));
                CHECK(got.at(u)[i].event == std::get<3>(list[i]));
            }
        }
    }
}

TEST_CASE("P6-02 9.7: the engine's gate functions equal the port (adapter guess)") {
    P602_REQUIRE_INTEGRATED();
    for (const I64 A : {0, 1000, 2000}) {
        for (const I64 dv : {1000, 2350}) {
            for (const I64 G : {0, 350}) {
                for (const I64 my : {1000, 2320}) CHECK(p602api::engine_gate_battle(A, 1000, dv, G, 1000, my, 200) ==
                                                        p602_f::gate_battle(A, 1000, dv, G, 1000, my, 200).F);
            }
        }
    }
    for (const I64 left : {0, 100, 2000}) {
        for (const I64 G : {0, 350}) CHECK(p602api::engine_gate_siege(left, 700, G, 200) == p602_f::gate_siege(left, 700, G, 200).second);
    }
    for (const I64 pm : {0, 199, 270, 1000}) CHECK(p602api::engine_gate_sack(pm, 350, 200) == p602_f::gate_sack(pm, 350, 200).second);
    for (const bool o : {false, true}) {
        for (const I64 G : {0, 350}) {
            for (const bool y : {false, true}) {
                CHECK(p602api::engine_gate_value(o, G, y, 4, 101) == p602_f::gate_value(o, G, y, 4, 101));
            }
        }
    }
}

TEST_CASE("P6-02 14.2: the timeline's roads at a year are the road rows open then (adapter guess)") {
    P602_REQUIRE_INTEGRATED();
    const std::string path = p602api::generated(0, 512, p602api::small_content(), "small");
    const p602_check::World W = p602_check::rows_of(path);
    for (const I64 y : {I64{0}, W.w().end_year / 2, W.w().end_year}) {
        std::vector<I64> want;
        for (const p508_check::Row* q : W.rows("road")) {
            if (p508_check::I(*q, 5) <= y && (p508_check::null_at(*q, 6) || p508_check::I(*q, 6) > y)) want.push_back(p508_check::I(*q, 7));
        }
        std::sort(want.begin(), want.end());
        auto got = p602api::timeline_roads_at(path, y);
        std::sort(got.begin(), got.end());
        CHECK(got == want);
    }
}

TEST_CASE("P6-02 19.2: resume (P3-04 16.3) equals the generated world on roads-small") {
    P602_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed <= 1; ++seed) {
        const std::string path = p602api::generated(seed, 512, p602api::small_content(), "small");
        fa05_prop::same_tables(path, p602api::resumed(seed, 512, p602api::small_content(), "small-resume", 0));
    }
}

}  // TEST_SUITE
