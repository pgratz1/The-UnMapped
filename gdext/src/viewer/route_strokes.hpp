#pragma once

// Route strokes (P6-05a): the roads, trails, sea routes and old roads of a
// year as smoothed polylines in cell coordinates, for LayerMapView to draw
// in screen space at a constant on-screen width when zoomed in past
// LayerMapView::VECTOR_ZOOM. Display code only: floats are used freely and
// nothing here reaches a world file. No Godot types, so the model
// (HistoryState) builds them and any view can draw them.

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace unmapped {

// A smoothed chain of cells: points in cell coordinates (a cell's centre is
// (x + 0.5, y + 0.5)), and for each point whether it lies over water (the
// nearer chain cell's water flag), with the bounding box of the points.
struct RouteGeometry {
    std::vector<float> x, y;
    std::vector<std::uint8_t> wet;
    float x0 = 0.0F, y0 = 0.0F, x1 = 0.0F, y1 = 0.0F;
};

// The styles of draw_routes (worldgen P6-03 17), in its draw order: old
// roads (cased, dashed on land, solid on water), sea routes (dashed), the
// solid stub from a sea route's quay cell down to its harbour glyph (one
// point: the quay cell's centre), trails (dotted), roads (cased; the case
// in the bridge colour over water). P6-06a 2.9: ferry, the crossing of a
// ferry road (trace 4), drawn after trails and before roads as cased road
// dashes fitted to the crossing (r2 15.2); old_ferry, the crossing of an old
// ferry road, drawn in the old-road pass with the same dash rule in old-road
// widths and colours (15.3). A ferry road's two land legs are road (or
// old_road) strokes of their own, so no road line runs across the water.
enum class RouteStyle : std::uint8_t { old_road = 0, sea = 1, sea_stub = 2, trail = 3, road = 4, ferry = 5, old_ferry = 6 };

// P6-06a 15.1: a point land mark with an edge ring (radius 2 or more, kind
// != 8) at Y: its cell, radius, kind and whether it is old.
struct MarkRing {
    std::int32_t x = 0, y = 0, radius = 0;
    std::uint8_t kind = 0;
    bool old = false;
};

struct RouteStroke {
    RouteStyle style = RouteStyle::road;
    std::shared_ptr<const RouteGeometry> geometry;
};

// The geometry of a chain of cells (indices of a map n cells wide, each
// 8-next to the one before): the cell centres smoothed by two passes of
// Chaikin's corner cutting, the two ends kept. water holds one byte per
// cell of the map (non-zero = water); empty means dry everywhere.
[[nodiscard]] std::shared_ptr<const RouteGeometry> smooth_route(std::span<const std::int32_t> cells, std::int32_t n,
                                                                std::span<const std::uint8_t> water);

// One point: the centre of a cell (a sea route's stub).
[[nodiscard]] std::shared_ptr<const RouteGeometry> route_point(std::int32_t cell, std::int32_t n);

}  // namespace unmapped
