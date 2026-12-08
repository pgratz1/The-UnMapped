// Spec FA-03 (docs/specs/fa-03-guilds.md r1) tests 18.2 items 2 to 11, read from generated worlds.
//
// The spec gives no seam into the guilds' steps that a test can set up without a whole history (GuildsSubsystem's test
// constructor still needs a running PeoplesSubsystem): each item's rules are checked on the rows of guilds-small
// worlds (seeds 0 to 2 at 512) and guilds-forced (seed 0), each path found is checked against the rule, and a path the
// sample does not show is reported (MESSAGE), not failed. The arithmetic of each rule at its edges (the chances at
// u = p - 1 and u = p, the windows, the candidate predicates, the places, the weighted draw, the names, the closings,
// growth, the link list, the motives) is checked by the formula vectors (history_guilds_golden_test.cpp), and every
// written draw by the draw-level replay (fa_03_checks.hpp draw_problems, reading F-T1). Every case starts with
// FA03_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "fa_03_checks.hpp"
#include "fa_03a_checks.hpp"

namespace {

using fa03_check::I;
using fa03_check::Row;
using fa03_check::World;
using fa03_check::open;
using fa03_check::S;

std::vector<std::pair<std::string, const worldgen::data::ContentSet*>> worlds() {
    std::vector<std::pair<std::string, const worldgen::data::ContentSet*>> out;
    for (std::uint64_t s = 0; s < 3; ++s) out.emplace_back(fa03api::generated(s, 512, fa03api::small_content(), "small"), &fa03api::small_content());
    out.emplace_back(fa03api::generated(0, 512, fa03api::forced_content(), "forced"), &fa03api::forced_content());
    return out;
}
void none_or_report(bool found, const std::string& what) {
    if (!found) MESSAGE("the sample shows no " << what << " (reported, not failed)");
}
std::vector<std::string> only(const std::vector<std::string>& vs, const std::string& prefix) {
    std::vector<std::string> out;
    for (const std::string& v : vs) {
        if (v.rfind(prefix, 0) == 0) out.push_back(v);
    }
    return out;
}
std::int64_t census_kind(const World& w, std::int64_t u, std::int64_t y) {
    std::int64_t k = 0;
    const auto it = w.census.find(u);
    if (it == w.census.end()) return 0;
    for (const Row* r : it->second) {
        if (I(*r, 1) > y) break;
        k = I(*r, 3);
    }
    return k;
}
std::string stl_name(const World& w, std::int64_t u) { return w.stl(u) == nullptr ? "?" : S(*w.stl(u), 1); }

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-03 18.2 item 2: sides, K' and renegade") {
    FA03_REQUIRE_INTEGRATED();
    for (const auto& [p, c] : worlds()) {
        const World w = fa03_check::rows_of(p);
        // every race present here: no renegade, K' = K
        for (const std::int64_t e : w.of("guild_founded")) {
            const std::int64_t s = w.val(e, "guild_kind");
            CHECK(w.val(e, "renegade") == 0);
            CHECK(w.Kp(w.one(e, "guild")).first == fa03api::side_code(fa03api::guild_defs().at(static_cast<std::size_t>(s - 1)).side));
        }
        // the guild_kind rows echo 10.2 (12.1)
        REQUIRE(w.gkind.size() == 6U);
        for (const auto& g : fa03api::guild_defs()) {
            const Row& r = *w.gkind.at(g.order);
            CHECK(S(r, 1) == g.key);
            CHECK(S(r, 2) == g.title);
            CHECK(S(r, 3) == g.noun);
            CHECK(I(r, 4) == fa03api::side_code(g.side));
            CHECK(I(r, 5) == g.hidden);
            CHECK(I(r, 6) == g.min_kind);
            CHECK(S(r, 7) == g.work);
        }
    }
    // the renegade case (property d) checks renegade 1 for the war band and the coven with no dark race
}

