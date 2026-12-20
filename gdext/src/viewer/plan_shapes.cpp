#include "viewer/plan_shapes.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <span>
#include <utility>

namespace unmapped {

namespace {

namespace d = worldgen::derive;
namespace wi = worldgen::inspect;
using d::PlanVec;
using wi::PlanPart;
using wi::PlanRow;
using wi::Rgb;

void set_bounds(PlanShape& s) {
    if (!s.x.empty()) {
        s.x0 = *std::min_element(s.x.begin(), s.x.end());
        s.x1 = *std::max_element(s.x.begin(), s.x.end());
        s.y0 = *std::min_element(s.y.begin(), s.y.end());
        s.y1 = *std::max_element(s.y.begin(), s.y.end());
    }
}

float cell_x(const PlanRow& row, std::int64_t u) {
    return static_cast<float>(row.anchor_x) + 0.5F + static_cast<float>(u) / 16.0F;
}
float cell_y(const PlanRow& row, std::int64_t v) {
    return static_cast<float>(row.anchor_y) + 0.5F + static_cast<float>(v) / 16.0F;
}

std::vector<PlanVec> vecs_of(const PlanPart& part) {
    std::vector<PlanVec> out;
    out.reserve(part.points.size());
    for (const wi::PlanPoint& p : part.points) {
        out.push_back(PlanVec{p.u, p.v});
    }
    return out;
}

std::vector<PlanVec> closed(std::vector<PlanVec> v) {
    if (!v.empty()) {
        v.push_back(v.front());
    }
    return v;
}

// The samples of P6-08 8 (one per metre step), as plans_draw.cpp takes them.
std::vector<PlanVec> samples_of(const std::vector<PlanVec>& points) {
    std::vector<PlanVec> s;
    for (std::size_t i = 0; i + 1 < points.size(); ++i) {
        const PlanVec dv = points[i + 1] - points[i];
        const std::int64_t ni = std::max(dv.x < 0 ? -dv.x : dv.x, dv.y < 0 ? -dv.y : dv.y);
        for (std::int64_t t = 0; t < ni; ++t) {
            s.push_back(points[i] + PlanVec{d::plan_rnd(dv.x * t, ni), d::plan_rnd(dv.y * t, ni)});
        }
    }
    if (!points.empty()) {
        s.push_back(points.back());
    }
    return s;
}

struct Builder {
    const wi::PlanIndex& index;
    std::vector<PlanShape>& out;

    PlanShape base(const PlanRow& row, const PlanPart& part, PlanShape::Kind kind, Rgb colour, float alpha) const {
        PlanShape s;
        s.kind = kind;
        s.colour = colour;
        s.alpha = alpha;
        s.plan = row.id;
        s.seq = part.seq;
        s.part_kind = part.kind;
        return s;
    }
    void push_points(PlanShape s, const PlanRow& row, const std::vector<PlanVec>& pts) const {
        for (const PlanVec p : pts) {
            s.x.push_back(cell_x(row, p.x));
            s.y.push_back(cell_y(row, p.y));
        }
        set_bounds(s);
        out.push_back(std::move(s));
    }
    void fill(const PlanRow& row, const PlanPart& part, const std::vector<PlanVec>& pts, Rgb c, int a16) const {
        if (a16 <= 0) {
            return;
        }
        push_points(base(row, part, PlanShape::Kind::fill, c, static_cast<float>(a16) / 16.0F), row, pts);
    }
    // A line through every point (width_m metres, or px pixels when width_m is 0).
    void line(const PlanRow& row, const PlanPart& part, const std::vector<PlanVec>& pts, Rgb c, int a16, float width_m,
              float px) const {
        if (a16 <= 0) {
            return;
        }
        PlanShape s = base(row, part, PlanShape::Kind::line, c, static_cast<float>(a16) / 16.0F);
        s.width_m = width_m;
        s.width_px = px;
        push_points(std::move(s), row, pts);
    }
    // The runs of samples kept by keep(i). discs: plans_draw's line (a disc
    // at each kept sample: a run i..j is the polyline of samples i..j);
    // otherwise its stroke (segment i to i + 1 when keep(i): i..j + 1).
    void runs(const PlanRow& row, const PlanPart& part, const std::vector<PlanVec>& pts, Rgb c, int a16, float width_m,
              float px, bool discs, const std::function<bool(std::int64_t)>& keep) const {
        const std::vector<PlanVec> ss = samples_of(pts);
        const std::size_t n = ss.size();
        std::size_t i = 0;
        while (i < n) {
            if (!keep(static_cast<std::int64_t>(i)) || (!discs && i + 1 >= n)) {
                ++i;
                continue;
            }
            std::size_t j = i;
            while (j + 1 < n && keep(static_cast<std::int64_t>(j + 1)) && (discs || j + 2 < n)) {
                ++j;
            }
            std::vector<PlanVec> run(ss.begin() + static_cast<std::ptrdiff_t>(i),
                                     ss.begin() + static_cast<std::ptrdiff_t>(discs ? j + 1 : j + 2));
            if (run.size() == 1U) {
                run.push_back(run.front());  // a dot: drawn as a run of no length
            }
            line(row, part, run, c, a16, width_m, px);
            i = j + 1;
        }
    }

