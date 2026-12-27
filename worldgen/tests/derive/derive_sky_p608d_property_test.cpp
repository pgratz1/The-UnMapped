// P6-08d the sky table (docs/specs/p6-08d-sky-table.md r1), 22.1 `worldgen-tests-sky-property`: shipped seeds 0 to 9 at 512
// and `--races elf,orc` seeds 0 to 4 at 512, invariants 1 to 6 of 19 (the order's rules H1 to H5 at their levels, level 1
// with shipped data, figures with one brightest heart and connected lines, the separations of 7, the day table of 4, the
// reader's recomputation through SkyIndex::load, the floor SY5, the height SY6 and the day table's SY8 figures), and the
// same bytes with threads 1 and 4. In the slow suite `sky-slow` (`worldgen-tests-slow-sky`): shipped seeds 0 and 1 at 1024
// against 0.57.0's identity golden (invariant 5) and seed 3 at 2048.

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "../db_test_support.hpp"
#include "p6_08d_api.hpp"
#include "../p6_09a_identity.hpp"
#include "worldgen/inspect/hashes.hpp"
#include "worldgen/inspect/history_report.hpp"

namespace {

using namespace p608d_f;

void check_world(const std::string& path, const Tuning& t, bool shipped_data = true) {
    CAPTURE(path);
    const World w = load_world(path);
    REQUIRE(w.ran_sky());
    const auto bad = invariants(w, t);   // with round 2's bands: every centre in its tide's band
    CHECK_MESSAGE(bad.empty(), (bad.empty() ? std::string() : bad[0]));
    CHECK(p608dapi::index_problem(path).empty());   // SK0 to SK10: every table equals the recomputation (invariant 4)
    const auto fig = figure_problems(w);           // round 2 notes 4: each figure has its asterism's stars, heart and lines
    CHECK_MESSAGE(fig.empty(), (fig.empty() ? std::string() : fig[0]));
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

TEST_CASE("P6-08d round 2 notes 1, 2: shipped seeds 0 to 9 at 512 and dwarf,human,goblin 0 to 4: bands, culmination, separation") {
    // For each world: every constellation in its tide's band; the lowest centre culminates at least 40 degrees (2800 su) at
    // latitude 52; the smallest separation between stars of different constellations at least gap_min_su (105) and between
    // stars of one constellation at least star_gap_su (14); every cyclic neighbour pair of tides in different bands; and
    // figures of the asterisms' star counts.
    P608D_REQUIRE_INTEGRATED();
    const Tuning t = shipped_tuning();
    std::vector<std::string> paths;
    for (std::uint64_t seed = 0; seed < 10; ++seed) paths.push_back(p608dapi::generated(seed, 512, p608dapi::shipped(), "shipped-" + std::to_string(seed) + "-512"));
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        paths.push_back(p608dapi::generated_races(seed, 512, p608dapi::shipped(), "dhg-" + std::to_string(seed), "dwarf,human,goblin"));
    }
    I64 lowest = 100000;
    for (const std::string& path : paths) {
        CAPTURE(path);
        const World w = load_world(path);
        REQUIRE(w.constellations.size() == 15U);
        std::map<I64, I64> band_at;
        for (const Cells& c : w.constellations) {
            const I64 tide = c[1].integer, dec = c[5].integer;
            CHECK(dec >= band_dec_min(t, tide));
            CHECK(dec <= band_dec_max(t, tide));
            CHECK(6300 - std::abs(t.at("latitude_su") - dec) >= 2800);
            lowest = std::min(lowest, dec);
            band_at[tide] = band_of(t, tide);
        }
        for (I64 tide = 1; tide <= TIDES; ++tide) CHECK(band_at.at(tide) != band_at.at(tide % TIDES + 1));
        std::vector<Vec3> v;
        for (const Star& s : w.stars) v.push_back(unit_vec(s.ra, s.dec));
        for (std::size_t i = 0; i < w.stars.size(); ++i) {
            for (std::size_t j = i + 1; j < w.stars.size(); ++j) {
                const Star &a = w.stars[i], &b = w.stars[j];
                if (a.role == 4 || b.role == 4) continue;
                CHECK_FALSE(closer(v[i], v[j], a.god == b.god ? t.at("star_gap_su") : t.at("gap_min_su")));
            }
        }
        const auto fig = figure_problems(w);
        CHECK_MESSAGE(fig.empty(), (fig.empty() ? std::string() : fig[0]));
    }
    CHECK(lowest >= 140);   // 90 - |52 - 2| = 40 degrees at the lowest possible centre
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
            // the five sky tables, and the nine tables P6-09 adds after this stage (P6-09 ruling R4-4: the golden was
            // recorded from 0.57.0, which has neither; a later stage's new tables are not this stage's identity)
            for (const char* p : {"file ", "schema ", "table meta ", "table sky_day ", "table sky_tide ", "table sky_constellation ",
                                  "table sky_star ", "table sky_line ", "table structure_kit ", "table structure_style ",
                                  "table structure_digger ", "table structure ", "table structure_site ", "table structure_level ",
                                  "table structure_room ", "table structure_link ", "table structure_item ",
                                  "table matter ", "table matter_actor ", "table matter_dungeon ", "table matter_event ", "table matter_hook ", "table matter_key ", "table matter_kind ", "table matter_place ",
                                  "table matter_side ", "table matter_ending ", "table matter_link ", "table matter_rumour "})   // P6-09e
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
        CHECK(p609a_identity::narrowed(got) == p609a_identity::narrowed(want));   // P6-09a 20.2 step 9: without the catalogue lines and the report hashes
    }
}

TEST_CASE("P6-08d 19, 20 SY1 (slow): seed 3 at 2048") {
    P608D_REQUIRE_INTEGRATED();
    check_world(p608dapi::generated(3, 2048, p608dapi::shipped(), "shipped-3-2048"), shipped_tuning());
}

}  // TEST_SUITE