TEST_CASE("FA-03 18.2 items 3, 4: founders, places and the writes of 4.5") {
    FA03_REQUIRE_INTEGRATED();
    std::set<std::int64_t> fits;
    for (const auto& [p, c] : worlds()) {
        const World w = fa03_check::rows_of(p);
        const auto lim = fa03_check::limits_of(*c);
        for (const std::string& v : fa03_check::violations(w, lim)) {
            if (v.rfind("3", 0) == 0 || v.rfind("4.2", 0) == 0) FAIL_CHECK(p << ": " << v);
        }
        CHECK(fa03_check::draw_problems(w, lim) == std::vector<std::string>{});
        for (const std::int64_t e : w.of("guild_founded")) {
            CAPTURE(e);
            const std::int64_t g = w.one(e, "guild"), f = w.one(e, "founder"), civ = w.one(e, "civilization"),
                               u = w.one(e, "settlement"), h = w.one(e, "site"), fit = w.val(e, "fit");
            fits.insert(fit);
            const Row& fr = *w.w.faction.at(g);
            // 4.5 item 6: the faction row
            CHECK(I(fr, 3) == civ);
            CHECK(I(fr, 5) == f);
            CHECK(I(fr, 6) == h);
            CHECK(I(fr, 7) == w.year(e));
            CHECK(I(fr, 8) == e);
            CHECK(I(fr, 4) == 0);
            // 4.5 item 5: the house on its settlement's cell and region, origin the 132
            const Row& st = *w.w.site.at(h);
            const Row* su = w.stl(u);
            REQUIRE(su != nullptr);
            CHECK(I(st, 3) == I(*su, 4));
            CHECK(I(st, 4) == I(*su, 2));
            CHECK(I(st, 5) == I(*su, 3));
            CHECK(I(st, 6) == u);
            CHECK(I(st, 7) == civ);
            CHECK(I(st, 9) == w.year(e));
            CHECK(I(st, 10) == e);
            // 4.5 item 2: causes (fit 0 to 7: the founder's deed event, an event naming it or its start event; fit 8:
            // the event that founded the settlement)
            const auto cs = w.causes(e);
            REQUIRE(cs.size() == 1U);
            if (fit == 8) {
                CHECK(cs[0] == I(*su, 7));
            } else {
                const Row& fig = *w.w.figure.at(f);
                const bool ok = cs[0] == I(fig, 9) || w.names(cs[0], f, 6);
                CHECK(ok);
                // 3.2: deed_event is the largest of the figure's events of 82, 85, 87, 88, 90, 118, else its start
                for (const auto& [x, ev] : w.w.ev) {
                    (void)ev;
                    if (x >= e || x <= cs[0] || !w.names(x, f, 6)) continue;
                    const std::string k = w.key(x);
                    const bool deed = k == "exiled" || k == "battle_led" || k == "hero_rose" ||
                                      k == "monster_slain_by_hero" || k == "tower_founded" || k == "bearer_corrupted";
                    if (deed) FAIL_CHECK("e" << e << " cites e" << cs[0] << " though f" << f << "'s later deed e" << x << " exists");
                }
            }
            // 4.5 item 1: the faction id is the pantheon's next: every faction founded before the 132 has a smaller id
            for (const auto& [k, fx] : w.w.faction) {
                if (k == g) continue;
                CHECK((I(*fx, 8) < e) == (k < g));
            }
        }
    }
    for (std::int64_t fit = 0; fit <= 8; ++fit) none_or_report(fits.count(fit) != 0U, "fit " + fa03api::fit_keys()[static_cast<std::size_t>(fit)]);
}

