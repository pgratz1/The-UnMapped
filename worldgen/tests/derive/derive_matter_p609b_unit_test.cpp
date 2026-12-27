// P6-09b the great matter (docs/specs/p6-09b-great-matter.md r2), 23 `worldgen-tests-matter-unit`: the hand fixtures of
// worldgen/tests/data/matter/grids.txt (one grid per kind with its near misses, the order, the ladder and its floor
// test, the lesser matters, the keys, the great dungeons, the hooks, the titles, the places, the score at each cap,
// loc(a) for the six holding states and the seat place) through `matter_candidates` and `derive_matters`.
//
// Each grid's `expect` lines were worked by hand from the spec before the reference ran; the golden holds every result
// line of every grid from the reference. The first three cases need no stage: they hold the hand-worked lines against
// the golden and recompute every candidate's score (6) from its printed terms. The rest run the engine on the grids
// (P609B_REQUIRE_INTEGRATED) and require the golden's lines; a candidate line is compared up to its score, because 16
// gives the candidate seam no more than "every candidate with its score, in the total order" (the heart, the defining
// event and the core set of each candidate are checked through the rows of the matter composed from it).

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include <doctest/doctest.h>

#include "p6_09b_api.hpp"

namespace {

using namespace p609b_f;

std::string all(const std::vector<std::string>& ms) {
    std::string s;
    for (const auto& m : ms) s += "\n  " + m;
    return s;
}
// a `cand` line up to its score
// P6-09e round 2 (L-E43, D-1): the reference's diagnostic lines say what a rule decided and no stored column holds
// them; as the `dark` lines they are left out of the comparison with the engine (the same prefixes as `r3_diagnostic`
// of p6_09e_grid_checks.hpp, which holds them against the stored lines).
bool diagnostic(const std::string& l) {
    for (const char* p : {"dark ", "colead ", "borrow ", "guard ", "bar ", "advocate ", "k6step "}) {
        const std::string q(p);
        if (l.rfind(q, 0) == 0 || l.rfind("no " + q, 0) == 0) return true;
    }
    return false;
}
std::string cut(const std::string& l) {
    if (l.rfind("cand ", 0) != 0 && l.rfind("relaxed cand ", 0) != 0) return l;
    return l.substr(0, l.find(" heart "));
}
void check_grid(const std::string& name) {
    CAPTURE(name);
    const auto gold = grid_results(name);
    REQUIRE_FALSE(gold.empty());
    const bool relaxed = !lines_with(gold, "relaxed cand ").empty();
    const auto got = p609bapi::engine_grid_lines(name, relaxed);
    REQUIRE(got.has_value());
    std::vector<std::string> want;
    for (const std::string& l : gold) {
        if (diagnostic(l)) continue;   // P6-09e 9.6: the DARK step is not stored and the stage does not expose it (F-11); round 2: D-1
        want.push_back(cut(l));
    }
    // the first difference, readable; then the whole
    for (std::size_t k = 0; k < std::min(want.size(), got->size()); ++k) {
        if (want[k] != (*got)[k]) {
            FAIL_CHECK("grid " << name << " line " << k + 1U << ":\n  want " << want[k] << "\n  have " << (*got)[k]);
            break;
        }
    }
    CHECK(got->size() == want.size());
    CHECK(*got == want);
    // the hand-worked lines that are not candidate lines, directly
    Grid rows_only = grid(name);
    std::erase_if(rows_only.expects, [](const std::string& e) {
        return e.rfind("cand ", 0) == 0 || e.rfind("relaxed cand ", 0) == 0 || e.rfind("no cand", 0) == 0 || e.rfind("no relaxed", 0) == 0 ||
               diagnostic(e);
    });
    const auto bad = expect_problems(rows_only, *got);
    CHECK_MESSAGE(bad.empty(), all(bad));
}
void check_grids(const std::vector<std::string>& names) {
    for (const std::string& n : names) check_grid(n);
}
I64 after(const std::vector<std::string>& t, const std::string& word) {
    const auto it = std::find(t.begin(), t.end(), word);
    REQUIRE(it != t.end());
    REQUIRE(it + 1 != t.end());
    return std::stoll(*(it + 1));
}

}  // namespace

