#include "viewer/viewer_check_layout.hpp"

#include <cmath>
#include <string>
#include <vector>

#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/check_button.hpp>
#include <godot_cpp/classes/container.hpp>
#include <godot_cpp/classes/h_slider.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/item_list.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/scroll_container.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/classes/tab_container.hpp>
#include <godot_cpp/classes/viewport.hpp>

#include "viewer/layer_map_view.hpp"
#include "viewer/viewer_model.hpp"
#include "viewer/viewer_screen.hpp"

namespace unmapped {

namespace {

// Sends NOTIFICATION_SORT_CHILDREN to every container, parents first, so that
// a new screen size is laid out without waiting for a frame (as P10 does).
void settle(godot::Node* node) {
    if (auto* c = godot::Object::cast_to<godot::Container>(node)) {
        c->notification(godot::Container::NOTIFICATION_SORT_CHILDREN);
    }
    for (int32_t i = 0; i < node->get_child_count(); ++i) {
        settle(node->get_child(i));
    }
}

bool inside(const godot::Rect2& outer, const godot::Rect2& inner) {
    constexpr float slack = 0.5F;
    return inner.position.x >= outer.position.x - slack && inner.position.y >= outer.position.y - slack &&
           inner.position.x + inner.size.x <= outer.position.x + outer.size.x + slack &&
           inner.position.y + inner.size.y <= outer.position.y + outer.size.y + slack;
}

std::string text_of(const godot::Variant& v) {
    const godot::CharString c = v.stringify().utf8();
    return {c.get_data(), static_cast<std::size_t>(c.length())};
}

std::string size_word(const godot::Vector2& size) {
    return std::to_string(static_cast<int64_t>(size.x)) + "x" + std::to_string(static_cast<int64_t>(size.y));
}

// The child of `top` that holds `node` (nullptr when node is not below top).
godot::Control* pane_of(godot::Node* node, const godot::Node* top) {
    while (node != nullptr && node->get_parent() != top) {
        node = node->get_parent();
    }
    return godot::Object::cast_to<godot::Control>(node);
}

void push_wheel(ViewerScreen& screen, const godot::Vector2& at) {
    for (const bool pressed : {true, false}) {
        godot::Ref<godot::InputEventMouseButton> wheel;
        wheel.instantiate();
        wheel->set_button_index(godot::MOUSE_BUTTON_WHEEL_DOWN);
        wheel->set_pressed(pressed);
        wheel->set_factor(1.0F);
        wheel->set_position(at);
        wheel->set_global_position(at);
        screen.get_viewport()->push_input(wheel);
    }
}

}  // namespace

void check_window_fit(ViewerScreen& screen, const CheckExpect& expect) {
    godot::Ref<ViewerModel> model = screen.get_model();
    auto* split = godot::Object::cast_to<godot::Control>(screen.get_node_or_null(godot::NodePath("Split")));
    if (split == nullptr || screen.marker_legend() == nullptr || screen.cell_label() == nullptr ||
        screen.right_pane() == nullptr) {
        expect(false, "W0 the screen has Split, the key list, the hover line and the right pane");
        return;
    }
    godot::Control* left = pane_of(screen.marker_legend(), split);
    godot::Control* right = pane_of(screen.right_pane(), split);
    godot::Control* year_bar = pane_of(screen.year_label(), pane_of(screen.year_label(), split));
    auto* scroll = godot::Object::cast_to<godot::ScrollContainer>(left);

    // The longest key list: markers on, every box on (sites first, since the
    // site kinds' boxes follow it).
    screen.markers_toggle()->set_pressed(true);
    screen.mark_sites()->set_pressed(true);
    const std::vector<godot::CheckBox*> boxes = {
        screen.mark_faded(),       screen.mark_events(),      screen.mark_passes(),      screen.mark_sites(),
        screen.mark_shrines(),     screen.mark_temples(),     screen.mark_guild_houses(), screen.mark_order_seats(),
        screen.mark_harbours(),    screen.mark_roads(),       screen.mark_trails(),      screen.mark_sea_routes(),
        screen.mark_old_roads(),   screen.mark_battlefields(), screen.mark_tombs(),       screen.mark_dens(),
        screen.mark_land_marks(),  screen.mark_moods(),      screen.mark_creatures(),   screen.mark_artifacts()};
    std::vector<bool> was;
    for (godot::CheckBox* b : boxes) {
        was.push_back(b->is_pressed());
        b->set_pressed(true);
    }
    const int64_t rows = screen.marker_legend()->get_item_count();

    // The hover: the first ruin marker drawn now, else the first marker.
    const godot::Array markers = model->get_markers();
    int64_t hx = -1;
    int64_t hy = -1;
    for (int64_t pass = 0; pass < 2 && hx < 0; ++pass) {
        for (int64_t i = 0; i < markers.size(); ++i) {
            const godot::Dictionary m = markers[i];
            if (pass == 1 || godot::String(m.get("type", "")) == "ruin") {
                hx = m["x"];
                hy = m["y"];
                break;
            }
        }
    }

    const godot::Vector2 original = screen.get_size();
    const bool right_was = screen.right_pane()->is_visible();
    const int32_t tab_was = screen.right_pane()->get_current_tab();
    const auto lay_out = [&](const godot::Vector2& size) {
        screen.set_size(size);
        split->set_position(godot::Vector2());
        split->set_size(size);
        for (int i = 0; i < 4; ++i) {
            settle(&screen);
        }
    };

    // The minimum heights of Split's children and of the shown tab's
    // children, for the failure text.
    const auto mins = [&]() {
        std::string out;
        for (int32_t i = 0; i < split->get_child_count(); ++i) {
            if (auto* c = godot::Object::cast_to<godot::Control>(split->get_child(i))) {
                out += " " + text_of(c->get_name()) + " " +
                       std::to_string(static_cast<int64_t>(c->get_combined_minimum_size().y));
            }
        }
        if (godot::Control* tab = screen.right_pane()->get_current_tab_control()) {
            for (int32_t i = 0; i < tab->get_child_count(); ++i) {
                if (auto* c = godot::Object::cast_to<godot::Control>(tab->get_child(i)); c != nullptr && c->is_visible()) {
                    out += ", " + text_of(c->get_name()) + " " +
                           std::to_string(static_cast<int64_t>(c->get_combined_minimum_size().y));
                }
            }
        }
        return out;
    };
    std::string fit_problem;
    std::string hover_problem;
    std::string seen;
    for (const godot::Vector2 size : {godot::Vector2(1600, 900), godot::Vector2(1280, 720)}) {
        const godot::Rect2 window(godot::Vector2(), size);
        for (int32_t tab = 0; tab < screen.right_pane()->get_tab_count(); ++tab) {
            screen.right_pane()->set_visible(true);
            screen.right_pane()->set_current_tab(tab);
            screen.hover_cell(hx, hy);
            lay_out(size);
            const std::string where = " at " + size_word(size) + " (tab " + std::to_string(tab) + ")";
            if (fit_problem.empty() && (std::abs(screen.get_size().x - size.x) > 0.5F ||
                                        std::abs(screen.get_size().y - size.y) > 0.5F)) {
                fit_problem = "the screen is " + text_of(screen.get_size()) + where + "; minimum sizes:" + mins();
            }
            std::vector<godot::Control*> parts = {left,
                                                  right,
                                                  year_bar,
                                                  screen.play_button(),
                                                  screen.year_slider(),
                                                  screen.year_field(),
                                                  screen.year_label(),
                                                  screen.year_counts(),
                                                  screen.cell_label(),
                                                  screen.status_label()};
            for (godot::Button* b : screen.year_buttons()) {
                parts.push_back(b);
            }
            for (godot::Control* c : parts) {
                if (fit_problem.empty() && (c == nullptr || !inside(window, c->get_global_rect()))) {
                    fit_problem = (c == nullptr ? std::string("a part") : text_of(c->get_name())) + " at " +
                                  (c == nullptr ? std::string("?") : text_of(c->get_global_rect())) +
                                  " is not inside the window" + where + "; minimum sizes:" + mins();
                }
            }
            godot::Label* hover = screen.cell_label();
            const godot::String shown = hover->get_text();
            if (hover_problem.empty() &&
                (hx < 0 || !hover->is_visible_in_tree() || !inside(window, hover->get_global_rect()) ||
                 hover->get_visible_line_count() < 1 || shown.is_empty() || shown == " " ||
                 hover->get_global_rect().size.y < 1.0F)) {
                hover_problem = "the hover line" + where + " at " + text_of(hover->get_global_rect()) + ", " +
                                std::to_string(hover->get_visible_line_count()) + " lines shown, text '" +
                                text_of(shown.substr(0, 80)) + "'";
            }
            if (tab == 0) {
                seen += " " + size_word(size) + ": left pane " + text_of(left->get_global_rect()) + ", hover " +
                        std::to_string(hover->get_visible_line_count()) + " of " +
                        std::to_string(hover->get_line_count()) + " lines;";
            }
        }
    }
    expect(fit_problem.empty(), godot::String::utf8(("W0 the screen fits 1600x900 and 1280x720 with " +
                                                     std::to_string(rows) + " key rows:" + seen +
                                                     (fit_problem.empty() ? "" : " PROBLEM: " + fit_problem))
                                                        .c_str()));
    expect(hover_problem.empty(),
           godot::String::utf8(("W1 the hover of cell (" + std::to_string(hx) + ", " + std::to_string(hy) +
                                ") shows on the hover line at both sizes" +
                                (hover_problem.empty() ? "" : ": " + hover_problem))
                                   .c_str()));

    // W2: the wheel over the left pane scrolls it and never zooms the map.
    {
        lay_out(godot::Vector2(1280, 720));
        std::string problem;
        std::string seen_scroll;
        LayerMapView* map = screen.map_view();
        if (scroll == nullptr) {
            problem = "the left pane is a " + text_of(left->get_class()) + ", not a ScrollContainer";
        } else {
            const int32_t before = scroll->get_v_scroll();
            const double zoom = map->get_zoom();
            auto* content_node = scroll->get_child_count() > 0
                                     ? godot::Object::cast_to<godot::Control>(scroll->get_child(0))
                                     : nullptr;
            const float content = content_node != nullptr ? content_node->get_size().y : 0.0F;
            push_wheel(screen, scroll->get_global_rect().get_center());
            settle(&screen);
            const int32_t after = scroll->get_v_scroll();
            const bool zoomed = map->is_zoom_animating() || std::abs(map->get_zoom() - zoom) > 1e-9;
            // The positive control: the same event over the map starts a zoom.
            push_wheel(screen, map->get_global_rect().get_center());
            const bool map_zooms = map->is_zoom_animating();
            map->set_zoom(zoom);  // stops the animation
            scroll->set_v_scroll(before);
            seen_scroll = " from " + std::to_string(before) + " to " + std::to_string(after) + " (content " +
                          std::to_string(static_cast<int64_t>(content)) + " px in " +
                          std::to_string(static_cast<int64_t>(scroll->get_size().y)) + " px)";
            if (content <= scroll->get_size().y + 0.5F) {
                problem = "the pane's content is not taller than the pane, so nothing scrolls";
            } else if (after <= before) {
                problem = "the wheel over the pane did not scroll it";
            } else if (zoomed) {
                problem = "the wheel over the pane zoomed the map";
            } else if (!map_zooms) {
                problem = "the wheel over the map did not start a zoom (the event does not reach the controls)";
            }
        }
        expect(problem.empty(), godot::String::utf8(("W2 the wheel over the left pane at 1280x720 scrolls it" +
                                                     seen_scroll + " and leaves the map's zoom; over the map it zooms" +
                                                     (problem.empty() ? "" : ": " + problem))
                                                        .c_str()));
    }

    for (std::size_t i = 0; i < boxes.size(); ++i) {
        boxes[i]->set_pressed(was[i]);
    }
    screen.right_pane()->set_current_tab(tab_was);
    screen.right_pane()->set_visible(right_was);
    lay_out(original);
}

}  // namespace unmapped
