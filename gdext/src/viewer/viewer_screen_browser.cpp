// ViewerScreen: the browser pane (spec P4-05 section 6). Presentation only:
// every list, text, link target and highlight comes from the model.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <initializer_list>
#include <utility>

#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/classes/tree_item.hpp>
#include <godot_cpp/classes/v_scroll_bar.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/variant/callable_method_pointer.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/variant/vector2i.hpp>

#include "viewer/viewer_screen.hpp"

namespace unmapped {

namespace {

int64_t now_nsec() {
    return static_cast<int64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
            .count());
}

// The civilization list's swatch: a 14 x 14 square of one colour.
constexpr int32_t SWATCH = 14;

godot::Ref<godot::ImageTexture> swatch_icon(int64_t colour) {
    godot::PackedByteArray data;
    data.resize(int64_t{SWATCH} * SWATCH * 3);
    uint8_t* out = data.ptrw();
    for (int64_t i = 0; i < int64_t{SWATCH} * SWATCH; ++i) {
        out[i * 3] = static_cast<uint8_t>((colour >> 16) & 0xFF);
        out[i * 3 + 1] = static_cast<uint8_t>((colour >> 8) & 0xFF);
        out[i * 3 + 2] = static_cast<uint8_t>(colour & 0xFF);
    }
    const godot::Ref<godot::Image> image =
        godot::Image::create_from_data(SWATCH, SWATCH, false, godot::Image::FORMAT_RGB8, data);
    return godot::ImageTexture::create_from_image(image);
}

godot::String years_text(int64_t from, int64_t to) {
    return to < 0 ? godot::String::num_int64(from) + "-"
                  : godot::String::num_int64(from) + "-" + godot::String::num_int64(to);
}

constexpr const char* SCOPES[] = {"all", "entity", "place"};
constexpr const char* SCOPE_LABELS[] = {"All", "Selected", "Place"};

}  // namespace

std::vector<godot::Control*> ViewerScreen::browser_controls() const {
    return {browser_back_,  browser_forward_, browser_search_, event_scope_,    event_group_, event_all_,
            event_from_,    event_to_,        event_this_year_, follow_toggle_, follow_first_};
}

void ViewerScreen::wire_browser() {
    civ_list_->set_column_title(0, "Civilization");
    civ_list_->set_column_title(1, "Race");
    civ_list_->set_column_title(2, "Years");
    civ_list_->set_column_title(3, "Fate");
    civ_list_->set_column_expand_ratio(0, 3);
    civ_list_->set_column_expand_ratio(1, 1);
    civ_list_->set_column_expand_ratio(2, 1);
    civ_list_->set_column_expand_ratio(3, 1);
    for (int32_t c = 0; c < 4; ++c) {
        civ_list_->set_column_clip_content(c, true);
    }
    // P5-06 11.3: the Figures tab.
    figure_list_->set_column_title(0, "Figure");
    figure_list_->set_column_title(1, "Role");
    figure_list_->set_column_title(2, "Realm");
    figure_list_->set_column_title(3, "Years");
    figure_list_->set_column_expand_ratio(0, 3);
    figure_list_->set_column_expand_ratio(1, 1);
    figure_list_->set_column_expand_ratio(2, 2);
    figure_list_->set_column_expand_ratio(3, 1);
    for (int32_t c = 0; c < 4; ++c) {
        figure_list_->set_column_clip_content(c, true);
    }
    // P5-08 11.2: the Gods tab, gods then cults.
    god_list_->set_column_title(0, "Name");
    god_list_->set_column_title(1, "Kind");
    god_list_->set_column_title(2, "Title or god");  // FA-02 13.4: the Kind of a following is its word
    god_list_->set_column_title(3, "Years");
    god_list_->set_column_expand_ratio(0, 3);
    god_list_->set_column_expand_ratio(1, 1);
    god_list_->set_column_expand_ratio(2, 2);
    god_list_->set_column_expand_ratio(3, 1);
    for (int32_t c = 0; c < 4; ++c) {
        god_list_->set_column_clip_content(c, true);
    }
    // P5-11 11.2: the Artifacts tab.
    artifact_list_->set_column_title(0, "Artifact");
    artifact_list_->set_column_title(1, "Kind");
    artifact_list_->set_column_title(2, "State");
    artifact_list_->set_column_title(3, "Made");
    artifact_list_->set_column_expand_ratio(0, 3);
    artifact_list_->set_column_expand_ratio(1, 2);
    artifact_list_->set_column_expand_ratio(2, 1);
    artifact_list_->set_column_expand_ratio(3, 1);
    for (int32_t c = 0; c < 4; ++c) {
        artifact_list_->set_column_clip_content(c, true);
    }
    // FA-03 13.4: the Factions tab.
    faction_list_->set_column_title(0, "Name");
    faction_list_->set_column_title(1, "Kind");
    faction_list_->set_column_title(2, "Side");
    faction_list_->set_column_title(3, "Founded");
    faction_list_->set_column_expand_ratio(0, 3);
    faction_list_->set_column_expand_ratio(1, 2);
    faction_list_->set_column_expand_ratio(2, 1);
    faction_list_->set_column_expand_ratio(3, 1);
    for (int32_t c = 0; c < 4; ++c) {
        faction_list_->set_column_clip_content(c, true);
    }
    for (std::size_t i = 0; i < 3; ++i) {
        event_scope_->add_item(SCOPE_LABELS[i], static_cast<int32_t>(i));
    }
    // Narrow year fields (four digits), so that the pane keeps its 380 px
    // minimum at 1280 x 800 (6.1).
    for (godot::SpinBox* box : {event_from_, event_to_}) {
        box->get_line_edit()->add_theme_constant_override("minimum_character_width", 3);
    }
    browser_detail_->set_use_bbcode(false);
    browser_detail_->set_meta_underline(true);
    browser_search_->connect("text_changed", callable_mp(this, &ViewerScreen::on_search_changed));
    search_results_->connect("item_selected", callable_mp(this, &ViewerScreen::on_search_result_selected));
    civ_list_->connect("item_selected", callable_mp(this, &ViewerScreen::on_civ_list_selected));
    figure_list_->connect("item_selected", callable_mp(this, &ViewerScreen::on_figure_list_selected));
    god_list_->connect("item_selected", callable_mp(this, &ViewerScreen::on_god_list_selected));
    artifact_list_->connect("item_selected", callable_mp(this, &ViewerScreen::on_artifact_list_selected));
    faction_list_->connect("item_selected", callable_mp(this, &ViewerScreen::on_faction_list_selected));
    hook_list_->set_use_bbcode(false);  // P6-07 14: built with push_meta, never parsed
    hook_list_->connect("meta_clicked", callable_mp(this, &ViewerScreen::on_hook_meta_clicked));
    entity_tabs_->connect("tab_changed", callable_mp(this, &ViewerScreen::on_entity_tab_changed));
    event_list_->connect("item_selected", callable_mp(this, &ViewerScreen::on_event_row_selected));
    event_scope_->connect("item_selected", callable_mp(this, &ViewerScreen::on_scope_selected));
    event_group_->connect("item_selected", callable_mp(this, &ViewerScreen::on_group_selected));
    event_all_->connect("toggled", callable_mp(this, &ViewerScreen::on_event_all_toggled));
    event_from_->connect("value_changed", callable_mp(this, &ViewerScreen::on_event_years_changed));
    event_to_->connect("value_changed", callable_mp(this, &ViewerScreen::on_event_years_changed));
    event_this_year_->connect("toggled", callable_mp(this, &ViewerScreen::on_this_year_toggled));
    follow_toggle_->connect("toggled", callable_mp(this, &ViewerScreen::on_follow_toggled));
    follow_first_->connect("pressed", callable_mp(this, &ViewerScreen::on_follow_first_pressed));
    browser_back_->connect("pressed", callable_mp(this, &ViewerScreen::on_browser_back_pressed));
    browser_forward_->connect("pressed", callable_mp(this, &ViewerScreen::on_browser_forward_pressed));
    browser_detail_->connect("meta_clicked", callable_mp(this, &ViewerScreen::on_detail_meta_clicked));
    model_->connect("centre_requested", callable_mp(this, &ViewerScreen::on_centre_requested));  // P6-04 17
    map_view_->connect("cell_clicked", callable_mp(this, &ViewerScreen::on_cell_clicked));
    model_->connect("browser_selection_changed", callable_mp(this, &ViewerScreen::on_browser_selection_changed));
    model_->connect("event_list_changed", callable_mp(this, &ViewerScreen::on_event_list_changed));
    model_->connect("highlight_changed", callable_mp(this, &ViewerScreen::on_highlight_changed));
    browser_world_closed();
}

