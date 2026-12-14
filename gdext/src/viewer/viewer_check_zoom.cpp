#include "viewer/viewer_check_zoom.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>

#include "viewer/history_state.hpp"
#include "viewer/layer_map_view.hpp"
#include "viewer/viewer_model.hpp"
#include "viewer/viewer_screen.hpp"

namespace unmapped {

namespace {

godot::String num(double v) {
    return godot::String::num(v, 3);
}

std::vector<uint8_t> bytes_of(const godot::Ref<godot::Image>& image) {
    std::vector<uint8_t> out;
    if (image.is_valid() && image->get_format() == godot::Image::FORMAT_RGB8) {
        const godot::PackedByteArray d = image->get_data();
        out.assign(d.ptr(), d.ptr() + d.size());
    }
    return out;
}

// The distance from p to the segment (a, b) and the nearest point on it.
float segment_distance(godot::Vector2 p, godot::Vector2 a, godot::Vector2 b, godot::Vector2& nearest) {
    const godot::Vector2 d = b - a;
    const float l2 = d.length_squared();
    const float t = l2 > 0.0F ? std::clamp((p - a).dot(d) / l2, 0.0F, 1.0F) : 0.0F;
    nearest = a + d * t;
    return (p - nearest).length();
}

// The nearest point to p on the road cores drawn, and its distance.
float nearest_on_cores(const std::vector<LayerMapView::RouteDrawItem>& items, godot::Vector2 p, godot::Vector2& at) {
    float best = 1e30F;
    for (const auto& item : items) {
        if (item.style != RouteStyle::road || item.casing || item.segments) {
            continue;
        }
        for (std::size_t i = 0; i + 1 < item.points.size(); ++i) {
            godot::Vector2 q;
            const float d = segment_distance(p, item.points[i], item.points[i + 1], q);
            if (d < best) {
                best = d;
                at = q;
            }
        }
    }
    return best;
}

void move_pointer(LayerMapView* view, godot::Vector2 position) {
    godot::Ref<godot::InputEventMouseMotion> motion;
    motion.instantiate();
    motion->set_position(position);
    view->_gui_input(motion);
}

}  // namespace

void check_lines_by_zoom(ViewerScreen& screen, const CheckExpect& expect) {
    godot::Ref<ViewerModel> model = screen.get_model();
    LayerMapView* view = screen.map_view();
    const HistoryState& h = model->history_state();
    const int64_t start_year = model->get_year();
    const int64_t end = model->get_end_year();
    model->set_year(end);
    const worldgen::inspect::RoadIndex* ri = h.road_index();
    if (ri == nullptr || !h.routes_drawn() || h.route_strokes().empty()) {
        expect(false, "Z0 routes drawn at the present " + num(static_cast<double>(end)));
        model->set_year(start_year);
        return;
    }
    const auto n = static_cast<int32_t>(h.route_map_size());
    const std::vector<int64_t> in_force = ri->in_force(end);
    const worldgen::inspect::RoadRow* road = nullptr;
    const worldgen::inspect::RoadRow* trail = nullptr;
    for (const int64_t id : in_force) {
        const worldgen::inspect::RoadRow* r = ri->row(id);
        if (r == nullptr) {
            continue;
        }
        if ((r->kind == 1 || r->kind == 2) && (road == nullptr || r->cells.size() > road->cells.size())) {
            road = r;
        }
        if (r->kind == 3 && r->cells.size() >= 6 && (trail == nullptr || r->cells.size() > trail->cells.size())) {
            trail = r;
        }
    }
    if (road == nullptr || road->cells.size() < 4) {
        expect(false, "Z0 a road of four cells or more at the present");
        model->set_year(start_year);
        return;
    }
    const auto xy = [n](int32_t c) { return godot::Vector2(static_cast<float>(c % n), static_cast<float>(c / n)); };
    const std::size_t mid_at = road->cells.size() / 2;
    const int32_t mid = road->cells[mid_at];
    const godot::Vector2 mid_cell = xy(mid);
    const godot::String road_name = "road r" + godot::String::num_int64(road->id) + " at (" +
                                    godot::String::num_int64(mid % n) + ", " + godot::String::num_int64(mid / n) + ")";

    // Z0: the cross-over.
    {
        view->centre_on(mid_cell, LayerMapView::VECTOR_ZOOM * 0.75);
        const bool below_raster = !view->routes_in_screen_space() && view->route_draw_items().empty();
        const std::vector<uint8_t> tiles_lo = bytes_of(view->get_tiles_image());
        const std::vector<uint8_t> shown_lo = bytes_of(view->get_shown_image());
        view->centre_on(mid_cell, LayerMapView::VECTOR_ZOOM);
        const bool above_vector = view->routes_in_screen_space() && !view->route_draw_items().empty();
        const std::vector<uint8_t> tiles_hi = bytes_of(view->get_tiles_image());
        const std::vector<uint8_t> shown_hi = bytes_of(view->get_shown_image());
        const std::vector<uint32_t>& overlay = h.route_cells();
        int64_t differ = 0;
        int64_t outside = 0;
        for (std::size_t c = 0; c * 3U + 2U < tiles_hi.size() && tiles_hi.size() == shown_hi.size(); ++c) {
            if (tiles_hi[c * 3U] != shown_hi[c * 3U] || tiles_hi[c * 3U + 1U] != shown_hi[c * 3U + 1U] ||
                tiles_hi[c * 3U + 2U] != shown_hi[c * 3U + 2U]) {
                ++differ;
                outside += std::binary_search(overlay.begin(), overlay.end(), static_cast<uint32_t>(c)) ? 0 : 1;
            }
        }
        const bool ok = below_raster && !tiles_lo.empty() && tiles_lo == shown_lo && above_vector && shown_hi == shown_lo &&
                        differ > 0 && outside == 0;
        expect(ok, "Z0 in " + num(static_cast<double>(end)) + " below zoom " + num(LayerMapView::VECTOR_ZOOM) +
                       " the tiles show the route overlay (" + godot::String::num_int64(static_cast<int64_t>(overlay.size())) +
                       " cells) and nothing is drawn in screen space; at it the tiles leave out " +
                       godot::String::num_int64(differ) + " overlay cells (" + godot::String::num_int64(outside) +
                       " other cells differ), the routes are drawn in screen space, and the shown raster is unchanged" +
                       (below_raster ? "" : ": below, drawn in screen space") +
                       (above_vector ? "" : ": above, not drawn in screen space") +
                       (shown_hi == shown_lo ? "" : ": the shown raster changed"));
    }

    // Z1: widths in pixels at zoom 4 and 12, and the spread.
    {
        const std::size_t far_at = std::min(road->cells.size() - 1, mid_at + 10);
        std::vector<godot::String> notes;
        std::set<float> case_widths, core_widths;
        float spread[2] = {0.0F, 0.0F};
        float off_line[2] = {0.0F, 0.0F};
        const double zooms[2] = {4.0, 12.0};
        for (int k = 0; k < 2; ++k) {
            view->centre_on(mid_cell, zooms[k]);
            const auto items = view->route_draw_items();
            for (const auto& item : items) {
                if (item.style == RouteStyle::road) {
                    (item.casing ? case_widths : core_widths).insert(item.width);
                }
            }
            const godot::Vector2 centre = view->cell_centre_position(mid % n, mid / n);
            godot::Vector2 at;
            off_line[k] = nearest_on_cores(items, centre, at) / static_cast<float>(zooms[k]);  // in cells
            spread[k] = (view->cell_centre_position(road->cells[far_at] % n, road->cells[far_at] / n) - centre).length();
        }
        const bool widths = case_widths == std::set<float>{LayerMapView::ROUTE_CASE_PX} &&
                            core_widths == std::set<float>{LayerMapView::ROUTE_CORE_PX};
        const bool near = off_line[0] <= 0.5F && off_line[1] <= 0.5F;
        const bool spreads = spread[0] > 0.0F && std::fabs(spread[1] / spread[0] - 3.0F) < 0.01F;
        expect(widths && near && spreads,
               "Z1 " + road_name + " at zoom 4 and 12: case " + num(LayerMapView::ROUTE_CASE_PX) + " px and core " +
                   num(LayerMapView::ROUTE_CORE_PX) + " px at both (" + godot::String::num_int64(static_cast<int64_t>(case_widths.size())) +
                   " case and " + godot::String::num_int64(static_cast<int64_t>(core_widths.size())) +
                   " core widths seen), the core within " + num(off_line[0]) + " and " + num(off_line[1]) +
                   " cells of the middle cell's centre (at most 0.5), two cells " + num(spread[0]) + " and " +
                   num(spread[1]) + " px apart (3 times)");
    }

    // Z2: a standing settlement's glyph at zoom 12 and 24.
    {
        const godot::Array markers = model->get_markers();
        int64_t found = -1;
        int64_t sizes[2] = {0, 0};
        bool hits[2] = {false, false};
        for (int64_t i = 0; i < markers.size() && found < 0; ++i) {
            const godot::Dictionary m = markers[i];
            if (godot::String(m.get("type", "")) != "standing") {
                continue;
            }
            const godot::Vector2 cell(static_cast<float>(int64_t(m["x"])), static_cast<float>(int64_t(m["y"])));
            const godot::Dictionary glyph = model->get_marker_glyph(m["glyph"]);
            const int64_t radius = glyph.get("radius", int64_t{-1});
            if (radius < 0) {
                continue;
            }
            const double zooms[2] = {12.0, 24.0};
            for (int k = 0; k < 2; ++k) {
                view->centre_on(cell, zooms[k]);
                const godot::Vector2i at = view->get_marker_screen_position(i);
                sizes[k] = (2 * radius + 1) * view->glyph_cell_size();
                hits[k] = at.x >= 0 && view->marker_at(godot::Vector2(static_cast<float>(at.x), static_cast<float>(at.y))) == i;
            }
            if (hits[0]) {
                found = i;
            }
        }
        expect(found >= 0 && sizes[0] == sizes[1] && hits[1],
               "Z2 the settlement glyph of entry " + godot::String::num_int64(found) + " is " +
                   godot::String::num_int64(sizes[0]) + " px at zoom 12 and " + godot::String::num_int64(sizes[1]) +
                   " px at zoom 24, and is hit at its centre at both" + (hits[1] ? "" : ": not hit at 24"));
    }

    // Z3: hover at zoom 12 on the road line and on a trail cell between dots.
    {
        godot::String road_text;
        godot::String where;
        for (int64_t step = 0; step < 80 && !road_text.contains("road from"); ++step) {
            // The middle cell, then alternately later and earlier ones.
            const int64_t at = static_cast<int64_t>(mid_at) + (step % 2 == 1 ? (step + 1) / 2 : -(step / 2));
            if (at < 0 || at >= static_cast<int64_t>(road->cells.size())) {
                continue;
            }
            const int32_t c = road->cells[static_cast<std::size_t>(at)];
            view->centre_on(xy(c), 12.0);
            godot::Vector2 on_line;
            const float d = nearest_on_cores(view->route_draw_items(), view->cell_centre_position(c % n, c / n), on_line);
            if (d > 6.0F || view->marker_at(on_line) >= 0) {
                continue;  // a glyph lies over the line here
            }
            move_pointer(view, on_line);
            road_text = screen.cell_label()->get_text();
            where = "(" + num(on_line.x) + ", " + num(on_line.y) + ")";
        }
        expect(road_text.contains("road from"),
               "Z3 at zoom 12 the pointer on the drawn line of " + road_name + " at " + where + " names it: '" +
                   road_text + "'");
        if (trail != nullptr) {
            godot::String trail_text;
            godot::String trail_where;
            for (std::size_t p = 1; p < trail->cells.size() && !trail_text.contains("trail between"); p += 2) {
                const int32_t c = trail->cells[p];
                bool road_near = false;
                for (int32_t dy = -1; dy <= 1 && !road_near; ++dy) {
                    for (int32_t dx = -1; dx <= 1 && !road_near; ++dx) {
                        const int32_t x = c % n + dx, y = c / n + dy;
                        if (x < 0 || y < 0 || x >= n || y >= n) {
                            continue;
                        }
                        for (const int64_t id : ri->at_cell(y * n + x)) {
                            const auto* r = ri->row(id);
                            road_near = road_near || (r != nullptr && r->kind != 3 &&
                                                      std::binary_search(in_force.begin(), in_force.end(), id));
                        }
                    }
                }
                view->centre_on(xy(c), 12.0);
                const godot::Vector2 centre = view->cell_centre_position(c % n, c / n);
                if (road_near || view->marker_at(centre) >= 0) {
                    continue;
                }
                move_pointer(view, centre);
                trail_text = screen.cell_label()->get_text();
                trail_where = "position " + godot::String::num_int64(static_cast<int64_t>(p)) + " (" +
                              godot::String::num_int64(c % n) + ", " + godot::String::num_int64(c / n) + ")";
            }
            expect(trail_text.contains("trail between"),
                   "Z3 at zoom 12 the pointer on trail r" + godot::String::num_int64(trail->id) + " at its " + trail_where +
                       ", between two dots of the cell rule, names it: '" + trail_text + "'");
        }
    }
    move_pointer(view, godot::Vector2(-10.0F, -10.0F));
    screen.hover_cell(-1, -1);
    view->fit_to_view();
    model->set_year(start_year);
}

}  // namespace unmapped
