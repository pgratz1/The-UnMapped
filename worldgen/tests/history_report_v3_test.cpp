// Spec P3-07 r21 section 26 (the history report's format v3, P5-12, generator 0.22.0), the tests of 26.8 items 2 to
// 5, 7 and 8 on the fixture H12 (worldgen/tests/data/history-report/h12-v3.toml), against lines written here from
// the fixture rows and the spec; the whole text is also compared with the reference's (p3-07-report.txt, in
// history_report_fixtures_test.cpp).
//
// The H12 rows (E = 2000): region 2 "The Holt of Yews" is renamed in 800 after the sack e8 of Belford (row e9
// "Belford's Fall", namer c1) and in 1300 after the battle e15 (row e16 "The Red Downs", salience 95); region 4
// "Cor Wold" in 1400 after the battle e17 with no namer (row e18 "The Bloody Wold", culture 0). The war e7 of 500
// names region 2 before both renamings, the claim e19 of 1500 after both; c2's home is region 2. The refuges: s4
// (kind 42 to 1999 = E - 1), s5 (kind 42 to 1200) and s6 (none), all founded by flight from Belford. 1000 notes of
// salience (37 i) mod 101 (as H4) make the summary threshold 78, above the renaming's 60 and below the sack's 90.
//
// Written by the test writer from the spec (phase 2 of P5-12's tests).

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "history_report_checks.hpp"
#include "history_report_fixture.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/db/result.hpp"
#include "worldgen/db/testing.hpp"
#include "worldgen/inspect/history_report.hpp"

namespace {

using hrtest::block;
using hrtest::contains_line;
using hrtest::HistoryLevel;

std::string text(HistoryLevel level) {
    static std::map<int, std::string> cache;
    const auto it = cache.find(static_cast<int>(level));
    if (it != cache.end()) return it->second;
    return cache[static_cast<int>(level)] = hrtest::report_of(hrtest::fixture_world("h12-v3"), level);
}

// The chronicle line of event `id` (the line whose second field is e<id>), or "".
std::string chronicle_line(const std::string& report, std::int64_t id) {
    const std::string tag = " e" + std::to_string(id) + " ";
    for (const std::string& l : hrtest::lines_of(report)) {
        const std::size_t sp = l.find(' ');
        if (sp != std::string::npos && l.compare(sp, tag.size(), tag) == 0) return l;
    }
    return "";
}

// The lines of [present] from the line equal to `head` (inclusive), `n` of them.
std::vector<std::string> from(const std::vector<std::string>& lines, const std::string& head, std::size_t n) {
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (lines[i] == head) {
            const std::size_t end = std::min(lines.size(), i + n);
            return std::vector<std::string>(lines.begin() + static_cast<std::ptrdiff_t>(i),
                                            lines.begin() + static_cast<std::ptrdiff_t>(end));
        }
    }
    return {};
}

struct Corruption {
    const char* sql;
    const char* message;
};

void check_corruptions(const std::vector<Corruption>& cases) {
    for (const Corruption& c : cases) {
        CAPTURE(std::string(c.sql));
        try {
            const std::string path = hrtest::fixture_copy("h12-v3", "corrupt-v3");
            const worldgen::db::Status s = worldgen::db::testing::execute_on_file(path, c.sql);
            REQUIRE_MESSAGE(s.ok(), "execute_on_file: " << (s.ok() ? "" : s.error().message));
            const worldgen::db::WorldReader r = hrtest::open_world(path);
            for (const HistoryLevel level : {HistoryLevel::summary, HistoryLevel::full}) {
                const auto rep = worldgen::inspect::build_history_report(r, level);
                REQUIRE_FALSE(rep.ok());
                CHECK(rep.error().code == worldgen::db::ErrorCode::corrupt_layer);
                CHECK(rep.error().message == c.message);
            }
        } catch (const worldgen::FatalError& e) {
            FAIL_CHECK("FatalError: " << e.what());
        }
    }
}

}  // namespace

