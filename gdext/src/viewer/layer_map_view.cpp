#include "viewer/layer_map_view.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/property_info.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>

#include "worldgen/inspect/markers.hpp"

namespace unmapped {

namespace {

constexpr double MIN_ZOOM = 1.0 / 64.0;
constexpr double MAX_ZOOM = 64.0;
constexpr double WHEEL_FACTOR = 1.25;
// P4-04 8.4 as changed by P4-05 12.1 F1: glyph cell size steps and the zoom
// below which small markers are left out.
constexpr double GLYPH_STEP_2 = 0.5;
constexpr double GLYPH_STEP_3 = 10.0;
constexpr double SMALL_HIDDEN_BELOW = 0.5;
// P4-05 12.3: the image is drawn as tiles of TILE x TILE cells.
constexpr int32_t TILE = 128;
// P4-05 5.5, 6.2: a click moves less than this many screen pixels; the
// dimming alpha (0.45 of 255); the frame and place colours.
constexpr float CLICK_SLOP = 4.0F;
constexpr uint8_t DIM_ALPHA = 115;
const godot::Color FRAME_GOLD(255.0F / 255.0F, 215.0F / 255.0F, 0.0F);
const godot::Color FRAME_PLACE(0.0F, 230.0F / 255.0F, 1.0F);
constexpr int32_t EVENT_PLACE_HALF = 12;  // half-size in glyph cells

}  // namespace

void LayerMapView::set_image(const godot::Ref<godot::Image>& image) {
    if (image.is_null()) {
        clear_image();
        return;
    }
    const godot::Vector2i size = image->get_size();
    const bool new_size = size != image_size_ || tiles_.empty();
    image_ = image;
    image_size_ = size;
    upload_tiles(!new_size);
    if (new_size) {
        fit_to_view();
    }
    queue_redraw();
}

void LayerMapView::upload_tiles(bool changed_only) {
    // P4-05 12.3: the image is shown as tiles of TILE x TILE cells, each its
    // own RGBA8 texture. Given the same size again (an image redrawn in
    // place), only the tiles whose bytes differ from those shown are
    // uploaded: a year change touches a few regions, while a whole-image
    // upload (4 MiB at 1024, converted from RGB8 by the engine) cost about
    // 3 ms each time and stalled for 170 ms once the renderer's staging
    // space ran out between frames.
    godot::Ref<godot::Image> source = image_;
    if (source->get_format() != godot::Image::FORMAT_RGB8 || source->has_mipmaps()) {
        source = image_->duplicate();
        source->clear_mipmaps();
        source->convert(godot::Image::FORMAT_RGB8);
        changed_only = false;
    }
    const auto width = static_cast<std::size_t>(image_size_.x);
    const auto height = static_cast<std::size_t>(image_size_.y);
    const uint8_t* bytes = source->ptr();
    // P6-05 16: the land marks tint their cells first (draw_land_marks's
    // order), then (P6-03 18) the route overlay replaces its cells' bytes.
    const bool marks = !mark_cells_.empty() && mark_side_ == width && mark_side_ == height &&
                       mark_tints_.size() == mark_cells_.size() * 4U;
    // P6-05a: at or above VECTOR_ZOOM the routes are drawn in screen space
    // and left out of the tiles.
    tiles_vector_ = routes_in_screen_space();
    const bool routes = !tiles_vector_ && !route_cells_.empty() && route_side_ == width && route_side_ == height &&
                        route_rgb_.size() == route_cells_.size() * 3U;
    if (marks || routes) {
        composed_.assign(bytes, bytes + width * height * 3U);
    }
    if (marks) {
        for (std::size_t i = 0; i < mark_cells_.size(); ++i) {
            const std::size_t at = static_cast<std::size_t>(mark_cells_[i]) * 3U;
            if (at + 3U > composed_.size()) {
                continue;
            }
            const uint8_t* t = mark_tints_.data() + i * 4U;
            const uint32_t a = t[3];
            for (std::size_t k = 0; k < 3; ++k) {
                composed_[at + k] =
                    static_cast<uint8_t>((uint32_t{composed_[at + k]} * (16U - a) + uint32_t{t[k]} * a + 8U) / 16U);
            }
        }
        bytes = composed_.data();
    }
    if (routes) {
        for (std::size_t i = 0; i < route_cells_.size(); ++i) {
            const std::size_t at = static_cast<std::size_t>(route_cells_[i]) * 3U;
            if (at + 3U <= composed_.size()) {
                composed_[at] = route_rgb_[i * 3U];
                composed_[at + 1U] = route_rgb_[i * 3U + 1U];
                composed_[at + 2U] = route_rgb_[i * 3U + 2U];
            }
        }
        bytes = composed_.data();
    }
    if (!changed_only || shown_.size() != width * height * 3U) {
        tiles_.clear();
        shown_.assign(bytes, bytes + width * height * 3U);
        for (int32_t ty = 0; ty < image_size_.y; ty += TILE) {
            for (int32_t tx = 0; tx < image_size_.x; tx += TILE) {
                Tile tile;
                tile.rect = godot::Rect2i(tx, ty, std::min(TILE, image_size_.x - tx), std::min(TILE, image_size_.y - ty));
                tile.texture = godot::ImageTexture::create_from_image(tile_image(tile.rect));
                tiles_.push_back(std::move(tile));
            }
        }
        tiles_uploaded_ += static_cast<int64_t>(tiles_.size());
        return;
    }
    const auto row_at = [width](int32_t x, int32_t y) {
        return (static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x)) * 3U;
    };
    for (Tile& tile : tiles_) {
        const auto row_bytes = static_cast<std::size_t>(tile.rect.size.x) * 3U;
        const int32_t y_end = tile.rect.position.y + tile.rect.size.y;
        bool differs = false;
        for (int32_t y = tile.rect.position.y; y < y_end && !differs; ++y) {
            const std::size_t at = row_at(tile.rect.position.x, y);
            differs = std::memcmp(bytes + at, shown_.data() + at, row_bytes) != 0;
        }
        if (!differs) {
            continue;
        }
        for (int32_t y = tile.rect.position.y; y < y_end; ++y) {
            const std::size_t at = row_at(tile.rect.position.x, y);
            std::memcpy(shown_.data() + at, bytes + at, row_bytes);
        }
        tile.texture->update(tile_image(tile.rect));
        ++tiles_uploaded_;
    }
}

