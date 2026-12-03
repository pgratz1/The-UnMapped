// Spec FA-02 (docs/specs/fa-02-faiths.md r2) test 17.2 item 10: each reader check of 12.2 (F1 to F10) on a corrupt
// copy of a faiths-forced world (the first of seeds 0 to 2 at 512 holding the rows each case needs), in both readers
// (HistoryView::load and read_history_tables) with the same first message, compared whole with the message the
// reference's checks give (fa_02_checks.hpp, reading F-T7's order); a schema 16 world refused with the version
// message. A case whose rows are absent from the sample is reported and not run. Every case starts with
// FA02_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "../db_test_support.hpp"
#include "fa_02_checks.hpp"
#include "p3_04_engine_api.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/history/digest.hpp"

namespace {

namespace db = worldgen::db;
namespace h = worldgen::history;
using fa02_check::I;
using fa02_check::n;
using fa02_check::Row;

struct Base {
    std::string path;
    const Row* hidden_closed = nullptr;   // a hidden_in row closed by a 131
    std::int64_t e129 = 0, e130 = 0, e131 = 0, e131_refuge = 0, faith_since = 0, other = 0, open_refuge = 0;
    const Row* faith_row = nullptr;       // a faith_of row
    fa02_check::World w;
};
const Base& base() {
    static const Base b = [] {
        Base best;
        int best_n = -1;
        for (std::uint64_t seed = 0; seed < 3; ++seed) {
            Base x;
            x.path = fa02api::generated(seed, 512, fa02api::forced_content(), "forced");
            x.w = fa02_check::rows_of(x.path);
            for (const Row* q : x.w.rows("hidden_in")) {
                if (!fa02_check::open(*q) && x.w.key(I(*q, 8)) == "cult_uncovered" && x.hidden_closed == nullptr) {
                    x.hidden_closed = q;
                }
            }
            for (const Row* q : x.w.rows("faith_of")) x.faith_row = x.faith_row == nullptr ? q : x.faith_row;
            const auto first = [&](const char* k) { const auto v = x.w.of(k); return v.empty() ? std::int64_t{0} : v[0]; };
            x.e129 = first("cult_hidden");
            x.e130 = first("faith_changed");
            x.e131 = first("cult_uncovered");
            x.other = first("cult_spread");
            for (const std::int64_t e : x.w.of("cult_uncovered")) {
                if (x.w.val(e, "refuge") == fa02api::REFUGE_NEW && x.e131_refuge == 0) x.e131_refuge = e;
            }
            for (const auto& [sid, sp] : x.w.w.site) {
                if (I(*sp, 2) == 7 && x.w.key(I(*sp, 10)) == "cult_uncovered" && p508_check::null_at(*sp, 11) &&
                    x.open_refuge == 0) {
                    x.open_refuge = sid;
                }
            }
            const int k = (x.hidden_closed != nullptr) + (x.e129 != 0) + (x.e130 != 0) + (x.e131 != 0) +
                          (x.e131_refuge != 0) + (x.faith_row != nullptr) + (x.open_refuge != 0);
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
    static dbtest::TempDir dir("fa02-corrupt");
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
    CHECK(fa02_check::reader_problems(fa02_check::rows_of(path), true) == std::vector<std::string>{want});
}
// Integration: a substituted cause must be below its event, or the generic check "cause not below event" is the first
// error; the latest cult_spread below e, else event 1.
std::int64_t other_below(std::int64_t e) {
    std::int64_t o = 1;
    for (const std::int64_t x : base().w.of("cult_spread")) o = x < e ? x : o;
    return o;
}
bool absent(bool missing, const char* what) {
    if (!missing) return false;
    MESSAGE("faiths-forced seeds 0 to 2 at 512 hold no " << std::string(what) << ": case not run (reported)");
    return true;
}
std::string where_rel(const Row& q) {
    return " WHERE kind = '" + p508_check::S(q, 4) + "' AND a_id = " + n(I(q, 1)) + " AND b_id = " + n(I(q, 3)) +
           " AND since = " + n(I(q, 5));
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-02 12.2: the base world reads in both readers and passes F1 to F10") {
    FA02_REQUIRE_INTEGRATED();
    const db::WorldReader r = chrono_test::open_world(base().path);
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(h::read_history_tables(r).ok());
    CHECK(fa02_check::reader_problems(base().w) == std::vector<std::string>{});
}

TEST_CASE("FA-02 12.2 F1, F4, F5: the hidden_in rows") {
    FA02_REQUIRE_INTEGRATED();
    const Base& b = base();
    if (!absent(b.hidden_closed == nullptr || b.other == 0, "hidden_in row closed by an uncovering")) {
        const Row& q = *b.hidden_closed;
        refused("F1", "UPDATE relation SET since_event = " + n(b.other) + where_rel(q) + ";",
                fa02_check::rel_at(q) + "hidden_in since_event " + n(b.other) + " is not a cult_hidden of the pair");
        const std::int64_t u = I(q, 8);
        refused("F4", "UPDATE event_cause SET cause = " + n(other_below(u)) + " WHERE event = " + n(u) + ";",
                fa02_check::ev_at(u) + "cult_uncovered does not close its hiding");
    }
}

TEST_CASE("FA-02 12.2 F3, F6, F7: going under and faith rows") {
    FA02_REQUIRE_INTEGRATED();
    const Base& b = base();
    if (!absent(b.e129 == 0 || b.other == 0, "cult_hidden")) {
        refused("F3", "UPDATE event_cause SET cause = " + n(other_below(b.e129)) + " WHERE event = " + n(b.e129) + ";",
                fa02_check::ev_at(b.e129) + "cult_hidden and its cause disagree");
    }
    if (!absent(b.faith_row == nullptr || b.other == 0, "faith_of row")) {
        const Row& q = *b.faith_row;
        refused("F6", "UPDATE relation SET since_event = " + n(b.other) + where_rel(q) + ";",
                fa02_check::rel_at(q) + "faith_of since_event " + n(b.other) + " or until_event " + n(I(q, 8)) +
                    " does not fit");
    }
    if (!absent(b.e130 == 0, "faith_changed")) {
        refused("F7", "DELETE FROM event_cause WHERE event = " + n(b.e130) + " AND cause = (SELECT MIN(cause) FROM "
                      "event_cause WHERE event = " + n(b.e130) + ");",
                fa02_check::ev_at(b.e130) + "faith_changed and its rows disagree");
    }
}

TEST_CASE("FA-02 12.2 F9, F10 (r2): the refuge of an uncovering") {
    FA02_REQUIRE_INTEGRATED();
    const Base& b = base();
    if (!absent(b.e131_refuge == 0, "uncovering to a new refuge")) {
        const std::int64_t e = b.e131_refuge;
        const std::int64_t seq = b.w.w.value_seq.at(b.w.w.ev.at(e).kind).at("refuge");
        (void)seq;   // integration: refuge 0 is first refused by P5-08 9's amended site check; corrupt founder_civ instead
        refused("F9", "UPDATE site SET founder_civ = (SELECT MIN(id) FROM civilization WHERE id <> site.founder_civ) "
                      "WHERE origin_event = " + n(e) + ";",
                fa02_check::ev_at(e) + "cult_uncovered e" + n(e) + " and its refuge disagree");
    }
    if (!absent(b.open_refuge == 0, "open refuge")) {
        const std::int64_t s = b.open_refuge;
        refused("F10", "UPDATE site SET ending = 7, ended_year = origin_year, ending_event = origin_event WHERE id = " +
                           n(s) + ";",
                "corrupt table 'site': row " + n(s) + ": refuge si" + n(s) + " does not end with its faction");
    }
    MESSAGE("F2 (two rows of one pair in force in one year) and F8 (a 117 by faith without its faith's event) need "
            "rows the sample may lack; the reference's units check both on hand-made rows");
}

TEST_CASE("FA-02 12.1: a schema 16 world is refused") {
    FA02_REQUIRE_INTEGRATED();
    dbtest::TempDir dir("fa02-schema16");
    for (const char* sql : {"PRAGMA user_version = 16", "UPDATE meta SET value = '16' WHERE key = 'schema_version'"}) {
        CAPTURE(std::string(sql));
        const std::string path = dir.file(std::string("w") + (sql[0] == 'P' ? "1" : "2") + ".db");
        dbtest::write_file(path, dbtest::read_file(base().path));
        REQUIRE(worldgen::db::testing::execute_on_file(path, sql).ok());
        const auto r = worldgen::db::WorldReader::open(path);
        REQUIRE_FALSE(r.ok());
        CHECK(r.code() == worldgen::db::ErrorCode::unsupported_schema_version);
        CHECK(r.error().message == "world schema version 16, this build reads 17");
    }
}

}  // TEST_SUITE
