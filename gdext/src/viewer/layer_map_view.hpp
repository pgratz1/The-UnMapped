#pragma once

// LayerMapView: a Control that shows one layer image with pan and zoom.
//
// Presentation only. It is given an Image (from ViewerModel) and draws it
// one texel per cell with nearest filtering, as tiles of 128 x 128 cells,
// each its own texture; the same image redrawn in place uploads only the
// tiles whose pixels changed. A new image is fitted to the
// view and kept fitted as the view resizes, until the user zooms (mouse
// wheel, about the cursor) or pans (drag with the left or middle button);
// double click fits again. Zoom and offset are floats on the Godot side only.
// Emits cell_hovered(x, y) with the cell under the mouse, (-1, -1) outside.
//
// Markers (spec P4-04 8.4, 8.5): set_markers hands it the model's marker
// list (get_markers()) and the glyphs it names; they are drawn after the
// image, in list order, at screen size: each glyph cell is a g x g square
// of screen pixels (g = 1 below zoom 0.5, 2 below zoom 10, else 3; P4-05
// 12.1 F1), centred on the marker's cell; below zoom 0.5 the entries marked
// small are neither drawn nor hit. Each distinct (glyph, fill, g) is one
// cached ImageTexture (dropped by clear_markers). Hover hit-tests the drawn
// glyphs in reverse draw order (a glyph cell of any class but 0; for small
// entries and passes also a glyph cell within one cell of one, F6) and emits
// marker_hovered(index), -1 when none, after cell_hovered.
//
// The browser's highlight (spec P4-05 6.2), drawn after the image in this
// order: the dimming mask (black at alpha 0.45 over the cells it marks, as
// tiles like the image, a new mask uploading only the tiles that changed),
// the markers, the frames (a 2 px square in (255, 215, 0) around the glyph
// of each framed marker, one in (0, 230, 255) around the place marker), and
// the event place (two concentric 2 px squares, white inside, black
// outside, of half-size 12 g). Nothing is drawn into the image.
// A left press and release with less than CLICK_SLOP screen pixels of
// movement between them emits cell_clicked(x, y, marker_index) (marker -1
// when none); a drag still pans and a double click still fits (P4-05 5.5).
//
// P6-05a, lines by zoom: at or above VECTOR_ZOOM screen pixels per cell the
// routes (set_route_strokes) are no longer drawn into the tiles but drawn
// over them, under the mask and the glyphs, as smoothed anti-aliased lines
// of a constant on-screen width (ROUTE_* below: at VECTOR_ZOOM the same
// widths and dash lengths as the cells of the overlay, so nothing pops),
// only for strokes whose box meets the view. Below it the tiles show the
// overlay as before. get_shown_image() always gives the raster with the
// overlay (the model's pixels, as worldgen draws them); get_tiles_image()
// gives what the tiles show.
//
// P6-05b, a smooth map by zoom: given a smooth map (set_smooth_map, for the
// composites and the territory) each tile is uploaded as four strips with
// an apron of SMOOTH_APRON cells (the raster; the colour without rivers and
// borders with the cell's class; region and holder; group) and drawn on a
// child canvas item through a shader. Below VECTOR_ZOOM the shader shows
// the raster, as before. At or above it the shader smooths each class's
// colours (cubic B-spline weights over 4 x 4 cells), draws the edges between
// classes (coasts, lakes, realms) as the half level of the class weights
// under Catmull-Rom interpolation, anti-aliased, and draws the borders
// (realm, inner, vassal, free region; the regions composite's black ones)
// as lines of a constant on-screen width on those edges; the rivers
// (set_river_strokes) are drawn as lines like the routes. The fill blends
// from the nearest cell at VECTOR_ZOOM to the smooth fill at twice it, so
// nothing jumps. The hover still names the cell under the pointer. Off with
// set_screen_space_routes(false) (--raster-lines): the per-cell tiles at
// every zoom, as before.

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/ref.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/rect2i.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector2i.hpp>

#include "viewer/plan_shapes.hpp"
#include "viewer/route_strokes.hpp"
#include "viewer/smooth_map.hpp"

