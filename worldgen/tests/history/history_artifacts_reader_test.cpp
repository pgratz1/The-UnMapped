// Spec P5-11 (docs/specs/p5-11-artifacts.md r1) test 16 item 9: each reader check of 9 on a corrupt copy of an
// artifacts-small world, in both readers (HistoryView::load and read_history_tables) with the same first message. 9
// gives the message's frame `corrupt table '<t>': row <k>: <reason>` (and `holding <k> of artifact <a>: <reason>` for
// artifact_holding) but not every reason's words, so the tests compare that prefix. A schema 14 world is refused at
// open with the version message. Every case starts with P511_REQUIRE_INTEGRATED().
// (r2 to r4, integration part 3) 16 items 15 and 18: the reader checks of kinds 117 and 118, whose reasons 9 gives in
// full (compared whole), F28's allowance for an outlawed hero, and I2 (14): with corrupt_bearer_permille 0 no kind
// 118 is written, no hero takes up an evil arm (M15) and no sack cites a corrupted general.

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "p3_04_engine_api.hpp"
#include "p5_11_property_common.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/history/digest.hpp"

namespace {

namespace db = worldgen::db;
namespace h = worldgen::history;
namespace wd = worldgen::data;
using p511_check::I;
std::string n(std::int64_t v) { return std::to_string(v); }

struct Base {
    std::string path;
    std::int64_t regalia_kind = 0, relic_kind = 0, arms_kind = 0;
    std::int64_t moved = 0;     // an artifact with two holdings or more
    std::int64_t smith = 0, smith_art = 0, god_art = 0, taken = 0;
};
const Base& base() {
    static const Base b = [] {
        Base out;
        for (std::uint64_t seed = 0; seed < 10 && out.path.empty(); ++seed) {
            const std::string path = p511api::generated(seed, 512, p511api::artifacts_small(), "small");
            const p511_check::World w = artifacts_prop::rows_of(path);
            Base x;
            for (const auto& [k, r] : w.kind) {
                if (I(*r, 4) == p511api::REGALIA && x.regalia_kind == 0) x.regalia_kind = k;
                if (I(*r, 4) == p511api::RELIC && x.relic_kind == 0) x.relic_kind = k;
                if (I(*r, 4) == p511api::ARMS && x.arms_kind == 0) x.arms_kind = k;
            }
            for (const auto& [a, r] : w.art) {
                if (w.hold.at(a).size() >= 2U && x.moved == 0) x.moved = a;
                if (I(*r, 4) == p511api::SMITH_MADE && x.smith_art == 0) {
                    x.smith_art = a;
                    x.smith = I(*r, 5);
                }
                if (I(*r, 4) == p511api::GOD_GIVEN && x.god_art == 0) x.god_art = a;
            }
            if (!w.of("artifact_taken").empty()) x.taken = w.of("artifact_taken")[0];
            if (x.moved && x.smith_art && x.god_art && x.taken && x.regalia_kind && x.relic_kind && x.arms_kind) {
                x.path = path;
                out = x;
            }
        }
        REQUIRE_MESSAGE(!out.path.empty(),
                        "no artifacts-small world of seeds 0 to 9 has a moved, a smith-made, a god-given and a taken artifact");
        return out;
    }();
    return b;
}

// (r2, r3) an artifacts-small world of seeds 0 to 9 at 512 with an event 117 citing two events and an event 118 of a
// general, the ids the 117 and 118 cases edit, a god of another camp than evil and a second living general.
struct CBase {
    std::string path;
    std::int64_t e117 = 0, a117 = 0, c117 = 0, made117 = 0, other_civ = 0;
    std::int64_t e118 = 0, a118 = 0, f118 = 0, made118 = 0, role118 = 0, other_general = 0;
    std::int64_t good_god = 0, plain_fig = 0;   // a god not of camp 2; a living hero or general named by no 118
};
const CBase& cbase() {
    static const CBase b = [] {
        CBase out;
        for (std::uint64_t seed = 0; seed < 10 && out.path.empty(); ++seed) {
            const std::string path = p511api::generated(seed, 512, p511api::artifacts_small(), "small");
            const p511_check::World w = artifacts_prop::rows_of(path);
            CBase x;
            for (const std::int64_t e : w.of("artifact_corrupted")) {
                const std::int64_t a = w.one(e, "artifact");
                if (w.causes(e).size() == 2U && x.e117 == 0) {
                    x.e117 = e;
                    x.a117 = a;
                    x.c117 = w.one(e, "civilization");
                    x.made117 = I(*w.art.at(a), 10);
                }
            }
            std::set<std::int64_t> named;
            for (const std::int64_t e : w.of("bearer_corrupted")) named.insert(w.one(e, "figure"));
            for (const std::int64_t e : w.of("bearer_corrupted")) {
                const std::int64_t a = w.one(e, "artifact"), f = w.one(e, "figure"), y = w.year(e);
                if (w.causes(e).size() != 2U || x.e118 != 0) continue;
                const p511_check::Row& fr = *w.base.figure.at(f);
                if (I(fr, 3) != 3) continue;   // a general's (no F28 status on the edits)
                for (const auto& [g, gr] : w.base.figure) {
                    const bool alive_then = I(*gr, 7) <= y && (p511_check::null_at(*gr, 10) || I(*gr, 10) >= y);
                    if (g != f && I(*gr, 3) == 3 && alive_then && named.count(g) == 0U) {
                        x.other_general = g;
                        break;
                    }
                }
                if (x.other_general == 0) continue;
                x.e118 = e;
                x.a118 = a;
                x.f118 = f;
                x.role118 = I(fr, 3);
                x.made118 = I(*w.art.at(a), 10);
            }
            for (const auto& [g, gr] : w.base.god) {
                if (I(*gr, 2) != 2 && x.good_god == 0) x.good_god = g;
            }
            for (const auto& [c, cr] : w.base.civ) {
                if (c != x.c117 && x.other_civ == 0) x.other_civ = c;
            }
            for (const auto& [f, fr] : w.base.figure) {
                if ((I(*fr, 3) == 3 || I(*fr, 3) == 4) && I(*fr, 14) == 1 && named.count(f) == 0U && x.plain_fig == 0) {
                    x.plain_fig = f;
                }
            }
            if (x.e117 && x.e118 && x.good_god && x.other_civ && x.plain_fig) {
                x.path = path;
                out = x;
            }
        }
        REQUIRE_MESSAGE(!out.path.empty(), "no artifacts-small world of seeds 0 to 9 has an event 117 and a general's "
                                           "event 118 with two causes each");
        return out;
    }();
    return b;
}

std::string corrupt(const std::string& name, const std::string& sql, const std::string& from = "") {
    static dbtest::TempDir dir("artifacts-corrupt");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(from.empty() ? base().path : from));
    REQUIRE_MESSAGE(worldgen::db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}

std::string first_message(const std::string& name, const std::string& sql, const std::string& from = "") {
    CAPTURE(name);
    const db::WorldReader r = chrono_test::open_world(corrupt(name, sql, from));
    const auto e = eng::view_error(r);
    REQUIRE_MESSAGE(e.has_value(), "HistoryView::load accepted " << name);
    CHECK(e->code == db::ErrorCode::corrupt_layer);
    const auto t = h::read_history_tables(r);
    REQUIRE_FALSE(t.ok());
    CHECK(t.error().message == e->message);
    return e->message;
}
void refused_prefix(const std::string& name, const std::string& sql, const std::string& prefix) {
    const std::string m = first_message(name, sql);
    CAPTURE(m);
    CHECK(m.rfind(prefix, 0) == 0U);
}

}  // namespace

