// P6-05 14.1: the land marks of a year tinted onto the map (draw_land_marks).

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/inspect/land_mark_index.hpp"
#include "worldgen/inspect/markers.hpp"
#include "worldgen/inspect/render.hpp"

namespace worldgen::inspect {

namespace {

[[noreturn]] void draw_fatal(const std::string& what) {
    throw FatalError("draw_markers: " + what);
}

// 14.1: the priority rank of a kind (0 first): 8, 6, 1, 4, 2, 3, 5, 7.
std::int64_t rank_of(int kind) noexcept {
    switch (kind) {
        case 8: return 0;
        case 6: return 1;
        case 1: return 2;
        case 4: return 3;
        case 2: return 4;
        case 3: return 5;
        case 5: return 6;
        case 7: return 7;
        default: return 8;
    }
}

// P6-06a 4: the shown mark of a stack is the first by (kind priority, then
// larger year, then larger id): the youngest of each kind. A total order
// (ids are distinct).
bool shown_before(const LandMarkRow& a, const LandMarkRow& b) noexcept {
    const std::int64_t ra = rank_of(a.kind), rb = rank_of(b.kind);
    if (ra != rb) {
        return ra < rb;
    }
    if (a.year != b.year) {
        return a.year > b.year;
    }
    return a.id > b.id;
}

std::uint8_t blend(std::uint8_t c, std::uint8_t t, std::uint32_t a) noexcept {
    return static_cast<std::uint8_t>((std::uint32_t{c} * (16U - a) + std::uint32_t{t} * a + 8U) / 16U);
}

// P4-03 r4 7.5: the luma of a colour.
std::int32_t luma(Rgb c) noexcept {
    return static_cast<std::int32_t>((77U * c.r + 150U * c.g + 29U * c.b) / 256U);
}

}  // namespace

bool ferry_dash_cell(std::size_t i, std::size_t m) noexcept {
    if (i >= m) {
        return false;
    }
    if (m <= 3U) {
        return i == 0U;
    }
    if (m <= 7U) {
        return i == 0U || i == m - 1U;
    }
    const std::size_t k = (m + 4U) / 6U;  // >= 2
    const std::size_t t = m - 2U * k;
    for (std::size_t j = 0; j < k; ++j) {
        const std::size_t s = 2U * j + (j * t) / (k - 1U);
        if (i == s || i == s + 1U) {
            return true;
        }
        if (s > i) {
            break;
        }
    }
    return false;
}

Rgb land_mark_colour(int kind) noexcept {
    switch (kind) {
        case 1: return MARK_COLOUR_BATTLEFIELD;
        case 2: return MARK_COLOUR_PLAGUE;
        case 3: return MARK_COLOUR_FAMINE;
        case 4: return MARK_COLOUR_SACKED;
        case 5: return MARK_COLOUR_RUIN;
        case 6: return MARK_COLOUR_RAVAGED;
        case 7: return MARK_COLOUR_REFUGE;
        default: return MARK_COLOUR_CORRUPTED;
    }
}

std::uint32_t land_mark_fill(int kind, bool old) noexcept {
    if (kind == 8) {
        return old ? MARK_TINT_CORRUPTED_OLD : MARK_TINT_CORRUPTED;
    }
    return old ? MARK_TINT_OLD : MARK_TINT;
}

Rgb land_mark_pixel(Rgb base, int kind, bool old, bool ring) noexcept {
    const Rgb t = land_mark_colour(kind);
    if (!ring) {
        const std::uint32_t a = land_mark_fill(kind, old);
        return Rgb{blend(base.r, t.r, a), blend(base.g, t.g, a), blend(base.b, t.b, a)};
    }
    const std::uint32_t a = old ? MARK_RING_OLD : MARK_RING;
    const Rgb p{blend(base.r, t.r, a), blend(base.g, t.g, a), blend(base.b, t.b, a)};
    const std::int32_t lp = luma(p), lb = luma(base);
    if ((lp > lb ? lp - lb : lb - lp) >= MARK_RING_CONTRAST) {
        return p;
    }
    if (lb >= 128) {
        const auto dark = [](std::uint8_t c) { return static_cast<std::uint8_t>(std::uint32_t{c} * 8U / 16U); };
        return Rgb{dark(p.r), dark(p.g), dark(p.b)};
    }
    const auto light = [](std::uint8_t c) {
        return static_cast<std::uint8_t>(std::uint32_t{c} + (255U - std::uint32_t{c}) * 8U / 16U);
    };
    return Rgb{light(p.r), light(p.g), light(p.b)};
}

ShownLandMarks shown_land_marks(const LandMarkIndex& index, std::span<const std::uint16_t> region_layer,
                                std::uint32_t width, std::uint32_t height, std::int64_t year) {
    const std::size_t cells = std::size_t{width} * std::size_t{height};
    ShownLandMarks out;
    out.id.assign(cells, 0);
    out.ring.assign(cells, 0U);
    if (index.rows().empty()) {
        return out;
    }
    if (region_layer.size() != cells) {
        draw_fatal("a region layer of " + db::format_u64(region_layer.size()) + " cells, expected " +
                   db::format_u64(width) + " x " + db::format_u64(height));
    }
    const auto n = static_cast<std::int32_t>(width);
    std::vector<std::int64_t>& best_id = out.id;  // the shown point mark by cell first
    // The shown region mark of each region (by order key).
    std::vector<std::pair<std::int64_t, std::int64_t>> region_best;  // (region, id), ascending region
    for (const std::int64_t id : index.in_year(year)) {
        const LandMarkRow* m = index.row(id);
        if (m == nullptr) {
            continue;
        }
        if (m->radius == 0) {
            region_best.emplace_back(m->region, m->id);
            continue;
        }
        const std::int64_t y0 = std::max<std::int64_t>(0, m->y - m->radius);
        const std::int64_t y1 = std::min<std::int64_t>(std::int64_t{height} - 1, m->y + m->radius);
        const std::int64_t x0 = std::max<std::int64_t>(0, m->x - m->radius);
        const std::int64_t x1 = std::min<std::int64_t>(std::int64_t{width} - 1, m->x + m->radius);
        for (std::int64_t y = y0; y <= y1; ++y) {
            for (std::int64_t x = x0; x <= x1; ++x) {
                if (!mark_covers(*m, static_cast<std::int32_t>(x), static_cast<std::int32_t>(y), region_layer, n)) {
                    continue;
                }
                const auto c = static_cast<std::size_t>(y * std::int64_t{width} + x);
                if (best_id[c] == 0 || shown_before(*m, *index.row(best_id[c]))) {
                    best_id[c] = m->id;
                }
            }
        }
    }
    // Per region, the first region mark by (rank, larger year, larger id).
    std::stable_sort(region_best.begin(), region_best.end(), [&index](const auto& a, const auto& b) {
        if (a.first != b.first) {
            return a.first < b.first;
        }
        return shown_before(*index.row(a.second), *index.row(b.second));
    });
    std::vector<std::pair<std::int64_t, std::int64_t>> regions;  // (region, shown id), ascending region
    for (const auto& [region, id] : region_best) {
        if (regions.empty() || regions.back().first != region) {
            regions.emplace_back(region, id);
        }
    }
    const std::int64_t W = width, H = height;
    for (std::size_t c = 0; c < cells; ++c) {
        if (region_layer[c] == 0) {
            best_id[c] = 0;  // water (the ocean) is not tinted
            continue;
        }
        const std::int64_t x = static_cast<std::int64_t>(c % width), y = static_cast<std::int64_t>(c / width);
        if (best_id[c] != 0) {
            // 15.1: the ring, the shown point mark's own edge.
            const LandMarkRow& m = *index.row(best_id[c]);
            if (m.radius >= 2 && m.kind != 8) {
                constexpr std::int64_t NX[4] = {1, -1, 0, 0};
                constexpr std::int64_t NY[4] = {0, 0, 1, -1};
                for (int d = 0; d < 4; ++d) {
                    const std::int64_t nx = x + NX[d], ny = y + NY[d];
                    if (nx < 0 || ny < 0 || nx >= W || ny >= H) {
                        continue;  // off the map counts as covered
                    }
                    if (!mark_covers(m, static_cast<std::int32_t>(nx), static_cast<std::int32_t>(ny), region_layer, n)) {
                        out.ring[c] = 1U;
                        break;
                    }
                }
            }
            continue;
        }
        if ((x + y) % 4 == 0 && !regions.empty()) {
            const auto it = std::lower_bound(regions.begin(), regions.end(),
                                             std::make_pair(std::int64_t{region_layer[c]}, std::int64_t{0}));
            if (it != regions.end() && it->first == region_layer[c]) {
                best_id[c] = it->second;
            }
        }
    }
    return out;
}

void draw_land_marks(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                     const LandMarkIndex& index, std::span<const std::uint16_t> region_layer, std::int64_t year,
                     const MarkerOptions& options) {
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
    if (!options.land_marks || index.rows().empty()) {
        return;
    }
    const ShownLandMarks shown = shown_land_marks(index, region_layer, width, height, year);
    const std::size_t cells = std::size_t{width} * std::size_t{height};
    for (std::size_t c = 0; c < cells; ++c) {
        if (shown.id[c] == 0) {
            continue;
        }
        const std::int64_t x = static_cast<std::int64_t>(c % width), y = static_cast<std::int64_t>(c / width);
        const LandMarkRow* m = index.row(shown.id[c]);
        const bool old = year - m->year >= OLD_RUIN_YEARS;
        const bool ring = shown.ring[c] != 0U;
        for (std::uint64_t py = static_cast<std::uint64_t>(y) * scale; py < static_cast<std::uint64_t>(y + 1) * scale;
             ++py) {
            for (std::uint64_t px = static_cast<std::uint64_t>(x) * scale;
                 px < static_cast<std::uint64_t>(x + 1) * scale; ++px) {
                const std::size_t at = static_cast<std::size_t>((py * w + px) * 3U);
                const Rgb out = land_mark_pixel(Rgb{rgb[at], rgb[at + 1U], rgb[at + 2U]}, m->kind, old, ring);
                rgb[at] = out.r;
                rgb[at + 1U] = out.g;
                rgb[at + 2U] = out.b;
            }
        }
    }
}

}  // namespace worldgen::inspect