namespace unmapped {

class LayerMapView : public godot::Control {
    GDCLASS(LayerMapView, godot::Control)

public:
    // The draw layer of a glyph (FA-03 9 item 1, the order of draw_markers):
    // 0 most (passes, places, ruins, mines, sanctums, settlements); 1
    // shrines and temples; 2 guild houses; 3 (FA-04 14.4) order seats; 4
    // (P5-11 11.1) the artifacts; 5 the towers, above everything (P5-04a: a tower is drawn and hit first,
    // so a library beside its town stays reachable). Higher layers are drawn
    // later and hit first.
    static constexpr int DRAW_LAYERS = 6;
    [[nodiscard]] static int draw_layer(std::string_view glyph) {
        return glyph == "tower" ? 5 : glyph == "artifact" ? 4 : glyph == "order seat" ? 3 : glyph == "guild house" ? 2
               : glyph == "shrine" || glyph == "temple" ? 1 : 0;
    }
    // P6-05 15.1: below this zoom (screen pixels per cell) crowded derived
    // sites are drawn and hit as their group glyph (entries of form 1, with a
    // label of their count), at or above it as the members (entries of form 2).
    static constexpr double SITE_GROUP_ZOOM = 6.0;
    // P6-05a: the cross-over zoom (screen pixels per cell) at which the
    // routes are drawn in screen space.
    static constexpr double VECTOR_ZOOM = 2.0;
    // P6-06a r2 15.1: the width (pixels) of a land mark's edge ring in the
    // smooth map, at every zoom.
    static constexpr float MARK_RING_PX = 2.0F;
    // P6-05b round 2: the screen widths (pixels) of the routes drawn in
    // screen space grow gently with the zoom, from VECTOR_ZOOM (t = 0) to
    // ROUTE_FULL_ZOOM (t = 1, log scale) and stay there: a road's core 2 to
    // 5 px in a case of 1.25 to 2 px each side, an old road's thinner, a
    // trail's dots and a sea route's dashes 2 to 3.5 px; dashes as (on,
    // off) lengths along the line, longer as the lines widen.
    static constexpr double ROUTE_FULL_ZOOM = 64.0;
    struct RouteWidths {
        float t = 0.0F;          // 0 at VECTOR_ZOOM, 1 at ROUTE_FULL_ZOOM and above
        float core = 2.0F;       // a road's core
        float casing = 4.5F;     // a road's case, whole width (core + two sides)
        float old_core = 1.5F;   // an old road's core
        float old_case = 3.5F;   // an old road's case, whole width
        float sea = 2.0F;        // a sea route's dashes and stub
        float trail = 2.0F;      // a trail's dots (square: as long as wide)
        float dash_on = 8.0F;    // old roads and sea routes
        float dash_off = 4.0F;
    };
    [[nodiscard]] static RouteWidths route_widths(double zoom) noexcept;
    // P6-06a r2 15.2: the dashes of a ferry crossing stroke of screen length
    // length (pixels) at a zoom, as (from, to) distances along the stroke,
    // measured from its start: U = length - zoom, from zoom / 2 on, k dashes
    // of D = dash with gaps (U - k D) / (k - 1) when U >= 3 D (k = floor((U +
    // D) / (2 D))), two dashes of U / 4 at 0 and 3 U / 4 when U >= 4, else one
    // over U (none when U <= 0).
    [[nodiscard]] static std::vector<std::pair<float, float>> ferry_dash_spans(float length, float zoom, float dash);
    // P6-05b: the zoom range (screen pixels per cell) and the cells of
    // apron around each smooth tile.
    static constexpr double MIN_ZOOM = 1.0 / 64.0;
    static constexpr double MAX_ZOOM = 512.0;
    static constexpr int32_t SMOOTH_APRON = 7;  // round 2: the long filter of the coast reaches 6 cells
    // P6-05b: border line widths (pixels) in the smooth map: at VECTOR_ZOOM
    // one cell of the raster.
    static constexpr float BORDER_REALM_PX = 2.0F;
    static constexpr float BORDER_INNER_PX = 2.0F;
    LayerMapView() = default;
    ~LayerMapView() override;

    void _draw() override;
    void _gui_input(const godot::Ref<godot::InputEvent>& event) override;
    void _notification(int what);

