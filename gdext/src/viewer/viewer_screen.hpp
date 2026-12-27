#pragma once

// ViewerScreen: the flat-screen view of the world viewer.
//
// The root Control of game/viewer/viewer.tscn. The scene holds the layout;
// this class finds its parts by unique name (%OpenButton, %OpenDialog,
// %FileLabel, %LayerList, %LegendTitle, %LegendList, %MetaTree, %MapView,
// %CellLabel, %StatusLabel), wires their signals to a ViewerModel, and
// mirrors the model into them. No logic lives in the scene. The layer list
// shows the model's views grouped under headings (Composites first, then
// Terrain, Water, Climate, Biomes, Resources, Regions, Other), the legend
// the selected view's colours, and %CellLabel the cell under the mouse.
//
// The year bar (spec P4-03 4): %YearBack25, %YearBack1, %YearPrevEvent,
// %YearPrevChange, %YearSlider over %YearMarks, %YearNextChange,
// %YearNextEvent, %YearForward1, %YearForward25, %YearField, then %YearLabel
// and %YearCounts. Every control calls the model; the screen mirrors the
// model's year on year_changed. Keys (when no text field has them): Left /
// Right one year, with Shift 25, Page Up / Page Down the previous / next
// event, [ and ] the previous / next change of holder, Home year 0, End the
// present. Without history the year bar is disabled.
//
// Markers (spec P4-04 8.2): %MarkersToggle, %MarkFaded, %MarkEvents,
// %MarkPasses, %MarkSites, %MarkShrines, %MarkTemples, %MarkArtifacts, %MarkGuildHouses, %MarkOrderSeats call the model; %MarkerLegend is the key list. On
// markers_changed and view_selected the screen hands the model's markers and
// their glyphs to %MapView. Key M toggles the markers. While the mouse is on
// a marker, %CellLabel shows its description instead of the cell's.
//
// Quest hooks (spec P6-07 14): the entity tab Hooks (%HookList) lists the
// hooks grouped by template; key H opens it. A faction's entry ends with its
// hooks, a civilization's with its annals; hovers at E name hooks and chronicles.
//
// Browser (spec P4-05 6): the right pane %RightPane (a TabContainer with
// the tabs Browser and Legend) holds %BrowserBack, %BrowserForward,
// %BrowserSearch, %EntityTabs (Civilizations, Figures), %CivList,
// %FigureList (P5-06 11.3), %SearchResults, %EventScope,
// %EventGroup, %EventAll, %EventFrom, %EventTo, %EventThisYear,
// %FollowToggle, %FollowFirst, %EventList and %BrowserDetail. Every control
// calls the model; the screen mirrors the model on browser_selection_changed,
// event_list_changed and highlight_changed, and hands the highlight to
// %MapView (dimming mask, frames, event place). A click on the map selects
// (5.5). Keys: F follow, Backspace / Shift+Backspace back / forward, Escape
// releases a browser control's focus or clears the selection, Ctrl+F the
// search field, B hides or shows the right pane.
//
// Command line (arguments after `--`):
//   <world.db>                 open this world at start
//   --view <name>              then show this layer or composite ("biome",
//                              "map", "biomes", "regions") instead of the
//                              first entry of the list
//   --year <Y>                 after opening, show year Y (a world with
//                              history; P4-03 4.7)
//   --hover <x> <y>            show the cell description of (x, y) as if the
//                              mouse were there (for screenshots)
//   --bench                    time opening the world and every year change
//                              0 .. E and back, print, quit (P4-03 11.2)
//   --check <reference dir>    headless check (viewer_check.hpp), then quit
//   --expect-layers <n>        with --check: the number of layers expected
//   --expect-composites <n>    with --check: the number of composites expected
//   --expect-history <s>       with --check: none or loaded (P4-03 10)
//   --expect-end-year <E>      with --check: the history's end year
//   --expect-years <a,b,...>   with --check: the years compared with
//                              <dir>/territory-<Y>.png
//   --history-report <file>    with --check: `report --history --level full`
//   --screenshot <file.png>    save the window's contents after one second,
//                              then quit (needs a display; for review images)
//   --zoom <z> --centre <x> <y>  with --screenshot: show cell (x, y) at the
//                              centre at z screen pixels per cell
//   --mouse <x> <y>            with --screenshot: a mouse motion over the
//                              centre of cell (x, y) (markers hover too)
//   --faded                    start with the old (and faded) ruins shown
//   --expect-marker-years <a,b,...>  with --check: the years compared with
//                              <dir>/markers-<Y>.png (P4-04 9)
//   --expect-passes <n>        with --check: the world report's passes
//   --history-summary <file>   with --check: `report --history --level
//                              summary` (P4-05 8.1)
//   --select <target>          after opening, follow this link (c3, s12,
//                              rg4, e57), as if clicked (for screenshots)
//   --browser-group <word>     after opening, filter the events by group
//   --browser-full             after opening, the level full ("All events")
//   --search <text>            after opening, type this into the search field
//   --tab <browser|legend>     after opening, show this tab of the right pane
//   --size <w> <h>             with --screenshot: the window size
//   --play <from> <to>         play the history movie over [from, to] ("-":
//                              the default end) one second after opening
//                              (P4-06 9.1); --speed <s>, --skip-quiet on|off,
//                              --quit-at-end, --play-log, --no-pane
//
// Playback (spec P4-06 8): %PlayButton, %PlaySpeed and %PlaySkipQuiet on the
// year bar's first row (with %YearSlider), %Ticker (over the bottom of
// %MapView) with %TickerLines. _process hands the frame's time to the
// model's playback_advance; the flashes go to %MapView. Keys: Space play or
// pause, Shift+Space stop, - and = the speed, Q skip quiet years, T the
// ticker.

