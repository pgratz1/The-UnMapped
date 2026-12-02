// Spec FA-01 (docs/specs/fa-01-vassalage.md r2) tests 20.2 items 3 to 10 on hand-made scenes (fa_01_api.hpp's Scene
// and its runners, the seams of 2.3 on a small state): submission after a war (A1 to A6, the chance's edge, the cost
// replaced, the vassal's own vassals freed, the foothold region, a capital excluded, a quiet-step ending that waits
// and later decides the same), under threat (B1 to B5, rb's allies and vassals, one per b per step, the claim
// dropped), tribute, the calls (each silent condition, the motive, excused and counted refusals, the forfeit, the
// grudge, the defiant town with and without a candidate, protection joined and not), rebellion (R1 to R4, motive
// priority, the claim, war and answer in one step, the independence war's ends), the other endings, blocs and bound
// pairs. Every case starts with FA01_REQUIRE_INTEGRATED().
//
// A chance "at its edge": u is the keyed draw of 13.1 at the stated year and key, e = fa01_f::edge_permille(u), and
// the scene's tuning makes p = e (the draw passes) or e - 1 (it fails), every other factor 1000.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "fa_01_checks.hpp"

namespace {

using fa01api::Bond;
using fa01api::Civ;
using fa01api::Claim;
using fa01api::Ev;
using fa01api::Out;
using fa01api::Rule;
using fa01api::Scene;
using fa01api::Step;
using fa01api::Stl;
using fa01api::Tuning;
using fa01api::War;

constexpr std::int64_t O = 1, V = 2, E3 = 3, Z4 = 4, W = 500;

// Every factor 1000: floors 1000, records all 1000, no weakness term (f(L) = 0 gives f_weak 1000).
Tuning flat() {
    Tuning t = fa01api::starts();
    for (auto& [k, r] : t.r) {
        (void)k;
        for (std::int64_t& x : r.v) x = 1000;
    }
    t.set("submit_disposition_floor", 1000).set("submit_max_permille", 1000).set("rebel_max_permille", 1000);
    t.set("call_weary_permille", 1000).set("call_busy_permille", 0).set("call_cold_floor", 1000);
    t.set("rebel_busy_permille", 1000).set("rebel_hate_permille", 0).set("rebel_abandoned_permille", 1000);
    return t;
}
Civ civ(std::int64_t id, std::int64_t force, std::int64_t share, std::int64_t capital, std::int64_t region) {
    Civ c;
    c.id = id;
    c.force = force;
    c.share = share;
    c.capital = capital;
    c.home_region = region;
    c.race = id;   // every realm its own race unless a case says otherwise
    return c;
}
Stl stl(std::int64_t id, std::int64_t owner, std::int64_t region, std::int64_t pop) {
    Stl s;
    s.id = id;
    s.owner = owner;
    s.region = region;
    s.population = pop;
    return s;
}
// O (1, strong) and V (2, weak), E3 and Z4 free; each holds its region with its capital; war W of O on V, open.
Scene base() {
    Scene s;
    s.t = flat();
    s.civs = {civ(O, 1000, 100, 11, 1), civ(V, 0, 50, 21, 2), civ(E3, 1000, 100, 31, 3), civ(Z4, 500, 50, 41, 4)};
    s.stls = {stl(11, O, 1, 1000), stl(21, V, 2, 500), stl(31, E3, 3, 800), stl(41, Z4, 4, 600)};
    s.region_owner = {{1, O}, {2, V}, {3, E3}, {4, Z4}};
    War w;
    w.id = W;
    w.attacker = O;
    w.defender = V;
    w.declared = 950;
    w.goal = 2;
    s.wars = {w};
    return s;
}
Bond bond(std::int64_t v, std::int64_t o, std::int64_t since, std::int64_t ev) {
    Bond b;
    b.vassal = v;
    b.overlord = o;
    b.since = since;
    b.bond_event = ev;
    b.next_tribute = since + 50;
    return b;
}
// A scene with V a vassal of O since 900 (bond event 90) and no war.
Scene bonded() {
    Scene s = base();
    s.wars.clear();
    s.bonds = {bond(V, O, 900, 90)};
    return s;
}
bool has_key(const Out& o, const std::string& key) { return !o.of(key).empty(); }
bool cites(const Ev& e, std::int64_t c) { return std::find(e.causes.begin(), e.causes.end(), c) != e.causes.end(); }
std::int64_t edge(const Scene& s, const std::string& stream, std::int64_t year, std::int64_t a, std::int64_t b) {
    return fa01_f::edge_permille(fa01api::draw(s.seed, stream, year, a, b, 0));
}
// The scene's seed moved until the edge is in [2, 999] (so that e - 1 and e are both chances).
Scene with_usable_edge(Scene s, const std::string& stream, std::int64_t year, std::int64_t a, std::int64_t b) {
    for (std::uint64_t k = 1; k < 200; ++k) {
        s.seed = k;
        const std::int64_t e = edge(s, stream, year, a, b);
        if (e >= 2 && e <= 999) return s;
    }
    FAIL("no seed with a usable edge");
    return s;
}

}  // namespace

