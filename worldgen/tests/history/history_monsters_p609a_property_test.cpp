// Spec P6-09a (docs/specs/p6-09a-named-monsters.md r1) 20.3 `worldgen-tests-named-monsters-property-a`: invariants 1
// to 9 and 12 of section 17 by an independent scan (p6_09a_checks.hpp, written from the spec), on shipped seeds 0 to
// 9 at 512, on `--monster-pressure high` seeds 0 to 3, and with 1 and 4 threads. Invariant 10 (give way) and 11 (the
// floors of the derivation stages) belong to the creatures reference's check-world and to validation (17, 19).
// Not compiled by the test writer; see p6_09a_api.hpp.

#include <doctest/doctest.h>

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../derive/p6_07b_checks.hpp"
#include "../derive/p6_08a_api.hpp"
#include "../history_report_checks.hpp"
#include "p6_09a_property_common.hpp"
#include "worldgen/inspect/markers.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace {

using I64 = std::int64_t;
using p508_check::I;
using p508_check::Row;
using p508_check::S;
using wd_content_t = worldgen::data::ContentSet;

const std::string& shipped_world(std::uint64_t seed) {
    static std::map<std::uint64_t, std::string> cache;
    const auto it = cache.find(seed);
    if (it != cache.end()) return it->second;
    return cache[seed] = p609aapi::generated(seed, 512, p609aapi::shipped(), "shipped");
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("P6-09a 17 items 2 to 9 and 12: shipped seeds 0 to 9 at 512") {
    P609A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        CAPTURE(seed);
        p609a_prop::scan(shipped_world(seed), p609aapi::shipped(), true);
    }
}

TEST_CASE("P6-09a 17 item 1: both readers accept every world, and the indexes load") {
    P609A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        CAPTURE(seed);
        const worldgen::db::WorldReader r = chrono_test::open_world(shipped_world(seed));
        const auto e = eng::view_error(r);
        CHECK_MESSAGE(!e.has_value(), (e ? e->message : std::string()));
        const auto t = worldgen::history::read_history_tables(r);
        CHECK_MESSAGE(t.ok(), (t.ok() ? std::string() : t.error().message));
        CHECK(p608aapi::index_problem(shipped_world(seed)).empty());   // creature_tables_problem with CP11 (14)
    }
}

TEST_CASE("P6-09a 6.1, 17 item 12: the thirteen monster kinds; rows 1 to 9 as at 0.60.0") {
    P609A_REQUIRE_INTEGRATED();
    const std::vector<Row> kinds = p609a_check::table_rows(shipped_world(0), "monster_kind");
    REQUIRE(kinds.size() == 13U);
    for (std::size_t i = 0; i < 9U; ++i) CHECK(S(kinds[i], 1) == p609aapi::old_kind_keys()[i]);
    for (std::size_t i = 0; i < 4U; ++i) CHECK(S(kinds[9U + i], 1) == p609aapi::new_kind_keys()[i]);
    // every world writes the same catalogue rows
    for (std::uint64_t seed = 1; seed < 4; ++seed) CHECK(p609a_check::table_rows(shipped_world(seed), "monster_kind") == kinds);
}

