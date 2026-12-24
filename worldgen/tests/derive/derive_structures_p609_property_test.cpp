// P6-09 site plans (docs/specs/p6-09-site-plans.md r2), 27.1 `worldgen-tests-structures-property-a`: shipped seeds 0 to 4
// at 512 meet the invariants of 25 by an independent scan of the rows (coverage, levels, no overlap, reachability,
// outlines, the passable way to every item, guards as cut vertices with burrows, item coverage from the earlier tables,
// built floors tiled, burrow ends), both readers accept them (ST0 to ST14), the floor SS11 of 26 holds for the poorest of
// them, and two runs and threads 1 and 4 give the same bytes. Seeds 5 to 9 and the fixtures: the -b file.
//
// Runs now: the scan on the reference's own rows cannot run in C++ (the rows are the engine's), so every case needs
// generator 0.59.0 but the last, which checks the golden's floor lines.

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_09_property_common.hpp"

using namespace p609prop;

TEST_SUITE("derive") {

TEST_CASE("P6-09 25, 26 SS1, SS11: shipped seeds 0 to 4 at 512 meet the invariants, the readers and the floor") {
    P609_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const std::string name = "structures-small-" + std::to_string(seed) + "-512";
        check_world(p609api::generated(seed, 512, p609api::structures_content("structures-small"), name), shipped_tuning(), name, true);
    }
}

TEST_CASE("P6-09 25 invariant 5: no item lies in or behind a collapsed room, in ruined structures most of all") {
    P609_REQUIRE_INTEGRATED();
    using namespace col;
    I64 ruined_items = 0;
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const std::string name = "structures-small-" + std::to_string(seed) + "-512";
        const World w = load_world(p609api::generated(seed, 512, p609api::structures_content("structures-small"), name));
        std::map<std::pair<I64, I64>, const IRow*> room;
        std::map<I64, I64> decay;
        for (const IRow& r : w.rooms) room[{r[0], r[R_SEQ]}] = &r;
        for (const IRow& s : w.st) decay[s[S_ID]] = s[S_DECAY];
        for (const IRow& it : w.items) {
            const auto r = room.find({it[0], it[2]});
            REQUIRE(r != room.end());
            CHECK((*r->second)[R_STATE] != 2);
            ruined_items += decay[it[0]] >= 2 ? 1 : 0;
        }
        // every link at a collapsed room is collapsed, and with decay below 2 every room is intact (12.3)
        for (const IRow& l : w.links) {
            for (const I64 e : {l[L_A], l[L_B]}) {
                const auto r = room.find({l[0], e});
                if (e != 0 && r != room.end() && (*r->second)[R_STATE] == 2) CHECK(l[L_STATE] == 3);
            }
        }
        for (const IRow& r : w.rooms) {
            // P6-09d H6, 9.1 (r3): with hold_wear 2 (shipped) a hold's plan room may be damaged, and a plan lot row or
            // gallery (roles 6 and 16) may be collapsed; a plan hall never is
            if (decay[r[0]] < 2) CHECK(r[R_STATE] == 0);
            if (r[R_PART] > 0 && r[R_STATE] == 2) CHECK((r[R_ROLE] == 6 || r[R_ROLE] == 16));
        }
    }
    CHECK(ruined_items > 0);   // the invariant was exercised
}

TEST_CASE("P6-09 25 invariant 11: two runs and threads 1 and 4 give the same bytes") {
    P609_REQUIRE_INTEGRATED();
    const std::string a = p609api::generated(2, 512, p609api::shipped(), "shipped-2-512");
    same_bytes(a, p609api::generated(2, 512, p609api::shipped(), "shipped-2-512-threads4", 4));
    same_bytes(a, p609api::generated(2, 512, p609api::shipped(), "shipped-2-512-again"));
}

TEST_CASE("P6-09 26 SS11: the golden's floor lines; the reference's poorest world still has its great dungeon") {
    // runs now: the lines are the reference's measurement on 0.58.0 worlds (the stage reads earlier tables only)
    std::size_t n = 0;
    for (const std::string& l : golden_with("case ")) {
        const auto w = words(l);
        if (w.size() != 15U || w[2] != "floor") continue;
        ++n;
        CAPTURE(l);
        std::map<std::string, I64> f;
        for (std::size_t i = 3; i + 1 < w.size(); i += 2) f[w[i]] = std::stoll(w[i + 1]);
        const bool deep = w[1].find("structures-deep") == 0;   // floor_great 0: no great dungeon
        CHECK(f.at("great_rooms") >= (deep ? 0 : 12));   // every golden world has a fit candidate (the greatrule case below)
        CHECK(f.at("structures") >= 10);
        CHECK(f.at("types") >= 5);
        CHECK(f.at("families") >= 3);
        CHECK(f.at("levels") >= 3);
        CHECK(f.at("vault_items") >= 1);
    }
    CHECK(n == 9U);
}

