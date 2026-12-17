// The generator engineer's smoke checks of P6-07b (the independent tests are
// the test writer's): the new tuning fields and their defaults, the checked
// strip of the hooks. prefix (A7), the key-order check of the hooks input
// (A3), and on one 512 world (seed 0) the reader recomputation with the floor
// of findables and its counts.

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "timeline_support.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/derive/hooks.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/inspect/hook_index.hpp"
#include "worldgen/inspect/route_index.hpp"
#include "worldgen/inspect/site_index.hpp"
#include "worldgen/inspect/spellbook_index.hpp"

namespace wdr = worldgen::derive;
namespace wi = worldgen::inspect;
namespace wdb = worldgen::db;

TEST_CASE("p6-07b engineer: the tuning fields of the floor and of the hook polish") {
    REQUIRE(wdr::prizes_fields().size() == 45U);
    std::size_t late = 0;
    for (const wdr::PrizesField& f : wdr::prizes_fields()) {
        late += f.late ? 1U : 0U;
    }
    CHECK(late == 10U);
    CHECK(wdr::prizes_fields()[35].name == "floor_findables");
    CHECK(wdr::prizes_fields().back().name == "floor_last_resort");
    CHECK(wdr::prizes_tuning_from(tltest::shipped()) == wdr::PrizesTuning{});
    REQUIRE(wdr::hooks_fields().size() == 15U);
    CHECK(wdr::hooks_fields()[10].name == "relic_cast_out_cult");
    CHECK(wdr::hooks_fields().back().name == "books_oldest_first");
    CHECK(wdr::hooks_tuning_from(tltest::shipped()) == wdr::HooksTuning{});
    CHECK(wdr::hooks_meta_keys().size() == 23U);
    CHECK(wdr::hooks_detail::is_late_key("hooks.faction_cap"));
    CHECK_FALSE(wdr::hooks_detail::is_late_key("hooks.floor"));
    CHECK(wdr::hooks_detail::field_of_key("hooks.floor") == "floor");
    CHECK_THROWS_AS(static_cast<void>(wdr::hooks_detail::field_of_key("chronicles.survived")), worldgen::FatalError);
    // C1: the five late keys may be missing and read 0.
    const wdr::HooksMeta m = wdr::hooks_meta_from([](const std::string& key) -> std::optional<std::string> {
        if (wdr::hooks_detail::is_late_key(key)) {
            return std::nullopt;
        }
        const auto [lo, hi] = wdr::hooks_detail::meta_range(key);
        (void)hi;
        return std::to_string(lo);
    });
    CHECK_FALSE(m.bad_tuning_key.has_value());
    CHECK(m.tuning.faction_cap == 0);
    CHECK(m.tuning.relic_cast_out_cult == 0);
}

TEST_CASE("p6-07b engineer: the key-order check of the hooks input (A3)") {
    std::vector<wdb::FigureRow> figures(2);
    figures[0].id = 2;
    figures[1].id = 1;
    wdr::HooksInput in;
    in.figures = figures;
    CHECK_THROWS_WITH_AS(wdr::check_hooks_input(in), "hooks: input figure rows are not in key order",
                         worldgen::FatalError);
    figures[1].id = 3;
    std::vector<wdb::ArtifactHoldingRow> holdings(3);
    holdings[0].artifact = 1;
    holdings[1].artifact = 1;  // grouped by artifact: equal neighbours are allowed
    holdings[2].artifact = 0;
    in.artifact_holdings = holdings;
    CHECK_THROWS_WITH_AS(wdr::check_hooks_input(in), "hooks: input artifact_holding rows are not in key order",
                         worldgen::FatalError);
    holdings[2].artifact = 2;
    CHECK_NOTHROW(wdr::check_hooks_input(in));
}

TEST_CASE("p6-07b engineer: the floor of findables on seed 0 at 512") {
    tltest::WorldSpec full = tltest::property_world(0, 512);
    full.name = "p607b-seed-0-512";
    const wdb::WorldReader r = tltest::open_reader(tltest::world(full));
    const worldgen::history::LoadedHistory h = tltest::load(r);
    auto si = wi::SiteIndex::load(r, &h);  // every reader check, the floor recomputed (F1 to F3)
    REQUIRE_MESSAGE(si.ok(), (si.ok() ? "" : si.error().message));
    auto ri = wi::RoadIndex::load(r, &h);
    REQUIRE_MESSAGE(ri.ok(), (ri.ok() ? "" : ri.error().message));
    auto bi = wi::SpellbookIndex::load(r, &h, &si.value());
    REQUIRE_MESSAGE(bi.ok(), (bi.ok() ? "" : bi.error().message));
    auto hi = wi::HookIndex::load(r, &h, &si.value(), &ri.value(), &bi.value());
    REQUIRE_MESSAGE(hi.ok(), (hi.ok() ? "" : hi.error().message));
    const auto meta = [&r](std::string_view key) {
        const std::optional<std::string> v = r.meta(std::string(key));
        return v ? std::stoll(*v) : -1;
    };
    std::int64_t findables = 0;
    for (const wi::PrizeRow& p : si.value().prizes()) {
        findables += p.kind == 1 || p.kind == 3 ? 1 : 0;
    }
    const std::int64_t added = meta(wdr::META_PRIZES_FLOOR_ADDED);
    CHECK(added >= 0);
    CHECK(meta(wdr::META_PRIZES_FLOOR_SHORT) == 0);
    CHECK(findables >= 4);
    CHECK(meta(wdr::META_PRIZES_FLOOR_APPLIED) == (added > 0 ? 1 : 0));
    CHECK(meta(wdr::META_PRIZES_FLOOR_GUARDED) + meta(wdr::META_PRIZES_FLOOR_UNGUARDED) <= added);
}