    // Diagonal hatch lines (u + v constant, every 2 m) across a convex
    // polygon, 1 screen pixel, dark at 8/16: the viewer's form of the
    // guild hall's hatching in render --plan.
    void hatch(const PlanRow& row, const PlanPart& part, const std::vector<PlanVec>& poly) const {
        if (poly.size() < 3U) {
            return;
        }
        double lo = 0.0, hi = 0.0, orient = 0.0;
        for (std::size_t i = 0; i < poly.size(); ++i) {
            const PlanVec a = poly[i], b = poly[(i + 1) % poly.size()];
            const auto sum = static_cast<double>(a.x + a.y);
            lo = i == 0 ? sum : std::min(lo, sum);
            hi = i == 0 ? sum : std::max(hi, sum);
            orient += static_cast<double>(a.x) * static_cast<double>(b.y) - static_cast<double>(b.x) * static_cast<double>(a.y);
        }
        if (orient == 0.0) {
            return;
        }
        const double sg = orient > 0.0 ? 1.0 : -1.0;
        for (double c = std::ceil(lo / 2.0) * 2.0; c <= hi; c += 2.0) {
            // the points (t, c - t) inside every edge's half-plane
            double t0 = -1e18, t1 = 1e18;
            for (std::size_t i = 0; i < poly.size() && t0 <= t1; ++i) {
                const PlanVec a = poly[i], b = poly[(i + 1) % poly.size()];
                const auto ex = static_cast<double>(b.x - a.x), ey = static_cast<double>(b.y - a.y);
                const auto ax = static_cast<double>(a.x), ay = static_cast<double>(a.y);
                // cross(b - a, p - a) = A - B t
                const double A = ex * (c - ay) + ey * ax, B = ex + ey;
                if (sg * B == 0.0) {
                    if (sg * A < 0.0) {
                        t1 = t0 - 1.0;
                    }
                } else if (sg * B > 0.0) {
                    t1 = std::min(t1, A / B);
                } else {
                    t0 = std::max(t0, A / B);
                }
            }
            if (t1 - t0 < 0.5) {
                continue;
            }
            PlanShape s = base(row, part, PlanShape::Kind::line, Rgb{40, 40, 40}, 0.5F);
            s.width_px = 1.0F;
            for (const double t : {t0, t1}) {
                s.x.push_back(static_cast<float>(row.anchor_x) + 0.5F + static_cast<float>(t / 16.0));
                s.y.push_back(static_cast<float>(row.anchor_y) + 0.5F + static_cast<float>((c - t) / 16.0));
            }
            set_bounds(s);
            out.push_back(std::move(s));
        }
    }