TEST_SUITE("history") {

// --- 20.2 item 3: path A -----------------------------------------------------------------------------------------

TEST_CASE("FA-01 3.1 A1 to A6: each false in turn, no submission and no draw") {
    FA01_REQUIRE_INTEGRATED();
    Scene ok = base();
    ok.t.set("submit_permille", 1000);
    CHECK(fa01api::submits(ok, W, O, V));
    {
        Scene s = ok;   // A1: L lying low
        s.civ(V).lying_low = true;
        CHECK_FALSE(fa01api::submits(s, W, O, V));
        s = ok;   // A1: W a vassal of Z4
        s.bonds = {bond(O, Z4, 900, 90)};
        CHECK_FALSE(fa01api::submits(s, W, O, V));
    }
    {
        Scene s = ok;   // A2: |Vas(W)| = vassals_max
        s.t.set("vassals_max", 1);
        s.bonds = {bond(E3, O, 900, 90)};
        CHECK_FALSE(fa01api::submits(s, W, O, V));
    }
    {
        Scene s = ok;   // A3: f(L) x 1000 = submit_force_permille x f(W)
        s.t.set("submit_force_permille", 700);
        s.civ(V).force = 700;
        CHECK_FALSE(fa01api::submits(s, W, O, V));
        s.civ(V).force = 699;
        s.t.set("submit_permille", 1000).set("submit_max_permille", 1000);
        CHECK(fa01api::submits(s, W, O, V) == fa01_f::chance_pm(fa01api::draw(s.seed, "hist.vassalage.submit", 950, W, V, 0),
                                                                 fa01_f::submit_p(s.t, 699, 1000, 0, -1, -1)));
    }
    {
        Scene s = ok;   // A4: L at war with an ally of W outside w
        s.ally(O, Z4);
        War w2;
        w2.id = 600;
        w2.attacker = Z4;
        w2.defender = V;
        w2.declared = 960;
        s.wars.push_back(w2);
        CHECK_FALSE(fa01api::submits(s, W, O, V));
    }
    {
        Scene s = ok;   // A5: the bloc test: bs(W) + s(L) above 500
        s.civ(O).share = 460;
        CHECK_FALSE(fa01api::submits(s, W, O, V));
        s.civ(O).share = 450;
        CHECK(fa01api::submits(s, W, O, V));
    }
    {
        Scene s = ok;   // A6
        s.t.set("submit_permille", 0);
        CHECK_FALSE(fa01api::submits(s, W, O, V));
        s = ok;
        s.t.set("vassals_max", 0);
        CHECK_FALSE(fa01api::submits(s, W, O, V));
    }
}

TEST_CASE("FA-01 3.1: the chance at its edge, keyed at the war's declaration year") {
    FA01_REQUIRE_INTEGRATED();
    const Scene s0 = with_usable_edge(base(), "hist.vassalage.submit", 950, W, V);
    const std::int64_t e = edge(s0, "hist.vassalage.submit", 950, W, V);
    Scene s = s0;
    s.t.set("submit_permille", e);
    CHECK(fa01api::submits(s, W, O, V));
    s.t.set("submit_permille", e - 1);
    CHECK_FALSE(fa01api::submits(s, W, O, V));
    s.year = 1300;   // a later ending of the same war draws the same value
    s.t.set("submit_permille", e);
    CHECK(fa01api::submits(s, W, O, V));
}

TEST_CASE("FA-01 3.1, 3.3: the submission replaces the cost and writes in 3.3's order") {
    FA01_REQUIRE_INTEGRATED();
    Scene s = base();
    s.t.set("submit_permille", 1000).set("submit_memory", 30);
    s.bonds = {bond(E3, V, 900, 90)};   // V's own vassal
    const Out o = fa01api::end_war(s, W, O, "peace");
    REQUIRE(o.fatal.empty());
    const auto sub = o.of("vassal_submitted");
    REQUIRE(sub.size() == 1U);
    CHECK(sub[0].one("vassal") == V);
    CHECK(sub[0].one("overlord") == O);
    CHECK(sub[0].v("how") == 0);
    CHECK(sub[0].region == 2);   // R*(V): its capital's region
    const auto peace = o.of("peace");
    REQUIRE(peace.size() == 1U);
    CHECK(sub[0].causes == std::vector<std::int64_t>{peace[0].id});
    CHECK(sub[0].id > peace[0].id);
    CHECK_FALSE(has_key(o, "region_ceded"));
    CHECK_FALSE(has_key(o, "tribute"));
    CHECK_FALSE(has_key(o, "settlements_ceded"));   // no foothold of V in O's land here
    // step 4: V's own vassal goes free (how 3), citing the submission, after it
    const auto fr = o.of("vassal_freed");
    REQUIRE(fr.size() == 1U);
    CHECK(fr[0].one("vassal") == E3);
    CHECK(fr[0].one("overlord") == V);
    CHECK(fr[0].v("how") == fa01api::HOW_BOWED);
    CHECK(fr[0].causes == std::vector<std::int64_t>{sub[0].id});
    REQUIRE(o.bond(V) != nullptr);
    CHECK(o.bond(V)->overlord == O);
    CHECK(o.bond(V)->since == s.year);
    CHECK(o.bond(V)->bond_event == sub[0].id);
    CHECK(o.bond(V)->next_tribute == s.year + s.t["tribute_years"]);
    CHECK(o.bond(E3) == nullptr);
    CHECK(o.draws.at("hist.vassalage.submit") == 1);
    // step 3: the claims of V and O dropped both ways
    for (const auto& [a, b] : o.claims) CHECK_FALSE(((a == V && b == O) || (a == O && b == V)));
    // step 6: disposition memory -submit_memory
    bool credited = false;
    for (const auto& [ra, rb, amount] : o.credits) credited = credited || (amount == -30 && ((ra == V && rb == O) || (ra == O && rb == V)));
    CHECK(credited);
}

TEST_CASE("FA-01 3.4: the foothold surrendered: more settlements, then more people, then the smaller id; no capital") {
    FA01_REQUIRE_INTEGRATED();
    Scene s = base();
    s.t.set("submit_permille", 1000);
    s.region_owner[5] = O;
    s.region_owner[6] = O;
    s.stls.push_back(stl(51, V, 5, 100));
    s.stls.push_back(stl(52, V, 5, 100));
    s.stls.push_back(stl(61, V, 6, 900));
    Out o = fa01api::end_war(s, W, O, "peace");
    auto c40 = o.of("settlements_ceded");
    REQUIRE(c40.size() == 1U);
    CHECK(c40[0].region == 5);
    CHECK(c40[0].one("from") == V);
    CHECK(c40[0].one("to") == O);
    CHECK(c40[0].causes == std::vector<std::int64_t>{o.of("vassal_submitted").at(0).id});
    CHECK(o.settlement_owner.at(51) == O);
    CHECK(o.settlement_owner.at(52) == O);
    CHECK(o.settlement_owner.at(61) == V);   // one event per submission
    CHECK(o.region_owner.at(5) == O);
    CHECK(o.region_owner.at(2) == V);        // V keeps its land
    // then more people
    s.stls.push_back(stl(62, V, 6, 50));
    o = fa01api::end_war(s, W, O, "peace");
    c40 = o.of("settlements_ceded");
    REQUIRE(c40.size() == 1U);
    CHECK(c40[0].region == 6);
    // then the smaller id
    Scene t = base();
    t.t.set("submit_permille", 1000);
    t.region_owner[7] = O;
    t.region_owner[6] = O;
    t.stls.push_back(stl(71, V, 7, 100));
    t.stls.push_back(stl(61, V, 6, 100));
    o = fa01api::end_war(t, W, O, "peace");
    REQUIRE(o.of("settlements_ceded").size() == 1U);
    CHECK(o.of("settlements_ceded")[0].region == 6);
    // V's capital in a region O holds: that region is no candidate
    Scene u = base();
    u.t.set("submit_permille", 1000);
    u.region_owner[2] = O;
    o = fa01api::end_war(u, W, O, "peace");
    CHECK(o.of("settlements_ceded").empty());
}

TEST_CASE("FA-01 3.3: a quiet-step ending waits for the vassal's budget and later decides the same") {
    FA01_REQUIRE_INTEGRATED();
    const Scene s0 = with_usable_edge(base(), "hist.vassalage.submit", 950, W, V);
    const std::int64_t e = edge(s0, "hist.vassalage.submit", 950, W, V);
    for (const std::int64_t p : {e, e - 1}) {
        CAPTURE(p);
        Scene s = s0;
        s.t.set("submit_permille", p);
        s.step = Step::Q4;
        s.length = 25;
        s.civ(V).quiet_left = 0;
        const Out waited = fa01api::end_war(s, W, O, "peace");
        if (p == e) {
            CHECK(waited.waited);
            CHECK(waited.events.empty());
        }
        s.year += 25;
        s.civ(V).quiet_left = 5;
        const Out later = fa01api::end_war(s, W, O, "peace");
        CHECK_FALSE(later.waited);
        CHECK(has_key(later, "vassal_submitted") == (p == e));
    }
}

// --- 20.2 item 4: path B -----------------------------------------------------------------------------------------

namespace {
Scene threat_scene() {
    Scene s = base();
    s.wars.clear();
    s.t.set("threat_permille", 1000).set("threat_force_permille", 350).set("submit_force_permille", 700);
    s.civ(V).force = 100;   // rb = 100
    s.civ(V).founded = 0;
    Claim c;
    c.a = O;
    c.b = V;
    c.event = 80;
    c.region = 2;
    s.claims = {c};
    return s;
}
std::int64_t submitted_to(const Out& o, std::int64_t b) {
    for (const Ev& e : o.of("vassal_submitted")) {
        if (e.one("vassal") == b) return e.one("overlord");
    }
    return 0;
}
}  // namespace

TEST_CASE("FA-01 3.2: B1 to B5 each false; a certain threat submits with how 1 citing the claim") {
    FA01_REQUIRE_INTEGRATED();
    Scene ok = threat_scene();
    ok.t.set("threat_permille", 1000);
    Out o = fa01api::run(ok, Rule::threat);
    // rb = 100 x 1000 div 1000 = 100; f_weak = 250 x 1000 div 350 = 714: p = 714, not certain; take the edge instead
    Scene s = with_usable_edge(ok, "hist.vassalage.threat", ok.year, O, V);
    const std::int64_t e = edge(s, "hist.vassalage.threat", s.year, O, V);
    s.civ(V).force = 0;   // f_weak 1000: p = threat_permille
    s.t.set("threat_permille", e);
    o = fa01api::run(s, Rule::threat);
    REQUIRE(o.of("vassal_submitted").size() == 1U);
    const Ev sub = o.of("vassal_submitted")[0];
    CHECK(sub.v("how") == 1);
    CHECK(sub.causes == std::vector<std::int64_t>{80});
    for (const auto& [a, b] : o.claims) CHECK_FALSE((a == O && b == V));   // the claim dropped with the forgiveness
    s.t.set("threat_permille", e - 1);
    CHECK(fa01api::run(s, Rule::threat).of("vassal_submitted").empty());
    s.t.set("threat_permille", 1000);
    {
        Scene x = s;   // B1: allied
        x.ally(O, V);
        CHECK(fa01api::run(x, Rule::threat).of("vassal_submitted").empty());
        x = s;   // B1: b at war with an ally of a
        x.ally(O, Z4);
        War w;
        w.id = 600;
        w.attacker = Z4;
        w.defender = V;
        x.wars = {w};
        CHECK(fa01api::run(x, Rule::threat).of("vassal_submitted").empty());
        x = s;   // B1: b a vassal already
        x.bonds = {bond(V, E3, 900, 90)};
        CHECK(fa01api::run(x, Rule::threat).of("vassal_submitted").empty());
    }
    {
        Scene x = s;   // B2: Y < founded(b) + shelter_years
        x.civ(V).founded = x.year;
        CHECK(fa01api::run(x, Rule::threat).of("vassal_submitted").empty());
    }
    {
        Scene x = s;   // B3: vassals_max reached; the bloc test
        x.t.set("vassals_max", 1);
        x.bonds = {bond(E3, O, 900, 90)};
        CHECK(fa01api::run(x, Rule::threat).of("vassal_submitted").empty());
        x = s;
        x.civ(O).share = 460;
        CHECK(fa01api::run(x, Rule::threat).of("vassal_submitted").empty());
    }
    {
        Scene x = s;   // B4: rb = threat_force_permille
        x.civ(V).force = 350;
        CHECK(fa01api::run(x, Rule::threat).of("vassal_submitted").empty());
    }
    {
        Scene x = s;   // B5
        x.t.set("threat_permille", 0);
        const Out z = fa01api::run(x, Rule::threat);
        CHECK(z.of("vassal_submitted").empty());
        CHECK(z.draws.count("hist.vassalage.threat") == 0U);
    }
}

TEST_CASE("FA-01 3.2: rb counts b's allies and vassals in reach and not allied with a") {
    FA01_REQUIRE_INTEGRATED();
    Scene s = threat_scene();
    s.t.set("threat_permille", 1000);
    s.civ(V).force = 0;
    s.civs.push_back(civ(6, 1000, 10, 61, 6));
    s.civs.push_back(civ(7, 1000, 10, 71, 7));
    s.ally(V, 6);                  // out of reach of a: not counted
    s.unreachable.insert({6, O});
    s.ally(V, 7);                  // allied with a: not counted
    s.ally(7, O);
    CHECK(fa01api::run(s, Rule::threat).of("vassal_submitted").size() == 1U);
    s.ally(V, Z4);                 // in reach: rb = 500 >= 350, no submission
    CHECK(fa01api::run(s, Rule::threat).of("vassal_submitted").empty());
    Scene t = threat_scene();      // a vassal of b counts too
    t.t.set("threat_permille", 1000);
    t.civ(V).force = 0;
    t.bonds = {bond(Z4, V, 900, 90)};
    CHECK(fa01api::run(t, Rule::threat).of("vassal_submitted").empty());
}

TEST_CASE("FA-01 3.2: each b submits at most once per step (the first claim in (a, b) order)") {
    FA01_REQUIRE_INTEGRATED();
    Scene s = threat_scene();
    s.t.set("threat_permille", 1000);
    s.civ(V).force = 0;
    Claim c;
    c.a = E3;
    c.b = V;
    c.event = 81;
    c.region = 2;
    s.claims.push_back(c);
    const Out o = fa01api::run(s, Rule::threat);
    REQUIRE(o.of("vassal_submitted").size() == 1U);
    CHECK(submitted_to(o, V) == O);
}

// --- 20.2 item 5: tribute ----------------------------------------------------------------------------------------

TEST_CASE("FA-01 4.1: tribute in T2 and Q4, the last refuge, n = 0, the overlord's temper, a waiting due") {
    FA01_REQUIRE_INTEGRATED();
    Scene s = bonded();
    s.t.set("tribute_permille", 20).set("tribute_years", 50);
    s.bonds[0].next_tribute = 1000;
    s.stls.push_back(stl(22, V, 2, 1500));   // V: 500 + 1500 people
    Out o = fa01api::run(s, Rule::tribute);
    REQUIRE(o.of("vassal_tribute").size() == 1U);
    Ev t = o.of("vassal_tribute")[0];
    CHECK(t.one("payer") == V);
    CHECK(t.one("payee") == O);
    CHECK(t.v("people") == 2000 * 20 / 1000);
    CHECK(t.v("periods") == 1);
    CHECK(t.v("forfeit") == 0);
    CHECK(t.causes == std::vector<std::int64_t>{90});
    CHECK(o.bond(V)->next_tribute == 1050);
    CHECK(o.people_lost.at(V) == 40);
    // Q4: k periods
    Scene q = s;
    q.step = Step::Q4;
    q.year = 900;
    q.length = 250;
    o = fa01api::run(q, Rule::tribute);
    REQUIRE(o.of("vassal_tribute").size() == 1U);
    CHECK(o.of("vassal_tribute")[0].v("periods") == 1 + (1149 - 1000) / 50);
    CHECK(o.of("vassal_tribute")[0].v("people") == 2000 * 20 / 1000 * 3);
    CHECK(o.bond(V)->next_tribute == 1000 + 3 * 50);
    // the overlord's temper
    Scene g = s;
    g.civ(O).temper = 3;
    g.t.set_rec("tribute_temper", 1000, 1000, 700, 1500, 1000);
    o = fa01api::run(g, Rule::tribute);
    CHECK(o.of("vassal_tribute").at(0).v("people") == 2000 * 20 / 1000 * 1500 / 1000);
    // n = 0: no event, next advances
    Scene z = s;
    z.t.set("tribute_permille", 0);
    o = fa01api::run(z, Rule::tribute);
    CHECK(o.of("vassal_tribute").empty());
    CHECK(o.bond(V)->next_tribute == 1050);
    // the last refuge of its race: no tribute, next advances
    Scene r = bonded();
    r.bonds[0].next_tribute = 1000;
    o = fa01api::run(r, Rule::tribute);
    CHECK(o.of("vassal_tribute").empty());
    CHECK(o.bond(V)->next_tribute == 1050);
    // a waiting due (Q4 without budget): next unchanged
    Scene w = q;
    w.civ(V).quiet_left = 0;
    o = fa01api::run(w, Rule::tribute);
    CHECK(o.of("vassal_tribute").empty());
    CHECK(o.bond(V)->next_tribute == 1000);
    // not yet due
    Scene n = s;
    n.year = 999;
    CHECK(fa01api::run(n, Rule::tribute).of("vassal_tribute").empty());
}

// --- 20.2 item 6: calls and protection ---------------------------------------------------------------------------

namespace {
// O attacks E3 (war W, declared this year); V is O's vassal: an attack call.
Scene call_scene() {
    Scene s = bonded();
    War w;
    w.id = W;
    w.attacker = O;
    w.defender = E3;
    w.declared = s.year;
    s.wars = {w};
    s.civ(V).force = 300;
    s.t.set("call_attack_permille", 1000).set("call_defend_permille", 1000);
    return s;
}
}  // namespace

TEST_CASE("FA-01 4.2: a call made and joined; each silent condition writes nothing") {
    FA01_REQUIRE_INTEGRATED();
    Scene s = call_scene();
    Out o = fa01api::run(s, Rule::calls, W);
    REQUIRE(o.of("vassal_joined_war").size() == 1U);
    const Ev j = o.of("vassal_joined_war")[0];
    CHECK(j.one("vassal") == V);
    CHECK(j.one("overlord") == O);
    CHECK(j.one("enemy") == E3);
    CHECK(j.v("side") == 1);
    CHECK(j.causes == std::vector<std::int64_t>{90, W});
    CHECK(std::find(o.joined.begin(), o.joined.end(), std::make_tuple(W, V, std::int64_t{1})) != o.joined.end());
    const auto silent = [](Scene x, const char* what) {
        CAPTURE(what);
        const Out z = fa01api::run(x, Rule::calls, W);
        CHECK(z.of("vassal_joined_war").empty());
        CHECK(z.of("vassal_refused").empty());
        CHECK(z.draws.count("hist.vassalage.call") == 0U);
    };
    Scene x = call_scene();
    x.civ(V).lying_low = true;
    silent(x, "V not free");
    x = call_scene();
    War own;
    own.id = 600;
    own.attacker = V;
    own.defender = E3;
    x.wars.push_back(own);
    silent(x, "V at war with the enemy already");
    x = call_scene();
    x.ally(V, E3);
    silent(x, "V allied with the enemy");
    x = call_scene();
    x.wars[0].open = false;
    silent(x, "the war is not open");
    x = call_scene();
    x.unreachable.insert({V, E3});
    silent(x, "V does not reach the enemy");
    x = call_scene();
    x.civ(E3).founded = x.year;
    silent(x, "the enemy within its shelter years");
}

TEST_CASE("FA-01 4.2: refusals: the motive, excused and counted, the forfeit, the grudge, defiance") {
    FA01_REQUIRE_INTEGRATED();
    // weary (f1 600) and its own war (f2 700): motive 1, excused
    Scene s = call_scene();
    s.t.set("call_attack_permille", 0).set("call_weary_permille", 600).set("call_weary_years", 50).set("call_busy_permille", 300);
    s.civ(V).last_war_end_year = s.year - 10;
    s.civ(V).last_war_end_event = 70;
    War own;
    own.id = 600;
    own.attacker = V;
    own.defender = Z4;
    s.wars.push_back(own);
    s.t.set("forfeit_permille", 100).set("refuse_grudge", 100).set("defiance_max", 2);
    Out o = fa01api::run(s, Rule::calls, W);
    REQUIRE(o.of("vassal_refused").size() == 1U);
    Ev r = o.of("vassal_refused")[0];
    CHECK(r.v("motive") == 1);
    CHECK(r.v("counted") == 0);
    CHECK(r.causes == std::vector<std::int64_t>{70, 90, W});   // motive 1 cites last_war_end(V)
    CHECK(o.of("vassal_tribute").empty());
    CHECK(o.grudges.empty());
    CHECK(o.bond(V)->defiance == 0);
    // a tie f1 = f2: the smaller code
    s.t.set("call_weary_permille", 700);
    o = fa01api::run(s, Rule::calls, W);
    CHECK(o.of("vassal_refused").at(0).v("motive") == 1);
    // reluctance (no factor below 1000): motive 0, counted: the forfeit, the grudge, defiance 1
    Scene c = call_scene();
    c.t.set("call_attack_permille", 0).set("forfeit_permille", 100).set("refuse_grudge", 100).set("defiance_max", 2);
    o = fa01api::run(c, Rule::calls, W);
    r = o.of("vassal_refused").at(0);
    CHECK(r.v("motive") == 0);
    CHECK(r.v("counted") == 1);
    REQUIRE(o.of("vassal_tribute").size() == 1U);
    const Ev f = o.of("vassal_tribute")[0];
    CHECK(f.v("forfeit") == 1);
    CHECK(f.v("periods") == 0);
    CHECK(f.v("telling") == 0);
    CHECK(f.v("people") == 500 * 100 / 1000);
    CHECK(f.causes == std::vector<std::int64_t>{r.id});
    CHECK(std::find(o.grudges.begin(), o.grudges.end(), std::make_tuple(O, V, std::int64_t{100})) != o.grudges.end());
    CHECK(o.bond(V)->defiance == 1);
    CHECK(o.of("settlements_ceded").empty());
    // cold toward its overlord: motive 4
    c.disp(V, O, -800);
    c.t.set("call_cold_floor", 300);
    CHECK(fa01api::run(c, Rule::calls, W).of("vassal_refused").at(0).v("motive") == 4);
    // its ruler: motive 3
    Scene t = call_scene();
    t.t.set("call_attack_permille", 0).set_rec("call_temper", 1000, 1200, 700, 700, 1100);
    t.civ(V).temper = 2;
    CHECK(fa01api::run(t, Rule::calls, W).of("vassal_refused").at(0).v("motive") == 3);
}

TEST_CASE("FA-01 4.4: the defiant town at defiance_max, each candidate rule, and none") {
    FA01_REQUIRE_INTEGRATED();
    const auto refuse = [](Scene s) {
        s.t.set("call_attack_permille", 0).set("forfeit_permille", 0).set("defiance_max", 2);
        s.bonds[0].defiance = 1;
        s.fronts[{O, V}] = {2, 5};
        return fa01api::run(s, Rule::calls, W);
    };
    // only the capital in V's held region: no candidate; defiance resets
    Out o = refuse(call_scene());
    CHECK(o.of("settlements_ceded").empty());
    CHECK(o.bond(V)->defiance == 0);
    // a single settlement in a held region: no candidate
    Scene s = call_scene();
    s.region_owner[5] = V;
    s.stls.push_back(stl(51, V, 5, 400));
    CHECK(refuse(s).of("settlements_ceded").empty());
    // two in a held region: the most populous goes
    s.stls.push_back(stl(52, V, 5, 450));
    o = refuse(s);
    REQUIRE(o.of("settlements_ceded").size() == 1U);
    Ev c = o.of("settlements_ceded")[0];
    CHECK(c.one("settlement") == 52);
    CHECK(c.one("from") == V);
    CHECK(c.one("to") == O);
    CHECK(c.region == 5);
    CHECK(c.causes == std::vector<std::int64_t>{o.of("vassal_refused").at(0).id});
    CHECK(o.settlement_owner.at(52) == O);
    CHECK(o.region_owner.at(5) == V);   // no region changes owner
    // a foothold region (not held by V): a single settlement is a candidate
    Scene f = call_scene();
    f.region_owner[5] = O;
    f.stls.push_back(stl(51, V, 5, 100));
    o = refuse(f);
    REQUIRE(o.of("settlements_ceded").size() == 1U);
    CHECK(o.of("settlements_ceded")[0].one("settlement") == 51);
    // a hidden settlement is no candidate
    f.stls.back().hidden = true;
    CHECK(refuse(f).of("settlements_ceded").empty());
}

TEST_CASE("FA-01 4.3: the overlord's protection joined, and not joined (abandoned_until)") {
    FA01_REQUIRE_INTEGRATED();
    Scene s = bonded();
    War w;
    w.id = W;
    w.attacker = E3;
    w.defender = V;
    w.declared = s.year;
    s.wars = {w};
    s.t.set("protect_permille", 1000).set("abandoned_years", 100).set("vassal_wars_max", 2);
    s.civ(V).force = 500;   // sigma = (1000 + 500) x 1000 div 1000, capped 1000
    Out o = fa01api::run(s, Rule::calls, W);
    REQUIRE(o.of("overlord_defended").size() == 1U);
    const Ev d = o.of("overlord_defended")[0];
    CHECK(d.one("overlord") == O);
    CHECK(d.one("vassal") == V);
    CHECK(d.one("enemy") == E3);
    CHECK(d.causes == std::vector<std::int64_t>{90, W});
    CHECK(std::find(o.joined.begin(), o.joined.end(), std::make_tuple(W, O, std::int64_t{0})) != o.joined.end());
    s.t.set("protect_permille", 0);
    o = fa01api::run(s, Rule::calls, W);
    CHECK(o.of("overlord_defended").empty());
    CHECK(o.bond(V)->abandoned_until == s.year + 100);
    CHECK(o.bond(V)->abandoned_war == W);
    // open_wars_of(O) at vassal_wars_max: no call, no draw, not abandoned
    Scene b = s;
    b.t.set("protect_permille", 1000);
    War x1, x2;
    x1.id = 601;
    x1.attacker = O;
    x1.defender = Z4;
    x2.id = 602;
    x2.attacker = O;
    x2.defender = 8;
    b.wars.push_back(x1);
    b.wars.push_back(x2);
    o = fa01api::run(b, Rule::calls, W);
    CHECK(o.of("overlord_defended").empty());
    CHECK(o.draws.count("hist.vassalage.protect") == 0U);
}

TEST_CASE("FA-01 8.1: no ally call against a bound enemy") {
    FA01_REQUIRE_INTEGRATED();
    Scene s = bonded();
    s.ally(V, E3);   // V keeps an alliance with E3 from before its bond (8.2)
    War w;
    w.id = W;
    w.attacker = E3;
    w.defender = O;
    w.declared = s.year;
    s.wars = {w};
    CHECK_FALSE(fa01api::ally_call_made(s, W, V));   // V is never called against its overlord
}

// --- 20.2 item 7: rebellion --------------------------------------------------------------------------------------

namespace {
Scene rebel_scene() {
    Scene s = bonded();
    s.t.set("rebel_permille", 1000).set("rebel_max_permille", 1000).set("rebel_force_permille", 1).set("rebel_strength_cap", 4000);
    s.t.set("rebel_min_years", 50).set("rebel_bar_years", 150);
    s.civ(V).force = 400;
    return s;
}
}  // namespace

TEST_CASE("FA-01 5.1: R1 to R4 each false") {
    FA01_REQUIRE_INTEGRATED();
    CHECK(fa01api::run(rebel_scene(), Rule::rebellions).of("vassal_rebelled").size() == 1U);
    const auto none = [](Scene s, const char* what) {
        CAPTURE(what);
        CHECK(fa01api::run(s, Rule::rebellions).of("vassal_rebelled").empty());
    };
    Scene s = rebel_scene();
    s.bonds[0].since = 951;
    none(s, "R1 too soon");
    s = rebel_scene();
    s.bonds[0].barred_until = 1001;
    none(s, "R1 barred");
    s = rebel_scene();
    s.civ(O).lying_low = true;
    none(s, "R2 O not free");
    s = rebel_scene();
    War own;
    own.id = 600;
    own.attacker = V;
    own.defender = Z4;
    s.wars = {own};
    none(s, "R2 attacking now");
    s = rebel_scene();
    War served;
    served.id = 601;
    served.attacker = O;
    served.defender = E3;
    served.joined = {{V, 1}};
    s.wars = {served};
    none(s, "R2 serving its overlord");
    s = rebel_scene();
    s.unreachable.insert({V, O});
    none(s, "R3 out of reach");
    s = rebel_scene();
    s.region_owner[1] = 0;   // O holds no region: no goal
    none(s, "R3 no goal");
    s = rebel_scene();
    s.t.set("rebel_permille", 0);
    none(s, "R4");
}

TEST_CASE("FA-01 5.1, 5.2: the claim, the war and its answer in the same step; motive priority") {
    FA01_REQUIRE_INTEGRATED();
    Scene s = rebel_scene();
    s.bonds.push_back(bond(E3, O, 900, 91));   // O's other vassal: called to defend O
    s.ally(O, Z4);                             // O's ally: P5-04's call
    s.t.set("call_defend_permille", 1000);
    Out o = fa01api::run(s, Rule::rebellions);
    REQUIRE(o.of("vassal_rebelled").size() == 1U);
    const Ev r = o.of("vassal_rebelled")[0];
    CHECK(r.one("rebel") == V);
    CHECK(r.one("overlord") == O);
    CHECK(r.region == 2);
    CHECK(cites(r, 90));
    std::int64_t claim = 0;
    for (const Ev& e : o.events) {
        if ((e.key == "claim" || e.key == "claim_settlements") && cites(e, r.id) && e.one("claimant") == V) claim = e.id;
    }
    REQUIRE(claim != 0);
    std::int64_t wd = 0;
    for (const Ev& e : o.of("war_declared")) {
        if (cites(e, claim)) wd = e.id;
    }
    REQUIRE(wd != 0);
    CHECK(o.wars_declared == std::vector<std::int64_t>{wd});
    bool vassal_called = false, ally_called = false;
    for (const Ev& e : o.events) {
        if ((e.key == "vassal_joined_war" || e.key == "vassal_refused") && cites(e, wd) && e.one("vassal") == E3) vassal_called = true;
        if ((e.key == "ally_joined_war" || e.key == "ally_refused") && cites(e, wd)) ally_called = true;
    }
    CHECK(vassal_called);
    CHECK(ally_called);
    REQUIRE(o.bond(V) != nullptr);   // the bond stays open through the war
    // motive 5 before 6 before the factors
    Scene m = rebel_scene();
    m.civ(V).corrupt_event = 77;
    m.bonds[0].abandoned_until = m.year + 10;
    m.bonds[0].abandoned_war = 66;
    o = fa01api::run(m, Rule::rebellions);
    CHECK(o.of("vassal_rebelled").at(0).v("motive") == 5);
    CHECK(cites(o.of("vassal_rebelled").at(0), 77));
    m.civ(V).corrupt_event = 0;
    o = fa01api::run(m, Rule::rebellions);
    CHECK(o.of("vassal_rebelled").at(0).v("motive") == 6);
    CHECK(cites(o.of("vassal_rebelled").at(0), 66));
}

namespace {
Scene independence(Scene s) {
    s.bonds = {bond(V, O, 900, 90)};
    War w;
    w.id = W;
    w.attacker = V;
    w.defender = O;
    w.declared = 990;
    w.goal = 1;
    w.independence = true;
    s.wars = {w};
    return s;
}
}  // namespace

TEST_CASE("FA-01 5.2, 5.3: the war of independence: won, truce, lost; aim achieved; no submission asked") {
    FA01_REQUIRE_INTEGRATED();
    Scene s = independence(rebel_scene());
    s.t.set("submit_permille", 1000);
    Out o = fa01api::end_war(s, W, V, "peace");
    REQUIRE(o.of("vassal_freed").size() == 1U);
    CHECK(o.of("vassal_freed")[0].v("how") == fa01api::HOW_WON);
    CHECK(o.of("vassal_freed")[0].causes == std::vector<std::int64_t>{o.of("peace").at(0).id});
    CHECK(o.bond(V) == nullptr);
    CHECK_FALSE(has_key(o, "region_ceded"));
    CHECK_FALSE(has_key(o, "tribute"));
    CHECK_FALSE(has_key(o, "vassal_submitted"));   // the independence flag never asks submits
    CHECK(o.draws.count("hist.vassalage.submit") == 0U);
    o = fa01api::end_war(s, W, 0, "truce");
    REQUIRE(o.of("vassal_freed").size() == 1U);
    CHECK(o.of("vassal_freed")[0].v("how") == fa01api::HOW_TRUCE);
    CHECK(o.bond(V) == nullptr);
    // the overlord wins: the bond stays, barred, defiance and abandonment cleared, 20.3's cost, no event 126
    Scene l = s;
    l.bonds[0].defiance = 1;
    l.bonds[0].abandoned_until = 1050;
    o = fa01api::end_war(l, W, O, "peace");
    CHECK(o.of("vassal_freed").empty());
    REQUIRE(o.bond(V) != nullptr);
    CHECK(o.bond(V)->barred_until == l.year + 150);
    CHECK(o.bond(V)->defiance == 0);
    CHECK(o.bond(V)->abandoned_until == 0);
    CHECK((has_key(o, "tribute") || has_key(o, "region_ceded") || has_key(o, "settlements_ceded")));
    // the rebel takes its goal: won by aim, keeping what it took
    Scene a = s;
    a.region_owner[1] = V;
    o = fa01api::end_war(a, W, V, "war_won");
    CHECK(o.of("vassal_freed").at(0).v("how") == fa01api::HOW_WON);
    CHECK(o.region_owner.at(1) == V);
    // a quiet ending that would free V waits without V's budget
    Scene q = s;
    q.step = Step::Q4;
    q.length = 25;
    q.civ(V).quiet_left = 0;
    CHECK(fa01api::end_war(q, W, V, "peace").waited);
}

TEST_CASE("FA-01 5.3, 6.1: the overlord conquered by the rebel (how 0), by another (how 2); the rebel conquered") {
    FA01_REQUIRE_INTEGRATED();
    Scene s = bonded();
    s.civ(O).alive = false;
    s.civ(O).ending_event = 95;
    s.civ(O).conqueror = V;
    Out o = fa01api::run(s, Rule::housekeeping);
    REQUIRE(o.of("vassal_freed").size() == 1U);
    CHECK(o.of("vassal_freed")[0].v("how") == fa01api::HOW_WON);
    CHECK(o.of("vassal_freed")[0].causes == std::vector<std::int64_t>{95});
    CHECK(o.bond(V) == nullptr);
    s.civ(O).conqueror = E3;
    o = fa01api::run(s, Rule::housekeeping);
    CHECK(o.of("vassal_freed").at(0).v("how") == fa01api::HOW_FELL);
    s.civ(O).conqueror = 0;   // ended otherwise
    o = fa01api::run(s, Rule::housekeeping);
    CHECK(o.of("vassal_freed").at(0).v("how") == fa01api::HOW_FELL);
    Scene q = s;   // Q4 without budget: it waits, the bond marked closed
    q.step = Step::Q4;
    q.civ(V).quiet_left = 0;
    CHECK(fa01api::run(q, Rule::housekeeping).of("vassal_freed").empty());
    Scene r = bonded();   // the rebel conquered: no 126, the bond dropped
    r.civ(V).alive = false;
    r.civ(V).ending_event = 96;
    r.civ(V).conqueror = O;
    o = fa01api::run(r, Rule::housekeeping);
    CHECK(o.of("vassal_freed").empty());
    CHECK(o.bond(V) == nullptr);
}

// --- 20.2 item 8: other endings ----------------------------------------------------------------------------------

TEST_CASE("FA-01 6.2: weakness over weak_years, with a reset") {
    FA01_REQUIRE_INTEGRATED();
    Scene s = bonded();
    s.t.set("weak_force_permille", 600).set("weak_years", 100);
    s.civ(O).force = 599;
    s.civ(V).force = 1000;
    Out o = fa01api::run(s, Rule::weak);
    CHECK(o.of("vassal_freed").empty());
    CHECK(o.bond(V)->weak_since == s.year);
    s.bonds[0].weak_since = s.year - 99;
    CHECK(fa01api::run(s, Rule::weak).of("vassal_freed").empty());
    s.bonds[0].weak_since = s.year - 100;
    s.civ(O).last_war_end_event = 70;
    o = fa01api::run(s, Rule::weak);
    REQUIRE(o.of("vassal_freed").size() == 1U);
    CHECK(o.of("vassal_freed")[0].v("how") == fa01api::HOW_WEAK);
    CHECK(o.of("vassal_freed")[0].causes == std::vector<std::int64_t>{70, 90});
    CHECK(o.draws.empty());
    s.civ(O).force = 600;   // not weak: reset
    o = fa01api::run(s, Rule::weak);
    CHECK(o.of("vassal_freed").empty());
    CHECK(o.bond(V)->weak_since == 0);
}

TEST_CASE("FA-01 6.3: release in T2 and in Q4 (x L)") {
    FA01_REQUIRE_INTEGRATED();
    Scene s0 = bonded();
    s0.bonds[0].since = 700;
    s0.t.set("release_min_years", 200).set("release_min_disposition", 0).set("release_memory", 40);
    s0 = with_usable_edge(s0, "hist.vassalage.release", s0.year, V, O);
    const std::int64_t e = edge(s0, "hist.vassalage.release", s0.year, V, O);
    Scene s = s0;
    s.t.set("release_permille", e);
    Out o = fa01api::run(s, Rule::release);
    REQUIRE(o.of("vassal_freed").size() == 1U);
    CHECK(o.of("vassal_freed")[0].v("how") == fa01api::HOW_RELEASED);
    CHECK(o.of("vassal_freed")[0].causes == std::vector<std::int64_t>{90});
    s.t.set("release_permille", e - 1);
    CHECK(fa01api::run(s, Rule::release).of("vassal_freed").empty());
    // Q4: p x L reaches the edge
    Scene q = s;
    q.step = Step::Q4;
    q.length = 2;
    q.t.set("release_permille", (e + 1) / 2);
    CHECK(fa01api::run(q, Rule::release).of("vassal_freed").size() == 1U);
    // not eligible: too soon, cold, serving
    Scene x = s;
    x.t.set("release_permille", 1000);
    x.bonds[0].since = 801;
    CHECK(fa01api::run(x, Rule::release).of("vassal_freed").empty());
    x = s;
    x.t.set("release_permille", 1000);
    x.disp(O, V, -1);
    CHECK(fa01api::run(x, Rule::release).of("vassal_freed").empty());
}

TEST_CASE("FA-01 6.4: absorption: transfers, the end, relations closed, the kept artifact, subjects; never the last") {
    FA01_REQUIRE_INTEGRATED();
    Scene s = bonded();
    s.bonds[0].since = 600;
    s.t.set("absorb_permille", 1000).set("absorb_min_years", 300).set("absorb_force_permille", 300).set("absorb_min_disposition", 0);
    s.civ(V).force = 300;
    s.civs.push_back(civ(9, 100, 10, 91, 9));
    s.civ(9).race = V;   // V is not the last realm of its race
    s.stls.push_back(stl(91, 9, 9, 100));
    s.stls.push_back(stl(22, V, 2, 300));
    fa01api::Artifact a;
    a.id = 5;
    a.keeper = V;
    s.artifacts = {a};
    Out o = fa01api::run(s, Rule::absorb);
    REQUIRE(o.of("vassal_absorbed").size() == 1U);
    const Ev ab = o.of("vassal_absorbed")[0];
    CHECK(ab.one("vassal") == V);
    CHECK(ab.one("overlord") == O);
    CHECK(ab.v("years") == 400);
    CHECK(ab.region == 2);
    CHECK(ab.settlement == 21);
    CHECK(ab.causes == std::vector<std::int64_t>{90});
    CHECK(o.settlement_owner.at(21) == O);
    CHECK(o.settlement_owner.at(22) == O);
    CHECK(o.region_owner.at(2) == O);
    CHECK(o.ended == std::vector<std::int64_t>{V});
    CHECK(o.bond(V) == nullptr);
    CHECK(o.artifact_keeper.at(5) == O);
    CHECK(o.subject_race.at(21) == V);   // the absorbed people stay as subjects under new rulers
    // never a race's last realm
    Scene last = s;
    last.civs.pop_back();
    last.stls.erase(std::remove_if(last.stls.begin(), last.stls.end(), [](const Stl& x) { return x.owner == 9; }),
                    last.stls.end());
    CHECK(fa01api::run(last, Rule::absorb).of("vassal_absorbed").empty());
    // at war with anyone: not absorbed
    Scene w = s;
    War x;
    x.id = 600;
    x.attacker = Z4;
    x.defender = V;
    w.wars = {x};
    CHECK(fa01api::run(w, Rule::absorb).of("vassal_absorbed").empty());
}

// --- 20.2 item 9: blocs ------------------------------------------------------------------------------------------

TEST_CASE("FA-01 7: members, the submission test, formation, shedding, fear and deterrence with vassals") {
    FA01_REQUIRE_INTEGRATED();
    Scene s = bonded();   // V under O
    s.ally(O, Z4);
    s.bonds.push_back(bond(E3, Z4, 900, 91));   // an ally's vassal
    CHECK(fa01api::bloc_members(s, O) == std::vector<std::int64_t>{O, V, E3, Z4});
    CHECK(fa01api::bloc_members(s, V) == fa01api::bloc_members(s, O));
    CHECK(fa01api::bloc_share(s, O) == 100 + 50 + 100 + 50);
    CHECK(fa01api::fear_share(s, E3) == fa01api::bloc_share(s, O));
    // formation: never with a vassal; an origin pair only when not bound
    CHECK_FALSE(fa01api::alliance_may_form(s, V, 8, false));
    CHECK_FALSE(fa01api::alliance_may_form(s, V, O, true));
    // shedding: O without allies and above 700
    Scene sh = bonded();
    sh.bonds.push_back(bond(E3, O, 900, 91));
    sh.civ(O).share = 600;
    sh.civ(V).share = 60;
    sh.civ(E3).share = 60;
    const Out o = fa01api::run(sh, Rule::shed);
    REQUIRE(o.of("vassal_freed").size() == 1U);
    CHECK(o.of("vassal_freed")[0].one("vassal") == E3);   // equal shares: the larger id
    CHECK(o.of("vassal_freed")[0].v("how") == fa01api::HOW_LET_GO);
    sh.ally(O, Z4);
    CHECK(fa01api::run(sh, Rule::shed).of("vassal_freed").empty());   // alliances shed first
    // deterrence: b's vassals in reach and not allied with a count; b's overlord does not
    Scene d = bonded();   // V under O; E3 threatens O
    d.civ(V).force = 300;
    const std::int64_t with_v = fa01api::deterrence(d, E3, O);
    d.unreachable.insert({V, E3});
    CHECK(fa01api::deterrence(d, E3, O) == with_v - 300);
    Scene d2 = bonded();
    CHECK(fa01api::deterrence(d2, E3, V) == fa01api::deterrence(base(), E3, V));
}

TEST_CASE("FA-01 7.2: the bloc test of a submission counts W's vassals and allies' vassals") {
    FA01_REQUIRE_INTEGRATED();
    Scene s = base();
    s.t.set("submit_permille", 1000);
    s.civ(O).share = 300;
    s.civ(V).share = 100;
    s.ally(O, Z4);
    s.civ(Z4).share = 50;
    CHECK(fa01api::submits(s, W, O, V));       // 300 + 50 + 100 = 450
    s.bonds = {bond(E3, Z4, 900, 91)};         // E3 (100) in O's bloc through its ally
    CHECK_FALSE(fa01api::submits(s, W, O, V));
}

// --- 20.2 item 10: bound pairs -----------------------------------------------------------------------------------

TEST_CASE("FA-01 8.1: no claim, declaration, flare-up or deed target between a bound pair") {
    FA01_REQUIRE_INTEGRATED();
    Scene s = bonded();
    s.bonds.push_back(bond(E3, O, 900, 91));
    s.civs.push_back(civ(9, 1000, 10, 91, 9));
    s.ally(O, 9);
    for (const auto& [a, b] : std::vector<std::pair<std::int64_t, std::int64_t>>{{V, O}, {O, V}, {V, E3}, {V, 9}, {9, E3}}) {
        CAPTURE(a);
        CAPTURE(b);
        CHECK(fa01api::bound(s, a, b));
        CHECK_FALSE(fa01api::claim_raised(s, a, b));
        CHECK_FALSE(fa01api::declaration_candidate(s, a, b));
        CHECK_FALSE(fa01api::flare_candidate(s, a, b));
    }
    CHECK_FALSE(fa01api::bound(s, V, Z4));
    for (const std::int64_t c : {O, V, E3, std::int64_t{9}}) {
        const std::int64_t wt = fa01api::deed_war_target(s, c);
        const std::int64_t ct = fa01api::deed_claim_target(s, c);
        if (wt != 0) CHECK_FALSE(fa01api::bound(s, c, wt));
        if (ct != 0) CHECK_FALSE(fa01api::bound(s, c, ct));
    }
}

}  // TEST_SUITE