TEST_CASE("P6-09 9.5, rulings R2-1, R3-1 and R4-2: the first great dungeon is the first fit candidate of its pass, or the largest when none is fit; further ones are the next worthy and fit (the golden's greatrule lines)") {
    // runs now: the reference's choice on its nine world cases and the hand grids. The pass is the worthy candidates
    // when there is one, else all of them (R3-1); `tried` holds the candidates of the pass in the order of 9.5 up to the
    // first that stores at least great_min rooms that are not collapsed when built with great = 1. R4-2: with a worthy
    // pass the trials go on over the remaining worthy candidates until great_count fit ones are chosen or none is left.
    std::map<std::string, I64> need;   // great_min by line name: the shipped 12 but where a fixture or grid says otherwise
    need["great_none_fit"] = 64;
    need["great_none_worthy_none_fit"] = 40;
    need["great_worthy_none_fit"] = 30;
    need["great_worthy_min_0"] = 0;
    need["great_count_min_0"] = 0;
    std::map<std::string, I64> count;   // great_count by line name: the shipped 3 but where a grid says otherwise
    count["great_rank_0"] = 1;
    count["great_rank_1"] = 1;
    count["great_count_1"] = 1;
    count["great_count_8"] = 8;
    I64 cases = 0, second_fit = 0, none_fit = 0, worthy_pass = 0, all_pass = 0, skipped_unworthy_first = 0, untried = 0;
    std::map<std::size_t, I64> worlds_by_greats;   // the world cases by their number of great dungeons
    for (const GreatRule& g : great_rules()) {
        CAPTURE(g.kind);
        CAPTURE(g.name);
        const I64 great_min = need.count(g.name) ? need.at(g.name) : shipped_tuning().at("great_min");
        const std::size_t most = static_cast<std::size_t>(count.count(g.name) ? count.at(g.name) : shipped_tuning().at("great_count"));
        cases += g.kind == "case" ? 1 : 0;
        if (g.kind == "case") ++worlds_by_greats[g.all().size()];
        CHECK(g.all().size() <= most);
        if (g.candidates.empty()) {   // no candidate, or floor_great 0 (structures-deep): no great dungeon
            CHECK(g.chosen == 0);
            CHECK(g.tried.empty());
            continue;
        }
        // R3-1: the worthy candidates are candidates, in the candidates' order
        {
            std::size_t at = 0;
            for (const I64 id : g.worthy) {
                while (at < g.candidates.size() && g.candidates[at] != id) ++at;
                CHECK(at < g.candidates.size());
            }
        }
        const std::vector<I64>& pass = g.pass();
        worthy_pass += g.worthy.empty() ? 0 : 1;
        all_pass += g.worthy.empty() ? 1 : 0;
        skipped_unworthy_first += (!g.worthy.empty() && g.worthy.front() != g.candidates.front()) ? 1 : 0;
        CHECK(std::find(pass.begin(), pass.end(), g.chosen) != pass.end());   // a worthy candidate beats every unworthy one
        // R4-2: further great dungeons only from a worthy pass; an unworthy candidate is never one
        const std::size_t most_here = g.worthy.empty() ? 1U : most;
        for (const I64 id : g.also) CHECK(std::find(g.worthy.begin(), g.worthy.end(), id) != g.worthy.end());
        if (great_min == 0) {   // no trial, every candidate fit: the first candidates of the pass, great_count of a worthy pass
            CHECK(g.tried.empty());
            CHECK(g.chosen == pass.front());
            CHECK(g.all() == std::vector<I64>(pass.begin(), pass.begin() + static_cast<std::ptrdiff_t>(std::min(most_here, pass.size()))));
            ++untried;
            continue;
        }
        REQUIRE(!g.tried.empty());
        REQUIRE(g.tried.size() <= pass.size());
        for (std::size_t k = 0; k < g.tried.size(); ++k) CHECK(g.tried[k].first == pass[k]);   // tried in the pass's order; no other candidate is tried
        std::vector<I64> fit;   // the fit ones among the tried, in the order tried
        for (const std::pair<I64, I64>& tr : g.tried) {
            if (tr.second >= great_min) fit.push_back(tr.first);
        }
        if (!fit.empty()) {   // the first fit candidate, and after it every further fit one up to the count
            CHECK(g.chosen == fit.front());
            CHECK(g.stored == g.tried_rooms(g.chosen));   // built again for the world, it stores what its trial stored
            CHECK(g.all() == fit);                        // none that is worthy and fit is passed over, and no other is chosen
            CHECK(fit.size() <= most_here);
            // the trials stop at the fit candidate that fills the count, and otherwise run to the end of the pass
            if (fit.size() == most_here) {
                CHECK(g.tried.back().first == fit.back());
            } else {
                CHECK(g.tried.size() == pass.size());
            }
            second_fit += g.tried.front().first != fit.front() ? 1 : 0;
        } else {   // none fit: all of the pass were tried; the most rooms, the earlier on a tie; no further one (no fallback)
            CHECK(g.also.empty());
            CHECK(g.tried.size() == pass.size());
            I64 best_id = 0, best = -1;
            for (const std::pair<I64, I64>& tr : g.tried) {
                if (tr.second > best) {
                    best = tr.second;
                    best_id = tr.first;
                }
            }
            CHECK(g.chosen == best_id);
            CHECK(g.stored == best);
            ++none_fit;
        }
    }
    CHECK(cases == 9);
    // R4-2 on the golden's world cases: structures-deep has none (floor_great 0), structures-small-3 one, three have
    // two and four have three
    CHECK(worlds_by_greats[0] == 1);
    CHECK(worlds_by_greats[1] == 1);
    CHECK(worlds_by_greats[2] == 3);
    CHECK(worlds_by_greats[3] == 4);
    CHECK(second_fit >= 1);   // the hand grid great_second_fit
    CHECK(none_fit >= 3);     // the hand grids great_none_fit, great_none_worthy_none_fit and great_worthy_none_fit
    CHECK(worthy_pass >= 1);
    CHECK(all_pass >= 2);                 // great_none_worthy and great_none_worthy_none_fit
    // L-28: with great_rank 1 (R4-1) the worthy tomb of great_worthy_none_fit is the first candidate, so three grids are left
    CHECK(skipped_unworthy_first >= 3);   // great_worthy_beats_large, great_worthy_disused, great_worthy_min_0
    CHECK(untried == 2);                  // great_worthy_min_0 and great_count_min_0
    // R3-2: the two rank grids hold the same two candidates in opposite orders and choose the first of each
    std::map<std::string, GreatRule> by;
    for (const GreatRule& g : great_rules()) {
        if (g.kind == "grid") by[g.name] = g;
    }
    REQUIRE(by.count("great_rank_0") == 1U);
    REQUIRE(by.count("great_rank_1") == 1U);
    CHECK(by["great_rank_0"].candidates == std::vector<I64>{1, 2});
    CHECK(by["great_rank_1"].candidates == std::vector<I64>{2, 1});
    CHECK(by["great_rank_0"].chosen == 1);
    CHECK(by["great_rank_1"].chosen == 2);
}