void ViewerScreen::browser_world_opened() {
    const bool available = model_->get_browser_available();
    updating_browser_ = true;
    // The group control: "All kinds", then the model's group words.
    event_group_->clear();
    event_group_->add_item("All kinds", 0);
    group_words_ = model_->get_event_groups();
    for (int64_t i = 0; i < group_words_.size(); ++i) {
        event_group_->add_item(group_words_[i], static_cast<int32_t>(i + 1));
    }
    const int64_t end = available ? model_->get_end_year() : 0;
    for (godot::SpinBox* box : {event_from_, event_to_}) {
        box->set_min(0.0);
        box->set_max(static_cast<double>(end));
    }
    event_from_->set_value_no_signal(0.0);
    event_to_->set_value_no_signal(static_cast<double>(end));
    browser_search_->clear();
    updating_browser_ = false;

    // The civilization list, ascending id (the report's order).
    civ_list_->clear();
    swatches_.clear();
    const godot::Array civs = model_->get_civilization_list();
    godot::TreeItem* root = civs.is_empty() ? nullptr : civ_list_->create_item();
    for (int64_t i = 0; i < civs.size(); ++i) {
        const godot::Dictionary c = civs[i];
        godot::TreeItem* row = civ_list_->create_item(root);
        const int64_t colour = c["colour"];
        auto found = swatches_.find(colour);
        if (found == swatches_.end()) {
            found = swatches_.emplace(colour, swatch_icon(colour < 0 ? 0 : colour)).first;
        }
        row->set_icon(0, found->second);
        row->set_text(0, c["name"]);
        row->set_tooltip_text(0, godot::String(c["name"]) + " (" + godot::String::num_int64(c["events"]) + " events)");
        row->set_text(1, c["race_name"]);
        row->set_text(2, years_text(c["founded_year"], c["ended_year"]));
        row->set_text(3, c["fate"]);
        row->set_metadata(0, c["id"]);
    }
    // P5-06 11.3: the figure list, ascending id.
    figure_list_->clear();
    const godot::Array figures = model_->get_figure_list();
    godot::TreeItem* figure_root = figures.is_empty() ? nullptr : figure_list_->create_item();
    for (int64_t i = 0; i < figures.size(); ++i) {
        const godot::Dictionary f = figures[i];
        godot::TreeItem* row = figure_list_->create_item(figure_root);
        row->set_text(0, f["name"]);
        row->set_tooltip_text(0, godot::String(f["name"]) + " (" + godot::String::num_int64(f["events"]) + " events)");
        row->set_text(1, f["role"]);
        row->set_text(2, f["civ_name"]);
        row->set_text(3, years_text(f["born"], f["died"]));
        row->set_metadata(0, f["id"]);
    }
    // P5-08 11.2: the god list; FA-02 13.4: the followings at the shown
    // year in four sections (update_god_list).
    gods_shown_ = godot::String();
    update_god_list();
    // FA-03 13.4: the guilds at the shown year (update_faction_list).
    factions_shown_ = godot::String();
    update_faction_list();
    update_hook_list();  // P6-07 14
    // P5-11 11.2: the artifact list, ascending id; metadata the id. The
    // State column follows the year (update_artifact_states).
    artifact_list_->clear();
    const godot::Array artifacts = model_->get_artifact_list();
    godot::TreeItem* artifact_root = artifacts.is_empty() ? nullptr : artifact_list_->create_item();
    for (int64_t i = 0; i < artifacts.size(); ++i) {
        const godot::Dictionary a = artifacts[i];
        godot::TreeItem* row = artifact_list_->create_item(artifact_root);
        row->set_text(0, a["name"]);
        row->set_text(1, a["kind"]);
        row->set_text(3, godot::String::num_int64(a["made_year"]));
        row->set_metadata(0, a["id"]);
    }
    update_artifact_states();
    entity_tabs_->set_current_tab(0);
    show_entity_list();
    // 6.1: a world with history opens on Browser; without, on Legend with
    // the Browser tab disabled.
    right_pane_->set_tab_disabled(0, !available);
    right_pane_->set_current_tab(available ? 0 : 1);
    on_event_list_changed();
    on_browser_selection_changed();
}

void ViewerScreen::browser_world_closed() {
    civ_list_->clear();
    figure_list_->clear();
    god_list_->clear();
    gods_shown_ = godot::String();
    faction_list_->clear();
    factions_shown_ = godot::String();
    hook_list_->clear();  // P6-07 14
    artifact_list_->clear();
    swatches_.clear();
    search_results_->clear();
    search_rows_.clear();
    event_list_->clear();
    event_ids_ = godot::PackedInt64Array();
    browser_detail_->clear();
    event_group_->clear();
    group_words_ = godot::PackedStringArray();
    mask_version_shown_ = -1;
    map_view_->set_mask({}, 0, 0);
    map_view_->set_frames({}, -1);
    map_view_->set_event_place(godot::Vector2i(-1, -1));
    right_pane_->set_tab_disabled(0, true);
    right_pane_->set_current_tab(1);
    update_browser_controls();
}

