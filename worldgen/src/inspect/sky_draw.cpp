// P6-08d 16: the star chart of `render --sky <tide>`: the sky at the midnight
// in the middle of the tide, zenith at the centre, north up, east left,
// stereographic, 1024 x 1024 RGBA. Integers only. Round 2
// (docs/reviews/p6-08d-round2-notes.md): the tide's own lines two pixels
// wide, brighter other lines, and each constellation's name in a 5 x 7
// bitmap font at twice its size.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/core/math.hpp"
#include "worldgen/derive/sky.hpp"
#include "worldgen/inspect/plan_index.hpp"
#include "worldgen/inspect/sky_index.hpp"

namespace worldgen::inspect {

namespace {

constexpr std::int64_t SIZE = SKY_CHART_SIZE;
constexpr std::int64_t CENTRE = 512;
constexpr std::int64_t RADIUS = 500;
constexpr std::int64_t TICK = 12;

struct ChartRgb {
    std::uint8_t r = 0, g = 0, b = 0;
};

constexpr ChartRgb OUTSIDE{0, 0, 0};
constexpr ChartRgb INSIDE{8, 10, 24};
constexpr ChartRgb RING{90, 90, 100};
constexpr ChartRgb OWN_LINE{230, 190, 90};
constexpr ChartRgb OTHER_LINE{90, 105, 160};
constexpr ChartRgb OWN_LABEL{255, 220, 140};
constexpr ChartRgb OTHER_LABEL{150, 165, 215};
// Labels: glyph cell 5 x 7, advance 6, drawn at LABEL_SCALE; LABEL_GAP
// pixels from the figure's box; a label stays inside LABEL_RADIUS.
constexpr std::int64_t LABEL_SCALE = 2;
constexpr std::int64_t LABEL_GAP = 8;
constexpr std::int64_t LABEL_RADIUS = 496;
constexpr std::array<ChartRgb, 4> STAR_COLOURS = {ChartRgb{235, 235, 235}, ChartRgb{255, 210, 120}, ChartRgb{170, 200, 255},
                                             ChartRgb{255, 110, 90}};

struct Canvas {
    std::vector<std::uint8_t> rgba;

