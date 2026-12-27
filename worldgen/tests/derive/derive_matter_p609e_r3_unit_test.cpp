// P6-09e matter, sides and choice, round 2 (docs/specs/p6-09e-matter-sides.md r3), 24.1
// `worldgen-tests-matter-sides-r3-unit`: the hand fixtures of round 2 in worldgen/tests/data/matter/grids-sides.txt
// (the bars B1 to B4 of 9.5.1 with their routes, the parted pair of 0 and test 5, the caster-out of 9.2.1, the merged
// sides of 9.2.2 with the guard, the advocates of 10.3, the borrowed voice of 11.1.1 with its court, the wars of a
// last refuge of 4.3.1, the route of a hunter) through `matter_candidates` and `derive_matters`.
//
// Each grid's `expect` lines were worked by hand from the spec; the golden p6-09e-sides.txt holds every result line of
// every grid from the Python reference. The reference prints besides, per grid, what each new rule decided (`bar`,
// `colead`, `guard`, `borrow`, `advocate`, `k6step`): no stored column holds these, so the engine is not asked for
// them; the cases below that need no stage hold them against the stored lines of the same grid, and the engine is
// held to the stored lines.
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
#include "p6_09e_grid_checks.hpp"

namespace {

using namespace p609e_f;

std::vector<std::string> r3_grids() {
    std::vector<std::string> out;
    for (const Grid& g : grids()) {
        if (p609e_grid::is_r3(g.name)) out.push_back(g.name);
    }
    return out;
}
// the lines of a grid's golden result that start with `head` (a whole first word and the matter, as "stance m1 ")
std::vector<std::vector<std::string>> rows_of(const std::vector<std::string>& gold, const std::string& head) {
    std::vector<std::vector<std::string>> out;
    for (const std::string& l : gold) {
        if (l.rfind(head, 0) == 0) out.push_back(tokens(l));
    }
    return out;
}
// the one line `<word> <matter> <seq> ...` of a grid's golden result, as tokens (empty when there is none)
std::vector<std::string> row_of(const std::vector<std::string>& gold, const std::string& word, const std::string& matter,
                                const std::string& seq) {
    const auto all_rows = rows_of(gold, word + " " + matter + " " + seq + " ");
    return all_rows.size() == 1U ? all_rows[0] : std::vector<std::string>{};
}
bool has_line(const std::vector<std::string>& gold, const std::string& expect) {
    for (const std::string& l : gold) {
        if (matches(expect, l, true)) return true;
    }
    return false;
}
// the first token after `key` in a row ("" when the key is not there)
std::string after(const std::vector<std::string>& row, const std::string& key) {
    for (std::size_t k = 0; k + 1 < row.size(); ++k) {
        if (row[k] == key) return row[k + 1];
    }
    return "";
}

}  // namespace

