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
            {"chapter house", PLAN_PLOT_CHAPTER},  {"great building", PLAN_PLOT_GREAT}};
}

std::vector<PlanLegendRow> plan_legend() {
    std::vector<PlanLegendRow> out = {{"footprint", FOOTPRINT}, {"surface", SURFACE}, {"river", RIVER},
                                      {"street", STREET},       {"bridge", BRIDGE},   {"wall", WALL},
                                      {"gate", GATE},           {"lot row", PLAN_LOT_OUTLINE},
                                      {"access lane", PLAN_ACCESS}, {"tunnel", PLAN_TUNNEL},
                                      {"hall below", PLAN_TUNNEL},  {"below", PLAN_BELOW},
                                      {"arc", STREET},              {"gallery", PLAN_TUNNEL},
                                      {"lots below", PLAN_BELOW},   {"terrace", PLAN_TERRACE},
                                      {"trunk", PLAN_TRUNK},        {"tower", PLAN_TOWER}};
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
    // P6-08b 8: the parts in drawing order, ruins by decay (8.3).
    const PlanDecayStyle st = plan_decay_style(row->decay);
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
    std::vector<PlanVec> surface;
    pass(derive::PART_SURFACE, [&](const PlanPart& p) { surface = to_vecs(p.points); });
    pass(derive::PART_FOOTPRINT, [&](const PlanPart& p) { cv.fill(to_vecs(p.points), FOOTPRINT, 3, false); });
    pass(derive::PART_SURFACE, [&](const PlanPart& p) { cv.fill(to_vecs(p.points), SURFACE, 6, false); });
    pass(derive::PART_DISTRICT, [&](const PlanPart& p) {
        const std::vector<PlanVec> poly = to_vecs(p.points);
        if (p.use == derive::DISTRICT_BELOW) {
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
    pass(derive::PART_TERRACE, [&](const PlanPart& p) {  // P6-08c: 1 px, dash 6 on 2
        cv.line(to_vecs(p.points), 1, PLAN_TERRACE, 16, [](std::int64_t i) { return derive::plan_mod(i, 8) < 6; });
    });
    pass(derive::PART_LOT_ROW, [&](const PlanPart& p) {
        const std::vector<PlanVec> poly = to_vecs(p.points);
        if (index.below_lot(p.plan, static_cast<int>(p.seq))) {  // P6-08c: a below lot row, dashed outline
            cv.stroke(closed(poly), 1, PLAN_BELOW, st.lot_outline16, dashed);
            return;
        }
        const Rgb colour = plan_race_colour(index.race_key(p.race));
        if (st.fill16 > 0) {
            cv.fill(poly, colour, PLAN_LOT_FILL16 * st.fill16 / 16, false);
        }
        cv.stroke(closed(poly), 1, PLAN_LOT_OUTLINE, st.lot_outline16, every);
        const std::vector<std::array<PlanPoint, 4>> lots = lot_quads(p);
        for (std::size_t i = 1; i < lots.size(); ++i) {  // dividers
            cv.stroke({PlanVec{lots[i][0].u, lots[i][0].v}, PlanVec{lots[i][3].u, lots[i][3].v}}, 1, PLAN_LOT_OUTLINE,
                      st.lot_outline16, every);
        }
    });
    pass(derive::PART_STREET, [&](const PlanPart& p) {
        if (!st.streets) {
            return;
        }
        const Rgb colour = p.use == derive::STREET_ACCESS ? PLAN_ACCESS : STREET;
        if (st.street_dotted) {
            cv.line(to_vecs(p.points), p.width, colour, st.street16, dashed);
        } else {
            cv.line(to_vecs(p.points), p.width, colour, st.street16, every);
        }
    });
    pass(derive::PART_BRIDGE, [&](const PlanPart& p) { cv.line(to_vecs(p.points), p.width, BRIDGE, 16, every); });
    pass(derive::PART_WALL, [&](const PlanPart& p) {
        const std::int64_t mod = st.wall_mod, keep = st.wall_keep_lt;
        cv.line(to_vecs(p.points), p.width, WALL, 16,
                [mod, keep](std::int64_t i) { return derive::plan_mod(i / 6, mod) < keep; });
    });
    pass(derive::PART_GATE, [&](const PlanPart& p) { cv.line(to_vecs(p.points), 3, GATE, 16, every); });
    pass(derive::PART_PLOT, [&](const PlanPart& p) {
        const std::vector<PlanVec> poly = to_vecs(p.points);
        const Rgb colour = plan_plot_colour(p.use);
        if (index.below(p)) {
            cv.stroke(closed(poly), 2, colour, st.plot16, every);
            return;
        }
        if (st.plots_filled) {
            cv.fill(poly, colour, st.plot16, false);
        }
        if (st.plot_outline) {
            cv.stroke(closed(poly), 1, colour, st.plots_filled ? 16 : st.plot16, every);
        }
    });
    pass(derive::PART_TUNNEL, [&](const PlanPart& p) { cv.line(to_vecs(p.points), p.width, PLAN_TUNNEL, 16, dashed); });
    pass(derive::PART_TRUNK, [&](const PlanPart& p) {  // P6-08c: a disc of the trunk's width at each point
        for (const PlanPoint& q : p.points) {
            std::vector<PlanVec> disc;
            for (std::int64_t k = 0; k < 16; ++k) {
                disc.push_back(PlanVec{q.u, q.v} + derive::plan_off(std::max<std::int64_t>(1, p.width / 2), k));
            }
            cv.fill(disc, PLAN_TRUNK, st.plot16, false);
        }
    });
    pass(derive::PART_TOWER, [&](const PlanPart& p) { cv.fill(to_vecs(p.points), PLAN_TOWER, 16, false); });
    pass(derive::PART_QUAY, [&](const PlanPart& p) { cv.line(to_vecs(p.points), 3, QUAY, 16, every); });
    pass(derive::PART_LANDING, [&](const PlanPart& p) { cv.line(to_vecs(p.points), 3, QUAY, 16, every); });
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
