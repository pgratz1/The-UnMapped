// P6-08d the sky table (docs/specs/p6-08d-sky-table.md r1), 22.1 `worldgen-tests-sky-property`: shipped seeds 0 to 9 at 512
// and `--races elf,orc` seeds 0 to 4 at 512, invariants 1 to 6 of 19 (the order's rules H1 to H5 at their levels, level 1
// with shipped data, figures with one brightest heart and connected lines, the separations of 7, the day table of 4, the
// reader's recomputation through SkyIndex::load, the floor SY5, the height SY6 and the day table's SY8 figures), and the
// same bytes with threads 1 and 4. In the slow suite `sky-slow` (`worldgen-tests-slow-sky`): shipped seeds 0 and 1 at 1024
// against 0.57.0's identity golden (invariant 5) and seed 3 at 2048.

#include <algorithm>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "../db_test_support.hpp"
#include "p6_08d_api.hpp"
#include "worldgen/inspect/hashes.hpp"
#include "worldgen/inspect/history_report.hpp"

namespace {

using namespace p608d_f;

void check_world(const std::string& path, const Tuning& t, bool shipped_data = true) {
    CAPTURE(path);
    const World w = load_world(path);
    REQUIRE(w.ran_sky());
    const auto bad = invariants(w, t);
    CHECK_MESSAGE(bad.empty(), (bad.empty() ? std::string() : bad[0]));
    CHECK(p608dapi::index_problem(path).empty());   // SK0 to SK10: every table equals the recomputation (invariant 4)
    if (!shipped_data) return;
    CHECK(w.meta_int("sky.pantheon_full") == 1);
    CHECK(w.meta_int("sky.order_level") == 1);   // invariant 2
    const auto fp = floor_problems(w);
    CHECK_MESSAGE(fp.empty(), (fp.empty() ? std::string() : fp[0]));
    // SY8 on the stored day table (lead ruling L-2: midsummer 52 and midwinter 157 by definition; their day length is the
    // year's maximum and minimum, though days 51 to 54 and 156 to 159 tie)
    I64 dmin = 100000, dmax = -1, amin = 100000, amax = -1;
    bool dark = false, full = false;
    for (const DayRow& r : w.days) {
        dmin = std::min(dmin, r[7]);
        dmax = std::max(dmax, r[7]);
        amin = std::min(amin, r[6]);
        amax = std::max(amax, r[6]);
        dark = dark || r[11] == 0;
        full = full || r[11] == 1000;
    }
    CHECK(dmin == 480);
    CHECK(dmax == 960);
    CHECK(amin == 1166);
    CHECK(amax == 4154);
    CHECK(dark);
    CHECK(full);
    CHECK(w.days[51][7] == dmax);    // L-2: midsummer, day 52, holds the year's longest day
    CHECK(w.days[156][7] == dmin);   // L-2: midwinter, day 157, the shortest
}
void same_bytes(const std::string& a, const std::string& b) {
    CHECK(dbtest::file_sha256(a) == dbtest::file_sha256(b));
}
std::string history_text(const worldgen::db::WorldReader& r, worldgen::inspect::HistoryLevel level) {
    auto t = worldgen::inspect::build_history_report(r, level);
    REQUIRE(t.ok());
    // the reference's form: the lines without generator_version, joined by LF (split on LF keeps a last empty piece)
    std::string out;
    std::size_t start = 0;
    bool first = true;
    const std::string& s = t.value();
    while (true) {
        const std::size_t nl = s.find('\n', start);
        const std::string line = s.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
        if (line.find("generator_version") == std::string::npos) {
            out += (first ? "" : "\n") + line;
            first = false;
        }
        if (nl == std::string::npos) break;
        start = nl + 1;
    }
    return out;
}

}  // namespace

TEST_SUITE("sky-property") {

TEST_CASE("P6-08d 19, 20 SY1, SY5, SY6, SY8: shipped seeds 0 to 9 at 512") {
    P608D_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        check_world(p608dapi::generated(seed, 512, p608dapi::shipped(), "shipped-" + std::to_string(seed) + "-512"), shipped_tuning());
    }
}

TEST_CASE("P6-08d 19, 23 R-1: --races elf,orc seeds 0 to 4 at 512 (creators of absent peoples are free gods)") {
    P608D_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const std::string path = p608dapi::generated_races(seed, 512, p608dapi::shipped(), "elforc-" + std::to_string(seed), "elf,orc");
        check_world(path, shipped_tuning());
        const World w = load_world(path);
        // the four absent peoples' creators (gods 2 to 5) are kind 4; elf and orc creators kind 3, elf's tide first
        I64 elf = 0, orc = 0;
        for (const auto& r : w.tides) {
            if (r[1] >= 2 && r[1] <= 5) CHECK(r[4] == 4);
            if (r[1] == 1) elf = r[0];
            if (r[1] == 6) orc = r[0];
            if (r[1] == 1 || r[1] == 6) CHECK(r[4] == 3);
        }
        CHECK(elf < orc);
    }
}

TEST_CASE("P6-08d 19 invariant 6: two runs and threads 1 and 4 give the same bytes") {
    P608D_REQUIRE_INTEGRATED();
    const std::string a = p608dapi::generated(2, 512, p608dapi::shipped(), "shipped-2-512");
    same_bytes(a, p608dapi::generated(2, 512, p608dapi::shipped(), "shipped-2-512-threads4", 4));
    same_bytes(a, p608dapi::generated(2, 512, p608dapi::shipped(), "shipped-2-512-again"));
    const std::string f = p608dapi::generated(0, 512, p608dapi::sky_content("sky-field"), "sky-field-0-512");
    check_world(f, fixture_tuning("sky-field"), false);
    same_bytes(f, p608dapi::generated(0, 512, p608dapi::sky_content("sky-field"), "sky-field-0-512-threads4", 4));
}

}  // TEST_SUITE

TEST_SUITE("sky-slow" * doctest::skip()) {

TEST_CASE("P6-08d 19 invariant 5, 20 SY2 (slow): seeds 0 and 1 at 1024 keep every 0.57.0 layer, table and history report") {
    for (std::uint64_t seed = 0; seed < 2; ++seed) {
        const std::string name = "shipped-" + std::to_string(seed) + "-1024";
        const std::string path = p608dapi::generated(seed, 1024, p608dapi::shipped(), name);
        if (p608dapi::live()) check_world(path, shipped_tuning());
        auto opened = worldgen::db::WorldReader::open(path);
        REQUIRE(opened.ok());
        auto file = worldgen::inspect::hash_file(path);
        REQUIRE(file.ok());
        auto det = worldgen::inspect::detail_hashes(opened.value());
        REQUIRE(det.ok());
        std::vector<std::string> got;
        std::istringstream in(worldgen::inspect::format_detail(file.value(), det.value()));
        for (std::string l; std::getline(in, l);) {
            bool drop = false;
            for (const char* p : {"file ", "schema ", "table meta ", "table sky_day ", "table sky_tide ", "table sky_constellation ",
                                  "table sky_star ", "table sky_line "})
                drop = drop || l.rfind(p, 0) == 0;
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
        CHECK(got == want);   // before integration the world is 0.57.0 itself, which recorded the golden
    }
}

TEST_CASE("P6-08d 19, 20 SY1 (slow): seed 3 at 2048") {
    P608D_REQUIRE_INTEGRATED();
    check_world(p608dapi::generated(3, 2048, p608dapi::shipped(), "shipped-3-2048"), shipped_tuning());
}

}  // TEST_SUITE
