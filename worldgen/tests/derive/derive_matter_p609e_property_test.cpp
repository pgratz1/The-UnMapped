// P6-09e matter, sides and choice (docs/specs/p6-09e-matter-sides.md r2), 24 `worldgen-tests-matter-sides-property`:
// shipped seeds 0 to 9 at 512: invariants 13 to 18, 21 and 22 of section 20 by an independent scan of the stored rows
// (p609e_f::stored_problems: endings, sides, voices and openers, wants, matter.two_sided, key reasons, the dark side,
// the rumours), the shape of invariant 19, the reader's own recomputation through MatterIndex::load (GM0 to GM10, which
// is invariants 12, 19 and 20 in full), the same bytes with threads 1 and 4 and on a second run, the floors of 23 that
// are hard in every world (MS2, MS3, MS16), and identity against 0.62.0 (21) on seeds 0, 1 and 42 at 512. In the slow
// suite `matter-sides-slow` (`worldgen-tests-slow-matter-sides`): identity and the invariants at 1024 on seeds 0 and 7
// and the witness worlds of 24.
//
// The part of invariants 12, 19 and 20 that needs the candidates and the history again is not recomputed here in C++:
// the independent recomputation is the Python reference's `check-world`, which validation runs on these worlds (24).
//
// Written in part 1 with no build; compiled and run in part 2 (docs/reviews/p6-09e-tests-notes.md).

#include <algorithm>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "../db_test_support.hpp"
#include "p6_09e_api.hpp"
#include "worldgen/inspect/hashes.hpp"

namespace {

using namespace p609e_f;

std::string all(const std::vector<std::string>& ms) {
    std::string s;
    for (const auto& m : ms) s += "\n  " + m;
    return s;
}
void check_world(const std::string& path) {
    CAPTURE(path);
    const World w = read_world(path);
    REQUIRE(w.ran);
    CHECK(w.meta.at("generator_version") == VERSION);
    const auto bad = stored_problems(w);
    CHECK_MESSAGE(bad.empty(), all(bad));
    const p609eapi::Index x = p609eapi::index(path);   // GM0 to GM10: every row equals the reader's recomputation
    CHECK_MESSAGE(x.error.empty(), x.error);
    REQUIRE(w.rows("matter").size() >= 1U);
    // 23, the hard floors: MS2 two endings, MS3 a side with an opener, MS16 every side with an opener is heard of
    CHECK(w.of("matter_ending", 1).size() >= 2U);
    CHECK(w.meta_int("matter.sideless") == 0);
    CHECK(w.meta_int("matter.rumour_towns") >= 1);
    for (const Row& s : w.of("matter_side", 1)) {
        if (num(s, 9) == 0) continue;
        I64 rows = 0;
        for (const Row& r : w.of("matter_rumour", 1)) rows += num(r, 2) == num(s, 1) ? 1 : 0;
        CHECK_MESSAGE(rows >= 1, "side " << s[1] << " has an opener and no rumour settlement");
    }
    const auto block = report_block(p609eapi::world_report(path), "great_matter");
    const auto added = block_lines_added(w);
    REQUIRE(block.size() >= added.size());
    CHECK(std::vector<std::string>(block.end() - static_cast<std::ptrdiff_t>(added.size()), block.end()) == added);
}
// the `hash --detail` lines of a world but those section 21 lets move
bool moved_line(const std::string& l) {
    if (l.rfind("file ", 0) == 0 || l.rfind("schema ", 0) == 0 || l.rfind("table meta ", 0) == 0) return true;
    for (const auto& [name, columns] : tables()) {
        if (l.rfind("table " + name + " ", 0) == 0) return true;
    }
    return false;
}
std::vector<std::string> detail_lines(const std::string& path, bool all_lines = false) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto det = worldgen::inspect::detail_hashes(opened.value());
    REQUIRE(det.ok());
    std::istringstream in(worldgen::inspect::format_detail(worldgen::Sha256Digest{}, det.value()));
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) {
        if (!l.empty() && (all_lines || !moved_line(l))) out.push_back(l);
    }
    return out;
}
// 21: every `hash --detail` line but `file`, `schema`, `table meta` and the twelve matter tables equals 0.62.0's.
void check_identity(std::uint64_t seed, I64 size) {
    const std::string name = "shipped-" + std::to_string(seed) + "-" + std::to_string(size);
    CAPTURE(name);
    std::vector<std::string> want;
    for (const std::string& l : with_prefix(identity_golden(), name + " ")) {
        const std::string line = l.substr(name.size() + 1U);
        if (!moved_line(line)) want.push_back(line);
    }
    if (want.empty()) {
        MESSAGE("the identity golden p6-09e-identity.txt holds no line of " << name << " yet (validation records it): not compared");
        return;
    }
    const std::string path = p609eapi::shipped_world(seed, size);
    const auto have = detail_lines(path);
    for (std::size_t k = 0; k < std::min(want.size(), have.size()); ++k) {
        if (want[k] != have[k]) {
            FAIL_CHECK(name << ": the first line that moved against 0.62.0:\n  want " << want[k] << "\n  have " << have[k]);
            break;
        }
    }
    CHECK(have == want);
    // 15.4: the four new lines are there
    const auto every = detail_lines(path, true);
    for (const char* t : {"matter_side", "matter_ending", "matter_link", "matter_rumour"}) {
        const std::string p = std::string("table ") + t + " ";
        CHECK_MESSAGE(std::any_of(every.begin(), every.end(), [&](const std::string& l) { return l.rfind(p, 0) == 0; }), t);
    }
}

}  // namespace

