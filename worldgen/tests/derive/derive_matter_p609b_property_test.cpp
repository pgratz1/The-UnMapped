// P6-09b the great matter (docs/specs/p6-09b-great-matter.md r2), 23 `worldgen-tests-matter-property`: shipped seeds 0 to
// 9 at 512, invariants 2 to 11 of section 19 by an independent scan of the stored rows (p609b_f::stored_problems: one
// great matter, every reference resolving, the lesser matters' differences, the composition, the keys, one dungeon row
// per great structure, the floor of richness and matter.thin, the hook codes), the reader's own recomputation through
// MatterIndex::load (GM0 to GM8, which is invariants 3, 4, 8 and 10 in full), the [great_matter] block from the stored
// rows, the same bytes on a second run and with threads 1 and 4, and identity against 0.61.0 (20) on seeds 0, 1 and 42
// at 512. In the slow suite `matter-slow` (`worldgen-tests-slow-matter`): identity and the invariants at 1024 on seeds
// 0 and 7, and one witness world per regular kind from the calibration's 200 worlds (the golden's `witness` lines; lead
// rulings L-B14 and L-B17), with a ladder world and `blighted_land` as a lesser matter (`witness_lesser`).
//
// The part of invariants 4, 8 and 10 that needs the candidates of 5 and 6 again is not recomputed here in C++: the
// independent recomputation is the Python reference's `check-world`, which validation runs on these worlds (23).

#include <algorithm>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "../db_test_support.hpp"
#include "p6_09b_api.hpp"
#include "worldgen/inspect/hashes.hpp"

namespace {

using namespace p609b_f;

std::string all(const std::vector<std::string>& ms) {
    std::string s;
    for (const auto& m : ms) s += "\n  " + m;
    return s;
}
void check_world(const std::string& path, bool default_world = true) {
    CAPTURE(path);
    const World w = read_world(path);
    REQUIRE(w.ran);
    const auto bad = stored_problems(w);
    CHECK_MESSAGE(bad.empty(), all(bad));
    const p609bapi::Index x = p609bapi::index(path);   // GM0 to GM8: every row equals the reader's recomputation
    CHECK_MESSAGE(x.error.empty(), x.error);
    REQUIRE(w.civilizations > 0);
    REQUIRE(w.rows("matter").size() >= 1U);            // invariant 2
    CHECK(report_block(p609bapi::world_report(path), "great_matter") == block_lines(w));
    CHECK(w.tuning() == shipped_tuning());
    if (default_world) {
        const auto r = richness(w);
        // invariant 9, GM12: no thin default world (3 places in 2 regions, 2 actors, 2 keys, 3 events)
        CHECK_MESSAGE(w.meta_int("matter.thin") == 0, "thin world: places " << r[0] << " regions " << r[1] << " actors " << r[2] << " keys "
                                                                           << r[3] << " events " << r[4]);
    }
    CHECK(w.meta.at("generator_version") == VERSION);
    // Calibration (lead ruling L-B13): at the shipped tuning no default world is widened. An unwidened great matter
    // that is not thin passed the floor test of 7.2 as composed, so it stores three events or more; a matter with
    // fewer is a lesser matter (7.3 asks no floor test). That is all that keeps a `blighted_land`, whose candidates
    // store one or two events at this version, from the first place (L-B14): there is no rule about the kind.
    const I64 widened = w.meta_int("matter.widened");
    if (default_world) CHECK(widened == 0);
    if (widened == 0 && w.meta_int("matter.thin") == 0) {
        CHECK(w.of("matter_event", 1).size() >= 3U);
        for (const Row& m : w.rows("matter")) {
            if (w.of("matter_event", num(m, 0)).size() < 3U) {
                CHECK_MESSAGE(num(m, 0) >= 2, "a matter of kind " << kind(static_cast<int>(num(m, 1))).key << " with fewer than three events is the great matter");
            }
        }
    }
}
std::vector<std::string> detail_lines(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto det = worldgen::inspect::detail_hashes(opened.value());
    REQUIRE(det.ok());
    std::istringstream in(worldgen::inspect::format_detail(worldgen::Sha256Digest{}, det.value()));
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) {
        if (!l.empty() && !moved_line(l)) out.push_back(l);
    }
    return out;
}
// 20: every `hash --detail` line but `file`, `schema`, `table meta` and the eight new tables equals 0.61.0's.
void check_identity(std::uint64_t seed, I64 size) {
    const std::string name = "shipped-" + std::to_string(seed) + "-" + std::to_string(size);
    CAPTURE(name);
    const auto want = identity_lines(name);
    if (want.empty()) {
        MESSAGE("the identity golden p6-09b-identity.txt holds no line of " << name << " yet (validation records it): not compared");
        return;
    }
    const auto have = detail_lines(p609bapi::shipped_world(seed, size));
    for (std::size_t k = 0; k < std::min(want.size(), have.size()); ++k) {
        if (want[k] != have[k]) {
            FAIL_CHECK(name << ": the first line that moved against 0.61.0:\n  want " << want[k] << "\n  have " << have[k]);
            break;
        }
    }
    CHECK(have.size() == want.size());
    CHECK(have == want);
    // 14.4: the eight new lines are there
    auto opened = worldgen::db::WorldReader::open(p609bapi::shipped_world(seed, size));
    REQUIRE(opened.ok());
    auto det = worldgen::inspect::detail_hashes(opened.value());
    REQUIRE(det.ok());
    const std::string text = "\n" + worldgen::inspect::format_detail(worldgen::Sha256Digest{}, det.value());
    for (const std::string& t : tables()) CHECK_MESSAGE(text.find("\ntable " + t + " ") != std::string::npos, t);
}

}  // namespace

