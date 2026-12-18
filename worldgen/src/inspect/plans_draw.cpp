// P6-08 21: the picture of one plan and the footprint outlines over the map.
// Integer only.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/plans.hpp"
#include "worldgen/inspect/plan_index.hpp"

namespace worldgen::inspect {

namespace {

using derive::PlanVec;

constexpr Rgb FOOTPRINT{230, 220, 190}, SURFACE{200, 180, 140}, RIVER{40, 90, 170}, STREET{90, 70, 50},
    BRIDGE{60, 60, 60}, WALL{40, 35, 30}, GATE{230, 200, 60}, PLOT{110, 60, 40}, SQUARE{210, 200, 170},
    BURIAL{90, 90, 100}, QUAY{120, 90, 60}, OUTLINE{60, 50, 40}, ROAD{130, 100, 70};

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
    void line(const std::vector<PlanVec>& points, std::int64_t width, Rgb c, std::int64_t a) {
        const std::int64_t r = std::max<std::int64_t>(1, width * scale / 2);
        if (stamp.empty()) {
            stamp.assign(static_cast<std::size_t>(side * side), 0);
        }
        ++line_id;
        for (const PlanVec q : samples_of(points)) {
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

std::vector<PlanLegendRow> plan_legend() {
    return {{"footprint", FOOTPRINT}, {"surface", SURFACE},     {"river", RIVER},
            {"street", STREET},       {"bridge", BRIDGE},       {"wall", WALL},
            {"gate", GATE},           {"plot", PLOT},           {"square", SQUARE},
            {"burial ground", BURIAL}, {"quay or landing", QUAY}, {"road", ROAD}, {"dwarf", plan_race_colour("dwarf")},
            {"elf", plan_race_colour("elf")}, {"faerie", plan_race_colour("faerie")},
            {"goblin", plan_race_colour("goblin")}, {"human", plan_race_colour("human")},
            {"orc", plan_race_colour("orc")}, {"other race", plan_race_colour("")}};
}

PlanBox plan_box(const PlanRow& row, const PlanIndex& index) {
    const std::int64_t h = max_ray(row, index.parts(row.id)) + 48;
    PlanBox b;
    b.x0 = 16 * std::int64_t{row.anchor_x} + 8 + row.cx - h;
    b.y0 = 16 * std::int64_t{row.anchor_y} + 8 + row.cy - h;
    b.side = 2 * h;
    return b;
}

std::vector<std::uint8_t> render_plan(const PlanIndex& index, std::int64_t plan, std::span<const std::uint8_t> map_rgb,
                                      const derive::PlanGround& ground, std::uint32_t scale) {
    return render_plan(index, plan, map_rgb, ground, scale, {});
}

std::vector<std::uint8_t> render_plan(const PlanIndex& index, std::int64_t plan, std::span<const std::uint8_t> map_rgb,
                                      const derive::PlanGround& ground, std::uint32_t scale,
                                      std::span<const RoadRow> roads) {
    const PlanRow* row = index.row(plan);
    if (row == nullptr) {
        throw FatalError("render: no plan " + db::format_i64(plan));
    }
    if (scale < MIN_PLAN_SCALE || scale > MAX_PLAN_SCALE) {
        throw FatalError("render: plan scale outside 1..8");
    }
    const std::int64_t n = index.map_size();
    const PlanBox box = plan_box(*row, index);
    const PlanVec o{16 * std::int64_t{row->anchor_x} + 8, 16 * std::int64_t{row->anchor_y} + 8};
    Canvas cv;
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
    // 21 (L-P12): roads in force at Y_s, outside the footprint only.
    {
        const PlanPart* fp = nullptr;
        for (const PlanPart& p : parts) {
            if (p.kind == derive::PART_FOOTPRINT) {
                fp = &p;
                break;
            }
        }
        const std::vector<PlanVec> foot = fp != nullptr ? to_vecs(fp->points) : std::vector<PlanVec>{};
        const PlanVec c{row->cx, row->cy};
        const auto in_foot = [&foot, c](PlanVec p) {
            if (foot.size() != 16U) {
                return false;
            }
            const auto sg = [](std::int64_t a) { return a > 0 ? 1 : (a < 0 ? -1 : 0); };
            for (std::size_t k = 0; k < 16; ++k) {
                const PlanVec a = foot[k], b = foot[(k + 1) % 16];
                const std::int64_t a2 = derive::plan_cross(a - c, b - c);
                if (a2 == 0) {
                    continue;
                }
                const int s = sg(a2);
                const int s1 = sg(derive::plan_cross(a - c, p - c));
                const int s2 = sg(derive::plan_cross(b - a, p - a));
                const int s3 = sg(derive::plan_cross(c - b, p - b));
                if ((s1 == 0 || s1 == s) && (s2 == 0 || s2 == s) && (s3 == 0 || s3 == s)) {
                    return true;
                }
            }
            return false;
        };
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
                                px >= cv.side || py >= cv.side || in_foot(cv.plan_of(px, py))) {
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
    const std::int64_t strong = row->decay >= 2 ? 10 : 16;
    const auto pass = [&](int kind, const auto& fn) {
        for (const PlanPart& p : parts) {
            if (p.kind == kind) {
                fn(p);
            }
        }
    };
    pass(derive::PART_FOOTPRINT, [&](const PlanPart& p) { cv.fill(to_vecs(p.points), FOOTPRINT, 3, false); });
    pass(derive::PART_SURFACE, [&](const PlanPart& p) { cv.fill(to_vecs(p.points), SURFACE, 6, false); });
    pass(derive::PART_DISTRICT, [&](const PlanPart& p) {
        cv.fill(to_vecs(p.points), plan_race_colour(index.race_key(p.race)), 5,
                p.use == derive::DISTRICT_BELOW || p.use == derive::DISTRICT_WARREN);
    });
    pass(derive::PART_STREET, [&](const PlanPart& p) { cv.line(to_vecs(p.points), p.width, STREET, 16); });
    pass(derive::PART_BRIDGE, [&](const PlanPart& p) { cv.line(to_vecs(p.points), p.width, BRIDGE, 16); });
    pass(derive::PART_WALL, [&](const PlanPart& p) { cv.line(to_vecs(p.points), p.width, WALL, strong); });
    pass(derive::PART_GATE, [&](const PlanPart& p) { cv.line(to_vecs(p.points), 3, GATE, 16); });
    pass(derive::PART_PLOT, [&](const PlanPart& p) {
        const Rgb c = p.use == derive::PLOT_SQUARE ? SQUARE : (p.use == derive::PLOT_BURIAL ? BURIAL : PLOT);
        cv.fill(to_vecs(p.points), c, strong, false);
    });
    pass(derive::PART_QUAY, [&](const PlanPart& p) { cv.line(to_vecs(p.points), 3, QUAY, 16); });
    pass(derive::PART_LANDING, [&](const PlanPart& p) { cv.line(to_vecs(p.points), 3, QUAY, 16); });
    return cv.rgb;
}

void draw_plan_outlines(std::vector<std::uint8_t>& rgb, std::uint32_t width, std::uint32_t height,
                        std::uint32_t scale, const PlanIndex& index) {
    const auto put = [&](std::int64_t x, std::int64_t y) {
        if (x < 0 || y < 0 || x >= std::int64_t{width} || y >= std::int64_t{height}) {
            return;
        }
        const auto at = static_cast<std::size_t>((y * std::int64_t{width} + x) * 3);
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
