#pragma once

// P6-08 22, P6-08b 8 and 20: the settlement plans as shapes in cell
// coordinates for LayerMapView to draw in screen space (fills and lines of
// spec 21 and P6-08b 8, widths scaled by the zoom). Display code only: floats
// are used freely and nothing here reaches a world file. No Godot types.

#include <cstdint>
#include <memory>
#include <vector>

#include "worldgen/derive/plans.hpp"
#include "worldgen/inspect/plan_index.hpp"

namespace unmapped {

struct PlanShape {
    // fill: a polygon by its fan; line: a polyline (width_m metres, or
    // width_px screen pixels when width_m is 0); outline: a footprint's
    // closed outline drawn alone below the plan zoom; river: a stretch of
    // the plan's own river band (P6-08b L-B12), a polyline of two points
    // width_m wide with round ends, drawn with the map's rivers; box: the
    // plan's box (x0..x1, y0..y1), inside which the map's river lines are
    // not drawn at the plan zoom (L-B12).
    enum class Kind : std::uint8_t { fill = 0, line = 1, outline = 2, river = 3, box = 4 };
    Kind kind = Kind::fill;
    std::vector<float> x, y;  // cell coordinates (a cell's centre is x + 0.5)
    worldgen::inspect::Rgb colour;
    float alpha = 1.0F;     // 0..1
    float width_m = 0.0F;   // lines and river: metres
    float width_px = 0.0F;  // lines with width_m 0: screen pixels (P6-08b 8: 1 px and 2 px outlines)
    float x0 = 0.0F, y0 = 0.0F, x1 = 0.0F, y1 = 0.0F;  // bounding box
    std::int64_t plan = 0;  // the plan and part this shape draws (the box and river: part_kind 0)
    int seq = -1;
    int part_kind = 0;
};

// Every plan's shapes in the drawing order of P6-08b 8 (all footprint
// outlines, then footprints, surfaces, districts, lot rows, streets,
// bridges, walls, gates, plots, tunnels, quays and landings), ruins by
// plan_decay_style (8.3, in sample units). With `ground`, each plan's box
// and its river band (L-B12) come first.
[[nodiscard]] std::shared_ptr<const std::vector<PlanShape>> build_plan_shapes(
    const worldgen::inspect::PlanIndex& index, const worldgen::derive::PlanGround* ground = nullptr);

// A test seam (check U7): the shapes of one part of a plan as drawn at
// `decay` (in place of the plan's own).
[[nodiscard]] std::vector<PlanShape> plan_part_shapes(const worldgen::inspect::PlanIndex& index,
                                                      const worldgen::inspect::PlanRow& row,
                                                      const worldgen::inspect::PlanPart& part, int decay);

// The ground a line shape covers, square metres: its length times its width
// (a line of width_m 0 counts 1 m wide); 0 for other kinds.
[[nodiscard]] double plan_shape_cover_m2(const PlanShape& shape);

}  // namespace unmapped
