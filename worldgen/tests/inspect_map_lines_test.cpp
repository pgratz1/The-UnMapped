// P6-05b: the composites without rivers and borders, and the river chains.
#include <doctest/doctest.h>

#include <cstdint>
#include <optional>
#include <vector>

#include "worldgen/db/layer_blob.hpp"
#include "worldgen/inspect/map_lines.hpp"
#include "worldgen/inspect/render.hpp"
#include "worldgen/inspect/territory.hpp"

namespace wdb = worldgen::db;
namespace wi = worldgen::inspect;

namespace {

wdb::LayerGrid u8_grid(std::uint32_t w, std::uint32_t h, std::vector<std::uint8_t> v) {
    wdb::LayerGrid g = wdb::make_layer_grid(wdb::ElementType::u8, w, h);
    g.values = std::move(v);
    return g;
}

}  // namespace

TEST_CASE("p6-05b: river chains join at a confluence and end in the sea") {
    // 4 x 3: two sources in row 0 flow S into (1,1) and (2,1)... a Y:
    // (0,0) -> SE (1,1); (2,0) -> SW (1,1); (1,1) -> S (1,2) which is sea.
    const std::vector<std::uint8_t> water = {1, 0, 1, 0,  //
                                             0, 1, 0, 0,  //
                                             3, 3, 3, 3};
    const std::vector<std::uint8_t> river = {1, 0, 2, 0,  //
                                             0, 3, 0, 0,  //
                                             0, 0, 0, 0};
    const std::vector<std::uint8_t> flow = {1, 8, 3, 8,  //
                                            8, 2, 8, 8,  //
                                            8, 8, 8, 8};
    const auto chains = wi::river_chains(u8_grid(4, 3, water), u8_grid(4, 3, river), u8_grid(4, 3, flow));
    REQUIRE(chains.size() == 2);
    CHECK(chains[0].cells == std::vector<std::uint32_t>{0, 5, 9});
    CHECK(chains[0].classes == std::vector<std::uint8_t>{1, 3, 3});
    CHECK(chains[1].cells == std::vector<std::uint32_t>{2, 5});
    CHECK(chains[1].classes == std::vector<std::uint8_t>{2, 2});
    CHECK(wi::river_chains_problem(u8_grid(4, 3, water), u8_grid(2, 1, {0, 0}), u8_grid(4, 3, flow)).has_value());
}

TEST_CASE("p6-05b: the bare composite map draws river cells as land, other cells as before") {
    wdb::LayerGrid e = wdb::make_layer_grid(wdb::ElementType::i16, 4, 3);
    e.values = std::vector<std::int16_t>{10, 40, 90, 200, 15, 60, 120, 300, -5, -20, 30, 500};
    const wdb::LayerGrid water = u8_grid(4, 3, {0, 1, 1, 0, 0, 1, 0, 0, 3, 3, 0, 0});
    const wdb::LayerGrid river = u8_grid(4, 3, {0, 4, 4, 0, 0, 2, 0, 0, 0, 0, 0, 0});
    const std::vector<std::uint8_t> bare = wi::render_composite_map_bare(e, &water, 1);
    // No lake: the bare map is the composite of the elevation alone.
    CHECK(bare == wi::render_composite_map(e, nullptr, nullptr, 1));
    CHECK(bare != wi::render_composite_map(e, &water, &river, 1));
    const std::vector<std::uint8_t> bare2 = wi::render_composite_map_bare(e, &water, 2);
    CHECK(bare2.size() == bare.size() * 4U);
}

TEST_CASE("p6-05b: the bare territory base fills every land cell of a region, borders and rivers included") {
    wdb::LayerGrid e = wdb::make_layer_grid(wdb::ElementType::i16, 4, 2);
    e.values = std::vector<std::int16_t>{10, 20, 30, 40, 15, 25, 35, -3};
    const wdb::LayerGrid water = u8_grid(4, 2, {0, 1, 0, 0, 0, 0, 0, 3});
    const wdb::LayerGrid biome = u8_grid(4, 2, {1, 1, 1, 1, 1, 1, 1, 0});
    wdb::LayerGrid region = wdb::make_layer_grid(wdb::ElementType::u16, 4, 2);
    region.values = std::vector<std::uint16_t>{1, 1, 2, 2, 1, 1, 2, 0};
    const std::vector<wi::BiomeColour> table;
    const wi::TerritoryBase base = wi::TerritoryBase::build_bare(e, &water, biome, region, table);
    std::size_t fillable = 0;
    for (const auto& c : base.cells()) {
        fillable += c.kind == wi::TerritoryBase::KIND_FILLABLE ? 1U : 0U;
        CHECK(c.kind != wi::TerritoryBase::KIND_INNER_BORDER);
    }
    CHECK(fillable == 7U);
    const std::vector<std::optional<wi::Rgb>> fill = {std::nullopt, wi::Rgb{200, 50, 50}, wi::Rgb{50, 50, 200}};
    const std::vector<std::uint8_t> rgb = wi::render_territory(base, fill, std::vector<std::int64_t>{0, 1, 2}, 1);
    for (std::size_t i = 0; i < 7; ++i) {
        CHECK((rgb[i * 3U] | rgb[i * 3U + 1U] | rgb[i * 3U + 2U]) != 0U);  // no black border cell
    }
}
