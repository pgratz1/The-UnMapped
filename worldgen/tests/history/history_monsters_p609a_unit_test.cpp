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
        bool found = false;
        for (const std::string& h : with_tag("grid")) {   // two grids since the critic round: g16 and w16
            if (split(h, ' ').at(0) != "g16") continue;
            out.n = std::stoll(split(h, ' ').at(1));
            found = true;
        }
        REQUIRE(found);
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
// The critic round's hand grid of lake bodies (water only; the reference's water16).
const p609a_f::Grid& w16() {
    static const p609a_f::Grid g = [] {
        p609a_f::Grid out;
        bool found = false;
        for (const std::string& h : with_tag("grid")) {
            if (split(h, ' ').at(0) != "w16") continue;
            out.n = std::stoll(split(h, ' ').at(1));
            found = true;
        }
        REQUIRE(found);
        const auto rows = with_tag("w16");
        REQUIRE(rows.size() == 1U);
        REQUIRE(split(rows[0], ' ').at(0) == "water");
        out.water = ints(split(rows[0], ' ').at(1), ',');
        REQUIRE(static_cast<I64>(out.water.size()) == out.n * out.n);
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

// --- critic round (docs/reviews/p6-09a-impl-notes.md 10.2 to 10.5; lead rulings L-A53 to L-A55, L-A59, L-A62) ------------

TEST_CASE("P6-09a critic 10.3: lake bodies join through corners; a river and the ocean join nothing") {
    const p609a_f::Grid& g = w16();
    const std::vector<I64> lab = p609a_f::lake_bodies(g);
    const std::map<I64, std::string> names = p609a_f::body_names(g, lab);
    const auto bodies = with_tag("bodies");
    REQUIRE(bodies.size() == 1U);
    std::string got = std::to_string(names.size()) + " ";
    for (const auto& [label, name] : names) got += (label == names.begin()->first ? "" : ";") + name;   // labels ascend in row-major order
    CHECK(got == arrow(bodies[0]).second);
    // every lake cell has a label, no other cell has one
    for (std::size_t i = 0; i < lab.size(); ++i) CHECK((lab[i] != 0) == (g.water[i] == 2));
    const auto same = with_tag("same_body");
    REQUIRE(same.size() >= 12U);
    I64 yes = 0;
    for (const std::string& l : same) {
        CAPTURE(l);
        const auto [in, want] = arrow(l);
        const auto w = split(in, ' ');   // grid x1 y1 x2 y2
        REQUIRE(w.size() == 5U);
        const I64 a = lab[g.at(std::stoll(w[1]), std::stoll(w[2]))], b = lab[g.at(std::stoll(w[3]), std::stoll(w[4]))];
        REQUIRE(a != 0);
        REQUIRE(b != 0);
        CHECK((a == b ? "1" : "0") == want);
        yes += a == b ? 1 : 0;
    }
    CHECK(yes > 0);
    CHECK(yes < static_cast<I64>(same.size()));
    // hand-checked: A's square reaches (5,5) by two diagonal steps; B and C stay apart with a river cell between
    // them; D and E stay apart across the river cell (11,10)
    CHECK(lab[g.at(2, 2)] == lab[g.at(5, 5)]);
    CHECK(lab[g.at(5, 9)] != lab[g.at(7, 9)]);
    CHECK(lab[g.at(10, 10)] != lab[g.at(12, 10)]);
    CHECK(g.water[g.at(11, 10)] == 1);
    CHECK(g.water[g.at(0, 12)] == 3);
}

TEST_CASE("P6-09a critic 10.3: the bodies a lair cell touches (4 neighbours): none by a corner, none on the sea, two between two lakes") {
    const p609a_f::Grid& g = w16();
    const std::vector<I64> lab = p609a_f::lake_bodies(g);
    const std::map<I64, std::string> names = p609a_f::body_names(g, lab);
    const auto lines = with_tag("own");
    REQUIRE(lines.size() >= 20U);
    std::set<std::size_t> sizes;
    for (const std::string& l : lines) {
        CAPTURE(l);
        const auto [in, want] = arrow(l);
        const auto w = split(in, ' ');   // grid x y
        REQUIRE(w.size() == 3U);
        std::string got;
        const std::set<I64> own = p609a_f::own_bodies(g, lab, std::stoll(w[1]), std::stoll(w[2]));
        for (const I64 b : own) got += (got.empty() ? "" : ";") + names.at(b);
        CHECK((got.empty() ? "-" : got) == want);
        sizes.insert(own.size());
    }
    CHECK(sizes == std::set<std::size_t>{0U, 1U, 2U});
    CHECK(p609a_f::own_bodies(g, lab, 6, 6).empty());          // (5,5) is a corner neighbour only
    CHECK(p609a_f::own_bodies(g, lab, 1, 6).empty());          // the sea shore: the ocean is no body
    CHECK(p609a_f::own_bodies(g, lab, 6, 8).size() == 2U);     // between B and C
    CHECK(p609a_f::own_bodies(g, lab, 15, 14).size() == 1U);   // at the map's edge
}

TEST_CASE("P6-09a critic 10.3: a shore kind with own_water strikes only on its own water; near_lake is tested as well") {
    const p609a_f::Grid& g = w16();
    const std::vector<I64> lab = p609a_f::lake_bodies(g);
    const auto lines = with_tag("own_prey");
    REQUIRE(lines.size() >= 20U);
    I64 across_land = 0, on_water = 0;
    for (const std::string& l : lines) {
        CAPTURE(l);
        const auto [in, want] = arrow(l);
        const auto w = split(in, ' ');   // case grid lair-x lair-y settlement-x settlement-y c
        REQUIRE(w.size() == 7U);
        const I64 lx = std::stoll(w[2]), ly = std::stoll(w[3]), ux = std::stoll(w[4]), uy = std::stoll(w[5]), c = std::stoll(w[6]);
        const bool near = p609a_f::near_lake(g, ux, uy, c);
        const bool own = p609a_f::on_own_water(g, lab, ux, uy, c, p609a_f::own_bodies(g, lab, lx, ly));
        CHECK(std::string(near ? "1" : "0") + " " + (own ? "1" : "0") == want);
        if (own) CHECK(near);   // 10.3: own water implies 6.4's near_lake
        across_land += near && !own ? 1 : 0;
        on_water += own ? 1 : 0;
    }
    CHECK(across_land >= 8);   // the cases L-A54 is about: a lake is near, but it is not the lair's
    CHECK(on_water >= 8);
    // a lair that touches no lake (the fallback cell of 6.3, or a sea shore) has no candidate at any distance
    CHECK_FALSE(p609a_f::on_own_water(g, lab, 8, 8, 32, p609a_f::own_bodies(g, lab, 1, 6)));
    CHECK_FALSE(p609a_f::on_own_water(g, lab, 5, 5, 0, {}));
}

TEST_CASE("P6-09a critic 10.2: near(k, r): a peopled region within range_hops borders, the region itself at 0") {
    const auto lines = with_tag("people");
    REQUIRE(lines.size() >= 18U);
    I64 yes = 0;
    for (const std::string& l : lines) {
        CAPTURE(l);
        const auto [in, want] = arrow(l);
        const auto w = split(in, ' ');   // case range borders peopled region
        REQUIRE(w.size() == 5U);
        std::vector<std::pair<I64, I64>> borders;
        if (w[2] != "-") {
            for (const std::string& b : split(w[2], ',')) {
                const auto ab = ints(b, '-');
                borders.emplace_back(ab.at(0), ab.at(1));
            }
        }
        std::set<I64> peopled;
        for (const I64 p : ints(w[3], ',')) peopled.insert(p);
        const bool got = p609a_f::near_people(p609a_f::hops_from(borders, std::stoll(w[4])), peopled, std::stoll(w[1]));
        CHECK((got ? "1" : "0") == want);
        yes += got ? 1 : 0;
    }
    CHECK(yes > 0);
    CHECK(yes < static_cast<I64>(lines.size()));
    // no people, no hag: with no peopled region nothing is near at any range
    CHECK_FALSE(p609a_f::near_people(p609a_f::hops_from({{1, 2}}, 1), {}, 100));
}

TEST_CASE("P6-09a critic 10.4: `curse` is stored by the raid that lays a new wasting, not by a renewal") {
    const auto lines = with_tag("curse");
    REQUIRE(lines.size() >= 11U);
    I64 renewals = 0, laid = 0;
    for (const std::string& l : lines) {
        CAPTURE(l);
        const auto [in, want] = arrow(l);
        const auto w = split(in, ' ');   // case curse_permille curse_years raids
        REQUIRE(w.size() == 4U);
        const I64 cp = std::stoll(w[1]), cy = std::stoll(w[2]);
        std::vector<p609a_f::Wasting> ws;
        std::string got;
        I64 event = 900;
        for (const std::string& r : split(w[3], ';')) {
            const auto v = ints(r, ':');   // region monster year
            const I64 value = p609a_f::curse_value(ws, v.at(0), v.at(1), v.at(2), cp, cy);
            got += (got.empty() ? "" : ",") + std::to_string(value);
            CHECK((value == 0 || value == cy));
            // 6.7's state rule is unchanged: every raid of such a kind sets or replaces the entry
            if (cp > 0) p609a_f::wasting_lay(ws, {v.at(0), v.at(1), v.at(2) + cy, cp, event++});
            renewals += cp > 0 && value == 0 ? 1 : 0;
            laid += value != 0 ? 1 : 0;
        }
        CHECK(got == want);
    }
    CHECK(renewals > 0);
    CHECK(laid > 0);
    // hand-checked: a raid in the wasting's last year is a renewal, a raid in the year it ends lays a new one
    std::vector<p609a_f::Wasting> ws = {{3, 7, 1040, 60, 900}};
    CHECK(p609a_f::curse_value(ws, 3, 7, 1039, 60, 40) == 0);
    CHECK(p609a_f::curse_value(ws, 3, 7, 1040, 60, 40) == 40);
    CHECK(p609a_f::curse_value(ws, 4, 7, 1001, 60, 40) == 40);   // another region
    CHECK(p609a_f::curse_value(ws, 3, 8, 1001, 60, 40) == 40);   // another monster
}

TEST_CASE("P6-09a critic 10.5: `moved` is 1 exactly when the roaming of 6.6 has a target") {
    std::map<std::string, std::string> want;
    for (const std::string& l : with_tag("moved")) want[arrow(l).first] = arrow(l).second;
    const auto lines = with_tag("roam");
    REQUIRE(want.size() == lines.size());
    std::set<std::string> seen;
    for (const std::string& l : lines) {
        CAPTURE(l);
        const auto w = split(arrow(l).first, ' ');   // case h holds habitat_min regions
        REQUIRE(w.size() == 5U);
        std::vector<p609a_f::RoamRegion> regs;
        for (const std::string& r : split(w[4], ';')) {
            const auto v = ints(r, ':');
            regs.push_back({v.at(0), v.at(1), v.at(2) != 0, v.at(3) != 0, v.at(4)});
        }
        const bool moved = !p609a_f::roam_targets(std::stoll(w[1]), w[2] != "0", std::stoll(w[3]), regs).empty();
        REQUIRE(want.count(w[0]) == 1U);
        CHECK((moved ? "1" : "0") == want.at(w[0]));
        seen.insert(moved ? "1" : "0");
    }
    CHECK(seen == std::set<std::string>{"0", "1"});
    CHECK(want.at("holds") == "0");     // a monster that holds a settlement does not roam
    CHECK(want.at("roams-0") == "0");   // nor does a kind with roams = 0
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