void ViewerScreen::update_browser_controls() {
    const bool available = model_->get_browser_available();
    updating_browser_ = true;
    const godot::Dictionary sel = model_->get_selection();
    browser_back_->set_disabled(!model_->can_browser_back());
    browser_forward_->set_disabled(!model_->can_browser_forward());
    browser_search_->set_editable(available);
    event_scope_->set_disabled(!available);
    event_group_->set_disabled(!available);
    event_all_->set_disabled(!available);
    event_from_->set_editable(available);
    event_to_->set_editable(available);
    event_this_year_->set_disabled(!available);
    follow_toggle_->set_disabled(!available);
    follow_first_->set_disabled(!available || model_->get_event_ids().is_empty());
    follow_toggle_->set_pressed_no_signal(model_->get_follow());
    event_all_->set_pressed_no_signal(available && sel.get("level", "") == godot::Variant("full"));
    event_this_year_->set_pressed_no_signal(available && bool(sel.get("this_year", false)));
    const godot::String scope = sel.get("scope", "all");
    for (int32_t i = 0; i < 3; ++i) {
        if (scope == SCOPES[i]) {
            event_scope_->select(i);
        }
    }
    const godot::String group = sel.get("group", "all");
    int32_t group_item = 0;
    for (int64_t i = 0; i < group_words_.size(); ++i) {
        if (group_words_[i] == group) {
            group_item = static_cast<int32_t>(i + 1);
        }
    }
    if (event_group_->get_item_count() > group_item) {
        event_group_->select(group_item);
    }
    // The civilization and figure lists show the selected entity; a
    // selected figure brings its tab forward (P5-06 11.3).
    const int64_t entity_type = sel.get("entity_type", 0);
    const int64_t entity_id = sel.get("entity_id", 0);
    // P6-07 14: a link followed from the Hooks tab leaves the tab in front.
    const bool hooks_tab = entity_tabs_->get_current_tab() == 5;
    if (hooks_tab) {
        // The lists below still show the selection.
    } else if (entity_type == 6 && entity_tabs_->get_current_tab() != 1) {
        entity_tabs_->set_current_tab(1);
        show_entity_list();
    } else if (entity_type == 7 && (model_->is_guild(entity_id) || model_->is_order(entity_id))) {
        if (entity_tabs_->get_current_tab() != 4) {
            entity_tabs_->set_current_tab(4);  // FA-03 13.4, FA-04 14.4: a guild or order brings the Factions tab forward
            show_entity_list();
        }
    } else if ((entity_type == 2 || entity_type == 7) && entity_tabs_->get_current_tab() != 2) {
        entity_tabs_->set_current_tab(2);  // P5-08 11.2
        show_entity_list();
    } else if (entity_type == 10 && entity_tabs_->get_current_tab() != 3) {
        entity_tabs_->set_current_tab(3);  // P5-11 11.2
        show_entity_list();
    } else if (entity_type == 3 && entity_tabs_->get_current_tab() != 0) {
        entity_tabs_->set_current_tab(0);
        show_entity_list();
    }
    for (const auto& [list, type] : {std::pair<godot::Tree*, int64_t>{civ_list_, 3}, std::pair<godot::Tree*, int64_t>{figure_list_, 6},
                                     std::pair<godot::Tree*, int64_t>{artifact_list_, 10}}) {
        const int64_t id = entity_type == type ? entity_id : 0;
        godot::TreeItem* root = list->get_root();
        godot::TreeItem* selected = list->get_selected();
        if (root == nullptr) {
            continue;
        }
        godot::TreeItem* want = nullptr;
        for (godot::TreeItem* row = root->get_first_child(); row != nullptr && id != 0; row = row->get_next()) {
            if (int64_t(row->get_metadata(0)) == id) {
                want = row;
                break;
            }
        }
        if (want == nullptr) {
            if (selected != nullptr) {
                list->deselect_all();
            }
        } else if (want != selected) {
            want->select(0);
            list->scroll_to_item(want);
        }
    }
    // The god list's and (FA-03 13.4) the faction list's rows carry their
    // link target (P5-08 11.2).
    const godot::String want_target =
        entity_type == 2 ? "g" + godot::String::num_int64(entity_id)
                         : entity_type == 7 ? "fa" + godot::String::num_int64(entity_id) : godot::String();
    for (godot::Tree* list : {god_list_, faction_list_}) {
        godot::TreeItem* root = list->get_root();
        if (root == nullptr) {
            continue;
        }
        godot::TreeItem* want = nullptr;
        // FA-02 13.4: followings sit under their section headings; FA-04:
        // so do guilds and orders (their children link elsewhere, so only
        // the rows directly under a heading are looked at).
        const auto next = [this, list](godot::TreeItem* row) -> godot::TreeItem* {
            if (list == god_list_) {
                return row->get_next_in_tree();
            }
            if (row->get_parent() == list->get_root() && row->get_first_child() != nullptr) {
                return row->get_first_child();  // a heading: into its section
            }
            if (row->get_next() != nullptr) {
                return row->get_next();
            }
            godot::TreeItem* parent = row->get_parent();
            return parent != nullptr && parent != list->get_root() ? parent->get_next() : nullptr;
        };
        for (godot::TreeItem* row = root->get_first_child(); row != nullptr && !want_target.is_empty();
             row = next(row)) {
            if (godot::String(row->get_metadata(0)) == want_target) {
                want = row;
                break;
            }
        }
        if (want == nullptr) {
            if (list->get_selected() != nullptr) {
                list->deselect_all();
            }
        } else if (want != list->get_selected()) {
            want->select(0);
            list->scroll_to_item(want);
        }
    }
    // The event list shows the selected event.
    const int64_t event = sel.get("event", 0);
    int64_t row = -1;
    const int64_t* ids = event_ids_.ptr();
    const int64_t n = event_ids_.size();
    if (event != 0 && n > 0) {
        const int64_t* it = std::lower_bound(ids, ids + n, event);
        row = it != ids + n && *it == event ? it - ids : -1;
    }
    if (row >= 0) {
        if (!event_list_->is_selected(static_cast<int32_t>(row))) {
            event_list_->select(static_cast<int32_t>(row));
        }
        event_list_->call_deferred("ensure_current_is_visible");
    } else {
        event_list_->deselect_all();
    }
    updating_browser_ = false;
}

void ViewerScreen::on_browser_selection_changed() {
    update_browser_controls();
    update_year_bar(false);  // the event steps follow the list (5.3)
    show_browser_detail();
}

void ViewerScreen::on_event_list_changed() {
    const int64_t start = now_nsec();
    event_ids_ = model_->get_event_ids();
    const godot::PackedStringArray rows = model_->get_event_rows();
    event_list_->clear();
    for (int64_t i = 0; i < rows.size(); ++i) {
        const int32_t item = event_list_->add_item(rows[i]);
        event_list_->set_item_tooltip(item, rows[i]);
    }
    update_browser_controls();
    // After layout: a list rebuilt just now has no item positions yet.
    callable_mp(this, &ViewerScreen::scroll_event_list).call_deferred();
    last_list_rebuild_nsec_ = now_nsec() - start;
    year_steps_.list = last_list_rebuild_nsec_;
}

void ViewerScreen::scroll_event_list() {
    // 6.3: a year change scrolls the list to the first row of year >= Y,
    // leaving the selection alone.
    if (event_ids_.is_empty() || !model_->has_history()) {
        return;
    }
    const int64_t row = std::min(model_->get_event_row_at_year(model_->get_year()), event_ids_.size() - 1);
    if (row < 0) {
        return;
    }
    godot::VScrollBar* bar = event_list_->get_v_scroll_bar();
    if (bar != nullptr) {
        bar->set_value(static_cast<double>(event_list_->get_item_rect(static_cast<int32_t>(row)).position.y));
    }
}

void ViewerScreen::push_highlight_frames() {
    const godot::Dictionary h = model_->get_highlight();
    std::vector<int64_t> gold;
    int64_t place = -1;
    if (!h.is_empty()) {
        const godot::PackedInt64Array settlements = h["settlements"];
        const int64_t place_settlement = h["place_settlement"];
        const godot::Array markers = model_->get_markers();
        for (int64_t i = 0; i < markers.size(); ++i) {
            const godot::Dictionary m = markers[i];
            const godot::String type = m["type"];
            if (type != "standing" && type != "ruin" && type != "faded") {
                continue;
            }
            const int64_t id = m["id"];
            if (type == "standing" && settlements.has(id)) {
                gold.push_back(i);
            }
            if (id == place_settlement && place_settlement != 0) {
                place = i;
            }
        }
    }
    map_view_->set_frames(gold, place);
    map_view_->set_event_place(h.is_empty() ? godot::Vector2i(-1, -1) : godot::Vector2i(h["place"]));
}