TEST_SUITE("matter-unit") {

TEST_CASE("P6-09b 23: every fixture section 23 names is a grid, and the golden holds every grid's lines") {
    std::set<std::string> names;
    for (const Grid& g : grids()) {
        CAPTURE(g.name);
        CHECK(names.insert(g.name).second);
        const auto n = tokens(golden_value("grid " + g.name + " lines "));
        REQUIRE(n.size() == 1U);
        CHECK(static_cast<I64>(grid_results(g.name).size()) == std::stoll(n[0]));
        CHECK_FALSE(lines_with(grid_results(g.name), "counts ").empty());
    }
    for (const char* n : {"k01-horror-awake", "k02-horror-sealed", "k03-dark-relic", "k04-hoard-regalia", "k05-scourge", "k06-last-refuge",
                          "k07-fallen-realm", "k08-long-war", "k09-dominion", "k09-bearer-118", "k09-bearer-117", "k09-bearer-before",
                          "choice-floor-next", "choice-floor-widen", "choice-floor-blight", "k10-hidden-faith", "k11-blighted-land", "k12-great-delve",
                          "k13-elder-seat", "order-ties", "ladder-1", "ladder-2", "ladder-4", "ladder-floor-places", "ladder-floor-regions",
                          "ladder-floor-actors", "ladder-floor-keys", "ladder-floor-events", "ladder-floor-next", "ladder-floor-delve",
                          "ladder-floor-widen-realms", "ladder-floor-widen-regions", "ladder-floor-thin", "lesser", "lesser-off",
                          "unredressed-off", "keys", "keys-floor", "keys-short", "great", "hooks", "titles-all", "titles-skip", "titles-wrap",
                          "titles-fallback", "places", "loc", "score-caps"}) {
        CHECK_MESSAGE(names.count(n) == 1U, n);   // `ladder-3` is the grid k12-great-delve; `titles` and `ladder-floor` are families
    }
}

TEST_CASE("P6-09b 23: every hand-worked expect line of the grids is one of the golden's result lines") {
    I64 expects = 0;
    for (const Grid& g : grids()) {
        CAPTURE(g.name);
        CHECK_MESSAGE(!g.expects.empty(), "grid " << g.name << " has no expect line");
        const auto bad = expect_problems(g, grid_results(g.name));
        CHECK_MESSAGE(bad.empty(), all(bad));
        expects += static_cast<I64>(g.expects.size());
    }
    CHECK(expects >= 200);
    // every kind is the great matter of some grid, every ladder step and every tie of 11 and 12 occurs
    std::set<I64> kinds_seen, floors, dungeon_ties, hook_ties, key_classes, place_roles, place_forms, actor_roles, states;
    for (const Grid& g : grids()) {
        for (const std::string& l : grid_results(g.name)) {
            const auto t = tokens(l);
            if (t[0] == "matter" && t[1] == "m1") kinds_seen.insert(after(t, "kind")), floors.insert(after(t, "floor"));
            if (t[0] == "matter") states.insert(after(t, "state"));
            if (t[0] == "dungeon") dungeon_ties.insert(after(t, "tie"));
            if (t[0] == "hook") hook_ties.insert(after(t, "tie"));
            if (t[0] == "key") key_classes.insert(after(t, "class"));
            if (t[0] == "place") place_roles.insert(after(t, "role")), place_forms.insert(after(t, "form"));
            if (t[0] == "actor") actor_roles.insert(after(t, "role"));
        }
    }
    // P6-09e: grids.txt's `base` switches K14 and K15 off, so the thirteen kinds of 09b are the great matters here; the
    // sides add actor roles 10 to 14 and the place role 8, so the roles are required as subsets
    const auto holds = [](const std::set<I64>& have, const std::set<I64>& need) {
        return std::includes(have.begin(), have.end(), need.begin(), need.end());
    };
    CHECK(kinds_seen.size() >= 13U);
    CHECK(floors == std::set<I64>{0, 1, 2, 3, 4});
    CHECK(states == std::set<I64>{1, 2, 3});
    CHECK(dungeon_ties == std::set<I64>{0, 1, 2, 3, 4, 5});
    CHECK(hook_ties == std::set<I64>{1, 2, 3});
    CHECK(key_classes == std::set<I64>{1, 2, 3});
    CHECK(holds(place_roles, std::set<I64>{1, 2, 3, 4, 5, 6, 7}));
    CHECK(place_forms == std::set<I64>{1, 2, 3, 4});
    CHECK(holds(actor_roles, std::set<I64>{1, 2, 3, 4, 5, 6, 7, 8, 9}));
}

TEST_CASE("P6-09b 6: every candidate line of the golden has the score of its printed terms, and the lines are in the total order") {
    I64 n = 0;
    std::set<std::string> capped;
    for (const Grid& g : grids()) {
        CAPTURE(g.name);
        // P6-09e 5: the two new terms, from the `candx` line of the same candidate (absent: 0, 0 with the caps at 0)
        std::map<std::string, std::pair<I64, I64>> extra;
        for (const std::string& l : lines_with(grid_results(g.name), "candx ", true)) {
            const auto t = tokens(l);   // k<kind> <type>:<id> dead <n_d> age <age>
            REQUIRE(t.size() == 6U);
            extra[t[0] + " " + t[1]] = {std::stoll(t[3]), std::stoll(t[5])};
        }
        for (const char* prefix : {"cand ", "relaxed cand "}) {
            std::vector<std::tuple<I64, I64, I64, I64>> order;
            for (const std::string& l : lines_with(grid_results(g.name), prefix, true)) {
                CAPTURE(l);
                const auto t = tokens(l);   // k<kind> <type>:<id> state <s> score <S> heart <h> e<event> B <b> n <a>/<b>/<c>/<d> core ...
                REQUIRE(t.size() >= 13U);
                const int kind_no = std::stoi(t[0].substr(1));
                const auto subj = split(t[1], ':');
                const auto terms = split(t.at(static_cast<std::size_t>(std::find(t.begin(), t.end(), std::string("n")) - t.begin()) + 1U), '/');
                REQUIRE(terms.size() == 4U);
                const I64 S = after(t, "score"), B = after(t, "B");
                const I64 ne = std::stoll(terms[0]), nr = std::stoll(terms[1]), nu = std::stoll(terms[2]), span = std::stoll(terms[3]);
                const Tuning& u = g.tuning;
                const auto x = extra.find(t[0] + " " + t[1]);
                const bool known = x != extra.end();
                if (!known) REQUIRE_MESSAGE((u.at("deaths_cap") == 0 && u.at("recent_cap") == 0), "no candx line for a candidate whose new terms count");
                const I64 dead = known ? x->second.first : 0, age = known ? x->second.second : 0;
                const I64 want = g.data.at(kind_no).base + std::min(u.at("events_cap"), u.at("events_w") * ne) +
                                 std::min(u.at("realms_cap"), u.at("realms_w") * nr) + std::min(u.at("ruins_cap"), u.at("ruins_w") * nu) +
                                 span * u.at("span_cap") / std::max<I64>(1, g.end) + std::min(u.at("deaths_cap"), dead / u.at("deaths_div")) +
                                 u.at("recent_cap") * std::max<I64>(0, u.at("recent_window_years") - age) / u.at("recent_window_years") +
                                 std::min(u.at("bonus_cap"), B);
                CHECK(S == want);
                if (u.at("events_w") * ne > u.at("events_cap")) capped.insert("events");
                if (u.at("realms_w") * nr > u.at("realms_cap")) capped.insert("realms");
                if (u.at("ruins_w") * nu > u.at("ruins_cap")) capped.insert("ruins");
                if (B > u.at("bonus_cap")) capped.insert("bonus");
                order.emplace_back(-S, kind_no, std::stoll(subj.at(0)), std::stoll(subj.at(1)));
                ++n;
            }
            CHECK(std::is_sorted(order.begin(), order.end()));
            CHECK(std::adjacent_find(order.begin(), order.end()) == order.end());
        }
    }
    CHECK(n >= 60);
    CHECK(capped == std::set<std::string>{"bonus", "events", "realms", "ruins"});   // each cap of 6 is reached by some grid
}

TEST_CASE("P6-09b 5 K1 to K6: one grid per kind with its near misses") {
    P609B_REQUIRE_INTEGRATED();
    check_grids({"base", "k01-horror-awake", "k02-horror-sealed", "k03-dark-relic", "k04-hoard-regalia", "k05-scourge", "k05-maimed",
                 "k06-last-refuge"});
}

TEST_CASE("P6-09b 5 K7 to K13: one grid per kind with its near misses") {
    P609B_REQUIRE_INTEGRATED();
    check_grids({"k07-fallen-realm", "k08-long-war", "k09-dominion", "k09-one-vassal", "k09-rebelled", "k10-hidden-faith", "k10-sanctum",
                 "k11-blighted-land", "k11-dead", "k12-great-delve", "k13-elder-seat"});
}

TEST_CASE("P6-09b 6, 7.1: the score at each cap and the total order on ties") {
    P609B_REQUIRE_INTEGRATED();
    check_grids({"score-caps", "order-ties"});
}

TEST_CASE("P6-09b 7.2: the ladder's four steps") {
    P609B_REQUIRE_INTEGRATED();
    check_grids({"ladder-1", "ladder-2", "k12-great-delve", "ladder-4"});
}

TEST_CASE("P6-09b 7.2: the floor test passes over a leader that fails one count, and the widening of an elder seat") {
    P609B_REQUIRE_INTEGRATED();
    check_grids({"lf-base", "ladder-floor-places", "ladder-floor-regions", "ladder-floor-actors", "ladder-floor-keys", "ladder-floor-events",
                 "ladder-floor-next", "ladder-floor-delve", "ladder-floor-widen-realms", "ladder-floor-widen-regions", "ladder-floor-thin"});
}

TEST_CASE("P6-09b 7.3, 4.3: lesser matters, lesser_max 0 and allow_unredressed 0") {
    P609B_REQUIRE_INTEGRATED();
    check_grids({"lesser", "lesser-off", "unredressed-off"});
}

TEST_CASE("P6-09b L-B2, L-B3: K9's bearer by a 118 or a 117 in the ruler's time; the floor test on the regular choice") {
    P609B_REQUIRE_INTEGRATED();
    check_grids({"k09-bearer-118", "k09-bearer-117", "k09-bearer-before", "choice-floor-next", "choice-floor-widen", "choice-floor-blight"});
}

TEST_CASE("P6-09b 4.7, 4.8, 8, 9: loc(a) for the six holding states, the seat place and the places of each role and form") {
    P609B_REQUIRE_INTEGRATED();
    check_grids({"loc", "places"});
}

TEST_CASE("P6-09b 10.2: bound, great and floor keys, their spreading, and keys_short") {
    P609B_REQUIRE_INTEGRATED();
    check_grids({"keys", "keys-floor", "keys-short"});
}

TEST_CASE("P6-09b 11, 12: each tie of a great dungeon and of a hook") {
    P609B_REQUIRE_INTEGRATED();
    check_grids({"great", "hooks"});
}

TEST_CASE("P6-09b 10.4: titles: every placeholder, a skipped form, the wrap of the index, the 96-byte limit and the fallback") {
    P609B_REQUIRE_INTEGRATED();
    check_grids({"titles-all", "titles-skip", "titles-wrap", "titles-fallback"});
}

TEST_CASE("P6-09b 23: no grid is left out of the cases above; two runs of a grid give the same lines") {
    P609B_REQUIRE_INTEGRATED();
    for (const Grid& g : grids()) {
        const bool relaxed = !lines_with(grid_results(g.name), "relaxed cand ").empty();
        const auto a = p609bapi::engine_grid_lines(g.name, relaxed), b = p609bapi::engine_grid_lines(g.name, relaxed);
        REQUIRE(a.has_value());
        CHECK(*a == *b);
        check_grid(g.name);
    }
}

}  // TEST_SUITE
