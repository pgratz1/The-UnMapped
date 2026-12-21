// P6-08a 18: the land moods and the creature and focus glyphs on the map.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/creatures.hpp"
#include "worldgen/derive/moods.hpp"
#include "worldgen/inspect/creature_index.hpp"
#include "worldgen/inspect/land_mood_index.hpp"
#include "worldgen/inspect/markers.hpp"
#include "worldgen/inspect/render.hpp"

namespace worldgen::inspect {

namespace {

[[noreturn]] void draw_fatal(const std::string& what) {
    throw FatalError("draw_markers: " + what);
}

std::uint64_t check_buffer(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale) {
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
    return w;
}

// [r2] 18: out = (colour a + base (16 - a)) div 16.
std::uint8_t blend(std::uint8_t c, std::uint8_t t, std::uint32_t a) {
    return static_cast<std::uint8_t>((std::uint32_t{t} * a + std::uint32_t{c} * (16U - a)) / 16U);
}

std::int32_t luma(std::uint32_t r, std::uint32_t g, std::uint32_t b) {
    return static_cast<std::int32_t>((299U * r + 587U * g + 114U * b) / 1000U);
}

// Tints every pixel of a cell; with contrast, a pixel whose base luma is
// within 48 of the colour's takes the colour halved per channel.
void tint_cell(std::span<std::uint8_t> rgb, std::uint64_t w, std::uint32_t scale, std::int64_t x, std::int64_t y,
               Rgb t, std::uint32_t a, bool contrast = false) {
    const Rgb dark{static_cast<std::uint8_t>(t.r / 2U), static_cast<std::uint8_t>(t.g / 2U),
                   static_cast<std::uint8_t>(t.b / 2U)};
    const std::int32_t lt = luma(t.r, t.g, t.b);
    for (std::uint64_t py = static_cast<std::uint64_t>(y) * scale; py < (static_cast<std::uint64_t>(y) + 1U) * scale; ++py) {
        for (std::uint64_t px = static_cast<std::uint64_t>(x) * scale; px < (static_cast<std::uint64_t>(x) + 1U) * scale;
             ++px) {
            const std::size_t at = static_cast<std::size_t>((py * w + px) * 3U);
            Rgb use = t;
            if (contrast) {
                const std::int32_t d = luma(rgb[at], rgb[at + 1U], rgb[at + 2U]) - lt;
                if ((d < 0 ? -d : d) < 48) {
                    use = dark;
                }
            }
            rgb[at] = blend(rgb[at], use.r, a);
            rgb[at + 1U] = blend(rgb[at + 1U], use.g, a);
            rgb[at + 2U] = blend(rgb[at + 2U], use.b, a);
        }
    }
}

Rgb mood_colour(int mood) {
    return mood == 1 ? MOOD_COLOUR_CORRUPTED : (mood == 2 ? MOOD_COLOUR_ENCHANTED : MOOD_COLOUR_HALLOWED);
}

// Priority rank of a mood: corrupted, hallowed, enchanted.
int mood_rank(int mood) {
    return mood == 1 ? 0 : (mood == 3 ? 1 : 2);
}

}  // namespace

void draw_land_moods(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                     const LandMoodIndex& index, std::int64_t year, const MarkerOptions& options) {
    const std::uint64_t w = check_buffer(rgb, width, height, scale);
    if (!options.moods || index.rows().empty()) {
        return;
    }
    const std::int32_t n = index.map_size();
    if (static_cast<std::uint32_t>(n) != width || static_cast<std::uint32_t>(n) != height ||
        index.region_layer().size() != std::size_t{width} * std::size_t{height}) {
        draw_fatal("the mood index is not " + db::format_u64(width) + " x " + db::format_u64(height) + " cells");
    }
    const std::span<const std::uint16_t> rl = index.region_layer();
    // Region boxes from the layer.
    std::vector<std::array<std::int32_t, 4>> box;  // x0, y0, x1, y1 per region id
    for (std::int32_t y = 0; y < n; ++y) {
        for (std::int32_t x = 0; x < n; ++x) {
            const std::uint16_t r = rl[static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x)];
            if (r >= box.size()) {
                box.resize(std::size_t{r} + 1U, {n, n, -1, -1});
            }
            auto& b = box[r];
            b = {std::min(b[0], x), std::min(b[1], y), std::max(b[2], x), std::max(b[3], y)};
        }
    }
    const std::size_t cells = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    std::vector<std::uint8_t> mask(cells, 0U);  // bit mood - 1: covered by a holding row of that mood
    std::vector<std::uint8_t> core(cells, 0U);
    std::vector<std::int64_t> best(cells, -1);  // index into rows
    const std::vector<LandMoodRow>& rows = index.rows();
    const auto key = [&rows](std::int64_t i) {
        const LandMoodRow& m = rows[static_cast<std::size_t>(i)];
        return std::array<std::int64_t, 3>{mood_rank(m.mood), m.radius > 0 ? 0 : 1, m.id};
    };
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const LandMoodRow& m = rows[i];
        if (!(m.from_year <= year && (!m.to_year || year < *m.to_year)) || m.mood < 1 || m.mood > 3) {
            continue;
        }
        std::int64_t x0 = 0, y0 = 0, x1 = -1, y1 = -1;
        if (m.radius > 0) {
            x0 = std::max<std::int64_t>(0, m.x - m.radius);
            x1 = std::min<std::int64_t>(n - 1, m.x + m.radius);
            y0 = std::max<std::int64_t>(0, m.y - m.radius);
            y1 = std::min<std::int64_t>(n - 1, m.y + m.radius);
        } else if (m.region >= 0 && static_cast<std::size_t>(m.region) < box.size()) {
            const auto& b = box[static_cast<std::size_t>(m.region)];
            x0 = b[0];
            y0 = b[1];
            x1 = b[2];
            y1 = b[3];
        }
        for (std::int64_t y = y0; y <= y1; ++y) {
            for (std::int64_t x = x0; x <= x1; ++x) {
                const auto xi = static_cast<std::int32_t>(x), yi = static_cast<std::int32_t>(y);
                if (!mood_covers(m, xi, yi, rl, index.biome_layer(), index.woodland(), n)) {
                    continue;
                }
                const std::size_t c = static_cast<std::size_t>(y * n + x);
                mask[c] |= static_cast<std::uint8_t>(1U << static_cast<unsigned>(m.mood - 1));
                if (best[c] < 0 || key(static_cast<std::int64_t>(i)) < key(best[c])) {
                    best[c] = static_cast<std::int64_t>(i);
                }
                if (m.source == derive::MOOD_SRC_BLIGHT && mood_core_covers(m, xi, yi)) {
                    core[c] = 1U;
                }
            }
        }
    }
    for (std::int32_t y = 0; y < n; ++y) {
        for (std::int32_t x = 0; x < n; ++x) {
            const std::size_t c = static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
            if (rl[c] == 0U || best[c] < 0) {
                continue;
            }
            const int mood = rows[static_cast<std::size_t>(best[c])].mood;
            const auto bit = static_cast<std::uint8_t>(1U << static_cast<unsigned>(mood - 1));
            bool edge = false;  // [r2] some cell within cheb 2 inside the map not covered by the mood
            for (std::int32_t dy = -2; dy <= 2 && !edge; ++dy) {
                for (std::int32_t dx = -2; dx <= 2 && !edge; ++dx) {
                    const std::int32_t nx = x + dx, ny = y + dy;
                    if (nx < 0 || ny < 0 || nx >= n || ny >= n) {
                        continue;
                    }
                    const std::size_t m =
                        static_cast<std::size_t>(ny) * static_cast<std::size_t>(n) + static_cast<std::size_t>(nx);
                    edge = (mask[m] & bit) == 0U;
                }
            }
            if (edge) {
                tint_cell(rgb, w, scale, x, y, mood_colour(mood), 12U, true);
            } else if (((x - y) % 4 + 4) % 4 == 0) {
                tint_cell(rgb, w, scale, x, y, mood_colour(mood), 8U);
            } else {
                tint_cell(rgb, w, scale, x, y, mood_colour(mood), 4U);
            }
            if (core[c] != 0U && x % 2 == 0 && y % 2 == 0) {
                tint_cell(rgb, w, scale, x, y, MOOD_COLOUR_CORE, 12U);
            }
        }
    }
}

