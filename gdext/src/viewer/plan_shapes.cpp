#include "viewer/plan_shapes.hpp"

#include <algorithm>
#include <cstddef>
#include <span>

#include "worldgen/derive/plans.hpp"

namespace unmapped {

namespace {

using worldgen::inspect::PlanPart;
using worldgen::inspect::PlanRow;
using worldgen::inspect::Rgb;

PlanShape shape_of(const PlanRow& row, const PlanPart& part, PlanShape::Kind kind, Rgb colour, float alpha,
                   float width_m) {
    PlanShape s;
    s.kind = kind;
    s.colour = colour;
    s.alpha = alpha;
    s.width_m = width_m;
    const float ox = static_cast<float>(row.anchor_x) + 0.5F;
    const float oy = static_cast<float>(row.anchor_y) + 0.5F;
    for (const worldgen::inspect::PlanPoint& p : part.points) {
        s.x.push_back(ox + static_cast<float>(p.u) / 16.0F);
        s.y.push_back(oy + static_cast<float>(p.v) / 16.0F);
    }
    if (!s.x.empty()) {
        s.x0 = *std::min_element(s.x.begin(), s.x.end());
        s.x1 = *std::max_element(s.x.begin(), s.x.end());
        s.y0 = *std::min_element(s.y.begin(), s.y.end());
        s.y1 = *std::max_element(s.y.begin(), s.y.end());
    }
    return s;
}

}  // namespace

std::shared_ptr<const std::vector<PlanShape>> build_plan_shapes(const worldgen::inspect::PlanIndex& index) {
    namespace d = worldgen::derive;
    auto out = std::make_shared<std::vector<PlanShape>>();
    // P6-08 21 (L-P20): the library's one table of plan colours.
    namespace wi = worldgen::inspect;
    constexpr Rgb FOOTPRINT = wi::PLAN_FOOTPRINT, SURFACE = wi::PLAN_SURFACE, STREET = wi::PLAN_STREET,
                  BRIDGE = wi::PLAN_BRIDGE, WALL = wi::PLAN_WALL, GATE = wi::PLAN_GATE, QUAY = wi::PLAN_QUAY,
                  OUTLINE = wi::PLAN_OUTLINE;
    const auto pass = [&](int kind, const auto& fn) {
        for (const PlanRow& row : index.rows()) {
            for (const PlanPart& p : index.parts(row.id)) {
                if (p.kind == kind) {
                    fn(row, p);
                }
            }
        }
    };
    pass(d::PART_FOOTPRINT, [&](const PlanRow& r, const PlanPart& p) {
        out->push_back(shape_of(r, p, PlanShape::Kind::outline, OUTLINE, 1.0F, 0.0F));
        out->push_back(shape_of(r, p, PlanShape::Kind::fill, FOOTPRINT, 3.0F / 16.0F, 0.0F));
    });
    pass(d::PART_SURFACE, [&](const PlanRow& r, const PlanPart& p) {
        out->push_back(shape_of(r, p, PlanShape::Kind::fill, SURFACE, 6.0F / 16.0F, 0.0F));
    });
    pass(d::PART_DISTRICT, [&](const PlanRow& r, const PlanPart& p) {
        PlanShape s = shape_of(r, p, PlanShape::Kind::fill, worldgen::inspect::plan_race_colour(index.race_key(p.race)),
                               5.0F / 16.0F, 0.0F);
        s.hatch = p.use == d::DISTRICT_BELOW || p.use == d::DISTRICT_WARREN;
        out->push_back(std::move(s));
    });
    pass(d::PART_STREET, [&](const PlanRow& r, const PlanPart& p) {
        out->push_back(shape_of(r, p, PlanShape::Kind::line, STREET, 1.0F, static_cast<float>(p.width)));
    });
    pass(d::PART_BRIDGE, [&](const PlanRow& r, const PlanPart& p) {
        out->push_back(shape_of(r, p, PlanShape::Kind::line, BRIDGE, 1.0F, static_cast<float>(p.width)));
    });
    pass(d::PART_WALL, [&](const PlanRow& r, const PlanPart& p) {
        out->push_back(shape_of(r, p, PlanShape::Kind::line, WALL, r.decay >= 2 ? 10.0F / 16.0F : 1.0F,
                                static_cast<float>(p.width)));
    });
    pass(d::PART_GATE, [&](const PlanRow& r, const PlanPart& p) {
        out->push_back(shape_of(r, p, PlanShape::Kind::line, GATE, 1.0F, 3.0F));
    });
    pass(d::PART_PLOT, [&](const PlanRow& r, const PlanPart& p) {
        const Rgb c = wi::plan_plot_colour(p.use);
        out->push_back(shape_of(r, p, PlanShape::Kind::fill, c, r.decay >= 2 ? 10.0F / 16.0F : 1.0F, 0.0F));
    });
    for (const int k : {d::PART_QUAY, d::PART_LANDING}) {
        pass(k, [&](const PlanRow& r, const PlanPart& p) {
            out->push_back(shape_of(r, p, PlanShape::Kind::line, QUAY, 1.0F, 3.0F));
        });
    }
    return out;
}

}  // namespace unmapped
