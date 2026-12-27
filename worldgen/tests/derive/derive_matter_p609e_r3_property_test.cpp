// P6-09e matter, sides and choice, round 2 (docs/specs/p6-09e-matter-sides.md r3), 24
// `worldgen-tests-matter-sides-r3-property`: shipped seeds 0 to 9 at 512: invariants 23 to 27 of section 20 by an
// independent scan of the stored rows and the history (p609e_r3::r3_problems: no actor against the record, the
// caster-out, merged sides, advocates, the wars of a last refuge), `MatterSide::co_leads` of 17 against the stored
// actor rows, and invariant 9 with the rows of step 10 left out of the floor. In the slow suite `matter-sides-r3-slow`
// (`worldgen-tests-slow-matter-sides-r3`): the witness worlds of round 2 (24.1, the table of the critic's seeds) at
// 1024, each asserting the named fact and the reference's row for the actor it names.
//
// Not here: invariant 28 (round 2 against round 1) compares two builds and is the reference's census (24); the parts
// of invariants 23, 25 and 27 that need a matter's event set X or the routes are the reference's `check-world`
// (p6_09e_r3_checks.hpp says which).
//
// Written in part 4 (round 2) with no build; the next agent compiles and runs it
// (docs/reviews/p6-09e-tests-notes.md, part 4).

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_09e_api.hpp"
#include "p6_09e_r3_checks.hpp"