godot::Ref<godot::Image> LayerMapView::tile_image(const godot::Rect2i& rect) const {
    // The RGBA8 pixels of a tile, from the bytes shown (RGB8).
    const auto width = static_cast<std::size_t>(image_size_.x);
    godot::PackedByteArray data;
    data.resize(static_cast<int64_t>(rect.size.x) * rect.size.y * 4);
    uint8_t* out = data.ptrw();
    for (int32_t y = 0; y < rect.size.y; ++y) {
        const uint8_t* in = shown_.data() + (static_cast<std::size_t>(rect.position.y + y) * width +
                                             static_cast<std::size_t>(rect.position.x)) *
                                                3U;
        for (int32_t x = 0; x < rect.size.x; ++x) {
            out[0] = in[0];
            out[1] = in[1];
            out[2] = in[2];
            out[3] = 255;
            out += 4;
            in += 3;
        }
    }
    return godot::Image::create_from_data(rect.size.x, rect.size.y, false, godot::Image::FORMAT_RGBA8, data);
}

godot::Ref<godot::Image> LayerMapView::get_image() const {
    return image_;
}

godot::Ref<godot::Image> LayerMapView::get_tiles_image() const {
    if (image_.is_null() || shown_.size() != static_cast<std::size_t>(image_size_.x) * static_cast<std::size_t>(image_size_.y) * 3U) {
        return {};
    }
    godot::PackedByteArray data;
    data.resize(static_cast<int64_t>(shown_.size()));
    std::memcpy(data.ptrw(), shown_.data(), shown_.size());
    return godot::Image::create_from_data(image_size_.x, image_size_.y, false, godot::Image::FORMAT_RGB8, data);
}

godot::Ref<godot::Image> LayerMapView::get_shown_image() const {
    if (image_.is_null() || shown_.size() != static_cast<std::size_t>(image_size_.x) * static_cast<std::size_t>(image_size_.y) * 3U) {
        return {};
    }
    godot::PackedByteArray data;
    data.resize(static_cast<int64_t>(shown_.size()));
    uint8_t* out = data.ptrw();
    std::memcpy(out, shown_.data(), shown_.size());
    // P6-05a: the raster with the overlay whatever the zoom, as worldgen
    // draws it (the tiles leave the overlay out at or above VECTOR_ZOOM).
    if (tiles_vector_ && route_side_ == static_cast<uint32_t>(image_size_.x) &&
        route_side_ == static_cast<uint32_t>(image_size_.y) && route_rgb_.size() == route_cells_.size() * 3U) {
        for (std::size_t i = 0; i < route_cells_.size(); ++i) {
            const std::size_t at = static_cast<std::size_t>(route_cells_[i]) * 3U;
            if (at + 3U <= shown_.size()) {
                std::memcpy(out + at, route_rgb_.data() + i * 3U, 3U);
            }
        }
    }
    return godot::Image::create_from_data(image_size_.x, image_size_.y, false, godot::Image::FORMAT_RGB8, data);
}

void LayerMapView::set_route_strokes(const std::vector<RouteStroke>& strokes) {
    const bool same = strokes.size() == route_strokes_.size() &&
                      std::equal(strokes.begin(), strokes.end(), route_strokes_.begin(),
                                 [](const RouteStroke& a, const RouteStroke& b) {
                                     return a.style == b.style && a.geometry == b.geometry;
                                 });
    if (same) {
        return;
    }
    route_strokes_ = strokes;
    sync_route_mode();
    queue_redraw();
}

void LayerMapView::set_screen_space_routes(bool on) {
    screen_space_routes_ = on;
    sync_route_mode();
    queue_redraw();
}

void LayerMapView::sync_route_mode() {
    if (image_.is_valid() && !tiles_.empty() && routes_in_screen_space() != tiles_vector_) {
        upload_tiles(true);
    }
}

void LayerMapView::set_route_overlay(const std::vector<uint32_t>& cells, const std::vector<uint8_t>& rgb,
                                     uint32_t side) {
    if (cells == route_cells_ && rgb == route_rgb_ && side == route_side_) {
        return;
    }
    route_cells_ = cells;
    route_rgb_ = rgb;
    route_side_ = side;
    if (image_.is_valid() && !tiles_.empty()) {
        upload_tiles(true);
        queue_redraw();
    }
}

void LayerMapView::set_mark_overlay(const std::vector<uint32_t>& cells, const std::vector<uint8_t>& tints,
                                    uint32_t side) {
    if (cells == mark_cells_ && tints == mark_tints_ && side == mark_side_) {
        return;
    }
    mark_cells_ = cells;
    mark_tints_ = tints;
    mark_side_ = side;
    if (image_.is_valid() && !tiles_.empty()) {
        upload_tiles(true);
        queue_redraw();
    }
}

void LayerMapView::clear_image() {
    image_.unref();
    tiles_.clear();
    shown_.clear();
    mask_tiles_.clear();
    mask_shown_.clear();
    mask_size_ = godot::Vector2i();
    gold_frames_.clear();
    place_frame_ = -1;
    event_place_ = godot::Vector2i(-1, -1);
    image_size_ = godot::Vector2i();
    hovered_ = godot::Vector2i(-1, -1);
    queue_redraw();
}

void LayerMapView::fit_to_view() {
    // Stays fitted through later resizes (the first layout passes give
    // temporary sizes) until the user pans or zooms.
    auto_fit_ = true;
    apply_fit();
}

void LayerMapView::apply_fit() {
    const godot::Vector2 view = get_size();
    if (image_size_.x <= 0 || image_size_.y <= 0 || view.x <= 0.0F || view.y <= 0.0F) {
        return;
    }
    const double zx = static_cast<double>(view.x) / static_cast<double>(image_size_.x);
    const double zy = static_cast<double>(view.y) / static_cast<double>(image_size_.y);
    zoom_ = std::clamp(std::min(zx, zy), MIN_ZOOM, MAX_ZOOM);
    const godot::Vector2 shown = godot::Vector2(image_size_) * static_cast<float>(zoom_);
    offset_ = (view - shown) * 0.5F;
    sync_route_mode();
    queue_redraw();
}

