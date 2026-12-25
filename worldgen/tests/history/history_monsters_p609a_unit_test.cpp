// Spec P6-09a (docs/specs/p6-09a-named-monsters.md r1) 20.3 `worldgen-tests-named-monsters-unit`: the unit vectors and
// the hand grid of the golden file (worldgen/tests/golden/p6-09a-history.txt, from the Python reference) against the
// C++ port of the rules (p6_09a_checks.hpp's p609a_f): kind ids (6.1), habitat (6.2), lair ground (6.3), near_lake
// (6.4), hunt outcomes (6.5), roaming (6.6), the wasting (6.7), the floor (6.8) and CP11 (14). These cases need no
// engine: they prove the port that the property tests use as their independent scan. The engine's own rules are
// tested on worlds (the golden, property and control files).

#include <doctest/doctest.h>

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "p6_09a_checks.hpp"

namespace {

using I64 = std::int64_t;
using p609aapi::arrow;
using p609aapi::ints;
using p609aapi::split;
using p609aapi::with_tag;

std::string join(const std::vector<I64>& v, char sep) {
    std::string s;
    for (std::size_t i = 0; i < v.size(); ++i) s += (i == 0 ? "" : std::string(1, sep)) + std::to_string(v[i]);
    return s;
}

const p609a_f::Grid& g16() {
    static const p609a_f::Grid g = [] {
        p609a_f::Grid out;
        const auto head = with_tag("grid");
        REQUIRE(head.size() == 1U);
        REQUIRE(split(head[0], ' ').at(0) == "g16");
        out.n = std::stoll(split(head[0], ' ').at(1));
        for (const std::string& l : with_tag("g16")) {
            const auto w = split(l, ' ');
            REQUIRE(w.size() == 2U);
            std::vector<I64>& dst = w[0] == "region" ? out.region : w[0] == "water" ? out.water : w[0] == "hab" ? out.hab
                                  : w[0] == "elev" ? out.elev : out.biome;
            dst = ints(w[1], ',');
            REQUIRE(static_cast<I64>(dst.size()) == out.n * out.n);
        }
        REQUIRE_FALSE(out.biome.empty());
        return out;
    }();
    return g;
}
const std::map<I64, std::pair<I64, I64>>& seeds() {   // the grid's seed cells (the reference's SEEDS)
    static const std::map<I64, std::pair<I64, I64>> s = {{1, {4, 4}}, {2, {15, 0}}, {3, {2, 15}}};
    return s;
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("P6-09a 6.1: kind ids are the canonical order sorted by id_rank, stably") {
    const auto lines = with_tag("ids");
    REQUIRE(lines.size() >= 8U);
    for (const std::string& l : lines) {
        CAPTURE(l);
        const auto [in, want] = arrow(l);
        CHECK(join(p609a_f::kind_order(ints(in, ',')), ',') == want);
    }
    // 4.2 with the shipped data: the nine old kinds keep ids 1 to 9, the four new ones follow in canonical order
    std::vector<I64> ranks(9, 0);
    ranks.insert(ranks.end(), 4, 1);
    CHECK(p609a_f::kind_order(ranks) == std::vector<I64>{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12});
}

TEST_CASE("P6-09a 6.2: H = (cells x weight + shore x shore_weight) div 1000, and the habitat_min edge") {
    const auto lines = with_tag("habitat");
    REQUIRE(lines.size() >= 15U);
    for (const std::string& l : lines) {
        CAPTURE(l);
        const auto [in, want] = arrow(l);
        const auto w = split(in, ' ');
        REQUIRE(w.size() == 4U);
        std::vector<std::pair<I64, I64>> rows;
        if (w[0] != "-") {
            for (const std::string& r : split(w[0], ';')) {
                const auto cw = ints(r, ':');
                rows.emplace_back(cw.at(0), cw.at(1));
            }
        }
        const I64 h = p609a_f::habitat(rows, std::stoll(w[1]), std::stoll(w[2]));
        CHECK(std::to_string(h) + " " + (p609a_f::habitat_ok(h, std::stoll(w[3])) ? "1" : "0") == want);
    }
}

TEST_CASE("P6-09a 0, 6.2: shore cells of the hand grid") {
    const auto lines = with_tag("shore");
    REQUIRE(lines.size() == 3U);
    for (const std::string& l : lines) {
        CAPTURE(l);
        const auto [in, want] = arrow(l);
        CHECK(std::to_string(p609a_f::shore_count(g16(), std::stoll(split(in, ' ').at(1)))) == want);
    }
    // a diagonal neighbour of the lake is not a shore cell; a river or ocean neighbour makes none
    CHECK_FALSE(p609a_f::is_shore(g16(), 5, 5));
    CHECK(p609a_f::is_shore(g16(), 5, 6));
    CHECK_FALSE(p609a_f::is_shore(g16(), 4, 11));
    CHECK_FALSE(p609a_f::is_shore(g16(), 2, 3));
}

TEST_CASE("P6-09a 6.3: the lair cell of each lair ground, its ties, and the fall back to the wild and the seed cell") {
    const auto lines = with_tag("lair");
    REQUIRE(lines.size() >= 17U);
    std::set<std::string> grounds;
    std::set<I64> hows;
    for (const std::string& l : lines) {
        CAPTURE(l);
        const auto [in, want] = arrow(l);
        const auto w = split(in, ' ');   // case grid region ground biomes taken
        REQUIRE(w.size() == 6U);
        REQUIRE(w[1] == "g16");
        const I64 rid = std::stoll(w[2]);
        std::set<I64> biomes;
        for (const I64 b : ints(w[4], ',')) biomes.insert(b);
        std::set<std::pair<I64, I64>> taken;
        if (w[5] != "-") {
            for (const std::string& t : split(w[5], ';')) {
                const auto xy = ints(t, ':');
                taken.insert({xy.at(0), xy.at(1)});
            }
        }
        const p609a_f::LairCell c = p609a_f::lair_cell(g16(), rid, w[3], biomes, taken, seeds().at(rid));
        CHECK(std::to_string(c.x) + " " + std::to_string(c.y) + " " + std::to_string(c.how) == want);
        grounds.insert(w[3]);
        hows.insert(c.how);
    }
    CHECK(grounds == std::set<std::string>{"any", "biome", "high", "lake_shore"});
    CHECK(hows == std::set<I64>{0, 1, 2});
}

TEST_CASE("P6-09a 6.4: near_lake at distance c and c + 1, at the map edge, by a river and by the ocean") {
    const auto lines = with_tag("near");
    REQUIRE(lines.size() >= 16U);
    I64 yes = 0;
    for (const std::string& l : lines) {
        CAPTURE(l);
        const auto [in, want] = arrow(l);
        const auto w = split(in, ' ');
        REQUIRE(w.size() == 4U);
        const bool got = p609a_f::near_lake(g16(), std::stoll(w[1]), std::stoll(w[2]), std::stoll(w[3]));
        CHECK((got ? "1" : "0") == want);
        yes += got ? 1 : 0;
    }
    CHECK(yes > 0);
    CHECK(yes < static_cast<I64>(lines.size()));
}

TEST_CASE("P6-09a 6.5: a hero_only monster slain by an unled hunt is driven off maimed; nothing else changes") {
    const auto lines = with_tag("hunt");
    REQUIRE(lines.size() >= 40U);
    std::set<std::string> seen;
    for (const std::string& l : lines) {
        CAPTURE(l);
        const auto [in, want] = arrow(l);
        const auto w = ints(in, ' ');
        REQUIRE(w.size() == 5U);
        const std::string got = p609a_f::hunt_outcome(w[0], w[1], w[2], w[3] != 0, w[4] != 0);
        CHECK(got == want);
        seen.insert(got);
        // the same draw without hero_only: only an unled slaying differs
        const std::string plain = p609a_f::hunt_outcome(w[0], w[1], w[2], w[3] != 0, false);
        if (got != plain) {
            CHECK(got == "maimed");
            CHECK(plain == "slain");
        }
    }
    CHECK(seen == std::set<std::string>{"driven", "failed", "maimed", "slain", "slain_by_hero"});
}

TEST_CASE("P6-09a 6.6: roam targets (hops 1 to h, no islet, no open lair, habitat), capped weights, the keyed pick") {
    const auto lines = with_tag("roam");
    REQUIRE(lines.size() >= 12U);
    for (const std::string& l : lines) {
        CAPTURE(l);
        const auto [in, want] = arrow(l);
        const auto w = split(in, ' ');   // case h holds habitat_min regions
        REQUIRE(w.size() == 5U);
        std::vector<p609a_f::RoamRegion> regs;
        for (const std::string& r : split(w[4], ';')) {
            const auto v = ints(r, ':');
            regs.push_back({v.at(0), v.at(1), v.at(2) != 0, v.at(3) != 0, v.at(4)});
        }
        std::string got;
        for (const auto& [r, wt] : p609a_f::roam_targets(std::stoll(w[1]), w[2] != "0", std::stoll(w[3]), regs)) {
            got += (got.empty() ? "" : ";") + std::to_string(r) + ":" + std::to_string(wt);
        }
        CHECK((got.empty() ? "-" : got) == want);
    }
    const auto picks = with_tag("roam_pick");
    REQUIRE(picks.size() >= 7U);
    for (const std::string& l : picks) {
        CAPTURE(l);
        const auto [in, want] = arrow(l);
        const auto w = split(in, ' ');   // seed year monster weights
        REQUIRE(w.size() == 4U);
        CHECK(std::to_string(p609a_f::roam_pick(std::stoull(w[0]), std::stoll(w[1]), std::stoll(w[2]), ints(w[3], ','))) == want);
    }
}

TEST_CASE("P6-09a 6.7: a wasting is laid, replaced, dropped at its year, capped, and never takes growth below 500") {
    const auto lines = with_tag("wasting");
    REQUIRE(lines.size() >= 8U);
    for (const std::string& l : lines) {
        CAPTURE(l);
        const auto [in, want] = arrow(l);
        const auto w = split(in, ' ');   // case curse_max g1,g2 ops...
        REQUIRE(w.size() >= 4U);
        const I64 cmax = std::stoll(w[1]);
        const auto g0 = ints(w[2], ',');
        std::vector<p609a_f::Wasting> ws;
        std::string outs;
        for (std::size_t i = 3; i < w.size(); ++i) {
            const auto p = split(w[i], ':');
            if (p[0] == "L") {
                p609a_f::wasting_lay(ws, {std::stoll(p.at(1)), std::stoll(p.at(2)), std::stoll(p.at(3)), std::stoll(p.at(4)),
                                          std::stoll(p.at(5))});
            } else {
                const auto g = p609a_f::wasting_growth(ws, std::stoll(p.at(1)), {{1, g0.at(0)}, {2, g0.at(1)}}, cmax);
                outs += (outs.empty() ? "" : ";") + std::to_string(g.at(1)) + "," + std::to_string(g.at(2));
                CHECK(g.at(1) >= 500);
                CHECK(g.at(2) >= 500);
            }
        }
        CHECK(outs + " " + std::to_string(ws.size()) == want);
    }
}

TEST_CASE("P6-09a 6.8: the floor acts once, from its year, with the first floor kind that has a region") {
    for (const std::string& l : with_tag("floor_year")) {
        CAPTURE(l);
        const auto [in, want] = arrow(l);
        const auto w = ints(in, ' ');
        CHECK(std::to_string(p609a_f::floor_year(w.at(0), w.at(1))) == want);
    }
    const auto lines = with_tag("floor");
    REQUIRE(lines.size() >= 13U);
    std::set<std::string> outcomes;
    for (const std::string& l : lines) {
        CAPTURE(l);
        const auto [in, want] = arrow(l);
        const auto w = split(in, ' ');   // case Y E f created quiet quiet_left order cands
        REQUIRE(w.size() == 9U);
        std::vector<p609a_f::FloorKind> order;
        for (const std::string& o : split(w[7], ';')) {
            const auto v = ints(o, ':');
            order.push_back({v.at(0), v.at(1), v.at(2) != 0});
        }
        std::map<I64, std::vector<std::pair<I64, I64>>> cands;
        if (w[8] != "-") {
            for (const std::string& c : split(w[8], ';')) {
                const auto kv = split(c, '=');
                for (const std::string& rh : split(kv.at(1), ',')) {
                    const auto v = ints(rh, ':');
                    cands[std::stoll(kv.at(0))].emplace_back(v.at(0), v.at(1));
                }
            }
        }
        const std::string got = p609a_f::floor_decision(std::stoll(w[1]), std::stoll(w[2]), std::stoll(w[3]), w[4] != "0",
                                                        w[5] != "0", std::stoll(w[6]), order, cands);
        CHECK(got == want);
        outcomes.insert(split(got, ' ').at(0));
    }
    CHECK(outcomes == std::set<std::string>{"floor", "nothing", "waits"});
}

TEST_CASE("P6-09a 14: CP0 and CP11 on stored places") {
    const auto lines = with_tag("cp11");
    REQUIRE(lines.size() >= 9U);
    const std::set<std::string> creatures = {"fen_hag", "griffin", "hydra", "lake_serpent", "great_bat"};
    const std::set<std::string> monsters = {"griffin", "hag", "hydra", "lake_serpent", "troll"};
    const std::vector<std::string> kind_of = {"", "fen_hag", "griffin", "hydra", "lake_serpent", "great_bat"};
    for (const std::string& l : lines) {
        if (l.rfind("kin-text ", 0) == 0) {
            std::string text;
            for (const auto& [c, m] : p609aapi::shipped_kin()) text += (text.empty() ? "" : ",") + c + ":" + m;
            CHECK(l.substr(9) == text);   // 10: meta creatures.kin
            continue;
        }
        CAPTURE(l);
        const auto [in, want] = arrow(l);
        const auto w = split(in, ' ');   // case kin living places
        REQUIRE(w.size() == 4U);
        std::vector<std::pair<std::string, std::string>> kin;
        if (w[1] != "-") {
            for (const std::string& k : split(w[1], ',')) kin.emplace_back(split(k, ':').at(0), split(k, ':').at(1));
        }
        std::vector<std::pair<std::string, I64>> living;
        if (w[2] != "-") {
            for (const std::string& k : split(w[2], ';')) living.emplace_back(split(k, ':').at(0), std::stoll(split(k, ':').at(1)));
        }
        std::vector<std::tuple<I64, std::string, I64>> places;
        for (const std::string& p : split(w[3], ';')) {
            const auto v = ints(p, ':');
            places.emplace_back(v.at(0), kind_of.at(static_cast<std::size_t>(v.at(1))), v.at(2));
        }
        const std::string got = p609a_f::cp11(kin, creatures, monsters, living, places);
        CHECK((got.empty() ? "-" : got) == want);
    }
}

}  // TEST_SUITE