namespace {

using namespace p609e_f;

std::string all(const std::vector<std::string>& ms) {
    std::string s;
    for (const auto& m : ms) s += "\n  " + m;
    return s;
}
const Row* actor_of(const std::vector<Row>& actors, I64 type, I64 ref) {
    for (const Row& a : actors) {
        if (num(a, 3) == type && num(a, 4) == ref) return &a;
    }
    return nullptr;
}
const Row* row_seq(const std::vector<Row>& rows, I64 seq) {
    for (const Row& r : rows) {
        if (num(r, 1) == seq) return &r;
    }
    return nullptr;
}

void check_world_r3(const std::string& path) {
    CAPTURE(path);
    const World w = read_world(path);
    REQUIRE(w.ran);
    CHECK(w.meta.at("generator_version") == VERSION);
    const p609e_r3::Hist h = p609e_r3::read_hist(path);
    const auto co = p609eapi::co_leads(path);
    const auto bad = p609e_r3::r3_problems(w, h, co);
    CHECK_MESSAGE(bad.empty(), all(bad));
    // 17 (r3): co_leads names actor rows of the same matter and side, in the order merged, each once, none of them
    // the lead of a stored side; a side of rule 11 has none (9.2.2 test 1)
    for (const auto& [key, seqs] : co) {
        CAPTURE(key.first);
        CAPTURE(key.second);
        const auto actors = w.of("matter_actor", key.first);
        const auto sides = w.of("matter_side", key.first);
        const Row* side = row_seq(sides, key.second);
        REQUIRE(side != nullptr);
        CHECK(num(*side, 2) != RULE_DARK);
        CHECK_FALSE(seqs.empty());
        std::set<I64> seen;
        for (const I64 q : seqs) {
            CHECK(seen.insert(q).second);
            const Row* a = row_seq(actors, q);
            REQUIRE(a != nullptr);
            CHECK(num(*a, 6) == key.second);          // side
            CHECK(num(*a, 10) == num(*side, 4));      // 10.1 row 1: the side's want and object
            CHECK(num(*a, 11) == num(*side, 5));
            CHECK(num(*a, 12) == num(*side, 6));
            CHECK(num(*a, 13) == num(*side, 7));      // and its ending
            CHECK(num(*a, 1) != num(*side, 3));
            // 8, the co-lead rule: vassal of (3), sheltering (5) or ally of (1) its lead; a co-lead that is the side's
            // stored voice has the voice's stance (9)
            const I64 stance = num(*a, 7);
            CHECK((stance == 1 || stance == 3 || stance == 5 || stance == STANCE_SPEAKS));
            const Row* lead = row_seq(actors, num(*side, 3));
            REQUIRE(lead != nullptr);
            CHECK(num(*a, 8) == num(*lead, 3));
            CHECK(num(*a, 9) == num(*lead, 4));
        }
    }
    // invariant 25, last clause, and MS1: a merge never costs the great matter its second side
    CHECK(w.meta_int("matter.two_sided") == 1);
    // GM0 to GM10 with the new clause of GM9 (an actor on a side that 9.5.1 bars it from breaks the load)
    const p609eapi::Index x = p609eapi::index(path);
    CHECK_MESSAGE(x.error.empty(), x.error);
}

// 24.1, the witness worlds of round 2. The golden's lines
//   r3_witness <what> <seed> kind <key> actor <type>:<id> side <s> stance <n> want <n> ending <n> x <a> y <b>
// are the reference's values on the calibration's stored worlds (default worlds at 1024): the kind of the great
// matter, the stored row of the actor the witness is about, and two numbers whose meaning the `what` gives:
//   bar_loser    x: the number of sides            (F1, B1: the home realm of the heart region is on neither side)
//   bar_wronged  x: the side it must not stand on  (F1, B2: the bearer's or the dark side)
//   parted       x: the overlord's side            (F1, B3: the freed realm is not on it)
//   cast_out     x: the side it leads, 0 if none   (F10: the caster-out leads or favours `destroy`)
//   merged       x: its side, y: co-leads there    (F2a: a side with a co-lead; the actor is the first co-lead)
//   advocate     x: the ending it favours          (F2b: a realm of an `ally_refused` favours `reconcile`)
//   voice        x: the side it speaks for         (F6: side 1 has a voice, the ruler of the order's host)
//   k6_wars      x: the latest war_declared of W, y: its end   (F5: both are stored events; at least 6 events)
struct R3Witness {
    std::string what, kind;
    std::uint64_t seed = 0;
    I64 type = 0, ref = 0, side = 0, stance = 0, want = 0, ending = 0, x = 0, y = 0;
};
std::vector<R3Witness> r3_witnesses() {
    std::vector<R3Witness> out;
    for (const std::string& l : with_prefix(golden(), "r3_witness ")) {
        const auto t = tokens(l);
        REQUIRE_MESSAGE(t.size() == 19U, l);
        R3Witness v;
        v.what = t[1];
        v.seed = static_cast<std::uint64_t>(std::stoull(t[2]));
        v.kind = t[4];
        const auto ent = split(t[6], ':');
        REQUIRE_MESSAGE(ent.size() == 2U, l);
        v.type = std::stoll(ent[0]);
        v.ref = std::stoll(ent[1]);
        v.side = std::stoll(t[8]);
        v.stance = std::stoll(t[10]);
        v.want = std::stoll(t[12]);
        v.ending = std::stoll(t[14]);
        v.x = std::stoll(t[16]);
        v.y = std::stoll(t[18]);
        out.push_back(v);
    }
    return out;
}

}  // namespace

TEST_SUITE("matter-sides-r3-property") {

TEST_CASE("P6-09e r3 20: invariants 23 to 27 and co_leads on shipped seeds 0 to 9 at 512") {
    P609E_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 10; ++seed) check_world_r3(p609eapi::shipped_world(seed, 512));
}