    void set(std::int64_t x, std::int64_t y, ChartRgb c) {
        if (x < 0 || y < 0 || x >= SIZE || y >= SIZE) {
            return;
        }
        const auto at = static_cast<std::size_t>((y * SIZE + x) * 4);
        rgba[at] = c.r;
        rgba[at + 1] = c.g;
        rgba[at + 2] = c.b;
        rgba[at + 3] = 255;
    }
};

std::int64_t magnitude(std::int64_t v) noexcept {
    return v < 0 ? -v : v;  // |v| < 2^11 here
}

void line(Canvas& cv, std::int64_t x0, std::int64_t y0, std::int64_t x1, std::int64_t y1, ChartRgb c) {
    const std::int64_t dx = magnitude(x1 - x0), sx = x0 < x1 ? 1 : -1;
    const std::int64_t dy = -magnitude(y1 - y0), sy = y0 < y1 ? 1 : -1;
    std::int64_t err = dx + dy;
    for (;;) {
        cv.set(x0, y0, c);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        const std::int64_t e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

// The capitals A to Z of the chart's 5 x 7 font (bit 4 is the left column);
// the small letters, digits, apostrophe and hyphen are plan_font_5x7's;
// anything else is blank.
std::array<std::uint8_t, 7> sky_glyph(char c) noexcept {
    static constexpr std::array<std::array<std::uint8_t, 7>, 26> CAPITALS{{
        {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},  // A
        {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E},  // B
        {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E},  // C
        {0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C},  // D
        {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F},  // E
        {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10},  // F
        {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F},  // G
        {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},  // H
        {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E},  // I
        {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C},  // J
        {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11},  // K
        {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F},  // L
        {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11},  // M
        {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11},  // N
        {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},  // O
        {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10},  // P
        {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D},  // Q
        {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11},  // R
        {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E},  // S
        {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},  // T
        {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},  // U
        {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04},  // V
        {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A},  // W
        {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11},  // X
        {0x11, 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04},  // Y
        {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F},  // Z
    }};
    if (c >= 'A' && c <= 'Z') {
        return CAPITALS[static_cast<std::size_t>(c - 'A')];
    }
    return plan_font_5x7(c);
}

bool inside_disc(std::int64_t x, std::int64_t y, std::int64_t radius) noexcept {
    return (x - CENTRE) * (x - CENTRE) + (y - CENTRE) * (y - CENTRE) <= radius * radius;
}

// One label: first a halo of the sky colour one pixel around every glyph
// block, then the glyph blocks; only pixels strictly inside the ring
// (d^2 <= 499^2) are written.
void label(Canvas& cv, std::int64_t x, std::int64_t y, const std::string& text, ChartRgb c) {
    constexpr std::int64_t f = LABEL_SCALE;
    for (int pass = 0; pass < 2; ++pass) {
        for (std::size_t k = 0; k < text.size(); ++k) {
            const std::array<std::uint8_t, 7> g = sky_glyph(text[k]);
            for (std::int64_t gy = 0; gy < 7; ++gy) {
                for (std::int64_t gx = 0; gx < 5; ++gx) {
                    if (((g[static_cast<std::size_t>(gy)] >> (4 - gx)) & 1U) == 0U) {
                        continue;
                    }
                    const std::int64_t bx = x + (6 * static_cast<std::int64_t>(k) + gx) * f, by = y + gy * f;
                    const std::int64_t m = pass == 0 ? 1 : 0;
                    for (std::int64_t py = by - m; py < by + f + m; ++py) {
                        for (std::int64_t px = bx - m; px < bx + f + m; ++px) {
                            if (inside_disc(px, py, RADIUS - 1)) {
                                cv.set(px, py, pass == 0 ? INSIDE : c);
                            }
                        }
                    }
                }
            }
        }
    }
}

struct Projected {
    bool visible = false;
    std::int64_t x = 0, y = 0;
};

}  // namespace

SkyPicture render_sky(const SkyIndex& index, int tide) {
    if (!index.has_tides() || tide < 1 || tide > derive::SKY_TIDES) {
        fatal("render_sky: the world has no tides or the tide is outside 1..15");
    }
    using derive::sky_cos_q30;
    using derive::sky_div;
    using derive::sky_sin_q30;
    constexpr std::int64_t Q = derive::SKY_Q30;
    constexpr std::int64_t TURN = derive::SKY_TURN_SU;
    Canvas cv;
    cv.rgba.assign(static_cast<std::size_t>(SIZE * SIZE * 4), 0);
    for (std::int64_t y = 0; y < SIZE; ++y) {
        for (std::int64_t x = 0; x < SIZE; ++x) {
            const std::int64_t d2 = (x - CENTRE) * (x - CENTRE) + (y - CENTRE) * (y - CENTRE);
            if (d2 > RADIUS * RADIUS) {
                cv.set(x, y, OUTSIDE);
            } else if (d2 > (RADIUS - 1) * (RADIUS - 1)) {
                cv.set(x, y, RING);
            } else {
                cv.set(x, y, INSIDE);
            }
        }
    }
    for (std::int64_t k = 1; k <= TICK; ++k) {
        cv.set(CENTRE, CENTRE - RADIUS + k, RING);  // N
        cv.set(CENTRE, CENTRE + RADIUS - k, RING);  // S
        cv.set(CENTRE - RADIUS + k, CENTRE, RING);  // E (left)
        cv.set(CENTRE + RADIUS - k, CENTRE, RING);  // W
    }
    const std::int64_t lst = derive::sky_mod(1680 * static_cast<std::int64_t>(tide) + 11820, TURN);
    const std::int64_t lat = index.latitude_su();
    const std::int64_t cp = sky_cos_q30(lat, TURN), sp = sky_sin_q30(lat, TURN);
    const std::span<const SkyStar> stars = index.stars();
    std::vector<Projected> at(stars.size());
    for (std::size_t i = 0; i < stars.size(); ++i) {
        const SkyStar& s = stars[i];
        const std::int64_t h = lst - s.ra;
        const std::int64_t cd = sky_cos_q30(s.dec, TURN), sd = sky_sin_q30(s.dec, TURN);
        const std::int64_t ch = sky_cos_q30(h, TURN), sh = sky_sin_q30(h, TURN);
        const std::int64_t q = sky_div(cd * ch, Q);
        const std::int64_t up = sky_div(sp * sd + cp * q, Q);
        const std::int64_t north = sky_div(cp * sd - sp * q, Q);
        const std::int64_t east = -sky_div(cd * sh, Q);
        if (up <= 0) {
            continue;
        }
        at[i].visible = true;
        at[i].x = CENTRE - sky_div(RADIUS * east, Q + up);
        at[i].y = CENTRE - sky_div(RADIUS * north, Q + up);
    }
    const auto star_index = [&stars](std::int64_t id) -> std::size_t {
        return id >= 1 && id <= static_cast<std::int64_t>(stars.size()) ? static_cast<std::size_t>(id - 1)
                                                                       : stars.size();
    };
    const std::int64_t own = index.god_of_tide(tide);
    for (int pass = 0; pass < 2; ++pass) {
        for (const SkyLine& l : index.lines()) {
            if ((l.god == own) != (pass == 1)) {
                continue;
            }
            const std::size_t a = star_index(l.a), b = star_index(l.b);
            if (a >= stars.size() || b >= stars.size() || !at[a].visible || !at[b].visible) {
                continue;
            }
            if (pass == 1) {
                for (std::int64_t k = 0; k < 4; ++k) {
                    line(cv, at[a].x + k % 2, at[a].y + k / 2, at[b].x + k % 2, at[b].y + k / 2, OWN_LINE);
                }
            } else {
                line(cv, at[a].x, at[a].y, at[b].x, at[b].y, OTHER_LINE);
            }
        }
    }
    // Labels: others in constellation order, then the tide's own.
    for (int pass = 0; pass < 2; ++pass) {
        for (const SkyConstellation& con : index.constellations()) {
            if ((con.god == own) != (pass == 1)) {
                continue;
            }
            bool any = false;
            std::int64_t x0 = 0, y0 = 0, x1 = 0, y1 = 0;
            for (std::size_t i = 0; i < stars.size(); ++i) {
                const bool figure = stars[i].role == derive::SKY_ROLE_HEART || stars[i].role == derive::SKY_ROLE_FIGURE;
                if (stars[i].god != con.god || !figure || !at[i].visible) {
                    continue;
                }
                x0 = any ? std::min(x0, at[i].x) : at[i].x;
                x1 = any ? std::max(x1, at[i].x) : at[i].x;
                y0 = any ? std::min(y0, at[i].y) : at[i].y;
                y1 = any ? std::max(y1, at[i].y) : at[i].y;
                any = true;
            }
            if (!any) {
                continue;
            }
            const auto n = static_cast<std::int64_t>(con.name.size());
            const std::int64_t w = (6 * n - 1) * LABEL_SCALE, h = 7 * LABEL_SCALE;
            std::int64_t lx = sky_div(x0 + x1, 2) - sky_div(w, 2);
            std::int64_t ly = y1 + LABEL_GAP;
            if (!inside_disc(lx, ly + h, LABEL_RADIUS) || !inside_disc(lx + w, ly + h, LABEL_RADIUS)) {
                const std::int64_t above = y0 - LABEL_GAP - h;
                if (inside_disc(lx, above, LABEL_RADIUS) && inside_disc(lx + w, above, LABEL_RADIUS)) {
                    ly = above;
                }
            }
            // Slide the label along its row to stay inside LABEL_RADIUS at
            // the row's middle line.
            const std::int64_t mid = ly + sky_div(h, 2) - CENTRE;
            if (mid * mid < LABEL_RADIUS * LABEL_RADIUS) {
                const auto half = static_cast<std::int64_t>(
                    isqrt_u64(static_cast<std::uint64_t>(LABEL_RADIUS * LABEL_RADIUS - mid * mid)));
                lx = std::min(std::max(lx, CENTRE - half), CENTRE + half - w);
            }
            label(cv, lx, ly, con.name, pass == 1 ? OWN_LABEL : OTHER_LABEL);
        }
    }
    for (std::size_t i = 0; i < stars.size(); ++i) {
        if (!at[i].visible) {
            continue;
        }
        const std::int64_t r0 = sky_div(60 - static_cast<std::int64_t>(stars[i].mag), 12);
        const std::int64_t r = r0 < 1 ? 1 : r0;
        const int colour = stars[i].colour >= 0 && stars[i].colour <= 3 ? stars[i].colour : 0;
        const ChartRgb c = STAR_COLOURS[static_cast<std::size_t>(colour)];
        for (std::int64_t dy = -r; dy <= r; ++dy) {
            for (std::int64_t dx = -r; dx <= r; ++dx) {
                if (dx * dx + dy * dy <= r * r) {
                    cv.set(at[i].x + dx, at[i].y + dy, c);
                }
            }
        }
    }
    SkyPicture out;
    out.width = SKY_CHART_SIZE;
    out.height = SKY_CHART_SIZE;
    out.rgba = std::move(cv.rgba);
    return out;
}

}  // namespace worldgen::inspect
