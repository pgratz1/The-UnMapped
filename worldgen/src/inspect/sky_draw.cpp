// P6-08d 16: the star chart of `render --sky <tide>`: the sky at the midnight
// in the middle of the tide, zenith at the centre, north up, east left,
// stereographic, 1024 x 1024 RGBA. Integers only.

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/derive/sky.hpp"
#include "worldgen/inspect/sky_index.hpp"

namespace worldgen::inspect {

namespace {

constexpr std::int64_t SIZE = SKY_CHART_SIZE;
constexpr std::int64_t CENTRE = 512;
constexpr std::int64_t RADIUS = 500;
constexpr std::int64_t TICK = 12;

struct Rgb {
    std::uint8_t r = 0, g = 0, b = 0;
};

constexpr Rgb OUTSIDE{0, 0, 0};
constexpr Rgb INSIDE{8, 10, 24};
constexpr Rgb RING{90, 90, 100};
constexpr Rgb OWN_LINE{230, 190, 90};
constexpr Rgb OTHER_LINE{60, 70, 110};
constexpr std::array<Rgb, 4> STAR_COLOURS = {Rgb{235, 235, 235}, Rgb{255, 210, 120}, Rgb{170, 200, 255},
                                             Rgb{255, 110, 90}};

struct Canvas {
    std::vector<std::uint8_t> rgba;

    void set(std::int64_t x, std::int64_t y, Rgb c) {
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

void line(Canvas& cv, std::int64_t x0, std::int64_t y0, std::int64_t x1, std::int64_t y1, Rgb c) {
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
            line(cv, at[a].x, at[a].y, at[b].x, at[b].y, pass == 1 ? OWN_LINE : OTHER_LINE);
        }
    }
    for (std::size_t i = 0; i < stars.size(); ++i) {
        if (!at[i].visible) {
            continue;
        }
        const std::int64_t r0 = sky_div(60 - static_cast<std::int64_t>(stars[i].mag), 12);
        const std::int64_t r = r0 < 1 ? 1 : r0;
        const int colour = stars[i].colour >= 0 && stars[i].colour <= 3 ? stars[i].colour : 0;
        const Rgb c = STAR_COLOURS[static_cast<std::size_t>(colour)];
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