TEST_CASE("P6-09a 6.5, 6.6, 6.7 on the rows: what each new event and value implies") {
    P609A_REQUIRE_INTEGRATED();
    I64 new_kind_monsters = 0;
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        CAPTURE(seed);
        const std::string& path = shipped_world(seed);
        const p602_check::World W = p602_check::rows_of(path);
        const p609a_check::Kinds K = p609a_check::kinds_of(path, p609aapi::shipped());
        const auto& w = W.w();
        for (const auto& [id, m] : w.monster) new_kind_monsters += I(*m, 2) >= 10 ? 1 : 0;
        // 6.5: a maimed monster is alive and asleep after its 51, and the 51 has no death beside it
        for (const I64 e : W.of("monster_driven_off")) {
            if (W.val(e, "maimed").value_or(0) == 0) continue;
            const auto m = w.monster.find(W.one(e, "monster"));
            REQUIRE(m != w.monster.end());
            CHECK(I(*m->second, 7) != e);
            CHECK((I(*m->second, 7) == 0 || I(*m->second, 7) > e));
        }
        // 6.6: a 149's region is its new lair's region; the former lair ended with code 10 in the event's year, the
        // new lair opened by it; the hoard and the monster's row are untouched (one monster row per monster)
        for (const I64 e : W.of("monster_moved")) {
            const auto a = w.site.find(W.one(e, "lair")), b = w.site.find(W.one(e, "former"));
            REQUIRE(a != w.site.end());
            REQUIRE(b != w.site.end());
            CHECK(w.ev.at(e).region == I(*a->second, 3));
            CHECK(w.ev.at(e).settlement == 0);
            CHECK(I(*a->second, 10) == e);
            CHECK(I(*a->second, 9) == w.ev.at(e).year);
            CHECK(I(*b->second, 13) == p609aapi::SITE_ENDING_MOVED_ON);
            CHECK(I(*b->second, 12) == e);
            CHECK(I(*b->second, 11) == w.ev.at(e).year);
            CHECK(I(*a->second, 6) == 0);   // a roaming monster holds no settlement (4.1 check 5)
        }
        // site ending 10 appears only with a 149
        for (const auto& [id, s] : w.site) {
            if (I(*s, 13) == p609aapi::SITE_ENDING_MOVED_ON) CHECK(W.key(I(*s, 12)) == "monster_moved");
        }
        // 6.7, 8.1: curse is the kind's curse_years, within 1 to 1000
        for (const I64 e : W.of("monster_raid")) {
            if (const auto v = W.val(e, "curse")) {
                CHECK(*v >= 1);
                CHECK(*v <= 1000);
            }
        }
    }
    CHECK_MESSAGE(new_kind_monsters > 0, "no monster of a new kind in ten shipped worlds");
}

TEST_CASE("P6-09a 12: the five [stats] lines of report v24 equal the rows (full level; the summary has none)") {
    P609A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 4; ++seed) {
        CAPTURE(seed);
        const std::string& path = shipped_world(seed);
        const std::string full = hrtest::report_of(path, hrtest::HistoryLevel::full);
        CHECK(full.rfind(std::string(p609aapi::REPORT_HEADER_SPEC) + "\n", 0) == 0);
        p609a_prop::stats_match(path, p609aapi::shipped(), full);
        // spec 12: "[stats], appended at the end (full only)": the summary prints no [stats] block
        CHECK(hrtest::report_of(path, hrtest::HistoryLevel::summary).find("\nmonsters_moved = ") == std::string::npos);
        // the five keys close [stats] in the spec's order
        std::size_t at = 0;
        for (const std::string& key : p609aapi::stats_keys()) {
            const std::size_t next = full.find("\n" + key + " = ", at);
            REQUIRE(next != std::string::npos);
            CHECK(next >= at);
            at = next;
        }
    }
}

TEST_CASE("P6-09a 17: --monster-pressure high, seeds 0 to 3 at 512") {
    P609A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 4; ++seed) {
        CAPTURE(seed);
        p609a_prop::scan(p609aapi::generated_pressure(seed, 512, "high", p609aapi::shipped()), p609aapi::shipped(), true);
    }
}

TEST_CASE("P6-09a 17: the named-monsters root at 512, seeds 0 to 2 (every rule at raised rates)") {
    P609A_REQUIRE_INTEGRATED();
    I64 moved = 0;
    for (std::uint64_t seed = 0; seed < 3; ++seed) {
        CAPTURE(seed);
        const std::string path = p609aapi::generated(seed, 512, p609aapi::named_content(), "named");
        p609a_prop::scan(path, p609aapi::named_content(), false);
        const p602_check::World W = p602_check::rows_of(path);
        moved += static_cast<I64>(W.of("monster_moved").size());
    }
    CHECK_MESSAGE(moved > 0, "the fixture root moved no monster in three worlds");
}