#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/check_button.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/file_dialog.hpp>
#include <godot_cpp/classes/h_slider.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/item_list.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/rich_text_label.hpp>
#include <godot_cpp/classes/tab_bar.hpp>
#include <godot_cpp/classes/tab_container.hpp>
#include <godot_cpp/classes/ref.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/classes/tree.hpp>
#include <godot_cpp/variant/string.hpp>

#include "viewer/layer_map_view.hpp"
#include "viewer/viewer_model.hpp"
#include "viewer/year_marks.hpp"

namespace unmapped {

class ViewerScreen : public godot::Control {
    GDCLASS(ViewerScreen, godot::Control)

public:
    ViewerScreen() = default;

    void _ready() override;
    void _unhandled_key_input(const godot::Ref<godot::InputEvent>& event) override;
    void _input(const godot::Ref<godot::InputEvent>& event) override;
    void _process(double delta) override;

    // --- Bound to Godot ------------------------------------------------------
    [[nodiscard]] godot::Ref<ViewerModel> get_model() const;
    // Opens a world as if chosen in the file dialog.
    bool open_world(const godot::String& path);
    // Selects a view (layer or composite; a model view index) as if clicked
    // in the layer list.
    void choose_view(int64_t index);
    // Shows the description of cell (x, y) as if the mouse were over it;
    // (-1, -1) as if it left the map.
    void hover_cell(int64_t x, int64_t y);