void ViewerScreen::on_highlight_changed() {
    const int64_t start = now_nsec();
    if (model_->highlight_mask_version() != mask_version_shown_) {
        mask_version_shown_ = model_->highlight_mask_version();
        map_view_->set_mask(model_->highlight_mask(), model_->highlight_mask_width(), model_->highlight_mask_height());
    }
    push_highlight_frames();
    last_highlight_nsec_ = now_nsec() - start;
    year_steps_.highlight = last_highlight_nsec_;
}

void ViewerScreen::add_link(const godot::String& target, const godot::String& text) {
    // Only the targets the model follows are links (5.2); the others (ra, m)
    // are plain text.
    if (model_->can_follow_link(target)) {
        browser_detail_->push_meta(target, godot::RichTextLabel::META_UNDERLINE_ALWAYS, target);
        browser_detail_->add_text(text);
        browser_detail_->pop();
    } else {
        browser_detail_->add_text(text);
    }
}

void ViewerScreen::add_linked_text(const godot::Dictionary& linked, int64_t from_char) {
    // Built with push_meta, add_text and pop, never by parsing BBCode, so
    // world text cannot inject markup (6.1).
    const godot::String text = linked.get("text", godot::String());
    const godot::Array links = linked.get("links", godot::Array());
    int64_t at = from_char;
    for (int64_t i = 0; i < links.size(); ++i) {
        const godot::Dictionary link = links[i];
        const int64_t start = link["start"];
        const int64_t length = link["length"];
        if (start < at) {
            continue;
        }
        browser_detail_->add_text(text.substr(at, start - at));
        add_link(link["target"], text.substr(start, length));
        at = start + length;
    }
    browser_detail_->add_text(text.substr(at));
}

void ViewerScreen::show_browser_detail() {
    browser_detail_->clear();
    if (!model_->get_browser_available()) {
        browser_detail_->add_text(model_->has_history() ? "The browser is not available for this world."
                                                        : "No history in this world.");
        return;
    }
    const godot::Dictionary sel = model_->get_selection();
    const int64_t civ = int64_t(sel["entity_type"]) == 3 ? int64_t(sel["entity_id"]) : 0;
    const int64_t event = sel["event"];
    const int64_t place_type = sel["place_type"];
    const godot::Dictionary civ_info = civ != 0 ? model_->get_civilization_info(civ) : godot::Dictionary();
    if (event != 0) {
        const godot::Dictionary d = model_->get_event_detail(event);
        if (d.is_empty()) {
            return;
        }
        if (civ != 0) {
            add_link("c" + godot::String::num_int64(civ), civ_info.get("name", godot::String()));
            browser_detail_->newline();
        }
        const int64_t year = d["year"];
        const int64_t end = d["end_year"];
        browser_detail_->add_text(godot::String::num_int64(year) +
                                  (end != year ? "-" + godot::String::num_int64(end) : godot::String()) + "  ");
        add_linked_text(d["sentence"]);
        const godot::String note = d["note"];
        if (!note.is_empty()) {
            browser_detail_->add_text(" (" + note + ")");
        }
        browser_detail_->newline();
        const godot::String settlement_target = d["settlement_target"];
        const godot::String region_target = d["region_target"];
        if (!settlement_target.is_empty() || !region_target.is_empty()) {
            browser_detail_->add_text("at ");
            if (!settlement_target.is_empty()) {
                add_link(settlement_target, d["settlement_name"]);
                browser_detail_->add_text(!region_target.is_empty() ? ", " : "");
            }
            if (!region_target.is_empty()) {
                add_link(region_target, d["region_name"]);
            }
            browser_detail_->newline();
        }
        // P6-04 17: the derived sites of the event, each a link to its cell.
        const godot::Array at = d.get("sites", godot::Array());
        for (int64_t i = 0; i < at.size(); ++i) {
            const godot::Dictionary r = at[i];
            browser_detail_->add_text("at: ");
            add_link(r["target"], r["text"]);
            browser_detail_->newline();
        }
        // P6-05 16: the land marks of the event, each place a link to its cell.
        const godot::Array marked = d.get("marks", godot::Array());
        for (int64_t i = 0; i < marked.size(); ++i) {
            const godot::Dictionary r = marked[i];
            browser_detail_->add_text("marked: ");
            add_link(r["target"], r["text"]);
            browser_detail_->add_text(r["rest"]);
            browser_detail_->newline();
        }
        // P6-08a 19: the creatures of place of the event, each a link to its cell.
        const godot::Array creatures = d.get("creatures", godot::Array());
        for (int64_t i = 0; i < creatures.size(); ++i) {
            const godot::Dictionary r = creatures[i];
            browser_detail_->add_text("creatures: ");
            add_link(r["target"], r["text"]);
            browser_detail_->newline();
        }
        // P6-06 12: the copies of the book a book_written wrote.
        if (d.has("copies")) {
            browser_detail_->add_text("copies: " + godot::String::num_int64(d["copies"]));
            browser_detail_->newline();
        }
        browser_detail_->add_text("kind " + godot::String(d["kind_key"]) + " (" + godot::String(d["group"]) +
                                  "), salience " + godot::String::num_int64(d["salience"]) +
                                  (bool(d["summary"]) ? ", in the summary" : ""));
        browser_detail_->newline();
        const godot::Array participants = d["participants"];
        if (!participants.is_empty()) {
            browser_detail_->add_text("participants:");
            browser_detail_->newline();
            for (int64_t i = 0; i < participants.size(); ++i) {
                const godot::Dictionary p = participants[i];
                const godot::String name = p["name"];
                browser_detail_->add_text("  " + godot::String(p["role"]) + ": ");
                add_link(p["target"], name.is_empty() ? godot::String(p["target"]) : name);
                browser_detail_->newline();
            }
        }
        const godot::Array values = d["values"];
        if (!values.is_empty()) {
            browser_detail_->add_text("values:");
            browser_detail_->newline();
            for (int64_t i = 0; i < values.size(); ++i) {
                const godot::Dictionary v = values[i];
                browser_detail_->add_text("  " + godot::String(v["key"]) + " = " + godot::String::num_int64(v["value"]));
                browser_detail_->newline();
            }
        }
        for (const auto& [key, heading] : {std::pair<const char*, const char*>{"causes", "caused by:"},
                                           std::pair<const char*, const char*>{"effects", "led to:"}}) {
            const godot::Array rows = d[key];
            if (rows.is_empty()) {
                continue;
            }
            browser_detail_->add_text(heading);
            browser_detail_->newline();
            for (int64_t i = 0; i < rows.size(); ++i) {
                const godot::Dictionary r = rows[i];
                browser_detail_->add_text("  ");
                add_link(r["target"], godot::String(r["target"]) + "  " + godot::String(r["row"]));
                browser_detail_->newline();
            }
        }
        return;
    }
    if (place_type != 0) {
        browser_detail_->add_text(model_->get_place_text());
        browser_detail_->newline();
        if (place_type == 4) {  // P6-09e 19: "heard here:" lines of a settlement
            add_matter_tail(4, sel["place_id"]);
        }
        browser_detail_->add_text(godot::String::num_int64(event_ids_.size()) + " events in the list above.");
        return;
    }
    if ((int64_t(sel["entity_type"]) == 2 || int64_t(sel["entity_type"]) == 7) && int64_t(sel["entity_id"]) != 0) {
        // P5-08 11.2: a god's [pantheon] line or a cult's [cults] line.
        const godot::Array block = int64_t(sel["entity_type"]) == 2 ? model_->get_god_block(sel["entity_id"])
                                                                   : model_->get_cult_block(sel["entity_id"]);
        for (int64_t i = 0; i < block.size(); ++i) {
            add_linked_text(block[i]);
            browser_detail_->newline();
        }
        add_matter_tail(sel["entity_type"], sel["entity_id"]);  // P6-09b 18: before the roll and the hooks
        if (int64_t(sel["entity_type"]) == 7) {
            // P6-07 14: an order's roll and the faction's hooks.
            const godot::Array tail = model_->get_faction_tail(sel["entity_id"]);
            for (int64_t i = 0; i < tail.size(); ++i) {
                add_linked_text(tail[i]);
                browser_detail_->newline();
            }
        }
        browser_detail_->add_text(godot::String::num_int64(event_ids_.size()) + " events in the list above.");
        return;
    }
    if (int64_t(sel["entity_type"]) == 10 && int64_t(sel["entity_id"]) != 0) {
        // P5-11 11.2 item 3: the artifact's [artifacts] and held: lines.
        const godot::Array block = model_->get_artifact_block(sel["entity_id"]);
        for (int64_t i = 0; i < block.size(); ++i) {
            add_linked_text(block[i]);
            browser_detail_->newline();
        }
        add_matter_tail(10, sel["entity_id"]);  // P6-09b 18: a subject artifact
        browser_detail_->add_text(godot::String::num_int64(event_ids_.size()) + " events in the list above.");
        return;
    }
    if (int64_t(sel["entity_type"]) == 8 && int64_t(sel["entity_id"]) != 0) {
        // P6-09a 15: the monster's line and its lairs, each a link to its cell.
        const godot::Array block = model_->get_monster_block(sel["entity_id"]);
        for (int64_t i = 0; i < block.size(); ++i) {
            add_linked_text(block[i]);
            browser_detail_->newline();
        }
        add_matter_tail(8, sel["entity_id"]);  // P6-09b 18
        browser_detail_->add_text(godot::String::num_int64(event_ids_.size()) + " events in the list above.");
        return;
    }
    if (int64_t(sel["entity_type"]) == 6 && int64_t(sel["entity_id"]) != 0) {
        // P5-06 11.3: the figure's block.
        const godot::Array block = model_->get_figure_block(sel["entity_id"]);
        for (int64_t i = 0; i < block.size(); ++i) {
            add_linked_text(block[i]);
            browser_detail_->newline();
        }
        add_matter_tail(6, sel["entity_id"]);  // P6-09b 18
        return;
    }
    if (civ != 0) {
        const godot::Array block = model_->get_civilization_block(civ);
        for (int64_t i = 0; i < block.size(); ++i) {
            add_linked_text(block[i]);
            browser_detail_->newline();
        }
        add_matter_tail(3, civ);  // P6-09b 18: before the annals
        const godot::Array tail = model_->get_civilization_tail(civ);  // P6-07 14: the annals
        for (int64_t i = 0; i < tail.size(); ++i) {
            add_linked_text(tail[i]);
            browser_detail_->newline();
        }
        return;
    }
    browser_detail_->add_text(
        "Choose a civilization, a figure, a god or cult, an artifact, an event or a place on the map. A civilization, "
        "a figure, a god, a cult or an artifact turns "
        "on Follow: the event steps (Page Up, Page Down) then walk its events.");
}

