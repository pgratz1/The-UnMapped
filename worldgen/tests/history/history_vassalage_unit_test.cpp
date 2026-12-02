// Spec FA-01 (docs/specs/fa-01-vassalage.md r2) test 20.2 item 2 and the arithmetic of items 3 to 9 and 11 by hand
// (fa_01_checks.hpp's fa01_f, ported from the reference's check_units; these run before integration): the factor
// chain (the bound of 10^6, the cap, a factor of 0, an order that changes the result), A1 to A6 and the chance of
// 3.1, rb and the threat chance of 3.2, the budget of 3.3, the foothold choice of 3.4, tribute's k and n, the call
// factors and the refusal motive (ties to the smaller code), counted and excused, protection's sigma, the defiant
// town's candidate rules and choice, the rebellion's factors and motive priority, weakness, release and absorption,
// the bloc (an ally's vassal included; a vassal's bloc is its overlord's), the bloc test and shedding, bound pairs,
// kind 92's strength at the band edges, the rule codes, telling, and the chance edge the scene tests rely on.

#include <doctest/doctest.h>

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "fa_01_checks.hpp"

namespace {

using fa01api::Tuning;
using namespace fa01_f;

Tuning st() { return fa01api::starts(); }

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-01 1, 20.2 item 2: the factor chain") {
    CHECK(chain(1000000, {4000, 4000}, 10000000) == 1000000);                 // the intermediate bound
    CHECK(chain(800000, {4000, 250}, 10000000) == 250000);                    // bound first, then the cut
    CHECK(chain(1000, {1500}, 900) == 900);                                    // the cap
    CHECK(chain(1000, {2000, 0, 4000}, 1000) == 0);                            // a factor of 0
    CHECK(chain(3, {500, 2000}, 1000) == 2);                                   // floor after each factor:
    CHECK(chain(3, {2000, 500}, 1000) == 3);                                   // the order changes the result
    CHECK(chain(450, {}, 1000) == 450);
}

TEST_CASE("FA-01 3.1: A1 to A6 and the chance") {
    const Tuning t = st();
    CHECK(submit_conditions(t, true, true, 0, 0, 0, 699, 1000, false, true) == 0);
    CHECK(submit_conditions(t, true, true, 0, 0, 0, 700, 1000, false, true) == 3);   // A3 at the edge
    CHECK(submit_conditions(t, false, true, 0, 0, 0, 1, 10, false, true) == 1);
    CHECK(submit_conditions(t, true, true, 5, 0, 0, 1, 10, false, true) == 1);
    CHECK(submit_conditions(t, true, true, 0, 4, 0, 1, 10, false, true) == 1);
    CHECK(submit_conditions(t, true, true, 0, 0, 3, 1, 10, false, true) == 2);
    CHECK(submit_conditions(t, true, true, 0, 0, 0, 1, 10, true, true) == 4);
    CHECK(submit_conditions(t, true, true, 0, 0, 0, 1, 10, false, false) == 5);
    Tuning t6 = t;
    t6.set("submit_permille", 0);
    CHECK(submit_conditions(t6, true, true, 0, 0, 0, 1, 10, false, true) == 6);
    t6 = t;
    t6.set("vassals_max", 0);
    CHECK(submit_conditions(t6, true, true, 0, 0, 0, 1, 10, false, true) == 2);
    CHECK(disp_factor(t, 0) == 690);       // w = 700000 div 1100 = 636; 150 + 850 x 636 div 1000
    CHECK(disp_factor(t, -2000) == 150);   // below the min: the floor
    CHECK(disp_factor(t, 2000) == 1000);
    CHECK(submit_p(t, 350, 1000, 0, 0, 0) == 450 * 500 / 1000 * 690 / 1000);
    CHECK(submit_p(t, 350, 1000, 0, 3, 1) == chain(450, {500, 690, 1400, 500}, 900));
    CHECK(submit_p(t, 350, 1000, 0, -1, -1) == submit_p(t, 350, 1000, 0, 0, 0));   // no reign: steady
}

TEST_CASE("FA-01 3.2 and 3.3: rb, the threat chance and the quiet budget") {
    const Tuning t = st();
    CHECK(threat_rb(1000, 100, {50, 25}) == 175);
    CHECK(threat_rb(0, 100, {}) == 100000);   // max(1, f(a))
    CHECK(threat_p(t, 175, 0, -1, -1, 2000) == chain(30, {500, 690, 1000, 1000}, 900));
    CHECK(threat_p(t, 175, 0, -1, -1, 500) == chain(7, {500, 690, 1000, 1000}, 900));
}

TEST_CASE("FA-01 3.4: the foothold region") {
    CHECK(foothold_region({{4, 1, 900}, {9, 2, 100}}) == 9);   // more settlements
    CHECK(foothold_region({{4, 2, 900}, {9, 2, 100}}) == 4);   // then more people
    CHECK(foothold_region({{9, 2, 100}, {4, 2, 100}}) == 4);   // then the smaller id
    CHECK(foothold_region({}) == 0);
}