TEST_SUITE("matter-sides-r3-unit") {

TEST_CASE("P6-09e r3 24.1: every rule of round 2 has its fixtures, each with the case one fact short of it") {
    const auto names = r3_grids();
    CHECK(names.size() >= 86U);   // 75 of part 4 and the 11 of lead rulings L-E32 to L-E34 (part 5)
    const auto has = [&](const char* n) { return std::find(names.begin(), names.end(), std::string(n)) != names.end(); };
    // each pair: the rule holds / one row, one event or one year short of it
    for (const char* n : {"bar-loser", "bar-loser-not", "bar-loser-order", "bar-route", "bar-route-none", "bar-route-free",      // B1, routes
                          "bar-war-both", "bar-enmity-both", "bar-war-one", "bar-war-vassal",                                  // B2a rows
                          "bar-sack", "bar-sack-out", "bar-sack-alliance", "bar-sack-older", "bar-sack-vassal",                // B2a sacks
                          "bar-dark", "bar-dark-not", "bar-dark-shield", "bar-dark-rule3", "bar-dark-battle", "bar-dark-tyranny",
                          "bar-dark-famine",                                                                                   // B2b, V+
                          "parted-freed", "parted-rebelled", "parted-bond", "parted-newer", "parted-older", "parted-128",
                          "parted-128-not", "parted-k09",                                                                      // B3, test 5
                          "cast-out", "cast-out-other", "cast-out-115", "cast-out-112", "cast-out-holds", "cast-out-barred",
                          "cast-out-barred-keep", "cast-out-free",                                                             // 9.2.1, B4
                          "merge", "merge-not", "merge-vassal", "merge-default", "merge-enmity", "merge-parted", "merge-want",
                          "merge-three", "merge-actor", "merge-bar", "merge-guard", "merge-event", "merge-dark",               // 9.2.2
                          "adv-actor", "adv-added", "adv-two", "adv-enmity", "adv-side", "adv-favoured", "adv-trade",
                          "adv-hunt-order", "adv-hunt-realm", "adv-cast-out",                                                  // 10.3
                          "voice-own", "voice-host", "voice-civ", "voice-cult", "voice-cult-turned", "voice-cult-hidden",      // 11.1.1
                          "k6", "k6-wars", "k6-wars-battle", "k6-wars-full", "k6-wars-cap", "k6-wars-rest",                    // 4.3.1
                          "hunter-destroy",                                                                                    // 9.5
                          "vplus-war", "vplus-war-not", "vplus-war-outside", "vplus-claim", "vplus-claimant", "vplus-loser-ally",
                          "vplus-winner-ally",                                                                                 // L-E32
                          "both-allied", "both-allied-one", "both-allied-added",                                               // L-E33
                          "dead-want"}) {                                                                                      // L-E34
        CHECK_MESSAGE(has(n), n);
    }
    std::size_t expects = 0;
    for (const Grid& g : grids()) {
        if (!p609e_grid::is_r3(g.name)) continue;
        CAPTURE(g.name);
        CHECK(g.expects.size() >= 1U);
        expects += g.expects.size();
        const auto gold = grid_results(g.name);
        REQUIRE_FALSE(gold.empty());
        const auto bad = expect_problems(g, gold);   // the hand-worked lines are lines of the golden
        CHECK_MESSAGE(bad.empty(), p609e_grid::all(bad));
    }
    CHECK(expects >= 200U);
}

TEST_CASE("P6-09e r3 9.5.1: in the golden a barred actor stands on a later side of its route or on none") {
    std::map<std::string, int> by_bar;
    for (const std::string& name : r3_grids()) {
        CAPTURE(name);
        const auto gold = grid_results(name);
        for (const auto& b : rows_of(gold, "bar m")) {   // bar m<id> actor <seq> B<n> route <a,b> side <s>
            REQUIRE(b.size() == 9U);
            ++by_bar[b[4]];
            CHECK((b[4] == "B1" || b[4] == "B2" || b[4] == "B3" || b[4] == "B4"));
            const auto route = split(b[6], ',');
            REQUIRE_FALSE(route.empty());
            const std::string side = b[8];
            // the bar named is that of the route's first candidate: the actor is not there
            CHECK(side != route[0]);
            CHECK((side == "0" || std::find(route.begin(), route.end(), side) != route.end()));
            const auto st = row_of(gold, "stance", b[1], b[3]);
            REQUIRE_FALSE(st.empty());
            CHECK(after(st, "side") == side);
            // 9.5.1: the stance of a barred actor is stored unchanged: a routed stance, never 0 and never a voice's
            const std::string stance = st.at(6);
            CHECK((stance == "1" || stance == "2" || stance == "3" || stance == "5" || stance == "7"));
            // leads and voices are never barred: the actor leads no side and speaks for none
            for (const auto& s : rows_of(gold, "side " + b[1] + " ")) {
                CHECK(after(s, "lead") != b[3]);
            }
            CHECK(stance != d(STANCE_SPEAKS));
        }
    }
    // the fixtures show every bar that can decide alone (B4 decides alone only for `recover`: grid cast-out-barred)
    CHECK(by_bar["B1"] >= 2);
    CHECK(by_bar["B2"] >= 8);
    CHECK(by_bar["B3"] >= 1);
    CHECK(by_bar["B4"] >= 1);
}

TEST_CASE("P6-09e r3 9.2.2: in the golden a co-lead is a side-lead actor on the merged side and leads no stored side") {
    int coleads = 0, guards = 0;
    for (const std::string& name : r3_grids()) {
        CAPTURE(name);
        const auto gold = grid_results(name);
        const auto sides = rows_of(gold, "side m1 ");
        for (const auto& c : rows_of(gold, "colead m")) {   // colead m<id> side <s> <t>:<id> actor <seq>
            REQUIRE(c.size() == 7U);
            ++coleads;
            const auto actor = row_of(gold, "actor", c[1], c[6]);
            REQUIRE_FALSE(actor.empty());
            CHECK(after(actor, "role") == "9");   // 7.2 step 4: role 9, a side lead
            CHECK(actor.at(5) == c[4]);
            const auto st = row_of(gold, "stance", c[1], c[6]);
            REQUIRE_FALSE(st.empty());
            CHECK(after(st, "side") == c[3]);
            // 8, the co-lead rule: vassal of, sheltering or ally of its lead; or the voice of the side (the voice rule first)
            const std::string stance = st.at(6);
            CHECK((stance == "1" || stance == "3" || stance == "5" || stance == "9"));
            const auto side = row_of(gold, "side", c[1], c[3]);
            REQUIRE_FALSE(side.empty());
            CHECK(after(side, "rule") != d(RULE_DARK));   // test 1: the dark side takes no co-lead
            // the co-lead's own want is its side's (10.1 row 1)
            CHECK(after(st, "want") == after(side, "want"));
            for (const auto& s : rows_of(gold, "side " + c[1] + " ")) CHECK(after(s, "lead") != c[6]);
        }
        for (const auto& g : rows_of(gold, "guard m")) {   // guard m<id> <t>:<id> apart from <t>:<id>
            ++guards;
            // 9.2.2, the guard: it keeps a second side only where the matter would have one side without it
            CHECK(g.size() == 6U);
            CHECK(sides.size() == 2U);
        }
        // 9.2.2: after the pass the kept sides are numbered from 1 with no gap
        for (std::size_t k = 0; k < sides.size(); ++k) CHECK(sides[k].at(2) == d(static_cast<I64>(k + 1)));
        // one ending for a merged side: no two endings of a grid with a co-lead name the same side
        if (!rows_of(gold, "colead m1 ").empty()) {
            std::set<std::string> seen;
            for (const auto& e : rows_of(gold, "ending m1 ")) {
                if (after(e, "side") != "0") CHECK(seen.insert(after(e, "side")).second);
            }
        }
    }
    CHECK(coleads >= 8);
    CHECK(guards == 1);
    // the cases one fact short of a merge keep their fourth side
    for (const char* n : {"merge-not", "merge-enmity", "merge-parted", "merge-want"}) {
        CAPTURE(n);
        const auto gold = grid_results(n);
        CHECK(rows_of(gold, "side m1 ").size() == 4U);
        CHECK(rows_of(gold, "colead m1 ").empty());
    }
    CHECK(rows_of(grid_results("merge"), "side m1 ").size() == 3U);
    CHECK(rows_of(grid_results("merge-three"), "side m1 ").size() == 3U);
    CHECK(rows_of(grid_results("merge-three"), "colead m1 ").size() == 2U);
    // the dark side and a side of one want beside it stay two sides (test 1)
    CHECK(rows_of(grid_results("merge-dark"), "side m1 ").size() == 3U);
}

TEST_CASE("P6-09e r3 10.3: in the golden an advocate has no side, favours an ending of no side, and comes last when added") {
    int added = 0, taken = 0;
    for (const std::string& name : r3_grids()) {
        CAPTURE(name);
        const auto gold = grid_results(name);
        std::set<std::string> endings;
        I64 last_other = 0, first_added = 0;
        std::set<std::string> added_rows;
        for (const auto& a : rows_of(gold, "advocate m")) {   // advocate m<id> actor <seq> ending <e> added <0|1>
            REQUIRE(a.size() == 8U);
            CHECK(a[1] == "m1");
            CHECK(endings.insert(a[5]).second);   // one advocate an ending
            const auto e = row_of(gold, "ending", a[1], a[5]);
            REQUIRE_FALSE(e.empty());
            CHECK(after(e, "side") == "0");
            const std::string outcome = after(e, "outcome");
            CHECK((outcome == d(WANT_DESTROY) || outcome == "11"));
            const auto st = row_of(gold, "stance", a[1], a[3]);
            REQUIRE_FALSE(st.empty());
            CHECK(after(st, "side") == "0");
            CHECK(after(st, "ending") == a[5]);
            CHECK(after(st, "want") == outcome);
            CHECK(st.at(11) == e.at(6));   // the want's object is the ending's
            if (a[7] == "1") {
                ++added;
                added_rows.insert(a[3]);
                const auto actor = row_of(gold, "actor", a[1], a[3]);
                REQUIRE_FALSE(actor.empty());
                CHECK(after(actor, "role") == "5");   // 7.2 step 10: role 5, a witness
                const I64 seq = std::stoll(a[3]);
                first_added = first_added == 0 ? seq : std::min(first_added, seq);
            } else {
                ++taken;
            }
        }
        // 7.2 step 10 and invariant 26: the rows of step 10 follow every other actor row
        for (const auto& act : rows_of(gold, "actor m1 ")) {
            if (added_rows.count(act.at(2)) == 0U) last_other = std::max<I64>(last_other, std::stoll(act.at(2)));
        }
        if (first_added != 0) CHECK(first_added > last_other);
    }
    CHECK(added >= 6);
    CHECK(taken >= 1);
    // the fail-by-one cases: an ending already favoured takes no advocate; a candidate at enmity or with a side is passed over
    CHECK(rows_of(grid_results("adv-actor"), "advocate m1 ").empty());
    CHECK(rows_of(grid_results("adv-favoured"), "advocate m1 ").empty());
    CHECK(has_line(grid_results("adv-two"), "actor m1 * role 5 3:4"));
    CHECK(has_line(grid_results("adv-enmity"), "actor m1 * role 5 3:3"));
    CHECK_FALSE(has_line(grid_results("adv-enmity"), "actor m1 * role * 3:4"));
    CHECK(has_line(grid_results("adv-side"), "actor m1 * role 5 3:3"));
    CHECK_FALSE(has_line(grid_results("adv-side"), "actor m1 * role * 3:4"));
}

TEST_CASE("P6-09e r3 11.1.1, 12.1: in the golden a borrowed voice is stored as the side's voice, and its court follows rows 2 to 4") {
    int borrowed = 0;
    for (const std::string& name : r3_grids()) {
        CAPTURE(name);
        const auto gold = grid_results(name);
        for (const auto& b : rows_of(gold, "borrow m")) {   // borrow m<id> side <s> row <n> realm <c>
            REQUIRE(b.size() == 8U);
            ++borrowed;
            const auto side = row_of(gold, "side", b[1], b[3]);
            REQUIRE_FALSE(side.empty());
            const std::string voice = after(side, "voice");
            CHECK(voice != "0");
            // step 9: the voice is an actor of role 10 with stance 9 toward the side's lead, on that side
            const auto actor = row_of(gold, "actor", b[1], voice);
            REQUIRE_FALSE(actor.empty());
            CHECK(after(actor, "role") == d(ROLE_VOICE));
            const auto st = row_of(gold, "stance", b[1], voice);
            REQUIRE_FALSE(st.empty());
            CHECK(st.at(6) == d(STANCE_SPEAKS));
            CHECK(after(st, "side") == b[3]);
            CHECK((b[5] == "1" || b[5] == "2" || b[5] == "3" || b[5] == "4"));
            if (b[5] != "1") CHECK(b[7] != "0");
        }
    }
    CHECK(borrowed >= 3);
    // the cases one fact short: the ruler speaks for its own side already; the realm turned on the cult; no realm took it in
    for (const char* n : {"voice-own", "voice-cult-turned", "voice-cult-hidden"}) {
        CAPTURE(n);
        CHECK(rows_of(grid_results(n), "borrow m1 ").empty());
    }
    CHECK(has_line(grid_results("voice-own"), "side m1 1 rule 7 lead * want 2 8:1 ending 1 voice 0"));
    // 12.1: the court of a voice borrowed by row 2, 3 or 4 is the seat of that ruler's realm
    CHECK(has_line(grid_results("voice-host"), "place m1 * role 8 form 2 site 0 town 10"));
    CHECK(has_line(grid_results("voice-civ"), "place m1 * role 8 form 2 site 0 town 10"));
    CHECK(has_line(grid_results("voice-cult"), "place m1 * role 8 form 2 site 0 town 30"));
}

TEST_CASE("P6-09e r3 4.3.1: in the golden the wars of a last refuge are stored and its score is that of X alone") {
    const auto score = [](const std::string& grid) {
        const auto c = p609b_f::lines_with(grid_results(grid), "cand k6 ");
        REQUIRE(c.size() == 1U);
        return tokens(c[0]).at(6);
    };
    for (const char* n : {"k6-wars", "k6-wars-battle", "k6-wars-full", "k6-wars-cap", "k6-wars-rest"}) {
        CAPTURE(n);
        CHECK(score(n) == score("k6"));   // invariant 27, second half: W adds nothing to the score
        const auto gold = grid_results(n);
        // every event a step took is a stored event of the matter
        for (const auto& k : rows_of(gold, "k6step m1 ")) {   // k6step m<id> e<event> step <n>
            REQUIRE(k.size() == 5U);
            CHECK(has_line(gold, "event m1 " + k[2] + " role *"));
            CHECK((k[4] == "1" || k[4] == "2"));
        }
        // invariant 27, first half: the latest war_declared of W (e23) and the first end after it (the truce e29)
        CHECK(has_line(gold, "event m1 e23 role *"));
        CHECK(has_line(gold, "event m1 e29 role *"));
        // step 1 takes at most six events (the war, its end, two takings and battles together two), step 2 at most four
        int one = 0, two = 0;
        for (const auto& k : rows_of(gold, "k6step m1 ")) (k[4] == "1" ? one : two) += 1;
        CHECK(one <= 5);
        CHECK(two <= 4);
    }
    CHECK(rows_of(grid_results("k6"), "k6step m1 ").empty());   // no war_declared in W: the event order of 09b
    // events_max bounds the stored events whatever the steps want
    CHECK(rows_of(grid_results("k6-wars-full"), "event m1 ").size() == 4U);
    CHECK(rows_of(grid_results("k6-wars"), "event m1 ").size() == 7U);
    CHECK(rows_of(grid_results("k6-wars-cap"), "event m1 ").size() == 10U);
    CHECK(rows_of(grid_results("k6-wars-rest"), "event m1 ").size() == 11U);
}

TEST_CASE("P6-09e r3 9.2.1: in the golden the caster-out of a relic leads no side that would have it back") {
    // K(a) = realm 1 in these grids: no side of want recover (4), and realm 1's side wants the relic destroyed
    for (const char* n : {"cast-out", "cast-out-other", "cast-out-barred", "cast-out-barred-keep", "adv-cast-out"}) {
        CAPTURE(n);
        const auto gold = grid_results(n);
        for (const auto& s : rows_of(gold, "side m1 ")) {
            if (after(s, "open") != "3:1") continue;
            CHECK(after(s, "want") == d(WANT_DESTROY));
        }
        // invariant 24: an actor row of K(a) favours a destroy ending or none
        for (const auto& a : rows_of(gold, "actor m1 ")) {
            if (a.at(5) != "3:1") continue;
            const auto st = row_of(gold, "stance", "m1", a.at(2));
            REQUIRE_FALSE(st.empty());
            const std::string ending = after(st, "ending");
            if (ending == "0") continue;
            const auto e = row_of(gold, "ending", "m1", ending);
            REQUIRE_FALSE(e.empty());
            CHECK(after(e, "outcome") == d(WANT_DESTROY));
        }
    }
    CHECK_FALSE(has_line(grid_results("cast-out"), "ending m1 * outcome 4"));
    // K(a) = 0 (it recovered, took or holds the relic again, or never cast it out): the lines of r2
    CHECK(has_line(grid_results("cast-out-115"), "side m1 2 rule 2 lead * want 4 10:1"));
    CHECK(has_line(grid_results("cast-out-112"), "side m1 2 rule 2 lead * want 4 10:1"));
    CHECK(has_line(grid_results("cast-out-free"), "stance m1 * side 2 stance 1 toward 3:3 want 4 10:1 ending 2"));
}

TEST_CASE("P6-09e r3 4 to 13: the engine gives the golden's lines on every grid of round 2") {
    P609E_REQUIRE_INTEGRATED();
    for (const std::string& name : r3_grids()) p609e_grid::check_grid(name);
}

}  // TEST_SUITE