TEST_SUITE("matter-sides-property") {

TEST_CASE("P6-09e 20: invariants 13 to 22 by a scan of the stored rows, shipped seeds 0 to 4 at 512") {
    P609E_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 0; seed < 5; ++seed) check_world(p609eapi::shipped_world(seed, 512));
}

TEST_CASE("P6-09e 20: invariants 13 to 22 by a scan of the stored rows, shipped seeds 5 to 9 at 512") {
    P609E_REQUIRE_INTEGRATED();
    for (std::uint64_t seed = 5; seed < 10; ++seed) check_world(p609eapi::shipped_world(seed, 512));
}

TEST_CASE("P6-09e 22: the same bytes with threads 1 and 4 and on a second run") {
    P609E_REQUIRE_INTEGRATED();
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{3}}) {
        CAPTURE(seed);
        const std::string one = p609eapi::shipped_world(seed, 512);
        const std::string four = p609eapi::shipped_world(seed, 512, 4);
        const std::string again = p609eapi::generated(seed, 512, p609eapi::shipped(), "again-" + std::to_string(seed));
        CHECK(dbtest::read_file(one) == dbtest::read_file(four));
        CHECK(dbtest::read_file(one) == dbtest::read_file(again));
    }
}

TEST_CASE("P6-09e 14.2: the stage switched off stores no row; sides_margin 0 and rumours_per_side 0 keep the invariants") {
    P609E_REQUIRE_INTEGRATED();
    const std::string off = p609eapi::generated(0, 512, p609eapi::with_matter({{"enabled", 0}}), "disabled");
    const World a = read_world(off);
    for (const auto& [name, columns] : tables()) {
        if (name != "matter_kind") CHECK_MESSAGE(a.rows(name).empty(), name);
    }
    CHECK(p609eapi::index(off).error.empty());
    const std::string plain = p609eapi::generated(0, 512, p609eapi::with_matter({{"sides_margin", 0}, {"rumours_per_side", 0}}), "plain");
    const World b = read_world(plain);
    const auto bad = stored_problems(b);
    CHECK_MESSAGE(bad.empty(), all(bad));
    CHECK(b.meta_int("matter.side_pass") == 0);   // with margin 0 only a tie can pass p0 over (tests notes F-6)
    for (const Row& r : b.rows("matter_rumour")) CHECK_MESSAGE(num(r, 2) == 0, "a side's rumour row under rumours_per_side 0");
    CHECK(p609eapi::index(plain).error.empty());
}

TEST_CASE("P6-09e 21: identity against 0.62.0 on seeds 0, 1 and 42 at 512") {
    P609E_REQUIRE_INTEGRATED();
    check_identity(0, 512);
    check_identity(1, 512);
    check_identity(42, 512);
}

}  // TEST_SUITE

TEST_SUITE("matter-sides-slow" * doctest::skip()) {

TEST_CASE("P6-09e 20, 21: identity and the invariants at 1024, seeds 0 and 7") {
    P609E_REQUIRE_INTEGRATED();
    for (const std::uint64_t seed : {std::uint64_t{0}, std::uint64_t{7}}) {
        check_world(p609eapi::shipped_world(seed, 1024));
        check_identity(seed, 1024);
    }
}

// 24: one witness world for each new kind, for a side of rules 3, 4, 5 and 11, for an `unleash` ending and for a
// one-sided world, as far as seeds 0 to 199 hold one. The seeds are the golden's `sides_witness <what> <seed>` lines,
// which validation records after the calibration (the reference's census at the starting values is in the tests notes);
// a `what` with no line is reported and not checked.
TEST_CASE("P6-09e 24: the witness worlds of the new kinds, of the side rules and of the dark side") {
    P609E_REQUIRE_INTEGRATED();
    const auto has_side = [](const World& w, I64 rule) {
        for (const Row& s : w.of("matter_side", 1)) {
            if (num(s, 2) == rule) return true;
        }
        return false;
    };
    for (const char* what : {"realm_besieged", "old_enmity", "rule_3", "rule_4", "rule_5", "rule_11", "unleash", "one_sided"}) {
        const auto g = with_prefix(golden(), std::string("sides_witness ") + what + " ");
        if (g.empty()) {
            MESSAGE("the golden holds no witness seed for " << what << " (validation records it after calibration): not checked");
            continue;
        }
        CAPTURE(what);
        const std::uint64_t seed = static_cast<std::uint64_t>(std::stoull(tokens(g[0]).at(2)));
        const std::string path = p609eapi::shipped_world(seed, 1024);
        check_world(path);
        const World w = read_world(path);
        const Row& m = w.rows("matter").at(0);
        const std::string name = what;
        if (name == "realm_besieged") CHECK(num(m, 1) == 14);
        if (name == "old_enmity") CHECK(num(m, 1) == 15);
        if (name == "rule_3") CHECK(has_side(w, 3));
        if (name == "rule_4") CHECK(has_side(w, 4));
        if (name == "rule_5") CHECK(has_side(w, 5));
        if (name == "rule_11") CHECK(has_side(w, RULE_DARK));
        if (name == "one_sided") CHECK(w.meta_int("matter.two_sided") == 0);
        if (name == "unleash") {
            bool found = false;
            for (const Row& e : w.of("matter_ending", 1)) found = found || num(e, 2) == WANT_UNLEASH;
            CHECK(found);
        }
    }
}

}  // TEST_SUITE
