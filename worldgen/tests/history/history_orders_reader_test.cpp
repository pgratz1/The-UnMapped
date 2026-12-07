// Spec FA-04 (docs/specs/fa-04-knightly-orders.md r2) 19.2 item 12: the reader checks O1 to O13 of 13.2 on corrupt
// copies of an orders-forced world at 512 (the seed of 0 to 2 that shows the most paths), in both readers
// (HistoryView::load and read_history_tables) with the same first message, equal to the reference port's first
// problem on the corrupt rows and of the check's form; a schema 18 world is refused. A check whose rows the base world
// lacks is reported, not failed. r2: O1, O3 and O7's charge 6 rules on a hunt order (a hunt order without `monster`,
// with fit 0, naming another monster, citing a 88 of another hero). Every case starts with FA04_REQUIRE_INTEGRATED().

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
                 chapter_row_order = 0, chapter_row_since = 0, hunt = 0;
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
                if (x.hunt == 0 && I(*f, 13) == fa04api::HUNT) x.hunt = o;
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
// r2: the first orders-forced world of seeds 0 to 2 at 512 holding a hunt order (seed 0 in the reference's replay).
const Base& hunt_base() {
    static const Base b = [] {
        Base x;
        for (std::uint64_t seed = 0; seed < 3 && x.hunt == 0; ++seed) {
            x = Base{};
            x.path = fa04api::generated(seed, 512, fa04api::forced_content(), "forced");
            x.w = fa04_check::rows_of(x.path);
            for (const auto& [o, f] : x.w.orders) {
                if (x.hunt == 0 && I(*f, 13) == fa04api::HUNT) x.hunt = o;
            }
        }
        return x;
    }();
    return b;
}
bool lacking(std::int64_t id, const char* what) {
    if (id != 0) return false;
    MESSAGE("orders-forced seeds 0 to 2 at 512 hold no " << std::string(what) << ": case not run (reported)");
    return true;
}
std::string corrupt(const std::string& name, const std::string& sql, const Base* from = nullptr) {
    static dbtest::TempDir dir("fa04-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file((from != nullptr ? *from : base()).path));
    REQUIRE_MESSAGE(db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}
// Both readers' first error, equal, equal to the port's first problem, and holding `form`.
void refused(const std::string& name, const std::string& sql, const std::string& form, const Base* from = nullptr) {
    CAPTURE(name);
    CAPTURE(sql);
    const std::string path = corrupt(name, sql, from);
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
std::string set_value(std::int64_t e, const std::string& key, std::int64_t v, const Base* from = nullptr) {
    const Base& b = from != nullptr ? *from : base();
    const std::int64_t kind = b.w.x.w.ev.at(e).kind;
    const std::int64_t seq = b.w.x.w.value_seq.at(kind).at(key);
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

TEST_CASE("FA-04 13.2 r2: O1, O3 and O7 on a hunt order (charge 6)") {
    FA04_REQUIRE_INTEGRATED();
    const Base& b = hunt_base();
    const Base* hb = &b;
    if (lacking(b.hunt, "hunt order")) return;
    const std::int64_t o = b.hunt, e = I(*b.w.orders.at(o), 8), c = I(*b.w.orders.at(o), 3);
    const std::string founded = "order_founded e" + d(e) + " and its order disagree";
    // O1: the subkind no longer the 136's charge
    refused("o1h", "UPDATE faction SET subkind = 5 WHERE id = " + d(o) + ";", "order fa" + d(o) + " columns do not fit its founding", hb);
    // O3: a hunt order is sworn to its realm (type 3), not another
    std::int64_t other = 0;
    for (const auto& [cid, row] : b.w.x.w.civ) {
        (void)row;
        if (cid != c && other == 0) other = cid;
    }
    refused("o3h", "UPDATE relation SET b_id = " + d(other) + " WHERE kind = 'sworn' AND a_type = 7 AND a_id = " + d(o) + ";",
            "sworn row of fa" + d(o) + " does not fit its oath", hb);
    // O7: fit 0; no `monster`; another monster named; a cause that is another hero's slaying
    refused("o7h-fit", set_value(e, "fit", 0, hb), founded, hb);
    const std::int64_t mseq = b.w.x.w.role_seq.at(fa04api::K_FOUNDED).at("monster");
    refused("o7h-monster", "DELETE FROM event_participant WHERE event = " + d(e) + " AND role = " + d(mseq) + ";", founded, hb);
    const std::int64_t slay = b.w.causes(e).at(0), m = b.w.one(e, "monster"), hero = b.w.one(slay, "hero");
    std::int64_t other_m = 0, other_slay = 0;
    for (const std::int64_t q : b.w.of("monster_slain_by_hero")) {
        if (other_m == 0 && b.w.one(q, "monster") != m) other_m = b.w.one(q, "monster");
        if (other_slay == 0 && q < e && q != slay && b.w.one(q, "hero") != hero) other_slay = q;
    }
    if (!lacking(other_m, "second slain monster")) {
        refused("o7h-other-monster", "UPDATE event_participant SET entity_id = " + d(other_m) + " WHERE event = " + d(e) +
                                         " AND role = " + d(mseq) + ";",
                founded, hb);
    }
    if (!lacking(other_slay, "slaying by another hero before the hunt order")) {
        refused("o7h-other-hero", "UPDATE event_cause SET cause = " + d(other_slay) + " WHERE event = " + d(e) + ";", founded, hb);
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