    // --- C++ only (used by the headless check) ---------------------------------
    [[nodiscard]] LayerMapView* map_view() const noexcept { return map_view_; }
    [[nodiscard]] godot::ItemList* layer_list() const noexcept { return layer_list_; }
    [[nodiscard]] godot::Tree* meta_tree() const noexcept { return meta_tree_; }
    [[nodiscard]] godot::Label* status_label() const noexcept { return status_label_; }
    [[nodiscard]] godot::Label* cell_label() const noexcept { return cell_label_; }
    [[nodiscard]] godot::Label* legend_title() const noexcept { return legend_title_; }
    [[nodiscard]] godot::ItemList* legend_list() const noexcept { return legend_list_; }
    [[nodiscard]] godot::Label* file_label() const noexcept { return file_label_; }
    [[nodiscard]] godot::HSlider* year_slider() const noexcept { return year_slider_; }
    [[nodiscard]] godot::SpinBox* year_field() const noexcept { return year_field_; }
    [[nodiscard]] godot::Label* year_label() const noexcept { return year_label_; }
    [[nodiscard]] godot::Label* year_counts() const noexcept { return year_counts_; }
    [[nodiscard]] YearMarks* year_marks() const noexcept { return year_marks_; }
    [[nodiscard]] godot::CheckButton* markers_toggle() const noexcept { return markers_toggle_; }
    [[nodiscard]] godot::CheckBox* mark_faded() const noexcept { return mark_faded_; }
    [[nodiscard]] godot::CheckBox* mark_events() const noexcept { return mark_events_; }
    [[nodiscard]] godot::CheckBox* mark_passes() const noexcept { return mark_passes_; }
    [[nodiscard]] godot::CheckBox* mark_sites() const noexcept { return mark_sites_; }
    [[nodiscard]] godot::CheckBox* mark_shrines() const noexcept { return mark_shrines_; }  // P5-08 11.2
    [[nodiscard]] godot::CheckBox* mark_temples() const noexcept { return mark_temples_; }
    [[nodiscard]] godot::CheckBox* mark_artifacts() const noexcept { return mark_artifacts_; }  // P5-11 11.2
    [[nodiscard]] godot::ItemList* marker_legend() const noexcept { return marker_legend_; }
    [[nodiscard]] godot::TabContainer* right_pane() const noexcept { return right_pane_; }
    [[nodiscard]] godot::Button* browser_back_button() const noexcept { return browser_back_; }
    [[nodiscard]] godot::Button* browser_forward_button() const noexcept { return browser_forward_; }
    [[nodiscard]] godot::LineEdit* browser_search() const noexcept { return browser_search_; }
    [[nodiscard]] godot::Tree* civ_list() const noexcept { return civ_list_; }
    [[nodiscard]] godot::Tree* figure_list() const noexcept { return figure_list_; }
    [[nodiscard]] godot::Tree* god_list() const noexcept { return god_list_; }  // P5-08 11.2
    [[nodiscard]] godot::Tree* artifact_list() const noexcept { return artifact_list_; }  // P5-11 11.2
    [[nodiscard]] godot::Tree* faction_list() const noexcept { return faction_list_; }    // FA-03 13.4
    [[nodiscard]] godot::RichTextLabel* hook_list() const noexcept { return hook_list_; }  // P6-07 14
    [[nodiscard]] int64_t hook_list_nsec() const noexcept { return last_hook_list_nsec_; }
    [[nodiscard]] godot::CheckBox* mark_guild_houses() const noexcept { return mark_guild_houses_; }  // FA-03 13.4
    [[nodiscard]] godot::CheckBox* mark_order_seats() const noexcept { return mark_order_seats_; }  // FA-04 14.4
    [[nodiscard]] godot::CheckBox* mark_harbours() const noexcept { return mark_harbours_; }  // P6-02 14.4
    [[nodiscard]] godot::CheckBox* mark_roads() const noexcept { return mark_roads_; }        // P6-03 18
    [[nodiscard]] godot::CheckBox* mark_trails() const noexcept { return mark_trails_; }      // P6-03 18
    [[nodiscard]] godot::CheckBox* mark_sea_routes() const noexcept { return mark_sea_routes_; }
    [[nodiscard]] godot::CheckBox* mark_old_roads() const noexcept { return mark_old_roads_; }
    [[nodiscard]] godot::CheckBox* mark_battlefields() const noexcept { return mark_battlefields_; }
    [[nodiscard]] godot::CheckBox* mark_tombs() const noexcept { return mark_tombs_; }
    [[nodiscard]] godot::CheckBox* mark_dens() const noexcept { return mark_dens_; }
    [[nodiscard]] godot::CheckBox* mark_land_marks() const noexcept { return mark_land_marks_; }
    [[nodiscard]] godot::CheckBox* mark_moods() const noexcept { return mark_moods_; }          // P6-08a 19
    [[nodiscard]] godot::CheckBox* mark_creatures() const noexcept { return mark_creatures_; }
    [[nodiscard]] godot::CheckBox* mark_plans() const noexcept { return mark_plans_; }  // P6-08 22
    [[nodiscard]] godot::CheckBox* mark_veil() const noexcept { return mark_veil_; }    // P6-08c 11
    [[nodiscard]] godot::CheckBox* mark_matter() const noexcept { return mark_matter_; }  // P6-09b 18
    [[nodiscard]] godot::TabBar* entity_tabs() const noexcept { return entity_tabs_; }
    [[nodiscard]] godot::ItemList* search_results() const noexcept { return search_results_; }
    [[nodiscard]] godot::OptionButton* event_scope() const noexcept { return event_scope_; }
    [[nodiscard]] godot::OptionButton* event_group() const noexcept { return event_group_; }
    [[nodiscard]] godot::CheckBox* event_all() const noexcept { return event_all_; }
    [[nodiscard]] godot::SpinBox* event_from() const noexcept { return event_from_; }
    [[nodiscard]] godot::SpinBox* event_to() const noexcept { return event_to_; }
    [[nodiscard]] godot::CheckBox* event_this_year() const noexcept { return event_this_year_; }
    [[nodiscard]] godot::CheckBox* follow_toggle() const noexcept { return follow_toggle_; }
    [[nodiscard]] godot::Button* follow_first_button() const noexcept { return follow_first_; }
    [[nodiscard]] godot::ItemList* event_list() const noexcept { return event_list_; }
    [[nodiscard]] godot::RichTextLabel* browser_detail() const noexcept { return browser_detail_; }
    // The browser's controls that can be disabled, for the check (B0).
    [[nodiscard]] std::vector<godot::Control*> browser_controls() const;
    // The time of the last %EventList rebuild and of the last highlight
    // handler (mask upload, frames), nanoseconds.
    [[nodiscard]] int64_t last_list_rebuild_nsec() const noexcept { return last_list_rebuild_nsec_; }
    [[nodiscard]] int64_t last_highlight_nsec() const noexcept { return last_highlight_nsec_; }
    // Playback (P4-06 8).
    [[nodiscard]] godot::Button* play_button() const noexcept { return play_button_; }
    [[nodiscard]] godot::OptionButton* play_speed() const noexcept { return play_speed_; }
    [[nodiscard]] godot::CheckBox* play_skip_quiet() const noexcept { return play_skip_quiet_; }
    [[nodiscard]] godot::Control* ticker() const noexcept { return ticker_; }
    [[nodiscard]] godot::Control* ticker_lines() const noexcept { return ticker_lines_; }
    [[nodiscard]] bool ticker_shown() const noexcept { return ticker_shown_; }
    // Lays the ticker out for the map view's current size (6.2).
    void layout_ticker();
    // The eight buttons of the year row, in their order in the row.
    [[nodiscard]] std::vector<godot::Button*> year_buttons() const;
    // The texts of %YearLabel and %YearCounts for the model's year (4.4).
    [[nodiscard]] godot::String year_label_text() const;
    [[nodiscard]] godot::String year_counts_text() const;
    // How long the last open_world took (the model's open and the first view
    // shown), in microseconds; -1 before any.
    [[nodiscard]] int64_t last_open_usec() const noexcept { return last_open_usec_; }
    // The list item showing a view, or -1; the view an item shows, or -1
    // (a group heading).
    [[nodiscard]] int64_t item_of_view(int64_t view) const;
    [[nodiscard]] int64_t view_of_item(int64_t item) const;

protected:
    static void _bind_methods();

private:
    template <class T>
    T* require(const char* unique_name);

