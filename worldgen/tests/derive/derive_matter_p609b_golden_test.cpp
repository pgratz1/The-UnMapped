// P6-09b the great matter (docs/specs/p6-09b-great-matter.md r2), 23 `worldgen-tests-matter-golden`: the golden file
// worldgen/tests/golden/p6-09b-matter.txt, written by the Python reference from the spec alone
// (worldgen/tests/reference/p6_09b_matter_reference.py golden; never regenerated from the C++ engine). Its constants,
// DDL, kinds, fields, relaxed thresholds, meta keys and words against this suite's own copy of the spec (no stage
// needed); for shipped seeds 0 to 4 at 512 the hash of each of the eight tables, the fifteen counts, the [great_matter]
// block and the dossier's skeleton against the engine's world; in the slow suite `matter-slow`
// (`worldgen-tests-slow-matter`) the same for seeds 0, 1, 7 and 42 at 1024.
//
// The dossier's full text needs the history renderer, which the reference does not have (tests notes T-21): its lines
// are `dossier PENDING-VALIDATION` until validation records them, and are compared only once recorded.

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_09b_api.hpp"

namespace {

using namespace p609b_f;

void check_world(const WorldCase& c) {
    CAPTURE(c.name);
    const std::string path = p609bapi::shipped_world(c.seed, c.size);
    const World w = read_world(path);
    REQUIRE(w.ran);
    for (const std::string& t : tables()) {
        CAPTURE(t);
        const auto g = tokens(world_value(c.name, "table " + t));
        REQUIRE(g.size() == 2U);
        CHECK(static_cast<I64>(w.rows(t).size()) == std::stoll(g[0]));
        CHECK(table_hash(w.rows(t)) == g[1]);
    }
    for (const std::string& n : count_names()) {
        CAPTURE(n);
        CHECK(w.meta.at("matter." + n) == world_value(c.name, "meta matter." + n));
    }
    // 17: the block, from the engine's report
    const auto blk = report_block(p609bapi::world_report(path), "great_matter");
    const auto g = tokens(world_value(c.name, "block"));
    REQUIRE(g.size() == 2U);
    CHECK(static_cast<I64>(blk.size()) == std::stoll(g[0]));
    CHECK(lines_hash(blk) == g[1]);
    const auto lines = with_prefix(golden(), "world " + c.name + " line ");
    REQUIRE(lines.size() == 3U);
    for (std::size_t k = 0; k < 3U && k + 1U < blk.size(); ++k) CHECK(blk[k + 1U] == lines[k].substr(("world " + c.name + " line ").size()));
    // 17: the dossier
    const auto dos = p609bapi::dossier(path);
    REQUIRE_MESSAGE(dos.second.empty(), dos.second);
    const auto sk = skeleton_of_text(dos.first);
    const auto gs = tokens(world_value(c.name, "dossier_skeleton"));
    REQUIRE(gs.size() == 2U);
    CHECK(static_cast<I64>(sk.size()) == std::stoll(gs[0]));
    CHECK(lines_hash(sk) == gs[1]);
    const std::string full = world_value(c.name, "dossier");
    if (full == "PENDING-VALIDATION") {
        MESSAGE("the dossier hash of " << c.name << " is not recorded yet (validation)");
    } else {
        CHECK(worldgen::sha256_hex(std::string_view(dos.first)) == full);
    }
}

}  // namespace

