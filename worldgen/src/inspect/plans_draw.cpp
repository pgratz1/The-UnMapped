// P6-08 21: the picture of one plan and the footprint outlines over the map.
// Integer only.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/plans.hpp"
#include "worldgen/inspect/plan_index.hpp"

namespace worldgen::inspect {

namespace {

using derive::PlanVec;

constexpr Rgb FOOTPRINT = PLAN_FOOTPRINT, SURFACE = PLAN_SURFACE, RIVER = PLAN_RIVER, STREET = PLAN_STREET,
              BRIDGE = PLAN_BRIDGE, WALL = PLAN_WALL, GATE = PLAN_GATE, QUAY = PLAN_QUAY, OUTLINE = PLAN_OUTLINE,
              ROAD = PLAN_ROAD;

int sgn(std::int64_t a) noexcept {
    return a > 0 ? 1 : (a < 0 ? -1 : 0);
}

std::vector<PlanVec> to_vecs(const std::vector<PlanPoint>& pts) {
    std::vector<PlanVec> out;
    out.reserve(pts.size());
    for (const PlanPoint& p : pts) {
        out.push_back(PlanVec{p.u, p.v});
    }
    return out;
}

std::vector<PlanVec> samples_of(const std::vector<PlanVec>& points) {
    std::vector<PlanVec> s;
    for (std::size_t i = 0; i + 1 < points.size(); ++i) {
        const PlanVec d = points[i + 1] - points[i];
        const std::int64_t ni = std::max(d.x < 0 ? -d.x : d.x, d.y < 0 ? -d.y : d.y);
        for (std::int64_t t = 0; t < ni; ++t) {
            s.push_back(points[i] + PlanVec{derive::plan_rnd(d.x * t, ni), derive::plan_rnd(d.y * t, ni)});
        }
    }
    if (!points.empty()) {
        s.push_back(points.back());
    }
    return s;
}

// The triangles of a polygon from its first point: p inside any of them.
bool in_polygon(const std::vector<PlanVec>& poly, PlanVec p) noexcept {
    for (std::size_t i = 1; i + 1 < poly.size(); ++i) {
        const PlanVec a = poly[0], b = poly[i], c = poly[i + 1];
        const int s = sgn(derive::plan_cross(b - a, c - a));
        if (s == 0) {
            continue;
        }
        const int s1 = sgn(derive::plan_cross(b - a, p - a));
        const int s2 = sgn(derive::plan_cross(c - b, p - b));
        const int s3 = sgn(derive::plan_cross(a - c, p - c));
        if ((s1 == 0 || s1 == s) && (s2 == 0 || s2 == s) && (s3 == 0 || s3 == s)) {
            return true;
        }
    }
    return false;
}

struct Canvas {
    std::vector<std::uint8_t> rgb;
    std::int64_t side = 0;     // pixels
    std::int64_t scale = 1;    // pixels per metre
    PlanVec origin;            // plan point of pixel (0, 0)
    std::vector<std::uint32_t> stamp;  // the last line that blended each pixel
    std::uint32_t line_id = 0;