    void on_open_pressed();
    void on_file_selected(const godot::String& path);
    void on_layer_list_selected(int64_t index);
    void on_cell_hovered(int64_t x, int64_t y);

    void on_world_opened(const godot::String& path);
    void on_world_open_failed(const godot::String& path, const godot::String& code, const godot::String& message);
    void on_world_closed();
    void on_view_selected(int64_t index);
    void on_view_failed(int64_t index, const godot::String& code, const godot::String& message);

    void on_year_changed(int64_t year);
    void on_view_image_changed(int64_t index);
    void on_year_slider_changed(double value);
    void on_year_field_changed(double value);
    void on_step_year(int64_t delta);
    void on_step_event(int64_t direction);
    void on_step_change(int64_t direction);

    void on_markers_changed();
    void on_marker_hovered(int64_t index);
    void on_markers_toggled(bool on);
    void on_marker_option_toggled(bool on, const godot::String& name);
    void push_markers();
    void push_routes();  // P6-03 18: the model's route overlay to the map view
    void push_land_marks();  // P6-05 16: the model's land-mark overlay to the map view
    void push_plans();  // P6-08 22: the model's plan shapes to the map view
    void update_marker_controls();
    void show_hover_text();
    void apply_view_options();

    // Browser (P4-05 6).
    void wire_browser();
    void on_browser_selection_changed();
    void on_event_list_changed();
    void on_highlight_changed();
    void on_cell_clicked(int64_t x, int64_t y, int64_t marker);
    void on_civ_list_selected();
    void on_figure_list_selected();
    void on_god_list_selected();
    void on_artifact_list_selected();
    void on_faction_list_selected();  // FA-03 13.4
    // P5-11 11.2: the State column of %ArtifactList at the shown year.
    void update_artifact_states();
    void update_god_list();  // FA-02 13.4
    void update_faction_list();  // FA-03 13.4: the guilds at the shown year (rebuilt on change)
    // P6-07 14: %HookList, the Hooks tab (entity tab 5), filled when a world
    // opens: the hooks grouped by template, links followed through the model.
    void update_hook_list();
    // P6-09b 18: the map's rings of the great matter's places (the Great
    // matter box, key G; at E only).
    void push_matter_rings();
    // The matter lines an actor's entry ends with (ViewerModel::get_matter_tail).
    void add_matter_tail(int64_t type, int64_t id);
    void on_hook_meta_clicked(const godot::Variant& meta);
    // Key H: the right pane shown, the Browser tab, the Hooks tab.
    void open_hooks_tab();
    void on_entity_tab_changed(int64_t tab);
    // Shows the list of the current entity tab (or the search results).
    void show_entity_list();
    void on_event_row_selected(int64_t index);
    void on_search_changed(const godot::String& text);
    void on_search_result_selected(int64_t index);
    void on_scope_selected(int64_t index);
    void on_group_selected(int64_t index);
    void on_event_all_toggled(bool on);
    void on_event_years_changed(double value);
    void on_this_year_toggled(bool on);
    void on_follow_toggled(bool on);
    void on_follow_first_pressed();
    void on_browser_back_pressed();
    void on_browser_forward_pressed();
    void on_detail_meta_clicked(const godot::Variant& meta);
    // P6-04 17: a cell link of the browser centres the map on the cell.
    void on_centre_requested(int64_t x, int64_t y);
    void browser_world_opened();
    void browser_world_closed();
    void update_browser_controls();
    void show_browser_detail();
    void push_highlight_frames();
    void scroll_event_list();
    void add_linked_text(const godot::Dictionary& linked, int64_t from_char = 0);
    void add_link(const godot::String& target, const godot::String& text);
    void apply_browser_options();