godot::Rect2 LayerMapView::get_shown_rect() const {
    if (tiles_.empty()) {
        return {};
    }
    return {offset_, godot::Vector2(image_size_) * static_cast<float>(zoom_)};
}

void LayerMapView::set_zoom(double zoom) {
    zoom_about(get_size() * 0.5F, zoom / zoom_);
}

double LayerMapView::get_zoom() const {
    return zoom_;
}

void LayerMapView::zoom_about(godot::Vector2 anchor, double factor) {
    auto_fit_ = false;
    const double zoom = std::clamp(zoom_ * factor, MIN_ZOOM, MAX_ZOOM);
    const auto applied = static_cast<float>(zoom / zoom_);
    offset_ = anchor - (anchor - offset_) * applied;
    zoom_ = zoom;
    sync_route_mode();
    queue_redraw();
    if (mouse_inside_) {  // P6-05 15.1: the glyph under the mouse may change form
        update_hover(mouse_position_);
    }
}

void LayerMapView::centre_on(godot::Vector2 cell, double zoom) {
    auto_fit_ = false;
    zoom_ = std::clamp(zoom, MIN_ZOOM, MAX_ZOOM);
    offset_ = get_size() * 0.5F - (cell + godot::Vector2(0.5F, 0.5F)) * static_cast<float>(zoom_);
    sync_route_mode();
    queue_redraw();
    if (mouse_inside_) {
        update_hover(mouse_position_);
    }
}

godot::Vector2 LayerMapView::cell_centre_position(int64_t x, int64_t y) const {
    return {static_cast<float>(static_cast<double>(offset_.x) + (static_cast<double>(x) + 0.5) * zoom_),
            static_cast<float>(static_cast<double>(offset_.y) + (static_cast<double>(y) + 0.5) * zoom_)};
}

godot::Vector2i LayerMapView::cell_at(godot::Vector2 position) const {
    if (tiles_.empty()) {
        return {-1, -1};
    }
    const godot::Vector2 local = (position - offset_) / static_cast<float>(zoom_);
    const auto x = static_cast<int32_t>(std::floor(local.x));
    const auto y = static_cast<int32_t>(std::floor(local.y));
    if (x < 0 || y < 0 || x >= image_size_.x || y >= image_size_.y) {
        return {-1, -1};
    }
    return {x, y};
}

void LayerMapView::update_hover(godot::Vector2 position) {
    mouse_position_ = position;
    mouse_inside_ = true;
    const godot::Vector2i cell = cell_at(position);
    if (cell != hovered_) {
        hovered_ = cell;
        emit_signal("cell_hovered", cell.x, cell.y);
    }
    update_marker_hover();
}

void LayerMapView::update_marker_hover() {
    const int64_t hit = mouse_inside_ ? marker_at(mouse_position_) : -1;
    if (hit != hovered_marker_) {
        hovered_marker_ = hit;
        emit_signal("marker_hovered", hit);
    }
}

void LayerMapView::_draw() {
    if (tiles_.empty()) {
        return;
    }
    const auto z = static_cast<float>(zoom_);
    for (const Tile& tile : tiles_) {
        // Tile edges at offset + cell * zoom, so neighbours meet exactly.
        const godot::Vector2 from = offset_ + godot::Vector2(tile.rect.position) * z;
        const godot::Vector2 to = offset_ + godot::Vector2(tile.rect.position + tile.rect.size) * z;
        draw_texture_rect(tile.texture, godot::Rect2(from, to - from), false);
    }
    // P6-05a: the routes in screen space, under the mask and the glyphs.
    for (const RouteDrawItem& item : route_draw_items()) {
        godot::PackedVector2Array points;
        points.resize(static_cast<int64_t>(item.points.size()));
        std::copy(item.points.begin(), item.points.end(), points.ptrw());
        if (item.segments) {
            draw_multiline(points, item.colour, item.width, true);
        } else {
            draw_polyline(points, item.colour, item.width, true);
        }
    }
    // P4-05 6.2 item 1: the dimming mask, when it fits the image.
    if (mask_size_ == image_size_) {
        for (const Tile& tile : mask_tiles_) {
            const godot::Vector2 from = offset_ + godot::Vector2(tile.rect.position) * z;
            const godot::Vector2 to = offset_ + godot::Vector2(tile.rect.position + tile.rect.size) * z;
            draw_texture_rect(tile.texture, godot::Rect2(from, to - from), false);
        }
    }
    const int32_t g = glyph_cell_size();
    const int32_t half = g / 2;
    if (!markers_.empty()) {
        const auto start = static_cast<int64_t>(godot::Time::get_singleton()->get_ticks_usec());
        // Towers last, above every other entry (P5-04a: a tower in the wild
        // one cell from a town was hidden under the town's glyph); the
        // tower glyph is narrow, so the town stays visible around it.
        for (int layer = 0; layer < DRAW_LAYERS; ++layer) {
        for (const Marker& marker : markers_) {
            if (!marker_drawn(marker) || on_top(marker) != layer) {
                continue;
            }
            const godot::Ref<godot::ImageTexture> texture = glyph_texture(marker, g);
            if (texture.is_null()) {
                continue;
            }
            const godot::Vector2i c = marker_centre(marker);
            const int32_t r = marker.cells->radius;
            draw_texture(texture, godot::Vector2(static_cast<float>(c.x - r * g - half),
                                                 static_cast<float>(c.y - r * g - half)));
        }
        }
        // P6-05 16: the count beside each group glyph drawn.
        const godot::Ref<godot::Font> font = get_theme_default_font();
        const int32_t font_size = get_theme_default_font_size();
        for (const auto& [index, label] : group_labels()) {
            const Marker& marker = markers_[static_cast<std::size_t>(index)];
            const godot::Vector2i c = marker_centre(marker);
            const int32_t r = marker.cells->radius;
            if (font.is_valid()) {
                const godot::Vector2 at(static_cast<float>(c.x + r * g + half + 2),
                                        static_cast<float>(c.y) + static_cast<float>(font_size) * 0.35F);
                draw_string_outline(font, at, godot::String(label.c_str()), godot::HORIZONTAL_ALIGNMENT_LEFT, -1.0F,
                                    font_size, 4, godot::Color(1, 1, 1));
                draw_string(font, at, godot::String(label.c_str()), godot::HORIZONTAL_ALIGNMENT_LEFT, -1.0F, font_size,
                            godot::Color(0, 0, 0));
            }
        }
        last_marker_draw_usec_ = static_cast<int64_t>(godot::Time::get_singleton()->get_ticks_usec()) - start;
        ++marker_draws_;
    }
    // 6.2 item 3: frames; item 4: the event place.
    for (const int64_t index : gold_frames_) {
        draw_marker_frame(index, FRAME_GOLD);
    }
    if (place_frame_ >= 0) {
        draw_marker_frame(place_frame_, FRAME_PLACE);
    }
    if (event_place_.x >= 0 && event_place_.y >= 0 && event_place_.x < image_size_.x && event_place_.y < image_size_.y) {
        const double cx = std::floor(static_cast<double>(offset_.x) + (static_cast<double>(event_place_.x) + 0.5) * zoom_);
        const double cy = std::floor(static_cast<double>(offset_.y) + (static_cast<double>(event_place_.y) + 0.5) * zoom_);
        const auto r = static_cast<float>(EVENT_PLACE_HALF * g);
        const godot::Vector2 c(static_cast<float>(cx), static_cast<float>(cy));
        // A 2 px line centred on the square's edge: white at half-size r,
        // black just outside it.
        draw_rect(godot::Rect2(c - godot::Vector2(r, r), godot::Vector2(2.0F * r, 2.0F * r)), godot::Color(1, 1, 1),
                  false, 2.0F);
        draw_rect(godot::Rect2(c - godot::Vector2(r + 2.0F, r + 2.0F), godot::Vector2(2.0F * r + 4.0F, 2.0F * r + 4.0F)),
                  godot::Color(0, 0, 0), false, 2.0F);
    }
    // P4-06 7: the flashes, last.
    for (const FlashRing& f : flashes_) {
        if (f.x < 0 || f.y < 0 || f.x >= image_size_.x || f.y >= image_size_.y || f.life <= 0) {
            continue;
        }
        const double t = std::clamp(static_cast<double>(f.age) / static_cast<double>(f.life), 0.0, 1.0);
        const double cx = std::floor(static_cast<double>(offset_.x) + (static_cast<double>(f.x) + 0.5) * zoom_);
        const double cy = std::floor(static_cast<double>(offset_.y) + (static_cast<double>(f.y) + 0.5) * zoom_);
        const double radius = (6.0 + 14.0 * t) * static_cast<double>(g);
        godot::Color colour(static_cast<float>((f.colour >> 16) & 0xFF) / 255.0F,
                            static_cast<float>((f.colour >> 8) & 0xFF) / 255.0F,
                            static_cast<float>(f.colour & 0xFF) / 255.0F, static_cast<float>(1.0 - t));
        draw_arc(godot::Vector2(static_cast<float>(cx), static_cast<float>(cy)), static_cast<float>(radius), 0.0F,
                 6.2831853F, 48, colour, static_cast<float>(2 * g), true);
    }
}