void ViewerScreen::on_cell_clicked(int64_t x, int64_t y, int64_t marker) {
    // 5.5: a settlement marker selects the settlement, a ring its smallest
    // event, a pass nothing; off any marker, a cell of a region the region.
    if (!model_->get_browser_available()) {
        return;
    }
    const godot::Array markers = model_->get_markers();
    if (marker >= 0 && marker < markers.size()) {
        const godot::Dictionary m = markers[marker];
        const godot::String type = m["type"];
        if (type == "standing" || type == "ruin" || type == "faded") {
            model_->select_place(4, m["id"]);
        } else if (type == "place") {
            const godot::PackedInt64Array events = m.get("events", godot::PackedInt64Array());
            int64_t smallest = 0;
            for (int64_t i = 0; i < events.size(); ++i) {
                smallest = smallest == 0 ? events[i] : std::min(smallest, events[i]);
            }
            if (smallest != 0) {
                model_->select_event(smallest);
            }
        } else if (type == "artifact") {
            model_->select_artifact(m["id"]);  // P5-11 11.2
        }
        return;
    }
    if (x < 0 || y < 0) {
        return;
    }
    const int64_t region = model_->get_region_at(x, y);
    if (region > 0) {
        model_->select_place(5, region);
    }
}

void ViewerScreen::on_civ_list_selected() {
    if (updating_browser_) {
        return;
    }
    godot::TreeItem* row = civ_list_->get_selected();
    if (row != nullptr) {
        model_->select_civilization(row->get_metadata(0));
    }
}

void ViewerScreen::on_figure_list_selected() {
    if (updating_browser_) {
        return;
    }
    godot::TreeItem* row = figure_list_->get_selected();
    if (row != nullptr) {
        model_->select_figure(row->get_metadata(0));
    }
}

void ViewerScreen::on_god_list_selected() {
    if (updating_browser_) {
        return;
    }
    godot::TreeItem* row = god_list_->get_selected();
    // FA-02 13.4: a section heading has no target.
    if (row != nullptr && !godot::String(row->get_metadata(0)).is_empty()) {
        model_->follow_link(row->get_metadata(0));
    }
}

void ViewerScreen::on_faction_list_selected() {
    if (updating_browser_) {
        return;
    }
    godot::TreeItem* row = faction_list_->get_selected();
    // A realm row of unowned towns has no target.
    if (row != nullptr && !godot::String(row->get_metadata(0)).is_empty()) {
        model_->follow_link(row->get_metadata(0));
    }
}

