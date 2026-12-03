// Spec FA-02 (docs/specs/fa-02-faiths.md r2) tests 17.2 items 2 to 8, 11 and 13, read from generated worlds.
//
// The spec gives no seam into the pantheon's steps (a test that needs one is written against the world file, as the
// brief asks): each item's paths are looked for in the rows of faiths-small worlds (seeds 0 to 4 at 512) and of the
// variants the item names (spread_step_max 1 and 3, vassal_faith 0, faiths-forced), and each path found is checked
// against the rule; a path the sample does not show is reported (MESSAGE), not failed. The arithmetic of each rule
// (the chances at u = p - 1 and u = p, the factor chain, the town order, the link list) is checked by the formula
// vectors (history_faiths_golden_test.cpp) and the full step-by-step decisions by the reference's replay
// (fa_02_faiths_reference.py check-world --replay), which must equal the engine table for table. Every case starts
// with FA02_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "fa_02_checks.hpp"
#include "worldgen/inspect/history_browser.hpp"

namespace {

using fa02_check::I;
using fa02_check::Row;
using fa02_check::World;
using fa02_check::open;
using fa02_check::S;

struct Sample {
    std::string tag;
    const worldgen::data::ContentSet* content;
    std::vector<std::string> paths;
};
const worldgen::data::ContentSet& step1() {
    static const auto c = fa02api::small_with({{"spread_step_max", p503api::V(1)}});
    return c;
}
const worldgen::data::ContentSet& novassal() {
    static const auto c = fa02api::small_with({{"vassal_faith", p503api::V(0)}});
    return c;
}
std::vector<std::string> worlds(const worldgen::data::ContentSet& c, const std::string& tag, std::uint64_t n = 5) {
    std::vector<std::string> out;
    for (std::uint64_t s = 0; s < n; ++s) out.push_back(fa02api::generated(s, 512, c, tag));
    return out;
}
void none_or_report(bool found, const std::string& what) {
    if (!found) MESSAGE("the sample shows no " << what << " (reported, not failed)");
}
bool cites_kind(const World& w, std::int64_t e, const std::string& k) {
    for (const std::int64_t x : w.causes(e)) {
        if (w.key(x) == k) return true;
    }
    return false;
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-02 17.2 item 2: spread (links, snapshot, spread_step_max, the return bar, causes)") {
    FA02_REQUIRE_INTEGRATED();
    bool vassal_cause = false, many = false;
    for (const std::string& p : worlds(fa02api::small_content(), "small")) {
        const World w = fa02_check::rows_of(p);
        const auto lim = fa02_check::limits_of(fa02api::small_content());
        for (const std::string& v : fa02_check::violations(w, lim)) {
            if (v.rfind("5:", 0) == 0) FAIL_CHECK(p << ": " << v);
        }
        std::map<std::pair<std::int64_t, std::int64_t>, int> per;
        for (const std::int64_t e : w.of("cult_spread")) {
            vassal_cause = vassal_cause || cites_kind(w, e, "vassal_submitted");
            many = many || ++per[{w.one(e, "faction"), w.year(e)}] > 1;
            // causes: k's cult_founded and the link's event, ascending and distinct
            const auto cs = w.causes(e);
            CHECK(std::set<std::int64_t>(cs.begin(), cs.end()).size() == cs.size());
            CHECK(cites_kind(w, e, "cult_founded"));
        }
    }
    none_or_report(vassal_cause, "spread along a vassal link (a 106 citing a 121)");
    none_or_report(many, "faction spreading twice in one step with spread_step_max 3");
    for (const std::string& p : worlds(step1(), "step1", 3)) {
        const World w = fa02_check::rows_of(p);
        std::map<std::pair<std::int64_t, std::int64_t>, int> per;
        for (const std::int64_t e : w.of("cult_spread")) CHECK(++per[{w.one(e, "faction"), w.year(e)}] <= 1);
    }
    for (const std::string& p : worlds(novassal(), "novassal", 3)) {   // vassal_faith 0: no vassal link
        const World w = fa02_check::rows_of(p);
        for (const std::int64_t e : w.of("cult_spread")) CHECK_FALSE(cites_kind(w, e, "vassal_submitted"));
        for (const std::int64_t e : w.of("faith_changed")) CHECK(w.val(e, "overlord") == 0);
    }
}

TEST_CASE("FA-02 17.2 items 3 and 4: adoption and faith change") {
    FA02_REQUIRE_INTEGRATED();
    bool lean = false, temple_new = false, temple_kept = false, back = false, ov1 = false, forsake = false;
    for (const std::string& p : worlds(fa02api::small_content(), "small")) {
        const World w = fa02_check::rows_of(p);
        CHECK(fa02_check::reader_problems(w) == std::vector<std::string>{});
        for (const std::string& v : fa02_check::violations(w, fa02_check::limits_of(fa02api::small_content()))) {
            if (v.rfind("4:", 0) == 0 || v.rfind("2:", 0) == 0) FAIL_CHECK(p << ": " << v);
        }
        for (const auto& [k, x] : fa02_check::stats(w)) {
            if (k == "faiths_adopted_overlord" && x > 0) lean = true;
        }
        std::map<std::int64_t, std::set<std::int64_t>> former;   // civ -> its former faiths
        for (const std::int64_t e : w.of("faith_changed")) {
            const std::int64_t c = w.one(e, "civilization"), k = w.one(e, "faction"), F = w.one(e, "former");
            const std::int64_t s = w.one(e, "site");
            CHECK(w.val(e, "telling") == fa02_f::telling_changed(c, k));
            CHECK(w.one(e, "former_god") == w.faction_god(F));
            CHECK(w.one(e, "god") == w.faction_god(k));
            if (s != 0) {   // a new temple of k at the capital (the event's settlement)
                temple_new = true;
                const Row& site = *w.w.site.at(s);
                CHECK(I(site, 2) == fa02_check::TEMPLE);
                CHECK(I(site, 10) == e);
                CHECK(I(site, 6) == w.w.ev.at(e).settlement);
                CHECK(I(site, 7) == c);
            } else {   // the capital had an open temple
                temple_kept = true;
                bool had = false;
                for (const auto& [sid, sp] : w.w.site) {
                    had = had || (I(*sp, 2) == fa02_check::TEMPLE && I(*sp, 6) == w.w.ev.at(e).settlement &&
                                  I(*sp, 10) < e && (p508_check::null_at(*sp, 11) || I(*sp, 11) >= w.year(e)));
                }
                CHECK(had);
            }
            // the old faith's cult_in stays open past the change
            bool kept = false;
            for (const Row* q : w.rows("cult_in")) kept = kept || (I(*q, 1) == F && I(*q, 3) == c && fa02_check::in_force_event(*q, e + 1));
            CHECK(kept);
            if (former[c].count(k) != 0U) back = true;
            former[c].insert(F);
            ov1 = ov1 || w.val(e, "overlord") == 1;
            // forsake_points: a later wrathful act of the former god on c citing the change
            for (const char* act : {"divine_curse", "divine_monster", "divine_mark"}) {
                for (const std::int64_t a : w.of(act)) {
                    if (a > e && w.one(a, "actor") == w.faction_god(F) && w.one(a, "civilization") == c && w.cites(a, e)) {
                        forsake = true;
                    }
                }
            }
        }
    }
    none_or_report(lean, "adoption of the overlord's faith (faiths_adopted_overlord)");
    none_or_report(temple_new, "change with a new temple at the capital");
    none_or_report(temple_kept, "change at a capital with a temple");
    none_or_report(back, "change back to a former faith");
    none_or_report(ov1, "change with overlord 1");
    none_or_report(forsake, "wrathful act citing a faith_changed (forsake_points)");
}

TEST_CASE("FA-02 17.2 items 5 and 6: going under and the endings of hidden presence") {
    FA02_REQUIRE_INTEGRATED();
    bool deed = false, sanctum_kept = false, by_ruin = false, by_open = false, by_end = false, temple_first = false;
    for (const std::string& p : worlds(fa02api::small_content(), "small")) {
        const World w = fa02_check::rows_of(p);
        for (const std::string& v : fa02_check::violations(w, fa02_check::limits_of(fa02api::small_content()))) {
            if (v[0] == '1' || v[0] == '3' || v[0] == '7') FAIL_CHECK(p << ": " << v);
        }
        for (const std::int64_t e2 : w.of("cult_hidden")) {
            const std::int64_t e = w.causes(e2).at(0);
            deed = deed || cites_kind(w, e, "artifact_corrupted");
            CHECK(w.val(e2, "telling") == fa02_f::telling_hidden(w.one(e2, "faction"), w.one(e2, "settlement")));
            const auto f = w.w.faction.at(w.one(e2, "faction"));
            if (I(*f, 12) == fa02_check::HIDDEN) sanctum_kept = true;
            for (const auto& [sid, sp] : w.w.site) {   // the first town is a temple town of k ended with e, when any
                if (I(*sp, 2) == fa02_check::TEMPLE && I(*sp, 12) == e && I(*sp, 6) == w.one(e2, "settlement")) {
                    temple_first = true;
                }
            }
        }
        for (const Row* q : w.rows("hidden_in")) {
            if (open(*q)) continue;
            const std::string k = w.key(I(*q, 8));
            const auto st = w.w.stl.find(I(*q, 3));
            const auto f = w.w.faction.find(I(*q, 1));
            if (st != w.w.stl.end() && I(*st->second, 13) == I(*q, 8)) by_ruin = true;
            else if (f != w.w.faction.end() && I(*f->second, 10) == I(*q, 8)) by_end = true;
            else if (k != "cult_uncovered") by_open = true;
        }
    }
    none_or_report(deed, "going under after a dark deed's suppression (P5-11b deed 5)");
    none_or_report(sanctum_kept, "following at its sanctum going under");
    none_or_report(temple_first, "temple town taken first");
    none_or_report(by_ruin, "hidden presence ended by its town's ruin");
    none_or_report(by_open, "hidden presence ended by open worship");
    none_or_report(by_end, "hidden presence ended with its following");
}

TEST_CASE("FA-02 17.2 item 7 (r2): uncovering and refuges") {
    FA02_REQUIRE_INTEGRATED();
    std::map<std::int64_t, int> refuge;
    bool wrath = false, ended_refuge = false;
    for (const std::string& p : worlds(fa02api::forced_content(), "forced", 3)) {
        const World w = fa02_check::rows_of(p);
        CHECK(fa02_check::reader_problems(w) == std::vector<std::string>{});
        for (const std::string& v : fa02_check::violations(w, fa02_check::limits_of(fa02api::forced_content()))) {
            if (v.rfind("6:", 0) == 0 || v.rfind("7:", 0) == 0) FAIL_CHECK(p << ": " << v);
        }
        for (const std::int64_t e : w.of("cult_uncovered")) {
            ++refuge[w.val(e, "refuge")];
            CHECK(w.val(e, "telling") == fa02_f::telling_uncovered(w.one(e, "settlement"), w.one(e, "civilization")));
            CHECK(w.w.ev.at(e).region == I(*w.w.stl.at(w.one(e, "settlement")), 4));
            for (const char* act : {"divine_curse", "divine_monster", "divine_mark"}) {
                for (const std::int64_t a : w.of(act)) {
                    if (w.cites(a, e)) {   // 15 item 6 (r2): an act citing a 131 is its god's on its realm
                        wrath = true;
                        CHECK(w.one(a, "actor") == w.one(e, "god"));
                        CHECK(w.one(a, "civilization") == w.one(e, "civilization"));
                    }
                }
            }
        }
        for (const auto& [sid, sp] : w.w.site) {
            if (I(*sp, 2) == fa02_check::SANCTUM && w.key(I(*sp, 10)) == "cult_uncovered" && I(*sp, 13) == 7) ended_refuge = true;
        }
    }
    none_or_report(refuge[0] > 0, "uncovering that scatters (refuge 0)");
    none_or_report(refuge[1] > 0, "uncovering to a new refuge (refuge 1)");
    none_or_report(refuge[2] > 0, "uncovering to the following's kind 7 site (refuge 2)");
    none_or_report(wrath, "wrathful act citing an uncovering");
    none_or_report(ended_refuge, "refuge ended with its following");
}

TEST_CASE("FA-02 17.2 item 8: faith corruption and occasion row 15") {
    FA02_REQUIRE_INTEGRATED();
    bool by130 = false, row15 = false;
    for (const std::string& p : worlds(fa02api::small_content(), "small")) {
        const World w = fa02_check::rows_of(p);
        for (const std::string& v : fa02_check::violations(w, fa02_check::limits_of(fa02api::small_content()))) {
            if (v.rfind("9:", 0) == 0) FAIL_CHECK(p << ": " << v);
        }
        for (const std::int64_t e : w.of("artifact_corrupted")) by130 = by130 || cites_kind(w, e, "faith_changed");
        for (const auto& [a, ap] : w.art) row15 = row15 || w.key(I(*ap, 11)) == "faith_changed";
    }
    none_or_report(by130, "ruler corrupted through a faith opened by a faith_changed");
    none_or_report(row15, "artifact made on a faith_changed (row 15)");
}

TEST_CASE("FA-02 17.2 item 11: GodState's acts through the index") {
    FA02_REQUIRE_INTEGRATED();
    const auto probs = fa02api::godstate_problems(fa02api::small_content());
    for (const std::string& x : probs) {
        if (x.rfind("not testable", 0) == 0) MESSAGE(x);
        else FAIL_CHECK(x);
    }
}

TEST_CASE("FA-02 17.2 item 13: the timeline's reads at the edges of rows, following_word, the browser group") {
    FA02_REQUIRE_INTEGRATED();
    const std::string p = fa02api::generated(0, 512, fa02api::forced_content(), "forced");
    const World w = fa02_check::rows_of(p);
    for (const Row* q : w.rows("hidden_in")) {
        const std::int64_t k = I(*q, 1), u = I(*q, 3), s = I(*q, 5);
        for (const std::int64_t y : {s - 1, s, open(*q) ? w.w.end_year : I(*q, 6) - 1, open(*q) ? w.w.end_year : I(*q, 6)}) {
            CAPTURE(y);
            CHECK(fa02api::timeline_hidden_at(p, u, y) == fa02_check::hidden_at(w, u, y));
            CHECK(fa02api::timeline_hidden_places_at(p, k, y) == fa02_check::hidden_places_at(w, k, y));
        }
    }
    for (const auto& [k, fp] : w.w.faction) {
        for (const Row* q : w.rows("cult_in")) {
            if (I(*q, 1) != k) continue;
            for (const std::int64_t y : {I(*q, 5) - 1, I(*q, 5), open(*q) ? w.w.end_year : I(*q, 6)}) {
                CHECK(fa02api::timeline_worship_at(p, k, I(*q, 3), y) == fa02_check::worship_at(w, k, I(*q, 3), y));
            }
        }
        for (const std::int64_t y : {I(*fp, 7) - 1, I(*fp, 7), w.w.end_year}) {
            CHECK(fa02api::timeline_following_word_at(p, k, y) == fa02_check::following_word_at(w, k, y));
        }
        CHECK(fa02api::faith_block(p, k).find("fa" + std::to_string(k) + " ") != std::string::npos);
    }
    CHECK(fa02api::following_word(0).empty());
    CHECK(fa02api::following_word(1) == "religion");
    CHECK(fa02api::following_word(2) == "cult");
    CHECK(fa02api::following_word(3) == "hidden cult");
    CHECK(fa02api::following_word(4) == "ended");
    for (const auto& [id, key] : fa02api::new_kinds()) {
        CAPTURE(key);
        CHECK(static_cast<std::int64_t>(worldgen::inspect::event_group(key)) == fa02api::GROUP_GODS);
    }
}

}  // TEST_SUITE