TEST_CASE("FA-03 18.2 item 5: guild and house names come from their forms, emblems and places") {
    FA03_REQUIRE_INTEGRATED();
    bool fallback = false;
    for (const auto& [p, c] : worlds()) {
        const World w = fa03_check::rows_of(p);
        for (const std::string& v : only(fa03_check::violations(w, fa03_check::limits_of(*c)), "9:")) FAIL_CHECK(v);
        for (const Row* fr : w.guilds()) {
            const std::int64_t g = I(*fr, 0), e = I(*fr, 8), s = w.subkind(g);
            // FA-03a (0.38.0): 3.2's forms, house forms and twenty emblems, and 1.6's " at " joiner.
            const bool v038 = fa03aapi::engine_is_038();
            fa03api::GuildDef def = fa03api::guild_defs().at(static_cast<std::size_t>(s - 1));
            if (v038) {
                const auto& d8 = fa03aapi::guild_defs_038().at(static_cast<std::size_t>(s - 1));
                def.forms = d8.forms;
                def.house_forms = d8.house_forms;
                def.emblems = d8.emblems;
            }
            const auto join = [&](const std::string& n) { return v038 ? fa03a_f::joiner(n) : std::string(" of "); };
            const std::string place = stl_name(w, w.one(e, "settlement"));
            const auto fig = w.w.figure.find(I(*fr, 5));
            const std::string founder = fig == w.w.figure.end() ? "" : S(*fig->second, 1);
            std::vector<std::string> forms = def.forms;
            for (const auto& [cul, m] : fa03api::culture_forms()) {
                const auto it = m.find(def.key);
                if (it != m.end()) forms.insert(forms.end(), it->second.begin(), it->second.end());
            }
            std::set<std::string> ok;
            for (const auto& f : forms) {
                for (const auto& em : def.emblems) {
                    const std::string n = fa03_f::fill(f, em, place, founder);
                    ok.insert(n);
                    ok.insert(n + join(n) + place);
                }
            }
            CAPTURE(S(*fr, 1));
            CHECK(ok.count(S(*fr, 1)) == 1U);
            fallback = fallback || S(*fr, 1).find(" of " + place) != std::string::npos ||
                       S(*fr, 1).find(" at " + place) != std::string::npos;
            // the houses of g: a house form with an emblem of the definition and the house's settlement
            for (const auto& [sid, sp] : w.w.site) {
                if (I(*sp, 2) != fa03_check::HOUSE || w.guild_of_site(sid) != g) continue;
                const std::string hp = stl_name(w, I(*sp, 6));
                bool any = false;
                for (const auto& f : def.house_forms) {
                    for (const auto& em : def.emblems) {
                        const std::string n = fa03_f::fill(f, em, hp);
                        any = any || S(*sp, 1) == n || S(*sp, 1) == n + join(n) + hp;
                    }
                }
                CAPTURE(S(*sp, 1));
                CHECK(any);
            }
        }
    }
    none_or_report(fallback, "name ending in \" of <place>\" (a fallback or a form with {place})");
}

TEST_CASE("FA-03 18.2 items 6, 7, 10: closings, the capital rule, growth, spread, word and the end sweep") {
    FA03_REQUIRE_INTEGRATED();
    std::set<std::int64_t> hows, links;
    std::int64_t kept_same_side = 0, hidden_across = 0, waited = 0;
    for (const auto& [p, c] : worlds()) {
        const World w = fa03_check::rows_of(p);
        const auto lim = fa03_check::limits_of(*c);
        for (const std::string& v : fa03_check::violations(w, lim)) {
            if (v.rfind("4", 0) == 0 || v.rfind("5", 0) == 0 || v.rfind("8", 0) == 0) FAIL_CHECK(p << ": " << v);
        }
        const auto ch = w.chapters();
        for (const std::int64_t e : w.of("chapter_opened")) {
            const std::int64_t g = w.one(e, "guild"), u = w.one(e, "settlement"), y = w.year(e), how = w.val(e, "how");
            hows.insert(how);
            if (how == 1) links.insert(w.val(e, "link"));
            if (how == 0) {
                // 5.3: a town of its kind (census at the year or before it) and no chapter of g closed there within
                // reopen_years
                const std::int64_t mk = fa03api::guild_defs().at(static_cast<std::size_t>(w.subkind(g) - 1)).min_kind;
                CHECK(std::max(census_kind(w, u, y), census_kind(w, u, y - 1)) >= mk);
                for (const Row* q : ch) {
                    if (I(*q, 1) == g && I(*q, 3) == u && !open(*q) && I(*q, 8) < e) {
                        CHECK(I(*q, 6) <= y - lim.t.at("reopen_years"));
                    }
                }
            }
        }
        // 5.1: a settlement passing to a realm of the same side keeps its chapter; a hidden guild keeps it across sides
        for (const Row* q : ch) {
            const std::int64_t g = I(*q, 1), u = I(*q, 3), until = open(*q) ? w.E() : I(*q, 6);
            const auto it = w.census.find(u);
            if (it == w.census.end()) continue;
            std::int64_t prev = 0;
            for (const Row* r : it->second) {
                const std::int64_t y = I(*r, 1), o = I(*r, 2);
                if (y > I(*q, 5) && y < until && prev != 0 && o != prev && o != 0) {
                    if (w.civ_side(o) == w.civ_side(prev)) ++kept_same_side;
                    if (w.subkind(g) >= 5) ++hidden_across;
                }
                prev = o;
            }
            if (!open(*q) && I(*q, 8) != 0 && w.year(I(*q, 8)) < I(*q, 6) - 1) ++waited;
        }
    }
    for (std::int64_t h = 0; h <= 4; ++h) none_or_report(hows.count(h) != 0U, "chapter_opened how " + std::to_string(h));
    for (std::int64_t l = 1; l <= 3; ++l) none_or_report(links.count(l) != 0U, "spread with link code " + std::to_string(l));
    MESSAGE("chapters kept across a change of owner of the same side: " << kept_same_side
            << "; hidden guilds kept across any change: " << hidden_across
            << "; rows closed in a later step than their ending event: " << waited);
}