void ViewerScreen::update_faction_list() {
    if (faction_list_ == nullptr || !model_->get_browser_available()) {
        return;
    }
    const godot::Array guilds = model_->get_guilds();
    const godot::Array orders = model_->get_orders();  // FA-04 14.4
    // Rebuilt only when what it shows changed.
    const godot::String shown = godot::Variant(guilds).stringify() + godot::Variant(orders).stringify();
    if (faction_list_->get_root() != nullptr && shown == factions_shown_) {
        return;
    }
    factions_shown_ = shown;
    const bool was_updating = updating_browser_;
    updating_browser_ = true;
    faction_list_->clear();
    godot::TreeItem* root = faction_list_->create_item();
    const auto child = [this](godot::TreeItem* parent, const godot::String& target, const godot::String& name,
                              const godot::String& role) {
        godot::TreeItem* row = faction_list_->create_item(parent);
        row->set_text(0, name);
        row->set_tooltip_text(0, target.is_empty() ? name : target + godot::String(" ") + name);
        row->set_text(1, role);
        row->set_metadata(0, target);
        return row;
    };
    // FA-04 14.4: two sections, Guilds then Orders, each shown only when
    // it has a row; a heading row has no target.
    const auto section = [this, root](const char* title, int64_t count) -> godot::TreeItem* {
        if (count == 0) {
            return nullptr;
        }
        godot::TreeItem* heading = faction_list_->create_item(root);
        heading->set_text(0, title);
        heading->set_text(1, godot::String::num_int64(count));
        heading->set_metadata(0, godot::String());
        heading->set_selectable(0, false);
        heading->set_selectable(1, false);
        heading->set_selectable(2, false);
        heading->set_selectable(3, false);
        return heading;
    };
    godot::TreeItem* guild_section = section("Guilds", guilds.size());
    for (int64_t i = 0; i < guilds.size(); ++i) {
        const godot::Dictionary g = guilds[i];
        godot::TreeItem* row = faction_list_->create_item(guild_section);
        const godot::String side = godot::String(g["side"]) + (bool(g["hidden"]) ? ", hidden" : "");
        row->set_text(0, g["name"]);
        row->set_tooltip_text(0, godot::String(g["target"]) + " " + godot::String(g["name"]) + ", " +
                                     godot::String(g["title"]) + " (" + side + "), founded " +
                                     godot::String::num_int64(g["founded_year"]) + ", chapters " +
                                     godot::String::num_int64(g["chapters"]));
        row->set_text(1, g["title"]);
        row->set_text(2, side);
        row->set_text(3, godot::String::num_int64(g["founded_year"]));
        row->set_metadata(0, g["target"]);
        row->set_collapsed(true);
        if (!godot::String(g["founder_target"]).is_empty()) {
            child(row, g["founder_target"], g["founder_name"], "founded by");
        }
        if (!godot::String(g["house_target"]).is_empty()) {
            child(row, g["house_target"], g["house_name"], "house");
        }
        const godot::Array realms = g["realms"];
        for (int64_t j = 0; j < realms.size(); ++j) {
            const godot::Dictionary r = realms[j];
            const godot::Array places = r["places"];
            godot::TreeItem* realm = child(row, r["target"], r["name"], "chapters");
            realm->set_text(2, godot::String::num_int64(places.size()));
            for (int64_t k = 0; k < places.size(); ++k) {
                const godot::Dictionary p = places[k];
                child(realm, p["target"], p["name"], "chapter");
            }
        }
    }
    godot::TreeItem* order_section = section("Orders", orders.size());
    for (int64_t i = 0; i < orders.size(); ++i) {
        const godot::Dictionary o = orders[i];
        godot::TreeItem* row = faction_list_->create_item(order_section);
        const godot::String charge = godot::String(o["charge"]) + " order";
        row->set_text(0, o["name"]);
        row->set_tooltip_text(0, godot::String(o["target"]) + " " + godot::String(o["name"]) + ", " + charge + ", " +
                                     godot::String(o["state"]) + ", founded " +
                                     godot::String::num_int64(o["founded_year"]));
        row->set_text(1, charge);
        row->set_text(2, o["state"]);
        row->set_text(3, godot::String::num_int64(o["founded_year"]));
        row->set_metadata(0, o["target"]);
        row->set_collapsed(true);
        const auto link_child = [&](godot::TreeItem* parent, const char* key, const char* role) -> godot::TreeItem* {
            const godot::String target = o[godot::String(key) + godot::String("_target")];
            return target.is_empty() ? nullptr : child(parent, target, o[godot::String(key) + godot::String("_name")], role);
        };
        link_child(row, "founder", "founded by");
        link_child(row, "oath", "sworn to");
        if (godot::TreeItem* seat = link_child(row, "seat", "seat")) {
            link_child(seat, "seat_town", "in");
        }
        if (godot::TreeItem* serves = link_child(row, "serves", "serves")) {
            serves->set_text(2, o["state"]);
        }
        link_child(row, "master", "master");
        const godot::Array chapters = o["chapters"];
        if (!chapters.is_empty()) {
            godot::TreeItem* group = child(row, godot::String(), "chapters", "chapters");
            group->set_text(2, godot::String::num_int64(chapters.size()));
            for (int64_t k = 0; k < chapters.size(); ++k) {
                const godot::Dictionary p = chapters[k];
                child(group, p["target"], p["name"], "chapter");
            }
        }
    }
    updating_browser_ = was_updating;
}

void ViewerScreen::on_artifact_list_selected() {
    if (updating_browser_) {
        return;
    }
    godot::TreeItem* row = artifact_list_->get_selected();
    if (row != nullptr) {
        model_->select_artifact(row->get_metadata(0));
    }
}

void ViewerScreen::update_god_list() {
    if (god_list_ == nullptr || !model_->get_browser_available()) {
        return;
    }
    const godot::Array gods = model_->get_god_list();
    const godot::Array followings = model_->get_followings();
    // Rebuilt only when what it shows changed (a year change usually
    // changes nothing here).
    const godot::String shown = godot::Variant(followings).stringify();
    if (god_list_->get_root() != nullptr && shown == gods_shown_) {
        return;
    }
    gods_shown_ = shown;
    const bool was_updating = updating_browser_;
    updating_browser_ = true;
    god_list_->clear();
    godot::TreeItem* root = god_list_->create_item();
    // The gods, ascending id; metadata the link target.
    for (int64_t i = 0; i < gods.size(); ++i) {
        const godot::Dictionary g = gods[i];
        if (godot::String(g["kind"]) != "god") {
            continue;
        }
        godot::TreeItem* row = god_list_->create_item(root);
        row->set_text(0, g["name"]);
        row->set_tooltip_text(0, godot::String(g["target"]) + " " + godot::String(g["name"]));
        row->set_text(1, "god");
        row->set_text(2, g["detail"]);
        row->set_metadata(0, g["target"]);
    }
    // The followings: a heading per section with entries (no metadata),
    // each following under it with its realms, hidden towns and refuges.
    static const char* const HEADINGS[5] = {"", "Religions", "Cults", "Hidden cults", "Ended"};
    godot::TreeItem* heading = nullptr;
    int64_t heading_section = 0;
    for (int64_t i = 0; i < followings.size(); ++i) {
        const godot::Dictionary f = followings[i];
        const int64_t section = f["section"];
        if (section < 1 || section > 4) {
            continue;
        }
        if (heading == nullptr || heading_section != section) {
            heading = god_list_->create_item(root);
            heading_section = section;
            heading->set_text(0, HEADINGS[section]);
            heading->set_selectable(0, false);
            heading->set_selectable(1, false);
            heading->set_selectable(2, false);
            heading->set_selectable(3, false);
            heading->set_metadata(0, godot::String());
        }
        godot::TreeItem* row = god_list_->create_item(heading);
        row->set_text(0, f["name"]);
        row->set_tooltip_text(0, godot::String(f["target"]) + " " + godot::String(f["name"]) + ", " +
                                     godot::String(f["word"]) + " of " + godot::String(f["god"]));
        row->set_text(1, f["word"]);
        row->set_text(2, f["god"]);
        row->set_text(3, years_text(f["founded_year"], f["ended_year"]));
        row->set_metadata(0, f["target"]);
        const godot::Array places = f["places"];
        for (int64_t j = 0; j < places.size(); ++j) {
            const godot::Dictionary p = places[j];
            godot::TreeItem* place = god_list_->create_item(row);
            place->set_text(0, p["name"]);
            place->set_tooltip_text(0, godot::String(p["target"]) + " " + godot::String(p["name"]));
            place->set_text(1, p["role"]);
            place->set_metadata(0, p["target"]);
        }
    }
    updating_browser_ = was_updating;
}