    // --- Bound to Godot ------------------------------------------------------
    // Shows image. A new size fits the view; the same size keeps zoom and
    // pan, so switching layers of one world keeps the place.
    void set_image(const godot::Ref<godot::Image>& image);
    [[nodiscard]] godot::Ref<godot::Image> get_image() const;
    void clear_image();
    void fit_to_view();
    void set_zoom(double zoom);
    [[nodiscard]] double get_zoom() const;
    // A wheel zoom easing to its target (P6-05b); the window-fit check W2.
    [[nodiscard]] bool is_zoom_animating() const noexcept { return zoom_animating_; }
    // Where the image is drawn, in the view's coordinates; empty without one.
    [[nodiscard]] godot::Rect2 get_shown_rect() const;

    // Markers: an Array of Dictionary {x, y, glyph, fill, small} (the
    // model's get_markers()) and a Dictionary glyph name -> {radius, cells}.
    void set_markers(const godot::Array& markers, const godot::Dictionary& glyphs);
    // No markers, and the texture cache dropped (the world closed).
    void clear_markers();
    // P6-03 18: the route overlay, drawn into the map's cells: the cells
    // worldgen's draw_routes paints at scale 1 (ascending cell index of a
    // map `side` cells wide) and their colours, 3 bytes each. The tiles show
    // the image with these cells replaced, so the routes scale with the zoom
    // like the map, lie under the dimming mask and every glyph, and a change
    // uploads only the tiles it touches. Kept across set_image (every view of
    // the world); ignored while the image is not side x side. C++ only.
    void set_route_overlay(const std::vector<uint32_t>& cells, const std::vector<uint8_t>& rgb, uint32_t side);
    [[nodiscard]] std::size_t route_overlay_cells() const noexcept { return route_cells_.size(); }
    // P6-05a: the routes as strokes, drawn in screen space at or above
    // VECTOR_ZOOM (in place of the overlay's cells). C++ only.
    void set_route_strokes(const std::vector<RouteStroke>& strokes);
    // P6-08 22: the settlement plans, drawn above the land marks and routes
    // and below the markers: from PLAN_ZOOM pixels per cell every fill and
    // line of spec 21 (widths scaled by the zoom), below it the footprint
    // outlines only. nullptr or shown false draws none.
    void set_plan_shapes(std::shared_ptr<const std::vector<PlanShape>> shapes, bool shown);
    [[nodiscard]] bool plans_shown() const noexcept { return plans_shown_ && plan_shapes_ != nullptr; }
    // P6-08c 11: the veil rings of veiled plans (the Veil box).
    void set_plan_veil_shown(bool shown);
    [[nodiscard]] bool plan_veil_shown() const noexcept { return plan_veil_shown_; }
    static constexpr double PLAN_ZOOM = 6.0;
    // Whether the routes are drawn in screen space now (zoom at or above
    // VECTOR_ZOOM and strokes given); the tiles then leave out the overlay.
    [[nodiscard]] bool routes_in_screen_space() const noexcept {
        return screen_space_routes_ && zoom_ >= VECTOR_ZOOM && !route_strokes_.empty();
    }
    // Off: the routes stay in the cells at every zoom (the viewer option
    // --raster-lines, for comparison). On by default.
    void set_screen_space_routes(bool on);
    // One draw call of the screen-space routes, as _draw makes it: a
    // polyline (segments false) or pairs of points (segments true), in view
    // coordinates.
    struct RouteDrawItem {
        RouteStyle style = RouteStyle::road;
        bool casing = false;
        bool segments = false;
        float width = 0.0F;
        godot::Color colour;
        std::vector<godot::Vector2> points;
    };
    // The draw calls of the routes at the current zoom and offset; empty
    // when they are not drawn in screen space.
    [[nodiscard]] std::vector<RouteDrawItem> route_draw_items() const;
    // What the tiles show, RGB8 (without the routes in screen space): the
    // raster strip (P6-05b: below VECTOR_ZOOM or without a smooth map).
    [[nodiscard]] godot::Ref<godot::Image> get_tiles_image() const;
    // P6-05b: the smooth map (null: none; for the current image). Kept until
    // the next call; set_image uploads it with the image.
    void set_smooth_map(std::shared_ptr<const SmoothMap> map);
    void set_river_strokes(const std::vector<RiverStroke>& strokes);
    // Whether the tiles are in the smooth layout, and whether the smooth map
    // is shown now (zoom at or above VECTOR_ZOOM).
    [[nodiscard]] bool smooth_tiles() const noexcept { return smooth_tiles_; }
    [[nodiscard]] bool smooth_shown() const noexcept { return smooth_tiles_ && zoom_ >= VECTOR_ZOOM; }
    // The smooth map's colours as uploaded (without rivers and borders, the
    // land marks of the smooth view applied), RGB8; null without one.
    [[nodiscard]] godot::Ref<godot::Image> get_smooth_image() const;
    // The river lines drawn now (empty unless smooth_shown()).
    [[nodiscard]] std::vector<RouteDrawItem> river_draw_items() const;
    // The shader's parameters at the current zoom: smooth_tiles, vector_on,
    // smooth_t, zoom, and drawn_vector_on as the last _draw set it (checks).
    [[nodiscard]] godot::Dictionary get_smooth_state() const;
    // P6-05 16: the land-mark overlay, applied to the image's cells before
    // the routes: for each cell (ascending, of a map `side` cells wide) 4
    // bytes, the tint t and weight a, out = (c (16 - a) + t a + 8) div 16 per
    // channel (draw_land_marks's blend). Kept across set_image like the
    // routes; a change uploads only the tiles it touches. C++ only.
    void set_mark_overlay(const std::vector<uint32_t>& cells, const std::vector<uint8_t>& tints, uint32_t side,
                          const std::vector<MarkRing>& rings = {}, const std::vector<uint32_t>& slots = {});
    // P6-06a r2 15.1: the edge rings of the smooth map at the current zoom:
    // for each ring mark, its runs of a polyline of MARK_RING_PX along the
    // circle of radius (radius + 0.5) cells about its cell's centre (the line
    // inside it, its outer edge on the circle), each point coloured
    // land_mark_pixel(bare colour of its cell, kind, old, ring); a piece is
    // drawn only where the cell under the line is land and it, or the cell
    // just inside the line, shows that mark. Empty unless smooth_shown().
    struct MarkRingDrawItem {
        uint32_t slot = 0;
        godot::Vector2 centre;
        float radius = 0.0F;  // the circle, pixels
        float width = 0.0F;
        std::vector<godot::Vector2> points;
        std::vector<godot::Color> colours;
    };
    [[nodiscard]] std::vector<MarkRingDrawItem> mark_ring_draw_items() const;
    [[nodiscard]] const std::vector<MarkRing>& mark_rings() const noexcept { return mark_rings_; }
    [[nodiscard]] std::size_t mark_overlay_cells() const noexcept { return mark_cells_.size(); }
    // P6-09b 18: the rings of the great matter's places (the Great matter
    // box; spec 17's `render --markers --matter`): Array of {x, y, radius},
    // each the square ring of cells at that distance round the cell, in
    // MARKER_MATTER, drawn above every glyph in the order given.
    void set_matter_rings(const godot::Array& rings);
    struct MatterRingDrawItem {
        int64_t x = 0, y = 0, radius = 0;
        godot::Rect2 rect;    // the middle of the band, pixels
        float width = 0.0F;   // the band's width, pixels
    };
    // What _draw draws for them at this zoom: a band one cell wide (at least
    // 2 px) whose middle runs through the centres of the ring's cells; a ring
    // too small to see is drawn at least MATTER_RING_MIN_PX from its cell.
    [[nodiscard]] std::vector<MatterRingDrawItem> matter_ring_draw_items() const;
    static constexpr float MATTER_RING_MIN_PX = 3.0F;  // per cell of radius
    // P6-09e 19: the settlements where the great matter is heard of (the
    // same box): Array of {x, y}, each a circle round the cell in
    // MATTER_RUMOUR colour, drawn above the rings.
    void set_matter_rumours(const godot::Array& marks);
    struct MatterRumourDrawItem {
        int64_t x = 0, y = 0;
        godot::Vector2 centre;  // pixels
        float radius = 0.0F;    // pixels
        float width = 0.0F;
    };
    // A circle of 1.5 cells (at least MATTER_RUMOUR_MIN_PX) round the cell's centre.
    [[nodiscard]] std::vector<MatterRumourDrawItem> matter_rumour_draw_items() const;
    static constexpr float MATTER_RUMOUR_MIN_PX = 5.0F;
    // P6-08a 18: the land-mood overlay (HistoryState::mood_cells and
    // mood_codes), applied as mood_pixel before the land marks, in the tiles
    // and in the smooth view's colour strip.
    void set_mood_overlay(const std::vector<uint32_t>& cells, const std::vector<uint8_t>& codes, uint32_t side);
    [[nodiscard]] std::size_t mood_overlay_cells() const noexcept { return mood_cells_.size(); }
    // P6-05 15.1: whether the grouped form is shown at the current zoom.
    [[nodiscard]] bool site_groups_shown() const noexcept { return zoom_ < SITE_GROUP_ZOOM; }
    // The group labels _draw draws at the current zoom: (entry index, text),
    // one for each group entry drawn.
    [[nodiscard]] std::vector<std::pair<int64_t, std::string>> group_labels() const;
    // The image as the tiles show it (the image with the route overlay),
    // RGB8; null without an image.
    [[nodiscard]] godot::Ref<godot::Image> get_shown_image() const;
    // The centre (cx, cy) of entry index on screen, (-1, -1) when not drawn.
    [[nodiscard]] godot::Vector2i get_marker_screen_position(int64_t index) const;
    [[nodiscard]] int64_t get_hovered_marker() const { return hovered_marker_; }
    // The marker hit at a position of the view, -1 when none.
    [[nodiscard]] int64_t marker_at(godot::Vector2 position) const;

