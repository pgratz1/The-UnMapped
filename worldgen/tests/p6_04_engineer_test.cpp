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
    CHECK(class_counts(wi::marker_glyph(wi::GlyphKey{wi::GLYPH_BATTLEFIELD, false, false})) == std::vector<int>{0, 12, 23});
    CHECK(class_counts(wi::marker_glyph(wi::GlyphKey{wi::GLYPH_BARROW, false, false})) == std::vector<int>{0, 13, 14});
    CHECK(class_counts(wi::marker_glyph(wi::GlyphKey{wi::GLYPH_TOMB, false, false})) == std::vector<int>{0, 13, 14});
    CHECK(class_counts(wi::marker_glyph(wi::GlyphKey{wi::GLYPH_GRAVE, false, false})) == std::vector<int>{0, 3, 8});
}

TEST_CASE("p6-04 engineer: draw_site_markers draws nothing for an empty index") {
    const wi::SiteIndex ix = wi::SiteIndex::from_rows({}, {}, {}, 4);
    std::vector<std::uint8_t> rgb(4 * 4 * 3, 7);
    wi::draw_site_markers(rgb, 4, 4, 1, ix, 100, wi::MarkerOptions{});
    CHECK(rgb == std::vector<std::uint8_t>(4 * 4 * 3, 7));
}

TEST_CASE("p6-04 engineer: a burial ground draws one tomb glyph (r3, L-S9)") {
    const auto tomb = [](std::int64_t id, std::int64_t year) {
        wi::SiteRow r;
        r.id = id;
        r.kind = 13;
        r.x = 5;
        r.y = 5;
        r.settlement = 3;
        r.origin_year = year;
        return r;
    };
    const wi::SiteIndex one = wi::SiteIndex::from_rows({tomb(1, 10)}, {}, {}, 12);
    const wi::SiteIndex two = wi::SiteIndex::from_rows({tomb(1, 10), tomb(2, 20)}, {}, {}, 12);
    std::vector<std::uint8_t> a(12 * 12 * 3, 7), b(12 * 12 * 3, 7);
    wi::draw_site_markers(a, 12, 12, 1, one, 100, wi::MarkerOptions{});
    wi::draw_site_markers(b, 12, 12, 1, two, 100, wi::MarkerOptions{});
    CHECK(a == b);
    CHECK(two.tombs_at(5 * 12 + 5, 100) == std::vector<std::int64_t>{1, 2});
    CHECK(two.tombs_at(5 * 12 + 5, 15) == std::vector<std::int64_t>{1});
    CHECK(two.burial_settlement(2) == 3);
    CHECK(wi::inhabitant_word(5) == "restless dead");
}