void ViewerScreen::update_artifact_states() {
    godot::TreeItem* root = artifact_list_ != nullptr ? artifact_list_->get_root() : nullptr;
    if (root == nullptr) {
        return;
    }
    const godot::Array artifacts = model_->get_artifact_list();
    int64_t i = 0;
    for (godot::TreeItem* row = root->get_first_child(); row != nullptr && i < artifacts.size();
         row = row->get_next(), ++i) {
        const godot::Dictionary a = artifacts[i];
        const godot::String state = a["state"];
        row->set_text(2, state.is_empty() ? godot::String("not yet made") : state);
        row->set_tooltip_text(0, godot::String(a["text"]).is_empty() ? godot::String(a["name"])
                                                                     : godot::String(a["text"]));
    }
}

void ViewerScreen::on_entity_tab_changed(int64_t /*tab*/) {
    show_entity_list();
}

void ViewerScreen::show_entity_list() {
    const bool searching = !browser_search_->get_text().is_empty();
    const int32_t tab = entity_tabs_->get_current_tab();
    search_results_->set_visible(searching);
    civ_list_->set_visible(!searching && tab == 0);
    figure_list_->set_visible(!searching && tab == 1);
    god_list_->set_visible(!searching && tab == 2);  // P5-08 11.2
    artifact_list_->set_visible(!searching && tab == 3);  // P5-11 11.2
    faction_list_->set_visible(!searching && tab == 4);  // FA-03 13.4
    hook_list_->set_visible(!searching && tab == 5);     // P6-07 14
}

void ViewerScreen::update_hook_list() {
    // P6-07 14: the hooks grouped by template (headings in bold with the
    // count), each line indented so that a wrapped line stays under its
    // first; built with push_meta, add_text and pop, never by parsing BBCode.
    const int64_t start = now_nsec();
    hook_list_->clear();
    // A line's text with its links (push_meta for a target the model follows).
    const auto add_line = [this](const godot::Dictionary& line) {
        const godot::String text = line.get("text", godot::String());
        const godot::Array links = line.get("links", godot::Array());
        int64_t at = 0;
        for (int64_t k = 0; k < links.size(); ++k) {
            const godot::Dictionary link = links[k];
            const int64_t from = link["start"];
            const int64_t length = link["length"];
            if (from < at) {
                continue;
            }
            hook_list_->add_text(text.substr(at, from - at));
            const godot::String target = link["target"];
            if (model_->can_follow_link(target)) {
                hook_list_->push_meta(target, godot::RichTextLabel::META_UNDERLINE_ALWAYS, target);
                hook_list_->add_text(text.substr(from, length));
                hook_list_->pop();
            } else {
                hook_list_->add_text(text.substr(from, length));
            }
            at = from + length;
        }
        hook_list_->add_text(text.substr(at));
    };
    // P6-09b 18: the great matter's block first, then a line per lesser
    // matter (a link that shows or folds its block).
    const godot::Array matter = model_->get_matter_lines();
    for (int64_t i = 0; i < matter.size(); ++i) {
        const godot::Dictionary line = matter[i];
        const bool bold = line.get("bold", false);
        if (bold) {
            hook_list_->push_bold();
        }
        hook_list_->push_indent(godot::String(line.get("part", godot::String())) == "title" ? 0 : 1);
        add_line(line);
        hook_list_->pop();
        if (bold) {
            hook_list_->pop();
        }
        hook_list_->newline();
    }
    if (!matter.is_empty()) {
        hook_list_->newline();
    }
    const godot::Array lines = model_->get_hook_lines();
    if (lines.is_empty()) {
        hook_list_->add_text(model_->get_browser_available() ? "No quest hooks in this world." : "");
        last_hook_list_nsec_ = now_nsec() - start;
        return;
    }
    int64_t hooks = 0;
    for (int64_t i = 0; i < lines.size(); ++i) {
        hooks += godot::Dictionary(lines[i]).has("hook") ? 1 : 0;
    }
    hook_list_->add_text(godot::String::num_int64(hooks) + (hooks == 1 ? " quest hook" : " quest hooks") +
                         " at the end of history (" + godot::String::num_int64(model_->get_end_year()) + ")");
    hook_list_->newline();
    for (int64_t i = 0; i < lines.size(); ++i) {
        const godot::Dictionary line = lines[i];
        if (line.has("heading")) {
            hook_list_->push_bold();
            hook_list_->add_text(godot::String(line["heading"]) + " (" + godot::String::num_int64(line["count"]) + ")");
            hook_list_->pop();
            hook_list_->newline();
            continue;
        }
        hook_list_->push_indent(1);
        add_line(line);
        hook_list_->pop();
        hook_list_->newline();
    }
    last_hook_list_nsec_ = now_nsec() - start;
}

void ViewerScreen::add_matter_tail(int64_t type, int64_t id) {
    const godot::Array tail = model_->get_matter_tail(type, id);
    for (int64_t i = 0; i < tail.size(); ++i) {
        add_linked_text(tail[i]);
        browser_detail_->newline();
    }
}

void ViewerScreen::on_hook_meta_clicked(const godot::Variant& meta) {
    model_->follow_link(meta.stringify());
}

void ViewerScreen::open_hooks_tab() {
    right_pane_->set_visible(true);
    right_pane_->set_current_tab(0);
    browser_search_->clear();
    entity_tabs_->set_current_tab(5);
    show_entity_list();
}

void ViewerScreen::on_event_row_selected(int64_t index) {
    if (!updating_browser_ && index >= 0 && index < event_ids_.size()) {
        model_->select_event(event_ids_[index]);
    }
}

void ViewerScreen::on_search_changed(const godot::String& text) {
    // 6.3: every change searches (at most 50 rows); the results replace the
    // civilization list while the text is not empty.
    search_results_->clear();
    search_rows_ = text.is_empty() ? godot::Array() : model_->search_names(text);
    for (int64_t i = 0; i < search_rows_.size(); ++i) {
        const godot::Dictionary r = search_rows_[i];
        search_results_->add_item(godot::String(r["name"]) + "   (" + godot::String(r["kind"]) + ")");
    }
    show_entity_list();
}

void ViewerScreen::on_search_result_selected(int64_t index) {
    if (index >= 0 && index < search_rows_.size()) {
        model_->follow_link(godot::Dictionary(search_rows_[index])["target"]);
    }
}

void ViewerScreen::on_scope_selected(int64_t index) {
    if (!updating_browser_ && index >= 0 && index < 3) {
        model_->set_browser_scope(SCOPES[index]);
    }
}

void ViewerScreen::on_group_selected(int64_t index) {
    if (updating_browser_) {
        return;
    }
    model_->set_browser_group(index <= 0 || index > group_words_.size() ? godot::String("all")
                                                                         : group_words_[index - 1]);
}

void ViewerScreen::on_event_all_toggled(bool on) {
    if (!updating_browser_) {
        model_->set_browser_level(on ? "full" : "summary");
    }
}

