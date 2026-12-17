#pragma once

// The smooth map (P6-05b): what LayerMapView needs to draw a composite (map,
// biomes, regions or territory) without stair steps when zoomed in past
// LayerMapView::VECTOR_ZOOM. Display code only: nothing here reaches a world
// file, and `worldgen-cli render` keeps the per-cell raster. No Godot types,
// so the model builds it and any view can draw it.
//
// Per cell: the colour of the composite without rivers and borders (worldgen
// render_composite_map_bare, render_composite_biomes_bare or the territory
// drawn on TerritoryBase::build_bare), the cell's class (land, sea or lake),
// its region and, for the territory, its holder and the holder's group (the
// overlord of a vassal, else the holder). The view's shader smooths the
// colours inside each class, draws class edges (coasts, realm edges) as
// smooth curves and draws the borders as lines of a constant on-screen width
// where the regions or holders of neighbouring cells differ. The rivers come
// as strokes (worldgen river_chains, smoothed like the routes).

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "viewer/route_strokes.hpp"

namespace worldgen::db {
struct LayerGrid;
}

namespace unmapped {

struct SmoothMap {
    // plain: no line between regions (map, biomes); regions: black lines
    // between regions; territory: the territory's border rules.
    enum class Mode : std::uint8_t { plain = 0, regions = 1, territory = 2 };
    static constexpr std::uint8_t KIND_LAND = 0;
    static constexpr std::uint8_t KIND_SEA = 1;
    static constexpr std::uint8_t KIND_LAKE = 2;
    Mode mode = Mode::plain;
    std::uint32_t width = 0, height = 0;
    std::vector<std::uint8_t> rgb;      // 3 per cell
    std::vector<std::uint8_t> kind;     // KIND_*
    std::vector<std::uint16_t> region;  // 0: none
    std::vector<std::uint16_t> holder;  // territory only: the holder (0 free)
    std::vector<std::uint16_t> group;   // territory only: the overlord or the holder
    [[nodiscard]] bool valid() const noexcept {
        const std::size_t n = std::size_t{width} * height;
        return n > 0 && rgb.size() == n * 3U && kind.size() == n && region.size() == n &&
               (mode != Mode::territory || (holder.size() == n && group.size() == n));
    }
};

// The classes and regions of a map from its layers: sea where the elevation
// is below 0, lake where water is 2, else land; the region layer's value, 0
// without one. elevation must be i16, water (optional) u8 and region
// (optional) u16, all of one size; otherwise the map is left invalid.
void smooth_classes(SmoothMap& map, const worldgen::db::LayerGrid& elevation, const worldgen::db::LayerGrid* water,
                    const worldgen::db::LayerGrid* region);
// The territory's per-cell holder and group from holders[v] (the holder of
// region v, 0 free) and overlords[c] (0 none).
void smooth_holders(SmoothMap& map, std::span<const std::int64_t> holders, std::span<const std::int64_t> overlords);

// A river line: its class (1 to 15) and its smoothed geometry.
struct RiverStroke {
    std::uint8_t river_class = 1;
    std::shared_ptr<const RouteGeometry> geometry;
};
// The rivers of a world as strokes, one per run of one class of each of
// worldgen's river chains (each run ends on the first cell of the next, so
// the line is unbroken). Empty when the layers do not suit river_chains.
[[nodiscard]] std::vector<RiverStroke> river_strokes(const worldgen::db::LayerGrid& water,
                                                     const worldgen::db::LayerGrid& river,
                                                     const worldgen::db::LayerGrid& flow_dir);
// The on-screen width of a river of a class, pixels: at VECTOR_ZOOM the
// raster's (one cell, two cells from class 4).
[[nodiscard]] float river_width_px(std::uint8_t river_class) noexcept;
// P6-05b round 2: how far the screen-space lines have grown at a zoom: 0 at
// zoom 2 (LayerMapView::VECTOR_ZOOM) and below, 1 at zoom 64 and above,
// linear in log2(zoom) between.
[[nodiscard]] float line_growth(double zoom) noexcept;
// The on-screen width of a river of a class at a zoom: river_width_px
// times (1 + line_growth(zoom)), so a river doubles its width from zoom 2
// to 64 and stays a blue line, not a hairline, when zoomed in.
[[nodiscard]] float river_width_px(std::uint8_t river_class, double zoom) noexcept;

// The land-mark tints of the smooth view (P6-05b, the world critic's F1 and
// F2 of P6-05; P6-06a 15.1): for each shown cell of the mark overlay (cells
// ascending, 4 bytes each: kind, old, ring, 0) the kind's colour and an
// alpha out of 255 from the library's fill weight (land_mark_fill: 8/16,
// old 4/16, the corrupted wood 9/16 and 5/16), the edge of each patch (one
// kind and age) feathered over two cells with a per-cell hash so that it is
// soft and slightly irregular (no random generator). The ring is drawn as a
// line over it.
[[nodiscard]] std::vector<std::uint8_t> smooth_mark_tints(std::span<const std::uint32_t> cells,
                                                          std::span<const std::uint8_t> tints, std::uint32_t side);

}  // namespace unmapped