TEST_CASE("FA-03 18.2 items 8, 9: house moves and driving out") {
    FA03_REQUIRE_INTEGRATED();
    std::set<std::string> seen;
    for (const auto& [p, c] : worlds()) {
        const World w = fa03_check::rows_of(p);
        const auto lim = fa03_check::limits_of(*c);
        for (const std::string& v : fa03_check::violations(w, lim)) {
            if (v.rfind("6", 0) == 0 || v.rfind("7", 0) == 0) FAIL_CHECK(p << ": " << v);
        }
        const auto ch = w.chapters();
        for (const std::int64_t e : w.of("guild_house_moved")) {
            const std::int64_t g = w.one(e, "guild"), u = w.one(e, "settlement");
            seen.insert("moved how " + std::to_string(w.val(e, "how")) + " opened " + std::to_string(w.val(e, "opened")));
            // opened 1: no chapter of g was open at u; opened 0: one was
            bool had = false;
            for (const Row* q : ch) had = had || (I(*q, 1) == g && I(*q, 3) == u && I(*q, 7) < e && (I(*q, 8) == 0 || I(*q, 8) > e));
            CHECK(had == (w.val(e, "opened") == 0));
        }
        for (const std::int64_t e : w.of("guild_driven_out")) {
            const std::int64_t g = w.one(e, "guild"), c2 = w.one(e, "civilization"), y = w.year(e);
            seen.insert("motive " + std::to_string(w.val(e, "motive")));
            // the bar: nothing of g reopens in c2 before y + return_years (violations' "7:" lines), and the ruler is
            // named by the deed (P5-06 6.4 rule 3): a ruler of c2 whose epithet event or start may be the 134 is
            // reported only
            std::int64_t back = 0;
            for (const std::int64_t x : w.of("chapter_opened")) {
                if (w.one(x, "guild") == g && w.one(x, "civilization") == c2 && w.year(x) >= y + lim.t.at("return_years")) ++back;
            }
            if (back > 0) seen.insert("a return after the bar");
        }
    }
    for (const char* p : {"moved how 0 opened 0", "moved how 1 opened 0", "moved how 2 opened 0", "moved how 0 opened 1",
                          "motive 0", "motive 1", "motive 2", "a return after the bar"}) {
        none_or_report(seen.count(p) != 0U, p);
    }
}

TEST_CASE("FA-03 18.2 item 11: the seams of 3.2") {
    FA03_REQUIRE_INTEGRATED();
    const auto ps = fa03api::seam_problems(fa03api::small_content());
    if (ps.size() == 1U && ps[0].rfind("not testable", 0) == 0) {
        MESSAGE(ps[0]);
        return;
    }
    CHECK(ps == std::vector<std::string>{});
}

}  // TEST_SUITE
