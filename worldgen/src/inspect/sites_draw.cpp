// P6-04 16: the derived sites of a year drawn as glyphs (draw_site_markers).

#include <array>
#include <cstddef>
#include <cstdint>
#include <set>
#include <span>
#include <string>
#include <utility>

#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/inspect/markers.hpp"
#include "worldgen/inspect/render.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace worldgen::inspect {

namespace {

[[noreturn]] void draw_fatal(const std::string& what) {
    throw FatalError("draw_markers: " + what);
}

}  // namespace

void draw_site_markers(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                       const SiteIndex& index, std::int64_t year, const MarkerOptions& options) {
    if (scale < MIN_RENDER_SCALE || scale > MAX_RENDER_SCALE) {
        draw_fatal("scale " + db::format_u64(scale) + " outside 1 to 16");
    }
    const std::uint64_t w = std::uint64_t{width} * scale;
    const std::uint64_t h = std::uint64_t{height} * scale;
    const bool overflow = w != 0 && h > (std::uint64_t{0xFFFFFFFFFFFFFFFFULL} / 3U) / w;
    if (overflow || w * h * 3U != static_cast<std::uint64_t>(rgb.size())) {
        draw_fatal("buffer of " + db::format_u64(rgb.size()) + " bytes, expected 3 x " + db::format_u64(w) + " x " +
                   db::format_u64(h));
    }
    if (!options.battlefields && !options.tombs) {
        return;
    }
    const std::array<Glyph, 4> glyphs = {
        marker_glyph(GlyphKey{GLYPH_BATTLEFIELD, false, false}), marker_glyph(GlyphKey{GLYPH_BARROW, false, false}),
        marker_glyph(GlyphKey{GLYPH_TOMB, false, false}), marker_glyph(GlyphKey{GLYPH_GRAVE, false, false})};
    const auto put = [&](std::int64_t cx, std::int64_t cy, Rgb c) {
        for (std::uint64_t py = static_cast<std::uint64_t>(cy) * scale; py < (static_cast<std::uint64_t>(cy) + 1U) * scale;
             ++py) {
            for (std::uint64_t px = static_cast<std::uint64_t>(cx) * scale;
                 px < (static_cast<std::uint64_t>(cx) + 1U) * scale; ++px) {
                const std::size_t at = static_cast<std::size_t>((py * w + px) * 3U);
                rgb[at] = c.r;
                rgb[at + 1U] = c.g;
                rgb[at + 2U] = c.b;
            }
        }
    };
    std::set<std::pair<std::int64_t, std::int64_t>> tomb_cells;  // (r3) one tomb glyph per cell
    for (const std::int64_t id : index.derived(year)) {
        const SiteRow* s = index.row(id);
        if (s == nullptr) {
            continue;
        }
        const bool field = s->kind == 11;
        if ((field && !options.battlefields) || (!field && !options.tombs)) {
            continue;
        }
        if (s->kind == 13 && !tomb_cells.emplace(s->x, s->y).second) {
            continue;  // a burial ground draws once, its first visible tomb
        }
        const Glyph& g = glyphs[static_cast<std::size_t>(s->kind - 11)];
        const Rgb fill = s->kind == 11 ? MARKER_BATTLE : (s->kind == 12 ? MARKER_BARROW : MARKER_TOMB);
        const std::int32_t r = g.radius;
        const auto side = static_cast<std::size_t>(2 * r + 1);
        for (std::int32_t dy = -r; dy <= r; ++dy) {
            const std::int64_t cy = s->y + dy;
            if (cy < 0 || cy >= std::int64_t{height}) {
                continue;
            }
            for (std::int32_t dx = -r; dx <= r; ++dx) {
                const std::int64_t cx = s->x + dx;
                if (cx < 0 || cx >= std::int64_t{width}) {
                    continue;
                }
                const std::uint8_t cls =
                    g.cells[static_cast<std::size_t>(dy + r) * side + static_cast<std::size_t>(dx + r)];
                if (cls == GLYPH_HALO) {
                    put(cx, cy, MARKER_HALO);
                } else if (cls == GLYPH_FILL) {
                    put(cx, cy, fill);
                } else if (cls == GLYPH_INK) {
                    put(cx, cy, MARKER_INK);
                }
            }
        }
    }
}

}  // namespace worldgen::inspect