// Critic round (docs/reviews/p6-09a-impl-notes.md 10.2 to 10.5; lead rulings L-A53 to L-A55, L-A59, L-A62). The scans
// above already hold the rules on every world (p6_09a_checks.hpp: invariant 7 as amended, `moved`, near_people,
// own_water); this case shows that they are not vacuous on the fixture root, and states them once more directly.
TEST_CASE("P6-09a critic 10.2 to 10.5: a hag appears near people, a serpent raids on its own water, curse marks a new wasting, moved marks a move") {
    P609A_REQUIRE_INTEGRATED();
    const worldgen::data::ContentSet& content = p609aapi::named_content();
    const I64 shore_cells = p609aapi::monsters_tuning(content).at("prey_shore_cells");
    I64 hags = 0, hag_raids = 0, laid = 0, renewals = 0, serpent_raids = 0, across_land = 0, moved = 0, stayed = 0;
    for (std::uint64_t seed = 0; seed < 3; ++seed) {
        CAPTURE(seed);
        const std::string path = p609aapi::generated(seed, 512, content, "named");
        const p602_check::World W = p602_check::rows_of(path);
        const p609a_check::Kinds K = p609a_check::kinds_of(path, content);
        const auto& w = W.w();
        const p609a_f::Grid g = p609a_check::grid_of(chrono_test::open_world(path));
        const std::vector<I64> lab = p609a_f::lake_bodies(g);
        std::vector<std::pair<I64, I64>> borders;
        for (const Row& b : W.border_rows) borders.emplace_back(I(b, 0), I(b, 1));
        // 10.2: every hag that appeared by 44 has a settlement, founded before and no ruin yet, within range_hops
        for (const auto& [id, m] : w.monster) {
            const auto kk = K.key.find(I(*m, 2));
            REQUIRE(kk != K.key.end());
            if (!K.of(I(*m, 2)).near_people || W.key(I(*m, 5)) != "monster_appeared") continue;
            ++hags;
            const I64 born = I(*m, 5), range = K.range_hops.at(kk->second);
            const std::map<I64, I64> hops = p609a_f::hops_from(borders, w.ev.at(born).region);
            std::set<I64> peopled;
            for (const auto& [sid, u] : w.stl) {
                if (I(*u, 7) < born && (I(*u, 13) == 0 || I(*u, 13) > born)) peopled.insert(I(*u, 4));
            }
            CHECK_MESSAGE(p609a_f::near_people(hops, peopled, range), "monster " << id << " appeared out of range of every settlement");
        }
        // 10.3, 10.4: the raids
        std::map<std::pair<I64, I64>, I64> last;   // (monster, region) -> year of the last raid
        for (const I64 e : W.of("monster_raid")) {
            const auto m = w.monster.find(W.one(e, "monster"));
            REQUIRE(m != w.monster.end());
            const p609aapi::Myth& k = K.of(I(*m->second, 2));
            if (k.own_water) {
                ++serpent_raids;
                const Row* lair = nullptr;
                for (const auto& [sid, s] : w.site) {
                    if (I(*s, 2) == p609aapi::LAIR && I(*s, 8) == m->first && I(*s, 10) < e && (I(*s, 12) == 0 || I(*s, 12) > e)) lair = s;
                }
                REQUIRE(lair != nullptr);
                const Row& u = *w.stl.at(w.ev.at(e).settlement);
                const bool own = p609a_f::on_own_water(g, lab, I(u, 2), I(u, 3), shore_cells,
                                                       p609a_f::own_bodies(g, lab, I(*lair, 4), I(*lair, 5)));
                across_land += own ? 0 : 1;
            }
            if (k.curse_permille > 0) {
                ++hag_raids;
                const std::pair<I64, I64> key{m->first, w.ev.at(e).region};
                const auto prev = last.find(key);
                const bool lies = prev != last.end() && prev->second + k.curse_years > w.ev.at(e).year;
                const auto v = W.val(e, "curse");
                if (lies) {
                    ++renewals;
                    CHECK_MESSAGE(!v.has_value(), "raid " << e << " renews a wasting and stores curse");
                } else {
                    ++laid;
                    CHECK_MESSAGE(v.value_or(0) == k.curse_years, "raid " << e << " lays a wasting without curse = curse_years");
                }
                last[key] = w.ev.at(e).year;
            } else {
                CHECK_FALSE(W.val(e, "curse").has_value());
            }
        }
        // 10.5: moved = 1 on exactly the driving-offs that a monster_moved names as its one cause
        std::set<I64> causes_of_moves;
        for (const I64 e : W.of("monster_moved")) {
            REQUIRE(W.causes(e).size() == 1U);
            causes_of_moves.insert(W.causes(e).front());
        }
        for (const I64 e : W.of("monster_driven_off")) {
            const auto v = W.val(e, "moved");
            if (causes_of_moves.count(e) != 0U) {
                ++moved;
                CHECK(v.value_or(0) == 1);
            } else {
                ++stayed;
                CHECK_FALSE(v.has_value());   // written only when 1
            }
        }
    }
    CHECK(across_land == 0);   // L-A54: no raid across dry land
    CHECK_MESSAGE(hags > 0, "no hag appeared in three named-root worlds");
    CHECK_MESSAGE(hag_raids > 0, "no raid of a kind that lays a wasting");
    CHECK_MESSAGE(laid > 0, "no wasting laid");
    CHECK_MESSAGE(renewals > 0, "no renewal: the rule that leaves curse out was not exercised");
    CHECK_MESSAGE(serpent_raids > 0, "no raid of an own_water kind");
    CHECK_MESSAGE(moved > 0, "no driving off with moved = 1");
    CHECK_MESSAGE(stayed > 0, "no driving off without a move");
}