TEST_SUITE("history-report") {

TEST_CASE("P3-07 r21 26.1: H12 is v3 at both levels") {
    CHECK(hrtest::lines_of(text(HistoryLevel::summary)).front() == "# worldgen history v24");   // P5-02 12.1; P5-03a 9.1
    CHECK(hrtest::lines_of(text(HistoryLevel::full)).front() == "# worldgen history v24");
}

TEST_CASE("P3-07 r21 26.2, 26.8 item 2: renamed regions, a region renamed twice and one once") {
    for (const HistoryLevel level : {HistoryLevel::summary, HistoryLevel::full}) {
        CAPTURE(static_cast<int>(level));
        const std::vector<std::string> present = block(text(level), "[present]");
        CHECK(from(present, "renamed regions: 3", 4) ==
              std::vector<std::string>{
                  "renamed regions: 3",
                  "  rg2: Belford's Fall since 800, e9 after e8 sacked; formerly The Holt of Yews",
                  "  rg2: The Red Downs since 1300, e16 after e15 battle; formerly Belford's Fall",
                  "  rg4: The Bloody Wold since 1400, e18 after e17 battle; formerly Cor Wold"});
        // 26.2: appended after `standing claims` (its one claim line), the last lines of [present]
        CHECK(from(present, "standing claims: 1", 2).size() == 2);
        CHECK(present.size() >= 4);
        // P5-02 12.3 (v4): at full the `beasts:` line follows, the last line of [present]
        const std::size_t tail = present.back().rfind("beasts:", 0) == 0 ? 5U : 4U;
        CHECK(present[present.size() - tail] == "renamed regions: 3");
    }
    // n = 0 prints the count line: H2 has no region_name row
    CHECK(contains_line(block(hrtest::report_of(hrtest::fixture_world("h2-minimal"), HistoryLevel::summary),
                              "[present]"),
                        "renamed regions: 0"));
}

TEST_CASE("P3-07 r21 26.3, 26.8 item 3: hidden refuges, only those hidden at E - 1 listed") {
    for (const HistoryLevel level : {HistoryLevel::summary, HistoryLevel::full}) {
        CAPTURE(static_cast<int>(level));
        const std::vector<std::string> present = block(text(level), "[present]");
        CHECK(from(present, "hidden refuges: 1 of 3 founded by flight", 3) ==
              std::vector<std::string>{"hidden refuges: 1 of 3 founded by flight",
                                       "  s4 Hidden Hole in Bel Downs (rg3): The Kingdom of Bel (c2), population 150, "
                                       "founded 801 by flight from Belford (s2), e10",
                                       "open wars: 1"});
        for (const std::string& l : present) {
            CHECK(l.find("Found Hole in") == std::string::npos);
            CHECK(l.find("Plain Hole in") == std::string::npos);
            CHECK(l.rfind("refuges:", 0) != 0);   // 24.7's line is replaced
        }
    }
    const auto st = hrtest::stats_of(text(HistoryLevel::full));
    CHECK(st.at("refuges") == 3);
    CHECK(st.at("refuges_hidden") == 1);
}

TEST_CASE("P3-07 r21 26.4, 26.8 item 4: references by the present name, sentences by the name at the event") {
    const std::string full = text(HistoryLevel::full);
    // sentences: before both renamings, between them, the renamings themselves, after both
    CHECK(chronicle_line(full, 7).find("over the Holt of Yews.") != std::string::npos);
    CHECK(chronicle_line(full, 15).find("in Belford's Fall;") != std::string::npos);
    CHECK(chronicle_line(full, 9).find("After the sack, the Holt of Yews became known as Belford's Fall.") !=
          std::string::npos);
    CHECK(chronicle_line(full, 16).find("After the slaughter, Belford's Fall became known as the Red Downs.") !=
          std::string::npos);
    CHECK(chronicle_line(full, 18).find("After the slaughter, Cor Wold became known as the Bloody Wold.") !=
          std::string::npos);
    CHECK(chronicle_line(full, 19).find("laid claim to the Red Downs, held by") != std::string::npos);
    // references outside sentences: the present name, with its stored capital
    CHECK(contains_line(hrtest::civ_block(full, 2), "  home: The Red Downs (rg2), grassland"));
    const std::vector<std::string> present = block(full, "[present]");
    CHECK(contains_line(present, "  rg2 The Red Downs: The Kingdom of Arn (c1) since 800"));
    CHECK(contains_line(present, "  rg4 The Bloody Wold: The Kingdom of Arn (c1) since 20"));
    CHECK(contains_line(present, "  e7 The Kingdom of Arn (c1) against The Kingdom of Bel (c2) over The Red Downs "
                                 "(rg2), since 500"));
    CHECK(contains_line(present, "  e19 1500 The Kingdom of Bel (c2) on The Kingdom of Arn (c1): The Red Downs (rg2)"));
    for (const std::string& l : present) {
        if (l.rfind("  rg", 0) == 0 && l.find(" since ") != std::string::npos && l.find("formerly") != std::string::npos) {
            continue;   // the renamed-regions lines name the former names on purpose
        }
        if (l.find(", then called ") != std::string::npos) {
            continue;   // P5-02 12.3 (v4): a ruin's region named as at its ruined_year, on purpose
        }
        CHECK(l.find("The Holt of Yews") == std::string::npos);
        CHECK(l.find("Belford's Fall") == std::string::npos);
        const bool rg4_ok = l.find("(rg4)") == std::string::npos || l.find("The Bloody Wold (rg4)") != std::string::npos;
        CHECK(rg4_ok);
    }
}

TEST_CASE("P3-07 r21 26.5, 26.8 item 5: a renaming and its deed are shown together at the summary") {
    const std::string s = text(HistoryLevel::summary);
    const auto st = hrtest::stats_of(s);
    REQUIRE(st.at("summary_threshold") == 78);   // above the renaming's 60, below the sack's 90
    // the sack (90) is shown and brings the renaming of salience 60 (part 2)
    CHECK_FALSE(chronicle_line(s, 8).empty());
    CHECK_FALSE(chronicle_line(s, 9).empty());
    // the renaming of salience 95 is shown and brings its cause, a battle, which is no candidate (part 4)
    CHECK_FALSE(chronicle_line(s, 16).empty());
    CHECK_FALSE(chronicle_line(s, 15).empty());
    // the renaming e18 (60) is below the threshold: its battle e17 is shown only as the war's last battle (the
    // frame of e7), and companions are not followed further (24.2), so e18 stays out
    CHECK_FALSE(chronicle_line(s, 17).empty());
    CHECK(chronicle_line(s, 18).empty());
}

TEST_CASE("P3-07 r21 26.5 item 2: the four [stats] keys at full, 17 summary keys") {
    const auto full = hrtest::stats_list(text(HistoryLevel::full));
    std::vector<std::string> tail;
    // P5-02 12.6 (v4): the seventeen keys of 12.6 follow; the four of r21 26.5 come right before them; P5-03 17.4
    // (v5): eighteen more after those; P5-03a 9.6 (v6): two more; P5-04 10.5 (v7): thirty more
    for (std::size_t i = full.size() - 4 - 17 - 18 - 2 - 30 - 26 - 19 - 14 - 25 - 37 - 11 - 12 - 25 - 3 - 15 - 12 - 5 - 13 - 4 - 1 - 26 - 5; i < full.size() - 17 - 18 - 2 - 30 - 26 - 19 - 14 - 25 - 37 - 11 - 12 - 25 - 3 - 15 - 12 - 5 - 13 - 4 - 1 - 26 - 5; ++i) {   // P6-02 14.1 item 6: 26 more   // FA-05 6 item 8: 1 more   // FA-04a 8 item 5: 4 more   // FA-04 14.1 item 7: 13 more   // FA-03a 4.5: 5 more   // P5-08 10: 25 more; FA-01a 4.5: 3 more; FA-02 13.1 item 8: 15 more
        tail.push_back(full[i].first);
    }
    CHECK(tail == std::vector<std::string>{"region_names", "regions_renamed", "refuges", "refuges_hidden"});
    const auto st = hrtest::stats_of(text(HistoryLevel::full));
    CHECK(st.at("region_names") == 3);
    CHECK(st.at("regions_renamed") == 2);
    const auto summary = hrtest::stats_list(text(HistoryLevel::summary));
    CHECK(summary.size() == 17);
    CHECK(summary[summary.size() - 2].first == "regions_renamed");
    CHECK(summary.back().first == "refuges_hidden");
}

TEST_CASE("P3-07 r21 26.6, 26.8 item 7: each corrupt region_name message") {
    check_corruptions({
        {"UPDATE region_name SET region = 9 WHERE region = 4",
         "corrupt table 'region_name': row (9, 1400): unknown region 9"},
        {"UPDATE region_name SET from_year = 2000 WHERE region = 4",
         "corrupt table 'region_name': row (4, 2000): from_year 2000 outside 0 to 1999"},
        {"UPDATE region_name SET from_year = -1 WHERE region = 4",
         "corrupt table 'region_name': row (4, -1): from_year -1 outside 0 to 1999"},
        {"UPDATE region_name SET name = '' WHERE region = 4",
         "corrupt table 'region_name': row (4, 1400): name is not a name"},
        {"UPDATE region_name SET name = 'The_Bloody Wold' WHERE region = 4",
         "corrupt table 'region_name': row (4, 1400): name is not a name"},
        {"UPDATE region_name SET name = 'AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA' WHERE region = 4",
         "corrupt table 'region_name': row (4, 1400): name is not a name"},   // 65 bytes
        {"UPDATE region_name SET culture = 7 WHERE region = 4",
         "corrupt table 'region_name': row (4, 1400): unknown culture 7"},
        {"UPDATE region_name SET event = 17 WHERE region = 4",   // another kind
         "corrupt table 'region_name': row (4, 1400): event 17 is not a region_renamed of this region and year"},
        {"UPDATE region_name SET event = 5000 WHERE region = 4",   // no such event
         "corrupt table 'region_name': row (4, 1400): event 5000 is not a region_renamed of this region and year"},
        {"UPDATE region_name SET event = 16 WHERE region = 4",   // another region's renaming
         "corrupt table 'region_name': row (4, 1400): event 16 is not a region_renamed of this region and year"},
        {"UPDATE region_name SET from_year = 1401 WHERE region = 4",   // the event's year differs
         "corrupt table 'region_name': row (4, 1401): event 18 is not a region_renamed of this region and year"},
        {"DELETE FROM region_name WHERE region = 4",
         "corrupt table 'event': row 18: region_renamed without a region_name row"},
        // the first failing row in key order, and its first reason in the listed order
        {"UPDATE region_name SET culture = 7 WHERE region = 4; UPDATE region_name SET name = '' WHERE from_year = 1300",
         "corrupt table 'region_name': row (2, 1300): name is not a name"},
        {"UPDATE region_name SET name = '', culture = 7, event = 17 WHERE region = 4",
         "corrupt table 'region_name': row (4, 1400): name is not a name"},
        // after the relation checks
        {"UPDATE region_name SET region = 9 WHERE region = 4; UPDATE relation SET since_event = 0",
         "corrupt table 'relation': row (3, 1, 3, 2, war, 500): since_event 0 is not an event"},
    });
}

TEST_CASE("P3-07 r21 26.6: a name with a hyphen, and one of 64 bytes, is a name") {
    for (const char* sql : {"UPDATE region_name SET name = 'The Bloody-Wold' WHERE region = 4",
                            "UPDATE region_name SET name = "
                            "'AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA' WHERE region = 4"}) {
        CAPTURE(std::string(sql));
        const std::string path = hrtest::fixture_copy("h12-v3", "hyphen-v3");
        REQUIRE(worldgen::db::testing::execute_on_file(path, sql).ok());
        const worldgen::db::WorldReader r = hrtest::open_world(path);
        const auto rep = worldgen::inspect::build_history_report(r, HistoryLevel::full);
        CHECK(rep.ok());
    }
}

TEST_CASE("P3-07 r21 26.7, 26.8 item 8: settlement_row with ids 0, 1, size and size + 1") {
    const std::vector<std::int64_t> v = {11, 22, 33};
    const std::span<const std::int64_t> s(v);
    CHECK(worldgen::inspect::settlement_row(s, 0) == nullptr);
    CHECK(worldgen::inspect::settlement_row(s, -1) == nullptr);
    REQUIRE(worldgen::inspect::settlement_row(s, 1) != nullptr);
    CHECK(*worldgen::inspect::settlement_row(s, 1) == 11);
    REQUIRE(worldgen::inspect::settlement_row(s, 3) != nullptr);
    CHECK(*worldgen::inspect::settlement_row(s, 3) == 33);
    CHECK(worldgen::inspect::settlement_row(s, 4) == nullptr);
    CHECK(worldgen::inspect::settlement_row(std::span<const std::int64_t>(), 1) == nullptr);
}

// P3-07 r22 26.4 (P5-12 validation finding A; the lead's ruling): a history note names a region as it was at the
// noted event, like the sentence. A copy of H12 gains, after its notes, the claim e1020 (1700, c1 on region 3
// "Bel Downs", held by c2), the declaration e1021 (1750, over region 1, caused by e1020, with its war row) and the
// renaming e1022 (1800) of region 3 to "The Grey Downs" with no cause (r22 26.2: no `after` part). The note of
// e1021 names the claim's region by its name at e1021, "Bel Downs", not by its present name; references outside
// sentences print the present name. The two SHA-256 values are the reference's text of this world
// (p3_report_reference.py: `fixture h12-v3`, the same SQL, `report --level summary|full`), never the C++ output.
TEST_CASE("P3-07 r22 26.4, 26.2: a claim note names a region renamed after the declaration as at the declaration") {
    const std::string path = hrtest::fixture_copy("h12-v3", "claim-note-v3");
    const worldgen::db::Status s = worldgen::db::testing::execute_on_file(
        path,
        "INSERT INTO event VALUES (1020, 1700, 1700, 10, 2, 3, 0, 35);"
        "INSERT INTO event_participant VALUES (1020, 1, 1, 3, 1), (1020, 2, 2, 3, 2);"
        "INSERT INTO event VALUES (1021, 1750, 1750, 4, 2, 1, 0, 70);"
        "INSERT INTO event_participant VALUES (1021, 1, 1, 3, 1), (1021, 2, 2, 3, 2);"
        "INSERT INTO event_cause VALUES (1021, 1020);"
        "INSERT INTO relation VALUES (3, 1, 3, 2, 'war', 1750, NULL, 1021, 0);"
        "INSERT INTO event VALUES (1022, 1800, 1800, 9, 2, 3, 0, 60);"
        "INSERT INTO region_name VALUES (3, 1800, 'The Grey Downs', 1, 1022);");
    REQUIRE_MESSAGE(s.ok(), "execute_on_file: " << (s.ok() ? "" : s.error().message));
    const std::string note = "(The claim, since 1700, was to Bel Downs. The second war between them.)";
    const std::string full = hrtest::report_of(path, HistoryLevel::full);
    const std::string summary = hrtest::report_of(path, HistoryLevel::summary);
    CHECK(chronicle_line(full, 1021) ==
          "1750 e1021 war_declared/70: The Kingdom of Arn declared war on the Kingdom of Bel over Arn Vale. " + note +
              " {@rg1 attacker=c1 defender=c2} [causes e1020]");
    CHECK(chronicle_line(full, 1020).find("laid claim to Bel Downs, held by") != std::string::npos);
    CHECK(chronicle_line(full, 1022).find("Bel Downs became known as the Grey Downs.") != std::string::npos);
    CHECK(summary.find(note) != std::string::npos);
    for (const std::string* t : {&full, &summary}) {
        CHECK(t->find("was to the Grey Downs") == std::string::npos);
        CHECK(t->find("was to The Grey Downs") == std::string::npos);
        const std::vector<std::string> present = block(*t, "[present]");
        CHECK(contains_line(present, "  rg3: The Grey Downs since 1800, e1022; formerly Bel Downs"));
    }
    CHECK(contains_line(block(full, "[present]"), "  rg3 The Grey Downs: The Kingdom of Bel (c2) since 801"));
    // FA-02 (format v17, generator 0.36.0): the reference text at v17 (p3_report_reference.py, default 0.36.0); at v16 3744ceb2038c... and aea43445a941...
    // FA-01a (format v16, generator 0.35.0): the reference text at v16 (p3_report_reference.py, default 0.35.0); at v15 c7d67e2583a1... and b1ed2bfc3741...
    // FA-01 (format v15, generator 0.34.0): the reference text at v15 (p3_report_reference.py, default 0.34.0); at v14 456852633996... and d49acb380cd0...
    // P5-11a (format v14, generator 0.33.0): the reference text at v14 (p3_report_reference.py --version 0.33.0); at v13 (0.32.0) b6c70648... and e4acb5e3...; at v12 (0.31.0) 113674f2... and 2ecb5cf6...; the reference text at v12 with the r2 to r4 stats (p3_report_reference.py fixture h12-v3 + the same SQL, report --level); before them e9e6b44d... and c28711c0...; at v11 9fa45060... and 9027001d...; (at v10 abe5b762... and 9771b636...; at v9 1fc91d5d... and d4036290...; at v8 e8a6ca2c... and 34134964...; at v7 2d9cc570... and fa1716d1...) (p3_report_reference.py
    // fixture h12-v3, these statements, report; at v6 ad99363d... and 6f841276...)
    CHECK(hrtest::sha_hex(summary) == "3ea67953d358685ddef7add4674183dc15319f1ec4d88ec7ce44922d7d00ab6d");   // P6-09e (L-M1): the reference at --version 0.63.0 (at 0.62.0 5783c479... and f1d3ad46...); P6-09b (L-M1): the reference at --version 0.62.0 (the text differs from 0.61.0 in the version and schema lines only); at 0.61.0 ee422c04...; P6-09a (L-M1 as L-A1): format v24 (p3_report_reference.py --version 0.61.0 on the same input; the full text differs from 0.60.0 in the header and the five closing [stats] lines, each 0); at 0.60.0 6a3fa5fbad1e... and cb915b4bce44...   // P6-09d (L-M1): stamped 0.60.0 (p3_report_reference.py --version 0.60.0, fixture h12-v3 + the SQL above); at 0.59.0 e8f61ca7... and 5f40ec28...;   // P6-09 (L-M1): stamped 0.59.0 (p3_report_reference.py --version 0.59.0, fixture h12-v3 + the SQL above); at 0.58.0 13a9e6c4... and 3a198cbb...;   // P6-08d (L-M1): stamped 0.58.0 (p3_report_reference.py --version 0.58.0, fixture h12-v3 + the SQL above); at 0.57.0 27c89fc2... and eb3daf45...;   // P6-08a (L-M1): stamped 0.57.0 (p3_report_reference.py --version 0.57.0, fixture h12-v3 + the SQL above); at 0.56.0 4236a8d4... and a43b7d34...;   // P6-08c (L-M1): stamped 0.56.0 (p3_report_reference.py --version 0.56.0, fixture h12-v3 + the SQL above); at 0.55.0 d5259735... and 3f4c8c43...;   // P6-08b (L-M1): stamped 0.55.0 (p3_report_reference.py --version 0.55.0, fixture h12-v3 + the SQL above); at 0.54.0 bf929de3... and d3232936...;   // P6-08 (L-M1): the reference text stamped 0.55.0 (p3_report_reference.py --version 0.55.0, same steps); at 0.53.0 251b658b... and 4e2d9343...;   // P6-07b (L-M1): the reference text stamped 0.53.0 (p3_report_reference.py --version 0.53.0, same steps); at 0.51.0 f080dd44... and 88cc4949...;   // P6-07 (L-M1): the reference text stamped 0.51.0 (p3_report_reference.py --version 0.51.0, same steps); at 0.50.0 1a583c74... and f5b4b351...;   // P6-06a (L-M1): the reference text stamped 0.50.0 (p3_report_reference.py --version 0.50.0, same steps); at 0.49.0 84ba4458... and 286a629c...;   // P6-06 (L-M1): the reference text stamped 0.49.0 (p3_report_reference.py --version 0.49.0, same steps); at 0.48.0 946d8c51... and 6591981a...;   // P6-04a (L-M1): the reference text stamped 0.48.0 (p3_report_reference.py --version 0.48.0, same steps); at 0.47.0 836eb329... and 1f9985eb...;   // P6-05 (L-M1): the reference text stamped 0.47.0 (p3_report_reference.py --version 0.47.0, same steps); at 0.46.0 e595778e... and eb9e40b1...; P6-04 (v23, generator 0.46.0, L-M1): the reference text stamped 0.46.0 (p3_report_reference.py --version 0.46.0: fixture h12-v3, these statements, report); at 0.45.0 6c96d1ba... and 43392e0f...; P6-03 (v23, generator 0.45.0, L-M1): the reference text stamped 0.45.0 (p6_02_serve.py p3_report_reference --version 0.45.0: fixture h12-v3, these statements, report); at 0.44.0 aeeaccc6... and f6a40a05...; P6-02 (v23, generator 0.44.0): the reference text (p6_02_serve.py p3_report_reference --version 0.44.0: fixture h12-v3, these statements, report); at 0.43.0 d52a4e75... and fb21ed18...; P6-01 (v22, generator 0.43.0): the reference text (p3_report_reference.py fixture h12-v3, these statements, report, default 0.43.0); at 0.42.0 e6adbb39... and 4451f613...; FA-05 (v22, generator 0.42.0): the reference text (p3_report_reference.py, default 0.42.0); at 0.41.0 c9f9c1e4... and e595d1de...; FA-04a (v21, generator 0.41.0): the reference text (p3_report_reference.py, default 0.41.0); at 0.40.0 d6459b5b... and 0d4cb2a3...; P1-07 (v20, generator 0.40.0, L-M1): the reference text stamped 0.40.0 (p3_report_reference.py, default 0.39.0 rules); at 0.39.0 f484a672... and cb01ff86...; FA-04 (v20): the reference text (p3_report_reference.py, default 0.39.0); at v19 c7f2b162... and 191af355...; FA-03a (v19): the reference text (p3_report_reference.py, default 0.38.0); at v18 b50035b5... and 0dac2ca5...; at v17 e63fc97f... and a5bfb606...
    CHECK(hrtest::sha_hex(full) == "34870ef10bc1d8bc9cd3d25c55596853f9ba470d69b7864908b7585b6e009297");
}

}  // TEST_SUITE
