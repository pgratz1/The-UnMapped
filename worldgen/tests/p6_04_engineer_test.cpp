// The generator engineer's smoke checks of P6-04 (the independent tests are
// the test writer's): the shipped tuning, the int64 form of a layout seed,
// the glyph class counts of 16.1 and draw_site_markers on an empty index.

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include "timeline_support.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/inspect/markers.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace wdr = worldgen::derive;
namespace wi = worldgen::inspect;

namespace {

std::vector<int> class_counts(const wi::Glyph& g) {
    std::vector<int> c(5, 0);
    for (const std::uint8_t v : g.cells) {
        ++c[static_cast<std::size_t>(v)];
    }
    return {c[1], c[2], c[3]};  // halo, fill, ink
}

}  // namespace

TEST_CASE("p6-04 engineer: the shipped tuning is the interim one") {
    CHECK(wdr::sites_tuning_from(tltest::shipped()) == wdr::SitesTuning{});
}

TEST_CASE("p6-04 engineer: a layout seed is a pure function of seed and id") {
    CHECK(wdr::layout_seed(42U, 7) == wdr::layout_seed(42U, 7));
    CHECK(wdr::layout_seed(42U, 7) != wdr::layout_seed(42U, 8));
    CHECK(wdr::layout_seed(42U, 7) != wdr::layout_seed(43U, 7));
}

TEST_CASE("p6-04 engineer: the glyphs of 16.1 have the class counts of the spec") {
    CHECK(class_counts(wi::marker_glyph(wi::GlyphKey{wi::GLYPH_BATTLEFIELD, false, false})) == std::vector<int>{32, 4, 9});
    CHECK(class_counts(wi::marker_glyph(wi::GlyphKey{wi::GLYPH_BARROW, false, false})) == std::vector<int>{22, 6, 12});
    CHECK(class_counts(wi::marker_glyph(wi::GlyphKey{wi::GLYPH_TOMB, false, false})) == std::vector<int>{20, 0, 7});
    CHECK(class_counts(wi::marker_glyph(wi::GlyphKey{wi::GLYPH_GRAVE, false, false})) == std::vector<int>{16, 0, 5});
}

TEST_CASE("p6-04 engineer: draw_site_markers draws nothing for an empty index") {
    const wi::SiteIndex ix = wi::SiteIndex::from_rows({}, {}, {}, 4);
    std::vector<std::uint8_t> rgb(4 * 4 * 3, 7);
    wi::draw_site_markers(rgb, 4, 4, 1, ix, 100, wi::MarkerOptions{});
    CHECK(rgb == std::vector<std::uint8_t>(4 * 4 * 3, 7));
}