void LayerMapView::set_flashes(const godot::Array& flashes) {
    if (flashes_.empty() && flashes.is_empty()) {
        return;
    }
    flashes_.clear();
    flashes_.reserve(static_cast<std::size_t>(flashes.size()));
    for (int64_t i = 0; i < flashes.size(); ++i) {
        const godot::Dictionary f = flashes[i];
        flashes_.push_back(FlashRing{f.get("x", int64_t{-1}), f.get("y", int64_t{-1}),
                                     f.get("colour", int64_t{0xFFFFFF}), f.get("age", int64_t{0}),
                                     f.get("life", int64_t{1})});
    }
    queue_redraw();
}

void LayerMapView::draw_marker_frame(int64_t index, godot::Color colour) {
    if (index < 0 || static_cast<std::size_t>(index) >= markers_.size()) {
        return;
    }
    const Marker& marker = markers_[static_cast<std::size_t>(index)];
    if (!marker_drawn(marker)) {
        return;
    }
    const int32_t g = glyph_cell_size();
    const int32_t half = g / 2;
    const godot::Vector2i c = marker_centre(marker);
    const int32_t r = marker.cells->radius;
    // The glyph covers [c - r g - half, c - r g - half + (2r + 1) g); the
    // frame is a 2 px line just outside it.
    const auto x0 = static_cast<float>(c.x - r * g - half);
    const auto y0 = static_cast<float>(c.y - r * g - half);
    const auto side = static_cast<float>((2 * r + 1) * g);
    draw_rect(godot::Rect2(x0 - 1.0F, y0 - 1.0F, side + 2.0F, side + 2.0F), colour, false, 2.0F);
}

// --- Routes in screen space (P6-05a) -------------------------------------------

namespace {

godot::Color colour_of(worldgen::inspect::Rgb c) {
    return {static_cast<float>(c.r) / 255.0F, static_cast<float>(c.g) / 255.0F, static_cast<float>(c.b) / 255.0F};
}

// A stroke's points on screen, with each point's water flag: points closer
// than one pixel to the last one kept are dropped (the last point and a
// change of the flag are always kept).
void to_screen(const RouteGeometry& g, godot::Vector2 offset, float z, std::vector<godot::Vector2>& points,
               std::vector<uint8_t>& wet) {
    points.clear();
    wet.clear();
    const std::size_t n = g.x.size();
    for (std::size_t i = 0; i < n; ++i) {
        const godot::Vector2 p(offset.x + g.x[i] * z, offset.y + g.y[i] * z);
        const bool keep = points.empty() || i + 1 == n || g.wet[i] != wet.back() ||
                          (p - points.back()).length_squared() >= 1.0F;
        if (keep) {
            points.push_back(p);
            wet.push_back(g.wet[i]);
        }
    }
}

// The dashes of a line as pairs of points: on, off lengths along it,
// starting with a dash; with solid_wet, every segment between two water
// points is drawn whole.
void dashes(const std::vector<godot::Vector2>& points, const std::vector<uint8_t>& wet, float on, float off,
            bool solid_wet, std::vector<godot::Vector2>& out) {
    const float period = on + off;
    float phase = 0.0F;
    for (std::size_t i = 0; i + 1 < points.size(); ++i) {
        const godot::Vector2 a = points[i];
        const godot::Vector2 b = points[i + 1];
        const float length = (b - a).length();
        if (length <= 0.0F) {
            continue;
        }
        if (solid_wet && wet[i] != 0U && wet[i + 1] != 0U) {
            out.push_back(a);
            out.push_back(b);
            phase = std::fmod(phase + length, period);
            continue;
        }
        float t = 0.0F;
        while (t < length) {
            const bool in_dash = phase < on;
            const float step = std::min(in_dash ? on - phase : period - phase, length - t);
            if (in_dash) {
                out.push_back(a + (b - a) * (t / length));
                out.push_back(a + (b - a) * ((t + step) / length));
            }
            t += step;
            phase += step;
            if (phase >= period) {
                phase -= period;
            }
        }
    }
}

}  // namespace

