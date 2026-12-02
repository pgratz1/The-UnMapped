// Spec P5-11b (docs/specs/p5-11b-dark-deed.md r1) test 14 item 5: each reader check of 8 on a corrupt copy of an
// artifacts-small world (P5-11 4.6 with every deed weight 1000) at 512, in both readers (HistoryView::load and
// read_history_tables) with the same first message, compared whole (8 gives every reason in full); and the
// allowances of 8.4 (a `served` row closed by an exiled naming the figure; a figure of status 2 named by an exiled of
// driven 3 or 4): the base world reads. A case whose event is absent from seeds 0 to 9 is reported and not run. Every
// case starts with P511B_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "p3_04_engine_api.hpp"
#include "p5_11_property_common.hpp"
#include "p5_11b_checks.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/history/digest.hpp"

namespace {

namespace db = worldgen::db;
namespace h = worldgen::history;
using p511_check::I;
std::string n(std::int64_t v) { return std::to_string(v); }

// The first artifacts-small world of seeds 0 to 9 at 512 with a tyranny; in it (0 when absent) a deed betrayal (motive
// 4), a betrayal of another motive, a deed exile (driven 3 or 4), a claimant's exile (driven 0), an expulsion of turned
// 0 and a figure_died after an event 119.
struct Base {
    std::string path;
    std::int64_t tyranny = 0, k117 = 0, betray4 = 0, betray_other = 0, exile_deed = 0, exile_claimant = 0,
                 expel_plain = 0, died = 0, cast = 0, other_117 = 0, other_figure = 0;
};
const Base& base() {
    static const Base b = [] {
        Base out;
        for (std::uint64_t seed = 0; seed < 10 && out.path.empty(); ++seed) {
            const std::string path = p511bapi::generated(seed, 512, p511bapi::artifacts_small(), "small");
            const p511_check::World w = artifacts_prop::rows_of(path);
            const auto t = w.of("tyranny");
            if (t.empty()) continue;
            Base x;
            x.path = path;
            x.tyranny = t.front();
            for (const std::int64_t e : w.causes(x.tyranny)) {
                if (w.key(e) == "artifact_corrupted") x.k117 = e;
            }
            for (const std::int64_t e : w.of("alliance_betrayed")) {
                if (w.val(e, "motive") == p511bapi::MOTIVE_TURNED && x.betray4 == 0) x.betray4 = e;
                if (w.val(e, "motive") != p511bapi::MOTIVE_TURNED && x.betray_other == 0) x.betray_other = e;
            }
            for (const std::int64_t e : w.of("exiled")) {
                const std::int64_t v = w.val(e, "driven");
                if ((v == 3 || v == 4) && x.exile_deed == 0) x.exile_deed = e;
                if (v == 0 && x.exile_claimant == 0) x.exile_claimant = e;
            }
            for (const std::int64_t e : w.of("people_expelled")) {
                if (w.val(e, "turned") == 0 && x.expel_plain == 0) x.expel_plain = e;
            }
            const auto casts = w.of("artifact_cast_out");
            if (!casts.empty()) {
                x.cast = casts.front();
                for (const std::int64_t e : w.of("figure_died")) {
                    if (e > x.cast && x.died == 0) x.died = e;
                }
            }
            // a 117 of another realm, before the plain betrayal (for the citation of check 3)
            if (x.betray_other != 0) {
                for (const std::int64_t e : w.of("artifact_corrupted")) {
                    if (e < x.betray_other && w.one(e, "civilization") != w.one(x.betray_other, "betrayer")) x.other_117 = e;
                }
            }
            const std::int64_t c = w.one(x.tyranny, "civilization");
            for (const auto& [f, fr] : w.base.figure) {
                if (I(*fr, 6) != c && x.other_figure == 0) x.other_figure = f;
            }
            out = x;
        }
        REQUIRE_MESSAGE(!out.path.empty(), "no artifacts-small world of seeds 0 to 9 at 512 has a tyranny");
        return out;
    }();
    return b;
}
std::string corrupt(const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("p511b-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(base().path));
    REQUIRE_MESSAGE(worldgen::db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}
std::string first_message(const std::string& name, const std::string& sql) {
    CAPTURE(name);
    const db::WorldReader r = chrono_test::open_world(corrupt(name, sql));
    const auto e = eng::view_error(r);
    REQUIRE_MESSAGE(e.has_value(), "HistoryView::load accepted " << name);
    CHECK(e->code == db::ErrorCode::corrupt_layer);
    const auto t = h::read_history_tables(r);
    REQUIRE_FALSE(t.ok());
    CHECK(t.error().message == e->message);
    return e->message;
}
void refused(const std::string& name, const std::string& sql, const std::string& want) {
    const std::string m = first_message(name, sql);
    CHECK(m == want);
}
std::string pre(std::int64_t e) { return "corrupt table 'event': row " + n(e) + ": "; }
bool absent(std::int64_t e, const char* what) {
    if (e != 0) return false;
    MESSAGE("artifacts-small seeds 0 to 9 at 512 hold no " << what << ": case not run (reported)");
    return true;
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("P5-11b 8: the base world reads in both readers (8.4's allowances) and passes the checks of 8") {
    P511B_REQUIRE_INTEGRATED();
    const Base& b = base();
    const db::WorldReader r = chrono_test::open_world(b.path);
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(h::read_history_tables(r).ok());
    const p511_check::World w = artifacts_prop::rows_of(b.path);
    CHECK(p511b_check::reader_problems(w) == std::vector<std::string>{});
    if (b.exile_deed == 0) MESSAGE("the base world has no deed exile (8.4's allowances not shown)");
}

TEST_CASE("P5-11b 8 item 1: the value deed and its deed event") {
    P511B_REQUIRE_INTEGRATED();
    const Base& b = base();
    refused("D1", "UPDATE event_value SET value = 8 WHERE event = " + n(b.k117) + " AND seq = 2;",
            pre(b.k117) + "artifact_corrupted deed 8 has no deed event");
    // a tyranny's corruption marked as an exile: no exiled cites it (the 117 is checked before its tyranny)
    refused("D2", "UPDATE event_value SET value = 6 WHERE event = " + n(b.k117) + " AND seq = 2;",
            pre(b.k117) + "artifact_corrupted deed 6 has no deed event");
}

TEST_CASE("P5-11b 8 item 2: a tyranny follows its corruption") {
    P511B_REQUIRE_INTEGRATED();
    const Base& b = base();
    const p511_check::World w = artifacts_prop::rows_of(b.path);
    const std::int64_t tau = w.val(b.k117, "temper");
    const std::int64_t bad_act = tau == 1 ? 3 : 1;   // an act of the other temper
    refused("T1", "UPDATE event_value SET value = " + n(bad_act) + " WHERE event = " + n(b.tyranny) + " AND seq = 1;",
            pre(b.tyranny) + "tyranny does not follow its corruption");
    if (b.other_figure != 0 && w.one(b.tyranny, "ruler") != 0) {
        refused("T2", "UPDATE event_participant SET entity_id = " + n(b.other_figure) + " WHERE event = " +
                          n(b.tyranny) + " AND role = 2;",
                pre(b.tyranny) + "tyranny does not follow its corruption");
    } else {
        MESSAGE("the tyranny names no ruler: case T2 not run");
    }
}

TEST_CASE("P5-11b 8 item 3: alliance_betrayed's motive and its corruption") {
    P511B_REQUIRE_INTEGRATED();
    const Base& b = base();
    if (absent(b.betray_other, "betrayal of motive 0 to 3")) return;
    refused("B1", "UPDATE event_value SET value = 4 WHERE event = " + n(b.betray_other) + " AND seq = 1;",
            pre(b.betray_other) + "alliance_betrayed motive 4 and its corruption disagree");
    if (absent(b.other_117, "event 117 before the plain betrayal")) return;
    const p511_check::World w = artifacts_prop::rows_of(b.path);
    refused("B2", "INSERT INTO event_cause VALUES (" + n(b.betray_other) + ", " + n(b.other_117) + ");",
            pre(b.betray_other) + "alliance_betrayed motive " + n(w.val(b.betray_other, "motive")) +
                " and its corruption disagree");
}

TEST_CASE("P5-11b 8 item 4: exiled's value driven and its causes") {
    P511B_REQUIRE_INTEGRATED();
    const Base& b = base();
    if (!absent(b.exile_claimant, "claimant's exile")) {
        refused("X1", "UPDATE event_value SET value = 3 WHERE event = " + n(b.exile_claimant) + " AND seq = 2;",
                pre(b.exile_claimant) + "exiled driven 3 and its causes disagree");
        refused("X2", "UPDATE event_value SET value = 2 WHERE event = " + n(b.exile_claimant) + " AND seq = 2;",
                pre(b.exile_claimant) + "exiled driven 2 and its causes disagree");
    }
    if (!absent(b.exile_deed, "deed exile")) {
        const p511_check::World w = artifacts_prop::rows_of(b.path);
        const std::int64_t other = w.val(b.exile_deed, "driven") == 3 ? 4 : 3;   // not the figure's role
        refused("X3", "UPDATE event_value SET value = " + n(other) + " WHERE event = " + n(b.exile_deed) + " AND seq = 2;",
                pre(b.exile_deed) + "exiled driven " + n(other) + " and its causes disagree");
    }
}

TEST_CASE("P5-11b 8 items 5 and 6: people_expelled's turned; no figure_died cites a casting out") {
    P511B_REQUIRE_INTEGRATED();
    const Base& b = base();
    if (!absent(b.expel_plain, "expulsion of turned 0")) {
        refused("E1", "UPDATE event_value SET value = 1 WHERE event = " + n(b.expel_plain) + " AND seq = 4;",
                pre(b.expel_plain) + "people_expelled turned and its causes disagree");
    }
    if (!absent(b.died, "figure_died after an event 119")) {
        refused("F1", "INSERT INTO event_cause VALUES (" + n(b.died) + ", " + n(b.cast) + ");",
                pre(b.died) + "figure_died cites a deed of its life");   // FA-01 15.2 V13 replaces the text
    }
}

}  // TEST_SUITE
