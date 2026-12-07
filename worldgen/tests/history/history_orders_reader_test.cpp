// Spec FA-04 (docs/specs/fa-04-knightly-orders.md r1) 19.2 item 12: the reader checks O1 to O13 of 13.2 on corrupt
// copies of an orders-forced world at 512 (the seed of 0 to 2 that shows the most paths), in both readers
// (HistoryView::load and read_history_tables) with the same first message, equal to the reference port's first
// problem on the corrupt rows and of the check's form; a schema 18 world is refused. A check whose rows the base world
// lacks is reported, not failed. Every case starts with FA04_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "../db_test_support.hpp"
#include "fa_04_checks.hpp"
#include "p3_04_engine_api.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/history/digest.hpp"

namespace {

namespace db = worldgen::db;
namespace wh = worldgen::history;
using fa03_f::d;
using p508_check::I;
using p508_check::null_at;

struct Base {
    std::string path;
    fa04_check::World w;
    std::int64_t serving = 0, border = 0, town_seat = 0, f136 = 0, f137 = 0, lost0 = 0, watch = 0, f140 = 0, f141 = 0,
                 chapter_row_order = 0, chapter_row_since = 0;
};
const Base& base() {
    static const Base b = [] {
        Base best;
        int best_n = -1;
        for (std::uint64_t seed = 0; seed < 3; ++seed) {
            Base x;
            x.path = fa04api::generated(seed, 512, fa04api::forced_content(), "forced");
            x.w = fa04_check::rows_of(x.path);
            for (const auto& [o, f] : x.w.orders) {
                if (x.serving == 0 && I(*f, 12) == fa04api::SERVING) x.serving = o;
                if (x.border == 0 && I(*f, 13) == 1 && I(*f, 12) == fa04api::SERVING) x.border = o;
            }
            for (const auto& [sid, s] : x.w.seats) {
                if (x.town_seat == 0 && I(*s, 6) != 0 && x.w.key(I(*s, 10)) == "order_founded") x.town_seat = sid;
            }
            const auto first = [&](const char* k) { const auto es = x.w.of(k); return es.empty() ? std::int64_t{0} : es[0]; };
            x.f136 = first("order_founded");
            x.f137 = first("order_fought");
            x.f140 = first("order_master");
            x.f141 = first("order_chapter");
            for (const std::int64_t e : x.w.of("order_seat_lost")) {
                if (x.lost0 == 0 && x.w.v(e, "outcome") == 0) x.lost0 = e;
            }
            for (const std::int64_t e : x.w.of("order_bereft")) {
                if (x.watch == 0 && x.w.v(e, "outcome") == 0) x.watch = e;
            }
            const int k = (x.serving != 0) + (x.border != 0) + (x.town_seat != 0) + (x.f137 != 0) + (x.lost0 != 0) +
                          (x.watch != 0) + (x.f140 != 0) + (x.f141 != 0);
            if (k > best_n) {
                best_n = k;
                best = std::move(x);
            }
        }
        return best;
    }();
    return b;
}
bool lacking(std::int64_t id, const char* what) {
    if (id != 0) return false;
    MESSAGE("orders-forced seeds 0 to 2 at 512 hold no " << std::string(what) << ": case not run (reported)");
    return true;
}
std::string corrupt(const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("fa04-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(base().path));
    REQUIRE_MESSAGE(db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}
// Both readers' first error, equal, equal to the port's first problem, and holding `form`.
void refused(const std::string& name, const std::string& sql, const std::string& form) {
    CAPTURE(name);
    CAPTURE(sql);
    const std::string path = corrupt(name, sql);
    const db::WorldReader r = chrono_test::open_world(path);
    const auto e = eng::view_error(r);
    REQUIRE_MESSAGE(e.has_value(), "HistoryView::load accepted " << name);
    CHECK(e->code == db::ErrorCode::corrupt_layer);
    const auto t = wh::read_history_tables(r);
    REQUIRE_FALSE(t.ok());
    CHECK(t.error().message == e->message);
    const auto port = fa04_check::reader_problems(fa04_check::rows_of(path), true);
    REQUIRE_FALSE(port.empty());
    CHECK(e->message == port[0]);
    CHECK_MESSAGE(e->message.find(form) != std::string::npos, e->message);
}
std::string set_value(std::int64_t e, const std::string& key, std::int64_t v) {
    const std::int64_t kind = base().w.x.w.ev.at(e).kind;
    const std::int64_t seq = base().w.x.w.value_seq.at(kind).at(key);
    return "UPDATE event_value SET value = " + d(v) + " WHERE event = " + d(e) + " AND seq = " + d(seq) + ";";
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-04 13.2: the base world passes O1 to O13 in both readers and the port") {
    FA04_REQUIRE_INTEGRATED();
    const db::WorldReader r = chrono_test::open_world(base().path);
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(wh::read_history_tables(r).ok());
    CHECK(fa04_check::reader_problems(base().w) == std::vector<std::string>{});
}

TEST_CASE("FA-04 13.2 O1 to O4: faction rows and the sworn and serves rows") {
    FA04_REQUIRE_INTEGRATED();
    const Base& b = base();
    if (!lacking(b.serving, "serving order")) {
        refused("o1", "UPDATE faction SET founded_year = founded_year + 1 WHERE id = " + d(b.serving) + ";",
                "order fa" + d(b.serving) + " columns do not fit its founding");
        refused("o2", "UPDATE faction SET status = 3 WHERE id = " + d(b.serving) + ";",
                "order fa" + d(b.serving) + " state does not fit its events");
    }
    if (!lacking(b.border, "serving border order")) {
        const std::int64_t c = I(*b.w.orders.at(b.border), 3);
        std::int64_t other = 0;
        for (const auto& [cid, row] : b.w.x.w.civ) {
            (void)row;
            if (cid != c && other == 0) other = cid;
        }
        refused("o3", "UPDATE relation SET b_id = " + d(other) + " WHERE kind = 'sworn' AND a_type = 7 AND a_id = " +
                          d(b.border) + ";",
                "sworn row of fa" + d(b.border) + " does not fit its oath");
        refused("o4", "UPDATE relation SET b_id = " + d(other) + " WHERE kind = 'serves' AND a_type = 7 AND a_id = " +
                          d(b.border) + " AND until IS NULL;",
                "serves row of fa" + d(b.border) + " does not fit its events");
    }
}

TEST_CASE("FA-04 13.2 O5, O6: an order's chapter row and a seat") {
    FA04_REQUIRE_INTEGRATED();
    const Base& b = base();
    if (!lacking(b.f141, "141")) {
        const std::int64_t o = b.w.one(b.f141, "order");
        refused("o5", "UPDATE relation SET since_event = " + d(I(*b.w.orders.at(o), 8)) +
                          " WHERE kind = 'chapter' AND a_type = 7 AND since_event = " + d(b.f141) + ";",
                "order chapter since_event " + d(I(*b.w.orders.at(o), 8)) + " does not open it");
    }
    if (!lacking(b.town_seat, "town seat")) {
        refused("o6", "UPDATE site SET settlement = 0 WHERE id = " + d(b.town_seat) + ";",
                "order seat si" + d(b.town_seat) + " does not fit its events");
    }
}

TEST_CASE("FA-04 13.2 O7 to O12: the events 136 to 141") {
    FA04_REQUIRE_INTEGRATED();
    const Base& b = base();
    if (!lacking(b.f136, "136")) {
        refused("o7", set_value(b.f136, "fit", (b.w.v(b.f136, "fit") + 1) % 3),
                "order_founded e" + d(b.f136) + " and its order disagree");
    }
    if (!lacking(b.f137, "137")) {
        refused("o8", set_value(b.f137, "won", 1 - b.w.v(b.f137, "won")), "order_fought e" + d(b.f137) + " and its battle disagree");
    }
    if (!lacking(b.lost0, "138 with outcome 0")) {
        refused("o9", set_value(b.lost0, "outcome", 1), "order_seat_lost e" + d(b.lost0) + " and its seat disagree");
    }
    if (!lacking(b.watch, "139 with outcome 0")) {
        refused("o10", set_value(b.watch, "outcome", 2), "order_bereft e" + d(b.watch) + " and its rows disagree");
    }
    if (!lacking(b.f140, "140")) {
        refused("o11", set_value(b.f140, "fit", 3 - b.w.v(b.f140, "fit")), "order_master e" + d(b.f140) + " and its figure disagree");
    }
    if (!lacking(b.f141, "141")) {
        const std::int64_t seq = b.w.x.w.role_seq.at(fa04api::K_CHAPTER).at("god");
        refused("o12", "UPDATE event_participant SET entity_id = entity_id % 15 + 1 WHERE event = " + d(b.f141) +
                           " AND role = " + d(seq) + ";",
                "order_chapter e" + d(b.f141) + " and its row disagree");
    }
}

TEST_CASE("FA-04 13.2 O13: the status at E against the rows") {
    FA04_REQUIRE_INTEGRATED();
    const Base& b = base();
    if (!lacking(b.serving, "serving order")) {
        refused("o13", "UPDATE faction SET status = 4 WHERE id = " + d(b.serving) + ";",
                "order fa" + d(b.serving) + " status 4 does not fit its rows at the end");
    }
}

TEST_CASE("FA-04 13.1: a schema 18 world is refused") {
    FA04_REQUIRE_INTEGRATED();
    const std::string path = corrupt("schema18", "UPDATE meta SET value = '18' WHERE key = 'schema_version'; PRAGMA user_version = 18;");
    const auto r = db::WorldReader::open(path);
    REQUIRE_FALSE(r.ok());
    CHECK_MESSAGE(r.error().message.find("world schema version 18, this build reads 19") != std::string::npos,
                  r.error().message);
}

}  // TEST_SUITE