std::vector<LayerMapView::RouteDrawItem> LayerMapView::route_draw_items() const {
    using worldgen::inspect::Rgb;
    std::vector<RouteDrawItem> out;
    if (!routes_in_screen_space() || tiles_.empty()) {
        return out;
    }
    const auto z = static_cast<float>(zoom_);
    const int32_t g = glyph_cell_size();
    const godot::Vector2 size = get_size();
    // The view in cells, widened by the widest stroke and a sea route's stub.
    const float margin =
        (ROUTE_CASE_PX + static_cast<float>(worldgen::inspect::SITE_GLYPH_OFFSET * g)) / z + 1.0F;
    const float vx0 = -offset_.x / z - margin;
    const float vy0 = -offset_.y / z - margin;
    const float vx1 = (size.x - offset_.x) / z + margin;
    const float vy1 = (size.y - offset_.y) / z + margin;
    const auto visible = [&](const RouteGeometry& geo) {
        return !geo.x.empty() && geo.x1 >= vx0 && geo.x0 <= vx1 && geo.y1 >= vy0 && geo.y0 <= vy1;
    };
    const auto item = [](RouteStyle style, bool casing, bool segments, float width, Rgb colour) {
        RouteDrawItem i;
        i.style = style;
        i.casing = casing;
        i.segments = segments;
        i.width = width;
        i.colour = colour_of(colour);
        return i;
    };
    std::vector<godot::Vector2> points;
    std::vector<uint8_t> wet;
    // 1. Old roads: the case then the core, dashed on land, solid on water.
    {
        RouteDrawItem casing = item(RouteStyle::old_road, true, true, ROUTE_CASE_PX, worldgen::inspect::ROUTE_OLD_ROAD_EDGE);
        RouteDrawItem core = item(RouteStyle::old_road, false, true, ROUTE_CORE_PX, worldgen::inspect::ROUTE_OLD_ROAD);
        for (const RouteStroke& s : route_strokes_) {
            if (s.style == RouteStyle::old_road && s.geometry && visible(*s.geometry)) {
                to_screen(*s.geometry, offset_, z, points, wet);
                dashes(points, wet, ROUTE_DASH_ON_PX, ROUTE_DASH_OFF_PX, true, core.points);
            }
        }
        casing.points = core.points;
        if (!core.points.empty()) {
            out.push_back(std::move(casing));
            out.push_back(std::move(core));
        }
    }
    // 2. Sea routes: dashes, and from each end a solid stub down to the
    // harbour glyph (SITE_GLYPH_OFFSET glyph cells, as the glyph is placed).
    {
        RouteDrawItem dash = item(RouteStyle::sea, false, true, ROUTE_SEA_PX, worldgen::inspect::ROUTE_SEA);
        RouteDrawItem stub = item(RouteStyle::sea_stub, false, true, ROUTE_SEA_PX, worldgen::inspect::ROUTE_SEA);
        const auto down = static_cast<float>(worldgen::inspect::SITE_GLYPH_OFFSET * g);
        for (const RouteStroke& s : route_strokes_) {
            if (!s.geometry || !visible(*s.geometry)) {
                continue;
            }
            if (s.style == RouteStyle::sea) {
                to_screen(*s.geometry, offset_, z, points, wet);
                dashes(points, wet, ROUTE_DASH_ON_PX, ROUTE_DASH_OFF_PX, false, dash.points);
            } else if (s.style == RouteStyle::sea_stub) {
                const godot::Vector2 p(offset_.x + s.geometry->x[0] * z, offset_.y + s.geometry->y[0] * z);
                stub.points.push_back(p);
                stub.points.push_back(p + godot::Vector2(0.0F, down));
            }
        }
        if (!dash.points.empty()) {
            out.push_back(std::move(dash));
        }
        if (!stub.points.empty()) {
            out.push_back(std::move(stub));
        }
    }
    // 3. Trails: dots.
    {
        RouteDrawItem dots = item(RouteStyle::trail, false, true, ROUTE_TRAIL_PX, worldgen::inspect::ROUTE_TRAIL);
        for (const RouteStroke& s : route_strokes_) {
            if (s.style == RouteStyle::trail && s.geometry && visible(*s.geometry)) {
                to_screen(*s.geometry, offset_, z, points, wet);
                dashes(points, wet, ROUTE_DOT_PX, ROUTE_DOT_PX, false, dots.points);
            }
        }
        if (!dots.points.empty()) {
            out.push_back(std::move(dots));
        }
    }
    // 4, 5. Roads: every case (in the bridge colour where the road is over
    // water), then every core, so roads that meet or run together merge.
    {
        std::vector<RouteDrawItem> cores;
        for (const RouteStroke& s : route_strokes_) {
            if (s.style != RouteStyle::road || !s.geometry || !visible(*s.geometry)) {
                continue;
            }
            to_screen(*s.geometry, offset_, z, points, wet);
            if (points.size() < 2) {
                continue;
            }
            // The case in runs of one water flag (a segment is over water
            // when both its ends are).
            std::size_t start = 0;
            while (start + 1 < points.size()) {
                const bool bridge = wet[start] != 0U && wet[start + 1] != 0U;
                std::size_t end = start + 1;
                while (end + 1 < points.size() && (wet[end] != 0U && wet[end + 1] != 0U) == bridge) {
                    ++end;
                }
                RouteDrawItem run = item(RouteStyle::road, true, false, ROUTE_CASE_PX,
                                         bridge ? worldgen::inspect::ROUTE_BRIDGE_EDGE : worldgen::inspect::ROUTE_ROAD_EDGE);
                run.points.assign(points.begin() + static_cast<std::ptrdiff_t>(start),
                                  points.begin() + static_cast<std::ptrdiff_t>(end) + 1);
                out.push_back(std::move(run));
                start = end;
            }
            RouteDrawItem core = item(RouteStyle::road, false, false, ROUTE_CORE_PX, worldgen::inspect::ROUTE_ROAD_CORE);
            core.points = points;
            cores.push_back(std::move(core));
        }
        for (RouteDrawItem& c : cores) {
            out.push_back(std::move(c));
        }
    }
    return out;
}

