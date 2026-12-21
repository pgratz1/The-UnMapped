// P6-08a r2 quest template T26 `creature_sought` (docs/specs/p6-08a-creatures-of-place.md r2, 12a, 23.2 item 8)
// `worldgen-tests-creatures` (23.1: the test writer puts the T26 cases in a new file in the creatures shard, since the
// hooks shards are among the longest entries on the debug presets).
//
// T26 is computed from the committed creature rows: here `p608a_f::t26_rows` (12a.2) against the stored quest_hook rows
// of template 26 on creatures-small worlds, the [quest_hooks] lines (12a.4), and HookIndex::load's H2, H4, H6 and H8 on
// corrupt copies (P6-07 12 as amended by 12a.4). The rows of templates 1 to 25 against 0.56.0 are the identity golden's
// (derive_creatures_p608a_property_b_test.cpp).

#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include <doctest/doctest.h>
#include <sqlite3.h>

#include "p6_07_api.hpp"
#include "p6_08a_api.hpp"

namespace {

using namespace p608a_f;
namespace fs = std::filesystem;

std::string copy_with(const std::string& from, const std::string& tag, const std::string& sql) {
    const fs::path to = fs::temp_directory_path() / ("unmapped-p608a-t26-" + std::to_string(dbtest::process_id()) + "-" + tag + ".db");
    fs::remove(to);
    fs::copy_file(fs::path(from), to);
    sqlite3* db = nullptr;
    REQUIRE(sqlite3_open_v2(to.string().c_str(), &db, SQLITE_OPEN_READWRITE, nullptr) == SQLITE_OK);
    char* err = nullptr;
    const int rc = sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &err);
    const std::string msg = err != nullptr ? err : "";
    sqlite3_free(err);
    sqlite3_close(db);
    REQUIRE_MESSAGE(rc == SQLITE_OK, msg);
    return to.string();
}
std::string small(std::uint64_t seed) { return p608aapi::generated(seed, 512, p608aapi::creatures_small(), "small"); }
// The ids of the stored T26 rows.
std::vector<I64> t26_ids(const World& w) {
    std::vector<I64> out;
    for (const Cells& h : w.hooks) {
        if (h[1].integer == 26) out.push_back(h[0].integer);
    }
    return out;
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-08a 12a.2 [r2]: one T26 row per friendly place, giver N with fallback 0, the event fallback, place by site or cell, params") {
    P608A_REQUIRE_INTEGRATED();
    bool site_form = false, cell_form = false, founding = false;
    for (std::uint64_t seed = 0; seed <= 4; ++seed) {
        CAPTURE(seed);
        const World w = load_world(small(seed));
        const std::vector<T26Row> want = t26_rows(w), got = stored_t26(w);
        CHECK(t26_text(got) == t26_text(want));
        // T26 rows come after every row of templates 1 to 25 (12a.1: rows sort by template first)
        I64 last_early = 0;
        for (const Cells& h : w.hooks) {
            if (h[1].integer <= 25) last_early = h[0].integer;
        }
        for (const I64 id : t26_ids(w)) CHECK(id > last_early);
        std::map<I64, I64> temper, quest;
        for (const Cells& k : w.kinds) {
            temper[k[0].integer] = k[6].integer;
            quest[k[0].integer] = k[11].integer;
        }
        for (const T26Row& t : got) {
            CHECK(t.row[1] == 4);    // giver a settlement
            CHECK(t.row[3] == 13);   // target type 13
            CHECK(t.row[12] == 0);   // fallback 0
            CHECK(t.row[13] == 0);   // never a floor row
            const Cells* p = nullptr;
            for (const Cells& c : w.places) {
                if (c[0].integer == t.row[4]) p = &c;
            }
            REQUIRE(p != nullptr);
            CHECK(temper[(*p)[1].integer] == 3);
            CHECK(t.params[0] == (*p)[1].integer);
            CHECK(t.params[1] == quest[(*p)[1].integer]);
            CHECK(t.params[1] >= 1);
            CHECK(t.params[2] == (*p)[12].integer);
            CHECK(t.params[3] == (*p)[5].integer);
            site_form = site_form || t.row[5] != 0;
            cell_form = cell_form || t.row[5] == 0;
            founding = founding || (*p)[11].integer == 0;
        }
        CHECK(got.size() <= 2U);
        CHECK(w.meta_int("hooks.floor_added") >= 0);
    }
    // the fixture places friendly kinds at shrines (sites) and in the wild (cells); MESSAGE what the five seeds cover
    MESSAGE("T26 coverage on creatures-small 0 to 4: site " << site_form << ", cell " << cell_form << ", founding event " << founding);
    CHECK((site_form || cell_form));
}