    // --- Highlight (P4-05 6.2), C++ only --------------------------------------
    // The dimming mask: one byte per cell, non-zero = dimmed; empty for none.
    void set_mask(const std::vector<uint8_t>& mask, uint32_t width, uint32_t height);
    // Frames around markers (indexes into the list of set_markers): gold
    // ones and the one place marker (-1 none).
    void set_frames(const std::vector<int64_t>& gold, int64_t place);
    // The selected event's place cell, (-1, -1) for none.
    void set_event_place(godot::Vector2i cell);
    [[nodiscard]] bool has_mask() const noexcept { return !mask_tiles_.empty(); }
    [[nodiscard]] godot::Vector2i get_event_place() const noexcept { return event_place_; }
    [[nodiscard]] const std::vector<int64_t>& gold_frames() const noexcept { return gold_frames_; }
    [[nodiscard]] int64_t place_frame() const noexcept { return place_frame_; }
    // Mask tile textures created or updated, and the time of the last
    // set_mask (nanoseconds).
    [[nodiscard]] int64_t mask_tiles_uploaded() const noexcept { return mask_tiles_uploaded_; }

    // --- Flashes (P4-06 7), C++ only -------------------------------------------
    // The model's get_flashes(): {x, y, colour, age, life}. Drawn last, above
    // the markers and the highlight: a ring centred on the cell's screen
    // centre, radius 6g + 14g age / life, width 2g, in the flash colour with
    // alpha 1 - age / life. Redraws when the list changes.
    void set_flashes(const godot::Array& flashes);
    [[nodiscard]] std::size_t flash_count() const noexcept { return flashes_.size(); }
    [[nodiscard]] int64_t last_mask_nsec() const noexcept { return last_mask_nsec_; }