// --- Highlight (P4-05 6.2) -----------------------------------------------------

void LayerMapView::set_mask(const std::vector<uint8_t>& mask, uint32_t width, uint32_t height) {
    const int64_t start = static_cast<int64_t>(godot::Time::get_singleton()->get_ticks_usec());
    if (mask.empty() || width == 0 || height == 0 ||
        mask.size() != static_cast<std::size_t>(width) * static_cast<std::size_t>(height)) {
        mask_tiles_.clear();
        mask_shown_.clear();
        mask_size_ = godot::Vector2i();
        queue_redraw();
        last_mask_nsec_ = (static_cast<int64_t>(godot::Time::get_singleton()->get_ticks_usec()) - start) * 1000;
        return;
    }
    const godot::Vector2i size(static_cast<int32_t>(width), static_cast<int32_t>(height));
    if (size != mask_size_ || mask_tiles_.empty()) {
        mask_size_ = size;
        mask_shown_ = mask;
        mask_tiles_.clear();
        for (int32_t ty = 0; ty < size.y; ty += TILE) {
            for (int32_t tx = 0; tx < size.x; tx += TILE) {
                Tile tile;
                tile.rect = godot::Rect2i(tx, ty, std::min(TILE, size.x - tx), std::min(TILE, size.y - ty));
                tile.texture = godot::ImageTexture::create_from_image(mask_tile_image(tile.rect));
                mask_tiles_.push_back(std::move(tile));
            }
        }
        mask_tiles_uploaded_ += static_cast<int64_t>(mask_tiles_.size());
    } else {
        for (Tile& tile : mask_tiles_) {
            bool differs = false;
            const int32_t y_end = tile.rect.position.y + tile.rect.size.y;
            const auto row_bytes = static_cast<std::size_t>(tile.rect.size.x);
            for (int32_t y = tile.rect.position.y; y < y_end && !differs; ++y) {
                const std::size_t at = static_cast<std::size_t>(y) * width + static_cast<std::size_t>(tile.rect.position.x);
                differs = std::memcmp(mask.data() + at, mask_shown_.data() + at, row_bytes) != 0;
            }
            if (!differs) {
                continue;
            }
            for (int32_t y = tile.rect.position.y; y < y_end; ++y) {
                const std::size_t at = static_cast<std::size_t>(y) * width + static_cast<std::size_t>(tile.rect.position.x);
                std::memcpy(mask_shown_.data() + at, mask.data() + at, row_bytes);
            }
            tile.texture->update(mask_tile_image(tile.rect));
            ++mask_tiles_uploaded_;
        }
    }
    queue_redraw();
    last_mask_nsec_ = (static_cast<int64_t>(godot::Time::get_singleton()->get_ticks_usec()) - start) * 1000;
}

godot::Ref<godot::Image> LayerMapView::mask_tile_image(const godot::Rect2i& rect) const {
    const auto width = static_cast<std::size_t>(mask_size_.x);
    godot::PackedByteArray data;
    data.resize(static_cast<int64_t>(rect.size.x) * rect.size.y * 2);
    uint8_t* out = data.ptrw();
    for (int32_t y = 0; y < rect.size.y; ++y) {
        const uint8_t* in = mask_shown_.data() + static_cast<std::size_t>(rect.position.y + y) * width +
                            static_cast<std::size_t>(rect.position.x);
        for (int32_t x = 0; x < rect.size.x; ++x) {
            out[0] = 0;
            out[1] = in[x] != 0 ? DIM_ALPHA : 0;
            out += 2;
        }
    }
    return godot::Image::create_from_data(rect.size.x, rect.size.y, false, godot::Image::FORMAT_LA8, data);
}

void LayerMapView::set_frames(const std::vector<int64_t>& gold, int64_t place) {
    if (gold == gold_frames_ && place == place_frame_) {
        return;
    }
    gold_frames_ = gold;
    place_frame_ = place;
    queue_redraw();
}

void LayerMapView::set_event_place(godot::Vector2i cell) {
    if (cell == event_place_) {
        return;
    }
    event_place_ = cell;
    queue_redraw();
}

// --- Markers (P4-04 8.4, 8.5) ------------------------------------------------

void LayerMapView::set_markers(const godot::Array& markers, const godot::Dictionary& glyphs) {
    const godot::Array names = glyphs.keys();
    for (int64_t i = 0; i < names.size(); ++i) {
        const godot::String name = names[i];
        const godot::CharString utf8 = name.utf8();
        const std::string key(utf8.get_data(), static_cast<std::size_t>(utf8.length()));
        if (glyphs_.count(key) != 0) {
            continue;
        }
        const godot::Dictionary glyph = glyphs[name];
        const godot::PackedByteArray cells = glyph.get("cells", godot::PackedByteArray());
        const int64_t radius = glyph.get("radius", int64_t{-1});
        const int64_t side = 2 * radius + 1;
        if (radius < 0 || radius > 64 || cells.size() != side * side) {
            continue;
        }
        GlyphCells entry;
        entry.radius = static_cast<int32_t>(radius);
        entry.cells.assign(cells.ptr(), cells.ptr() + cells.size());
        glyphs_.emplace(key, std::move(entry));
    }
    markers_.clear();
    markers_.reserve(static_cast<std::size_t>(markers.size()));
    for (int64_t i = 0; i < markers.size(); ++i) {
        const godot::Dictionary entry = markers[i];
        Marker marker;
        marker.x = entry.get("x", int64_t{0});
        marker.y = entry.get("y", int64_t{0});
        const godot::CharString glyph = godot::String(entry.get("glyph", godot::String())).utf8();
        marker.glyph.assign(glyph.get_data(), static_cast<std::size_t>(glyph.length()));
        marker.fill = entry.get("fill", int64_t{-1});
        marker.small = entry.get("small", false);
        // P4-05 12.1 F6: small entries and passes are hit one glyph cell
        // beyond their glyph too.
        marker.margin = marker.small || marker.glyph == "pass";
        const godot::String type = entry.get("type", godot::String());
        marker.derived = type == "derived" || type == "group";  // P6-05 15.1: a group is a derived glyph
        marker.form = static_cast<int>(int64_t(entry.get("form", int64_t{0})));
        marker.count = entry.get("count", int64_t{0});
        const int64_t ox = entry.get("offset_x", int64_t{0});
        const int64_t oy = entry.get("offset_y", int64_t{0});
        marker.offset_x = static_cast<int32_t>(std::clamp<int64_t>(ox, -64, 64));
        marker.offset_y = static_cast<int32_t>(std::clamp<int64_t>(oy, -64, 64));
        const auto it = glyphs_.find(marker.glyph);
        marker.cells = it != glyphs_.end() ? &it->second : nullptr;
        markers_.push_back(std::move(marker));
    }
    queue_redraw();
    update_marker_hover();
}

