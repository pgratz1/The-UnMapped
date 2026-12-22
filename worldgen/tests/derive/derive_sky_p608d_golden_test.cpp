// P6-08d the sky table (docs/specs/p6-08d-sky-table.md r1), 22.1 `worldgen-tests-sky-golden` and 22.3: the generated worlds
// against worldgen/tests/golden/p6-08d-sky.txt, written by the test writer's reference
// (worldgen/tests/reference/p6_08d_sky_reference.py golden) from the god and race rows and the seed of 0.57.0 worlds. A
// world's five table lines (rows and hash), its nine stage meta keys, its [sky] report block and the pixel hashes of
// render_sky for tides 1 and 8 must be the golden's. sky-small seeds 0 to 4 and sky-field seed 0 at 512 here; the shipped
// seeds 0 and 1 at 1024 in the slow suite `sky-slow`. The golden's own consistency (constants, meta keys, the shipped
// pantheon the reference assumed) is checked now.

#include <cstdint>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_08d_api.hpp"
#include "worldgen/core/sha256.hpp"

namespace {

using namespace p608d_f;

void check_golden_case(const std::string& name, const std::string& path) {
    CAPTURE(name);
    const std::vector<std::string> tables = case_lines(name, "table"), report = case_lines(name, "report"),
                                   meta = case_lines(name, "meta"), render = case_lines(name, "render");
    REQUIRE(tables.size() == 5U);
    REQUIRE(meta.size() == 9U);
    REQUIRE(report.size() == 19U);
    CHECK(table_lines(path) == tables);
    const World w = load_world(path);
    for (const std::string& l : meta) {
        const auto kv = words(l);
        CAPTURE(l);
        CHECK(w.meta_int(kv[0]) == std::stoll(kv[1]));
    }
    CHECK(sky_block(p608dapi::world_report(path)) == report);
    for (const std::string& l : render) {
        CAPTURE(l);
        const auto kv = words(l);
        const auto px = p608dapi::engine_render_sky(path, std::stoi(kv[0]));
        REQUIRE(px.has_value());
        CHECK(px->size() == 1024U * 1024U * 4U);
        CHECK(worldgen::sha256_hex(std::span<const std::uint8_t>(*px)) == kv[1]);
    }
    CHECK(p608dapi::index_problem(path).empty());
}

}  // namespace

TEST_SUITE("sky-golden") {

TEST_CASE("P6-08d 22.3: the golden file's constants and meta keys are the spec's, and the shipped pantheon is chronology's") {
    CHECK(golden_with("constant version ") == std::vector<std::string>{std::string("constant version ") + VERSION});
    CHECK(golden_with("constant schema ") == std::vector<std::string>{"constant schema " + d(SCHEMA)});
    CHECK(golden_with("constant report_header ") == std::vector<std::string>{std::string("constant report_header ") + REPORT_HEADER});
    CHECK(golden_with("constant streams ") == std::vector<std::string>{"constant streams " + d(STREAM_COUNT)});
    CHECK(golden_with("constant half_pi_q30 ") == std::vector<std::string>{"constant half_pi_q30 " + d(HALF_PI_Q30)});
    std::vector<std::string> st;
    for (const auto& [n, s] : streams()) st.push_back("constant stream " + d(n) + " " + s);
    CHECK(golden_with("constant stream 1") == st);
    std::vector<std::string> fs;
    for (const Field& f : fields()) fs.push_back("field " + f.name + " " + d(f.lo) + " " + d(f.hi) + " " + d(f.shipped));
    CHECK(golden_with("field ") == fs);
    const auto mk = golden_with("meta_keys ");
    REQUIRE(mk.size() == 1U);
    const auto w = words(mk[0]);
    CHECK(std::stoll(w[1]) == static_cast<I64>(meta_keys().size()));
    CHECK(std::vector<std::string>(w.begin() + 2, w.end()) == meta_keys());
    // the fixture files hold every field (22.4)
    for (const char* f : {"sky-small", "sky-field", "sky-tight", "sky-overlap"}) CHECK(read_fields(fixture_path(f)).size() == fields().size());
    CHECK(fixture_tuning("sky-small") == shipped_tuning());
}

TEST_CASE("P6-08d 22.3: the shipped god rows of a generated world are the reference's hand pantheon") {
    // chronology (0.57.0 and later) writes the same fifteen gods for every seed; the golden's presence and hand lines rest on
    // their ids, camps, domains and races (unit test shipped_gods()).
    const std::string path = p608dapi::generated_until(0, 512, p608dapi::shipped(), "chron-0", "chronology");
    const World w = load_world(path);
    REQUIRE(w.gods.size() == 15U);
    const std::vector<std::array<I64, 4>> want = {{1, 0, 1, 1}, {2, 2, 1, 2}, {3, 1, 1, 3}, {4, 0, 1, 4}, {5, 1, 1, 5},
                                                  {6, 2, 1, 6}, {7, 2, 2, 0}, {8, 1, 5, 0}, {9, 2, 3, 0}, {10, 0, 4, 0},
                                                  {11, 0, 8, 0}, {12, 0, 7, 0}, {13, 2, 9, 0}, {14, 1, 2, 0}, {15, 1, 6, 0}};
    for (std::size_t i = 0; i < 15; ++i) {
        const God& g = w.gods[i];
        CHECK(std::array<I64, 4>{g.id, g.camp, g.domain, g.race} == want[i]);
    }
    for (I64 r = 1; r <= 6; ++r) {
        REQUIRE(w.races.count(r));
        CHECK(w.races.at(r).present == 1);
        if (r > 1) CHECK(w.races.at(r).awakening.value_or(-1) > w.races.at(r - 1).awakening.value_or(-1));   // C3
    }
}

TEST_CASE("P6-08d 22.3: sky-small seeds 0 to 4 at 512 equal the golden") {
    P608D_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const std::string name = "sky-small-" + std::to_string(seed) + "-512";
        check_golden_case(name, p608dapi::generated(seed, 512, p608dapi::sky_content("sky-small"), name));
    }
}

TEST_CASE("P6-08d 22.3, 6.7: sky-field seed 0 at 512 (300 field stars, a 28-day moon new on day 1, spread 0) equals the golden") {
    P608D_REQUIRE_INTEGRATED();
    check_golden_case("sky-field-0-512", p608dapi::generated(0, 512, p608dapi::sky_content("sky-field"), "sky-field-0-512"));
}

}  // TEST_SUITE

TEST_SUITE("sky-slow" * doctest::skip()) {

TEST_CASE("P6-08d 22.3 (slow): shipped seeds 0 and 1 at 1024 equal the golden") {
    P608D_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 2; ++seed) {
        const std::string name = "shipped-" + std::to_string(seed) + "-1024";
        check_golden_case(name, p608dapi::generated(seed, 1024, p608dapi::shipped(), name));
    }
}

}  // TEST_SUITE