// L-A53's target on the shipped data: no hag appears farther than its range from every settlement; L-A54's: no
// serpent raid across land. The scan holds both (p609a_prop::scan); here the shipped worlds' counts are reported.
TEST_CASE("P6-09a critic 10.2, 10.3: shipped seeds 0 to 9 at 512: the kinds of the two rules and their counts") {
    P609A_REQUIRE_INTEGRATED();
    const wd_content_t& content = p609aapi::shipped();
    const auto myths = p609aapi::myths_of(content);
    I64 near_kinds = 0, water_kinds = 0;
    for (const auto& [key, m] : myths) {
        near_kinds += m.near_people ? 1 : 0;
        water_kinds += m.own_water ? 1 : 0;
        if (m.own_water) CHECK(m.prey == "shore");   // 10.1: monster_own_water
    }
    CHECK(near_kinds == 1);    // the hag
    CHECK(water_kinds == 1);   // the lake serpent
    CHECK(myths.at("hag").near_people);
    CHECK(myths.at("lake_serpent").own_water);
    // the control root drops both with the four kind files (I-2): no kind of it sets either field
    for (const auto& [key, m] : p609aapi::myths_of(p609aapi::kinds_off_content())) {
        CAPTURE(key);
        CHECK_FALSE(m.near_people);
        CHECK_FALSE(m.own_water);
    }
    I64 hags = 0, serpent_raids = 0;
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string& path = shipped_world(seed);
        const p602_check::World W = p602_check::rows_of(path);
        const p609a_check::Kinds K = p609a_check::kinds_of(path, content);
        for (const auto& [id, m] : W.w().monster) hags += K.of(I(*m, 2)).near_people ? 1 : 0;
        for (const I64 e : W.of("monster_raid")) {
            const auto m = W.w().monster.find(W.one(e, "monster"));
            serpent_raids += m != W.w().monster.end() && K.of(I(*m->second, 2)).own_water ? 1 : 0;
        }
    }
    MESSAGE("shipped seeds 0 to 9 at 512: " << hags << " hags, " << serpent_raids << " serpent raids (all scanned)");
}