void draw_creature_glyphs(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                          const LandMoodIndex& moods, const CreatureIndex& creatures, std::int64_t year,
                          const MarkerOptions& options) {
    const std::uint64_t w = check_buffer(rgb, width, height, scale);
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
    const auto stamp = [&](const Glyph& g, std::int64_t x, std::int64_t y, Rgb fill, Rgb ink) {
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
                const std::uint8_t cls = g.cells[static_cast<std::size_t>(dy + r) * side + static_cast<std::size_t>(dx + r)];
                if (cls == GLYPH_HALO) {
                    put(cx, cy, MARKER_HALO);
                } else if (cls == GLYPH_FILL) {
                    put(cx, cy, fill);
                } else if (cls == GLYPH_INK) {
                    put(cx, cy, ink);
                }
            }
        }
    };
    if (options.moods) {
        const Glyph focus = marker_glyph(GlyphKey{GLYPH_FOCUS, false, false});
        for (const std::int64_t id : moods.foci()) {
            const LandMoodRow* m = moods.row(id);
            if (m != nullptr && m->from_year <= year && (!m->to_year || year < *m->to_year)) {
                stamp(focus, m->x, m->y, MOOD_COLOUR_ENCHANTED, MARKER_INK);
            }
        }
    }
    if (options.creatures) {
        const std::array<Glyph, 3> glyphs = {marker_glyph(GlyphKey{GLYPH_CREATURE_HOSTILE, false, false}),
                                             marker_glyph(GlyphKey{GLYPH_CREATURE_WARY, false, false}),
                                             marker_glyph(GlyphKey{GLYPH_CREATURE_FRIENDLY, false, false})};
        for (const CreaturePlaceRow& p : creatures.places()) {
            if (creatures.shown_from(p.id) > year) {
                continue;  // 14.2: shown from its event's year and its site's origin_year
            }
            const CreatureKindRow* k = creatures.kind(p.kind);
            const int temper = k != nullptr && k->temper >= 1 && k->temper <= 3 ? k->temper : 1;
            const Rgb fill = temper == 3 ? CREATURE_FRIENDLY : (temper == 2 ? CREATURE_WARY : CREATURE_HOSTILE);
            const Rgb ink = temper == 3 ? CREATURE_FRIENDLY_OUTLINE : CREATURE_OUTLINE;
            const std::int64_t off = p.site != 0 ? CREATURE_SITE_OFFSET : 0;
            stamp(glyphs[static_cast<std::size_t>(temper - 1)], p.x + off, p.y + off, fill, ink);
        }
    }
}

}  // namespace worldgen::inspect
