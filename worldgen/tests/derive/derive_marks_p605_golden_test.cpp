// P6-05 land marks (docs/specs/p6-05-land-marks.md r1), 20.1 `worldgen-tests-marks-golden` and 21: the port
// (p6_05_checks.hpp) against worldgen/tests/golden/p6-05-marks.txt, written by the test writer's reference
// (worldgen/tests/reference/p6_05_land_marks_reference.py golden). Every vector line (data, isqrt, radius, order,
// drawing, groups, burial, grids, reader checks) must be the port's; each world case's lines must be the port's on the
// world the test generates (0.46.0 before integration: the stage's exact input), and after integration the stored table
// must hash as the golden's. The 1024 cases are in the slow suite `marks-slow`.

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_05_api.hpp"

namespace {

using namespace p605_f;

std::vector<std::string> port_vectors() {
    const std::vector<Grid> grids = parse_grids();
    std::vector<std::string> L;
    for (const auto& part : {data_lines(), vector_lines(), drawing_lines(), grid_lines(grids), reader_lines(grids)}) L.insert(L.end(), part.begin(), part.end());
    return L;
}
std::vector<std::string> golden_vectors() {
    std::vector<std::string> L;
    for (const std::string& l : golden_lines()) {
        if (l.rfind("case ", 0) != 0) L.push_back(l);
    }
    return L;
}

void check_case(const std::string& name, const std::string& path, const Tuning& t) {
    CAPTURE(name);
    const World w = load_world(path);
    const std::vector<std::string> want = golden_with("case " + name + " ");
    REQUIRE_FALSE(want.empty());
    const std::vector<std::string> got = world_lines(name, w, t);
    CHECK(got == want);
    if (!p605api::live()) return;
    REQUIRE(w.stored.has_value());
    CHECK(table_hash(*w.stored) == want[1].substr(want[1].rfind(' ') + 1));
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-05 21: for every line kind the port writes, the golden file's lines of that kind are the port's, in order") {
    const std::vector<std::string> port = port_vectors(), gold = golden_vectors();
    const auto word = [](const std::string& l) { return l.substr(0, l.find(' ')); };
    std::map<std::string, std::vector<std::string>> pk, gk;
    for (const std::string& l : port) pk[word(l)].push_back(l);
    for (const std::string& l : gold) gk[word(l)].push_back(l);
    REQUIRE_FALSE(pk.empty());
    for (const auto& [k, lines] : pk) {
        CAPTURE(k);
        const std::vector<std::string>& g = gk[k];
        CHECK(lines.size() == g.size());
        std::size_t bad = 0;
        for (std::size_t i = 0; i < std::min(lines.size(), g.size()) && bad < 10; ++i) {
            if (lines[i] != g[i]) {
                ++bad;
                FAIL_CHECK("line " << i << "\n  port:   " << lines[i] << "\n  golden: " << g[i]);
            }
        }
    }
    std::string only_golden;
    for (const auto& [k, lines] : gk) {
        if (pk.count(k) == 0U) only_golden += " " + k;
    }
    MESSAGE("golden line kinds the port does not write (checked by their own cases):" << only_golden);
}

TEST_CASE("P6-05 21: the golden's constant, code, field, small and meta_key lines are the port's and the adapter's") {
    std::vector<std::string> want = {"constant version " + std::string(p605api::GENERATOR_SPEC),
                                     "constant schema " + d(p605api::SCHEMA_SPEC),
                                     "constant report_header " + std::string(p605api::REPORT_HEADER_SPEC),
                                     "constant streams " + d(p605api::STREAMS_SPEC),
                                     "constant mark_radius_max " + d(MARK_RADIUS_MAX),
                                     "constant old_ruin_years " + d(OLD_RUIN_YEARS),
                                     "constant site_group_radius " + d(SITE_GROUP_RADIUS),
                                     "constant site_group_min " + d(SITE_GROUP_MIN),
                                     "constant site_group_glyph " + d(SITE_GROUP_GLYPH),
                                     "constant burial_clear " + d(BURIAL_CLEAR)};
    CHECK(golden_with("constant ") == want);
    want.clear();
    for (int k = 1; k <= 8; ++k) want.push_back("code kind " + d(k) + " " + kind_words()[sz(k)]);
    for (int s = 1; s <= 15; ++s) want.push_back("code source " + d(s) + " " + source_words()[sz(s)] + " " + d(source_kind(s)));
    for (I64 k = 1; k <= 8; ++k) {
        const auto c = mark_colour(k);
        want.push_back("code colour " + d(k) + " " + d(c[0]) + " " + d(c[1]) + " " + d(c[2]));
    }
    std::string pr = "code priority";
    for (const I64 k : priority()) pr += " " + d(k);
    want.push_back(pr);
    CHECK(golden_with("code ") == want);
    std::vector<std::string> f, sm, mk;
    for (const Field& x : fields()) {
        f.push_back("field " + x.name + " " + d(x.lo) + " " + d(x.hi) + " " + d(x.value));
        sm.push_back("small " + x.name + " " + d(small_tuning().at(x.name)));
        mk.push_back("meta_key marks." + x.name);
    }
    CHECK(golden_with("field ") == f);
    CHECK(golden_with("small ") == sm);
    CHECK(golden_with("meta_key ") == mk);
    CHECK(golden_with("meta_key ").size() == meta_keys().size());
}

TEST_CASE("P6-05 21: marks-small seeds 0 to 4 at 512 are the golden's") {
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const std::string name = "marks-small-" + std::to_string(seed) + "-512";
        check_case(name, p605api::generated(seed, 512, p605api::marks_small(), "small-" + std::to_string(seed)), small_tuning());
    }
}

}  // TEST_SUITE

TEST_SUITE("marks-slow" * doctest::skip()) {

TEST_CASE("P6-05 21 (slow): shipped seeds 0 and 1 at 1024 are the golden's") {
    const Tuning t = p605api::live() ? p605api::marks_tuning(p605api::shipped()) : shipped_tuning();
    for (std::uint64_t seed = 0; seed < 2; ++seed) {
        const std::string name = "shipped-" + std::to_string(seed) + "-1024";
        check_case(name, p605api::generated(seed, 1024, p605api::shipped(), name), t);
    }
}

}  // TEST_SUITE