TEST_CASE("FA-01 4.1: tribute") {
    const Tuning t = st();
    CHECK(tribute_due(100, 1, 100, false));
    CHECK_FALSE(tribute_due(99, 1, 100, false));
    CHECK(tribute_due(60, 41, 100, true));
    CHECK_FALSE(tribute_due(60, 40, 100, true));
    CHECK(tribute_k(60, 120, 100, 50, true) == 1 + (179 - 100) / 50);
    CHECK(tribute_k(60, 120, 100, 50, false) == 1);
    CHECK(tribute_n(t, 1234, 3, 2) == 1234 * 20 / 1000 * 1500 / 1000 * 2);   // the overlord's temper
    CHECK(tribute_n(t, 1234, 2, 1) == 1234 * 20 / 1000 * 700 / 1000);
    CHECK(tribute_n(t, 49, 0, 1) == 0);
}

TEST_CASE("FA-01 4.2: the call's factors, the motive, counted and excused") {
    const Tuning t = st();
    CHECK(call_factors(t, 1000, 960, 1, 2, -800) == std::vector<std::int64_t>{600, 700, 700, 300});
    CHECK(refusal_motive({600, 700, 700, 300}) == 4);
    CHECK(refusal_motive({700, 700, 1000, 1000}) == 1);   // a tie: the smaller code
    CHECK(refusal_motive({1000, 1000, 1200, 1000}) == 0);
    CHECK(refusal_motive({1000, 1000, 700, 1000}) == 3);
    CHECK(refusal_motive({1000, 400, 700, 400}) == 2);
    CHECK(call_factors(t, 1000, 950, 0, -1, 0)[0] == 600);   // weary at the edge
    CHECK(call_factors(t, 1000, 949, 0, -1, 0)[0] == 1000);
    CHECK(call_factors(t, 1000, -1, 0, -1, 0)[0] == 1000);    // never ended a war (T-R4)
    CHECK(call_factors(t, 1000, -1, 4, -1, 0)[1] == 0);       // busy floor
    CHECK(call_factors(t, 1000, -1, 0, -1, 500)[3] == 1000);  // warm: capped at 1000
    CHECK(call_p(t, 0, 1000, 960, 1, 2, -800) == chain(850, {600, 700, 700, 300}, 1000));
    CHECK(call_p(t, 1, 1000, -1, 0, -1, 0) == 650);
    for (std::int64_t m = 0; m <= 4; ++m) CHECK(counted(m) == (m == 1 || m == 2 ? 0 : 1));
}

TEST_CASE("FA-01 4.3 and 4.4: protection and the defiant town's choice") {
    const Tuning t = st();
    CHECK(protect_p(t, 2000, 100, 1000, 0, 4) == chain(600, {1000, 1300, 1000}, 1000));
    CHECK(protect_p(t, 500, 100, 1000, 1, 3) == chain(600, {700, 600, 600}, 1000));
    CHECK(protect_p(t, 0, 0, 0, 0, -1) == 0);
    CHECK(defiant_town({{5, 300}, {3, 300}, {9, 100}}) == 3);
    CHECK(defiant_town({{5, 301}, {3, 300}}) == 5);
    CHECK(defiant_town({}) == 0);
}

TEST_CASE("FA-01 5.1: the rebellion's factors, chance and motive priority") {
    const Tuning t = st();
    const RebelF f = rebel_factors(t, 1000, 700, 2000, 1, -500, 0, 1, 3);
    CHECK(f.str == 500);
    CHECK(f.busy == 1500);
    CHECK(f.hate == 1500);
    CHECK(f.aband == 1000);
    CHECK(f.temper == 1600);
    CHECK(f.otemper == 1400);
    CHECK(rebel_p(t, 1000, f) == chain(4, {500, 1500, 1500, 1000, 1600, 1400}, 300));
    CHECK(rebel_p(t, 2000, f) == chain(8, {500, 1500, 1500, 1000, 1600, 1400}, 300));
    CHECK(rebel_motive(0, false, f) == 4);
    RebelF g = f;
    g.temper = 1500;
    CHECK(rebel_motive(0, false, g) == 1);   // tie busy 1500, temper 1500: the smaller code
    CHECK(rebel_motive(9, true, f) == 5);    // 5 before 6
    CHECK(rebel_motive(0, true, f) == 6);    // 6 before the factors
    RebelF none;
    none.busy = 1000;
    none.str = 900;
    none.hate = 1000;
    none.temper = 800;
    CHECK(rebel_motive(0, false, none) == 0);
    CHECK(rebel_factors(t, 0, 1, 1, 0, 0, 0, -1, -1).aband == 1000);    // 0 is none (T-R3)
    CHECK(rebel_factors(t, 50, 1, 1, 0, 0, 50, -1, -1).aband == 2000);  // abandoned until Y
    CHECK(rebel_factors(t, 51, 1, 1, 0, 0, 50, -1, -1).aband == 1000);
    CHECK(rebel_factors(t, 0, 5000, 1000, 0, 0, 0, -1, -1).str == 2000);  // the strength cap
    CHECK(rebel_factors(t, 0, 700, 2000, 2, 0, 0, -1, -1).str == 1000);   // F_O = f(O) div open wars
}