    // Playback (viewer_screen_playback.cpp).
    void wire_playback();
    void on_playback_changed();
    void on_ticker_changed();
    void on_playback_finished();
    void on_play_pressed();
    void on_play_speed_selected(int64_t index);
    void on_play_skip_toggled(bool on);
    void update_play_controls();
    void rebuild_ticker();
    // 9.1, 9.2: after the world opened and the start options were applied.
    // Returns false when --play was refused; sets play_pending_ when it will
    // play.
    bool apply_play_options(const godot::PackedStringArray& args);
    void refuse_play(const godot::String& text);
    // Resolves the default span and shows its start year (9.1).
    void prepare_play();
    void start_play();
    void quit_after_play();
    void bench_playback();
    void bench_play_frame();
    void finish_bench_playback();

    void show_status(const godot::String& text, bool is_error);
    void show_legend();
    void update_year_bar(bool marks = true);
    void apply_start_year(const godot::String& text);
    void run_check_deferred();
    void run_bench();
    void bench_frame_step();
    void finish_bench();
    void take_screenshot();

    godot::Ref<ViewerModel> model_;
    godot::Button* open_button_ = nullptr;
    godot::FileDialog* open_dialog_ = nullptr;
    godot::Label* file_label_ = nullptr;
    godot::ItemList* layer_list_ = nullptr;
    godot::Tree* meta_tree_ = nullptr;
    LayerMapView* map_view_ = nullptr;
    godot::Label* status_label_ = nullptr;
    godot::Label* cell_label_ = nullptr;
    godot::Label* legend_title_ = nullptr;
    godot::ItemList* legend_list_ = nullptr;
    godot::Button* year_back25_ = nullptr;
    godot::Button* year_back1_ = nullptr;
    godot::Button* year_prev_event_ = nullptr;
    godot::Button* year_prev_change_ = nullptr;
    godot::HSlider* year_slider_ = nullptr;
    YearMarks* year_marks_ = nullptr;
    godot::Button* year_next_change_ = nullptr;
    godot::Button* year_next_event_ = nullptr;
    godot::Button* year_forward1_ = nullptr;
    godot::Button* year_forward25_ = nullptr;
    godot::SpinBox* year_field_ = nullptr;
    godot::Label* year_label_ = nullptr;
    godot::Label* year_counts_ = nullptr;
    godot::CheckButton* markers_toggle_ = nullptr;
    godot::CheckBox* mark_faded_ = nullptr;
    godot::CheckBox* mark_events_ = nullptr;
    godot::CheckBox* mark_passes_ = nullptr;
    godot::CheckBox* mark_sites_ = nullptr;  // P5-04 11.3, P5-06 11.4: mines and towers
    godot::CheckBox* mark_shrines_ = nullptr;  // P5-08 11.2: shrines (with Sites on)
    godot::CheckBox* mark_temples_ = nullptr;  // temples and hidden sanctums (with Sites on)
    godot::CheckBox* mark_artifacts_ = nullptr;  // P5-11 11.2: artifacts at their place
    godot::CheckBox* mark_guild_houses_ = nullptr;  // FA-03 13.4: guild houses (with Sites on)
    godot::CheckBox* mark_order_seats_ = nullptr;   // FA-04 14.4: order seats (with Sites on)
    godot::CheckBox* mark_harbours_ = nullptr;      // P6-02 14.4: harbours (with Sites on)
    godot::CheckBox* mark_roads_ = nullptr;         // P6-03 18: the drawn roads and pass roads
    godot::CheckBox* mark_trails_ = nullptr;        // P6-03 18
    godot::CheckBox* mark_sea_routes_ = nullptr;    // P6-03 18
    godot::CheckBox* mark_old_roads_ = nullptr;     // P6-03 18
    godot::CheckBox* mark_battlefields_ = nullptr;  // P6-04 17
    godot::CheckBox* mark_tombs_ = nullptr;         // P6-04 17: tombs, barrows and graves
    godot::CheckBox* mark_dens_ = nullptr;          // P6-04a 16
    godot::CheckBox* mark_land_marks_ = nullptr;    // P6-05 16
    godot::CheckBox* mark_moods_ = nullptr;         // P6-08a 19
    godot::CheckBox* mark_creatures_ = nullptr;
    godot::CheckBox* mark_plans_ = nullptr;         // P6-08 22
    godot::CheckBox* mark_veil_ = nullptr;          // P6-08c 11
    godot::CheckBox* mark_matter_ = nullptr;        // P6-09b 18: the Great matter box (key G), off by default
    godot::ItemList* marker_legend_ = nullptr;
    godot::TabContainer* right_pane_ = nullptr;
    godot::Button* browser_back_ = nullptr;
    godot::Button* browser_forward_ = nullptr;
    godot::LineEdit* browser_search_ = nullptr;
    godot::TabBar* entity_tabs_ = nullptr;
    godot::Tree* civ_list_ = nullptr;
    godot::Tree* figure_list_ = nullptr;  // P5-06 11.3: the Figures tab of %EntityTabs
    godot::Tree* god_list_ = nullptr;     // P5-08 11.2: the Gods tab (gods, then FA-02 13.4's four sections)
    godot::String gods_shown_;            // FA-02 13.4: the followings the Gods tab shows (rebuilt on change)
    godot::Tree* artifact_list_ = nullptr;  // P5-11 11.2: the Artifacts tab
    godot::Tree* faction_list_ = nullptr;   // FA-03 13.4: the Factions tab (the guilds at the shown year)
    godot::RichTextLabel* hook_list_ = nullptr;  // P6-07 14: the Hooks tab
    int64_t last_hook_list_nsec_ = 0;            // P6-07 14: the time the Hooks tab took to fill
    godot::String factions_shown_;          // FA-03 13.4: what the Factions tab shows (rebuilt on change)
    godot::ItemList* search_results_ = nullptr;
    godot::OptionButton* event_scope_ = nullptr;
    godot::OptionButton* event_group_ = nullptr;
    godot::CheckBox* event_all_ = nullptr;
    godot::SpinBox* event_from_ = nullptr;
    godot::SpinBox* event_to_ = nullptr;
    godot::CheckBox* event_this_year_ = nullptr;
    godot::CheckBox* follow_toggle_ = nullptr;
    godot::Button* follow_first_ = nullptr;
    godot::ItemList* event_list_ = nullptr;
    godot::RichTextLabel* browser_detail_ = nullptr;
    bool updating_browser_ = false;   // signals from our own updates are ignored
    godot::PackedInt64Array event_ids_;  // the ids %EventList shows, row order
    godot::Array search_rows_;           // the rows %SearchResults shows
    godot::PackedStringArray group_words_;
    std::map<int64_t, godot::Ref<godot::ImageTexture>> swatches_;  // by colour
    int64_t mask_version_shown_ = -1;
    int64_t last_list_rebuild_nsec_ = 0;
    int64_t last_highlight_nsec_ = 0;
    godot::String start_select_;
    godot::String start_group_;
    bool start_full_ = false;
    godot::String start_search_;
    godot::String start_tab_;
    int64_t start_width_ = -1;
    int64_t start_height_ = -1;
    int64_t hovered_marker_ = -1;
    godot::Dictionary marker_glyphs_;  // glyph name -> {radius, cells}, filled on first use
    godot::Array marker_legend_rows_;  // the key list's rows as last shown
    godot::Array legend_rows_;         // the legend's rows as last shown
    std::map<std::vector<int32_t>, godot::Ref<godot::ImageTexture>> legend_icons_;  // by colour list
    bool wired_ = false;
    bool updating_year_bar_ = false;  // value_changed from our own updates is ignored
    int64_t hover_x_ = -1;            // the cell last hovered, (-1, -1) for none
    int64_t hover_y_ = -1;
    int64_t last_open_usec_ = -1;
    std::vector<int64_t> item_view_;  // per list item: view index, -1 for a heading
    std::vector<int64_t> view_item_;  // per view: list item
    int64_t start_hover_x_ = -1;
    int64_t start_hover_y_ = -1;