TEST_SUITE("matter-property") {

TEST_CASE("P6-09b 19 invariants 2 to 10: shipped seeds 0 to 4 at 512") {
    P609B_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed) check_world(p609bapi::shipped_world(seed, 512));
}

TEST_CASE("P6-09b 19 invariants 2 to 10: shipped seeds 5 to 9 at 512") {
    P609B_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 5; seed < 10; ++seed) check_world(p609bapi::shipped_world(seed, 512));
}

TEST_CASE("P6-09b 19 invariant 11: a second run and threads 4 give the same bytes; no stream is added") {
    P609B_REQUIRE_INTEGRATED();
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{3}}) {
        CAPTURE(seed);
        const std::string a = p609bapi::shipped_world(seed, 512);
        const std::string b = p609bapi::generated(seed, 512, p609bapi::shipped(), "again-" + std::to_string(seed) + "-512");
        const std::string c = p609bapi::shipped_world(seed, 512, 4);
        CHECK(dbtest::file_sha256(a) == dbtest::file_sha256(b));
        CHECK(dbtest::file_sha256(a) == dbtest::file_sha256(c));
        const World w = read_world(a);
        if (w.meta.count("stream_count") != 0U) CHECK(w.meta.at("stream_count") == d(STREAMS));   // 0: 185 streams, no draw
    }
}

TEST_CASE("P6-09b 13.2, 19: a tuning that moves the choice still gives worlds that pass the scan and the reader") {
    P609B_REQUIRE_INTEGRATED();
    // worthy_score above every score: the ladder (floor > 0); lesser_max 0: no lesser matter; allow_unredressed 0 (the
    // rule itself is the grid unredressed-off's)
    const std::string ladder = p609bapi::generated(0, 512, p609bapi::with_matter({{"worthy_score", 10000}}), "ladder-0-512");
    const World a = read_world(ladder);
    const auto bad_a = stored_problems(a);
    CHECK_MESSAGE(bad_a.empty(), all(bad_a));
    CHECK(a.meta_int("matter.floor") >= 1);
    CHECK(a.meta_int("matter.worthy_score") == 10000);
    CHECK(p609bapi::index(ladder).error.empty());
    const std::string plain = p609bapi::generated(1, 512, p609bapi::with_matter({{"lesser_max", 0}, {"allow_unredressed", 0}}), "plain-1-512");
    const World b = read_world(plain);
    const auto bad_b = stored_problems(b);
    CHECK_MESSAGE(bad_b.empty(), all(bad_b));
    CHECK(b.rows("matter").size() == 1U);
    CHECK(p609bapi::index(plain).error.empty());
    // 20: the tuning moves no earlier table
    const World base = read_world(p609bapi::shipped_world(0, 512));
    CHECK(base.ids == a.ids);
}

TEST_CASE("P6-09b 20: identity against 0.61.0 on seeds 0, 1 and 42 at 512") {
    P609B_REQUIRE_INTEGRATED();
    check_identity(0, 512);
    check_identity(1, 512);
    check_identity(42, 512);
}

}  // TEST_SUITE

TEST_SUITE("matter-slow" * doctest::skip()) {

TEST_CASE("P6-09b 19, 20: identity and the invariants at 1024, seeds 0 and 7") {
    P609B_REQUIRE_INTEGRATED();
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{7}}) {
        check_world(p609bapi::shipped_world(seed, 1024));
        check_identity(seed, 1024);
    }
}

TEST_CASE("P6-09b 23: one witness world per regular kind from the calibration, a ladder world and the lesser blight") {
    P609B_REQUIRE_INTEGRATED();
    const auto ws = witnesses();
    REQUIRE(ws.size() == 14U);   // thirteen regular kinds (L-E25) and the ladder world
    for (const Witness& x : ws) {
        CAPTURE(x.seed);
        const std::string path = p609bapi::shipped_world(x.seed, 1024);
        // after L-B3 and the calibration no witness is thin or widened (L-B13): the default-world checks hold
        check_world(path);
        const World w = read_world(path);
        const Row& m = w.rows("matter").at(0);
        CHECK(kind(static_cast<int>(num(m, 1))).key == x.kind);
        CHECK(num(m, 3) == x.floor);
        CHECK(num(m, 4) == x.score);
        CHECK(m[7] == x.title);
        CHECK(w.meta_int("matter.thin") == x.thin);
    }
    // L-B14: a kind that is the great matter of no calibrated world has a lesser matter for its witness. Since the
    // calibration of P6-09e every regular kind has a great-matter witness and the golden holds no such line; the loop
    // stays for a later calibration that leaves a kind without one
    const auto ls = lesser_witnesses();
    for (const LesserWitness& x : ls) {
        CAPTURE(x.seed);
        const World w = read_world(p609bapi::shipped_world(x.seed, 1024));
        REQUIRE(x.rank >= 2);
        REQUIRE(w.rows("matter").size() >= static_cast<std::size_t>(x.rank));
        const Row& m = w.rows("matter").at(static_cast<std::size_t>(x.rank - 1));
        CHECK(num(m, 0) == x.rank);
        CHECK(kind(static_cast<int>(num(m, 1))).key == x.kind);
        CHECK(num(m, 4) == x.score);
        CHECK(m[7] == x.title);
        CHECK(static_cast<I64>(w.of("matter_event", x.rank).size()) == x.events);
    }
}

}  // TEST_SUITE
