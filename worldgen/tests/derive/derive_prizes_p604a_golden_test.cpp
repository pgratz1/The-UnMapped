// P6-04a dungeon prizes (docs/specs/p6-04a-dungeon-prizes.md r1) 20.5: the golden files p6-04a-prizes.txt and
// p6-04a-identity.txt, written by worldgen/tests/reference/p6_04a_prizes_reference.py from the spec alone.
//
// Runs now: the constants, codes, fields and fixture values; the keyed draws of stream 165 and the den placement draws
// against the library's draw functions; glyph 33 from its body rule; the qualifying artifacts of each world case (the
// history is the stage's exact input, L-P4); the identity golden (invariants 1 and 2) on roads-sea 8 at 512 (and, in
// the slow suite, shipped 0 and 1 at 1024). After integration: the stored tables, the meta key and the report's
// [derived_sites] block of each world case.

#include <doctest/doctest.h>

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

#include "p6_04a_api.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/history/draw.hpp"
#include "worldgen/inspect/report.hpp"

namespace {

using p604a_f::d;
using p604a_f::golden;
using p604a_f::I64;
using p604a_f::tokens;
using p604a_f::with_prefix;

// P6-06a 9: older identity tests drop `table land_mark`, and the report blocks `[routes]` (v9) and `[land_marks]`
// (new radii), from the comparison (the golden file does not move).
std::vector<std::string> without_land_mark(std::vector<std::string> v) {
    std::erase_if(v, [](const std::string& l) {
        return l.find(" table land_mark ") != std::string::npos || l.find(" table layer ") != std::string::npos || l.find(" block routes ") != std::string::npos ||
               l.find(" block land_marks ") != std::string::npos;
    });
    return v;
}
void same_lines(const std::vector<std::string>& got, const std::vector<std::string>& want, const std::string& what) {
    CAPTURE(what);
    CHECK(got.size() == want.size());
    for (std::size_t k = 0; k < std::min(got.size(), want.size()); ++k) {
        if (got[k] != want[k]) {
            FAIL_CHECK("line " << k << ": got '" << got[k] << "' golden '" << want[k] << "'");
            return;
        }
    }
}
std::string golden_value(const std::string& prefix) {
    const auto g = with_prefix(golden(), prefix);
    REQUIRE_MESSAGE(g.size() == 1U, "golden lines with prefix '" << prefix << "': " << g.size());
    return g[0].substr(prefix.size());
}

// The [derived_sites] block of the world report (header and key lines, up to the next block or blank line).
std::vector<std::string> derived_block(const std::string& path) {
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    const auto rep = worldgen::inspect::build_report(opened.value());
    REQUIRE(rep.ok());
    std::istringstream in(rep.value());
    std::vector<std::string> out;
    bool on = false;
    for (std::string l; std::getline(in, l);) {
        if (l == "[derived_sites]") {
            on = true;
        } else if (on && (l.empty() || l[0] == '[')) {
            break;
        }
        if (on) out.push_back(l);
    }
    return out;
}

// A golden world case. Now: the qualifying artifacts of 4.1 (from history) are the golden's first count of
// lost_artifacts. After integration: rows, table hashes, the report block and the meta key.
void world_case(const std::string& name, const std::string& path) {
    CAPTURE(name);
    const p604a_f::WorldRows w = p604a_f::read_world(path);
    const std::string lost = golden_value("case " + name + " lost_artifacts = ");
    const p604a_f::Tuning tp = name.rfind("prizes-small", 0) == 0 ? p604a_f::with_absent(p604a_f::read_tuning_file(p604a_f::fixture_tuning_path()))
                                                                  : p604a_f::shipped_tuning();
    CHECK(d(static_cast<I64>(p604a_f::qualifying(w, tp.at("ended_temple_relics")).size())) == lost.substr(0, lost.find('/')));
    // the golden's rows, block and meta lines are the round-2 reference's (the floor_item line, the shipped values)
    if (!p604aapi::r2_live()) return;
    REQUIRE(w.pz.has_value());
    CHECK(golden_value("case " + name + " rows ") == d(static_cast<I64>(w.ds.size())) + " " + d(static_cast<I64>(w.sl.size())) + " " +
                                                        d(static_cast<I64>(w.dg.size())) + " " + d(static_cast<I64>(w.es.size())) + " " +
                                                        d(static_cast<I64>(w.pz->size())));
    for (const auto& [table, hash] : p604a_f::table_hashes(w)) CHECK(golden_value("case " + name + " table " + table + " ") == hash);
    for (const std::string& l : with_prefix(golden(), "case " + name + " meta ")) {   // den_fallbacks and round 2's three keys
        const auto t = tokens(l);
        CAPTURE(l);
        REQUIRE(t.size() == 5U);
        CHECK(w.meta.count(t[3]) == 1U);
        if (w.meta.count(t[3]) != 0U) CHECK(w.meta.at(t[3]) == t[4]);
    }
    std::vector<std::string> want;
    for (const std::string& l : with_prefix(golden(), "case " + name + " ")) {
        const std::string rest = l.substr(("case " + name + " ").size());
        if (rest.rfind("rows ", 0) == 0 || rest.rfind("table ", 0) == 0 || rest.rfind("meta ", 0) == 0) continue;
        want.push_back(rest);
    }
    same_lines(derived_block(path), want, "[derived_sites] of " + name);
    // the `hash --detail` line of dungeon_prize is the golden's
    auto opened = worldgen::db::WorldReader::open(path);
    REQUIRE(opened.ok());
    auto det = worldgen::inspect::detail_hashes(opened.value());
    REQUIRE(det.ok());
    bool seen = false;
    for (const auto& h : det.value().tables) {
        if (h.name != "dungeon_prize") continue;
        seen = true;
        CHECK(worldgen::to_hex(h.digest) == golden_value("case " + name + " table dungeon_prize "));
    }
    CHECK(seen);
}

void identity_case(const std::string& name, const std::string& path) {
    CAPTURE(name);
    same_lines(p609a_identity::narrowed(without_land_mark(p604a_f::identity_lines(name, path))), p609a_identity::narrowed(without_land_mark(with_prefix(p604a_f::identity_golden(), name + " "))),   // P6-09a 20.2 step 9
               "identity " + name);
}

}  // namespace

