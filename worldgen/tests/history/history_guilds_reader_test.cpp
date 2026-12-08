// Spec FA-03 (docs/specs/fa-03-guilds.md r1) test 18.2 item 13: each reader check of 12.2 (G1 to G12) on a corrupt
// copy of a guilds-forced world (the first of seeds 0 to 2 at 512 holding the rows each case needs), in both readers
// (HistoryView::load and read_history_tables) with the same first message, compared whole with the message the
// reference's checks give (fa_03_checks.hpp; reading F-T7 for the prefixes); a schema 17 world refused with the
// version message. A case whose rows are absent from the sample is reported and not run. Every case starts with
// FA03_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "../db_test_support.hpp"
#include "fa_03_checks.hpp"
#include "p3_04_engine_api.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/history/digest.hpp"

namespace {

namespace db = worldgen::db;
namespace h = worldgen::history;
using fa03_check::I;
using fa03_check::Row;
using fa03_check::S;
using fa03_f::d;

struct Base {
    std::string path;
    fa03_check::World w;
    const Row* closed = nullptr;     // a closed chapter row
    const Row* twice = nullptr;      // the later row of a pair with two rows
    std::int64_t e133_grow = 0, e134 = 0, e135 = 0, fit8 = 0, house = 0, cult = 0;
};
const Base& base() {
    static const Base b = [] {
        Base best;
        int best_n = -1;
        for (std::uint64_t seed = 0; seed < 3; ++seed) {
            Base x;
            x.path = fa03api::generated(seed, 512, fa03api::forced_content(), "forced");
            x.w = fa03_check::rows_of(x.path);
            const auto ch = x.w.chapters();
            for (const Row* q : ch) {
                if (!fa03_check::open(*q) && x.closed == nullptr) x.closed = q;
                for (const Row* o : ch) {
                    if (o != q && I(*o, 1) == I(*q, 1) && I(*o, 3) == I(*q, 3) && I(*o, 5) < I(*q, 5) && x.twice == nullptr) x.twice = q;
                }
            }
            for (const std::int64_t e : x.w.of("chapter_opened")) {
                if (x.w.val(e, "how") == 0 && x.e133_grow == 0) x.e133_grow = e;
            }
            const auto first = [&](const char* k) { const auto v = x.w.of(k); return v.empty() ? std::int64_t{0} : v[0]; };
            x.e134 = first("guild_driven_out");
            x.e135 = first("guild_house_moved");
            for (const std::int64_t e : x.w.of("guild_founded")) {
                if (x.w.val(e, "fit") == 8 && x.fit8 == 0) x.fit8 = x.w.one(e, "founder");
                if (x.house == 0) x.house = x.w.one(e, "site");
            }
            for (const auto& [k, f] : x.w.w.faction) {
                if (I(*f, 2) == 1 && x.cult == 0) x.cult = k;
            }
            const int k = (x.closed != nullptr) + (x.twice != nullptr) + (x.e133_grow != 0) + (x.e134 != 0) +
                          (x.e135 != 0) + (x.fit8 != 0) + (x.cult != 0);
            if (k > best_n) {
                best_n = k;
                best = std::move(x);
            }
        }
        return best;
    }();
    return b;
}
std::string corrupt(const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("fa03-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(base().path));
    REQUIRE_MESSAGE(worldgen::db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}
// Both readers' first error, equal, and equal to the reference checks' first problem on the corrupt rows.
void refused(const std::string& name, const std::string& sql, const std::string& want) {
    CAPTURE(name);
    const std::string path = corrupt(name, sql);
    const db::WorldReader r = chrono_test::open_world(path);
    const auto e = eng::view_error(r);
    REQUIRE_MESSAGE(e.has_value(), "HistoryView::load accepted " << name);
    CHECK(e->code == db::ErrorCode::corrupt_layer);
    const auto t = h::read_history_tables(r);
    REQUIRE_FALSE(t.ok());
    CHECK(t.error().message == e->message);
    CHECK(e->message == want);
    CHECK(fa03_check::reader_problems(fa03_check::rows_of(path), true) == std::vector<std::string>{want});
}
bool absent(bool missing, const char* what) {
    if (!missing) return false;
    MESSAGE("guilds-forced seeds 0 to 2 at 512 hold no " << std::string(what) << ": case not run (reported)");
    return true;
}
std::string where_rel(const Row& q) {
    return " WHERE kind = 'chapter' AND a_id = " + d(I(q, 1)) + " AND b_id = " + d(I(q, 3)) + " AND since = " + d(I(q, 5));
}
std::string set_value(std::int64_t e, const std::string& key, std::int64_t v) {
    const std::int64_t kind = base().w.w.ev.at(e).kind;
    const std::int64_t seq = base().w.w.value_seq.at(kind).at(key);
    return "UPDATE event_value SET value = " + d(v) + " WHERE event = " + d(e) + " AND seq = " + d(seq) + ";";
}
// An event of the year y (not e itself, not naming settlement u), the latest below `below`; 0 none.
std::int64_t other_event(std::int64_t y, std::int64_t e, std::int64_t u, std::int64_t below) {
    std::int64_t o = 0;
    for (const auto& [x, ev] : base().w.w.ev) {
        if (x != e && x < below && ev.year == y && !base().w.names(x, u) && base().w.key(x) != "guild_driven_out") o = x;
    }
    return o;
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-03 12.2: the base world reads in both readers and passes G1 to G12") {
    FA03_REQUIRE_INTEGRATED();
    const db::WorldReader r = chrono_test::open_world(base().path);
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(h::read_history_tables(r).ok());
    CHECK(fa03_check::reader_problems(base().w) == std::vector<std::string>{});
}

TEST_CASE("FA-03 12.2 G1 to G3: guild_kind and faction rows") {
    FA03_REQUIRE_INTEGRATED();
    const Base& b = base();
    refused("G1", "UPDATE guild_kind SET min_kind = 6 WHERE id = 2;",
            "corrupt table 'guild_kind': row 2: guild_kind row 2 is not an echo of the data");
    const std::int64_t g = I(*b.w.guilds().at(0), 0);
    refused("G2", "UPDATE faction SET god = 1 WHERE id = " + d(g) + ";",
            "corrupt table 'faction': row " + d(g) + ": guild fa" + d(g) + " columns do not fit its founding");
    const std::int64_t g2 = I(*b.w.guilds().at(1), 0);
    refused("G3 subkind", "UPDATE faction SET subkind = (SELECT subkind FROM faction WHERE id = " + d(g) + ") WHERE id = " +
                              d(g2) + ";",
            "corrupt table 'faction': row " + d(g2) + ": faction fa" + d(g2) + " kind 2 subkind " + d(b.w.subkind(g)) +
                " is not allowed");
    if (!absent(b.cult == 0, "cult")) {
        refused("G3 kind 1", "UPDATE faction SET subkind = 3 WHERE id = " + d(b.cult) + ";",
                "corrupt table 'faction': row " + d(b.cult) + ": faction fa" + d(b.cult) + " kind 1 subkind 3 is not allowed");
    }
}

TEST_CASE("FA-03 12.2 G4 to G6: chapter rows") {
    FA03_REQUIRE_INTEGRATED();
    const Base& b = base();
    const Row& q = *b.w.chapters().at(0);
    const std::int64_t o = other_event(I(q, 5), I(q, 7), I(q, 3), I(q, 7));
    if (!absent(o == 0, "other event in the year of a chapter's opening")) {
        refused("G4", "UPDATE relation SET since_event = " + d(o) + where_rel(q) + ";",
                fa03_check::rel_at(q) + "chapter since_event " + d(o) + " does not open it");
    }
    if (!absent(b.twice == nullptr, "pair with two chapter rows")) {
        // the earlier row left open: the later row overlaps it
        const Row* first = nullptr;
        for (const Row* x : b.w.chapters()) {
            if (I(*x, 1) == I(*b.twice, 1) && I(*x, 3) == I(*b.twice, 3) && I(*x, 5) < I(*b.twice, 5)) first = x;
        }
        REQUIRE(first != nullptr);
        refused("G5", "UPDATE relation SET until = NULL, until_event = 0" + where_rel(*first) + ";",
                fa03_check::rel_at(*b.twice) + "chapter rows overlap for fa" + d(I(*b.twice, 1)) + " in s" +
                    d(I(*b.twice, 3)) + " in " + d(I(*b.twice, 5)));
    }
    if (!absent(b.closed == nullptr, "closed chapter row")) {
        const Row& c = *b.closed;
        const std::int64_t u = other_event(I(c, 6), I(c, 8), I(c, 3), I(c, 8) + 1000000);
        if (!absent(u == 0 || u <= I(c, 7), "event to close a chapter wrongly")) {
            refused("G6", "UPDATE relation SET until_event = " + d(u) + where_rel(c) + ";",
                    fa03_check::rel_at(c) + "chapter until_event " + d(u) + " does not close it");
        }
    }
}

TEST_CASE("FA-03 12.2 G7, G8: guild houses and founders of record") {
    FA03_REQUIRE_INTEGRATED();
    const Base& b = base();
    const std::int64_t s = b.house;
    const std::int64_t other = I(*b.w.w.stl.begin()->second, 0) != I(*b.w.w.site.at(s), 6)
                                   ? I(*b.w.w.stl.begin()->second, 0)
                                   : I(*std::next(b.w.w.stl.begin())->second, 0);
    // The house moved with its cell and region to the other settlement, so that P5-02's shared site check (a site
    // stands at its settlement's cell), which runs before G7, passes (integration L-G4).
    const std::string os = d(other);
    refused("G7",
            "UPDATE site SET settlement = " + os + ", x = (SELECT x FROM settlement WHERE id = " + os +
                "), y = (SELECT y FROM settlement WHERE id = " + os +
                "), region = (SELECT region FROM settlement WHERE id = " + os + ") WHERE id = " + d(s) + ";",
            "corrupt table 'site': row " + d(s) + ": guild house si" + d(s) + " does not fit its events");
    if (!absent(b.fit8 == 0, "founder of record")) {
        const std::int64_t f = b.fit8;
        const std::int64_t e = I(*b.w.w.figure.at(f), 9);
        std::int64_t o = 0;   // another 132 below the founding
        for (const std::int64_t x : b.w.of("guild_founded")) o = x < e ? x : o;
        if (!absent(o == 0, "earlier guild_founded than a founder of record's")) {
            // FA-03a integration: office_from follows the new start_event, so that the figure table's own check
            // (office_from not after the year of start_event), which runs before G8, passes.
            refused("G8",
                    "UPDATE figure SET start_event = " + d(o) + ", office_from = (SELECT year FROM event WHERE id = " +
                        d(o) + "), born = MIN(born, (SELECT year FROM event WHERE id = " + d(o) + ")) WHERE id = " +
                        d(f) + " AND office_from IS NOT NULL; UPDATE figure SET start_event = " + d(o) +
                        " WHERE id = " + d(f) + " AND office_from IS NULL;",
                    "corrupt table 'figure': row " + d(f) + ": founder f" + d(f) + " was not recorded by its founding");
        }
    }
}

TEST_CASE("FA-03 12.2 G9 to G12: the events and their rows") {
    FA03_REQUIRE_INTEGRATED();
    const Base& b = base();
    const std::int64_t e132 = b.w.of("guild_founded").at(0);
    const std::int64_t k = b.w.val(e132, "guild_kind");
    refused("G9", set_value(e132, "guild_kind", k == 1 ? 2 : 1),
            "corrupt table 'event': row " + d(e132) + ": guild_founded e" + d(e132) + " and its guild disagree");
    if (!absent(b.e133_grow == 0, "chapter_opened by growth")) {
        refused("G10", set_value(b.e133_grow, "how", 1),
                "corrupt table 'event': row " + d(b.e133_grow) + ": chapter_opened e" + d(b.e133_grow) +
                    " and its row disagree");
    }
    if (!absent(b.e134 == 0, "guild_driven_out")) {
        refused("G11", set_value(b.e134, "chapters", b.w.val(b.e134, "chapters") + 1),
                "corrupt table 'event': row " + d(b.e134) + ": guild_driven_out e" + d(b.e134) + " and its rows disagree");
    }
    if (!absent(b.e135 == 0, "guild_house_moved")) {
        refused("G12", set_value(b.e135, "opened", 1 - b.w.val(b.e135, "opened")),
                "corrupt table 'event': row " + d(b.e135) + ": guild_house_moved e" + d(b.e135) +
                    " and its houses disagree");
    }
}

TEST_CASE("FA-03 12.1: a schema 17 world is refused") {
    FA03_REQUIRE_INTEGRATED();
    dbtest::TempDir dir("fa03-schema17");
    for (const char* sql : {"PRAGMA user_version = 17", "UPDATE meta SET value = '17' WHERE key = 'schema_version'"}) {
        CAPTURE(std::string(sql));
        const std::string path = dir.file(std::string("w") + (sql[0] == 'P' ? "1" : "2") + ".db");
        dbtest::write_file(path, dbtest::read_file(base().path));
        REQUIRE(worldgen::db::testing::execute_on_file(path, sql).ok());
        const auto r = worldgen::db::WorldReader::open(path);
        REQUIRE_FALSE(r.ok());
        CHECK(r.code() == worldgen::db::ErrorCode::unsupported_schema_version);
        CHECK(r.error().message == "world schema version 17, this build reads 18");
    }
}

TEST_CASE("FA-03 12.1: schema 18's tables and columns") {
    FA03_REQUIRE_INTEGRATED();
    const db::WorldReader r = chrono_test::open_world(base().path);
    CHECK(chrono_test::rows_of(r, "guild_kind").size() == 6U);
    for (const auto& f : chrono_test::rows_of(r, "faction")) CHECK(f.size() == 14U);   // subkind last
}

}  // TEST_SUITE