TEST_CASE("P6-08a 12a.4 [r2]: [quest_hooks] has 26 templates and a 26th by_template field holding the T26 count") {
    P608A_REQUIRE_INTEGRATED();
    const std::string path = small(0);
    const World w = load_world(path);
    const auto text = p607api::section_text(path);
    REQUIRE(text.has_value());
    CHECK(text->find("\ntemplates = 26\n") != std::string::npos);
    const std::size_t at = text->find("\nby_template = ");
    REQUIRE(at != std::string::npos);
    const std::string line = text->substr(at + 15, text->find('\n', at + 1) - at - 15);
    std::vector<std::string> f;
    std::size_t a = 0;
    while (true) {
        const std::size_t b = line.find('/', a);
        f.push_back(line.substr(a, b == std::string::npos ? std::string::npos : b - a));
        if (b == std::string::npos) break;
        a = b + 1;
    }
    REQUIRE(f.size() == 26U);
    CHECK(f[25] == d(static_cast<I64>(t26_ids(w).size())));
    CHECK(w.templates.size() == 26U);
    CHECK(w.templates.back()[0].integer == 26);
    CHECK(w.templates.back()[1].bytes == "creature_sought");
}

TEST_CASE("P6-08a 12a.4 [r2]: HookIndex::load reads T26 (H2 with 26 templates, H4 type 13, H6, H8) on corrupt copies") {
    P608A_REQUIRE_INTEGRATED();
    std::string base;
    std::vector<I64> ids;
    World w;
    for (std::uint64_t seed = 0; seed <= 4 && ids.empty(); ++seed) {
        base = small(seed);
        w = load_world(base);
        ids = t26_ids(w);
    }
    REQUIRE_FALSE(ids.empty());
    CHECK(p607api::index_problem(base) == "");
    // integration r2: the corrupt copies change the LAST T26 row. Under L-10 the friendly places are the first place ids,
    // and H3's order (rank = target id, P6-07 7.1) would name a retargeted first row before H4 or H6 could.
    const std::string h = d(ids.back()), last = d(ids.back());
    I64 kind = 0, x = 0;
    for (const Cells& r : w.hooks) {
        if (r[0].integer == ids.back()) x = r[9].integer;
    }
    for (const Cells& p : w.places) {
        for (const Cells& r : w.hooks) {
            if (r[0].integer == ids.back() && p[0].integer == r[5].integer) kind = p[1].integer;
        }
    }
    REQUIRE(kind != 0);
    // H6: retarget the row at a wild place of a hostile kind, with that place's cell, so H4 holds and H6 names the row
    std::map<I64, I64> temper;
    for (const Cells& k : w.kinds) temper[k[0].integer] = k[6].integer;
    std::string h6;
    for (const Cells& p : w.places) {
        if (h6.empty() && temper[p[1].integer] == 1 && p[5].integer == 0)
            h6 = "UPDATE quest_hook SET target_id = " + d(p[0].integer) + ", site = 0, settlement = 0, region = " + d(p[7].integer) + ", x = " +
                 d(p[8].integer) + ", y = " + d(p[9].integer) + " WHERE id = " + h + ";";
    }
    REQUIRE_FALSE(h6.empty());
    const struct {
        const char* tag;
        std::string sql, want;
    } cases[] = {
        {"h2", "UPDATE quest_template SET target_type = 9 WHERE id = 26;", "quest_template: t26 does not match the catalogue"},
        {"h2b", "DELETE FROM quest_template_param WHERE template = 26 AND seq = 4;", "quest_template: t26 does not match the catalogue"},
        {"h4", "UPDATE quest_hook SET target_id = 99999 WHERE id = " + h + ";", "quest_hook: h" + h + " names a missing"},
        {"h4cell", "UPDATE quest_hook SET x = " + d(x == 0 ? 1 : x - 1) + " WHERE id = " + h + ";", "quest_hook: h" + h + " names a missing"},
        {"h6", h6, "quest_hook: h" + h + " does not hold at E"},
        {"h8", "DELETE FROM quest_hook_param WHERE hook = " + last + "; DELETE FROM quest_hook WHERE id = " + last + ";",
         "quest_hook: rows disagree at t26"},
    };
    for (const auto& c : cases) {
        CAPTURE(c.tag);
        const std::string copy = copy_with(base, c.tag, c.sql);
        const std::string got = p607api::index_problem(copy);
        CAPTURE(got);
        CHECK(got.find(c.want) != std::string::npos);
        fs::remove(copy);
    }
}

