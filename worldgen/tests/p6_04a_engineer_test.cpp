// The generator engineer's smoke checks of P6-04a (the independent tests are
// the test writer's): the shipped tuning, the den glyph, the words, and
// invariants 3, 5, 6 and 7 of spec 17 on one 512 world (seed 0), counted
// here from the history rows and the stored tables.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "timeline_support.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/inspect/markers.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace wdr = worldgen::derive;
namespace wi = worldgen::inspect;
namespace wdb = worldgen::db;

TEST_CASE("p6-04a engineer: the shipped tuning is the spec's") {
    CHECK(wdr::prizes_tuning_from(tltest::shipped()) == wdr::PrizesTuning{});
    CHECK(wdr::prizes_fields().size() == 33U);
}

TEST_CASE("p6-04a engineer: the den glyph and the words") {
    const wi::Glyph g = wi::marker_glyph(wi::GlyphKey{wi::GLYPH_DEN, false, false});
    CHECK(g.radius == 3);
    std::size_t fill = 0;
    for (const std::uint8_t c : g.cells) {
        fill += c == wi::GLYPH_FILL ? 1U : 0U;
    }
    CHECK(fill == 7U);
    CHECK(wi::site_kind_word(16) == "den");
    CHECK(wi::inhabitant_word(6) == "beasts");
    CHECK(wi::inhabitant_word(7) == "drawn");
    CHECK(wi::goal_word(5) == "item");
    CHECK(wi::goal_word(6) == "cache");
    CHECK(wi::prize_kind_word(4) == "cache");
    CHECK(wi::item_class_word(5) == "staff");
    CHECK(wi::quality_word(3) == "masterwork");
    CHECK(wi::cache_word(5) == "offerings");
}

TEST_CASE("p6-04a engineer: invariants 3, 5, 6 and 7 on seed 0 at 512") {
    tltest::WorldSpec full = tltest::property_world(0, 512);
    full.name = "p604a-seed-0-512";
    const wdb::WorldReader r = tltest::open_reader(tltest::world(full));
    const worldgen::history::LoadedHistory h = tltest::load(r);
    auto si = wi::SiteIndex::load(r, &h);
    REQUIRE_MESSAGE(si.ok(), (si.ok() ? "" : si.error().message));
    const wi::SiteIndex& ix = si.value();
    const wdr::PrizesTuning pt{};

    // Invariant 3: every open state-4 holding is a kind-1 prize of exactly one dungeon.
    std::map<std::int64_t, int> refs;
    for (const wi::PrizeRow& p : ix.prizes()) {
        if (p.kind == 1) {
            ++refs[p.ref];
        }
    }
    std::size_t lost = 0;
    for (const wdb::ArtifactHoldingRow& o : h.tables.artifact_holdings) {
        if (!o.to_year && o.state == 4) {
            ++lost;
            CHECK(refs[o.artifact] == 1);
            const std::int64_t site = ix.dungeon_of_artifact(o.artifact);
            REQUIRE(site != 0);
            REQUIRE(ix.dungeon(site) != nullptr);
            const wi::SiteRow* s = ix.row(site);
            REQUIRE(s != nullptr);
            for (const wi::PrizeRow* p : ix.prizes_of(site)) {
                if (p->kind == 1 && p->ref == o.artifact && p->subkind == 2) {  // carried: a lair near it
                    CHECK(s->kind == 1);
                    CHECK(s->region == o.region);
                }
                if (p->kind == 1 && p->ref == o.artifact && p->subkind == 3) {  // denned
                    CHECK(s->kind == 16);
                }
            }
        }
    }
    MESSAGE("lost artifacts at seed 0, 512: " << lost);

    // Invariants 5 to 7.
    std::set<std::int64_t> hoards;
    for (const wi::DungeonRow& d : ix.dungeons()) {
        CHECK(d.levels >= 1);
        CHECK(d.levels <= 4);
        std::size_t lesser = 0;
        std::int64_t first_lesser = 0;
        for (const wi::PrizeRow* p : ix.prizes_of(d.site)) {
            CHECK(p->worth <= pt.worth_max);
            if (p->kind == 2) {
                CHECK(hoards.insert(p->ref).second);
            }
            if (p->kind == 3 || p->kind == 4) {
                ++lesser;
                if (first_lesser == 0) {
                    first_lesser = p->id;
                }
                CHECK((d.goal_type == 5 || d.goal_type == 6));
            }
        }
        CHECK(static_cast<std::int64_t>(lesser) <= pt.lesser_max);
        if (d.goal_type == 5 || d.goal_type == 6) {
            CHECK(d.goal == first_lesser);
        }
    }
}
