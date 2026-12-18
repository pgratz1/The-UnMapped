#pragma once

// P6-08 22: the settlement plans as shapes in cell coordinates for
// LayerMapView to draw in screen space (fills and lines of spec 21, widths
// scaled by the zoom). Display code only: floats are used freely and nothing
// here reaches a world file. No Godot types.

#include <cstdint>
#include <memory>
#include <vector>

#include "worldgen/inspect/plan_index.hpp"

namespace unmapped {

struct PlanShape {
    enum class Kind : std::uint8_t { fill = 0, line = 1, outline = 2 };
    Kind kind = Kind::fill;
    std::vector<float> x, y;  // cell coordinates (a cell's centre is x + 0.5)
    worldgen::inspect::Rgb colour;
    float alpha = 1.0F;     // 0..1
    float width_m = 0.0F;   // lines: metres
    bool hatch = false;     // fills: districts below or warrens (drawn a little darker)
    float x0 = 0.0F, y0 = 0.0F, x1 = 0.0F, y1 = 0.0F;  // bounding box
};

// Every plan's shapes in the drawing order of spec 21 (all footprints, then
// surfaces, districts, streets, bridges, walls, gates, plots, quays and
// landings), and an outline (kind outline) per footprint, which the view
// draws alone below the plan zoom. Ruins of decay 2 or more draw walls and
// plots at 10/16.
[[nodiscard]] std::shared_ptr<const std::vector<PlanShape>> build_plan_shapes(const worldgen::inspect::PlanIndex& index);

}  // namespace unmapped