    // Shows cell (x, y) at the centre of the view at the given zoom (for
    // screenshots); stops fitting.
    void centre_on(godot::Vector2 cell, double zoom);
    // The screen position of the centre of cell (x, y) in the view.
    [[nodiscard]] godot::Vector2 cell_centre_position(int64_t x, int64_t y) const;

    // --- C++ only (--bench) ----------------------------------------------------
    // Time of the marker part of the last _draw, microseconds (-1: never
    // drawn), and the number of _draw calls that drew markers.
    [[nodiscard]] int64_t last_marker_draw_usec() const noexcept { return last_marker_draw_usec_; }
    [[nodiscard]] int64_t marker_draws() const noexcept { return marker_draws_; }
    [[nodiscard]] std::size_t marker_texture_count() const noexcept { return textures_.size(); }
    // Tile textures created or updated since the view was made (P4-05 12.3).
    [[nodiscard]] int64_t tiles_uploaded() const noexcept { return tiles_uploaded_; }
    // P6-05b round 2, for --bench: the parts of the last upload_tiles call,
    // microseconds (compose: overlays and smooth strips; dirty: which tiles
    // differ; build: the tile images; update: the texture uploads).
    struct UploadTimes {
        int64_t compose = 0, dirty = 0, build = 0, update = 0;
        bool whole = false;  // every tile rebuilt
    };
    [[nodiscard]] const UploadTimes& last_upload_times() const noexcept { return upload_times_; }
    [[nodiscard]] std::size_t tile_count() const noexcept { return tiles_.size(); }
    // The glyph cell size g at a zoom (P4-04 8.4, P4-05 12.1 F1), and at the
    // current zoom.
    [[nodiscard]] static int32_t glyph_cell_size_at(double zoom) noexcept;
    [[nodiscard]] int32_t glyph_cell_size() const;

protected:
    static void _bind_methods();

private:
    [[nodiscard]] godot::Vector2i cell_at(godot::Vector2 position) const;
    void zoom_about(godot::Vector2 anchor, double factor);
    void update_hover(godot::Vector2 position);
    void apply_fit();
    void draw_marker_frame(int64_t index, godot::Color colour);