TEST_SUITE("prizes") {

TEST_CASE("P6-04a 10, 12, 20.4, L-P1: the golden's constants, codes, fields and fixture values are the spec's") {
    CHECK(golden_value("constant version ") == p604a_f::VERSION);
    CHECK(golden_value("constant schema ") == d(p604a_f::SCHEMA));
    CHECK(golden_value("constant report_header ") == p604a_f::REPORT_HEADER);
    CHECK(golden_value("constant stream 165 ") == p604a_f::STREAM_PRIZE);
    CHECK(golden_value("constant streams ") == d(p604a_f::STREAM_PRIZE_NUMBER));
    CHECK(golden_value("constant site_kind_den ") == d(p604a_f::SITE_DEN));
    CHECK(golden_value("constant glyph_den ") == d(p604a_f::GLYPH_DEN));
    CHECK(golden_value("constant meta ") == p604a_f::META_DEN);
    CHECK(golden_value("constant meta_floor ") == p604a_f::META_FLOOR_APPLIED);
    CHECK(golden_value("constant meta_prizes ") == d(p604a_f::META_PRIZES));
    std::vector<std::string> ab;
    for (const auto& x : p604a_f::fields()) {
        if (p604a_f::is_round2_field(x.name)) ab.push_back("absent " + std::string(x.name) + " " + d(p604a_f::absent_fields().at(x.name)));
    }
    same_lines(ab, with_prefix(golden(), "absent "), "round-2 fields absent");
    std::vector<std::string> f;
    for (const auto& x : p604a_f::fields()) f.push_back("field " + std::string(x.name) + " " + d(x.lo) + " " + d(x.hi) + " " + d(x.shipped));
    same_lines(f, with_prefix(golden(), "field "), "fields");
    std::vector<std::string> s;
    const auto fx = p604a_f::with_absent(p604a_f::read_tuning_file(p604a_f::fixture_tuning_path()));   // the fixture gains no field
    for (const auto& x : p604a_f::fields()) s.push_back("small " + std::string(x.name) + " " + d(fx.at(x.name)));
    same_lines(s, with_prefix(golden(), "small "), "fixture values");
    for (const auto& x : p604a_f::fields()) {
        CAPTURE(x.name);
        CHECK(golden_value("data " + std::string(x.name) + " " + d(x.lo - 1) + " ") == p604a_f::bound_message(x, x.lo - 1));
        CHECK(golden_value("data " + std::string(x.name) + " " + d(x.hi + 1) + " ") == p604a_f::bound_message(x, x.hi + 1));
    }
    // the codes the library already has (P6-04) keep their words; the new ones are checked in -prizes after integration
    for (int k = 0; k <= 5; ++k) CHECK(with_prefix(golden(), "code inhabitant " + std::to_string(k) + " ").size() == 1U);
}

TEST_CASE("P6-04a 2, 5.2, 11: the reference's draws of stream 165 and of the den search are the library's") {
    for (const std::string& l : with_prefix(golden(), "prize_key ")) {
        const auto t = tokens(l);
        CHECK(std::to_string(worldgen::stream_key(std::stoull(t[1]), p604a_f::STREAM_PRIZE)) == t[2]);
    }
    std::size_t n = 0;
    for (const std::string& l : with_prefix(golden(), "prize_draw ")) {
        const auto t = tokens(l);   // prize_draw <seed> w0 a b k <u> pick1000 <v>
        const std::uint64_t key = worldgen::stream_key(std::stoull(t[1]), p604a_f::STREAM_PRIZE);
        const std::uint64_t u = worldgen::history::draw(key, std::stoull(t[2]), std::stoull(t[3]), std::stoull(t[4]), std::stoull(t[5]));
        CHECK(std::to_string(u) == t[6]);
        CHECK(std::to_string(worldgen::history::pick(u, 1000)) == t[8]);
        ++n;
    }
    CHECK(n >= 6U);
    for (const std::string& l : with_prefix(golden(), "den_place_draw ")) {
        const auto t = tokens(l);   // den_place_draw <seed> <key> <level> <u>
        const std::uint64_t kp = p604_f::place_key(std::stoull(t[1]));
        CHECK(std::to_string(p604_f::place_draw(kp, p604a_f::SITE_DEN, std::stoll(t[2]), std::stoll(t[3]))) == t[4]);
    }
    for (const std::string& l : with_prefix(golden(), "chance ")) {
        const auto t = tokens(l);   // chance <u> <p=0> <p=500> <p=1000>
        const I64 v = static_cast<I64>(worldgen::history::pick(std::stoull(t[1]), 1000));
        CHECK((v < 0 ? "1" : "0") == t[2]);
        CHECK((v < 500 ? "1" : "0") == t[3]);
        CHECK((v < 1000 ? "1" : "0") == t[4]);
    }
}

TEST_CASE("P6-04a 16: glyph 33 from its body rule, its counts and colour; the library's glyph after integration") {
    const auto rows = p604a_f::den_rows();
    std::vector<std::string> got;
    std::size_t fill = 0, ink = 0;
    for (std::size_t k = 0; k < rows.size(); ++k) {
        got.push_back("glyph 33 den row " + std::to_string(k) + " " + rows[k]);
        fill += static_cast<std::size_t>(std::count(rows[k].begin(), rows[k].end(), 'F'));
        ink += static_cast<std::size_t>(std::count(rows[k].begin(), rows[k].end(), 'K'));
    }
    same_lines(got, with_prefix(golden(), "glyph 33 den row "), "glyph 33");
    CHECK(golden_value("glyph 33 counts ") == "0 " + std::to_string(fill) + " " + std::to_string(ink));
    CHECK(golden_value("glyph 33 colour ") == d(p604a_f::MARKER_DEN[0]) + " " + d(p604a_f::MARKER_DEN[1]) + " " + d(p604a_f::MARKER_DEN[2]));
    P604A_REQUIRE_INTEGRATED();
    CHECK(p604aapi::engine_glyph_den() == rows);
}

TEST_CASE("P6-04a 20.5: world cases prizes-small 0 to 2 at 512") {
    for (std::uint64_t seed = 0; seed <= 2; ++seed) {
        const std::string name = "prizes-small-" + std::to_string(seed) + "-512";
        world_case(name, p604aapi::generated(seed, 512, p604aapi::prizes_small(), "small-" + std::to_string(seed)));
    }
}

TEST_CASE("P6-04a 17 items 1 and 2, L-P4: the identity golden holds on roads-sea 8 at 512") {
    identity_case("roads-sea-8-512", p604aapi::generated(8, 512, p604aapi::sea_content(), "sea-8"));
}

}  // TEST_SUITE

TEST_SUITE("prizes-slow" * doctest::skip()) {

TEST_CASE("P6-04a 20.5 (slow): world cases prizes-small 3 and 4 at 512") {
    for (std::uint64_t seed = 3; seed <= 4; ++seed) {
        const std::string name = "prizes-small-" + std::to_string(seed) + "-512";
        world_case(name, p604aapi::generated(seed, 512, p604aapi::prizes_small(), "small-" + std::to_string(seed)));
    }
}

TEST_CASE("P6-04a 20.5 (slow): world cases shipped 0 and 1 at 1024, and the identity golden on them") {
    for (std::uint64_t seed = 0; seed <= 1; ++seed) {
        const std::string name = "shipped-" + std::to_string(seed) + "-1024";
        const std::string path = p604aapi::generated(seed, 1024, p604aapi::shipped(), name);
        world_case(name, path);
        identity_case(name, path);
    }
}

}  // TEST_SUITE