    void blend(std::int64_t px, std::int64_t py, Rgb c, std::int64_t a) {
        if (px < 0 || py < 0 || px >= side || py >= side) {
            return;
        }
        const auto at = static_cast<std::size_t>((py * side + px) * 3);
        const auto mix = [a](std::uint8_t bg, std::uint8_t fg) {
            return static_cast<std::uint8_t>((std::int64_t{bg} * (16 - a) + std::int64_t{fg} * a) / 16);
        };
        rgb[at] = mix(rgb[at], c.r);
        rgb[at + 1] = mix(rgb[at + 1], c.g);
        rgb[at + 2] = mix(rgb[at + 2], c.b);
    }
    [[nodiscard]] PlanVec plan_of(std::int64_t px, std::int64_t py) const noexcept {
        return origin + PlanVec{derive::plan_div(px, scale), derive::plan_div(py, scale)};
    }
    void fill(const std::vector<PlanVec>& poly, Rgb c, std::int64_t a, bool hatch) {
        if (poly.size() < 3) {
            return;
        }
        std::int64_t lx = poly[0].x, hx = lx, ly = poly[0].y, hy = ly;
        for (const PlanVec v : poly) {
            lx = std::min(lx, v.x);
            hx = std::max(hx, v.x);
            ly = std::min(ly, v.y);
            hy = std::max(hy, v.y);
        }
        const std::int64_t px0 = std::max<std::int64_t>(0, (lx - origin.x) * scale);
        const std::int64_t px1 = std::min(side - 1, (hx - origin.x + 1) * scale - 1);
        const std::int64_t py0 = std::max<std::int64_t>(0, (ly - origin.y) * scale);
        const std::int64_t py1 = std::min(side - 1, (hy - origin.y + 1) * scale - 1);
        for (std::int64_t py = py0; py <= py1; ++py) {
            for (std::int64_t px = px0; px <= px1; ++px) {
                if (!in_polygon(poly, plan_of(px, py))) {
                    continue;
                }
                if (hatch && derive::plan_mod(px + py, 4) == 0) {
                    blend(px, py, Rgb{40, 40, 40}, 8);
                } else {
                    blend(px, py, c, a);
                }
            }
        }
    }
    // Lines by the samples of P6-08 8 as discs of radius width/2 pixels; a
    // sample i is drawn when keep(i) (P6-08b 8.3: dashes and decay).
    template <class Keep>
    void line(const std::vector<PlanVec>& points, std::int64_t width, Rgb c, std::int64_t a, const Keep& keep) {
        const std::int64_t r = std::max<std::int64_t>(1, width * scale / 2);
        if (stamp.empty()) {
            stamp.assign(static_cast<std::size_t>(side * side), 0);
        }
        ++line_id;
        const std::vector<PlanVec> ss = samples_of(points);
        for (std::size_t si = 0; si < ss.size(); ++si) {
            if (!keep(static_cast<std::int64_t>(si))) {
                continue;
            }
            const PlanVec q = ss[si];
            const std::int64_t cx = (q.x - origin.x) * scale + scale / 2, cy = (q.y - origin.y) * scale + scale / 2;
            for (std::int64_t py = cy - r; py <= cy + r; ++py) {
                for (std::int64_t px = cx - r; px <= cx + r; ++px) {
                    if ((px - cx) * (px - cx) + (py - cy) * (py - cy) > r * r || px < 0 || py < 0 || px >= side ||
                        py >= side) {
                        continue;
                    }
                    const auto at = static_cast<std::size_t>(py * side + px);
                    if (stamp[at] == line_id) {
                        continue;
                    }
                    stamp[at] = line_id;
                    blend(px, py, c, a);
                }
            }
        }
    }
    // P6-08b 8: a thin polyline of `px` pixels: between the pixel centres of
    // consecutive samples i, i + 1 with keep(i), a Bresenham run of px x px
    // squares, each pixel blended once.
    template <class Keep>
    void stroke(const std::vector<PlanVec>& points, std::int64_t px, Rgb c, std::int64_t a, const Keep& keep) {
        if (stamp.empty()) {
            stamp.assign(static_cast<std::size_t>(side * side), 0);
        }
        ++line_id;
        const std::vector<PlanVec> ss = samples_of(points);
        const auto put = [&](std::int64_t x, std::int64_t y) {
            for (std::int64_t dy = 0; dy < px; ++dy) {
                for (std::int64_t dx = 0; dx < px; ++dx) {
                    const std::int64_t qx = x + dx - px / 2, qy = y + dy - px / 2;
                    if (qx < 0 || qy < 0 || qx >= side || qy >= side) {
                        continue;
                    }
                    const auto at = static_cast<std::size_t>(qy * side + qx);
                    if (stamp[at] == line_id) {
                        continue;
                    }
                    stamp[at] = line_id;
                    blend(qx, qy, c, a);
                }
            }
        };
        for (std::size_t si = 0; si + 1 < ss.size(); ++si) {
            if (!keep(static_cast<std::int64_t>(si))) {
                continue;
            }
            std::int64_t x0 = (ss[si].x - origin.x) * scale + scale / 2, y0 = (ss[si].y - origin.y) * scale + scale / 2;
            const std::int64_t x1 = (ss[si + 1].x - origin.x) * scale + scale / 2;
            const std::int64_t y1 = (ss[si + 1].y - origin.y) * scale + scale / 2;
            const std::int64_t dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = -(y1 > y0 ? y1 - y0 : y0 - y1);
            const std::int64_t sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
            std::int64_t err = dx + dy;
            while (true) {
                put(x0, y0);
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
    }
    // P6-08b 8.1: hatching of a warren district only where it lies inside the surface polygon.
    void hatch_within(const std::vector<PlanVec>& poly, const std::vector<PlanVec>& clip) {
        if (poly.size() < 3) {
            return;
        }
        std::int64_t lx = poly[0].x, hx = lx, ly = poly[0].y, hy = ly;
        for (const PlanVec v : poly) {
            lx = std::min(lx, v.x);
            hx = std::max(hx, v.x);
            ly = std::min(ly, v.y);
            hy = std::max(hy, v.y);
        }
        const std::int64_t px0 = std::max<std::int64_t>(0, (lx - origin.x) * scale);
        const std::int64_t px1 = std::min(side - 1, (hx - origin.x + 1) * scale - 1);
        const std::int64_t py0 = std::max<std::int64_t>(0, (ly - origin.y) * scale);
        const std::int64_t py1 = std::min(side - 1, (hy - origin.y + 1) * scale - 1);
        for (std::int64_t py = py0; py <= py1; ++py) {
            for (std::int64_t px = px0; px <= px1; ++px) {
                const PlanVec q = plan_of(px, py);
                if (derive::plan_mod(px + py, 4) == 0 && in_polygon(poly, q) && in_polygon(clip, q)) {
                    blend(px, py, Rgb{40, 40, 40}, 8);
                }
            }
        }
    }
};

std::int64_t max_ray(const PlanRow& row, std::span<const PlanPart> parts) {
    std::int64_t m = 0;
    for (const PlanPart& p : parts) {
        if (p.kind == derive::PART_FOOTPRINT) {
            for (const PlanPoint& v : p.points) {
                m = std::max(m, derive::plan_isqrt(derive::plan_len2(PlanVec{v.u, v.v} - PlanVec{row.cx, row.cy})));
            }
        }
    }
    return m;
}

}  // namespace

Rgb plan_race_colour(std::string_view key) noexcept {
    if (key == "dwarf") return Rgb{150, 110, 80};
    if (key == "elf") return Rgb{90, 160, 90};
    if (key == "faerie") return Rgb{190, 120, 200};
    if (key == "goblin") return Rgb{120, 130, 60};
    if (key == "human") return Rgb{190, 150, 110};
    if (key == "orc") return Rgb{160, 70, 60};
    return Rgb{128, 128, 128};
}

Rgb plan_plot_colour(int use) noexcept {
    switch (use) {
        case derive::PLOT_SQUARE: return PLAN_PLOT_SQUARE;
        case derive::PLOT_SEAT: return PLAN_PLOT_SEAT;
        case derive::PLOT_TEMPLE: return PLAN_PLOT_TEMPLE;
        case derive::PLOT_GUILD: return PLAN_PLOT_GUILD;
        case derive::PLOT_ORDER: return PLAN_PLOT_ORDER;
        case derive::PLOT_LIBRARY: return PLAN_PLOT_LIBRARY;
        case derive::PLOT_BURIAL: return PLAN_PLOT_BURIAL;
        case derive::PLOT_MARKET: return PLAN_PLOT_MARKET;
        case derive::PLOT_HALL: return PLAN_PLOT_HALL;
        case derive::PLOT_INN: return PLAN_PLOT_INN;
        case derive::PLOT_WELL: return PLAN_PLOT_WELL;
        case derive::PLOT_SMITHY: return PLAN_PLOT_SMITHY;
        case derive::PLOT_GRANARY: return PLAN_PLOT_GRANARY;
        case derive::PLOT_WAYSHRINE: return PLAN_PLOT_WAYSHRINE;
        case derive::PLOT_SHRINE: return PLAN_PLOT_SHRINE;
        case derive::PLOT_SANCTUM: return PLAN_PLOT_SANCTUM;
        case derive::PLOT_HARBOUR: return PLAN_PLOT_HARBOUR;
        case derive::PLOT_OLD_SEAT: return PLAN_PLOT_OLD_SEAT;
        case derive::PLOT_MINE: return PLAN_PLOT_MINE;
        case derive::PLOT_CHAPTER: return PLAN_PLOT_CHAPTER;
        case derive::PLOT_GREAT: return PLAN_PLOT_GREAT;
        case derive::PLOT_GOV: return PLAN_PLOT_GOV;
        case derive::PLOT_GUILD_HALL: return PLAN_PLOT_GUILD_HALL;
        default: return PLAN_PLOT_OTHER;
    }
}

std::vector<PlanLegendRow> plan_plot_legend() {
    return {{"seat plot", PLAN_PLOT_SEAT},       {"temple plot", PLAN_PLOT_TEMPLE},
            {"guild house plot", PLAN_PLOT_GUILD}, {"order house plot", PLAN_PLOT_ORDER},
            {"library plot", PLAN_PLOT_LIBRARY},   {"other plot", PLAN_PLOT_OTHER},
            {"square", PLAN_PLOT_SQUARE},          {"burial ground", PLAN_PLOT_BURIAL},
            {"market", PLAN_PLOT_MARKET},          {"hall", PLAN_PLOT_HALL},
            {"inn", PLAN_PLOT_INN},                {"well", PLAN_PLOT_WELL},
            {"smithy", PLAN_PLOT_SMITHY},          {"granary", PLAN_PLOT_GRANARY},
            {"wayshrine", PLAN_PLOT_WAYSHRINE},    {"shrine", PLAN_PLOT_SHRINE},
            {"sanctum", PLAN_PLOT_SANCTUM},        {"harbour house", PLAN_PLOT_HARBOUR},
            {"old seat", PLAN_PLOT_OLD_SEAT},      {"mine head", PLAN_PLOT_MINE},
            {"chapter house", PLAN_PLOT_CHAPTER},  {"great building", PLAN_PLOT_GREAT},
            {"governing house", PLAN_PLOT_GOV},    {"guild hall", PLAN_PLOT_GUILD_HALL}};
}

std::vector<PlanLegendRow> plan_legend() {
    std::vector<PlanLegendRow> out = {{"footprint", FOOTPRINT}, {"surface", SURFACE}, {"river", RIVER},
                                      {"street", STREET},       {"bridge", BRIDGE},   {"wall", WALL},
                                      {"gate", GATE},           {"lot row", PLAN_LOT_OUTLINE},
                                      {"access lane", PLAN_ACCESS}, {"tunnel", PLAN_TUNNEL},
                                      {"hall below", PLAN_TUNNEL},  {"below", PLAN_BELOW},
                                      {"arc", STREET},              {"gallery", PLAN_TUNNEL},
                                      {"lots below", PLAN_BELOW},   {"terrace", PLAN_TERRACE},
                                      {"trunk", PLAN_TRUNK},        {"tower", PLAN_TOWER},
                                      {"shop row", PLAN_SHOP},      {"link", PLAN_LINK_CORE},
                                      {"steep ground", PLAN_STEEP}, {"hill hold", PLAN_HOLD_HILL},
                                      {"mountain hold", PLAN_HOLD_MOUNTAIN}};
    for (PlanLegendRow& r : plan_plot_legend()) {
        out.push_back(std::move(r));
    }
    const std::vector<PlanLegendRow> rest = {
        {"quay or landing", QUAY},           {"road", ROAD},
        {"dwarf", plan_race_colour("dwarf")}, {"elf", plan_race_colour("elf")},
        {"faerie", plan_race_colour("faerie")}, {"goblin", plan_race_colour("goblin")},
        {"human", plan_race_colour("human")}, {"orc", plan_race_colour("orc")},
        {"other race", plan_race_colour("")}};
    out.insert(out.end(), rest.begin(), rest.end());
    return out;
}

PlanBox plan_box(const PlanRow& row, const PlanIndex& index) {
    const std::int64_t r = max_ray(row, index.parts(row.id));
    const std::int64_t h = r + 48;
    const std::int64_t ox = 16 * std::int64_t{row.anchor_x} + 8, oy = 16 * std::int64_t{row.anchor_y} + 8;
    PlanBox b;
    b.x0 = ox + row.cx - h;
    b.y0 = oy + row.cy - h;
    b.side = 2 * h;
    if (derive::plan_isqrt(derive::plan_len2(PlanVec{row.cx, row.cy})) <= r) {
        return b;  // the anchor lies inside C +- h
    }
    // P6-08c r5: a moved plan; the square that holds C +- h and the anchor +- 48.
    const std::int64_t x0 = std::min(b.x0, ox - 48), x1 = std::max(b.x0 + b.side, ox + 48);
    const std::int64_t y0 = std::min(b.y0, oy - 48), y1 = std::max(b.y0 + b.side, oy + 48);
    b.side = std::max(x1 - x0, y1 - y0);
    b.x0 = x0 - (b.side - (x1 - x0)) / 2;
    b.y0 = y0 - (b.side - (y1 - y0)) / 2;
    return b;
}

Rgb plan_hold_colour(std::int64_t form) noexcept {
    return form == 1 ? PLAN_HOLD_HILL : (form == 2 ? PLAN_HOLD_MOUNTAIN : PLAN_OUTLINE);
}

std::vector<std::vector<PlanPoint>> plan_steep_rings(const std::vector<PlanPoint>& footprint, PlanPoint c) {
    std::vector<std::vector<PlanPoint>> out;
    for (std::int64_t k = 1; k <= 3; ++k) {
        std::vector<PlanPoint> ring;
        ring.reserve(footprint.size());
        for (const PlanPoint& v : footprint) {
            const std::int64_t du = std::int64_t{v.u} - c.u, dv = std::int64_t{v.v} - c.v;
            ring.push_back(PlanPoint{static_cast<std::int32_t>(c.u + derive::plan_rnd(du * k, 4)),
                                     static_cast<std::int32_t>(c.v + derive::plan_rnd(dv * k, 4))});
        }
        out.push_back(std::move(ring));
    }
    return out;
}

bool plan_governing_plot(int use) noexcept {
    return use == derive::PLOT_SEAT || use == derive::PLOT_OLD_SEAT || use == derive::PLOT_GREAT ||
           use == derive::PLOT_GOV;
}

Rgb plan_ruin_colour(int ruin) noexcept {
    if (ruin == 1 || ruin == 2) {
        return PLAN_RUIN_VIOLENT;
    }
    if (ruin == 3 || ruin == 4) {
        return PLAN_RUIN_BLIGHT;
    }
    return PLAN_RUIN_LEFT;
}

std::vector<PlanPoint> plan_veil_ring(const std::vector<PlanPoint>& footprint, PlanPoint c, std::int64_t dist) {
    std::vector<PlanPoint> out;
    out.reserve(footprint.size());
    for (const PlanPoint& v : footprint) {
        const PlanVec d = PlanVec{v.u, v.v} - PlanVec{c.u, c.v};
        const std::int64_t len = derive::plan_isqrt(derive::plan_len2(d));
        if (len == 0) {
            out.push_back(PlanPoint{static_cast<std::int32_t>(v.u + dist), v.v});
            continue;
        }
        out.push_back(PlanPoint{static_cast<std::int32_t>(v.u + derive::plan_rnd(d.x * dist, len)),
                                static_cast<std::int32_t>(v.v + derive::plan_rnd(d.y * dist, len))});
    }
    return out;
}

std::array<std::uint8_t, 7> plan_font_5x7(char c) noexcept {
    static constexpr std::array<std::array<std::uint8_t, 7>, 26> LETTERS{{
        {0x00, 0x00, 0x0E, 0x01, 0x0F, 0x11, 0x0F},  // a
        {0x10, 0x10, 0x16, 0x19, 0x11, 0x11, 0x1E},  // b
        {0x00, 0x00, 0x0E, 0x10, 0x10, 0x11, 0x0E},  // c
        {0x01, 0x01, 0x0D, 0x13, 0x11, 0x11, 0x0F},  // d
        {0x00, 0x00, 0x0E, 0x11, 0x1F, 0x10, 0x0E},  // e
        {0x06, 0x09, 0x08, 0x1C, 0x08, 0x08, 0x08},  // f
        {0x00, 0x00, 0x0F, 0x11, 0x0F, 0x01, 0x0E},  // g (no descender row: the tail inside)
        {0x10, 0x10, 0x16, 0x19, 0x11, 0x11, 0x11},  // h
        {0x04, 0x00, 0x0C, 0x04, 0x04, 0x04, 0x0E},  // i
        {0x02, 0x00, 0x06, 0x02, 0x02, 0x12, 0x0C},  // j
        {0x10, 0x10, 0x12, 0x14, 0x18, 0x14, 0x12},  // k
        {0x0C, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E},  // l
        {0x00, 0x00, 0x1A, 0x15, 0x15, 0x11, 0x11},  // m
        {0x00, 0x00, 0x16, 0x19, 0x11, 0x11, 0x11},  // n
        {0x00, 0x00, 0x0E, 0x11, 0x11, 0x11, 0x0E},  // o
        {0x00, 0x00, 0x1E, 0x11, 0x1E, 0x10, 0x10},  // p
        {0x00, 0x00, 0x0F, 0x11, 0x0F, 0x01, 0x01},  // q
        {0x00, 0x00, 0x16, 0x19, 0x10, 0x10, 0x10},  // r
        {0x00, 0x00, 0x0F, 0x10, 0x0E, 0x01, 0x1E},  // s
        {0x08, 0x08, 0x1C, 0x08, 0x08, 0x09, 0x06},  // t
        {0x00, 0x00, 0x11, 0x11, 0x11, 0x13, 0x0D},  // u
        {0x00, 0x00, 0x11, 0x11, 0x11, 0x0A, 0x04},  // v
        {0x00, 0x00, 0x11, 0x11, 0x15, 0x15, 0x0A},  // w
        {0x00, 0x00, 0x11, 0x0A, 0x04, 0x0A, 0x11},  // x
        {0x00, 0x00, 0x11, 0x11, 0x0F, 0x01, 0x0E},  // y
        {0x00, 0x00, 0x1F, 0x02, 0x04, 0x08, 0x1F},  // z
    }};
    static constexpr std::array<std::array<std::uint8_t, 7>, 10> DIGITS{{
        {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E},  // 0
        {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},  // 1
        {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F},  // 2
        {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E},  // 3
        {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02},  // 4
        {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},  // 5
        {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E},  // 6
        {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},  // 7
        {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E},  // 8
        {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C},  // 9
    }};
    if (c >= 'a' && c <= 'z') {
        return LETTERS[static_cast<std::size_t>(c - 'a')];
    }
    if (c >= '0' && c <= '9') {
        return DIGITS[static_cast<std::size_t>(c - '0')];
    }
    if (c == '\'') {
        return {0x04, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00};
    }
    if (c == '-') {
        return {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00};
    }
    return {0, 0, 0, 0, 0, 0, 0};
}

namespace {

// The plot legend's label of a plot use ("other plot" for a use with no row).
std::string_view plot_legend_label(int use) noexcept {
    switch (use) {
        case derive::PLOT_SEAT: return "seat plot";
        case derive::PLOT_TEMPLE: return "temple plot";
        case derive::PLOT_GUILD: return "guild house plot";
        case derive::PLOT_ORDER: return "order house plot";
        case derive::PLOT_LIBRARY: return "library plot";
        case derive::PLOT_SQUARE: return "square";
        case derive::PLOT_BURIAL: return "burial ground";
        case derive::PLOT_MARKET: return "market";
        case derive::PLOT_HALL: return "hall";
        case derive::PLOT_INN: return "inn";
        case derive::PLOT_WELL: return "well";
        case derive::PLOT_SMITHY: return "smithy";
        case derive::PLOT_GRANARY: return "granary";
        case derive::PLOT_WAYSHRINE: return "wayshrine";
        case derive::PLOT_SHRINE: return "shrine";
        case derive::PLOT_SANCTUM: return "sanctum";
        case derive::PLOT_HARBOUR: return "harbour house";
        case derive::PLOT_OLD_SEAT: return "old seat";
        case derive::PLOT_MINE: return "mine head";
        case derive::PLOT_CHAPTER: return "chapter house";
        case derive::PLOT_GREAT: return "great building";
        case derive::PLOT_GOV: return "governing house";
        case derive::PLOT_GUILD_HALL: return "guild hall";
        default: return "other plot";
    }
}

bool is_line_row(std::string_view l) noexcept {
    return l == "steep ground" || l == "river" || l == "street" || l == "bridge" || l == "wall" || l == "gate" || l == "access lane" ||
           l == "tunnel" || l == "arc" || l == "gallery" || l == "terrace" || l == "quay or landing" || l == "road";
}

}  // namespace

std::vector<PlanPanelRow> plan_panel_rows(const PlanIndex& index, std::int64_t plan, bool river_drawn,
                                          bool road_drawn) {
    std::vector<std::string> present;
    const auto add = [&present](std::string_view l) {
        if (std::find(present.begin(), present.end(), l) == present.end()) {
            present.emplace_back(l);
        }
    };
    std::vector<std::int64_t> races;  // district races, ascending
    Rgb lot_colour = plan_race_colour("");
    bool lot_seen = false;
    for (const PlanPart& p : index.parts(plan)) {
        switch (p.kind) {
            case derive::PART_FOOTPRINT: add("footprint"); break;
            case derive::PART_SURFACE: add("surface"); break;
            case derive::PART_WALL: add("wall"); break;
            case derive::PART_GATE: add("gate"); break;
            case derive::PART_BRIDGE: add(p.use == derive::STREET_LINK ? "link" : "bridge"); break;
            case derive::PART_QUAY:
            case derive::PART_LANDING: add("quay or landing"); break;
            case derive::PART_STREET:
                add(p.use == derive::STREET_ACCESS
                        ? "access lane"
                        : (p.use == derive::STREET_ARC ? "arc" : (p.use == derive::STREET_LINK ? "link" : "street")));
                break;
            case derive::PART_TUNNEL: add(p.use == derive::TUNNEL_GALLERY ? "gallery" : "tunnel"); break;
            case derive::PART_TERRACE: add("terrace"); break;
            case derive::PART_TRUNK: add("trunk"); break;
            case derive::PART_TOWER: add("tower"); break;
            case derive::PART_LOT_ROW:
                if (index.below_lot(p.plan, p.seq)) {
                    add("lots below");
                } else {
                    add("lot row");
                    if (!lot_seen) {
                        lot_colour = plan_race_colour(index.race_key(p.race));
                        lot_seen = true;
                    }
                }
                if (p.width == 1) {
                    add("shop row");
                }
                break;
            case derive::PART_PLOT:
                add(plot_legend_label(p.use));
                if (index.below(p)) {
                    add("hall below");
                }
                break;
            case derive::PART_DISTRICT:
                if (p.use == derive::DISTRICT_BELOW) {
                    add("below");
                }
                if (std::find(races.begin(), races.end(), p.race) == races.end()) {
                    races.push_back(p.race);
                }
                break;
            default: break;
        }
    }
    if (const PlanRow* row = index.row(plan); row != nullptr && !index.parts(plan).empty()) {  // P6-08c r5
        if (row->sliver == derive::SLIVER_STEEP) {
            add("steep ground");
        }
        if (row->form == 1) {
            add("hill hold");
        } else if (row->form == 2) {
            add("mountain hold");
        }
    }
    if (river_drawn) {
        add("river");
    }
    if (road_drawn) {
        add("road");
    }
    std::vector<PlanPanelRow> out;
    for (const PlanLegendRow& r : plan_legend()) {
        if (std::find(present.begin(), present.end(), r.label) == present.end()) {
            continue;
        }
        PlanPanelRow row{r.label, r.colour, PlanSwatch::fill};
        if (is_line_row(r.label)) {
            row.swatch = PlanSwatch::line;
        } else if (r.label == "hall below" || r.label == "below" || r.label == "lots below") {
            row.swatch = PlanSwatch::below;
        } else if (r.label == "lot row") {
            row.colour = lot_colour;
        } else if (r.label == "guild hall") {
            row.swatch = PlanSwatch::hatch;
        } else if (r.label == "link") {
            row.swatch = PlanSwatch::cased;
        } else if (r.label == "hill hold" || r.label == "mountain hold") {
            row.swatch = PlanSwatch::ring;
        }
        out.push_back(std::move(row));
    }
    std::stable_sort(races.begin(), races.end());
    for (const std::int64_t race : races) {
        const std::string_view key = index.race_key(race);
        out.push_back(PlanPanelRow{std::string(key.empty() ? std::string_view("other") : key) + " quarter",
                                   plan_race_colour(key), PlanSwatch::fill});
    }
    if (const PlanRow* row = index.row(plan); row != nullptr && row->veil > 0) {
        out.push_back(PlanPanelRow{"veil " + db::format_i64(row->veil) + " m", PLAN_VEIL, PlanSwatch::ring});
        out.push_back(
            PlanPanelRow{"welcome " + db::format_i64(row->veil_welcome) + " m", PLAN_VEIL_WELCOME, PlanSwatch::ring});
    }
    if (const PlanRow* row = index.row(plan); row != nullptr && row->decay >= 1) {
        const std::string_view ending = plan_ruin_word(row->ruin);
        out.push_back(PlanPanelRow{ending.empty() ? std::string("ruin") : std::string(ending) + " ruin",
                                   plan_ruin_colour(row->ruin), PlanSwatch::cross});
    }
    return out;
}

namespace {

// The plan drawn on its square canvas (21, P6-08b 8, P6-08d 8.5).
struct Drawn {
    Canvas cv;
    bool river = false, road = false;
    std::int64_t foot_x0 = 0, foot_y0 = 0, foot_x1 = -1, foot_y1 = -1;  // the footprint's pixel box
};

Drawn draw_plan(const PlanIndex& index, std::int64_t plan, std::span<const std::uint8_t> map_rgb,
                const derive::PlanGround& ground, std::uint32_t scale, std::span<const RoadRow> roads, bool veil) {
    const PlanRow* row = index.row(plan);
    if (row == nullptr) {
        throw FatalError("render: no plan " + db::format_i64(plan));
    }
    if (scale < MIN_PLAN_SCALE || scale > MAX_PLAN_SCALE) {
        throw FatalError("render: plan scale outside 1..8");
    }
    Drawn dr;
    const std::int64_t n = index.map_size();
    const PlanBox box = plan_box(*row, index);
    const PlanVec o{16 * std::int64_t{row->anchor_x} + 8, 16 * std::int64_t{row->anchor_y} + 8};
    Canvas& cv = dr.cv;
    cv.scale = scale;
    cv.side = box.side * scale;
    cv.origin = PlanVec{box.x0, box.y0} - o;
    cv.rgb.assign(static_cast<std::size_t>(cv.side * cv.side * 3), 0);
    // background, one metre at a time
    for (std::int64_t my = 0; my < box.side; ++my) {
        for (std::int64_t mx = 0; mx < box.side; ++mx) {
            const std::int64_t x = box.x0 + mx, y = box.y0 + my;
            const std::int64_t cx = std::clamp<std::int64_t>(derive::plan_div(x, 16), 0, n - 1);
            const std::int64_t cy = std::clamp<std::int64_t>(derive::plan_div(y, 16), 0, n - 1);
            const auto at = static_cast<std::size_t>((cy * n + cx) * 3);
            Rgb c{map_rgb[at], map_rgb[at + 1], map_rgb[at + 2]};
            if (!derive::plan_open_water(ground, x, y) && derive::plan_river(ground, x, y)) {
                c = RIVER;
                dr.river = true;
            }
            for (std::int64_t py = my * scale; py < (my + 1) * scale; ++py) {
                for (std::int64_t px = mx * scale; px < (mx + 1) * scale; ++px) {
                    const auto p = static_cast<std::size_t>((py * cv.side + px) * 3);
                    cv.rgb[p] = c.r;
                    cv.rgb[p + 1] = c.g;
                    cv.rgb[p + 2] = c.b;
                }
            }
        }
    }
    const std::span<const PlanPart> parts = index.parts(plan);
    // 21 (L-P12, L-P18): roads in force at Y_s across the whole box, under the plan's fills.
    {
        const auto cell_centre = [n, o](std::int32_t cell) {
            return PlanVec{16 * (cell % n) + 8, 16 * (cell / n) + 8} - o;
        };
        const auto open = [&ground](std::int32_t cell) {
            const std::uint8_t w = ground.water[static_cast<std::size_t>(cell)];
            return w == 2U || w == 3U;
        };
        const std::int64_t bx0 = box.x0, by0 = box.y0, bx1 = box.x0 + box.side - 1, by1 = box.y0 + box.side - 1;
        for (const RoadRow& r : roads) {
            if (r.kind < 1 || r.kind > 3 || r.built_year > row->year || (r.ended_year && *r.ended_year <= row->year)) {
                continue;
            }
            const bool in_box = std::any_of(r.cells.begin(), r.cells.end(), [&](std::int32_t cell) {
                const std::int64_t x = 16 * (cell % n) + 8, y = 16 * (cell / n) + 8;
                return x >= bx0 && x <= bx1 && y >= by0 && y <= by1;
            });
            if (!in_box) {
                continue;
            }
            dr.road = true;
            const std::int64_t width = r.width >= 2 ? 4 : 2;
            const std::int64_t rad = std::max<std::int64_t>(1, width * scale / 2);
            for (std::size_t i = 0; i + 1 < r.cells.size(); ++i) {
                if (open(r.cells[i]) || open(r.cells[i + 1])) {
                    continue;
                }
                const std::vector<PlanVec> seg{cell_centre(r.cells[i]), cell_centre(r.cells[i + 1])};
                for (const PlanVec q : samples_of(seg)) {
                    const std::int64_t qx = (q.x - cv.origin.x) * scale + scale / 2;
                    const std::int64_t qy = (q.y - cv.origin.y) * scale + scale / 2;
                    for (std::int64_t py = qy - rad; py <= qy + rad; ++py) {
                        for (std::int64_t px = qx - rad; px <= qx + rad; ++px) {
                            if ((px - qx) * (px - qx) + (py - qy) * (py - qy) > rad * rad || px < 0 || py < 0 ||
                                px >= cv.side || py >= cv.side) {
                                continue;
                            }
                            const auto at = static_cast<std::size_t>((py * cv.side + px) * 3);
                            cv.rgb[at] = ROAD.r;
                            cv.rgb[at + 1] = ROAD.g;
                            cv.rgb[at + 2] = ROAD.b;
                        }
                    }
                }
            }
        }
    }
    // P6-08b 8: the parts in drawing order, ruins by decay (8.3, 8.5 (a)).
    const PlanDecayStyle st = plan_decay_style(row->decay);
    const std::int64_t s64 = scale;
    const auto pass = [&](int kind, const auto& fn) {
        for (const PlanPart& p : parts) {
            if (p.kind == kind) {
                fn(p);
            }
        }
    };
    const auto closed = [](std::vector<PlanVec> v) {
        if (!v.empty()) {
            v.push_back(v.front());
        }
        return v;
    };
    const auto every = [](std::int64_t) { return true; };
    const auto dashed = [](std::int64_t i) { return derive::plan_mod(i / 3, 2) == 0; };
    // P6-08d: thin strokes grow a little with the scale (1 px at scale 1 and 2, 2 px from 3).
    const std::int64_t thin = s64 >= 3 ? 2 : 1;
    std::vector<PlanVec> surface;
    pass(derive::PART_SURFACE, [&](const PlanPart& p) { surface = to_vecs(p.points); });
    pass(derive::PART_FOOTPRINT, [&](const PlanPart& p) {
        cv.fill(to_vecs(p.points), FOOTPRINT, 3, false);
        for (const PlanPoint& v : p.points) {
            const std::int64_t px = (v.u - cv.origin.x) * s64, py = (v.v - cv.origin.y) * s64;
            if (dr.foot_x1 < dr.foot_x0) {
                dr.foot_x0 = dr.foot_x1 = px;
                dr.foot_y0 = dr.foot_y1 = py;
            }
            dr.foot_x0 = std::min(dr.foot_x0, px);
            dr.foot_x1 = std::max(dr.foot_x1, px);
            dr.foot_y0 = std::min(dr.foot_y0, py);
            dr.foot_y1 = std::max(dr.foot_y1, py);
        }
    });
    // P6-08c r5: a hill or mountain hold's footprint edge; a steep plan's contour rings.
    pass(derive::PART_FOOTPRINT, [&](const PlanPart& p) {
        if (row->form == 1 || row->form == 2) {
            cv.stroke(closed(to_vecs(p.points)), 2, plan_hold_colour(row->form), PLAN_HOLD_EDGE16, every);
        }
        if (row->sliver == derive::SLIVER_STEEP) {
            for (const std::vector<PlanPoint>& ring : plan_steep_rings(p.points, PlanPoint{row->cx, row->cy})) {
                cv.stroke(closed(to_vecs(ring)), thin, PLAN_STEEP, PLAN_STEEP_ALPHA16,
                          [](std::int64_t i) { return derive::plan_mod(i, 6) < 4; });
            }
        }
    });
    pass(derive::PART_SURFACE, [&](const PlanPart& p) { cv.fill(to_vecs(p.points), SURFACE, 6, false); });
    pass(derive::PART_DISTRICT, [&](const PlanPart& p) {
        const std::vector<PlanVec> poly = to_vecs(p.points);
        if (p.use == derive::DISTRICT_BELOW) {  // 8.1; P6-08d: a faint tone under the dashed outline
            if (st.fill16 > 0) {
                cv.fill(poly, PLAN_BELOW_TONE, 3 * st.fill16 / 16, false);
            }
            cv.stroke(closed(poly), 1, PLAN_BELOW, 16, dashed);
            return;
        }
        const Rgb colour = plan_race_colour(index.race_key(p.race));
        if (p.use == derive::DISTRICT_WARREN) {
            if (!surface.empty()) {
                cv.hatch_within(poly, surface);
            }
            cv.stroke(closed(poly), 1, PLAN_WARREN, 16, every);
            return;
        }
        if (st.fill16 > 0) {
            cv.fill(poly, colour, 5 * st.fill16 / 16, false);
        } else {
            cv.stroke(closed(poly), 1, colour, 16, every);
        }
    });
    pass(derive::PART_TERRACE, [&](const PlanPart& p) {  // P6-08c: dash 6 on 2
        cv.stroke(to_vecs(p.points), thin, PLAN_TERRACE, 16, [](std::int64_t i) { return derive::plan_mod(i, 8) < 6; });
    });
    pass(derive::PART_LOT_ROW, [&](const PlanPart& p) {
        const std::vector<PlanVec> poly = to_vecs(p.points);
        const std::vector<std::array<PlanPoint, 4>> lots = lot_quads(p);
        if (index.below_lot(p.plan, static_cast<int>(p.seq))) {  // P6-08c: a below lot row; P6-08d: a light tone
            if (st.fill16 > 0) {
                cv.fill(poly, PLAN_BELOW_TONE, PLAN_BELOW_FILL16 * st.fill16 / 16, false);
            }
            cv.stroke(closed(poly), 1, p.width == 1 ? PLAN_SHOP : PLAN_BELOW, st.lot_outline16, dashed);
            for (std::size_t i = 1; i < lots.size(); ++i) {
                cv.stroke({PlanVec{lots[i][0].u, lots[i][0].v}, PlanVec{lots[i][3].u, lots[i][3].v}}, 1, PLAN_BELOW,
                          st.lot_outline16, dashed);
            }
            return;
        }
        const Rgb colour = plan_race_colour(index.race_key(p.race));
        if (st.fill16 > 0) {
            cv.fill(poly, colour, PLAN_LOT_FILL16 * st.fill16 / 16, false);
        }
        cv.stroke(closed(poly), 1, PLAN_LOT_OUTLINE, st.lot_outline16, every);
        for (std::size_t i = 1; i < lots.size(); ++i) {  // dividers
            cv.stroke({PlanVec{lots[i][0].u, lots[i][0].v}, PlanVec{lots[i][3].u, lots[i][3].v}}, 1, PLAN_LOT_OUTLINE,
                      st.lot_outline16, every);
        }
        if (p.width == 1 && p.points.size() >= 4U) {
            // r4 8.1: a shop row's outline 2 px; P6-08d: and a stripe along its
            // front (points 0 to 1, the street side), 2 m deep.
            cv.stroke(closed(poly), 2, PLAN_SHOP, st.lot_outline16, every);
            cv.line({PlanVec{p.points[0].u, p.points[0].v}, PlanVec{p.points[1].u, p.points[1].v}}, 2, PLAN_SHOP,
                    st.lot_outline16, every);
        }
    });
    pass(derive::PART_STREET, [&](const PlanPart& p) {
        if (p.use == derive::STREET_LINK) {  // P6-08c r5: a track leading in, in the road's brown and width
            const std::vector<PlanVec> pts = to_vecs(p.points);
            const std::int64_t a = st.streets ? st.street16 : 8;
            if (st.street_dotted || !st.streets) {
                cv.line(pts, PLAN_LINK_WIDTH_M, PLAN_LINK_CORE, a, dashed);
            } else {
                cv.line(pts, PLAN_LINK_WIDTH_M, PLAN_LINK_CORE, a, every);
                cv.line(pts, PLAN_LINK_DASH_M, PLAN_LINK_DASH, PLAN_LINK_DASH16 * a / 16, plan_link_dash);
            }
            return;
        }
        if (!st.streets) {
            return;
        }
        const Rgb colour = p.use == derive::STREET_ACCESS ? PLAN_ACCESS : STREET;
        const std::vector<PlanVec> pts = to_vecs(p.points);
        if (p.use == derive::STREET_ARC) {
            // P6-08d: a warren arc reads stronger: a dark casing 1 m wider on each side.
            if (st.street_dotted) {
                cv.line(pts, p.width + 2, PLAN_WALL, st.street16 / 2, dashed);
            } else {
                cv.line(pts, p.width + 2, PLAN_WALL, st.street16 / 2, every);
            }
        }
        if (st.street_dotted) {
            cv.line(pts, p.width, colour, st.street16, dashed);
        } else {
            cv.line(pts, p.width, colour, st.street16, every);
        }
    });
    pass(derive::PART_BRIDGE, [&](const PlanPart& p) {
        if (p.use == derive::STREET_LINK) {  // P6-08c r5: the link's bridge, a road bridge of P6-03
            cv.line(to_vecs(p.points), PLAN_LINK_WIDTH_M + 2, PLAN_LINK_BRIDGE_CASE, 16, every);
            cv.line(to_vecs(p.points), PLAN_LINK_WIDTH_M, PLAN_LINK_CORE, 16, every);
            return;
        }
        cv.line(to_vecs(p.points), p.width, BRIDGE, 16, every);
    });
    pass(derive::PART_WALL, [&](const PlanPart& p) {
        const std::int64_t mod = st.wall_mod, keep = st.wall_keep_lt;
        cv.line(to_vecs(p.points), p.width, WALL, 16,
                [mod, keep](std::int64_t i) { return derive::plan_mod(i / 6, mod) < keep; });
    });
    pass(derive::PART_GATE, [&](const PlanPart& p) { cv.line(to_vecs(p.points), 3, GATE, 16, every); });
    pass(derive::PART_TOWER, [&](const PlanPart& p) {  // P6-08c 10.5; P6-08d: a gate tower edged in the gate colour
        const std::vector<PlanVec> poly = to_vecs(p.points);
        const std::int64_t a = row->decay >= 3 ? 8 : 16;
        cv.fill(poly, PLAN_TOWER, a, false);
        if (p.use == 2) {
            cv.stroke(closed(poly), 1, GATE, a, every);
        }
    });
    // Plots: ordinary ones first, then the governing plots, so that the seat,
    // old seat, great building and governing house lie on top (P6-08d).
    for (const bool governing : {false, true}) {
        pass(derive::PART_PLOT, [&](const PlanPart& p) {
            if (plan_governing_plot(p.use) != governing) {
                return;
            }
            const std::vector<PlanVec> poly = to_vecs(p.points);
            const Rgb colour = plan_plot_colour(p.use);
            if (index.below(p)) {  // 8.1; P6-08d: a light tone of its colour under the 2 px outline
                if (st.plots_filled) {
                    cv.fill(poly, plan_below_tint(colour), PLAN_BELOW_FILL16 * st.plot16 / 16, false);
                }
                cv.stroke(closed(poly), 2, colour, st.plot16, dashed);
                return;
            }
            if (st.plots_filled) {  // P6-08d: a guild hall hatched, so that it stands apart from the other ochres
                cv.fill(poly, colour, st.plot16, p.use == derive::PLOT_GUILD_HALL);
            }
            if (governing) {
                cv.stroke(closed(poly), 2, PLAN_GOVERNING_EDGE, st.plots_filled ? st.plot16 : 8, every);
            } else if (st.plot_outline) {
                cv.stroke(closed(poly), 1, colour, st.plots_filled ? 16 : st.plot16, every);
            }
        });
    }
    // 8.5 (c): tunnels and galleries thin, dashed, whatever their width.
    pass(derive::PART_TUNNEL, [&](const PlanPart& p) { cv.stroke(to_vecs(p.points), thin, PLAN_TUNNEL, 16, dashed); });
    pass(derive::PART_TRUNK, [&](const PlanPart& p) {  // P6-08c: a disc of the trunk's width at each point
        for (const PlanPoint& q : p.points) {
            std::vector<PlanVec> disc;
            for (std::int64_t k = 0; k < 16; ++k) {
                disc.push_back(PlanVec{q.u, q.v} + derive::plan_off(std::max<std::int64_t>(1, p.width / 2), k));
            }
            cv.fill(disc, PLAN_TRUNK, st.plot16, false);
        }
    });
    pass(derive::PART_QUAY, [&](const PlanPart& p) { cv.line(to_vecs(p.points), 3, QUAY, 16, every); });
    pass(derive::PART_LANDING, [&](const PlanPart& p) { cv.line(to_vecs(p.points), 3, QUAY, 16, every); });
    // P6-08c 11: the two veil rings (the veil solid, the welcome distance dashed).
    if (veil && row->veil > 0) {
        pass(derive::PART_FOOTPRINT, [&](const PlanPart& p) {
            const PlanPoint c{row->cx, row->cy};
            std::vector<PlanVec> inner = to_vecs(plan_veil_ring(p.points, c, row->veil));
            std::vector<PlanVec> outer = to_vecs(plan_veil_ring(p.points, c, row->veil_welcome));
            cv.stroke(closed(std::move(inner)), thin, PLAN_VEIL, 12, every);
            cv.stroke(closed(std::move(outer)), thin, PLAN_VEIL_WELCOME, 12,
                      [](std::int64_t i) { return derive::plan_mod(i / 4, 2) == 0; });
        });
    }
    // 8.5 (b): the ruin mark, a cross at C (arms and line grow with the scale, P6-08d).
    if (row->decay >= 1 && !parts.empty()) {
        const Rgb c = plan_ruin_colour(row->ruin);
        const std::int64_t xc = (row->cx - cv.origin.x) * s64 + s64 / 2, yc = (row->cy - cv.origin.y) * s64 + s64 / 2;
        const std::int64_t arm = 6 * std::max<std::int64_t>(1, s64 / 2), rad = std::max<std::int64_t>(1, s64 / 2);
        for (std::int64_t t = -arm; t <= arm; ++t) {
            for (const std::int64_t sy : {std::int64_t{1}, std::int64_t{-1}}) {
                const std::int64_t x = xc + t, y = yc + sy * t;
                for (std::int64_t dy = -rad; dy <= rad; ++dy) {
                    for (std::int64_t dx = -rad; dx <= rad; ++dx) {
                        if (dx * dx + dy * dy <= rad * rad) {
                            cv.blend(x + dx, y + dy, c, 16);
                        }
                    }
                }
            }
        }
    }
    return dr;
}

}  // namespace

std::vector<std::uint8_t> render_plan(const PlanIndex& index, std::int64_t plan, std::span<const std::uint8_t> map_rgb,
                                      const derive::PlanGround& ground, std::uint32_t scale) {
    return render_plan(index, plan, map_rgb, ground, scale, {});
}

std::vector<std::uint8_t> render_plan(const PlanIndex& index, std::int64_t plan, std::span<const std::uint8_t> map_rgb,
                                      const derive::PlanGround& ground, std::uint32_t scale,
                                      std::span<const RoadRow> roads) {
    return std::move(draw_plan(index, plan, map_rgb, ground, scale, roads, true).cv.rgb);
}

PlanPicture render_plan_picture(const PlanIndex& index, std::int64_t plan, std::span<const std::uint8_t> map_rgb,
                                const derive::PlanGround& ground, std::uint32_t scale, std::span<const RoadRow> roads,
                                const PlanPictureOptions& options) {
    Drawn dr = draw_plan(index, plan, map_rgb, ground, scale, roads, options.veil);
    PlanPicture pic;
    const auto side = static_cast<std::uint32_t>(dr.cv.side);
    pic.width = side;
    pic.height = side;
    if (!options.legend) {
        pic.rgb = std::move(dr.cv.rgb);
        return pic;
    }
    const std::vector<PlanPanelRow> rows = plan_panel_rows(index, plan, dr.river, dr.road);
    if (rows.empty()) {
        pic.rgb = std::move(dr.cv.rgb);
        return pic;
    }
    // 8.5 (d) layout in units of f pixels (P6-08d: f = 2 from scale 3, so the
    // panel stays readable on the larger pictures).
    const std::int64_t f = scale >= 3U ? 2 : 1;
    std::size_t longest = 0;
    for (const PlanPanelRow& r : rows) {
        longest = std::max(longest, r.label.size());
    }
    const std::int64_t pw = f * (20 + 6 * static_cast<std::int64_t>(longest));
    const std::int64_t ph = f * (6 + 10 * static_cast<std::int64_t>(rows.size()));
    const std::int64_t s = dr.cv.side;
    // The panel goes on a strip on the right when it does not fit, or when it
    // would cover the footprint's box (P6-08d).
    const bool covers = dr.foot_x1 >= dr.foot_x0 && 2 + pw > dr.foot_x0 && 2 + ph > dr.foot_y0;
    const bool strip = pw > s / 2 || ph > s - 4 || covers;
    const std::int64_t w = strip ? s + pw + 4 : s;
    const std::int64_t h = std::max(s, ph + 4);
    constexpr Rgb PAPER{250, 248, 240}, INK{30, 30, 30};
    std::vector<std::uint8_t> out(static_cast<std::size_t>(w * h * 3), 0);
    for (std::int64_t y = 0; y < h; ++y) {
        for (std::int64_t x = 0; x < w; ++x) {
            const auto at = static_cast<std::size_t>((y * w + x) * 3);
            if (x < s && y < s) {
                const auto from = static_cast<std::size_t>((y * s + x) * 3);
                out[at] = dr.cv.rgb[from];
                out[at + 1] = dr.cv.rgb[from + 1];
                out[at + 2] = dr.cv.rgb[from + 2];
            } else {
                out[at] = PAPER.r;
                out[at + 1] = PAPER.g;
                out[at + 2] = PAPER.b;
            }
        }
    }
    const auto put = [&](std::int64_t x, std::int64_t y, Rgb c, std::int64_t a) {
        if (x < 0 || y < 0 || x >= w || y >= h) {
            return;
        }
        const auto at = static_cast<std::size_t>((y * w + x) * 3);
        const auto mix = [a](std::uint8_t bg, std::uint8_t fg) {
            return static_cast<std::uint8_t>((std::int64_t{bg} * (16 - a) + std::int64_t{fg} * a) / 16);
        };
        out[at] = mix(out[at], c.r);
        out[at + 1] = mix(out[at + 1], c.g);
        out[at + 2] = mix(out[at + 2], c.b);
    };
    const auto rect = [&](std::int64_t x0, std::int64_t y0, std::int64_t rw, std::int64_t rh, Rgb c, std::int64_t a) {
        for (std::int64_t y = y0; y < y0 + rh; ++y) {
            for (std::int64_t x = x0; x < x0 + rw; ++x) {
                put(x, y, c, a);
            }
        }
    };
    const auto frame = [&](std::int64_t x0, std::int64_t y0, std::int64_t rw, std::int64_t rh, std::int64_t t, Rgb c) {
        rect(x0, y0, rw, t, c, 16);
        rect(x0, y0 + rh - t, rw, t, c, 16);
        rect(x0, y0, t, rh, c, 16);
        rect(x0 + rw - t, y0, t, rh, c, 16);
    };
    const std::int64_t px0 = strip ? s + 2 : 2, py0 = 2;
    rect(px0, py0, pw, ph, PAPER, 13);
    frame(px0, py0, pw, ph, 1, PLAN_LOT_OUTLINE);
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const PlanPanelRow& r = rows[i];
        const std::int64_t sx = px0 + 5 * f, sy = py0 + (5 + 10 * static_cast<std::int64_t>(i)) * f;
        const std::int64_t box = 8 * f;
        switch (r.swatch) {
            case PlanSwatch::fill:
                rect(sx, sy, box, box, r.colour, 16);
                frame(sx, sy, box, box, 1, PLAN_LOT_OUTLINE);
                break;
            case PlanSwatch::line: rect(sx, sy + 3 * f, box, 2 * f, r.colour, 16); break;
            case PlanSwatch::below:
                rect(sx, sy, box, box, PLAN_BELOW_TONE, PLAN_BELOW_FILL16);
                frame(sx, sy, box, box, f, r.colour);
                break;
            case PlanSwatch::ring: frame(sx, sy, box, box, f, r.colour); break;
            case PlanSwatch::hatch:
                rect(sx, sy, box, box, r.colour, 16);
                for (std::int64_t y = 0; y < box; ++y) {
                    for (std::int64_t x = 0; x < box; ++x) {
                        if (derive::plan_mod(x + y, 4) == 0) {
                            put(sx + x, sy + y, Rgb{40, 40, 40}, 8);
                        }
                    }
                }
                frame(sx, sy, box, box, 1, PLAN_LOT_OUTLINE);
                break;
            case PlanSwatch::cased:
                rect(sx, sy + 3 * f, box, 2 * f, PLAN_LINK_CORE, 16);
                for (std::int64_t x = 0; x + 2 * f <= box; x += 6 * f) {
                    rect(sx + x, sy + 3 * f + f / 2, 2 * f, f > 1 ? f : 1, PLAN_LINK_DASH, PLAN_LINK_DASH16);
                }
                break;
            case PlanSwatch::cross:
                for (std::int64_t t = 0; t < box; ++t) {
                    rect(sx + t, sy + t, f, f, r.colour, 16);
                    rect(sx + box - 1 - t, sy + t, f, f, r.colour, 16);
                }
                break;
        }
        const std::int64_t tx = px0 + 16 * f, ty = sy;
        for (std::size_t k = 0; k < r.label.size(); ++k) {
            const std::array<std::uint8_t, 7> g = plan_font_5x7(r.label[k]);
            for (std::int64_t gy = 0; gy < 7; ++gy) {
                for (std::int64_t gx = 0; gx < 5; ++gx) {
                    if (((g[static_cast<std::size_t>(gy)] >> (4 - gx)) & 1U) != 0U) {
                        rect(tx + (6 * static_cast<std::int64_t>(k) + gx) * f, ty + gy * f, f, f, INK, 16);
                    }
                }
            }
        }
    }
    pic.rgb = std::move(out);
    pic.width = static_cast<std::uint32_t>(w);
    pic.height = static_cast<std::uint32_t>(h);
    return pic;
}

void draw_plan_outlines(std::vector<std::uint8_t>& rgb, std::uint32_t width, std::uint32_t height,
                        std::uint32_t scale, const PlanIndex& index) {
    // width and height are the map's in cells (like draw_land_marks); the
    // image is (width x scale) x (height x scale) pixels (P6-08d: at a scale
    // above 1 the outlines were drawn with the cell width as the row stride).
    const std::int64_t w = std::int64_t{width} * scale, h = std::int64_t{height} * scale;
    const auto put = [&](std::int64_t x, std::int64_t y) {
        if (x < 0 || y < 0 || x >= w || y >= h) {
            return;
        }
        const auto at = static_cast<std::size_t>((y * w + x) * 3);
        rgb[at] = OUTLINE.r;
        rgb[at + 1] = OUTLINE.g;
        rgb[at + 2] = OUTLINE.b;
    };
    for (const PlanRow& row : index.rows()) {
        const PlanVec o{16 * std::int64_t{row.anchor_x} + 8, 16 * std::int64_t{row.anchor_y} + 8};
        for (const PlanPart& p : index.parts(row.id)) {
            if (p.kind != derive::PART_FOOTPRINT) {
                continue;
            }
            const std::size_t m = p.points.size();
            for (std::size_t k = 0; k < m; ++k) {
                const PlanVec a = o + PlanVec{p.points[k].u, p.points[k].v};
                const PlanVec b = o + PlanVec{p.points[(k + 1) % m].u, p.points[(k + 1) % m].v};
                // pixel = metres * scale div 16
                std::int64_t x0 = derive::plan_div(a.x * scale, 16), y0 = derive::plan_div(a.y * scale, 16);
                const std::int64_t x1 = derive::plan_div(b.x * scale, 16), y1 = derive::plan_div(b.y * scale, 16);
                const std::int64_t dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = -(y1 > y0 ? y1 - y0 : y0 - y1);
                const std::int64_t sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
                std::int64_t err = dx + dy;
                while (true) {
                    put(x0, y0);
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
        }
    }
}

}  // namespace worldgen::inspect