TEST_CASE("P6-09 9.3, ruling R2-2: every main level of a major catacomb with at least T_c plain tombs has a burial chamber") {
    P609_REQUIRE_INTEGRATED();
    using namespace col;
    I64 catacombs = 0;
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const std::string name = "structures-small-" + std::to_string(seed) + "-512";
        const World w = load_world(p609api::generated(seed, 512, p609api::structures_content("structures-small"), name));
        for (const std::string& p : invariants(w, shipped_tuning())) CHECK_MESSAGE(p.rfind("R2-2: ", 0) != 0, name << ": " << p);
        for (const IRow& s : w.st) catacombs += s[S_CATACOMB];
    }
    // structures-deep has catacomb_tombs 2, so its world holds major catacombs whatever the shipped thresholds give above
    const World deep = load_world(p609api::generated(0, 512, p609api::structures_content("structures-deep"), "structures-deep-0-512"));
    for (const std::string& p : invariants(deep, fixture_tuning("structures-deep"))) CHECK_MESSAGE(p.rfind("R2-2: ", 0) != 0, p);
    for (const IRow& s : deep.st) catacombs += s[S_CATACOMB];
    CHECK(catacombs > 0);   // the rule was exercised
}

TEST_CASE("P6-09 9.5, ruling R2-1: the great dungeon has at least great_min rooms that are not collapsed, or no candidate has") {
    P609_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const std::string name = "structures-small-" + std::to_string(seed) + "-512";
        const std::string path = p609api::generated(seed, 512, p609api::structures_content("structures-small"), name);
        const World w = load_world(path);
        CAPTURE(name);
        CHECK(w.meta_int("structures.great_min") == shipped_tuning().at("great_min"));
        check_great_rule(w, shipped_tuning(), name);   // the reference's choice and its count of rooms
        if (w.meta_int("structures.great") != 0 && great_uncollapsed(w) < shipped_tuning().at("great_min")) {
            // below the floor: allowed only when no candidate is fit, which the reader's recomputation of the choice proves
            CHECK(p609api::verify_problem(path).empty());
            MESSAGE(name << ": no candidate of the great dungeon is fit; the largest stores " << great_uncollapsed(w) << " rooms");
        }
    }
}

}  // TEST_SUITE