    struct GlyphCells {
        int32_t radius = 0;
        std::vector<uint8_t> cells;
    };
    struct Marker {
        int64_t x = 0, y = 0;
        std::string glyph;
        int64_t fill = -1;
        bool small = false;
        bool margin = false;  // hit one glyph cell beyond the glyph (F6)
        // P6-04 17: a derived site (type "derived"); of several hit, the
        // smallest id (the first in the list) is the one hit.
        bool derived = false;
        // P6-05 15.1: 0 always; 1 a group, drawn and hit below SITE_GROUP_ZOOM
        // only, with a label of its count; 2 a member of a group, drawn and hit
        // at or above it only.
        int form = 0;
        int64_t count = 0;
        // P5-04 11.3: the glyph's centre is this many glyph cells from the
        // cell's (a mine: 7 right, 7 up, so its town does not hide it).
        int32_t offset_x = 0, offset_y = 0;
        const GlyphCells* cells = nullptr;  // into glyphs_; null: glyph unknown
    };
    [[nodiscard]] bool marker_drawn(const Marker& marker) const;
    [[nodiscard]] static int on_top(const Marker& marker) { return draw_layer(marker.glyph); }
    [[nodiscard]] godot::Vector2i marker_centre(const Marker& marker) const;
    godot::Ref<godot::ImageTexture> glyph_texture(const Marker& marker, int32_t g);
    void update_marker_hover();