    void part_shapes(const PlanRow& row, const PlanPart& p, int decay, const std::vector<PlanVec>& surface) const;
};

// Sutherland-Hodgman: the polygon `poly` clipped by the convex triangle
// (a, b, c), in plan units as doubles.
using Pt = std::array<double, 2>;
std::vector<Pt> clip_by_triangle(std::vector<Pt> poly, const std::array<Pt, 3>& tri) {
    const double orient =
        (tri[1][0] - tri[0][0]) * (tri[2][1] - tri[0][1]) - (tri[1][1] - tri[0][1]) * (tri[2][0] - tri[0][0]);
    if (orient == 0.0) {
        return {};
    }
    const double sgn = orient > 0.0 ? 1.0 : -1.0;
    for (std::size_t e = 0; e < 3 && !poly.empty(); ++e) {
        const Pt a = tri[e], b = tri[(e + 1) % 3];
        const auto side = [&](const Pt& p) {
            return sgn * ((b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]));
        };
        std::vector<Pt> next;
        for (std::size_t k = 0; k < poly.size(); ++k) {
            const Pt p = poly[k], q = poly[(k + 1) % poly.size()];
            const double sp = side(p), sq = side(q);
            if (sp >= 0.0) {
                next.push_back(p);
            }
            if ((sp >= 0.0) != (sq >= 0.0)) {
                const double t = sp / (sp - sq);
                next.push_back(Pt{p[0] + t * (q[0] - p[0]), p[1] + t * (q[1] - p[1])});
            }
        }
        poly = std::move(next);
    }
    return poly;
}

// The fan triangles of a polygon from its first point (spec 21: polygons by
// their triangles).
std::vector<std::array<Pt, 3>> fan(const std::vector<PlanVec>& poly) {
    std::vector<std::array<Pt, 3>> out;
    const auto pt = [](PlanVec v) { return Pt{static_cast<double>(v.x), static_cast<double>(v.y)}; };
    for (std::size_t i = 1; i + 1 < poly.size(); ++i) {
        out.push_back({pt(poly[0]), pt(poly[i]), pt(poly[i + 1])});
    }
    return out;
}

void Builder::part_shapes(const PlanRow& row, const PlanPart& p, int decay, const std::vector<PlanVec>& surface) const {
    const wi::PlanDecayStyle st = wi::plan_decay_style(decay);
    const std::vector<PlanVec> poly = vecs_of(p);
    const auto dashed = [](std::int64_t i) { return d::plan_mod(i / 3, 2) == 0; };
    switch (p.kind) {
        case d::PART_FOOTPRINT:
            fill(row, p, poly, wi::PLAN_FOOTPRINT, 3);
            // P6-08c r5: a hill or mountain hold's edge; a steep plan's contour rings.
            if (row.form == 1 || row.form == 2) {
                line(row, p, closed(poly), wi::plan_hold_colour(row.form), wi::PLAN_HOLD_EDGE16, 0.0F, 2.0F);
            }
            if (row.sliver == d::SLIVER_STEEP) {
                for (const std::vector<wi::PlanPoint>& ring : wi::plan_steep_rings(p.points, wi::PlanPoint{row.cx, row.cy})) {
                    std::vector<PlanVec> rp;
                    for (const wi::PlanPoint& q : ring) {
                        rp.push_back(PlanVec{q.u, q.v});
                    }
                    runs(row, p, closed(rp), wi::PLAN_STEEP, wi::PLAN_STEEP_ALPHA16, 0.0F, 1.0F, false,
                         [](std::int64_t i) { return d::plan_mod(i, 6) < 4; });
                }
            }
            break;
        case d::PART_SURFACE:
            fill(row, p, poly, wi::PLAN_SURFACE, 6);
            break;
        case d::PART_DISTRICT: {
            if (p.use == d::DISTRICT_BELOW) {  // 8.1: dashed outline; P6-08d: a faint tone
                fill(row, p, poly, wi::PLAN_BELOW_TONE, 3 * st.fill16 / 16);
                runs(row, p, closed(poly), wi::PLAN_BELOW, 16, 0.0F, 1.0F, false, dashed);
                break;
            }
            const Rgb colour = wi::plan_race_colour(index.race_key(p.race));
            if (p.use == d::DISTRICT_WARREN) {  // 8.1: hatched only inside the surface, outline elsewhere
                if (surface.size() >= 3U) {
                    for (const std::array<Pt, 3>& a : fan(poly)) {
                        for (const std::array<Pt, 3>& b : fan(surface)) {
                            const std::vector<Pt> cut = clip_by_triangle({a[0], a[1], a[2]}, b);
                            if (cut.size() < 3U) {
                                continue;
                            }
                            PlanShape s = base(row, p, PlanShape::Kind::fill, Rgb{40, 40, 40}, 2.0F / 16.0F);
                            for (const Pt& q : cut) {
                                s.x.push_back(static_cast<float>(row.anchor_x) + 0.5F + static_cast<float>(q[0] / 16.0));
                                s.y.push_back(static_cast<float>(row.anchor_y) + 0.5F + static_cast<float>(q[1] / 16.0));
                            }
                            set_bounds(s);
                            out.push_back(std::move(s));
                        }
                    }
                }
                line(row, p, closed(poly), wi::PLAN_WARREN, 16, 0.0F, 1.0F);
                break;
            }
            if (st.fill16 > 0) {
                fill(row, p, poly, colour, 5 * st.fill16 / 16);
            } else {
                line(row, p, closed(poly), colour, 16, 0.0F, 1.0F);
            }
            break;
        }
        case d::PART_TERRACE:  // P6-08c 8.1: dash 6 on 2
            runs(row, p, poly, wi::PLAN_TERRACE, 16, 0.0F, 2.0F, false,
                 [](std::int64_t i) { return d::plan_mod(i, 8) < 6; });
            break;
        case d::PART_LOT_ROW: {
            const std::vector<std::array<wi::PlanPoint, 4>> lots = wi::lot_quads(p);
            if (index.below_lot(p.plan, p.seq)) {  // P6-08c: a below lot row; P6-08d: a light tone
                fill(row, p, poly, wi::PLAN_BELOW_TONE, wi::PLAN_BELOW_FILL16 * st.fill16 / 16);
                runs(row, p, closed(poly), p.width == 1 ? wi::PLAN_SHOP : wi::PLAN_BELOW, st.lot_outline16, 0.0F, 1.0F,
                     false, dashed);
                for (std::size_t i = 1; i < lots.size(); ++i) {
                    runs(row, p, {PlanVec{lots[i][0].u, lots[i][0].v}, PlanVec{lots[i][3].u, lots[i][3].v}},
                         wi::PLAN_BELOW, st.lot_outline16, 0.0F, 1.0F, false, dashed);
                }
                break;
            }
            const Rgb colour = wi::plan_race_colour(index.race_key(p.race));
            if (st.fill16 > 0) {
                fill(row, p, poly, colour, wi::PLAN_LOT_FILL16 * st.fill16 / 16);
            }
            line(row, p, closed(poly), wi::PLAN_LOT_OUTLINE, st.lot_outline16, 0.0F, 1.0F);
            for (std::size_t i = 1; i < lots.size(); ++i) {  // dividers
                line(row, p, {PlanVec{lots[i][0].u, lots[i][0].v}, PlanVec{lots[i][3].u, lots[i][3].v}},
                     wi::PLAN_LOT_OUTLINE, st.lot_outline16, 0.0F, 1.0F);
            }
            if (p.width == 1 && p.points.size() >= 4U) {  // r4 8.1 shop row; P6-08d: and its front stripe
                line(row, p, closed(poly), wi::PLAN_SHOP, st.lot_outline16, 0.0F, 2.0F);
                line(row, p, {PlanVec{p.points[0].u, p.points[0].v}, PlanVec{p.points[1].u, p.points[1].v}},
                     wi::PLAN_SHOP, st.lot_outline16, 2.0F, 0.0F);
            }
            break;
        }
        case d::PART_STREET: {
            if (p.use == d::STREET_LINK) {  // P6-08c r5: a track leading in, in the road's brown and width
                const auto w = static_cast<float>(wi::PLAN_LINK_WIDTH_M);
                const int a = st.streets ? st.street16 : 8;
                if (st.street_dotted || !st.streets) {
                    runs(row, p, poly, wi::PLAN_LINK_CORE, a, w, 0.0F, true, dashed);
                } else {
                    line(row, p, poly, wi::PLAN_LINK_CORE, a, w, 0.0F);
                    runs(row, p, poly, wi::PLAN_LINK_DASH, wi::PLAN_LINK_DASH16 * a / 16,
                         static_cast<float>(wi::PLAN_LINK_DASH_M), 0.0F, true, wi::plan_link_dash);
                }
                break;
            }
            if (!st.streets) {
                break;
            }
            const Rgb colour = p.use == d::STREET_ACCESS ? wi::PLAN_ACCESS : wi::PLAN_STREET;
            const auto w = static_cast<float>(p.width);
            if (p.use == d::STREET_ARC) {  // P6-08d: a dark casing 1 m wider on each side
                if (st.street_dotted) {
                    runs(row, p, poly, wi::PLAN_WALL, st.street16 / 2, w + 2.0F, 0.0F, true, dashed);
                } else {
                    line(row, p, poly, wi::PLAN_WALL, st.street16 / 2, w + 2.0F, 0.0F);
                }
            }
            if (st.street_dotted) {
                runs(row, p, poly, colour, st.street16, w, 0.0F, true, dashed);
            } else {
                line(row, p, poly, colour, st.street16, w, 0.0F);
            }
            break;
        }
        case d::PART_BRIDGE:
            if (p.use == d::STREET_LINK) {  // P6-08c r5: the link's bridge
                line(row, p, poly, wi::PLAN_LINK_BRIDGE_CASE, 16, static_cast<float>(wi::PLAN_LINK_WIDTH_M) + 2.0F,
                     0.0F);
                line(row, p, poly, wi::PLAN_LINK_CORE, 16, static_cast<float>(wi::PLAN_LINK_WIDTH_M), 0.0F);
                break;
            }
            line(row, p, poly, wi::PLAN_BRIDGE, 16, static_cast<float>(p.width), 0.0F);
            break;
        case d::PART_WALL: {
            const std::int64_t mod = st.wall_mod, keep = st.wall_keep_lt;
            if (keep >= mod) {
                line(row, p, poly, wi::PLAN_WALL, 16, static_cast<float>(p.width), 0.0F);
            } else {
                runs(row, p, poly, wi::PLAN_WALL, 16, static_cast<float>(p.width), 0.0F, true,
                     [mod, keep](std::int64_t i) { return d::plan_mod(i / 6, mod) < keep; });
            }
            break;
        }
        case d::PART_GATE:
            line(row, p, poly, wi::PLAN_GATE, 16, 3.0F, 0.0F);
            break;
        case d::PART_TOWER: {  // P6-08c 10.5; P6-08d: a gate tower edged in the gate colour
            const int a = decay >= 3 ? 8 : 16;
            fill(row, p, poly, wi::PLAN_TOWER, a);
            if (p.use == 2) {
                line(row, p, closed(poly), wi::PLAN_GATE, a, 0.0F, 1.0F);
            }
            break;
        }
        case d::PART_PLOT: {
            const Rgb colour = wi::plan_plot_colour(p.use);
            if (index.below(p)) {  // 8.1: a hall below: 2 px outline; P6-08d: dashed, over a light tone
                if (st.plots_filled) {
                    fill(row, p, poly, wi::plan_below_tint(colour), wi::PLAN_BELOW_FILL16 * st.plot16 / 16);
                }
                runs(row, p, closed(poly), colour, st.plot16, 0.0F, 2.0F, false, dashed);
                break;
            }
            if (st.plots_filled) {
                fill(row, p, poly, colour, st.plot16);
                if (p.use == d::PLOT_GUILD_HALL) {  // P6-08d: hatched as in render --plan
                    hatch(row, p, poly);
                }
            }
            if (wi::plan_governing_plot(p.use)) {  // P6-08d: the governing plots read first
                line(row, p, closed(poly), wi::PLAN_GOVERNING_EDGE, st.plots_filled ? st.plot16 : 8, 0.0F, 2.0F);
            } else if (st.plot_outline) {
                line(row, p, closed(poly), colour, st.plots_filled ? 16 : st.plot16, 0.0F, 1.0F);
            }
            break;
        }
        case d::PART_TUNNEL:  // 8.5 (c): thin, dashed, 2 screen pixels at every zoom
            runs(row, p, poly, wi::PLAN_TUNNEL, 16, 0.0F, 2.0F, false, dashed);
            break;
        case d::PART_TRUNK:  // P6-08c 8.1: a disc of the trunk's width at each point
            for (const wi::PlanPoint& q : p.points) {
                std::vector<PlanVec> disc;
                for (std::int64_t k = 0; k < 16; ++k) {
                    disc.push_back(PlanVec{q.u, q.v} + d::plan_off(std::max<std::int64_t>(1, p.width / 2), k));
                }
                fill(row, p, disc, wi::PLAN_TRUNK, st.plot16);
            }
            break;
        case d::PART_QUAY:
        case d::PART_LANDING:
            line(row, p, poly, wi::PLAN_QUAY, 16, 3.0F, 0.0F);
            break;
        default:
            break;
    }
}

// P6-08c 11: the veil rings of a veiled plan; 8.5 (b): the ruin mark.
void plan_marks(const wi::PlanIndex& index, const PlanRow& row, std::vector<PlanShape>& out) {
    const std::span<const PlanPart> parts = index.parts(row.id);
    if (parts.empty()) {
        return;
    }
    if (row.veil > 0) {
        for (const PlanPart& p : parts) {
            if (p.kind != d::PART_FOOTPRINT) {
                continue;
            }
            const wi::PlanPoint c{row.cx, row.cy};
            const Builder b{index, out};
            for (const bool welcome : {false, true}) {
                const std::vector<wi::PlanPoint> ring = wi::plan_veil_ring(p.points, c, welcome ? row.veil_welcome : row.veil);
                PlanShape s = b.base(row, p, PlanShape::Kind::line, welcome ? wi::PLAN_VEIL_WELCOME : wi::PLAN_VEIL, 0.75F);
                s.part_kind = 0;
                s.veil = true;
                s.width_px = welcome ? 1.0F : 2.0F;
                std::vector<PlanVec> pts;
                for (const wi::PlanPoint& q : ring) {
                    pts.push_back(PlanVec{q.u, q.v});
                }
                b.push_points(std::move(s), row, closed(pts));
            }
        }
    }
    if (row.decay >= 1) {
        PlanShape s;
        s.kind = PlanShape::Kind::mark;
        s.colour = wi::plan_ruin_colour(row.ruin);
        s.plan = row.id;
        s.x = {cell_x(row, row.cx)};
        s.y = {cell_y(row, row.cy)};
        s.width_px = 2.0F;
        set_bounds(s);
        out.push_back(std::move(s));
    }
}

std::vector<PlanVec> surface_of(const wi::PlanIndex& index, std::int64_t plan) {
    std::vector<PlanVec> surface;
    for (const PlanPart& p : index.parts(plan)) {
        if (p.kind == d::PART_SURFACE) {
            surface = vecs_of(p);
        }
    }
    return surface;
}

// L-B12: the plan's box and the channels of spec 6 that cross it, clipped
// to the box (Liang-Barsky), as river shapes at their true width.
void river_shapes(const wi::PlanIndex& index, const PlanRow& row, const d::PlanGround& g,
                  std::vector<PlanShape>& out) {
    const wi::PlanBox box = wi::plan_box(row, index);
    const auto bx0 = static_cast<double>(box.x0), by0 = static_cast<double>(box.y0);
    const double bx1 = bx0 + static_cast<double>(box.side), by1 = by0 + static_cast<double>(box.side);
    PlanShape b;
    b.kind = PlanShape::Kind::box;
    b.plan = row.id;
    b.x = {static_cast<float>(bx0 / 16.0), static_cast<float>(bx1 / 16.0)};
    b.y = {static_cast<float>(by0 / 16.0), static_cast<float>(by1 / 16.0)};
    set_bounds(b);
    out.push_back(b);
    const std::int64_t cx0 = d::plan_div(box.x0, 16) - 1, cy0 = d::plan_div(box.y0, 16) - 1;
    const std::int64_t cx1 = d::plan_div(box.x0 + box.side, 16) + 1, cy1 = d::plan_div(box.y0 + box.side, 16) + 1;
    std::vector<d::PlanChannel> chans;
    for (std::int64_t cy = cy0 + 3; cy - 3 <= cy1; cy += 7) {
        for (std::int64_t cx = cx0 + 3; cx - 3 <= cx1; cx += 7) {
            d::plan_river_channels(g, cx, cy, chans);
            for (const d::PlanChannel& ch : chans) {
                const auto ax = static_cast<double>(ch.a.x), ay = static_cast<double>(ch.a.y);
                const double dx = static_cast<double>(ch.b.x) - ax, dy = static_cast<double>(ch.b.y) - ay;
                double t0 = 0.0, t1 = 1.0;
                bool inside = true;
                const std::array<std::pair<double, double>, 4> pq = {
                    std::pair{-dx, ax - bx0}, std::pair{dx, bx1 - ax}, std::pair{-dy, ay - by0}, std::pair{dy, by1 - ay}};
                for (const auto& [pp, qq] : pq) {
                    if (pp == 0.0) {
                        inside = inside && qq >= 0.0;
                    } else {
                        const double r = qq / pp;
                        if (pp < 0.0) {
                            t0 = std::max(t0, r);
                        } else {
                            t1 = std::min(t1, r);
                        }
                    }
                }
                if (!inside || t0 > t1) {
                    continue;
                }
                PlanShape s;
                s.kind = PlanShape::Kind::river;
                s.plan = row.id;
                s.colour = wi::PLAN_RIVER;
                s.width_m = static_cast<float>(2.0 * static_cast<double>(ch.hw) / 1000.0);
                s.x = {static_cast<float>((ax + t0 * dx) / 16.0), static_cast<float>((ax + t1 * dx) / 16.0)};
                s.y = {static_cast<float>((ay + t0 * dy) / 16.0), static_cast<float>((ay + t1 * dy) / 16.0)};
                set_bounds(s);
                out.push_back(std::move(s));
            }
        }
    }
}

}  // namespace