void ViewerScreen::on_event_years_changed(double /*value*/) {
    if (!updating_browser_) {
        model_->set_browser_years(static_cast<int64_t>(std::llround(event_from_->get_value())),
                                  static_cast<int64_t>(std::llround(event_to_->get_value())));
    }
}

void ViewerScreen::on_this_year_toggled(bool on) {
    if (!updating_browser_) {
        model_->set_browser_this_year(on);
    }
}

void ViewerScreen::on_follow_toggled(bool on) {
    if (!updating_browser_) {
        model_->set_follow(on);
    }
}

void ViewerScreen::on_follow_first_pressed() {
    model_->follow_first();
}

void ViewerScreen::on_browser_back_pressed() {
    model_->browser_back();
}

void ViewerScreen::on_browser_forward_pressed() {
    model_->browser_forward();
}

void ViewerScreen::on_centre_requested(int64_t x, int64_t y) {
    map_view_->centre_on(godot::Vector2(static_cast<float>(x), static_cast<float>(y)), map_view_->get_zoom());
}

void ViewerScreen::on_detail_meta_clicked(const godot::Variant& meta) {
    model_->follow_link(meta.stringify());
}

void ViewerScreen::_input(const godot::Ref<godot::InputEvent>& event) {
    // Escape and Ctrl+F before the focused control sees them (6.5).
    const godot::Ref<godot::InputEventKey> key = event;
    if (!wired_ || key.is_null() || !key->is_pressed() || key->is_echo()) {
        return;
    }
    if (key->get_keycode() == godot::KEY_F && key->is_ctrl_pressed() && !key->is_alt_pressed()) {
        right_pane_->set_visible(true);
        right_pane_->set_current_tab(0);
        browser_search_->grab_focus();
        get_viewport()->set_input_as_handled();
        return;
    }
    if (key->get_keycode() == godot::KEY_ESCAPE && !key->is_ctrl_pressed() && !key->is_alt_pressed()) {
        // P4-06 8.2: any focused control (a list, the search field, a spin
        // box) gives up the focus first, so that Space and the other keys
        // reach the screen again.
        godot::Control* focus = get_viewport()->gui_get_focus_owner();
        if (focus != nullptr) {
            focus->release_focus();
            get_viewport()->set_input_as_handled();
        } else if (model_->get_browser_available()) {
            model_->clear_selection();
            get_viewport()->set_input_as_handled();
        }
    }
}

void ViewerScreen::apply_browser_options() {
    if (start_width_ > 0 && start_height_ > 0) {
        get_window()->set_size(godot::Vector2i(static_cast<int32_t>(start_width_), static_cast<int32_t>(start_height_)));
    }
    if (!start_group_.is_empty()) {
        model_->set_browser_group(start_group_);
    }
    if (start_full_) {
        model_->set_browser_level("full");
    }
    if (!start_select_.is_empty()) {
        // Several targets, comma separated, followed in turn.
        const godot::PackedStringArray targets = start_select_.split(",", false);
        for (int64_t i = 0; i < targets.size(); ++i) {
            if (!model_->follow_link(targets[i].strip_edges())) {
                godot::UtilityFunctions::push_warning("Viewer: --select: cannot follow ", targets[i]);
            }
        }
    }
    if (!start_search_.is_empty()) {
        browser_search_->set_text(start_search_);
        on_search_changed(start_search_);
    }
    if (start_great_matter_) {  // P6-09b 18: --great-matter
        on_marker_option_toggled(true, "great_matter");
    }
    if (start_tab_ == "hooks") {  // P6-07 14
        open_hooks_tab();
    } else if (start_tab_ == "legend") {
        right_pane_->set_current_tab(1);
    } else if (start_tab_ == "browser") {
        right_pane_->set_current_tab(0);
    }
}

}  // namespace unmapped

namespace unmapped {

void ViewerScreen::bench_browser_filters() {
    // P4-05 7: filter changes (the model's select, get_event_rows and the
    // %EventList rebuild) and selection changes (detail, highlight, mask,
    // list), each timed as one synchronous call.
    struct Stat {
        int64_t max = 0;
        int64_t total = 0;
        int64_t n = 0;
        void add(int64_t v) {
            max = std::max(max, v);
            total += v;
            ++n;
        }
    };
    const auto nms = [](int64_t nsec) { return godot::String::num(static_cast<double>(nsec) / 1000000.0, 3) + " ms"; };
    const auto timed = [](const auto& call) {
        const int64_t start = now_nsec();
        call();
        return now_nsec() - start;
    };
    model_->clear_selection();
    model_->set_browser_group("all");
    model_->set_browser_level("summary");
    Stat filters;
    Stat full_all;
    Stat full_select;
    Stat full_rebuild;
    int64_t full_rows = 0;
    for (int rep = 0; rep < 5; ++rep) {
        full_all.add(timed([this] { model_->set_browser_level("full"); }));
        full_select.add(model_->browser_state().last_select_nsec());
        full_rebuild.add(last_list_rebuild_nsec_);
        full_rows = event_list_->get_item_count();
        for (int64_t i = 0; i < group_words_.size(); ++i) {
            const godot::String word = group_words_[i];
            filters.add(timed([this, &word] { model_->set_browser_group(word); }));
        }
        filters.add(timed([this] { model_->set_browser_group("all"); }));
        filters.add(timed([this] { model_->set_browser_level("summary"); }));
    }
    godot::UtilityFunctions::print("UNMAPPED-BENCH: filter change to full / all (", full_rows, " rows): max ",
                                   nms(full_all.max), ", mean ", nms(full_all.total / std::max<int64_t>(full_all.n, 1)),
                                   " (select max ", nms(full_select.max), ", get_event_rows and list rebuild max ",
                                   nms(full_rebuild.max), ")");
    godot::UtilityFunctions::print("UNMAPPED-BENCH: other filter changes (groups, summary): ", filters.n, ", max ",
                                   nms(filters.max), ", mean ", nms(filters.total / std::max<int64_t>(filters.n, 1)));
    // Selection changes at full: every civilization, then 50 events spread
    // over the list (each sets the year).
    model_->set_browser_level("full");
    Stat civs;
    const godot::Array list = model_->get_civilization_list();
    for (int64_t i = 0; i < list.size(); ++i) {
        const int64_t id = godot::Dictionary(list[i])["id"];
        civs.add(timed([this, id] { model_->select_civilization(id); }));
    }
    model_->clear_selection();
    const godot::PackedInt64Array ids = model_->get_event_ids();
    Stat events;
    for (int64_t k = 0; k < 50 && !ids.is_empty(); ++k) {
        const int64_t id = ids[k * ids.size() / 50];
        events.add(timed([this, id] { model_->select_event(id); }));
    }
    godot::UtilityFunctions::print("UNMAPPED-BENCH: select_civilization (", civs.n, "): max ", nms(civs.max), ", mean ",
                                   nms(civs.total / std::max<int64_t>(civs.n, 1)), "; select_event (", events.n,
                                   "): max ", nms(events.max), ", mean ",
                                   nms(events.total / std::max<int64_t>(events.n, 1)), "; slowest mask rebuild: model ",
                                   nms(model_->browser_timings().slowest_mask_nsec));
    model_->clear_selection();
    model_->set_browser_level("summary");
}

}  // namespace unmapped