void LayerMapView::clear_markers() {
    // P6-03 18: the route overlay goes with the world's markers.
    route_cells_.clear();
    route_rgb_.clear();
    route_side_ = 0;
    route_strokes_.clear();  // P6-05a
    mark_cells_.clear();  // P6-05 16
    mark_tints_.clear();
    mark_side_ = 0;
    composed_.clear();
    markers_.clear();
    textures_.clear();
    glyphs_.clear();
    queue_redraw();
    update_marker_hover();
}

std::vector<std::pair<int64_t, std::string>> LayerMapView::group_labels() const {
    std::vector<std::pair<int64_t, std::string>> out;
    for (std::size_t i = 0; i < markers_.size(); ++i) {
        const Marker& marker = markers_[i];
        if (marker.form == 1 && marker_drawn(marker)) {
            out.emplace_back(static_cast<int64_t>(i), std::to_string(marker.count));
        }
    }
    return out;
}

int32_t LayerMapView::glyph_cell_size_at(double zoom) noexcept {
    return zoom < GLYPH_STEP_2 ? 1 : zoom < GLYPH_STEP_3 ? 2 : 3;
}

int32_t LayerMapView::glyph_cell_size() const {
    return glyph_cell_size_at(zoom_);
}

bool LayerMapView::marker_drawn(const Marker& marker) const {
    return !tiles_.empty() && marker.cells != nullptr && !(marker.small && zoom_ < SMALL_HIDDEN_BELOW) &&
           !(marker.form == 1 && zoom_ >= SITE_GROUP_ZOOM) && !(marker.form == 2 && zoom_ < SITE_GROUP_ZOOM);
}

godot::Vector2i LayerMapView::marker_centre(const Marker& marker) const {
    const double cx = std::floor(static_cast<double>(offset_.x) + (static_cast<double>(marker.x) + 0.5) * zoom_);
    const double cy = std::floor(static_cast<double>(offset_.y) + (static_cast<double>(marker.y) + 0.5) * zoom_);
    const int32_t g = glyph_cell_size();
    return {static_cast<int32_t>(cx) + marker.offset_x * g, static_cast<int32_t>(cy) + marker.offset_y * g};
}

godot::Ref<godot::ImageTexture> LayerMapView::glyph_texture(const Marker& marker, int32_t g) {
    const auto key = std::make_tuple(marker.glyph, marker.fill, g);
    const auto found = textures_.find(key);
    if (found != textures_.end()) {
        return found->second;
    }
    const GlyphCells& glyph = *marker.cells;
    const int32_t side = 2 * glyph.radius + 1;
    const int32_t size = side * g;
    godot::PackedByteArray data;
    data.resize(static_cast<int64_t>(size) * size * 4);
    uint8_t* out = data.ptrw();
    std::fill(out, out + data.size(), uint8_t{0});
    const auto channel = [](int64_t rgb, int shift) { return static_cast<uint8_t>((rgb >> shift) & 0xFF); };
    for (int32_t row = 0; row < side; ++row) {
        for (int32_t col = 0; col < side; ++col) {
            const uint8_t cls = glyph.cells[static_cast<std::size_t>(row) * static_cast<std::size_t>(side) +
                                            static_cast<std::size_t>(col)];
            std::array<uint8_t, 4> rgba{0, 0, 0, 0};
            if (cls == 1) {
                rgba = {240, 240, 240, 255};  // MARKER_HALO
            } else if (cls == 2) {
                const int64_t fill = marker.fill < 0 ? 0xA0A0A0 : marker.fill;
                rgba = {channel(fill, 16), channel(fill, 8), channel(fill, 0), 255};
            } else if (cls == 3) {
                rgba = {0, 0, 0, 255};  // MARKER_INK
            } else {
                continue;  // 0 none, 4 interior: the map shows
            }
            for (int32_t py = row * g; py < (row + 1) * g; ++py) {
                for (int32_t px = col * g; px < (col + 1) * g; ++px) {
                    uint8_t* p = out + (static_cast<int64_t>(py) * size + px) * 4;
                    std::copy(rgba.begin(), rgba.end(), p);
                }
            }
        }
    }
    const godot::Ref<godot::Image> image =
        godot::Image::create_from_data(size, size, false, godot::Image::FORMAT_RGBA8, data);
    godot::Ref<godot::ImageTexture> texture = godot::ImageTexture::create_from_image(image);
    textures_.emplace(key, texture);
    return texture;
}

godot::Vector2i LayerMapView::get_marker_screen_position(int64_t index) const {
    if (index < 0 || static_cast<std::size_t>(index) >= markers_.size() ||
        !marker_drawn(markers_[static_cast<std::size_t>(index)])) {
        return {-1, -1};
    }
    return marker_centre(markers_[static_cast<std::size_t>(index)]);
}