std::vector<PlanShape> plan_part_shapes(const wi::PlanIndex& index, const PlanRow& row, const PlanPart& part,
                                        int decay) {
    std::vector<PlanShape> out;
    const Builder b{index, out};
    b.part_shapes(row, part, decay, surface_of(index, row.id));
    return out;
}

float plan_line_px(const PlanShape& s, double zoom) noexcept {
    return s.width_m > 0.0F ? std::max(1.0F, s.width_m * static_cast<float>(zoom) / 16.0F) : std::max(1.0F, s.width_px);
}

double plan_shape_cover_m2(const PlanShape& s) {
    if (s.kind != PlanShape::Kind::line || s.x.size() < 2U) {
        return 0.0;
    }
    double len = 0.0;
    for (std::size_t i = 0; i + 1 < s.x.size(); ++i) {
        const double dx = static_cast<double>(s.x[i + 1] - s.x[i]) * 16.0;
        const double dy = static_cast<double>(s.y[i + 1] - s.y[i]) * 16.0;
        len += std::sqrt(dx * dx + dy * dy);
    }
    const double w = s.width_m > 0.0F ? static_cast<double>(s.width_m) : 1.0;
    return (len + w) * w;  // a dot covers its disc's square
}

std::shared_ptr<const std::vector<PlanShape>> build_plan_shapes(const wi::PlanIndex& index,
                                                                const d::PlanGround* ground) {
    auto out = std::make_shared<std::vector<PlanShape>>();
    const Builder b{index, *out};
    if (ground != nullptr && ground->n > 0) {
        for (const PlanRow& row : index.rows()) {
            river_shapes(index, row, *ground, *out);
        }
    }
    // The footprint outlines, drawn alone below the plan zoom.
    for (const PlanRow& row : index.rows()) {
        for (const PlanPart& p : index.parts(row.id)) {
            if (p.kind == d::PART_FOOTPRINT) {
                b.push_points(b.base(row, p, PlanShape::Kind::outline, wi::PLAN_OUTLINE, 1.0F), row, vecs_of(p));
            }
        }
    }
    std::vector<std::vector<PlanVec>> surfaces;
    surfaces.reserve(index.rows().size());
    for (const PlanRow& row : index.rows()) {
        surfaces.push_back(surface_of(index, row.id));
    }
    // P6-08b 8: the drawing order of plans_draw.cpp, every plan at once per
    // kind; kind 0 stands for the governing plots, drawn after the others.
    constexpr int GOVERNING = 0;
    for (const int kind : {d::PART_FOOTPRINT, d::PART_SURFACE, d::PART_DISTRICT, d::PART_TERRACE, d::PART_LOT_ROW,
                           d::PART_STREET, d::PART_BRIDGE, d::PART_WALL, d::PART_GATE, d::PART_TOWER, d::PART_PLOT,
                           GOVERNING, d::PART_TUNNEL, d::PART_TRUNK, d::PART_QUAY, d::PART_LANDING}) {
        for (std::size_t r = 0; r < index.rows().size(); ++r) {
            const PlanRow& row = index.rows()[r];
            for (const PlanPart& p : index.parts(row.id)) {
                const bool gov = p.kind == d::PART_PLOT && wi::plan_governing_plot(p.use);
                if ((kind == GOVERNING && gov) || (kind != GOVERNING && p.kind == kind && !gov)) {
                    b.part_shapes(row, p, row.decay, surfaces[r]);
                }
            }
        }
    }
    for (const PlanRow& row : index.rows()) {
        plan_marks(index, row, *out);
    }
    return out;
}

}  // namespace unmapped