TEST_CASE("P6-09a 17: threads 1 and 4 give the same world (every hash --detail line)") {
    P609A_REQUIRE_INTEGRATED();
    for (const std::uint64_t seed : {0U, 1U}) {
        CAPTURE(seed);
        const std::string one = shipped_world(seed);
        const std::string four = p609aapi::generated(seed, 512, p609aapi::shipped(), "shipped-t4", 4);
        CHECK(p607b_f::detail_lines(one) == p607b_f::detail_lines(four));
    }
    const std::string a = p609aapi::generated(1, 512, p609aapi::named_content(), "named");
    const std::string b = p609aapi::generated(1, 512, p609aapi::named_content(), "named-t4", 4);
    CHECK(p607b_f::detail_lines(a) == p607b_f::detail_lines(b));
}

TEST_CASE("P6-09a 14, 17 item 10: no creature place shares a region with its living named kin; kin_removed is in meta") {
    P609A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        CAPTURE(seed);
        const std::string& path = shipped_world(seed);
        const p602_check::World W = p602_check::rows_of(path);
        std::map<I64, std::string> mkey, ckey;
        for (const Row& r : p609a_check::table_rows(path, "monster_kind")) mkey[I(r, 0)] = S(r, 1);
        for (const Row& r : p609a_check::table_rows(path, "creature_kind")) ckey[I(r, 0)] = S(r, 1);
        std::vector<std::pair<std::string, I64>> living;
        for (const auto& [id, m] : W.w().monster) {
            if (I(*m, 9) != p609aapi::AWAKE && I(*m, 9) != p609aapi::ASLEEP) continue;
            const auto s = W.w().site.find(I(*m, 3));
            if (s != W.w().site.end()) living.emplace_back(mkey[I(*m, 2)], I(*s->second, 3));
        }
        std::vector<std::tuple<I64, std::string, I64>> places;   // creature_place: 0 id, 1 kind, 7 region
        for (const Row& r : p609a_check::table_rows(path, "creature_place")) places.emplace_back(I(r, 0), ckey[I(r, 1)], I(r, 7));
        std::set<std::string> creatures, monsters;
        for (const auto& [id, k] : ckey) creatures.insert(k);
        for (const auto& [id, k] : mkey) monsters.insert(k);
        CHECK(p609a_f::cp11(p609aapi::shipped_kin(), creatures, monsters, living, places).empty());
        std::string text;   // 10: meta creatures.kin
        for (const auto& [c, m] : p609aapi::shipped_kin()) text += (text.empty() ? "" : ",") + c + ":" + m;
        CHECK(p609a_check::meta_of(path, "creatures.kin") == text);
        const std::string removed = p609a_check::meta_of(path, "creatures.kin_removed");
        REQUIRE_FALSE(removed.empty());
        CHECK(std::stoll(removed) >= 0);
    }
}