    godot::Button* play_button_ = nullptr;
    godot::OptionButton* play_speed_ = nullptr;
    godot::CheckBox* play_skip_quiet_ = nullptr;
    godot::Control* ticker_ = nullptr;
    godot::Control* ticker_lines_ = nullptr;
    bool ticker_shown_ = true;  // key T
    // --play (9.1).
    bool play_pending_ = false;
    int64_t play_from_ = -1;  // as given; -1 for "-"
    int64_t play_to_ = -1;
    int64_t play_p0_ = -1;  // resolved by prepare_play
    int64_t play_p1_ = -1;
    bool play_log_ = false;
    bool quit_at_end_ = false;
    bool play_logging_ = false;  // a --play session is running: frames are counted
    int64_t play_frame_ = 0;
    // --bench (10): the real-frame playback pass.
    bool bench_play_frames_ = false;
    int64_t bench_play_last_ = -1;
    std::vector<int64_t> bench_play_times_;

    godot::String check_reference_dir_;
    int64_t check_expect_layers_ = -1;
    int64_t check_expect_composites_ = -1;
    godot::String check_expect_history_;
    int64_t check_expect_end_year_ = -1;
    godot::String check_expect_years_;
    godot::String check_history_report_;
    godot::String check_expect_marker_years_;
    godot::String check_history_summary_;
    int64_t check_expect_passes_ = -1;
    int64_t check_expect_mines_ = -1;
    int64_t check_expect_library_ = -1;
    bool check_expect_depths_ = false;  // P5-07 11.2: checks M13 and M14 must find their cases
    bool check_expect_pantheon_ = false;  // P5-08 11.2: checks M16 to M18 and B16 must find their cases
    bool check_expect_cast_out_ = false;  // P5-11a 10.1: check B18 must find a casting-out
    bool check_expect_deed_ = false;  // P5-11b 14: check B19 must find a ruler's dark deed
    bool check_expect_vassal_ = false;  // FA-01 16.4: check V0 must find a vassal bond at the present
    bool check_expect_hidden_cult_ = false;   // FA-02 13.4: check G0 must find a hidden cult at the present
    bool check_expect_faith_change_ = false;  // FA-02 13.4: check G1 must find a faith_changed
    bool check_expect_refuge_ = false;        // FA-02 13.4: check G2 must find a refuge
    bool check_expect_guilds_ = false;             // FA-03 13.4: check K0 runs on the six guilds
    bool check_expect_guild_driven_out_ = false;   // FA-03: check K1 must find a guild_driven_out
    bool check_expect_house_move_ = false;         // FA-03: check K2 must find a guild_house_moved
    bool check_expect_guild_return_ = false;       // FA-03a: check K3 must find a guild's return
    bool check_expect_orders_ = false;             // FA-04 14.4: check O0 must find orders and a seat
    bool check_expect_order_exile_ = false;        // FA-04: check O1 must find an order gone into exile
    bool check_expect_order_watch_ = false;        // FA-04: check O2 must find an order keeping watch
    bool check_expect_seat_lost_ = false;          // FA-04: check O3 must find an order_seat_lost
    bool check_expect_order_chapter_ = false;      // FA-04: check O4 must find an order_chapter
    bool check_expect_order_battle_ = false;       // FA-04a: check O5 must find a battle citing an order
    bool check_expect_battle_order_ = false;       // FA-05: check O6 must find a battle naming an order
    bool check_expect_ended_tower_ = false;        // FA-05: check M24 must find an ended tower
    bool check_expect_roads_ = false;            // P6-02 14.4
    bool check_expect_landfall_ = false;
    bool check_expect_trail_ = false;       // P6-03 18
    bool check_expect_sea_route_ = false;
    bool check_expect_old_road_ = false;
    bool check_expect_ferry_ = false;
    bool check_expect_rock_ = false;  // P6-07a 14.3
    bool check_expect_plans_ = false;       // P6-08 22
    bool check_expect_mixed_plan_ = false;  // P6-08 22
    bool check_expect_lots_ = false;        // P6-08b 20
    bool check_expect_veil_ = false;        // P6-08c 20
    bool check_expect_below_lots_ = false;
    bool check_expect_great_ = false;
    bool check_expect_governed_ = false;
    bool check_expect_dwarf_forms_ = false;
    bool check_expect_link_ = false;  // P6-08c r5: U17
    bool check_expect_ruin_books_ = false;  // P6-06a 4.1
    bool check_expect_sites_ = false;  // P6-04 17
    bool check_expect_tomb_ = false;
    bool check_expect_grave_ = false;
    bool check_expect_dungeon_ = false;
    bool check_expect_restless_ = false;
    bool check_expect_den_ = false;      // P6-04a 16: S7
    bool check_expect_plundered_ = false;  // P6-06 12: C3
    std::vector<godot::String> check_expect_hooks_;  // P6-07 14: --expect-hook <key>, Q4
    bool check_expect_carried_ = false;  // S8
    bool check_expect_lesser_ = false;   // S9
    bool check_expect_land_marks_ = false;  // P6-05 16
    bool check_expect_moods_ = false;  // P6-08a 19
    bool check_expect_fae_wood_ = false;
    bool check_expect_blight_core_ = false;
    bool check_expect_creatures_ = false;
    bool check_expect_successor_ = false;
    bool check_expect_crossing_ = false;
    bool check_expect_gentle_ = false;
    std::vector<godot::String> check_expect_monster_kinds_;  // P6-09a 15: N0
    std::vector<godot::String> check_expect_matters_;         // P6-09b 18: --expect-matter <key>, GM-V3
    std::vector<godot::String> check_expect_lesser_matters_;  // --expect-lesser-matter <key>
    std::vector<int64_t> check_expect_sides_;                 // P6-09e 19: --expect-sides <n>, GM-V6
    bool check_expect_two_sided_ = false;
    bool check_expect_dark_side_ = false;
    bool check_expect_merged_side_ = false;
    bool check_expect_borrowed_voice_ = false;
    bool check_expect_advocate_ = false;
    bool start_great_matter_ = false;                         // --great-matter: the box on at the start
    bool check_expect_monster_moved_ = false;                // N1
    bool check_expect_wasting_ = false;                      // N2
    bool check_expect_dark_place_ = false;
    bool check_expect_blight_mark_ = false;
    bool check_expect_region_mark_ = false;
    bool check_expect_refuge_mark_ = false;
    bool check_expect_site_group_ = false;
    bool check_expect_burial_offset_ = false;
    bool check_expect_pass_improved_ = false;
    bool check_expect_artifacts_ = false;  // P5-11 11.2: checks M19 to M21 and B17 must find their cases
    double start_zoom_ = 0.0;
    int64_t start_centre_x_ = -1;
    int64_t start_centre_y_ = -1;
    int64_t start_mouse_x_ = -1;
    int64_t start_mouse_y_ = -1;
    bool start_faded_ = false;
    godot::String screenshot_path_;
    godot::String bench_world_;
    bool bench_ = false;
    // --bench (spec P4-05 12.3): the screen's steps of the last year change,
    // nanoseconds: (c) view_image_changed (texture update), (d) the
    // markers_changed handler, (f) the legend rebuild, (g) the year bar,
    // (h) the other year_changed work (the hover text).
    struct YearSteps {
        int64_t image = 0;
        int64_t markers = 0;
        int64_t legend = 0;
        int64_t year_bar = 0;
        int64_t hover = 0;
        int64_t highlight = 0;  // P4-05 7: the highlight_changed handler (mask upload, frames)
        int64_t list = 0;       // P4-05 7: the event_list_changed handler (list rebuild)
    };
    void bench_browser_filters();
    YearSteps year_steps_;
    // The windowed pass: one year change per frame, timed from set_year to
    // the next frame_post_draw.
    std::vector<int64_t> bench_frame_years_;
    std::size_t bench_frame_next_ = 0;
    int64_t bench_frame_start_ = -1;
    int64_t bench_frame_year_ = -1;
    int64_t bench_frame_idle_ = 0;  // frames drawn without a year change, timed too
    std::vector<std::pair<int64_t, int64_t>> bench_frame_times_;  // (year, nsec); year -1: idle frame, -2: zoom
    std::vector<int64_t> bench_frame_set_year_;  // round 2: the set_year call alone in the windowed pass, nsec
    // P6-05 16: zoom changes across SITE_GROUP_ZOOM still to time in the
    // windowed pass, about this cell (-1: none).
    int64_t bench_zoom_left_ = 0;
    godot::Vector2 bench_zoom_cell_{-1.0F, -1.0F};
    void bench_zoom_sync();
};

}  // namespace unmapped
