// Spec FA-01 (docs/specs/fa-01-vassalage.md r2) test 20.2 item 12: each reader check of 15.2 (V1 to V13) on a corrupt
// copy of a vassalage-small world (the first of seeds 0 to 9 at 512 holding the events each case needs), in both
// readers (HistoryView::load and read_history_tables) with the same first message, compared whole. A case whose
// event is absent from the sample is reported and not run. Every case starts with FA01_REQUIRE_INTEGRATED().

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "fa_01_checks.hpp"
#include "p3_04_engine_api.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/history/digest.hpp"

namespace {

namespace db = worldgen::db;
namespace h = worldgen::history;
using fa01_check::I;
std::string n(std::int64_t v) { return std::to_string(v); }

struct Base {
    std::string path;
    std::int64_t sub0 = 0, sub1 = 0, trib = 0, joined = 0, refused_counted = 0, rebelled = 0, freed2 = 0, absorbed = 0,
                 ceded = 0, renamed = 0, blight = 0, died = 0;
    std::int64_t row_v = 0, row_o = 0, row_since = 0, row_until_event = 0, row_since_event = 0;   // a closed vassal row
    std::int64_t open_v = 0, open_since = 0;                                 // a vassal with a closed row and a later one
    std::int64_t other_civ = 0;
};
const Base& base() {
    static const Base b = [] {
        Base best;
        std::int64_t best_n = -1;
        for (std::uint64_t seed = 0; seed < 10; ++seed) {
            Base x;
            x.path = fa01api::generated(seed, 512, fa01api::small_content(), "small");
            const fa01_check::World w = fa01_check::rows_of(x.path);
            for (const std::int64_t e : w.of("vassal_submitted")) {
                if (w.val(e, "how") == 0 && x.sub0 == 0) x.sub0 = e;
                if (w.val(e, "how") == 1 && x.sub1 == 0) x.sub1 = e;
            }
            for (const std::int64_t e : w.of("vassal_tribute")) {
                if (w.val(e, "forfeit") == 0 && x.trib == 0) x.trib = e;
            }
            for (const std::int64_t e : w.of("vassal_joined_war")) x.joined = x.joined == 0 ? e : x.joined;
            for (const std::int64_t e : w.of("vassal_refused")) {
                if (w.val(e, "counted") == 1 && x.refused_counted == 0) x.refused_counted = e;
            }
            for (const std::int64_t e : w.of("vassal_rebelled")) x.rebelled = x.rebelled == 0 ? e : x.rebelled;
            for (const std::int64_t e : w.of("vassal_freed")) {
                if (w.val(e, "how") == 2 && x.freed2 == 0) x.freed2 = e;
            }
            for (const std::int64_t e : w.of("vassal_absorbed")) x.absorbed = x.absorbed == 0 ? e : x.absorbed;
            for (const std::int64_t e : w.of("settlements_ceded")) {
                for (const std::int64_t c : w.causes(e)) {
                    if ((w.key(c) == "vassal_submitted" || w.key(c) == "vassal_refused") && x.ceded == 0) x.ceded = e;
                }
            }
            for (const std::int64_t e : w.of("region_renamed")) x.renamed = x.renamed == 0 ? e : x.renamed;
            for (const std::int64_t e : w.of("blight")) x.blight = x.blight == 0 ? e : x.blight;
            for (const std::int64_t e : w.of("figure_died")) {
                if (w.val(e, "how") != 2 && x.died == 0 && x.sub1 != 0 && e > x.sub1) x.died = e;
            }
            for (const auto* r : w.vassal) {
                if (!fa01_check::open(*r) && x.row_v == 0) {
                    x.row_v = I(*r, 1);
                    x.row_o = I(*r, 3);
                    x.row_since = I(*r, 5);
                    x.row_until_event = I(*r, 8);
                    x.row_since_event = I(*r, 7);
                }
            }
            for (const auto* r : w.vassal) {
                if (fa01_check::open(*r)) continue;
                for (const auto* q : w.vassal) {
                    if (q != r && I(*q, 1) == I(*r, 1) && I(*q, 5) > I(*r, 5) && x.open_v == 0) {
                        x.open_v = I(*r, 1);
                        x.open_since = I(*r, 5);
                    }
                }
            }
            for (const auto& [c, row] : w.base.civ) {
                (void)row;
                // a realm that is never a vassal (FA-03 integration part 3: with guilds the first realm not of the
                // closed row's pair could itself be a vassal of the tribute's receiver, so V5 found it in a bond)
                bool vassal = false;
                for (const auto* r : w.vassal) vassal = vassal || I(*r, 1) == c;
                if (x.other_civ == 0 && c != x.row_v && c != x.row_o && !vassal) x.other_civ = c;
            }
            const std::int64_t k = (x.sub0 != 0) + (x.sub1 != 0) + (x.trib != 0) + (x.joined != 0) +
                                   (x.refused_counted != 0) + (x.rebelled != 0) + (x.freed2 != 0) + (x.absorbed != 0) +
                                   (x.ceded != 0) + (x.renamed != 0) + (x.blight != 0) + (x.died != 0) + (x.open_v != 0);
            if (k > best_n) {
                best = x;
                best_n = k;
            }
        }
        REQUIRE_MESSAGE((best.sub1 != 0 || best.sub0 != 0), "no vassalage-small world of seeds 0 to 9 at 512 has a bond");
        return best;
    }();
    return b;
}
std::string corrupt(const std::string& name, const std::string& sql) {
    static dbtest::TempDir dir("fa01-corrupt");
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
    CHECK(first_message(name, sql) == want);
}
std::string pre(std::int64_t e) { return "corrupt table 'event': row " + n(e) + ": "; }
std::string rel(std::int64_t v, std::int64_t o, std::int64_t since) {
    return "corrupt table 'relation': row (3, " + n(v) + ", 3, " + n(o) + ", vassal, " + n(since) + "): ";
}
bool absent(std::int64_t e, const char* what) {
    if (e != 0) return false;
    MESSAGE("vassalage-small seeds 0 to 9 at 512 hold no " << std::string(what) << ": case not run (reported)");
    return true;
}
// The seq of value `key` of event e's kind, and of role `role`.
std::int64_t vseq(const fa01_check::World& w, std::int64_t e, const std::string& key) {
    return w.base.value_seq.at(w.base.ev.at(e).kind).at(key);
}
std::int64_t rseq(const fa01_check::World& w, std::int64_t e, const std::string& role) {
    return w.base.role_seq.at(w.base.ev.at(e).kind).at(role);
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("FA-01 15.2: the base world reads in both readers and passes the checks") {
    FA01_REQUIRE_INTEGRATED();
    const db::WorldReader r = chrono_test::open_world(base().path);
    CHECK_FALSE(eng::view_error(r).has_value());
    CHECK(h::read_history_tables(r).ok());
    CHECK(fa01_check::reader_problems(fa01_check::rows_of(base().path)) == std::vector<std::string>{});
}

TEST_CASE("FA-01 15.2 V1 to V3: the vassal rows") {
    FA01_REQUIRE_INTEGRATED();
    const Base& b = base();
    if (!absent(b.row_v, "closed vassal row")) {
        refused("V1", "UPDATE relation SET since = " + n(b.row_since - 1) + " WHERE kind = 'vassal' AND a_id = " + n(b.row_v) +
                          " AND since = " + n(b.row_since) + ";",
                rel(b.row_v, b.row_o, b.row_since - 1) + "vassal since_event " + n(b.row_since_event) +
                    " is not a vassal_submitted of the pair");
        const std::int64_t bad = b.sub1 != 0 ? b.sub1 : b.sub0;
        refused("V2", "UPDATE relation SET until_event = " + n(bad) + " WHERE kind = 'vassal' AND a_id = " + n(b.row_v) +
                          " AND since = " + n(b.row_since) + ";",
                rel(b.row_v, b.row_o, b.row_since) + "vassal until_event " + n(bad) + " does not end the bond");
    }
    if (!absent(b.open_v, "vassal with two bonds")) {
        const fa01_check::World w = fa01_check::rows_of(b.path);
        std::int64_t o = 0, later = 0, later_o = 0;
        for (const auto* r : w.vassal) {
            if (I(*r, 1) == b.open_v && I(*r, 5) == b.open_since) o = I(*r, 3);
            if (I(*r, 1) == b.open_v && I(*r, 5) > b.open_since && (later == 0 || I(*r, 5) < later)) {
                later = I(*r, 5);
                later_o = I(*r, 3);
            }
        }
        // L-V1 (spec r3 15.2 V3): both rows fail and the error names the first of them in key order (b_id before
        // since). FA-03a integration part 2: at 0.38.0 the later bond's overlord has the smaller id in this world.
        const bool reopened_first = o < later_o || (o == later_o && b.open_since < later);
        std::string want = (reopened_first ? rel(b.open_v, o, b.open_since) : rel(b.open_v, later_o, later)) +
                           "vassal rows overlap for c" + n(b.open_v) + " in " + n(later);
        // P6-02 round two: in the 0.44.0 world the reopened bond's overlord o itself submits later (one level, V3),
        // and that row comes first in key order (a_id o < open_v), so the first error names it. The first such row
        // of o in key order (b_id, since) is expected then.
        std::int64_t ov_b = 0, ov_since = 0;
        for (const auto* r : w.vassal) {
            if (I(*r, 1) != o || I(*r, 5) <= b.open_since) continue;
            if (ov_since == 0 || I(*r, 3) < ov_b || (I(*r, 3) == ov_b && I(*r, 5) < ov_since)) {
                ov_b = I(*r, 3);
                ov_since = I(*r, 5);
            }
        }
        if (ov_since != 0 && o < b.open_v) {
            want = rel(o, ov_b, ov_since) + "vassal rows overlap for c" + n(o) + " in " + n(ov_since);
        }
        refused("V3", "UPDATE relation SET until = NULL, until_event = 0 WHERE kind = 'vassal' AND a_id = " + n(b.open_v) +
                          " AND since = " + n(b.open_since) + ";",
                want);
    }
}

TEST_CASE("FA-01 15.2 V4 to V8: submissions, obligations and rebellions") {
    FA01_REQUIRE_INTEGRATED();
    const Base& b = base();
    const fa01_check::World w = fa01_check::rows_of(b.path);
    const std::int64_t sub = b.sub1 != 0 ? b.sub1 : b.sub0;
    const std::int64_t how = w.val(sub, "how");
    refused("V4", "UPDATE event_value SET value = " + n(1 - how) + " WHERE event = " + n(sub) + " AND seq = " +
                      n(vseq(w, sub, "how")) + ";",
            pre(sub) + "vassal_submitted how " + n(1 - how) + " and its cause disagree");
    if (!absent(b.trib, "tribute") && !absent(b.other_civ, "third realm")) {
        refused("V5", "UPDATE event_participant SET entity_id = " + n(b.other_civ) + " WHERE event = " + n(b.trib) +
                          " AND role = " + n(rseq(w, b.trib, "payer")) + ";",
                pre(b.trib) + "vassal_tribute outside a bond");
        refused("V6", "UPDATE event_value SET value = 0 WHERE event = " + n(b.trib) + " AND seq = " +
                          n(vseq(w, b.trib, "periods")) + ";",
                pre(b.trib) + "vassal_tribute forfeit 0 and its cause disagree");
    }
    if (!absent(b.joined, "joined call")) {
        const std::int64_t side = w.val(b.joined, "side");
        refused("V7", "UPDATE event_value SET value = " + n(1 - side) + " WHERE event = " + n(b.joined) + " AND seq = " +
                          n(vseq(w, b.joined, "side")) + ";",
                pre(b.joined) + "vassal_joined_war does not follow its war");
    }
    if (!absent(b.rebelled, "rebellion")) {
        std::int64_t claim = 0;
        for (const char* k : {"claim", "claim_settlements"}) {
            for (const std::int64_t c : w.of(k)) {
                if (w.cites(c, b.rebelled)) claim = c;
            }
        }
        REQUIRE(claim != 0);
        refused("V8", "DELETE FROM event_cause WHERE event = " + n(claim) + " AND cause = " + n(b.rebelled) + ";",
                pre(b.rebelled) + "vassal_rebelled without its war");
    }
}

TEST_CASE("FA-01 15.2 V9 to V13: endings, cessions, values and deaths") {
    FA01_REQUIRE_INTEGRATED();
    const Base& b = base();
    const fa01_check::World w = fa01_check::rows_of(b.path);
    if (!absent(b.freed2, "vassal_freed how 2")) {
        refused("V9", "UPDATE event_value SET value = 3 WHERE event = " + n(b.freed2) + " AND seq = " +
                          n(vseq(w, b.freed2, "how")) + ";",
                pre(b.freed2) + "vassal_freed how 3 and its cause disagree");
    }
    if (!absent(b.absorbed, "absorption") && !absent(b.other_civ, "third realm")) {
        const std::int64_t v = w.one(b.absorbed, "vassal");
        const std::int64_t other = b.other_civ != v ? b.other_civ : b.row_o;
        refused("V10", "UPDATE event_participant SET entity_id = " + n(other) + " WHERE event = " + n(b.absorbed) +
                           " AND role = " + n(rseq(w, b.absorbed, "vassal")) + ";",
                pre(b.absorbed) + "vassal_absorbed is not the vassal's end");
    }
    if (!absent(b.ceded, "kind 40 of vassalage")) {
        refused("V11", "DELETE FROM event_cause WHERE event = " + n(b.ceded) + ";",
                pre(b.ceded) + "settlements_ceded without its cause");
    }
    if (!absent(b.renamed, "region_renamed")) {
        const std::string m = first_message("V12a", "UPDATE event_value SET value = 9 WHERE event = " + n(b.renamed) +
                                                        " AND seq = " + n(vseq(w, b.renamed, "rule")) + ";");
        CHECK(m.find("value rule 9 outside 1 to 8") != std::string::npos);
    }
    if (!absent(b.blight, "blight")) {
        const std::string m = first_message("V12b", "UPDATE event_value SET value = 4 WHERE event = " + n(b.blight) +
                                                        " AND seq = " + n(vseq(w, b.blight, "strength")) + ";");
        CHECK(m.find("value strength 4 outside 1 to 3") != std::string::npos);
    }
    if (!absent(b.died, "figure_died after a submission")) {
        const std::int64_t sub = b.sub1;
        refused("V13", "INSERT INTO event_cause VALUES (" + n(b.died) + ", " + n(sub) + ");",
                pre(b.died) + "figure_died cites a deed of its life");
    }
}

}  // TEST_SUITE