    std::map<std::string, GlyphCells> glyphs_;
    std::vector<Marker> markers_;
    void sync_route_mode();  // P6-05a: re-uploads the tiles a zoom across VECTOR_ZOOM changes
    // P6-05b
    [[nodiscard]] bool smooth_active() const noexcept;
    void compose_smooth();
    void ensure_tiles_item();
    void draw_tiles();
    std::shared_ptr<const SmoothMap> smooth_src_;
    std::vector<RiverStroke> rivers_;
    std::vector<uint8_t> mark_smooth_;   // smooth_mark_tints of the mark overlay
    std::vector<uint8_t> smooth_next_;   // 12 bytes per cell, composed
    std::vector<uint8_t> smooth_shown_;  // 12 bytes per cell, uploaded
    bool smooth_tiles_ = false;
    godot::RID tiles_ci_;
    godot::Ref<godot::ShaderMaterial> smooth_material_;
    bool last_vector_on_ = false;
    float last_smooth_t_ = 0.0F;
    // Wheel zoom eased over a few frames (P6-05b).
    double zoom_target_ = 1.0;
    godot::Vector2 zoom_anchor_;
    bool zoom_animating_ = false;
    void stop_zoom_animation();
    std::vector<RouteStroke> route_strokes_;
    std::shared_ptr<const std::vector<PlanShape>> plan_shapes_;  // P6-08 22
    bool plan_veil_shown_ = true;  // P6-08c 11
    bool plans_shown_ = true;
    void draw_plans();
    // P6-08b L-B12: at the plan zoom with the Plans box on, the screen boxes
    // of the visible plans (the map's river lines are not drawn inside them)
    // and the plans' own river bands at their true width.
    [[nodiscard]] std::vector<godot::Rect2> plan_river_boxes() const;
    void draw_plan_rivers();
    bool tiles_vector_ = false;
    bool screen_space_routes_ = true;  // the tiles were last made without the route overlay
    std::vector<uint32_t> route_cells_;  // P6-03 18
    std::vector<uint8_t> route_rgb_;
    uint32_t route_side_ = 0;
    std::vector<uint32_t> mood_cells_;  // P6-08a 18
    std::vector<uint8_t> mood_codes_;
    uint32_t mood_side_ = 0;
    std::vector<uint32_t> mark_cells_;  // P6-05 16
    std::vector<uint8_t> mark_tints_;
    std::vector<MarkRing> mark_rings_;     // P6-06a 15.1
    struct MatterRing {
        int64_t x = 0, y = 0, radius = 0;
    };
    std::vector<MatterRing> matter_rings_;  // P6-09b 18
    std::vector<MatterRing> matter_rumours_;  // P6-09e 19 (radius unused)
    std::vector<uint32_t> mark_slot_at_;   // by map cell: the ring slot of its shown mark, UINT32_MAX none
    uint32_t mark_side_ = 0;
    std::vector<uint8_t> composed_;  // the image with the overlay, before the tile diff
    std::map<std::tuple<std::string, int64_t, int32_t>, godot::Ref<godot::ImageTexture>> textures_;
    int64_t hovered_marker_ = -1;
    godot::Vector2 mouse_position_;
    bool mouse_inside_ = false;
    int64_t last_marker_draw_usec_ = -1;
    int64_t marker_draws_ = 0;

    godot::Ref<godot::Image> image_;
    // The image as tiles (P4-05 12.3): each a TILE x TILE cell rectangle
    // (smaller at the right and bottom edges) with its RGBA8 texture, and
    // the RGB8 bytes the tiles show, to find the tiles a redraw changed.
    struct Tile {
        godot::Rect2i rect;
        godot::Ref<godot::ImageTexture> texture;
    };
    void upload_tiles(bool changed_only);
    [[nodiscard]] godot::Ref<godot::Image> tile_image(const godot::Rect2i& rect) const;
    std::vector<Tile> tiles_;
    std::vector<uint8_t> shown_;
    // The dimming mask as tiles (the same rectangles as the image's), LA8,
    // and the mask bytes they show.
    [[nodiscard]] godot::Ref<godot::Image> mask_tile_image(const godot::Rect2i& rect) const;
    std::vector<Tile> mask_tiles_;
    std::vector<uint8_t> mask_shown_;
    godot::Vector2i mask_size_;
    int64_t mask_tiles_uploaded_ = 0;
    int64_t last_mask_nsec_ = 0;
    struct FlashRing {
        int64_t x = 0, y = 0;
        int64_t colour = 0xFFFFFF;
        int64_t age = 0, life = 1;
    };
    std::vector<FlashRing> flashes_;
    std::vector<int64_t> gold_frames_;
    int64_t place_frame_ = -1;
    godot::Vector2i event_place_{-1, -1};
    // A left press not yet released: where, and whether it moved too far or
    // was a double click (no click then).
    bool pressing_ = false;
    bool press_cancelled_ = false;
    godot::Vector2 press_position_;
    int64_t tiles_uploaded_ = 0;
    UploadTimes upload_times_;
    godot::Vector2i image_size_;
    godot::Vector2 offset_;
    double zoom_ = 1.0;
    bool dragging_ = false;
    bool auto_fit_ = true;
    godot::Vector2i hovered_{-1, -1};
};

}  // namespace unmapped