TEST_CASE("P6-09e r3 7.2, invariant 9: the floor of a great matter does not count the rows of step 10") {
    P609E_REQUIRE_INTEGRATED();
    // 7.2 step 10 adds rows after the floor test ran: `matter.thin` 0 means the floor of 09b invariant 9 (at least two
    // actors) held without them and without the voices. The rows of step 10 are the witness rows after the last voice
    // row (p6_09e_r3_checks.hpp, invariant 26); where a matter has no voice row they cannot be told apart and count.
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string path = p609eapi::shipped_world(seed, 512);
        CAPTURE(path);
        const World w = read_world(path);
        if (w.meta_int("matter.thin") != 0 || w.meta_int("matter.widened") != 0) continue;
        const auto actors = w.of("matter_actor", 1);
        I64 last_voice = 0, others = 0;
        for (const Row& a : actors) {
            if (num(a, 2) == ROLE_VOICE) last_voice = num(a, 1);
        }
        for (const Row& a : actors) {
            if (num(a, 2) == ROLE_VOICE) continue;                           // 09e 7.2: voices are not counted
            if (last_voice != 0 && num(a, 1) > last_voice) continue;         // step 10
            ++others;
        }
        CHECK(others >= 2);   // 09b invariant 9: at least 2 actors, the rows of step 10 not among them (r3 7.2)
    }
}

TEST_CASE("P6-09e r3 24.1: the golden's witness list of round 2") {
    const auto ws = r3_witnesses();
    std::vector<std::string> got;
    for (const R3Witness& v : ws) got.push_back(v.what + " " + std::to_string(v.seed));
    CHECK(got == std::vector<std::string>{"bar_loser 15", "bar_wronged 22", "bar_wronged 70", "bar_wronged 119", "parted 56", "cast_out 70",
                                          "merged 183", "merged 21", "advocate 14", "voice 42", "k6_wars 60", "k6_wars 87",
                                          "bar_wronged 187"});   // seed 187 since lead ruling L-E32 (tests notes part 5)
    for (const R3Witness& v : ws) {
        CAPTURE(v.what);
        CAPTURE(v.seed);
        // what each line must say of itself, before any world is built
        if (v.what == "bar_loser") CHECK(v.side == 0);
        if (v.what == "bar_wronged" || v.what == "parted") CHECK(v.side != v.x);
        if (v.what == "cast_out") CHECK((v.want == WANT_DESTROY && v.type == T_CIV));
        if (v.what == "merged") {
            CHECK(v.side == v.x);
            CHECK(v.y >= 1);
            CHECK((v.stance == 1 || v.stance == 3 || v.stance == 5));
        }
        if (v.what == "advocate") {
            CHECK(v.side == 0);
            CHECK(v.want == WANT_RECONCILE);
            CHECK(v.ending == v.x);
        }
        if (v.what == "voice") {
            CHECK(v.type == T_FIGURE);
            CHECK(v.stance == STANCE_SPEAKS);
            CHECK(v.side == 1);
        }
        if (v.what == "k6_wars") {
            CHECK(v.kind == "last_refuge");
            CHECK(v.x > 0);
            CHECK(v.y > v.x);
        }
    }
}

}  // TEST_SUITE

