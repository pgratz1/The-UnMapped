// P6-07a rock character (docs/specs/p6-07a-rock-character.md r1), 18.1 `worldgen-tests-rock-property`: shipped seeds 0 to
// 9 at 512 and a rock-forced world: invariants 1 to 3 and 5 of 16 (thread counts 1 and 4); and the slow suite `rock-slow`
// (`worldgen-tests-slow-rock`): seeds 0 and 1 at 1024 against 0.52.0's identity golden (invariant 4), seed 3 at 2048.
//
// Before integration the port's own output on the 0.52.0 worlds is held to invariants 1 and 3 and to its own reader; after
// integration the stored layer, rows and meta keys must be the port's (invariant 2), RockIndex::load must pass, and a run
// on four threads and a second run must give the same file bytes (invariant 5). R-6: the thread and rerun comparison
// covers seeds 0 and 1 and the forced world, not all ten seeds, to keep the entry within its time budget.

#include <algorithm>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "../db_test_support.hpp"
#include "p6_07a_api.hpp"
#include "../p6_09a_identity.hpp"
#include "worldgen/inspect/hashes.hpp"

namespace {

using namespace p607a_f;

// Invariants 1 to 3 (and the meta keys) on one world under tuning t.
void check_world(const std::string& path, const Tuning& t) {
    CAPTURE(path);
    const World w = load_world(path);
    const Result res = derive(w.seed, w.n, w.elev, w.water, w.ore, t);
    for (const std::string& f : invariant_failures(res.rows, res.F, w.n)) FAIL_CHECK(f);
    Model m{w.seed, w.n, w.stages, {}, res.rows, res.F};
    if (!ran_rock(m.stages)) m.stages.push_back("rock");
    for (const auto& [k, v] : meta_values(t, res)) m.meta[k] = v;
    CHECK(tables_problem(m, w.elev, w.water, w.ore).empty());
    I64 land = 0;
    for (const Row& r : res.rows) land += r[4];
    I64 land_cells = 0;
    for (const I64 x : w.water) land_cells += (x == 0 || x == 1) ? 1 : 0;
    CHECK(land == land_cells);
    if (!p607aapi::live()) return;
    REQUIRE(w.stored.has_value());
    REQUIRE(w.layer.has_value());
    CHECK(*w.layer == res.F);
    CHECK(*w.stored == res.rows);
    for (const auto& [k, v] : meta_values(t, res)) {
        CAPTURE(k);
        CHECK((w.meta.count(k) != 0U ? w.meta.at(k) : std::string("(missing)")) == v);
    }
    for (const std::string& f : invariant_failures(*w.stored, *w.layer, w.n)) FAIL_CHECK(f);
    CHECK(p607aapi::index_problem(path).empty());
}
void same_bytes(const std::string& a, const std::string& b) {
    CAPTURE(a);
    CAPTURE(b);
    CHECK(dbtest::read_file(a) == dbtest::read_file(b));
}

}  // namespace

TEST_SUITE("derive") {

TEST_CASE("P6-07a 16 invariants 1 to 3: shipped seeds 0 to 9 at 512") {
    for (std::uint64_t seed = 0; seed < 10; ++seed) {
        check_world(p607aapi::generated(seed, 512, p607aapi::shipped(), "shipped-" + std::to_string(seed)), shipped_tuning());
    }
}

TEST_CASE("P6-07a 16 invariant 5: a second run and a run on four threads give the same bytes (seeds 0 and 1)") {
    P607A_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 2; ++seed) {
        const std::string one = p607aapi::generated(seed, 512, p607aapi::shipped(), "shipped-" + std::to_string(seed));
        same_bytes(one, p607aapi::generated(seed, 512, p607aapi::shipped(), "again-" + std::to_string(seed)));
        same_bytes(one, p607aapi::generated(seed, 512, p607aapi::shipped(), "threads4-" + std::to_string(seed), 4));
    }
}

TEST_CASE("P6-07a 18.4 rock-forced: the floor fires for five characters and every world shows all six; plain turns it off") {
    const std::string path = p607aapi::generated(0, 512, p607aapi::rock_content("forced"), "forced-0");
    check_world(path, fixture_tuning("forced"));
    const World w = load_world(path);
    const Result res = derive(w.seed, w.n, w.elev, w.water, w.ore, fixture_tuning("forced"));
    CHECK(res.applied >= 5);
    std::set<I64> chars, tys;
    for (const Row& r : res.rows) {
        if (r[5] >= 1) {   // floor_min_cells 1
            chars.insert(r[6]);
            tys.insert(r[7]);
        }
    }
    CHECK(chars.size() == 6U);
    CHECK(tys.size() == 4U);
    const Result plain = derive(w.seed, w.n, w.elev, w.water, w.ore, fixture_tuning("plain"));
    CHECK(plain.applied == 0);
    if (!p607aapi::live()) return;
    same_bytes(path, p607aapi::generated(0, 512, p607aapi::rock_content("forced"), "forced-0-threads4", 4));
    check_world(p607aapi::generated(0, 512, p607aapi::rock_content("plain"), "plain-0"), fixture_tuning("plain"));
}

}  // TEST_SUITE

TEST_SUITE("rock-slow" * doctest::skip()) {

// P6-09a 20.2 step 9 ("identity goldens that do not exclude later tables"): the four hooks tables moved by design after
// 0.52.0 (P6-07b 0.53.0: the hook polish; P6-08a 0.57.0: template 26 and its rows), so they are not this stage's identity.
// Their rows are held by p6-07b-floor.txt, p6-08a-identity.txt (hooks 1 to 25) and the hooks suites.
static bool later_hooks_line(const std::string& l) {
    for (const char* p : {"table quest_hook ", "table quest_hook_param ", "table quest_template ", "table quest_template_param "}) {
        if (l.rfind(p, 0) == 0) return true;
    }
    return false;
}

TEST_CASE("P6-07a 16 invariant 4, 17 RC2 (slow): seeds 0 and 1 at 1024 keep every 0.52.0 layer and table but meta") {
    for (std::uint64_t seed = 0; seed < 2; ++seed) {
        const std::string name = "shipped-" + std::to_string(seed) + "-1024";
        const std::string path = p607aapi::generated(seed, 1024, p607aapi::shipped(), name);
        check_world(path, shipped_tuning());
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
            // P6-08 (0.55.0): the three plan tables of a later stage are not this stage's
            for (const char* p : {"file ", "schema ", "table meta ", "table layer ", "table rock_district ", "layer rock_district ", "table plan_kit ",
                                  "table site_plan ", "table plan_part ", "table land_mood ", "table creature_kind ", "table creature_rule ", "table creature_place ", "table sky_", "table structure"})
                drop = drop || l.rfind(p, 0) == 0;
            if (!drop && !later_hooks_line(l)) got.push_back(name + " " + l);
        }
        std::vector<std::string> want;
        for (const std::string& l : identity_with(name + " ")) {
            if (l.rfind(name + " history ", 0) != 0 && !later_hooks_line(l.substr(name.size() + 1))) want.push_back(l);
        }
        REQUIRE(want.size() > 40U);
        CHECK(p609a_identity::narrowed(got) == p609a_identity::narrowed(want));   // P6-09a 20.2 step 9: without the catalogue lines
    }
}

TEST_CASE("P6-07a 16 invariants 1 to 3 (slow): seed 3 at 2048") {
    check_world(p607aapi::generated(3, 2048, p607aapi::shipped(), "shipped-3-2048"), shipped_tuning());
}

}  // TEST_SUITE
