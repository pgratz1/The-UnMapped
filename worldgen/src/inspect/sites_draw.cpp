// P6-04 16: the derived sites of a year drawn as glyphs (draw_site_markers).

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>
#include <optional>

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

std::vector<SiteGroup> site_groups(const SiteIndex& index, std::int64_t year, const MarkerOptions& options) {
    std::vector<SiteGroup> out;
    if (!options.site_groups) {
        return out;
    }
    std::vector<const SiteRow*> sites;  // S, ascending id
    for (const std::int64_t id : index.derived(year)) {
        const SiteRow* s = index.row(id);
        if (s == nullptr) {
            continue;
        }
        if ((s->kind == 11 && options.battlefields) || ((s->kind == 12 || s->kind == 14) && options.tombs)) {
            sites.push_back(s);
        }
    }
    std::vector<std::uint8_t> grouped(sites.size(), 0);
    for (std::size_t i = 0; i < sites.size(); ++i) {
        if (grouped[i] != 0) {
            continue;
        }
        std::vector<std::size_t> members;
        for (std::size_t j = 0; j < sites.size(); ++j) {  // ascending id, s included
            const std::int64_t dx = sites[j]->x - sites[i]->x, dy = sites[j]->y - sites[i]->y;
            const std::int64_t cheb = std::max(dx < 0 ? -dx : dx, dy < 0 ? -dy : dy);
            if (grouped[j] == 0 && cheb <= SITE_GROUP_RADIUS) {
                members.push_back(j);
            }
        }
        if (static_cast<std::int64_t>(members.size()) < SITE_GROUP_MIN) {
            continue;  // s stays free and may join a later group
        }
        SiteGroup g;
        g.seed = sites[i]->id;
        std::int64_t sx = 0, sy = 0;
        for (const std::size_t j : members) {
            grouped[j] = 1;
            g.members.push_back(sites[j]->id);
            g.battlefield = g.battlefield || sites[j]->kind == 11;
            sx += sites[j]->x;
            sy += sites[j]->y;
        }
        const auto count = static_cast<std::int64_t>(members.size());
        g.x = sx / count;  // cells are non-negative: floor
        g.y = sy / count;
        out.push_back(std::move(g));
    }
    return out;
}

std::int64_t burial_clear() {
    static const std::int64_t clear = [] {
        std::int32_t r = 0;
        for (std::uint8_t base = 1; base <= 5; ++base) {
            for (const bool declining : {false, true}) {
                for (const bool capital : {false, true}) {
                    r = std::max(r, marker_glyph(GlyphKey{base, declining, capital}).radius);
                }
            }
        }
        return std::int64_t{r} + 3 + 1;
    }();
    return clear;
}

std::array<std::int64_t, 2> burial_glyph_offset(std::array<std::int64_t, 2> tomb,
                                                std::array<std::int64_t, 2> settlement) {
    const std::int64_t c = burial_clear();
    const std::int64_t dx = tomb[0] - settlement[0], dy = tomb[1] - settlement[1];
    const std::int64_t ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    const std::int64_t d = std::max(ax, ay);
    if (d >= c) {
        return tomb;
    }
    if (d == 0) {
        return {settlement[0] - c, settlement[1] + c};
    }
    const auto q = [c, d](std::int64_t v, std::int64_t a) {
        const std::int64_t m = (a * c + d / 2) / d;
        return v < 0 ? -m : (v > 0 ? m : 0);
    };
    return {settlement[0] + q(dx, ax), settlement[1] + q(dy, ay)};
}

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
    if (!options.battlefields && !options.tombs && !options.dens) {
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
    const auto stamp = [&](const Glyph& g, std::int64_t x, std::int64_t y, Rgb fill) {
        const std::int32_t r = g.radius;
        const auto side = static_cast<std::size_t>(2 * r + 1);
        for (std::int32_t dy = -r; dy <= r; ++dy) {
            const std::int64_t cy = y + dy;
            if (cy < 0 || cy >= std::int64_t{height}) {
                continue;
            }
            for (std::int32_t dx = -r; dx <= r; ++dx) {
                const std::int64_t cx = x + dx;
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
    };
    // P6-05 15.1: the groups first, in ascending seed, then the free sites.
    const std::vector<SiteGroup> groups = site_groups(index, year, options);
    std::vector<std::int64_t> grouped;
    if (!groups.empty()) {
        const Glyph group_glyph = marker_glyph(GlyphKey{GLYPH_SITE_GROUP, false, false});
        for (const SiteGroup& g : groups) {
            stamp(group_glyph, g.x, g.y, g.battlefield ? MARKER_BATTLE : MARKER_BARROW);
            grouped.insert(grouped.end(), g.members.begin(), g.members.end());
        }
        std::stable_sort(grouped.begin(), grouped.end());
    }
    std::set<std::pair<std::int64_t, std::int64_t>> tomb_cells;  // (r3) one tomb glyph per cell
    for (const std::int64_t id : index.derived(year)) {
        const SiteRow* s = index.row(id);
        if (s == nullptr || std::binary_search(grouped.begin(), grouped.end(), id)) {
            continue;
        }
        const bool field = s->kind == 11;
        if ((field && !options.battlefields) || (!field && !options.tombs)) {
            continue;
        }
        if (s->kind == 13 && !tomb_cells.emplace(s->x, s->y).second) {
            continue;  // a burial ground draws once, its first visible tomb
        }
        std::array<std::int64_t, 2> at{s->x, s->y};
        if (s->kind == 13) {  // P6-05 15.2: a burial ground's headstone clear of its town
            const std::int64_t town = index.burial_settlement(s->id);
            if (town != 0) {
                if (const std::optional<std::array<std::int64_t, 2>> cell = index.settlement_cell(town)) {
                    at = burial_glyph_offset(at, *cell);
                }
            }
        }
        const Rgb fill = s->kind == 11 ? MARKER_BATTLE : (s->kind == 12 ? MARKER_BARROW : MARKER_TOMB);
        stamp(glyphs[static_cast<std::size_t>(s->kind - 11)], at[0], at[1], fill);
    }
    // P6-04a 16: the dens of the year, ascending id (above every other derived site).
    if (options.dens) {
        const Glyph den = marker_glyph(GlyphKey{GLYPH_DEN, false, false});
        for (const SiteRow& s : index.rows()) {
            if (s.kind == 16 && s.origin_year <= year) {
                stamp(den, s.x, s.y, MARKER_DEN);
            }
        }
    }
}

}  // namespace worldgen::inspect
