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
#include "viewer/smooth_map.hpp"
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

    // Z1: widths in pixels at zoom 4 and 12 (route_widths of each zoom),
    // and the spread.
    {
        const std::size_t far_at = std::min(road->cells.size() - 1, mid_at + 10);
        std::set<float> case_widths[2], core_widths[2];
        float spread[2] = {0.0F, 0.0F};
        float off_line[2] = {0.0F, 0.0F};
        const double zooms[2] = {4.0, 12.0};
        bool widths = true;
        for (int k = 0; k < 2; ++k) {
            view->centre_on(mid_cell, zooms[k]);
            const auto items = view->route_draw_items();
            for (const auto& item : items) {
                if (item.style == RouteStyle::road) {
                    (item.casing ? case_widths[k] : core_widths[k]).insert(item.width);
                }
            }
            const LayerMapView::RouteWidths want = LayerMapView::route_widths(zooms[k]);
            widths = widths && case_widths[k] == std::set<float>{want.casing} && core_widths[k] == std::set<float>{want.core};
            const godot::Vector2 centre = view->cell_centre_position(mid % n, mid / n);
            godot::Vector2 at;
            off_line[k] = nearest_on_cores(items, centre, at) / static_cast<float>(zooms[k]);  // in cells
            spread[k] = (view->cell_centre_position(road->cells[far_at] % n, road->cells[far_at] / n) - centre).length();
        }
        const LayerMapView::RouteWidths w4 = LayerMapView::route_widths(4.0);
        const LayerMapView::RouteWidths w12 = LayerMapView::route_widths(12.0);
        const bool grows = w12.core > w4.core && w12.casing > w4.casing;
        const bool near = off_line[0] <= 0.5F && off_line[1] <= 0.5F;
        const bool spreads = spread[0] > 0.0F && std::fabs(spread[1] / spread[0] - 3.0F) < 0.01F;
        expect(widths && grows && near && spreads,
               "Z1 " + road_name + " at zoom 4: case " + num(static_cast<double>(w4.casing)) + " px and core " + num(static_cast<double>(w4.core)) +
                   " px; at zoom 12: case " + num(static_cast<double>(w12.casing)) + " px and core " + num(static_cast<double>(w12.core)) + " px (" +
                   godot::String::num_int64(static_cast<int64_t>(case_widths[0].size() + case_widths[1].size())) +
                   " case and " + godot::String::num_int64(static_cast<int64_t>(core_widths[0].size() + core_widths[1].size())) +
                   " core widths seen" + (widths ? "" : ", not the widths of route_widths") + (grows ? "" : ", not growing") +
                   "), the core within " + num(static_cast<double>(off_line[0])) + " and " + num(static_cast<double>(off_line[1])) +
                   " cells of the middle cell's centre (at most 0.5), two cells " + num(static_cast<double>(spread[0])) + " and " +
                   num(static_cast<double>(spread[1])) + " px apart (3 times)");
    }

    // Z8 (round 2): at zoom 16 the road is drawn plainly: a core of at
    // least 3 px in a case at least 1 px wider on each side, and every
    // trail dot, sea dash and old road at least 2 px wide; no route item is
    // narrower than 2 px at zoom 2 to 512.
    {
        view->centre_on(mid_cell, 16.0);
        float core = 0.0F, casing = 0.0F, other = 1e9F;
        int64_t cores = 0, cases = 0;
        int64_t ferry_wrong = 0;
        const LayerMapView::RouteWidths w16 = LayerMapView::route_widths(16.0);
        for (const auto& item : view->route_draw_items()) {
            if (item.style == RouteStyle::road) {
                if (item.casing) {
                    casing = cases++ == 0 ? item.width : std::min(casing, item.width);
                } else {
                    core = cores++ == 0 ? item.width : std::min(core, item.width);
                }
            } else if (item.style == RouteStyle::ferry) {
                // P6-06a r2 15.2: a ferry's dashes have the road's widths.
                ferry_wrong += item.width != (item.casing ? w16.casing : w16.core) ? 1 : 0;
            } else {
                other = std::min(other, item.width);
            }
        }
        float narrowest = 1e9F;
        for (const double z : {2.0, 4.0, 16.0, 64.0, 512.0}) {
            const LayerMapView::RouteWidths w = LayerMapView::route_widths(z);
            narrowest = std::min({narrowest, w.core, w.old_core, w.sea, w.trail});
        }
        const bool ok = cores > 0 && cases > 0 && core >= 3.0F && casing >= core + 2.0F && other >= 2.0F &&
                        narrowest >= 1.5F && ferry_wrong == 0;
        expect(ok, "Z8 " + road_name + " at zoom 16: core " + num(static_cast<double>(core)) + " px (at least 3) in a case " + num(static_cast<double>(casing)) +
                       " px (at least the core + 2), other routes at least " + num(other < 1e8F ? static_cast<double>(other) : 0.0) +
                       " px (at least 2), the narrowest route width at zoom 2 to 512 " + num(static_cast<double>(narrowest)) +
                       " px (at least 1.5), ferry items not of the road's widths " + num(static_cast<double>(ferry_wrong)));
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
            where = "(" + num(static_cast<double>(on_line.x)) + ", " + num(static_cast<double>(on_line.y)) + ")";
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
    check_smooth_map(screen, expect);
    move_pointer(view, godot::Vector2(-10.0F, -10.0F));
    screen.hover_cell(-1, -1);
    view->fit_to_view();
    model->set_year(start_year);
}