int64_t LayerMapView::marker_at(godot::Vector2 position) const {
    if (markers_.empty() || tiles_.empty()) {
        return -1;
    }
    const int32_t g = glyph_cell_size();
    const int32_t half = g / 2;
    const auto px = static_cast<int64_t>(std::floor(position.x));
    const auto py = static_cast<int64_t>(std::floor(position.y));
    // floor division for negative offsets
    const auto cell_of = [g](int64_t d) {
        return d >= 0 ? d / g : -((-d + g - 1) / g);
    };
    // The topmost first: the towers (drawn last), then the artifacts, the
    // order seats, the guild houses, the shrines and temples, then the rest, each in reverse
    // list order (draw_layer). P6-04 17: the derived sites, first in the
    // list and below every other glyph, are hit last; of several, the one
    // first in the list (the smallest id).
    int64_t derived_hit = -1;
    for (std::size_t k = static_cast<std::size_t>(DRAW_LAYERS) * markers_.size(); k-- > 0;) {
        const std::size_t i = k % markers_.size();
        const Marker& marker = markers_[i];
        if (!marker_drawn(marker) || on_top(marker) != static_cast<int>(k / markers_.size())) {
            continue;
        }
        const godot::Vector2i c = marker_centre(marker);
        const int64_t dx = cell_of(px - c.x + half);
        const int64_t dy = cell_of(py - c.y + half);
        const int64_t r = marker.cells->radius;
        const int64_t reach = marker.margin ? 1 : 0;  // F6: Chebyshev margin in glyph cells
        if (dx < -r - reach || dx > r + reach || dy < -r - reach || dy > r + reach) {
            continue;
        }
        const auto side = static_cast<std::size_t>(2 * r + 1);
        const auto cell_set = [&](int64_t cx, int64_t cy) {
            return cx >= -r && cx <= r && cy >= -r && cy <= r &&
                   marker.cells->cells[static_cast<std::size_t>(cy + r) * side + static_cast<std::size_t>(cx + r)] != 0;
        };
        bool hit = cell_set(dx, dy);
        for (int64_t ny = dy - reach; ny <= dy + reach && !hit; ++ny) {
            for (int64_t nx = dx - reach; nx <= dx + reach && !hit; ++nx) {
                hit = cell_set(nx, ny);
            }
        }
        if (hit) {
            if (!marker.derived) {
                return derived_hit >= 0 ? derived_hit : static_cast<int64_t>(i);
            }
            derived_hit = static_cast<int64_t>(i);
        }
    }
    return derived_hit;
}

void LayerMapView::_gui_input(const godot::Ref<godot::InputEvent>& event) {
    const godot::Ref<godot::InputEventMouseButton> button = event;
    if (button.is_valid()) {
        const auto index = button->get_button_index();
        if (button->is_pressed() && index == godot::MOUSE_BUTTON_WHEEL_UP) {
            zoom_about(button->get_position(), WHEEL_FACTOR);
            accept_event();
        } else if (button->is_pressed() && index == godot::MOUSE_BUTTON_WHEEL_DOWN) {
            zoom_about(button->get_position(), 1.0 / WHEEL_FACTOR);
            accept_event();
        } else if (index == godot::MOUSE_BUTTON_LEFT || index == godot::MOUSE_BUTTON_MIDDLE) {
            if (button->is_pressed() && button->is_double_click()) {
                fit_to_view();
            }
            dragging_ = button->is_pressed();
            accept_event();
            // P4-05 5.5: a left press and release without a drag is a click.
            if (index == godot::MOUSE_BUTTON_LEFT) {
                if (button->is_pressed()) {
                    pressing_ = true;
                    press_cancelled_ = button->is_double_click();
                    press_position_ = button->get_position();
                } else if (pressing_) {
                    pressing_ = false;
                    const bool moved = (button->get_position() - press_position_).length() >= CLICK_SLOP;
                    if (!press_cancelled_ && !moved) {
                        update_hover(button->get_position());
                        const godot::Vector2i cell = cell_at(button->get_position());
                        emit_signal("cell_clicked", cell.x, cell.y, marker_at(button->get_position()));
                        return;
                    }
                }
            }
        }
        update_hover(button->get_position());
        return;
    }
    const godot::Ref<godot::InputEventMouseMotion> motion = event;
    if (motion.is_valid()) {
        if (pressing_ && (motion->get_position() - press_position_).length() >= CLICK_SLOP) {
            press_cancelled_ = true;
        }
        if (dragging_) {
            auto_fit_ = false;
            offset_ += motion->get_relative();
            queue_redraw();
            accept_event();
        }
        update_hover(motion->get_position());
    }
}

void LayerMapView::_notification(int what) {
    if (what == NOTIFICATION_RESIZED && auto_fit_) {
        apply_fit();
    } else if (what == NOTIFICATION_MOUSE_EXIT) {
        mouse_inside_ = false;
        if (hovered_ != godot::Vector2i(-1, -1)) {
            hovered_ = godot::Vector2i(-1, -1);
            emit_signal("cell_hovered", -1, -1);
        }
        update_marker_hover();
    }
}

void LayerMapView::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::MethodInfo;
    using godot::PropertyInfo;
    using godot::Variant;

    ClassDB::bind_method(D_METHOD("set_image", "image"), &LayerMapView::set_image);
    ClassDB::bind_method(D_METHOD("get_image"), &LayerMapView::get_image);
    ClassDB::bind_method(D_METHOD("clear_image"), &LayerMapView::clear_image);
    ClassDB::bind_method(D_METHOD("fit_to_view"), &LayerMapView::fit_to_view);
    ClassDB::bind_method(D_METHOD("set_zoom", "zoom"), &LayerMapView::set_zoom);
    ClassDB::bind_method(D_METHOD("get_zoom"), &LayerMapView::get_zoom);
    ClassDB::bind_method(D_METHOD("get_shown_rect"), &LayerMapView::get_shown_rect);
    ClassDB::bind_method(D_METHOD("set_markers", "markers", "glyphs"), &LayerMapView::set_markers);
    ClassDB::bind_method(D_METHOD("clear_markers"), &LayerMapView::clear_markers);
    ClassDB::bind_method(D_METHOD("get_marker_screen_position", "index"), &LayerMapView::get_marker_screen_position);
    ClassDB::bind_method(D_METHOD("get_hovered_marker"), &LayerMapView::get_hovered_marker);
    ADD_SIGNAL(MethodInfo("cell_hovered", PropertyInfo(Variant::INT, "x"), PropertyInfo(Variant::INT, "y")));
    ADD_SIGNAL(MethodInfo("marker_hovered", PropertyInfo(Variant::INT, "index")));
    ADD_SIGNAL(MethodInfo("cell_clicked", PropertyInfo(Variant::INT, "x"), PropertyInfo(Variant::INT, "y"),
                          PropertyInfo(Variant::INT, "marker_index")));
}

}  // namespace unmapped