TEST_SUITE("history") {

TEST_CASE("P5-11 9: the artifact_kind rows") {
    P511_REQUIRE_INTEGRATED();
    const Base& b = base();
    const std::string rk = n(b.regalia_kind), lk = n(b.relic_kind), ak = n(b.arms_kind);
    refused_prefix("K1", "UPDATE artifact_kind SET class = 6 WHERE id = " + ak + ";",
                   "corrupt table 'artifact_kind': row " + ak + ": ");
    refused_prefix("K2", "UPDATE artifact_kind SET battle_permille = 10 WHERE id = " + rk + ";",
                   "corrupt table 'artifact_kind': row " + rk + ": ");
    refused_prefix("K3", "UPDATE artifact_kind SET battle_permille = 501 WHERE id = " + ak + ";",
                   "corrupt table 'artifact_kind': row " + ak + ": ");
    refused_prefix("K4", "UPDATE artifact_kind SET hunt_permille = 10 WHERE id = " + lk + ";",
                   "corrupt table 'artifact_kind': row " + lk + ": ");
    refused_prefix("K5", "UPDATE artifact_kind SET hunt_permille = 1001 WHERE id = " + ak + ";",
                   "corrupt table 'artifact_kind': row " + ak + ": ");
    refused_prefix("K6", "UPDATE artifact_kind SET claim_permille = 1001 WHERE id = " + ak + ";",
                   "corrupt table 'artifact_kind': row " + ak + ": ");
    refused_prefix("K7", "UPDATE artifact_kind SET id = id + 100 WHERE id = 1;", "corrupt table '");
}

TEST_CASE("P5-11 9: the artifact rows") {
    P511_REQUIRE_INTEGRATED();
    const Base& b = base();
    const std::string a = n(b.smith_art), g = n(b.god_art);
    const std::string pa = "corrupt table 'artifact': row " + a + ": ", pg = "corrupt table 'artifact': row " + g + ": ";
    refused_prefix("A1", "UPDATE artifact SET kind = 999 WHERE id = " + a + ";", pa);
    refused_prefix("A2", "UPDATE artifact SET civ = 999 WHERE id = " + a + ";", pa);
    refused_prefix("A3", "UPDATE artifact SET made_event = occasion_event WHERE id = " + a + ";", pa);
    refused_prefix("A4", "UPDATE artifact SET made_year = made_year + 1 WHERE id = " + a + ";", pa);
    refused_prefix("A5", "UPDATE artifact SET maker_kind = 5 WHERE id = " + a + ";", pa);
    refused_prefix("A6", "UPDATE artifact SET maker_kind = 3 WHERE id = " + a + ";", pa);
    refused_prefix("A7", "UPDATE artifact SET deep = 1 WHERE id = " + g + ";", pg);
    refused_prefix("A8", "UPDATE artifact SET god = 0 WHERE id = " + g + ";", pg);
    refused_prefix("A9", "UPDATE artifact SET maker_civ = maker_civ + 1 WHERE id = " + a + ";", pa);
    refused_prefix("A10", "UPDATE artifact SET occasion_event = 1 WHERE id = " + a + ";", pa);
    refused_prefix("A11", "UPDATE artifact SET status = (status % 6) + 1 WHERE id = " + a + ";", pa);
    refused_prefix("A12", "UPDATE artifact SET id = id + 1000000 WHERE id = " + a + ";", "corrupt table '");
}

TEST_CASE("P5-11 9: the artifact_holding rows") {
    P511_REQUIRE_INTEGRATED();
    const Base& b = base();
    const std::string a = n(b.moved);
    const std::string pre = "corrupt table 'artifact_holding': holding ";
    refused_prefix("H1", "DELETE FROM artifact_holding WHERE artifact = " + a + " AND seq = 1;", pre);
    refused_prefix("H2", "UPDATE artifact_holding SET to_year = NULL WHERE artifact = " + a + " AND seq = 1;", pre);
    refused_prefix("H3", "UPDATE artifact_holding SET until_event = 0 WHERE artifact = " + a + " AND seq = 1;", pre);
    refused_prefix("H4", "UPDATE artifact_holding SET state = 7 WHERE artifact = " + a + " AND seq = 1;", pre);
    refused_prefix("H5", "UPDATE artifact_holding SET holder_type = 8 WHERE artifact = " + a + " AND seq = 1;", pre);
    refused_prefix("H6", "UPDATE artifact_holding SET holder = 99999 WHERE artifact = " + a + " AND seq = 1;", pre);
    refused_prefix("H7", "UPDATE artifact_holding SET from_year = from_year + 1 WHERE artifact = " + a + " AND seq = 1;",
                   pre);
    refused_prefix("H8", "UPDATE artifact_holding SET event = 1 WHERE artifact = " + a + " AND seq = 1;", pre);
    refused_prefix("H9", "UPDATE artifact_holding SET state = 1, holder_type = 3, region = 1 WHERE artifact = " + a +
                             " AND seq = 1;", pre);
    refused_prefix("H10", "UPDATE artifact_holding SET to_year = 5 WHERE artifact = " + a +
                              " AND seq = (SELECT MAX(seq) FROM artifact_holding WHERE artifact = " + a + ");", pre);
    // the frame of 9's holding reasons
    const std::string m = first_message("H11", "UPDATE artifact_holding SET state = 7 WHERE artifact = " + a +
                                                   " AND seq = 1;");
    CHECK(m.find("holding 1 of artifact " + a + ": ") != std::string::npos);
}

TEST_CASE("P5-11 9: the figure rows (role 8 smith) and the event values and participants of 111 to 116") {
    P511_REQUIRE_INTEGRATED();
    const Base& b = base();
    refused_prefix("R1", "UPDATE figure SET role = 10 WHERE id = " + n(b.smith) + ";",
                   "corrupt table 'figure': row " + n(b.smith) + ": ");
    refused_prefix("R2", "UPDATE figure SET start_event = 1 WHERE id = " + n(b.smith) + ";",
                   "corrupt table 'figure': row " + n(b.smith) + ": ");
    refused_prefix("V1", "UPDATE event_value SET value = 5 WHERE event = " + n(b.taken) + " AND seq = 1;", "corrupt table '");
    refused_prefix("V2", "UPDATE event_value SET value = 0 WHERE event = " + n(b.taken) + " AND seq = 1;", "corrupt table '");
    refused_prefix("P1", "UPDATE event_participant SET entity_id = 99999 WHERE event = " + n(b.taken) +
                             " AND entity_type = 10;", "corrupt table '");
    refused_prefix("P2", "DELETE FROM event_participant WHERE event = (SELECT made_event FROM artifact WHERE id = " +
                             n(b.smith_art) + ") AND role = 3;", "corrupt table '");
}

TEST_CASE("P5-11 9 (r2, r4): the checks of event 117, messages whole") {
    P511_REQUIRE_INTEGRATED();
    const CBase& b = cbase();
    const std::string e = n(b.e117), a = n(b.a117), pre = "corrupt table 'event': row " + n(b.e117) + ": ";
    const db::WorldReader r0 = chrono_test::open_world(b.path);
    REQUIRE_FALSE(eng::view_error(r0).has_value());   // the world as written passes
    CHECK(first_message("C1", "UPDATE event_value SET value = 2 WHERE event = " + e + " AND seq = 1;", b.path) ==
          pre + "artifact_corrupted temper 2 is not 1 or 3");
    CHECK(first_message("C2", "UPDATE event_participant SET entity_id = " + n(b.good_god) + " WHERE event = " + e +
                                  " AND role = 3;", b.path) == pre + "artifact_corrupted: ar" + a + " is not of an evil god");
    CHECK(first_message("C3", "UPDATE event_participant SET entity_id = " + n(b.other_civ) + " WHERE event = " + e +
                                  " AND role = 2;", b.path) ==
          pre + "artifact_corrupted: ar" + a + " not kept by c" + n(b.other_civ) + " in " +
              n(artifacts_prop::rows_of(b.path).year(b.e117)));
    CHECK(first_message("C4", "UPDATE event_cause SET cause = 1 WHERE event = " + e + " AND cause = " + n(b.made117) +
                                  ";", b.path) == pre + "artifact_corrupted: ar" + a + " does not cite its holding and making");
}

TEST_CASE("P5-11 9 (r3): the checks of event 118 and F28's allowance, messages whole") {
    P511_REQUIRE_INTEGRATED();
    const CBase& b = cbase();
    const std::string e = n(b.e118), a = n(b.a118), pre = "corrupt table 'event': row " + n(b.e118) + ": ";
    const std::int64_t y = artifacts_prop::rows_of(b.path).year(b.e118);
    const std::int64_t other_role = b.role118 == 3 ? 4 : 3;
    CHECK(first_message("B1", "UPDATE event_value SET value = " + n(other_role) + " WHERE event = " + e + " AND seq = 1;",
                        b.path) == pre + "bearer_corrupted role " + n(other_role) + " is not the figure's");
    CHECK(first_message("B2", "UPDATE event_participant SET entity_id = " + n(b.good_god) + " WHERE event = " + e +
                                  " AND role = 4;", b.path) == pre + "bearer_corrupted: ar" + a + " is not of an evil god");
    CHECK(first_message("B3", "UPDATE event_participant SET entity_id = " + n(b.other_general) + " WHERE event = " + e +
                                  " AND role = 2;", b.path) ==
          pre + "bearer_corrupted: ar" + a + " not borne by f" + n(b.other_general) + " in " + n(y));
    CHECK(first_message("B4", "UPDATE event_cause SET cause = 1 WHERE event = " + e + " AND cause = " + n(b.made118) +
                                  ";", b.path) == pre + "bearer_corrupted: ar" + a + " does not cite its holding and making");
    // F28: status 2 only for a claimant or a hero named by a bearer_corrupted; the message is unchanged
    const std::string m = first_message("F28", "UPDATE figure SET status = 2 WHERE id = " + n(b.plain_fig) + ";", b.path);
    CAPTURE(m);
    CHECK(m.rfind("corrupt table 'figure': row " + n(b.plain_fig) + ": ", 0) == 0U);
    CHECK(m.find("in exile but not a claimant") != std::string::npos);
}

TEST_CASE("P5-11 14 I2 (r3): with corrupt_bearer_permille 0 no kind 118, no M15 and no sack citing a general's 118") {
    P511_REQUIRE_INTEGRATED();
    const wd::ContentSet c = p511api::artifacts_small_with({{"corrupt_bearer_permille", p503api::V(0)}});
    for (const std::uint64_t seed : {0U, 1U}) {
        CAPTURE(seed);
        const p511_check::World w = artifacts_prop::rows_of(p511api::generated(seed, 512, c, "bearer-zero"));
        CHECK(w.of("bearer_corrupted").empty());
        CHECK(p511_check::stat(w, "evil_taken_up_by_heroes") == 0);
        CHECK(p511_check::stat(w, "sacks_by_corrupted") == 0);
        CHECK(p511_check::violations(w, p511_check::tuning_of(c)) == std::vector<std::string>{});
        // no outlaw: a hero in the wilds needs a 118; FA-03 integration part 3: a hero exiled by a ruler's dark deed
        // (P5-11b deed 6, kind 82 `driven`) is also of status 2, and the moved worlds hold one
        std::set<std::int64_t> exiled;
        for (const std::int64_t e : w.of("exiled")) exiled.insert(w.one(e, "figure"));
        for (const auto& [f, r] : w.base.figure) {
            CAPTURE(f);
            if (I(*r, 3) == 4 && exiled.count(f) == 0U) CHECK(I(*r, 14) != 2);
        }
    }
}

TEST_CASE("P5-11 9: a schema 14 world (as 0.30.0 writes) is refused with the version message") {
    P511_REQUIRE_INTEGRATED();
    const std::string p14 = corrupt("v14", "PRAGMA user_version = 14; UPDATE meta SET value = '14' WHERE key = "
                                           "'schema_version';");
    auto r = db::WorldReader::open(p14);
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().message.find("world schema version 14, this build reads 19") != std::string::npos);
}

}  // TEST_SUITE
