// P6-09 site plans (docs/specs/p6-09-site-plans.md r2), 27.1 `worldgen-tests-structures-property-b`: shipped seeds 5 to 9
// at 512 and the fixtures structures-deep (rooms drop, the frontier placement runs, every chance of wear at 1000, six
// storeys lost), structures-dug (everything digs; four joins, the vault burrow certain) and structures-flat (one quarter
// level, one attempt, no veil, no digger, no catacomb) meet the invariants of 25, the readers and, for shipped data, the
// floor SS11; a fixture world is the same at threads 1 and 4. In the slow suite `structures-slow`
// (`worldgen-tests-slow-structures`): seeds 0 and 1 at 1024 against 0.58.0's identity golden (invariant 2, SS2), which
// runs now, and seed 3 at 2048.

#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_09_property_common.hpp"
#include "../p6_09a_identity.hpp"
#include "worldgen/inspect/hashes.hpp"
#include "worldgen/inspect/history_report.hpp"

using namespace p609prop;

namespace {

std::string history_text(const worldgen::db::WorldReader& r, worldgen::inspect::HistoryLevel level) {
    auto t = worldgen::inspect::build_history_report(r, level);
    REQUIRE(t.ok());
    // the reference's form: the bytes of the report without the generator_version line
    std::string out;
    std::size_t start = 0;
    const std::string& text = t.value();
    while (start < text.size()) {
        std::size_t end = text.find('\n', start);
        end = end == std::string::npos ? text.size() : end + 1;
        if (text.compare(start, 17, "generator_version") != 0) out.append(text, start, end - start);
        start = end;
    }
    return out;
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-09 25, 26 SS1, SS11: shipped seeds 5 to 9 at 512 meet the invariants, the readers and the floor") {
    P609_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 5; seed < 10; ++seed) {
        const std::string name = "shipped-" + std::to_string(seed) + "-512";
        check_world(p609api::generated(seed, 512, p609api::shipped(), name), shipped_tuning(), name, false);
    }
}

TEST_CASE("P6-09 25, 27.4: structures-deep, -dug and -flat seed 0 at 512 meet the invariants; what each fixture forces is seen") {
    P609_REQUIRE_INTEGRATED();
    using namespace col;
    const std::string deep = p609api::generated(0, 512, p609api::structures_content("structures-deep"), "structures-deep-0-512");
    check_world(deep, fixture_tuning("structures-deep"), "structures-deep-0-512", true);
    const World wd = load_world(deep);
    CHECK(wd.meta_int("structures.rooms_dropped") > 0);
    CHECK(wd.meta_int("structures.frontier") > 0);
    CHECK(wd.meta_int("structures.great") == 0);
    I64 collapsed = 0, kept = 0;
    for (const IRow& r : wd.rooms) collapsed += r[R_STATE] == 2 ? 1 : 0;
    for (const IRow& s : wd.st) {
        if (s[S_DECAY] >= 2) kept += 1;
    }
    if (kept > 0) CHECK(collapsed > 0);   // every chance of collapse is 1000: all but the ways to items fall
    same_bytes(deep, p609api::generated(0, 512, p609api::structures_content("structures-deep"), "structures-deep-0-512-threads4", 4));

    const std::string dug = p609api::generated(0, 512, p609api::structures_content("structures-dug"), "structures-dug-0-512");
    check_world(dug, fixture_tuning("structures-dug"), "structures-dug-0-512", true);
    const World wg = load_world(dug);
    CHECK(wg.meta_int("structures.burrows") > 0);
    // a sealed place held by a digger has exactly one way-in burrow (invariant 10)
    std::map<I64, I64> way_in;
    std::map<I64, bool> sealed;
    for (const IRow& l : wg.links) {
        if (l[L_KIND] == 1) sealed[l[0]] = l[L_STATE] == 2;
        if (l[L_KIND] == 8 && l[L_A] == 0) ++way_in[l[0]];
    }
    for (const auto& [id, n] : way_in) {
        CHECK(n == 1);
        CHECK(sealed[id]);
    }

    const std::string flat = p609api::generated(0, 512, p609api::structures_content("structures-flat"), "structures-flat-0-512");
    check_world(flat, fixture_tuning("structures-flat"), "structures-flat-0-512", false);
    const World wf = load_world(flat);
    CHECK(wf.meta_int("structures.burrows") == 0);
    CHECK(wf.meta_int("structures.catacombs") == 0);
    for (const IRow& l : wf.levels) {
        if (l[2] == 8) CHECK(l[1] == -1);   // quarter_levels_max 1: no quarter level below the hall level (kind 8 rows: none)
    }
    for (const IRow& s : wf.st) {
        CHECK(s[27] == 0);   // veil 0
        CHECK(s[28] == 0);
    }
}

}  // TEST_SUITE

TEST_SUITE("structures-slow" * doctest::skip()) {

TEST_CASE("P6-09 25 invariant 2, 26 SS2 (slow): seeds 0 and 1 at 1024 keep every 0.58.0 layer, table and history report") {
    for (std::uint64_t seed = 0; seed < 2; ++seed) {
        const std::string name = "shipped-" + std::to_string(seed) + "-1024";
        const std::string path = p609api::generated(seed, 1024, p609api::shipped(), name);
        if (p609api::live()) check_world(path, shipped_tuning(), name, true);
        auto opened = worldgen::db::WorldReader::open(path);
        REQUIRE(opened.ok());
        auto file = worldgen::inspect::hash_file(path);
        REQUIRE(file.ok());
        auto det = worldgen::inspect::detail_hashes(opened.value());
        REQUIRE(det.ok());
        std::vector<std::string> got;
        std::istringstream in(worldgen::inspect::format_detail(file.value(), det.value()));
        for (std::string l; std::getline(in, l);) {
            bool drop = l.rfind("file ", 0) == 0 || l.rfind("schema ", 0) == 0 || l.rfind("table meta ", 0) == 0;
            for (const std::string& t : new_tables()) drop = drop || l.rfind("table " + t + " ", 0) == 0;
            if (!drop) got.push_back(name + " " + l);
        }
        for (const auto level : {worldgen::inspect::HistoryLevel::summary, worldgen::inspect::HistoryLevel::full}) {
            got.push_back(name + " history " + (level == worldgen::inspect::HistoryLevel::summary ? "summary " : "full ") +
                          worldgen::sha256_hex(std::string_view(history_text(opened.value(), level))));
        }
        std::vector<std::string> want;
        for (const std::string& l : identity_golden_lines()) {
            if (l.rfind(name + " ", 0) == 0) want.push_back(l);
        }
        REQUIRE(want.size() > 40U);
        CHECK(p609a_identity::narrowed(got) == p609a_identity::narrowed(want));   // P6-09a 20.2 step 9: without the catalogue lines and the report hashes
    }
}

TEST_CASE("P6-09 25, 26 SS1 (slow): seed 3 at 2048 meets the invariants") {
    P609_REQUIRE_INTEGRATED();
    check_world(p609api::generated(3, 2048, p609api::shipped(), "shipped-3-2048"), shipped_tuning(), "shipped-3-2048", false);
}

}  // TEST_SUITE