TEST_CASE("P6-08a 12a.1 [r2]: the hooks meta keys count no T26 row in the floor; T26 ids follow the 0.56.0 rows") {
    P608A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed <= 4; ++seed) {
        CAPTURE(seed);
        const World w = load_world(small(seed));
        I64 floors = 0;
        for (const Cells& h : w.hooks) floors += h[14].integer;
        CHECK(w.meta_int("hooks.floor_added") == floors);
        for (const Cells& h : w.hooks) {
            if (h[1].integer == 26) CHECK(h[14].integer == 0);
        }
        CHECK(w.meta.count("hooks.creature_sought") == 0U);   // 13.3 [r2]: no new hooks meta key
    }
}

#if defined(UNMAPPED_P608A_R4)
// [r4] L-18 (c): the second T26 row takes the nearest standing town other than the first row's giver (same metric and
// tie rule); with one standing town it keeps that town. Checked from the stored rows on creatures-small 0 to 4, apart
// from the port t26_rows; the grids `t26-second-giver` and `t26-one-town` hold both branches by hand.
TEST_CASE("P6-08a r4 L-18 (c): the second T26 row's giver is the nearest standing town other than the first's") {
    P608A_REQUIRE_INTEGRATED();
    int moved = 0;
    for (std::uint64_t seed = 0; seed <= 4; ++seed) {
        CAPTURE(seed);
        const World w = load_world(small(seed));
        const std::vector<T26Row> got = stored_t26(w);
        if (got.size() < 2U) continue;
        const I64 first = got[0].row[2];
        I64 x = 0, y = 0;
        for (const Cells& p : w.places) {
            if (p[0].integer == got[1].row[4]) {
                x = p[8].integer;
                y = p[9].integer;
            }
        }
        // (d2, id) of the nearest standing settlement other than `other`
        const auto nearest = [&](I64 other) {
            std::pair<I64, I64> best{-1, 0};
            for (const Cells& s : w.settlements) {
                if (s[12].type != worldgen::db::ValueType::null || s[0].integer == other) continue;
                const I64 dx = s[2].integer - x, dy = s[3].integer - y;
                const std::pair<I64, I64> k{dx * dx + dy * dy, s[0].integer};
                if (best.first < 0 || k < best) best = k;
            }
            return best.second;
        };
        const I64 plain = nearest(0), other = nearest(first);
        CHECK(got[1].row[2] == (other != 0 ? other : plain));
        CHECK((got[1].row[2] != first || other == 0));
        moved += plain == first && other != 0 ? 1 : 0;
    }
    MESSAGE("T26 second rows moved off the first row's giver on creatures-small 0 to 4: " << moved);
}
#endif

}  // TEST_SUITE