TEST_SUITE("matter-golden") {

TEST_CASE("P6-09b 23: the golden's constants, DDL, kinds, fields, meta keys and words are the spec's") {
    CHECK(golden_value("constant version ") == VERSION);
    CHECK(golden_value("constant schema ") == d(SCHEMA));
    CHECK(golden_value("constant report_header ") == REPORT_HEADER);
    CHECK(golden_value("constant streams ") == d(STREAMS));
    CHECK(golden_value("constant stage ") == std::string(STAGE) + " " + d(STAGE_INDEX));
    CHECK(golden_value("constant title_max ") == d(TITLE_MAX));
    CHECK(golden_value("constant fallback_form ") == FALLBACK_FORM);
    // 14.1, P6-09e 15.1: twelve statements, created in this order, each STRICT
    const auto ddl = with_prefix(golden(), "ddl ");
    REQUIRE(ddl.size() == 12U);
    for (std::size_t k = 0; k < 12U; ++k) {
        const std::string head = "ddl " + d(static_cast<I64>(k + 1U)) + " CREATE TABLE " + tables()[k] + " (";
        CHECK_MESSAGE(ddl[k].rfind(head, 0) == 0, ddl[k]);
        CHECK(ddl[k].find(") STRICT") != std::string::npos);
        // the number of columns
        const std::string cols = ddl[k].substr(head.size(), ddl[k].find(", PRIMARY KEY (") == std::string::npos ? std::string::npos : ddl[k].find(", PRIMARY KEY (") - head.size());
        CHECK(static_cast<std::size_t>(std::count(cols.begin(), cols.end(), ',')) + 1U == table_columns(tables()[k]));
    }
    std::vector<std::string> want;
    for (const Kind& k : kinds()) {
        want.push_back("kind " + d(k.number) + " " + k.key + " floor_only " + d(k.floor_only) + " base " + d(k.base) + " label " + k.label +
                       " | " + join(k.forms, "|"));
    }
    CHECK(with_prefix(golden(), "kind ") == want);
    want.clear();
    for (const Field& f : fields()) want.push_back("field " + f.name + " " + d(f.lo) + " " + d(f.hi) + " " + d(f.shipped));
    CHECK(with_prefix(golden(), "field ") == want);
    // 7.2 step 2: the relaxed thresholds
    // 7.2 step 2, P6-09e 4.4: the relaxed thresholds
    CHECK(golden_value("relaxed ") == "besieged_min_lost=2 besieged_permille=334 blight_min_strength=1 dominion_min_vassals=1 enmity_min_wars=2 "
                                      "faith_min_towns=1 fallen_min_towns=1 fallen_min_years=0 refuge_min_lost=2 relic_min_corruptions=1 rho_min=0 "
                                      "scourge_min_raids=1 war_min_years=0");
    CHECK(golden_value("meta_keys ") == "72 " + join(meta_keys(), " "));
    CHECK(golden_value("words state ") == join(state_words(), "|"));
    CHECK(golden_value("words actor ") == join(actor_words(), "|"));
    CHECK(golden_value("words place ") == join(place_words(), "|"));
    CHECK(golden_value("words tie ") == join(tie_words(), "|"));
}

TEST_CASE("P6-09b 23: the golden holds the data cases, the reader cases, the grids and nine shipped worlds") {
    // 13.1: one case per message of matter_catalogue
    const auto data = data_cases();
    REQUIRE(data.size() == 8U);
    for (const char* part : {"unknown kind", "has no data", "differs from the compiled number", "a floor kind cannot be disabled",
                             "unknown placeholder", "unbalanced braces", "the last form may use only {heart}", "holds '|'"}) {
        CHECK_MESSAGE(std::count_if(data.begin(), data.end(), [&](const DataCase& c) { return c.message.find(part) != std::string::npos; }) == 1, part);
    }
    for (const DataCase& c : data) CHECK_MESSAGE(c.message.rfind("matter " + c.key + ": ", 0) == 0, c.message);
    // 15: every check, each message in the table's form
    const auto cases = reader_cases();
    REQUIRE(cases.size() >= 30U);
    std::set<std::string> names;
    for (const ReaderCase& c : cases) {
        CAPTURE(c.name);
        CHECK(names.insert(c.name).second);
        CHECK_FALSE(c.sql.empty());
        const std::string gm = c.name.substr(0, 3);
        const std::string& m = c.message;
        if (gm == "GM0") CHECK(m == GM0_MESSAGE);
        if (gm == "GM1") CHECK((m.rfind("meta: matter.", 0) == 0 && m.find(" is missing or not valid") != std::string::npos));
        if (gm == "GM2") CHECK((m.rfind("matter_kind: k", 0) == 0 && m.find(" does not match the catalogue") != std::string::npos));
        if (gm == "GM3") CHECK(m.find(" is out of place") != std::string::npos);
        if (gm == "GM4") CHECK(m.find(" names a missing ") != std::string::npos);
        if (gm == "GM5") CHECK(m == "matter: m1 does not hold at E");
        if (gm == "GM6") CHECK(m.rfind("matter: m1 has floor ", 0) == 0);
        if (gm == "GM7") CHECK(m.find(": rows disagree at ") != std::string::npos);
        if (gm == "GM8") CHECK((m.rfind("meta: matter.", 0) == 0 && m.find(" and does not fit the matters") != std::string::npos));
    }
    // 23: shipped seeds 0 to 4 at 512 and 0, 1, 7 and 42 at 1024
    const auto worlds = world_cases();
    std::vector<std::string> have;
    for (const WorldCase& c : worlds) {
        have.push_back(c.name);
        CHECK(with_prefix(golden(), "world " + c.name + " table ").size() == 12U);
        CHECK(with_prefix(golden(), "world " + c.name + " meta ").size() == 25U);
        CHECK(with_prefix(golden(), "world " + c.name + " dossier ").size() == 1U);
        CHECK(world_value(c.name, "meta matter.thin") == "0");     // invariant 9: no thin default world
        CHECK(world_value(c.name, "meta matter.widened") == "0");  // GM2, L-B13: no widened default world
        CHECK(world_value(c.name, "table matter_kind") == world_value("shipped-0-512", "table matter_kind"));
    }
    CHECK(have == std::vector<std::string>{"shipped-0-512", "shipped-1-512", "shipped-2-512", "shipped-3-512", "shipped-4-512", "shipped-0-1024",
                                           "shipped-1-1024", "shipped-7-1024", "shipped-42-1024"});
    // L-B14, L-B17, P6-09e 24: at the STARTING values of P6-09e (before its calibration; validation re-derives these
    // seeds with the reference's `census` and re-records the golden after it) ten of the thirteen regular kinds have a
    // great-matter witness (the lowest seed of the 200 stored worlds), none of them thin, and one ladder world;
    // `hoard_regalia`, `hidden_faith` and `blighted_land` have a lesser-matter witness only
    std::vector<std::string> seeds;
    std::set<std::string> great_kinds;
    for (const Witness& x : witnesses()) {
        seeds.push_back(std::to_string(x.seed));
        CHECK(x.thin == 0);
        if (x.floor == 0) great_kinds.insert(x.kind);
    }
    CHECK(seeds == std::vector<std::string>{"31", "21", "128", "41", "32", "168", "6", "25", "17", "0", "123"});
    std::set<std::string> regular;
    for (const Kind& k : kinds()) {
        if (k.floor_only == 0) regular.insert(k.key);
    }
    std::set<std::string> lesser_only;
    const auto ls = lesser_witnesses();
    REQUIRE(ls.size() == 3U);
    for (const LesserWitness& x : ls) {
        CHECK(x.rank >= 2);
        CHECK(lesser_only.insert(x.kind).second);
        regular.erase(x.kind);
    }
    CHECK(lesser_only == std::set<std::string>{"blighted_land", "hidden_faith", "hoard_regalia"});
    CHECK(great_kinds == regular);
    CHECK(with_prefix(golden(), "grid ").size() > 500U);
}

TEST_CASE("P6-09b 23: shipped seeds 0 to 4 at 512: the eight tables, the counts, the block and the dossier's skeleton") {
    P609B_REQUIRE_INTEGRATED();
    for (const WorldCase& c : world_cases()) {
        if (c.size == 512) check_world(c);
    }
}

}  // TEST_SUITE

TEST_SUITE("matter-slow" * doctest::skip()) {

TEST_CASE("P6-09b 23: shipped seeds 0, 1, 7 and 42 at 1024: the eight tables, the counts, the block and the dossier's skeleton") {
    P609B_REQUIRE_INTEGRATED();
    for (const WorldCase& c : world_cases()) {
        if (c.size == 1024) check_world(c);
    }
}

}  // TEST_SUITE