TEST_CASE("FA-01 6: weakness, release and absorption chances") {
    const Tuning t = st();
    CHECK(release_p(t, 0) == 0);   // steady 300 x 2 div 1000
    CHECK(release_p(t, 2) == 2);
    CHECK(release_p(t, 2, 50) == 100);   // Q4: x L
    CHECK(release_p(t, 1, 50) == 0);
    Tuning a = t;
    a.set("absorb_permille", 100);
    CHECK(absorb_p(a, 3, 50) == 1000);   // capped
    CHECK(absorb_p(t, 3) == 1);
}

TEST_CASE("FA-01 7: the bloc, its test and shedding") {
    const Allies allies = {{1, {2}}, {2, {1}}};
    const Ov ov = {{3, 1}, {4, 2}, {5, 6}};
    CHECK(bloc_members(allies, ov, 1) == std::vector<std::int64_t>{1, 2, 3, 4});   // an ally's vassal included
    CHECK(bloc_members(allies, ov, 3) == std::vector<std::int64_t>{1, 2, 3, 4});   // a vassal's bloc is its overlord's
    CHECK(bloc_members(allies, ov, 7) == std::vector<std::int64_t>{7});
    const std::map<std::int64_t, std::int64_t> share = {{1, 200}, {2, 100}, {3, 50}, {4, 40}, {6, 300}, {5, 10}};
    CHECK(bloc_share(allies, ov, share, 4) == 390);
    CHECK_FALSE(bloc_share(allies, ov, share, 1) + 300 <= 500);   // 7.2: W = 1, L = 6
    CHECK(bloc_share(allies, ov, share, 1) + 10 <= 500);
    CHECK(shed({}, {{3, 1}, {4, 1}, {5, 1}}, {{1, 600}, {3, 60}, {4, 60}, {5, 200}}, 1) == std::vector<std::int64_t>{4, 3, 5});
    CHECK(shed({}, {{3, 1}, {4, 1}}, {{1, 600}, {3, 100}, {4, 60}}, 1) == std::vector<std::int64_t>{4});   // stops at 700
    CHECK(shed({{1, {9}}}, {{3, 1}}, {{1, 900}, {3, 60}}, 1).empty());   // allies first (P5-04 6.7)
}

TEST_CASE("FA-01 8.1: bound pairs") {
    const Ov ov = {{3, 2}, {4, 2}, {5, 9}};
    const auto al = [](std::int64_t a, std::int64_t b) { return (a == 2 && b == 7) || (a == 7 && b == 2); };
    CHECK(bound(ov, al, 3, 2));
    CHECK(bound(ov, al, 2, 3));
    CHECK(bound(ov, al, 3, 4));   // two vassals of one overlord
    CHECK(bound(ov, al, 3, 7));   // a vassal and its overlord's ally
    CHECK(bound(ov, al, 7, 4));
    CHECK_FALSE(bound(ov, al, 3, 5));
    CHECK_FALSE(bound(ov, al, 2, 9));
}

TEST_CASE("FA-01 9, 14.1: strength, rule codes, telling and the chance edge") {
    CHECK(strength(0, 200, 1000) == 1);
    CHECK(strength(199, 200, 1000) == 1);
    CHECK(strength(200, 200, 1000) == 2);
    CHECK(strength(999, 200, 1000) == 2);
    CHECK(strength(1000, 200, 1000) == 3);
    CHECK(strength(0, 0, 0) == 3);   // T-R13
    CHECK(fa01api::rule_keys().size() == 8U);
    CHECK(fa01api::rule_keys()[0] == "conquest");
    CHECK(fa01api::rule_keys()[7] == "deep");
    for (std::int64_t k = 0; k < 6; ++k) CHECK(telling(k) == k % 3);
    for (const std::uint64_t u : {std::uint64_t{0}, std::uint64_t{1} << 40U, ~std::uint64_t{0}, std::uint64_t{0x8000000000000000}}) {
        const std::int64_t e = edge_permille(u);
        REQUIRE(e >= 0);
        if (e <= 1000) CHECK(chance_pm(u, e));
        if (e >= 1 && e <= 1000) CHECK_FALSE(chance_pm(u, e - 1));
    }
    CHECK_FALSE(chance_pm(0, 0));
    CHECK(chance_pm(~std::uint64_t{0}, 1000));
}

}  // TEST_SUITE
