// Spec P5-11a (docs/specs/p5-11a-artifact-followups.md r1) test 16 item 6: each reader check of 11 (kind 119) and of
// 6.3 (the value gift of kind 111) on a corrupt copy of an artifacts-small-a world (P5-11 4.6 with 9's three edits), in
// both readers (HistoryView::load and read_history_tables) with the same first message, compared whole (11 gives every
// reason in full); and the two allowances: a ruled row whose record event is a 119 (P5-06's check on a ruler named by
// the deed) and a holding of state 4 opened by a 119 (P5-11's holding check) are read. Every case starts with
// P511A_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "p3_04_engine_api.hpp"
#include "p5_11_property_common.hpp"
#include "p5_11a_checks.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/history/digest.hpp"

namespace {

namespace db = worldgen::db;
namespace h = worldgen::history;
using p511_check::I;
std::string n(std::int64_t v) { return std::to_string(v); }

// An artifacts-small-a world of seeds 0 to 9 at 512 with a ruler's event 119 after a corruption (three causes), a
// ruler's 119 with no earlier corruption, a bearer's 119, an evil god's artifact_made, a god of another camp, a
// settlement and a living ruler of another realm at the first 119's year.
struct Base {
    std::string path;
    std::int64_t after = 0, first = 0, bearer = 0, evil_made = 0, good_god = 0, other_ruler = 0, stl = 0;
    std::int64_t after_corruption = 0;   // the corruption cause of `after`
    bool named_by_deed = false;
};
const Base& base() {
    static const Base b = [] {
        Base out;
        for (std::uint64_t seed = 0; seed < 10 && out.path.empty(); ++seed) {
            const std::string path = p511aapi::generated(seed, 512, p511aapi::artifacts_small_a(), "small-a");
            const p511_check::World w = artifacts_prop::rows_of(path);
            Base x;
            for (const std::int64_t e : w.of("artifact_cast_out")) {
                const std::int64_t a = w.one(e, "artifact");
                const auto prior = p511a_check::corruptions_of(w, a, e);
                if (w.val(e, "role") == 1 && !prior.empty() && w.causes(e).size() >= 2U && x.after == 0) {
                    x.after = e;
                    x.after_corruption = prior.back();
                }
                if (w.val(e, "role") == 1 && prior.empty() && x.first == 0) x.first = e;
                if (w.val(e, "role") != 1 && x.bearer == 0) x.bearer = e;
            }
            for (const std::int64_t e : w.of("artifact_made")) {
                const std::int64_t g = w.one(e, "god");
                if (g != 0 && p511a_check::god_camp(w, g) == 2 && x.evil_made == 0) x.evil_made = e;
            }
            for (const auto& [g, gr] : w.base.god) {
                if (I(*gr, 2) != 2 && x.good_god == 0) x.good_god = g;
            }
            if (x.first != 0) {
                const std::int64_t c = w.one(x.first, "civilization"), y = w.year(x.first);
                for (const auto& [f, fr] : w.base.figure) {
                    const bool alive = I(*fr, 7) <= y && (p511_check::null_at(*fr, 10) || I(*fr, 10) >= y);
                    if (I(*fr, 3) == 1 && I(*fr, 6) != c && alive && x.other_ruler == 0) x.other_ruler = f;
                }
                const auto* h1 = p511a_check::opened_by(w, w.one(x.first, "artifact"), x.first);
                for (const auto& [s, sr] : w.base.stl) {
                    if (h1 != nullptr && (I(*sr, 2) != I(*h1, 10) || I(*sr, 3) != I(*h1, 11)) && x.stl == 0) x.stl = s;
                }
            }
            for (const p511_check::Row& q : w.base.rows("relation")) {
                if (p511_check::S(q, 4) == "ruled" && w.key(I(q, 7)) == "artifact_cast_out") x.named_by_deed = true;
            }
            if (x.after && x.first && x.bearer && x.evil_made && x.good_god && x.other_ruler && x.stl) {
                x.path = path;
                out = x;
            }
        }
        REQUIRE_MESSAGE(!out.path.empty(), "no artifacts-small-a world of seeds 0 to 9 at 512 has a ruler's 119 after a "
                                           "corruption and one before any, a bearer's 119 and an evil god's making");
        return out;
    }();
    return b;
}
std::string corrupt(const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("p511a-corrupt");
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

}  // namespace

TEST_SUITE("history") {

TEST_CASE("P5-11a 11, 6.3: the base world reads in both readers (the allowances of 11's last paragraph)") {
    P511A_REQUIRE_INTEGRATED();
    const Base& b = base();
    const db::WorldReader r = chrono_test::open_world(b.path);
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(h::read_history_tables(r).ok());
    const p511_check::World w = artifacts_prop::rows_of(b.path);
    CHECK(p511a_check::reader_problems(w) == std::vector<std::string>{});
    if (!b.named_by_deed) MESSAGE("the base world has no ruled row whose record event is a 119 (allowance not shown)");
}

TEST_CASE("P5-11a 11 items 1 and 2: the role and the evil god") {
    P511A_REQUIRE_INTEGRATED();
    const Base& b = base();
    const std::string e = n(b.first);
    refused("C1", "UPDATE event_value SET value = 3 WHERE event = " + e + " AND seq = 1;",
            pre(b.first) + "artifact_cast_out role 3 is not the figure's");
    const p511_check::World w = artifacts_prop::rows_of(b.path);
    refused("C2", "UPDATE event_participant SET entity_id = " + n(b.good_god) + " WHERE event = " + e + " AND role = 3;",
            pre(b.first) + "artifact_cast_out: ar" + n(w.one(b.first, "artifact")) + " is not of an evil god");
}

TEST_CASE("P5-11a 11 items 3 and 4: the holding closed and the definite place opened") {
    P511A_REQUIRE_INTEGRATED();
    const Base& b = base();
    const p511_check::World w = artifacts_prop::rows_of(b.path);
    const std::int64_t a = w.one(b.first, "artifact"), c = w.one(b.first, "civilization"), f = w.one(b.first, "figure");
    const std::string e = n(b.first), as = n(a);
    // the closed holding: borne instead of kept (the holder a figure; P5-11's holding checks pass)
    refused("C3", "UPDATE artifact_holding SET state = 2, holder_type = 6, holder = " + n(f) +
                      " WHERE artifact = " + as + " AND until_event = " + e + ";",
            pre(b.first) + "artifact_cast_out: ar" + as + " not held by c" + n(c) + " or f" + n(f) + " before e" + e);
    refused("C4a", "UPDATE artifact_holding SET settlement = " + n(b.stl) + " WHERE artifact = " + as + " AND event = " +
                       e + ";",
            pre(b.first) + "artifact_cast_out: ar" + as + " not lost by e" + e + " at a definite place");
    refused("C4b", "UPDATE artifact_holding SET region = (SELECT MIN(id) FROM region WHERE id <> artifact_holding.region) "
                   "WHERE artifact = " + as + " AND event = " + e + ";",
            pre(b.first) + "artifact_cast_out: ar" + as + " not lost by e" + e + " at a definite place");
}

TEST_CASE("P5-11a 11 items 5 and 6: the figure of the realm and the causes") {
    P511A_REQUIRE_INTEGRATED();
    const Base& b = base();
    const p511_check::World w = artifacts_prop::rows_of(b.path);
    const std::string e = n(b.first);
    const std::int64_t c = w.one(b.first, "civilization");
    refused("C5", "UPDATE event_participant SET entity_id = " + n(b.other_ruler) + " WHERE event = " + e + " AND role = 4;",
            pre(b.first) + "artifact_cast_out: f" + n(b.other_ruler) + " not of c" + n(c) + " at e" + e);
    const std::int64_t a = w.one(b.after, "artifact");
    refused("C6", "DELETE FROM event_cause WHERE event = " + n(b.after) + " AND cause = " + n(b.after_corruption) + ";",
            pre(b.after) + "artifact_cast_out: ar" + n(a) + " does not cite its holding, making and last corruption");
}

TEST_CASE("P5-11a 6.3: the value gift of kind 111 against maker_kind and the god's camp") {
    P511A_REQUIRE_INTEGRATED();
    const Base& b = base();
    refused("G1", "UPDATE event_value SET value = 2 WHERE event = " + n(b.evil_made) + " AND seq = 3;",
            pre(b.evil_made) + "artifact_made gift 2 does not match maker_kind and the god's camp");
    const p511_check::World w = artifacts_prop::rows_of(b.path);
    for (const std::int64_t e : w.of("artifact_made")) {
        if (w.val(e, "maker_kind") == 1) {
            refused("G2", "UPDATE event_value SET value = 3 WHERE event = " + n(e) + " AND seq = 3;",
                    pre(e) + "artifact_made gift 3 does not match maker_kind and the god's camp");
            break;
        }
    }
}

}  // TEST_SUITE