void check_smooth_map(ViewerScreen& screen, const CheckExpect& expect) {
    godot::Ref<ViewerModel> model = screen.get_model();
    LayerMapView* view = screen.map_view();
    const int64_t before = model->get_selected_view();
    const int64_t territory = model->get_territory_view();
    if (territory < 0 || !model->select_view(territory)) {
        expect(false, "Z4 the territory view can be selected");
        return;
    }
    const std::shared_ptr<const SmoothMap> smooth = model->smooth_map(territory);
    const std::vector<RiverStroke>& rivers = model->river_strokes_of(territory);
    // A river stroke of three points or more, the widest class first.
    const RiverStroke* river = nullptr;
    for (const RiverStroke& r : rivers) {
        if (r.geometry && r.geometry->x.size() >= 3 && (river == nullptr || r.river_class > river->river_class)) {
            river = &r;
        }
    }
    if (!smooth || river == nullptr) {
        expect(false, "Z4 the territory has a smooth map and a river stroke (" +
                          godot::String::num_int64(static_cast<int64_t>(rivers.size())) + " strokes)");
        model->select_view(before);
        return;
    }
    const std::size_t mid = river->geometry->x.size() / 2;
    const godot::Vector2 mid_point(river->geometry->x[mid], river->geometry->y[mid]);
    const godot::Vector2 mid_cell(std::floor(mid_point.x), std::floor(mid_point.y));
    
    // Z4: rivers as lines from VECTOR_ZOOM, of one width at zoom 4 and the largest.
    // The plans are hidden for it: at the plan zoom a plan box takes the
    // map's river line out (P6-08b L-B12, checked by check_plans).
    {
        view->set_plan_shapes(model->plan_shapes(), false);
        view->centre_on(mid_cell, LayerMapView::VECTOR_ZOOM * 0.75);
        const bool below = view->river_draw_items().empty() && !view->smooth_shown();
        float widths[2] = {0.0F, 0.0F};
        float off[2] = {1e9F, 1e9F};
        const double zooms[2] = {4.0, LayerMapView::MAX_ZOOM};
        for (int k = 0; k < 2; ++k) {
            view->centre_on(mid_cell, zooms[k]);
            const godot::Vector2 at = view->get_shown_rect().position +
                                      mid_point * static_cast<float>(zooms[k]);
            for (const auto& item : view->river_draw_items()) {
                for (std::size_t i = 0; i + 1 < item.points.size(); ++i) {
                    godot::Vector2 q;
                    const float d = segment_distance(at, item.points[i], item.points[i + 1], q);
                    if (d < off[k]) {
                        off[k] = d;
                        widths[k] = item.width;
                    }
                }
            }
        }
        const float want[2] = {river_width_px(river->river_class, zooms[0]), river_width_px(river->river_class, zooms[1])};
        const bool thick = want[1] >= 2.0F * river_width_px(river->river_class) - 0.001F;
        expect(below && widths[0] == want[0] && widths[1] == want[1] && thick && off[0] < 1.0F && off[1] < 1.0F,
               "Z4 a river of class " + godot::String::num_int64(river->river_class) + " at (" + num(static_cast<double>(mid_point.x)) +
                   ", " + num(static_cast<double>(mid_point.y)) + "): no river line below zoom " + num(LayerMapView::VECTOR_ZOOM) +
                   (below ? "" : " (drawn)") + "; at zoom 4 and " + num(LayerMapView::MAX_ZOOM) + " a line of " +
                   num(static_cast<double>(widths[0])) + " and " + num(static_cast<double>(widths[1])) + " px (want " + num(static_cast<double>(want[0])) + " and " + num(static_cast<double>(want[1])) + ", doubled at the largest" +
                   (thick ? "" : ": not doubled") + ") within " +
                   num(static_cast<double>(off[0])) + " and " + num(static_cast<double>(off[1])) + " px of its point");
        view->set_plan_shapes(model->plan_shapes(), model->plans_shown() && model->get_markers_enabled());
    }
    // Z5: fills and borders in the shader from VECTOR_ZOOM; the smooth
    // image keeps no black border cell of the raster.
    {
        view->centre_on(mid_cell, LayerMapView::VECTOR_ZOOM * 0.75);
        const godot::Dictionary lo = view->get_smooth_state();
        view->centre_on(mid_cell, 4.0);
        const godot::Dictionary mid_state = view->get_smooth_state();
        view->centre_on(mid_cell, LayerMapView::MAX_ZOOM);
        const godot::Dictionary hi = view->get_smooth_state();
        const std::vector<uint8_t> raster = bytes_of(view->get_shown_image());
        const std::vector<uint8_t> bare = bytes_of(view->get_smooth_image());
        int64_t black = 0;
        int64_t kept = 0;
        for (std::size_t c = 0; c * 3U + 2U < raster.size() && raster.size() == bare.size(); ++c) {
            if (raster[c * 3U] == 0 && raster[c * 3U + 1U] == 0 && raster[c * 3U + 2U] == 0 &&
                smooth->kind[c] == SmoothMap::KIND_LAND) {
                ++black;
                kept += bare[c * 3U] == 0 && bare[c * 3U + 1U] == 0 && bare[c * 3U + 2U] == 0 ? 1 : 0;
            }
        }
        const bool ok = bool(lo["smooth_tiles"]) && !bool(lo["vector_on"]) && bool(mid_state["vector_on"]) &&
                        double(mid_state["smooth_t"]) == 1.0 && bool(hi["vector_on"]) && black > 0 && kept == 0;
        expect(ok, "Z5 the territory's tiles are smooth tiles; the shader shows the raster below zoom " +
                       num(LayerMapView::VECTOR_ZOOM) + " and the smooth map at 4 and " + num(LayerMapView::MAX_ZOOM) +
                       " (borders " + num(static_cast<double>(LayerMapView::BORDER_REALM_PX)) + " and " +
                       num(static_cast<double>(LayerMapView::BORDER_INNER_PX)) + " px at every zoom); the smooth image keeps " +
                       godot::String::num_int64(kept) + " of the raster's " + godot::String::num_int64(black) +
                       " black border cells on land (want 0)");
    }
    // Z6: at the largest zoom the hover names the cell under the pointer, at
    // its centre and near its corner.
    {
        const auto cx = static_cast<int64_t>(mid_cell.x);
        const auto cy = static_cast<int64_t>(mid_cell.y);
        view->centre_on(mid_cell, LayerMapView::MAX_ZOOM);
        const godot::Vector2 centre = view->cell_centre_position(cx, cy);
        const float near_corner = static_cast<float>(LayerMapView::MAX_ZOOM) * 0.45F;
        const godot::String want = "x " + godot::String::num_int64(cx) + ", y " + godot::String::num_int64(cy) + " ";
        bool ok = true;
        godot::String seen;
        for (const godot::Vector2 at : {centre, centre + godot::Vector2(near_corner, near_corner),
                                        centre - godot::Vector2(near_corner, near_corner)}) {
            move_pointer(view, at);
            if (view->get_hovered_marker() >= 0) {
                continue;  // a glyph's text instead of the cell's
            }
            seen = screen.cell_label()->get_text();
            ok = ok && seen.begins_with(want);
        }
        const bool fills = static_cast<double>(view->get_size().y) <= LayerMapView::MAX_ZOOM * 4.0 + 1.0;
        expect(ok && fills, "Z6 at zoom " + num(LayerMapView::MAX_ZOOM) + " (a cell fills " +
                                num(LayerMapView::MAX_ZOOM / static_cast<double>(view->get_size().y)) +
                                " of the view's height, at least a quarter) the hover names (" +
                                godot::String::num_int64(cx) + ", " + godot::String::num_int64(cy) +
                                ") at its centre and near its corners: '" + seen + "'");
        move_pointer(view, godot::Vector2(-10.0F, -10.0F));
    }
    // Z7: --raster-lines restores the per-cell tiles at every zoom.
    {
        view->set_screen_space_routes(false);
        view->centre_on(mid_cell, 12.0);
        const bool off = !view->smooth_tiles() && view->river_draw_items().empty() && view->route_draw_items().empty();
        view->set_screen_space_routes(true);
        const bool on = view->smooth_tiles() && !view->river_draw_items().empty();
        expect(off && on, godot::String("Z7 with the routes in the cells (--raster-lines) the tiles are per cell and ") +
                              "no river or route line is drawn at zoom 12" + (off ? "" : " (not so)") +
                              "; back on, the smooth map and the river lines return" + (on ? "" : " (not so)"));
    }
    view->fit_to_view();
    model->select_view(before);
}

}  // namespace unmapped