TEST_SUITE("matter-sides-r3-slow" * doctest::skip()) {

TEST_CASE("P6-09e r3 24.1: the witness worlds of round 2 at 1024") {
    P609E_REQUIRE_INTEGRATED();
    const auto ws = r3_witnesses();
    REQUIRE(ws.size() == 13U);   // part 5 added seed 187 (L-E32 (a)) to the twelve of part 4
    for (const R3Witness& v : ws) {
        CAPTURE(v.what);
        CAPTURE(v.seed);
        const std::string path = p609eapi::shipped_world(v.seed, 1024);
        check_world_r3(path);
        const World w = read_world(path);
        const p609e_r3::Hist h = p609e_r3::read_hist(path);
        const Row& m = w.rows("matter").at(0);
        CHECK(p609b_f::kind(static_cast<int>(num(m, 1))).key == v.kind);
        const auto actors = w.of("matter_actor", 1);
        const auto sides = w.of("matter_side", 1);
        const auto endings = w.of("matter_ending", 1);
        const Row* a = actor_of(actors, v.type, v.ref);
        REQUIRE_MESSAGE(a != nullptr, "the witness's actor is no actor of the great matter");
        // the reference's row for it
        CHECK(num(*a, 6) == v.side);
        CHECK(num(*a, 7) == v.stance);
        CHECK(num(*a, 10) == v.want);
        CHECK(num(*a, 13) == v.ending);
        const I64 realm = h.realm(v.type, v.ref);
        // the named fact, from the stored rows alone
        if (v.what == "bar_loser") {
            // F1, B1: on neither side, and it favours no ending that names it or its realm the loser
            CHECK(num(*a, 6) == 0);
            if (num(*a, 13) != 0) {
                const Row* e = row_seq(endings, num(*a, 13));
                REQUIRE(e != nullptr);
                CHECK_FALSE((num(*e, 7) == T_CIV && num(*e, 8) == realm));
            }
            // and it is the loser of every ending that has a side: the home realm of the heart both parties claim
            for (const Row& e : endings) {
                if (num(e, 10) != 0) CHECK((num(e, 7) == T_CIV && num(e, 8) == realm));
            }
        }
        if (v.what == "bar_wronged") {
            // F1, B2: not on the side of the realm that sacked it, nor on the dark side
            CHECK(num(*a, 6) != v.x);
            for (const Row& s : sides) {
                if (num(s, 2) == RULE_DARK) CHECK(num(*a, 6) != num(s, 1));
            }
        }
        if (v.what == "parted") {
            // F1, B3: the realm that rebelled or was freed is not on its old overlord's side
            const Row* over = row_seq(sides, v.x);
            REQUIRE(over != nullptr);
            const Row* lead = row_seq(actors, num(*over, 3));
            REQUIRE(lead != nullptr);
            REQUIRE(num(*lead, 3) == T_CIV);
            CHECK(h.parted(realm, num(*lead, 4)));
            CHECK(num(*a, 6) != v.x);
        }
        if (v.what == "cast_out") {
            // F10: K(a) of the subject relic is this realm; it leads or favours `destroy`; it leads no `recover` side
            REQUIRE(num(m, 5) == p609e_r3::T_ARTIFACT);
            CHECK(h.cast_out(num(m, 6)) == v.ref);
            CHECK(num(*a, 10) == WANT_DESTROY);
            CHECK(num(*a, 12) == num(m, 6));
            for (const Row& s : sides) {
                if (num(s, 3) == num(*a, 1)) CHECK(num(s, 4) == WANT_DESTROY);   // it leads no `recover` side
            }
            CHECK(v.x == num(*a, 6));
        }
        if (v.what == "merged") {
            // F2a: a side with a co-lead exists and this actor is its first co-lead; invariant 25 held above
            const auto co = p609eapi::co_leads(path);
            const auto it = co.find({I64{1}, v.x});
            REQUIRE(it != co.end());
            CHECK(static_cast<I64>(it->second.size()) == v.y);
            CHECK(it->second.front() == num(*a, 1));
            CHECK(num(*a, 2) == 9);
            // no two stored sides with one want and one object are left where the leads are these two realms
            for (const Row& s : sides) {
                for (const Row& t : sides) {
                    if (num(s, 1) >= num(t, 1)) continue;
                    const bool same = num(s, 4) == num(t, 4) && num(s, 5) == num(t, 5) && num(s, 6) == num(t, 6);
                    if (same) CHECK((num(s, 3) != num(*a, 1) && num(t, 3) != num(*a, 1)));
                }
            }
        }
        if (v.what == "advocate") {
            // F2b: the `reconcile` ending has a favouring actor that is the `ally` of an `ally_refused` (69)
            const Row* e = row_seq(endings, v.x);
            REQUIRE(e != nullptr);
            CHECK(num(*e, 2) == WANT_RECONCILE);
            CHECK(num(*e, 10) == 0);
            CHECK(num(*a, 6) == 0);
            bool refused = false;
            for (const I64 ev : h.events_of(69)) refused = refused || h.names(ev, "ally", T_CIV, v.ref);
            CHECK(refused);
        }
        if (v.what == "voice") {
            // F6: side 1 has a voice; it is this figure, a ruler borrowed from the realm that hosts the order
            const Row* s = row_seq(sides, 1);
            REQUIRE(s != nullptr);
            CHECK(num(*s, 8) == num(*a, 1));   // matter_side.voice is the voice's actor seq (11.1)
            CHECK(num(*a, 2) == ROLE_VOICE);
            CHECK(w.alive.count(v.ref) == 1U);
            const Row* lead = row_seq(actors, num(*s, 3));
            REQUIRE(lead != nullptr);
            CHECK(num(*lead, 3) == T_FACTION);                              // an order leads the side
            CHECK(realm != 0);                                              // the voice is of a live realm
            CHECK(h.realm(T_FACTION, num(*lead, 4)) == realm);              // R(o): the realm it serves, else its own
        }
        if (v.what == "k6_wars") {
            // F5: at least 6 stored events; the latest war_declared of W and its end among them (invariant 27)
            const auto events = w.of("matter_event", 1);
            CHECK(events.size() >= 6U);
            bool war = false, end = false;
            for (const Row& e : events) {
                war = war || num(e, 1) == v.x;
                end = end || num(e, 1) == v.y;
            }
            CHECK(war);
            CHECK(end);
            REQUIRE(h.kind_of.count(v.x) == 1U);
            REQUIRE(h.kind_of.count(v.y) == 1U);
            CHECK(h.kind_of.at(v.x) == p609e_r3::K_WAR_DECLARED);
            const I64 k = h.kind_of.at(v.y);
            CHECK((k == p609e_r3::K_PEACE || k == p609e_r3::K_TRUCE || k == p609e_r3::K_CIV_CONQUERED || k == p609e_r3::K_WAR_WON));
        }
    }
}

TEST_CASE("P6-09e r3 18.1: the dossier's wording on the worlds the critic quoted (W1, W2, W5, W7)") {
    P609E_REQUIRE_INTEGRATED();
    const auto text_of = [](std::uint64_t seed) {
        const auto [text, error] = p609eapi::dossier(p609eapi::shipped_world(seed, 1024));
        REQUIRE_MESSAGE(error.empty(), error);
        return text;
    };
    const auto has = [](const std::string& text, const char* what) { return text.find(what) != std::string::npos; };
    {   // W1: a realm does not "keep" itself; in a dominion (K9) the phrase is `keep its vassals`
        const std::string t = text_of(56);
        // (part 6) the realm is not said to keep itself; another actor of its side, a vassal or a warden, still
        // "wants to keep The Gnork Mob (c2)" (reading T-40, as L-E35 reads `restore`)
        CHECK_FALSE(has(t, "The Gnork Mob (c2) wants to keep The Gnork Mob"));
        CHECK(has(t, "The Gnork Mob (c2) wants to keep its vassals"));
        CHECK(has(t, "its vassals"));
    }
    {   // W2: a race's name is never printed as the object of a last refuge
        const std::string t = text_of(87);
        CHECK_FALSE(has(t, "restore Human"));
        CHECK_FALSE(has(t, "keep Human"));
        // lead ruling L-E35: side 1 is led by the heir realm itself (realm 10, the first realm in actor order), so its
        // `restore` has the side's own realm for its printed object: "wants to be restored", not "wants to restore <itself>"
        CHECK(has(t, "wants to be restored"));
    }
    {   // W5: a scourge whose monster sleeps is `asleep`, not at large (the stored state stays 1)
        const std::string path = p609eapi::shipped_world(133, 1024);
        const World w = read_world(path);
        const Row& m = w.rows("matter").at(0);
        REQUIRE(num(m, 5) == T_MONSTER);
        if (num(m, 2) == 1 && w.monster_status.at(num(m, 6)) == 2) CHECK(has(text_of(133), "asleep"));
    }
    // W7: a side with co-leads prints `<lead> with <co-leads>`; a name in the dossier carries its id (part 6)
    CHECK(has(text_of(183), "Clan Dorndark (c6) with The Flaeiash Ring (c7) wants to "));
    CHECK(has(text_of(21), "The Hold of Dandgra (c5) with The Warrens of Sneezz (c3) wants to "));
}

}  // TEST_SUITE
