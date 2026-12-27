// P6-09e matter, sides and choice: lead ruling L-E46 (docs/reviews/p6-09e-lead-rulings.md; audit advisory A10)
// `worldgen-tests-matter-sides-loser`: the loser clause of reader check GM9 (spec 16) excuses a co-lead of a merged side
// as it excuses the side's lead and its voice, and still refuses a plain member.
//
// The world is shipped seed 46 at 512, whose great matter has a merged side with a co-lead and plain members. On a copy
// of it the loser of that side's ending is rewritten:
//   - to the co-lead: GM9 lets the row pass, and the first error is that of GM7 (the stage does not write that ending in
//     this world, so the rows disagree with the recomputation). No world byte and no stored column says who is a
//     co-lead; the reader takes the list from the recomputation (MatterSide::co_leads, spec 17).
//   - to a plain member (no lead, voice or co-lead of the side): GM9 refuses with the message it always gave.
// The case reads which actors those are from the index and the stored rows; only the seed is fixed here.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "../db_test_support.hpp"
#include "p6_09e_api.hpp"
#include "worldgen/db/testing.hpp"

namespace {

using namespace p609e_f;

const std::string& base_path() {
    static const std::string p = p609eapi::shipped_world(46, 512);
    return p;
}
// A copy of the base with the loser of ending `ending` of matter `matter` set to (type, ref).
std::string with_loser(const std::string& name, I64 matter, I64 ending, I64 type, I64 ref) {
    static dbtest::TempDir dir("p609e-loser");
    const std::string path = dir.file(name + ".db");
    dbtest::write_file(path, dbtest::read_file(base_path()));
    const std::string sql = "UPDATE matter_ending SET loser_type = " + std::to_string(type) + ", loser = " + std::to_string(ref) +
                            " WHERE matter = " + std::to_string(matter) + " AND seq = " + std::to_string(ending);
    REQUIRE_MESSAGE(worldgen::db::testing::execute_on_file(path, sql).ok(), "SQL rejected: " << sql);
    return path;
}
const Row* row_seq(const std::vector<Row>& rows, I64 seq) {
    for (const Row& r : rows) {
        if (num(r, 1) == seq) return &r;
    }
    return nullptr;
}

}  // namespace

TEST_SUITE("matter-sides-loser") {

TEST_CASE("P6-09e 16, L-E46: GM9 excuses a co-lead named the loser of its own side's ending and refuses a plain member") {
    P609E_REQUIRE_INTEGRATED();
    const std::string& base = base_path();
    REQUIRE(p609eapi::index(base).error.empty());
    const World w = read_world(base);
    const auto co = p609eapi::co_leads(base);
    REQUIRE_MESSAGE(!co.empty(), "seed 46 at 512 has no merged side any more: choose another world for this case");
    const I64 matter = co.begin()->first.first;
    const I64 side_seq = co.begin()->first.second;
    const std::vector<I64>& co_seqs = co.begin()->second;
    const auto actors = w.of("matter_actor", matter);
    const auto sides = w.of("matter_side", matter);
    const auto endings = w.of("matter_ending", matter);
    const Row* side = row_seq(sides, side_seq);
    REQUIRE(side != nullptr);
    const I64 lead = num(*side, 3), ending_seq = num(*side, 7), voice = num(*side, 8);
    const Row* ending = row_seq(endings, ending_seq);
    REQUIRE(ending != nullptr);
    const Row* co_lead = row_seq(actors, co_seqs.front());
    REQUIRE(co_lead != nullptr);
    REQUIRE(num(*co_lead, 6) == side_seq);
    // a plain member of the same side: no lead, no voice, no co-lead, and not the ending's gainer
    const Row* member = nullptr;
    for (const Row& a : actors) {
        const I64 seq = num(a, 1);
        const bool special = seq == lead || seq == voice || std::find(co_seqs.begin(), co_seqs.end(), seq) != co_seqs.end();
        const bool gainer = num(a, 3) == num(*ending, 5) && num(a, 4) == num(*ending, 6);
        if (num(a, 6) == side_seq && !special && !gainer) {
            member = &a;
            break;
        }
    }
    REQUIRE_MESSAGE(member != nullptr, "the merged side has no plain member: choose another world for this case");
    // the stored world names neither the loser (else the edits below would change nothing)
    CHECK_FALSE((num(*ending, 7) == num(*co_lead, 3) && num(*ending, 8) == num(*co_lead, 4)));
    CHECK_FALSE((num(*ending, 7) == num(*member, 3) && num(*ending, 8) == num(*member, 4)));

    const std::string m = "m" + std::to_string(matter);
    const p609eapi::Index as_co_lead =
        p609eapi::index(with_loser("co-lead", matter, ending_seq, num(*co_lead, 3), num(*co_lead, 4)));
    CHECK(as_co_lead.error != "matter_actor: " + m + " breaks the sides");     // GM9 accepts it
    CHECK(as_co_lead.error == "matter_ending: rows disagree at " + m);          // and GM7 is the first to speak
    CHECK(as_co_lead.code == 2);
    const p609eapi::Index as_member =
        p609eapi::index(with_loser("member", matter, ending_seq, num(*member, 3), num(*member, 4)));
    CHECK(as_member.error == "matter_actor: " + m + " breaks the sides");       // GM9, as before the ruling
    CHECK(as_member.code == 2);
}

}  // TEST_SUITE