TEST_CASE("P6-09a 14: CP11 by corruption: a place moved into its named kin's region is refused") {
    P609A_REQUIRE_INTEGRATED();
    // The first shipped world of seeds 0 to 9 with a living monster of a kin kind and a creature place of any kind.
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        const std::string& path = shipped_world(seed);
        const p602_check::World W = p602_check::rows_of(path);
        std::map<std::string, I64> mid, cid;
        for (const Row& r : p609a_check::table_rows(path, "monster_kind")) mid[S(r, 1)] = I(r, 0);
        for (const Row& r : p609a_check::table_rows(path, "creature_kind")) cid[S(r, 1)] = I(r, 0);
        const std::vector<Row> places = p609a_check::table_rows(path, "creature_place");
        for (const auto& [c, m] : p609aapi::shipped_kin()) {
            if (cid.count(c) == 0U || mid.count(m) == 0U || places.empty()) continue;
            for (const auto& [id, mon] : W.w().monster) {
                if (I(*mon, 2) != mid.at(m) || (I(*mon, 9) != p609aapi::AWAKE && I(*mon, 9) != p609aapi::ASLEEP)) continue;
                const Row& lair = *W.w().site.at(I(*mon, 3));
                static dbtest::TempDir dir("p609a-cp11");
                const std::string bad = dir.file("cp11.db");
                dbtest::write_file(bad, dbtest::read_file(path));
                const std::string sql = "UPDATE creature_place SET kind = " + std::to_string(cid.at(c)) + ", region = " +
                                        std::to_string(I(lair, 3)) + " WHERE id = " + std::to_string(I(places.back(), 0)) + ";";
                REQUIRE(worldgen::db::testing::execute_on_file(bad, sql).ok());
                const std::string problem = p608aapi::index_problem(bad);
                // an older check (the place's cell is not in its region, its rule does not fit its kind) may fire
                // first; the world must be refused, and when the message is CP11's it is the spec's
                CHECK_FALSE(problem.empty());
                if (problem.find("named kin") != std::string::npos) {
                    CHECK(problem.find("creature: place " + std::to_string(I(places.back(), 0)) +
                                       " shares a region with its named kin") != std::string::npos);
                } else {
                    MESSAGE("CP11 corruption refused by an earlier check: " << problem);
                }
                return;
            }
        }
    }
    MESSAGE("no shipped world of seeds 0 to 9 has a living monster of a kin kind: CP11 corruption not exercised");
}

TEST_CASE("P6-09a 13: a lair of ending 10 in SiteIndex and MarkerIndex; the report names it `moved on`") {
    P609A_REQUIRE_INTEGRATED();
    I64 seen = 0;
    for (std::uint64_t seed = 0; seed < 3; ++seed) {
        const std::string path = p609aapi::generated(seed, 512, p609aapi::named_content(), "named");
        const worldgen::db::WorldReader r = chrono_test::open_world(path);
        auto lh = worldgen::history::load_history(r);
        REQUIRE_MESSAGE(lh.ok(), lh.error().message);
        auto idx = worldgen::inspect::SiteIndex::load(r, &lh.value());
        REQUIRE_MESSAGE(idx.ok(), idx.error().message);
        const p602_check::World W = p602_check::rows_of(path);
        const std::string full = hrtest::report_of(path, hrtest::HistoryLevel::full);
        for (const auto& [id, s] : W.w().site) {
            if (I(*s, 13) != p609aapi::SITE_ENDING_MOVED_ON) continue;
            ++seen;
            const worldgen::inspect::SiteRow* row = idx.value().row(id);
            REQUIRE(row != nullptr);
            CHECK(row->ending == 10);
            CHECK(row->ending_event == I(*s, 12));
            REQUIRE(row->ended_year.has_value());
            CHECK(*row->ended_year == I(*s, 11));
            // the timeline: closed from its year, the monster's lair is the later one
            const worldgen::history::SiteState st = lh.value().timeline.site_at(id, I(*s, 11));
            CHECK_FALSE(st.open);
            CHECK(st.ending == 10);
            CHECK(lh.value().timeline.site_at(id, I(*s, 11) - 1).open == (I(*s, 9) <= I(*s, 11) - 1));
            const worldgen::history::MonsterState ms = lh.value().timeline.monster_at(I(*s, 8), I(*s, 11));
            CHECK(ms.lair_site != id);
            CHECK(full.find("si" + std::to_string(id) + " ") != std::string::npos);
        }
        if (seen > 0) CHECK(full.find(" moved on") != std::string::npos);
        auto markers = worldgen::inspect::MarkerIndex::load(r, lh.value());
        CHECK_MESSAGE(markers.ok(), (markers.ok() ? std::string() : markers.error().message));
    }
    CHECK_MESSAGE(seen > 0, "no lair of ending 10 in three named-root worlds");
}

}  // TEST_SUITE
