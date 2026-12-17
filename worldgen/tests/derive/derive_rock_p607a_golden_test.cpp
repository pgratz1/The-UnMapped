// P6-07a rock character (docs/specs/p6-07a-rock-character.md r1), 18.1 `worldgen-tests-rock-golden` and 18.3: the port
// (p6_07a_checks.hpp) against worldgen/tests/golden/p6-07a-rock.txt, written by the test writer's reference
// (worldgen/tests/reference/p6_07a_rock_reference.py golden). Every vector line (data, s(t), keys, nodes, sites, field
// points, lattice, ranks, picks, densities, weights, the worked example, the grids) must be the port's; each world case's
// lines must be the port's on the world the test generates (0.52.0 before integration: the stage's exact input), the
// reader lines the port's on the corrupt models of rock-small seed 0, and after integration the stored table and layer
// must hash as the golden's. The 1024 cases are in the slow suite `rock-slow`.

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_07a_api.hpp"

namespace {

using namespace p607a_f;

std::vector<std::string> port_vectors() {
    std::vector<std::string> L;
    for (const auto& part : {data_lines(), vector_lines(), example_lines(), grid_lines(parse_grids())}) L.insert(L.end(), part.begin(), part.end());
    return L;
}
// The line kind: the first word, but `field` lines are of two kinds, the tuning fields
// (`field <name> ...`) and the warp vectors (`field <seed> <n> ...`).
std::string word(const std::string& l) {
    const std::string w = l.substr(0, l.find(' '));
    if (w == "field" && l.size() > 6 && l[6] >= '0' && l[6] <= '9') return "field-vector";
    return w;
}

void check_case(const std::string& name, const std::string& path, const Tuning& t, bool reader) {
    CAPTURE(name);
    const World w = load_world(path);
    const std::vector<std::string> want = golden_with("case " + name + " ");
    REQUIRE_FALSE(want.empty());
    const auto [got, res] = world_lines(name, w, t);
    CHECK(got == want);
    if (reader) CHECK(reader_lines(w, res, t) == golden_with("reader "));
    if (!p607aapi::live()) return;
    REQUIRE(w.stored.has_value());
    REQUIRE(w.layer.has_value());
    CHECK(table_hash(*w.stored) == want[1].substr(want[1].rfind(' ') + 1));
    CHECK(layer_hash(*w.layer, w.n) == want[2].substr(want[2].rfind(' ') + 1));
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-07a 18.3: for every line kind the port writes, the golden file's lines of that kind are the port's, in order") {
    const std::vector<std::string> port = port_vectors();
    std::map<std::string, std::vector<std::string>> pk, gk;
    for (const std::string& l : port) pk[word(l)].push_back(l);
    for (const std::string& l : golden_lines()) gk[word(l)].push_back(l);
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
}

TEST_CASE("P6-07a 18.3: the golden's constant, stream, code, field, fixture, meta_key and report_key lines") {
    const std::vector<std::string> want = {"constant version " + std::string(VERSION),
                                           "constant schema " + d(SCHEMA),
                                           "constant report_header " + std::string(REPORT_HEADER),
                                           "constant streams " + d(STREAM_COUNT),
                                           "constant layer_id " + d(LAYER_ID),
                                           "constant all_composites " + d(ALL_COMPOSITES),
                                           "constant square_m " + d(ROCK_SQUARE_M),
                                           "constant jitter_min_m " + d(ROCK_JITTER_MIN_M),
                                           "constant jitter_span_m " + d(ROCK_JITTER_SPAN_M),
                                           "constant warp_m " + d(ROCK_WARP_M),
                                           "constant warp_wave_m " + d(ROCK_WARP_WAVE_M)};
    CHECK(golden_with("constant ") == want);
    CHECK(std::string(p607aapi::GENERATOR_SPEC) == VERSION);
    std::vector<std::string> s;
    for (const auto& [name, id] : streams()) s.push_back("stream " + name + " " + d(id));
    CHECK(golden_with("stream ") == s);
    std::vector<std::string> c;
    for (std::size_t k = 0; k < 6; ++k) {
        const auto& col = character_colour()[k];
        c.push_back("code character " + d(static_cast<I64>(k)) + " " + characters()[k] + " " + d(col[0]) + " " + d(col[1]) + " " + d(col[2]));
    }
    for (std::size_t k = 0; k < 4; ++k) {
        const auto& col = type_colour()[k];
        c.push_back("code type " + d(static_cast<I64>(k)) + " " + types()[k] + " " + d(col[0]) + " " + d(col[1]) + " " + d(col[2]));
    }
    c.push_back("code composite rock 3 rock character by district, shaded by slope");
    c.push_back("code composite rock_type 4 rock type by district, shaded by slope");
    CHECK(golden_with("code ") == c);
    std::vector<std::string> f, fx, mk, rk;
    for (const Field& x : fields()) f.push_back("field " + x.name + " " + d(x.lo) + " " + d(x.hi) + " " + d(x.value));
    for (const std::string name : {"plain", "forced"}) {
        for (const auto& [k, v] : fixture_edits(name)) fx.push_back("fixture " + name + " " + k + " " + d(v));
    }
    for (const auto& k : meta_keys()) mk.push_back("meta_key " + k);
    for (const auto& k : report_keys()) rk.push_back("report_key " + k);
    std::vector<std::string> g;
    for (const std::string& l : golden_with("field ")) {
        if (word(l) == "field") g.push_back(l);
    }
    CHECK(g == f);
    CHECK(golden_with("fixture ") == fx);
    CHECK(golden_with("meta_key ") == mk);
    CHECK(golden_with("report_key ") == rk);
}

TEST_CASE("P6-07a 18.3: rock-small seeds 0 to 4 at 512 are the golden's, and seed 0's reader lines") {
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const std::string name = "rock-small-" + std::to_string(seed) + "-512";
        check_case(name, p607aapi::generated(seed, 512, p607aapi::rock_content("small"), "small-" + std::to_string(seed)), fixture_tuning("small"), seed == 0);
    }
}

}  // TEST_SUITE

TEST_SUITE("rock-slow" * doctest::skip()) {

TEST_CASE("P6-07a 18.3 (slow): shipped seeds 0 and 1 at 1024 are the golden's") {
    const Tuning t = p607aapi::live() ? p607aapi::rock_tuning(p607aapi::shipped()) : shipped_tuning();
    CHECK(t == shipped_tuning());
    for (std::uint64_t seed = 0; seed < 2; ++seed) {
        const std::string name = "shipped-" + std::to_string(seed) + "-1024";
        check_case(name, p607aapi::generated(seed, 1024, p607aapi::shipped(), name), t, false);
    }
}

}  // TEST_SUITE
