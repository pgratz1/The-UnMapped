// V3D-15 the flat walk (docs/specs/v3d-15-flat-walk.md): the scene's side of
// flat_walk.hpp and walk_collide.hpp. The keys of 4, applying the step, the
// collision cells built from the placement data (6.4), F1 to F3 and F11, the
// Alt view keys, the picture key and the lines of 8. VR runs and scripted
// runs never come here (walk_active_ is false for them).

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/file_dialog.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/text_server.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/viewport_texture.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/classes/worker_thread_pool.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/crags.hpp"
#include "terrain/terrain_preview.hpp"

namespace unmapped {

namespace {

godot::String to_godot(const std::string& text) { return godot::String::utf8(text.c_str(), static_cast<int64_t>(text.size())); }

std::string to_utf8(const godot::String& text) {
    const godot::CharString utf8 = text.utf8();
    return std::string(utf8.get_data(), static_cast<std::size_t>(utf8.length()));
}

std::uint64_t now_usec() { return godot::Time::get_singleton()->get_ticks_usec(); }

constexpr std::size_t WALK_CACHE_CELLS = 64;  // 6.4
constexpr double WALK_PREFETCH_ABOVE_M = 64.0; // r3: flying this low, the cells round the feet are built too
constexpr double WALK_HOLD_REACH_M = 1.0;      // r3: the cells of points this near the feet must be built to move
constexpr double TOUR_TEXT_FADE_SECONDS = 1.5; // r3 (item 5): the tour text's fade (r19: its time is terrain::tour_text_seconds)
constexpr int WALK_AHEAD = 2;                 // the 5 x 5 cells round the player

std::string ms2(std::uint64_t usec) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.2f", static_cast<double>(usec) / 1000.0);
    return buf;
}

}  // namespace

// --- Options and the start ---------------------------------------------------------------

void TerrainPreview::walk_options_done(const godot::PackedStringArray& /*args*/) {
    for (const std::string& line : terrain::refuse_walk_options(walk_opts_, given_options_, vr_.vr)) {
        godot::UtilityFunctions::print("TerrainPreview: ", to_godot(line));
    }
    walk_active_ = !vr_.vr && !scripted_ && !perf_ && replay_path_.empty() && picture_pairs_.empty() && !foot_report_ &&
                   !option_given("--walk-check") && !tour_run_ && attrib_label_.is_empty();  // V3D-16: --tour-run and --attribute drive the camera
    if (walk_active_ && walk_opts_.fullscreen && godot::DisplayServer::get_singleton()->get_name() != "headless") {
        godot::DisplayServer::get_singleton()->window_set_mode(godot::DisplayServer::WINDOW_MODE_FULLSCREEN);
    }
    if (walk_active_) {
        hud_details_ = false;  // 8.2: the short HUD in interactive runs
    }
    walk_keep_tris_ = option_given("--walk-check");
    vr_collide_ = vr_.vr && !walk_opts_.no_collide;  // r5 (16.3)
    if (vr_.vr) {
        godot::UtilityFunctions::print("TerrainPreview: vr: collision ", vr_collide_ ? "on" : "off (--no-collide)");
    }
    walk_sync_ = !walk_active_;  // the checks build a missing cell where it is needed
    if ((walk_active_ || walk_keep_tris_) && camera_ != nullptr) {
        // r3: the near plane of 1 m cut whatever came nearer (a trunk, a
        // boulder, the lake's surface ahead of the eye); VR's 0.05 m.
        camera_->set_near(WALK_NEAR_M);
    }
    if (walk_active_) {
        walk_script_load();
    } else if (!walk_opts_.script.empty()) {
        godot::UtilityFunctions::print("TerrainPreview: --walk-script needs an interactive run (it is ignored)");
    }
}

double TerrainPreview::walk_radius() const {
    if (camera_ == nullptr) {
        return terrain::PLAYER_R;
    }
    double aspect = 16.0 / 9.0;
    if (get_viewport() != nullptr) {
        const godot::Rect2 r = get_viewport()->get_visible_rect();
        if (r.size.y > 0.0f) {
            aspect = static_cast<double>(r.size.x / r.size.y);
        }
    }
    return terrain::walk_clearance(static_cast<double>(camera_->get_near()), static_cast<double>(camera_->get_fov()), aspect);
}

std::array<int, 2> TerrainPreview::walk_cell_of(double X, double Z) const {
    if (!scene_.layout) {
        return {0, 0};
    }
    const double half = static_cast<double>(scene_.layout->n / 2);
    return {static_cast<int>(std::floor(X / 16.0 + half + 0.5)), static_cast<int>(std::floor(Z / 16.0 + half + 0.5))};
}

terrain::WalkWorld TerrainPreview::walk_world() {
    terrain::WalkWorld w;
    w.collide.support = [this](double X, double Z) {
        const auto x = static_cast<float>(X);
        const auto z = static_cast<float>(Z);
        // r3 (item 4): the eye about 1 m above deep water (VR keeps swim_support).
        const std::optional<float> level = water_level_at(x, z);
        return terrain::flat_wade_support(static_cast<double>(terrain::ground_drawn(scene_.field, x, z)),
                                          level ? std::optional<double>(static_cast<double>(*level)) : std::nullopt);
    };
    w.collide.radius = walk_radius();
    w.ground = [this](double X, double Z) {
        return static_cast<double>(terrain::ground_drawn(scene_.field, static_cast<float>(X), static_cast<float>(Z)));
    };
    if (!walk_opts_.no_collide) {
        w.collide.shapes_at = [this](double X, double Z) {
            const std::array<int, 2> c = walk_cell_of(X, Z);
            return walk_cell(c[0], c[1], walk_sync_);
        };
    }
    w.bound = scene_.layout ? 16.0 * static_cast<double>(scene_.layout->n) - 1.0 : 1.0e9;
    return w;
}

void TerrainPreview::walk_apply() {
    fly_.x = static_cast<float>(walk_.x);
    fly_.y = static_cast<float>(walk_.camera_y);
    fly_.z = static_cast<float>(walk_.z);
    fly_.heading_deg = static_cast<float>(walk_.heading_deg);
    fly_.pitch_deg = static_cast<float>(walk_.pitch_deg);
    apply_camera();
}

void TerrainPreview::walk_flash(const godot::String& text, double seconds) {
    flash_text_ = text;
    flash_until_us_ = now_usec() + static_cast<std::uint64_t>(seconds * 1.0e6);
    show_status();
}

void TerrainPreview::walk_mode_line() {
    const std::string line = terrain::walk_mode_line(walk_.mode);
    godot::UtilityFunctions::print("TerrainPreview: ", to_godot(line));
    walk_flash(to_godot(line), 2.0);
}

terrain::FreeResult TerrainPreview::walk_place_here(double x, double z) {
    walk_build_around(x, z);
    const terrain::FreeResult r = terrain::place_walk(walk_, x, z, walk_world());
    if (const std::string line = terrain::walk_free_line(r); !line.empty()) {
        godot::UtilityFunctions::print("TerrainPreview: ", to_godot(line));
        walk_flash(to_godot(line), 3.0);
    }
    return r;
}

void TerrainPreview::walk_start() {
    if (!walk_active_ || !scene_.layout) {
        return;
    }
    walk_cells_clear();
    if (opt_fly_index_) {
        walk_.fly_index = *opt_fly_index_;
    }
    start_walks_ = terrain::start_walks(walk_opts_.walk, opt_above_ ? std::optional<double>(static_cast<double>(*opt_above_)) : std::nullopt);
    walk_.heading_deg = static_cast<double>(start_.heading_deg);
    if (start_walks_) {
        start_.pitch_deg = opt_pitch_.value_or(0.0f);
        walk_.pitch_deg = static_cast<double>(start_.pitch_deg);
        walk_place_here(static_cast<double>(start_.x), static_cast<double>(start_.z));
    } else {
        walk_.pitch_deg = static_cast<double>(start_.pitch_deg);
        terrain::place_fly(walk_, static_cast<double>(start_.x), static_cast<double>(start_.y), static_cast<double>(start_.z), walk_world());
    }
    godot::UtilityFunctions::print("TerrainPreview: ", to_godot(terrain::walk_mode_line(walk_.mode)));
    walk_apply();
}

void TerrainPreview::walk_tour_place(const terrain::TourPlace& p) {
    const terrain::Vec2 w = terrain::cell_to_world(*scene_.layout, p.cx, p.cy);
    const terrain::WalkMode before = walk_.mode;
    walk_.heading_deg = p.heading.value_or(0.0);
    if (terrain::tour_stop_walks(p.above)) {
        walk_.pitch_deg = 0.0;
        walk_place_here(static_cast<double>(w.x), static_cast<double>(w.z));
    } else {
        walk_.pitch_deg = -20.0;
        const double y = static_cast<double>(terrain::ground_top(scene_.field, w.x, w.z)) + *p.above;
        terrain::place_fly(walk_, static_cast<double>(w.x), y, static_cast<double>(w.z), walk_world());
    }
    if (walk_.mode != before) {
        walk_mode_line();
    }
    walk_apply();
}

// --- The frame ---------------------------------------------------------------------------

void TerrainPreview::walk_process(double delta) {
    const bool dialog_open = open_dialog_ != nullptr && open_dialog_->is_visible();
    // Mouse look follows the window's focus (Paul, 2026-11-29).
    const bool focused = get_window() != nullptr && get_window()->has_focus() && !dialog_open;
    if (focused != focused_) {
        focused_ = focused;
        set_mouse(terrain::mouse_next(mouse_, focused ? terrain::MouseEvent::focus_in : terrain::MouseEvent::focus_out, interactive()));
    }
    terrain::WalkInput in;
    if (!dialog_open) {
        godot::Input* input = godot::Input::get_singleton();
        auto held = [input](godot::Key k) { return input->is_physical_key_pressed(k); };
        terrain::WalkKeys& k = in.keys;
        k.w = held(godot::KEY_W);
        k.a = held(godot::KEY_A);
        k.s = held(godot::KEY_S);
        k.d = held(godot::KEY_D);
        k.e = held(godot::KEY_E);
        k.q = held(godot::KEY_Q);
        k.space = held(godot::KEY_SPACE);
        k.ctrl = input->is_key_pressed(godot::KEY_CTRL);
        k.shift = input->is_key_pressed(godot::KEY_SHIFT);
        k.left = held(godot::KEY_LEFT);
        k.right = held(godot::KEY_RIGHT);
        k.up = held(godot::KEY_UP);
        k.down = held(godot::KEY_DOWN);
        if (input->is_key_pressed(godot::KEY_ALT)) {
            // Alt + letter is a view key: it moves nothing.
            k.w = k.a = k.s = k.d = k.e = k.q = false;
        }
    }
    in.yaw_deg = static_cast<double>(pending_yaw_);
    in.pitch_deg = static_cast<double>(pending_pitch_);
    pending_yaw_ = 0.0f;
    pending_pitch_ = 0.0f;
    (void)walk_script_frame(in);
    boost_ = in.keys.ctrl || walk_.latch;
    walk_cells_frame(walk_.x, walk_.z, walk_.f, walk_.mode != terrain::WalkMode::walk);
    terrain::WalkWorld world = walk_world();
    if (walk_.mode == terrain::WalkMode::walk && !walk_opts_.no_collide && scene_.layout) {
        // r3 (item 7): no main-thread build while walking: until the cells
        // round the feet are built (on workers) the walker waits.
        const int n = scene_.layout->n;
        for (const double ox : {-WALK_HOLD_REACH_M, 0.0, WALK_HOLD_REACH_M}) {
            for (const double oz : {-WALK_HOLD_REACH_M, 0.0, WALK_HOLD_REACH_M}) {
                const std::array<int, 2> c = walk_cell_of(walk_.x + ox, walk_.z + oz);
                if (c[0] >= 0 && c[1] >= 0 && c[0] < n && c[1] < n && walk_cells_.find(c[1] * n + c[0]) == walk_cells_.end()) {
                    world.hold = true;
                }
            }
        }
        if (world.hold) {
            ++walk_holds_;
        }
    }
    walk_late_usec_ = 0;
    const std::uint64_t t0 = now_usec();
    const terrain::WalkEvents ev = terrain::walk_step(walk_, in, delta, world);
    const std::uint64_t spent = now_usec() - t0;
    const std::uint64_t query = spent > walk_late_usec_ ? spent - walk_late_usec_ : 0;
    ++walk_query_count_;
    walk_query_usec_ += query;
    walk_query_max_usec_ = std::max(walk_query_max_usec_, query);
    if (ev.mode_changed) {
        walk_mode_line();
    }
    if (walk_.mode == terrain::WalkMode::walk) {
        // r3 (engineer's aid): the eye's least height over the drawn water.
        if (const std::optional<float> wl = drawn_water_surface_at(static_cast<float>(walk_.x), static_cast<float>(walk_.z))) {
            const double clear = walk_.camera_y - static_cast<double>(*wl);
            if (clear < walk_water_clear_min_) {
                walk_water_clear_min_ = clear;
                walk_water_clear_x_ = walk_.x;
                walk_water_clear_z_ = walk_.z;
            }
        }
    }
    walk_apply();
    near_frame();
    markers_frame(fly_.x, fly_.y, fly_.z);
    if (!flash_text_.is_empty() && now_usec() >= flash_until_us_) {
        flash_text_ = godot::String();
        show_status();
    }
    vr_shot_drain(false);  // F2's pictures
    flat_tour_text_frame();
    if (open_button_ != nullptr && !hud_off_) {
        // r3 (item 6): the button only while the mouse is free.
        const bool show = !mouse_.captured;
        if (open_button_->is_visible() != show) {
            open_button_->set_visible(show);
        }
    }
    update_hud();
}

// --- r3: --walk-script ---------------------------------------------------------------------

void TerrainPreview::walk_script_load() {
    if (walk_opts_.script.empty()) {
        return;
    }
    const godot::String text = godot::FileAccess::get_file_as_string(to_godot(walk_opts_.script));
    std::string error;
    walk_script_ = terrain::parse_walk_script(to_utf8(text), &error);
    if (!error.empty() || walk_script_.empty()) {
        godot::UtilityFunctions::printerr("TerrainPreview: --walk-script ", to_godot(walk_opts_.script), ": ",
                                          to_godot(error.empty() ? std::string("no steps") : error));
        walk_script_.clear();
        return;
    }
    walk_script_on_ = true;
    walk_script_at_ = 0;
    walk_script_left_ = -1;
    godot::UtilityFunctions::print("walk: script ", to_godot(walk_opts_.script), ", ", static_cast<int64_t>(walk_script_.size()), " steps");
}

bool TerrainPreview::walk_script_frame(terrain::WalkInput& in) {
    if (!walk_script_on_) {
        return false;
    }
    in.keys = terrain::WalkKeys{};
    while (walk_script_at_ < walk_script_.size()) {
        const terrain::WalkScriptStep& st = walk_script_[walk_script_at_];
        switch (st.op) {
            case terrain::WalkScriptStep::Op::shot:
                flat_shot();
                ++walk_script_at_;
                continue;
            case terrain::WalkScriptStep::Op::tour:
                (void)tour_step_flat(1);
                ++walk_script_at_;
                continue;
            case terrain::WalkScriptStep::Op::quit:
                vr_shot_drain(true);
                walk_script_on_ = false;
                godot::UtilityFunctions::print("walk: script done");
                get_tree()->quit(0);
                return true;
            case terrain::WalkScriptStep::Op::aim:
            case terrain::WalkScriptStep::Op::press: {
                const bool press = st.op == terrain::WalkScriptStep::Op::press;
                if (walk_script_left_ < 0) {
                    // The n-th nearest tree or rock round the walker (built here: a script, not play).
                    std::vector<std::array<double, 3>> found;  // distance, x, z
                    const std::array<int, 2> c = walk_cell_of(walk_.x, walk_.z);
                    for (const auto& [key, shapes] : walk_build_block(c[0] - 1, c[1] - 1, c[0] + 1, c[1] + 1, true, markers_on_)) {
                        (void)key;
                        for (const terrain::Shape& sh : shapes) {
                            const bool rock = sh.kind == terrain::Shape::Kind::rock;
                            if (st.wood) {
                                // r5: a stump or log, as low wood or (r4) as a stump's or snag's slabs.
                                const bool low = sh.what == terrain::ObstacleWhat::wood;
                                const bool slabbed = sh.kind == terrain::Shape::Kind::tree && sh.slot >= 0 && sh.slot < terrain::SPECIES_SLOTS &&
                                                     (terrain::SPECIES[static_cast<std::size_t>(sh.slot)].kind == terrain::STUMP_KIND ||
                                                      terrain::SPECIES[static_cast<std::size_t>(sh.slot)].kind == 4);
                                if (!low && !slabbed) {
                                    continue;
                                }
                                const double d = std::hypot(sh.ox - walk_.x, sh.oz - walk_.z);
                                if (std::none_of(found.begin(), found.end(), [&](const auto& f) { return std::abs(f[0] - d) < 1e-6; })) {
                                    found.push_back({d, sh.ox, sh.oz});
                                }
                                continue;
                            }
                            if (rock != st.rock || (!rock && sh.kind != terrain::Shape::Kind::tree) || sh.what == terrain::ObstacleWhat::marker) {
                                continue;
                            }
                            double tx = sh.ox, tz = sh.oz;
                            if (!rock && sh.slabs) {
                                // The trunk where the eye meets it (a leaning stem is aimed at there).
                                double best = 1e30;
                                for (const terrain::Slab& sl : *sh.slabs) {
                                    const double dy = std::abs(0.5 * (sl.y0 + sl.y1) - walk_.camera_y);
                                    if (dy < best) {
                                        best = dy;
                                        tx = sl.o.cx;
                                        tz = sl.o.cz;
                                    }
                                }
                            }
                            const double d = std::hypot(tx - walk_.x, tz - walk_.z);
                            if (std::none_of(found.begin(), found.end(), [&](const auto& f) { return std::abs(f[0] - d) < 1e-6; })) {
                                found.push_back({d, tx, tz});
                            }
                        }
                    }
                    std::sort(found.begin(), found.end());
                    const auto nth = static_cast<std::size_t>(st.value) - 1;
                    if (nth >= found.size()) {
                        godot::UtilityFunctions::print("walk: script finds no ", st.wood ? "stump or log" : st.rock ? "rock" : "tree", " to aim at");
                        ++walk_script_at_;
                        continue;
                    }
                    walk_script_target_ = {found[nth][1], found[nth][2]};
                    walk_script_last_ = {walk_.x, walk_.z};
                    walk_script_still_ = 0;
                    walk_script_left_ = press ? 900 : 1;
                    godot::UtilityFunctions::print("walk: script aims at a ", st.wood ? "stump or log" : st.rock ? "rock" : "tree", " ", found[nth][0], " m away (", found[nth][1], " ", found[nth][2], ")");
                }
                const double h = std::atan2(walk_script_target_[0] - walk_.x, -(walk_script_target_[1] - walk_.z)) * 180.0 / 3.14159265358979323846;
                in.yaw_deg += std::remainder(h - walk_.heading_deg, 360.0);
                if (press) {
                    // W towards the target, turned to it every frame, until the walker is stopped.
                    in.keys.w = true;
                    const double moved = std::hypot(walk_.x - walk_script_last_[0], walk_.z - walk_script_last_[1]);
                    walk_script_last_ = {walk_.x, walk_.z};
                    walk_script_still_ = moved < 0.002 ? walk_script_still_ + 1 : 0;
                }
                if (--walk_script_left_ <= 0 || walk_script_still_ >= 20) {
                    if (press) {
                        char line[120];
                        std::snprintf(line, sizeof line, "walk: script pressed to %.2f m from the target's axis", std::hypot(walk_script_target_[0] - walk_.x, walk_script_target_[1] - walk_.z));
                        godot::UtilityFunctions::print(line);
                    }
                    walk_script_left_ = -1;
                    ++walk_script_at_;
                }
                return true;
            }
            case terrain::WalkScriptStep::Op::turn:
            case terrain::WalkScriptStep::Op::pitch:
                (st.op == terrain::WalkScriptStep::Op::turn ? in.yaw_deg : in.pitch_deg) += st.value;
                ++walk_script_at_;
                return true;
            case terrain::WalkScriptStep::Op::keys:
                if (walk_script_left_ < 0) {
                    walk_script_left_ = st.frames;
                }
                in.keys = st.keys;
                if (--walk_script_left_ <= 0) {
                    walk_script_left_ = -1;
                    ++walk_script_at_;
                    if (st.keys.w || st.keys.a || st.keys.s || st.keys.d) {
                        // Where the step ended (for reading a picture run's log).
                        char line[160];
                        std::snprintf(line, sizeof line, "walk: script step %zu ended at %.2f %.2f, feet %.2f, %s, frames held so far %llu", walk_script_at_,
                                      walk_.x, walk_.z, walk_.f, walk_.on_ground ? "on the ground" : "in the air",
                                      static_cast<unsigned long long>(walk_holds_));
                        godot::UtilityFunctions::print(line);
                    }
                }
                return true;
        }
    }
    walk_script_on_ = false;
    return true;
}

// --- Keys --------------------------------------------------------------------------------

void TerrainPreview::walk_key(const godot::InputEventKey& key) {
    if (!key.is_pressed() || key.is_echo()) {
        return;
    }
    const godot::Key code = key.get_physical_keycode();
    const char letter = code >= godot::KEY_A && code <= godot::KEY_Z ? static_cast<char>('A' + (code - godot::KEY_A)) : 0;
    if (key.is_alt_pressed()) {
        // Alt + letter: the view keys (Ctrl and Shift are not tested, so
        // Alt with Ctrl held while sprinting works). Alt + an F key is the
        // desktop's.
        if (letter == 'U') {
            step_weather(key.is_shift_pressed() ? -1 : 1);  // V3D-14 10.2 (r17): Alt+U, Alt+Shift+U
            get_viewport()->set_input_as_handled();
            return;
        }
        if (letter != 0 && terrain::alt_key_name(letter) != nullptr) {
            walk_view_key(letter);
            get_viewport()->set_input_as_handled();
        }
        return;
    }
    switch (code) {
        case godot::KEY_F1:
        case godot::KEY_H:
            text_hidden_ = !text_hidden_;
            if (hud_ != nullptr) {
                hud_->set_visible(!text_hidden_);
            }
            if (status_ != nullptr) {
                status_->set_visible(!text_hidden_);
            }
            update_hud();
            break;
        case godot::KEY_F2:
            flat_shot();
            break;
        case godot::KEY_F3:
            hud_details_ = !hud_details_;
            show_status();  // r3: the load and status lines only with details
            update_hud();
            break;
        case godot::KEY_F11: {
            godot::DisplayServer* ds = godot::DisplayServer::get_singleton();
            const bool full = ds->window_get_mode() == godot::DisplayServer::WINDOW_MODE_FULLSCREEN ||
                              ds->window_get_mode() == godot::DisplayServer::WINDOW_MODE_EXCLUSIVE_FULLSCREEN;
            ds->window_set_mode(full ? godot::DisplayServer::WINDOW_MODE_WINDOWED : godot::DisplayServer::WINDOW_MODE_FULLSCREEN);
            break;
        }
        case godot::KEY_MINUS:
        case godot::KEY_EQUAL:
            terrain::fly_speed_step(walk_, code == godot::KEY_EQUAL ? 1 : -1);
            walk_flash("fly speed " + to_godot(terrain::one_decimal(terrain::fly_speed(walk_, false))) + " m/s", 2.0);
            break;
        case godot::KEY_B:
            if (tour_.empty()) {
                status_lines_.push_back("key B: no tour (--tour <file>)");
                show_status();
            } else {
                tour_step_flat(key.is_shift_pressed() ? -1 : 1);
            }
            break;
        case godot::KEY_N: {
            const terrain::FlyState before = fly_;
            jump_marker(key.is_shift_pressed() ? -1 : 1);
            if (fly_.x != before.x || fly_.y != before.y || fly_.z != before.z) {
                // 5: N places as before and flies.
                const terrain::WalkMode was = walk_.mode;
                walk_.heading_deg = static_cast<double>(fly_.heading_deg);
                walk_.pitch_deg = static_cast<double>(fly_.pitch_deg);
                terrain::place_fly(walk_, static_cast<double>(fly_.x), static_cast<double>(fly_.y), static_cast<double>(fly_.z), walk_world());
                if (was != walk_.mode) {
                    walk_mode_line();
                }
                walk_apply();
            }
            break;
        }
        case godot::KEY_Y:
            step_time(key.is_shift_pressed() ? -1 : 1);  // V3D-14 10.2
            break;
        case godot::KEY_ESCAPE:
            set_mouse(terrain::mouse_next(mouse_, terrain::MouseEvent::escape, interactive()));
            break;
        default:
            if (letter != 0 && terrain::alt_key_name(letter) != nullptr) {
                walk_flash(to_godot(terrain::alt_hint(letter)), 3.0);  // a bare view key does nothing else
                break;
            }
            return;
    }
    get_viewport()->set_input_as_handled();
}

void TerrainPreview::walk_view_key(char letter) {
    if (letter == 'R') {
        // Back to the start in the start's mode (5).
        if (!scene_.layout) {
            return;
        }
        const terrain::WalkMode was = walk_.mode;
        walk_.heading_deg = static_cast<double>(start_.heading_deg);
        walk_.pitch_deg = static_cast<double>(start_.pitch_deg);
        if (start_walks_) {
            walk_place_here(static_cast<double>(start_.x), static_cast<double>(start_.z));
        } else {
            terrain::place_fly(walk_, static_cast<double>(start_.x), static_cast<double>(start_.y), static_cast<double>(start_.z), walk_world());
        }
        if (walk_.mode != was) {
            walk_mode_line();
        }
        walk_apply();
        return;
    }
    // The keys that reopen the world keep the camera (fly_); the walk keeps its state too.
    const terrain::WalkState keep = walk_;
    view_key(letter);
    walk_ = keep;
    switch (letter) {
        case 'T':
        case 'G':
        case 'J':
        case 'K':
        case 'V':
        case 'X':
        case 'P':
        case 'O':
        case 'M':  // r3: the marker models are solids only while shown
            walk_cells_clear();  // 6.4: what blocks may have changed
            if (walk_.mode == terrain::WalkMode::walk && !walk_opts_.no_collide) {
                walk_build_around(walk_.x, walk_.z);  // r3: the view key's reload holds the frame anyway
            }
            break;
        default:
            break;
    }
    walk_apply();
}

// --- Collision cells (6.4) --------------------------------------------------------------

void TerrainPreview::walk_rock_points_open() {
    for (auto& v : walk_rock_points_) {
        for (auto& l : v) {
            l.clear();
        }
    }
    for (auto& v : walk_rock_tris_) {
        v.clear();
    }
    walk_crag_points_.clear();
    walk_crag_tris_.clear();
    // V3D-14 r21: the precipitation's rock map reads the triangles too
    // (8.4 r21), so they are kept whenever precipitation can be drawn.
    if (!walk_active_ && !walk_keep_tris_ && !vr_collide_ && !precip_opt_) {
        return;
    }
    // The boulder draw sets as rock_shapes_open: the placeholder shapes'
    // LOD 0 and the real rocks' first variants (unit diameter: ROCK_POINT_CELL).
    for (int shape = 0; shape < terrain::BOULDER_SHAPES; ++shape) {
        const terrain::MeshData mesh = terrain::build_boulder_mesh(shape, 0);
        std::vector<std::array<float, 3>> v;
        for (std::size_t i = 0; i + 3 <= mesh.positions.size(); i += 3) {
            v.push_back({mesh.positions[i], mesh.positions[i + 1], mesh.positions[i + 2]});
        }
        for (std::size_t l = 0; l < terrain::ROCK_POINT_CELLS.size(); ++l) {
            walk_rock_points_[static_cast<std::size_t>(shape)][l] = terrain::decimate_points(v, terrain::ROCK_POINT_CELLS[l]);
        }
        walk_rock_tris_[static_cast<std::size_t>(shape)] = v;  // r4: the top grid reads the triangles
    }
    for (int set = terrain::BOULDER_SHAPES; set < terrain::BOULDER_SETS; ++set) {
        const VariantModel* vm = models_.variant(10 + set - terrain::BOULDER_SHAPES, 0);
        if (vm != nullptr) {
            for (std::size_t l = 0; l < terrain::ROCK_POINT_CELLS.size(); ++l) {
                walk_rock_points_[static_cast<std::size_t>(set)][l] = l == 0 ? vm->walk_points : terrain::decimate_points(vm->walk_points, terrain::ROCK_POINT_CELLS[l]);
            }
            walk_rock_tris_[static_cast<std::size_t>(set)] = vm->walk_tris;
        }
    }
    // The crag prototypes at LOD 0 (unit box).
    walk_crag_points_.resize(terrain::CRAG_PROTOS);
    walk_crag_tris_.resize(terrain::CRAG_PROTOS);
    for (int p = 0; p < terrain::CRAG_PROTOS; ++p) {
        const terrain::CragMesh m = terrain::build_crag_mesh(scene_.seed, p, 0);
        std::vector<std::array<float, 3>> v;
        for (std::size_t i = 0; i + 3 <= m.positions.size(); i += 3) {
            v.push_back({m.positions[i], m.positions[i + 1], m.positions[i + 2]});
        }
        // r4: every vertex (a crag's are metres apart as placed; decimated, the hull fell short of the drawn rim).
        walk_crag_points_[static_cast<std::size_t>(p)] = terrain::decimate_points(v, terrain::CRAG_POINT_CELL);
        walk_crag_tris_[static_cast<std::size_t>(p)] = v;  // r4: the top grid reads the triangles
    }
}

std::vector<terrain::Shape> TerrainPreview::walk_build_cell(int cx, int cy, bool trees, bool markers) const {
    std::map<int, std::vector<terrain::Shape>> block = walk_build_block(cx, cy, cx, cy, trees, markers);
    if (block.empty()) {
        return {};
    }
    return std::move(block.begin()->second);
}

namespace {
// A tree's trunk slabs reach at most this far from its foot (a lean of 0.5 over 9 m, and the flare).
constexpr double WALK_TREE_REACH_M = 6.0;
// r10 (V3D-15 16.9): a placement builds on the main thread only the cells this near the feet.
constexpr double WALK_PLACE_NOW_M = 3.0;
using Vec2Cell = std::array<int, 2>;
}  // namespace

std::map<int, std::vector<terrain::Shape>> TerrainPreview::walk_build_block(int cx0, int cy0, int cx1, int cy1, bool trees, bool markers) const {
    std::map<int, std::vector<terrain::Shape>> out;
    if (!scene_.layout) {
        return out;
    }
    const int n = scene_.layout->n;
    cx0 = std::max(cx0, 0);
    cy0 = std::max(cy0, 0);
    cx1 = std::min(cx1, n - 1);
    cy1 = std::min(cy1, n - 1);
    if (cx0 > cx1 || cy0 > cy1) {
        return out;
    }
    // Every instance lies within 8 m of its own cell: the block's neighbours hold all that reach it.
    const int x0 = std::max(cx0 - 1, 0), y0 = std::max(cy0 - 1, 0), x1 = std::min(cx1 + 2, n), y1 = std::min(cy1 + 2, n);
    std::vector<terrain::Shape> all;
    // The block's area: a body is built only where it can reach it (the
    // neighbour cells are read for what reaches in, not built whole).
    const terrain::Vec2 lo = terrain::cell_to_world(*scene_.layout, cx0, cy0), hi = terrain::cell_to_world(*scene_.layout, cx1, cy1);
    const double bx0 = static_cast<double>(std::min(lo.x, hi.x)) - 8.0 - terrain::BODY_R_MAX_M, bx1 = static_cast<double>(std::max(lo.x, hi.x)) + 8.0 + terrain::BODY_R_MAX_M;
    const double bz0 = static_cast<double>(std::min(lo.z, hi.z)) - 8.0 - terrain::BODY_R_MAX_M, bz1 = static_cast<double>(std::max(lo.z, hi.z)) + 8.0 + terrain::BODY_R_MAX_M;
    const auto reaches = [&](double x, double z, double r) { return x + r >= bx0 && x - r <= bx1 && z + r >= bz0 && z - r <= bz1; };
    const auto points_reach = [&](const std::vector<std::array<double, 3>>& p) {
        for (const auto& q : p) {
            if (reaches(q[0], q[2], 0.0)) {
                return true;
            }
        }
        return false;
    };
    const auto ground = [this](double X, double Z) {
        return static_cast<double>(terrain::ground_drawn(scene_.field, static_cast<float>(X), static_cast<float>(Z)));
    };
    std::vector<std::array<double, 3>> pts, tri_pts;
    // Trees and snags as the near tier draws them: r3, the slabs of their bark.
    if (trees && scene_.vegetation && !no_trees_ && veg_inputs_.layout != nullptr) {
        float f[16];
        for (const terrain::Candidate& c : terrain::place_candidates(veg_inputs_, x0, y0, x1, y1)) {
            if (!terrain::tree_kind_blocks(c.kind)) {
                continue;
            }
            const double ox = static_cast<double>(c.instance.x), oz = static_cast<double>(c.instance.z);
            if (!reaches(ox, oz, WALK_TREE_REACH_M)) {
                continue;
            }
            const double scale = static_cast<double>(c.instance.scale_pm) / 1000.0;
            const double margin = static_cast<double>(terrain::TREE_ROCK_MARGIN_M[c.kind]) * scale;
            if (scene_.v9) {
                const NearPick pick = near_pick(veg_inputs_, species_world_, scene_.caps, models_, 0, c, f);
                if (pick.out == NearPick::Out::none) {
                    continue;
                }
                if (walk_low_wood_ && pick.out == NearPick::Out::model && !pick.vm->wood_tris.empty() && terrain::is_low_wood(pick.vm->walk_profile, f)) {
                    // r5 (16.1): a stump or log is a solid to stand on.
                    terrain::transform_points(pick.vm->wood_points, f, pts);
                    terrain::transform_points(pick.vm->wood_tris, f, tri_pts);
                    std::shared_ptr<const terrain::RockBody> body = terrain::rock_body(pts, ox, oz, ground, tri_pts, false);
                    if (body) {
                        all.push_back(terrain::Shape::rock_solid(std::move(body), terrain::ObstacleWhat::wood));
                        all.back().slot = pick.vm->slot;
                    }
                    continue;
                }
                if (pick.out == NearPick::Out::model && !pick.vm->walk_profile.slabs.empty()) {
                    const std::size_t before = all.size();
                    terrain::place_tree_body(pick.vm->walk_profile, f, ground(ox, oz), ox, oz, all, walk_min_thick_);
                    if (all.size() > before) {
                        all.back().slot = pick.vm->slot;
                        continue;
                    }
                }
                if (pick.out == NearPick::Out::model && !pick.vm->circles.empty()) {
                    terrain::place_trunk_circles(pick.vm->circles, f, ox, oz, all);
                    continue;
                }
            }
            all.push_back(terrain::Shape::circle(ox, oz, margin, terrain::ObstacleWhat::tree));
        }
    }
    // r3: every boulder as a solid from the ground to its drawn top (a low
    // one is stepped onto, a high one blocks, any is stood on).
    std::vector<std::array<float, 3>> displaced;
    if (boulders_on_ && boulder_inputs_.layout != nullptr && boulder_inputs_.field != nullptr) {
        for (const terrain::Boulder& b : terrain::place_boulders(boulder_inputs_, x0, y0, x1, y1)) {
            if (static_cast<double>(b.d) < terrain::BOULDER_WALK_MIN_D_M || !reaches(static_cast<double>(b.x), static_cast<double>(b.z), static_cast<double>(b.d))) {
                continue;
            }
            const int set = terrain::boulder_set(b, rock_shapes_);
            const auto& model = walk_rock_points_[static_cast<std::size_t>(set)][static_cast<std::size_t>(terrain::rock_point_level(static_cast<double>(b.d)))];
            if (model.empty()) {
                continue;
            }
            const std::vector<float> m = terrain::boulder_buffer(std::span<const terrain::Boulder>(&b, 1));
            terrain::transform_points(model, m.data(), pts);
            if (!points_reach(pts)) {
                continue;
            }
            terrain::transform_points(walk_rock_tris_[static_cast<std::size_t>(set)], m.data(), tri_pts);
            std::shared_ptr<const terrain::RockBody> body = terrain::rock_body(pts, static_cast<double>(b.x), static_cast<double>(b.z), ground, tri_pts);
            if (body) {
                all.push_back(terrain::Shape::rock_solid(std::move(body), terrain::ObstacleWhat::boulder));
            }
        }
    }
    // Placed rock: large and medium pieces as solids (small pieces are not built, 6.1).
    if (rock_exclusion_.crags != nullptr && walk_crag_points_.size() == static_cast<std::size_t>(terrain::CRAG_PROTOS)) {
        const terrain::CragIndex index(*rock_exclusion_.crags, nullptr, x0, y0, x1, y1);
        float m[terrain::CRAG_FLOATS];
        for (const terrain::CragPiece& p : index.pieces()) {
            if (p.cls != terrain::CRAG_LARGE && p.cls != terrain::CRAG_MEDIUM) {
                continue;
            }
            terrain::crag_instance(p, m);
            // r4: displaced as the crag shader draws it (crag_displace).
            const std::uint32_t lh = terrain::crag_hash(p.origin[0], p.origin[2]);
            displaced.clear();
            for (const auto& v : walk_crag_points_[p.proto]) {
                displaced.push_back(terrain::crag_displace(v, lh));
            }
            terrain::transform_points(displaced, m, pts);
            if (!points_reach(pts)) {
                continue;
            }
            displaced.clear();
            for (const auto& v : walk_crag_tris_[p.proto]) {
                displaced.push_back(terrain::crag_displace(v, lh));
            }
            terrain::transform_points(displaced, m, tri_pts);
            std::shared_ptr<const terrain::RockBody> body = terrain::rock_body(pts, static_cast<double>(p.fx), static_cast<double>(p.fz), ground, tri_pts);
            if (body) {
                all.push_back(terrain::Shape::rock_solid(std::move(body), terrain::ObstacleWhat::rock));
            }
        }
    }
    // r3 (the walk through a ruin, 2026-12-17): the marker models (houses,
    // ruin stubs and rings, walls, mounds) as solids like a rock: a low stub
    // is stepped onto, a higher one blocks, any is stood on. Before, the
    // walker passed into them and the eye could sit just over a stub's top.
    if (markers && !scene_.field.heights.empty()) {
        for (const terrain::Marker3D& m : markers_) {
            if (!reaches(static_cast<double>(m.X), static_cast<double>(m.Z), terrain::marker_reach(m.rec))) {
                continue;
            }
            for (const std::vector<std::array<double, 3>>& part : terrain::marker_solids(m, scene_.field.layout, scene_.field.heights)) {
                if (part.empty() || !points_reach(part)) {
                    continue;
                }
                double cx = 0.0, cz = 0.0;
                for (const auto& q : part) {
                    cx += q[0];
                    cz += q[2];
                }
                cx /= static_cast<double>(part.size());
                cz /= static_cast<double>(part.size());
                std::shared_ptr<const terrain::RockBody> body = terrain::rock_body(part, cx, cz, ground);
                if (body) {
                    all.push_back(terrain::Shape::rock_solid(std::move(body), terrain::ObstacleWhat::marker));
                }
            }
        }
    }
    for (int cy = cy0; cy <= cy1; ++cy) {
        for (int cx = cx0; cx <= cx1; ++cx) {
            const terrain::Vec2 c = terrain::cell_to_world(*scene_.layout, cx, cy);
            out.emplace(cy * n + cx, terrain::cell_list(all, static_cast<double>(c.x) - 8.0, static_cast<double>(c.z) - 8.0, 16.0));
        }
    }
    return out;
}

std::vector<TerrainPreview::WalkTri> TerrainPreview::walk_mesh_triangles(double X, double Z, double radius, bool trees, bool all_wood) const {
    std::vector<WalkTri> out;
    if (!scene_.layout) {
        return out;
    }
    const int n = scene_.layout->n;
    const std::array<int, 2> c = walk_cell_of(X, Z);
    const int reach = static_cast<int>(std::ceil(radius / 16.0)) + 1;
    const int x0 = std::max(c[0] - reach, 0), y0 = std::max(c[1] - reach, 0), x1 = std::min(c[0] + reach + 1, n), y1 = std::min(c[1] + reach + 1, n);
    const auto near_here = [&](double x, double z) { return std::hypot(x - X, z - Z) <= radius; };
    const auto add = [&](const std::vector<std::array<float, 3>>& model, const float* m, double ox, double oz, terrain::ObstacleWhat what) {
        std::vector<std::array<double, 3>> w;
        terrain::transform_points(model, m, w);
        for (std::size_t i = 0; i + 3 <= w.size(); i += 3) {
            if (!near_here(w[i][0], w[i][2]) && !near_here(w[i + 1][0], w[i + 1][2]) && !near_here(w[i + 2][0], w[i + 2][2])) {
                continue;
            }
            out.push_back(WalkTri{w[i], w[i + 1], w[i + 2], ox, oz, what});
        }
    };
    if (trees && scene_.v9 && scene_.vegetation && !no_trees_ && trees_visible_ && veg_inputs_.layout != nullptr) {
        float f[16];
        for (const terrain::Candidate& cand : terrain::place_candidates(veg_inputs_, x0, y0, x1, y1)) {
            if (!terrain::tree_kind_blocks(cand.kind)) {
                continue;
            }
            const NearPick pick = near_pick(veg_inputs_, species_world_, scene_.caps, models_, 0, cand, f);
            if (pick.out == NearPick::Out::model) {
                const terrain::TreeProfile& tp = pick.vm->walk_profile;
                const bool low = walk_low_wood_ && !pick.vm->wood_tris.empty() && terrain::is_low_wood(tp, f);
                double tmin = 0.0;  // model space: the level the profile takes for this instance (16.2)
                if (!all_wood && !low && walk_min_thick_ > 0.0) {
                    const double stretch = std::max(std::hypot(static_cast<double>(f[0]), static_cast<double>(f[8])), std::hypot(static_cast<double>(f[2]), static_cast<double>(f[10])));
                    const int k = terrain::thick_level(walk_min_thick_ / std::max(stretch, 1e-9));
                    tmin = k < 0 ? 0.0 : terrain::thick_level_m(k);
                }
                const auto& tris = pick.vm->walk_tris;
                const auto& diam = pick.vm->walk_tri_diam;
                if (tmin <= 0.0 || diam.size() * 3 != tris.size()) {
                    add(tris, f, static_cast<double>(cand.instance.x), static_cast<double>(cand.instance.z), low ? terrain::ObstacleWhat::wood : terrain::ObstacleWhat::tree);
                } else {
                    std::vector<std::array<float, 3>> kept;
                    for (std::size_t t = 0; t < diam.size(); ++t) {
                        if (static_cast<double>(diam[t]) >= tmin) {
                            kept.insert(kept.end(), {tris[3 * t], tris[3 * t + 1], tris[3 * t + 2]});
                        }
                    }
                    add(kept, f, static_cast<double>(cand.instance.x), static_cast<double>(cand.instance.z), terrain::ObstacleWhat::tree);
                }
            }
        }
    }
    if (boulders_on_ && boulder_inputs_.layout != nullptr && boulder_inputs_.field != nullptr) {
        for (const terrain::Boulder& b : terrain::place_boulders(boulder_inputs_, x0, y0, x1, y1)) {
            const int set = terrain::boulder_set(b, rock_shapes_);
            const std::vector<float> m = terrain::boulder_buffer(std::span<const terrain::Boulder>(&b, 1));
            add(walk_rock_tris_[static_cast<std::size_t>(set)], m.data(), static_cast<double>(b.x), static_cast<double>(b.z), terrain::ObstacleWhat::boulder);
        }
    }
    if (rock_exclusion_.crags != nullptr && walk_crag_tris_.size() == static_cast<std::size_t>(terrain::CRAG_PROTOS)) {
        const terrain::CragIndex index(*rock_exclusion_.crags, nullptr, x0, y0, x1, y1);
        float m[terrain::CRAG_FLOATS];
        for (const terrain::CragPiece& p : index.pieces()) {
            if (p.cls != terrain::CRAG_LARGE && p.cls != terrain::CRAG_MEDIUM) {
                continue;
            }
            terrain::crag_instance(p, m);
            const std::uint32_t lh = terrain::crag_hash(p.origin[0], p.origin[2]);
            std::vector<std::array<float, 3>> disp;
            disp.reserve(walk_crag_tris_[p.proto].size());
            for (const auto& v : walk_crag_tris_[p.proto]) {
                disp.push_back(terrain::crag_displace(v, lh));
            }
            add(disp, m, static_cast<double>(p.fx), static_cast<double>(p.fz), terrain::ObstacleWhat::rock);
        }
    }
    // r3: the marker models as drawn (relative to their anchors).
    if (markers_on_ && !scene_.field.heights.empty()) {
        for (const terrain::Marker3D& m : markers_) {
            if (std::hypot(static_cast<double>(m.X) - X, static_cast<double>(m.Z) - Z) > radius + terrain::marker_reach(m.rec)) {
                continue;
            }
            const terrain::MeshData mesh = terrain::build_marker_mesh(m, scene_.field.layout, scene_.field.heights);
            const auto& p = mesh.positions;
            const auto at = [&](std::size_t v) {
                return std::array<double, 3>{static_cast<double>(m.X) + static_cast<double>(p[3 * v]), static_cast<double>(m.Y) + static_cast<double>(p[3 * v + 1]),
                                             static_cast<double>(m.Z) + static_cast<double>(p[3 * v + 2])};
            };
            for (std::size_t v = 0; 3 * (v + 3) <= p.size(); v += 3) {
                const std::array<double, 3> a = at(v), b = at(v + 1), c3 = at(v + 2);
                if (!near_here(a[0], a[2]) && !near_here(b[0], b[2]) && !near_here(c3[0], c3[2])) {
                    continue;
                }
                out.push_back(WalkTri{a, b, c3, static_cast<double>(m.X), static_cast<double>(m.Z), terrain::ObstacleWhat::marker});
            }
        }
    }
    return out;
}

std::vector<std::string> TerrainPreview::walk_check_near_list(double X, double Z, double heading_deg, double radius) const {
    std::vector<std::string> out;
    if (!scene_.layout || !scene_.v9 || veg_inputs_.layout == nullptr) {
        return out;
    }
    const int n = scene_.layout->n;
    const std::array<int, 2> c = walk_cell_of(X, Z);
    const int x0 = std::max(c[0] - 1, 0), y0 = std::max(c[1] - 1, 0), x1 = std::min(c[0] + 2, n), y1 = std::min(c[1] + 2, n);
    float f[16];
    for (const terrain::Candidate& cand : terrain::place_candidates(veg_inputs_, x0, y0, x1, y1)) {
        const double dx = static_cast<double>(cand.instance.x) - X, dz = static_cast<double>(cand.instance.z) - Z;
        const double d = std::hypot(dx, dz);
        if (d > radius) {
            continue;
        }
        double bearing = std::atan2(dx, -dz) * 180.0 / 3.14159265358979323846 - heading_deg;
        bearing = std::fmod(bearing + 540.0, 360.0) - 180.0;
        const terrain::SpeciesPick sp = terrain::species_pick_capped(species_world_, scene_.caps, cand);
        const NearPick pick = near_pick(veg_inputs_, species_world_, scene_.caps, models_, 0, cand, f);
        char line[400];
        const int slot = sp.slot;
        const char* name = slot >= 0 && slot < terrain::SPECIES_SLOTS ? terrain::SPECIES[static_cast<std::size_t>(slot)].name : "placeholder";
        const std::array<float, 2> l0 = slot >= 0 ? terrain::lod_tile_switch(slot, 0) : std::array<float, 2>{0.0f, 0.0f};
        const std::array<float, 2> l1 = slot >= 0 ? terrain::lod_tile_switch(slot, 1) : std::array<float, 2>{0.0f, 0.0f};
        std::snprintf(line, sizeof line,
                      "kind %d slot %d (%s) variant %d drawn %d out %d at %.1f m bearing %+.0f deg, height scale %.2f, lean %.2f %.2f; LOD 0 to %.1f m, LOD 1 %.1f to %.1f m; "
                      "model asset %d lods %d cls %d",
                      static_cast<int>(cand.kind), slot, name, sp.variant, sp.drawn ? 1 : 0, static_cast<int>(pick.out), d, bearing, static_cast<double>(f[5]),
                      static_cast<double>(f[1]), static_cast<double>(f[9]), static_cast<double>(l0[1]), static_cast<double>(l1[0]), static_cast<double>(l1[1]),
                      pick.vm != nullptr ? static_cast<int>(pick.vm->asset) : -1, pick.vm != nullptr ? static_cast<int>(pick.vm->lods.size()) : 0,
                      pick.vm != nullptr ? pick.vm->cls : -1);
        out.emplace_back(line);
    }
    return out;
}

const std::vector<terrain::Shape>* TerrainPreview::walk_cell(int cx, int cy, bool late) {
    if (!scene_.layout) {
        return nullptr;
    }
    const int n = scene_.layout->n;
    if (cx < 0 || cy < 0 || cx >= n || cy >= n) {
        return nullptr;
    }
    const int key = cy * n + cx;
    if (const auto it = walk_cells_.find(key); it != walk_cells_.end()) {
        it->second.used = ++walk_use_;
        return &it->second.shapes;
    }
    if (!late) {
        return nullptr;
    }
    // Not built yet: on the main thread now (counted late; only the checks
    // come here: an interactive walk waits for the workers, r3).
    const std::uint64_t t0 = now_usec();
    WalkCell cell;
    cell.shapes = walk_build_cell(cx, cy, trees_visible_, markers_on_);
    cell.used = ++walk_use_;
    const std::uint64_t us = now_usec() - t0;
    walk_late_usec_ += us;
    ++walk_cells_built_;
    ++walk_cells_main_;
    ++walk_cells_late_;
    walk_build_usec_.push_back(us);
    auto [it, inserted] = walk_cells_.emplace(key, std::move(cell));
    (void)inserted;
    const std::vector<terrain::Shape>* out = &it->second.shapes;
    while (walk_cells_.size() > WALK_CACHE_CELLS) {
        auto oldest = walk_cells_.end();
        for (auto i = walk_cells_.begin(); i != walk_cells_.end(); ++i) {
            if (i->first != key && (oldest == walk_cells_.end() || i->second.used < oldest->second.used)) {
                oldest = i;
            }
        }
        if (oldest == walk_cells_.end()) {
            break;
        }
        walk_cells_.erase(oldest);
    }
    return out;
}

void TerrainPreview::walk_build_around(double X, double Z) {
    // 6.4: at a placement, the 3 x 3 cells round the feet on the main
    // thread; r3: in one placement pass over their neighbours.
    if (!scene_.layout) {
        return;
    }
    if (walk_built_with_ != std::array<bool, 3>{trees_visible_, markers_on_, boulders_on_}) {
        // r9 (16.8): cells built now must not be cleared by the VR frame's
        // check of what blocks (a world without markers dropped the
        // placement's cells on the first frame, which then held).
        walk_cells_clear();
    }
    const std::array<int, 2> c = walk_cell_of(X, Z);
    const int n = scene_.layout->n;
    bool missing = false;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            const int x = c[0] + dx, y = c[1] + dy;
            missing = missing || (x >= 0 && y >= 0 && x < n && y < n && walk_cells_.find(y * n + x) == walk_cells_.end());
        }
    }
    if (!missing) {
        walk_place_build_usec_ = 0;
        return;
    }
    const std::uint64_t t0 = now_usec();
    // r10 (V3D-15 16.9; Paul's tour of 2026-12-19: a jump to the rocky slope
    // held the main thread 57 ms, 35 of them building the 3 x 3 cells here
    // since r9's heavier rock outlines): only the cells within
    // WALK_PLACE_NOW_M of the feet are built now (what the placement's free
    // place and the first frames' moves read: usually one cell, at most a
    // 2 x 2 block); the rest come from the workers in the next frames (the VR
    // walk holds the sticks while a cell within 1 m is missing).
    const Vec2Cell lo = walk_cell_of(X - WALK_PLACE_NOW_M, Z - WALK_PLACE_NOW_M);
    const Vec2Cell hi = walk_cell_of(X + WALK_PLACE_NOW_M, Z + WALK_PLACE_NOW_M);
    int bx0 = n, by0 = n, bx1 = -1, by1 = -1;
    for (int y = std::min(lo[1], hi[1]); y <= std::max(lo[1], hi[1]); ++y) {
        for (int x = std::min(lo[0], hi[0]); x <= std::max(lo[0], hi[0]); ++x) {
            if (x >= 0 && y >= 0 && x < n && y < n && walk_cells_.find(y * n + x) == walk_cells_.end()) {
                bx0 = std::min(bx0, x);
                by0 = std::min(by0, y);
                bx1 = std::max(bx1, x);
                by1 = std::max(by1, y);
            }
        }
    }
    if (bx1 >= 0) {
        std::map<int, std::vector<terrain::Shape>> block = walk_build_block(bx0, by0, bx1, by1, trees_visible_, markers_on_);
        for (auto& [key, shapes] : block) {
            if (walk_cells_.find(key) != walk_cells_.end()) {
                continue;
            }
            WalkCell cell;
            cell.shapes = std::move(shapes);
            cell.used = ++walk_use_;
            walk_cells_.emplace(key, std::move(cell));
            ++walk_cells_built_;
            ++walk_cells_main_;
        }
    }
    walk_place_build_usec_ = now_usec() - t0;
    walk_build_usec_.push_back(walk_place_build_usec_);
}

void TerrainPreview::walk_build_task(int index) {
    WalkBuild& b = walk_builds_[static_cast<std::size_t>(index)];
    const auto t0 = std::chrono::steady_clock::now();
    b.out = walk_build_cell(b.cx, b.cy, b.trees, b.markers);
    b.usec = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count());
}

void TerrainPreview::walk_cells_frame(double X, double Z, double feet, bool flying) {
    if (!scene_.layout) {
        return;
    }
    const CostSpan cs(this, terrain::Span::collision);  // V3D-16 5.4
    godot::WorkerThreadPool* pool = godot::WorkerThreadPool::get_singleton();
    const int n = scene_.layout->n;
    for (WalkBuild& b : walk_builds_) {
        if (b.busy && pool->is_task_completed(b.task)) {
            pool->wait_for_task_completion(b.task);
            b.busy = false;
            if (b.generation == walk_generation_ && walk_cells_.find(b.cell) == walk_cells_.end()) {
                WalkCell cell;
                cell.shapes = std::move(b.out);
                cell.used = ++walk_use_;
                walk_cells_.emplace(b.cell, std::move(cell));
                ++walk_cells_built_;
                walk_build_usec_.push_back(b.usec);
            }
            b.out.clear();
        }
    }
    if (walk_opts_.no_collide) {
        return;
    }
    if (flying) {
        // r3: flying low, the cells are made ready for landing (a double
        // Space or Shift down to the ground); higher, none are needed.
        const double ground = static_cast<double>(terrain::ground_drawn(scene_.field, static_cast<float>(X), static_cast<float>(Z)));
        if (feet - ground > WALK_PREFETCH_ABOVE_M) {
            return;  // finished tasks are still collected
        }
    }
    // The 5 x 5 cells round the feet, nearest first.
    const std::array<int, 2> c = walk_cell_of(X, Z);
    for (int ring = 0; ring <= WALK_AHEAD; ++ring) {
        for (int dy = -ring; dy <= ring; ++dy) {
            for (int dx = -ring; dx <= ring; ++dx) {
                if (std::max(std::abs(dx), std::abs(dy)) != ring) {
                    continue;
                }
                const int x = c[0] + dx, y = c[1] + dy;
                if (x < 0 || y < 0 || x >= n || y >= n) {
                    continue;
                }
                const int key = y * n + x;
                if (const auto it = walk_cells_.find(key); it != walk_cells_.end()) {
                    it->second.used = ++walk_use_;
                    continue;
                }
                bool building = false;
                for (const WalkBuild& b : walk_builds_) {
                    building = building || (b.busy && b.cell == key);
                }
                if (building) {
                    continue;
                }
                WalkBuild* slot = nullptr;
                for (WalkBuild& b : walk_builds_) {
                    if (!b.busy) {
                        slot = &b;
                        break;
                    }
                }
                if (slot == nullptr) {
                    return;  // at most two at a time
                }
                slot->busy = true;
                slot->cell = key;
                slot->cx = x;
                slot->cy = y;
                slot->trees = trees_visible_;
                slot->markers = markers_on_;
                slot->generation = walk_generation_;
                const int index = static_cast<int>(slot - walk_builds_.data());
                slot->task = pool->add_task(callable_mp(this, &TerrainPreview::walk_build_task).bind(index), false, "walk collision cell");
            }
        }
    }
    while (walk_cells_.size() > WALK_CACHE_CELLS) {
        auto oldest = walk_cells_.begin();
        for (auto i = walk_cells_.begin(); i != walk_cells_.end(); ++i) {
            if (i->second.used < oldest->second.used) {
                oldest = i;
            }
        }
        walk_cells_.erase(oldest);
    }
}

void TerrainPreview::walk_cells_clear() {
    ++walk_generation_;  // running builds are dropped when they finish
    walk_cells_.clear();
    walk_built_with_ = {trees_visible_, markers_on_, boulders_on_};
}

void TerrainPreview::walk_close() {
    godot::WorkerThreadPool* pool = godot::WorkerThreadPool::get_singleton();
    for (WalkBuild& b : walk_builds_) {
        if (b.busy) {
            pool->wait_for_task_completion(b.task);
            b.busy = false;
            b.out.clear();
        }
    }
    walk_cells_clear();
}

void TerrainPreview::walk_print_summary() {
    if (!walk_active_ || walk_.walk_s + walk_.fly_s <= 0.0) {
        return;
    }
    std::vector<std::uint64_t> b = walk_build_usec_;
    std::sort(b.begin(), b.end());
    const std::uint64_t median = b.empty() ? 0 : b[b.size() / 2];
    const std::uint64_t max = b.empty() ? 0 : b.back();
    const std::uint64_t mean = walk_query_count_ > 0 ? walk_query_usec_ / walk_query_count_ : 0;
    char buf[320];
    std::snprintf(buf, sizeof buf,
                  "walk: %.0f s walking, %.0f s flying; cells %llu built (main thread %llu, late %llu), build median %s, max %s ms; query mean %s, max %s ms",
                  walk_.walk_s, walk_.fly_s, static_cast<unsigned long long>(walk_cells_built_), static_cast<unsigned long long>(walk_cells_main_),
                  static_cast<unsigned long long>(walk_cells_late_), ms2(median).c_str(), ms2(max).c_str(),
                  ms2(mean).c_str(), ms2(walk_query_max_usec_).c_str());
    godot::UtilityFunctions::print("TerrainPreview: ", buf);
    if (walk_water_clear_min_ < 1.0e29) {
        const std::array<int, 2> c = walk_cell_of(walk_water_clear_x_, walk_water_clear_z_);
        std::snprintf(buf, sizeof buf, "walk: the eye's least height over drawn water %.2f m, at X %.1f Z %.1f (cell %d %d)", walk_water_clear_min_,
                      walk_water_clear_x_, walk_water_clear_z_, c[0], c[1]);
    } else {
        std::snprintf(buf, sizeof buf, "walk: no drawn water walked over");
    }
    godot::UtilityFunctions::print("TerrainPreview: ", buf);
    walk_.walk_s = walk_.fly_s = 0.0;  // once
}

// --- Check hooks (T250 to T253) ----------------------------------------------------------

std::vector<std::string> TerrainPreview::walk_check_rocks_at(double X, double Z, double r) const {
    std::vector<std::string> out;
    if (!scene_.layout || walk_crag_tris_.size() != static_cast<std::size_t>(terrain::CRAG_PROTOS)) {
        return out;
    }
    const std::array<int, 2> c = walk_cell_of(X, Z);
    const int n = scene_.layout->n;
    const int x0 = std::max(c[0] - 2, 0), y0 = std::max(c[1] - 2, 0), x1 = std::min(c[0] + 3, n), y1 = std::min(c[1] + 3, n);
    char buf[400];
    const auto top_of = [&](const std::vector<std::array<float, 3>>& model, const float* m, std::uint32_t lh, bool disp) {
        std::vector<std::array<float, 3>> d;
        for (const auto& v : model) {
            d.push_back(disp ? terrain::crag_displace(v, lh) : v);
        }
        std::vector<std::array<double, 3>> w;
        terrain::transform_points(d, m, w);
        double top = -1e30;
        int hits = 0;
        for (std::size_t i = 0; i + 3 <= w.size(); i += 3) {
            const double y = terrain::triangle_vertical_hit(w[i], w[i + 1], w[i + 2], X, Z);
            if (std::isfinite(y)) {
                top = std::max(top, y);
                ++hits;
            }
        }
        return std::pair<double, int>{top, hits};
    };
    if (rock_exclusion_.crags != nullptr) {
        const terrain::CragIndex index(*rock_exclusion_.crags, rock_exclusion_.crag_small, x0, y0, x1, y1);
        float m[terrain::CRAG_FLOATS];
        for (const terrain::CragPiece& p : index.pieces()) {
            if (std::hypot(static_cast<double>(p.fx) - X, static_cast<double>(p.fz) - Z) > r) {
                continue;
            }
            terrain::crag_instance(p, m);
            const auto [top, hits] = top_of(walk_crag_tris_[p.proto], m, terrain::crag_hash(p.origin[0], p.origin[2]), true);
            const auto [top0, hits0] = top_of(walk_crag_tris_[p.proto], m, 0, false);
            std::snprintf(buf, sizeof buf, "crag piece at %.1f %.1f class %d form %d proto %d size %.2f origin y %.2f ground %.2f top (basis) %.2f; over the point: %d hits, top %.2f (undisplaced %d, %.2f)",
                          static_cast<double>(p.fx), static_cast<double>(p.fz), static_cast<int>(p.cls), static_cast<int>(p.form), static_cast<int>(p.proto),
                          static_cast<double>(p.size), static_cast<double>(p.origin[1]), static_cast<double>(p.ground), static_cast<double>(p.origin[1] + p.basis[4]),
                          hits, top, hits0, top0);
            out.emplace_back(buf);
        }
    }
    if (boulder_inputs_.layout != nullptr && boulder_inputs_.field != nullptr) {
        for (const terrain::Boulder& b : terrain::place_boulders(boulder_inputs_, x0, y0, x1, y1)) {
            if (std::hypot(static_cast<double>(b.x) - X, static_cast<double>(b.z) - Z) > r) {
                continue;
            }
            const int set = terrain::boulder_set(b, rock_shapes_);
            const std::vector<float> m = terrain::boulder_buffer(std::span<const terrain::Boulder>(&b, 1));
            const auto [top, hits] = top_of(walk_rock_tris_[static_cast<std::size_t>(set)], m.data(), 0, false);
            std::snprintf(buf, sizeof buf, "boulder at %.1f %.1f d %.2f set %d; over the point: %d hits, top %.2f", static_cast<double>(b.x), static_cast<double>(b.z),
                          static_cast<double>(b.d), set, hits, top);
            out.emplace_back(buf);
        }
    }
    return out;
}

void TerrainPreview::walk_check_stand(double x, double z, double f, double heading_deg) {
    walk_.mode = terrain::WalkMode::walk;
    walk_.x = x;
    walk_.z = z;
    walk_.f = walk_.ground_f = f;
    walk_.vx = walk_.vz = walk_.vy = 0.0;
    walk_.on_ground = true;
    walk_.latch = false;
    walk_.heading_deg = heading_deg;
    walk_.pitch_deg = 0.0;
    walk_.s1 = walk_.s2 = f;
    walk_.camera_y = f + walk_.e;
    walk_apply();
}

terrain::FreeResult TerrainPreview::walk_check_place(double x, double z, double heading_deg) {
    walk_.heading_deg = heading_deg;
    walk_.pitch_deg = 0.0;
    return walk_place_here(x, z);
}

terrain::WalkEvents TerrainPreview::walk_check_step(const terrain::WalkInput& in, double dt, std::uint64_t& query_usec) {
    const terrain::WalkWorld world = walk_world();
    walk_late_usec_ = 0;
    const std::uint64_t t0 = now_usec();
    const terrain::WalkEvents ev = terrain::walk_step(walk_, in, dt, world);
    const std::uint64_t spent = now_usec() - t0;
    query_usec = spent > walk_late_usec_ ? spent - walk_late_usec_ : 0;
    return ev;
}

void TerrainPreview::walk_check_fly(double x, double camera_y, double z) { terrain::place_fly(walk_, x, camera_y, z, walk_world()); }

void TerrainPreview::walk_check_rules(bool low_wood, double min_thick) {
    walk_low_wood_ = low_wood;
    walk_min_thick_ = min_thick;
    walk_cells_clear();
}

// --- The tour text (r3, item 5) ------------------------------------------------------------

void TerrainPreview::flat_tour_text(const std::string& text) {
    if ((!walk_active_ && !walk_keep_tris_) || hud_ == nullptr) {
        return;  // scripted runs never show it (the walk check does, for T284)
    }
    if (tour_label_ == nullptr) {
        tour_label_ = memnew(godot::Label);
        tour_label_->set_name("TourText");
        tour_label_->set_anchors_preset(godot::Control::PRESET_TOP_WIDE);
        tour_label_->set_horizontal_alignment(godot::HORIZONTAL_ALIGNMENT_CENTER);
        tour_label_->set_autowrap_mode(godot::TextServer::AUTOWRAP_WORD_SMART);
        tour_label_->add_theme_font_size_override("font_size", 44);
        tour_label_->add_theme_constant_override("outline_size", 14);
        tour_label_->add_theme_color_override("font_color", godot::Color(1.0f, 0.96f, 0.85f));  // VR's panel colours
        tour_label_->add_theme_color_override("font_outline_color", godot::Color(0.0f, 0.0f, 0.0f, 0.85f));
        tour_label_->set_mouse_filter(godot::Control::MOUSE_FILTER_IGNORE);
        hud_->get_parent()->add_child(tour_label_);
    }
    // Centred in the upper part of the view: from a sixth of its height down.
    const float h = get_viewport() != nullptr ? get_viewport()->get_visible_rect().size.y : 900.0f;
    tour_label_->set_offset(godot::SIDE_LEFT, 40.0f);
    tour_label_->set_offset(godot::SIDE_RIGHT, -40.0f);
    tour_label_->set_offset(godot::SIDE_TOP, h / 6.0f);
    tour_label_->set_offset(godot::SIDE_BOTTOM, h / 6.0f + 140.0f);
    tour_label_->set_text(to_godot(text));
    tour_label_->set_modulate(godot::Color(1.0f, 1.0f, 1.0f, 1.0f));
    tour_label_->set_visible(true);  // shown with the texts hidden too (F1, H, --hud off)
    tour_label_since_us_ = now_usec();
    tour_text_seconds_ = terrain::tour_text_seconds(text);  // r19: by length, 8 to 30 s
}

void TerrainPreview::flat_tour_text_frame() {
    if (tour_label_ == nullptr || !tour_label_->is_visible()) {
        return;
    }
    const double t = static_cast<double>(now_usec() - tour_label_since_us_) * 1.0e-6;
    if (t >= tour_text_seconds_ + TOUR_TEXT_FADE_SECONDS) {
        tour_label_->set_visible(false);
        return;
    }
    const double a = t <= tour_text_seconds_ ? 1.0 : 1.0 - (t - tour_text_seconds_) / TOUR_TEXT_FADE_SECONDS;
    tour_label_->set_modulate(godot::Color(1.0f, 1.0f, 1.0f, static_cast<float>(a)));
}

void TerrainPreview::walk_check_tour(const std::vector<terrain::TourPlace>& places) {
    tour_ = places;
    tour_pos_ = -1;
}

bool TerrainPreview::walk_check_tour_step(int direction) { return tour_step_flat(direction); }

void TerrainPreview::walk_check_tour_age(double seconds) {
    tour_label_since_us_ = now_usec() - static_cast<std::uint64_t>(seconds * 1.0e6);
    flat_tour_text_frame();
}

void TerrainPreview::walk_check_hide_texts(bool hidden) {
    text_hidden_ = hidden;
    if (hud_ != nullptr) {
        hud_->set_visible(!hidden);
    }
    if (status_ != nullptr) {
        status_->set_visible(!hidden);
    }
}

float TerrainPreview::camera_near() const { return camera_ != nullptr ? camera_->get_near() : 0.0f; }

bool TerrainPreview::tour_text_shown() const { return tour_label_ != nullptr && tour_label_->is_visible(); }

std::string TerrainPreview::tour_text_now() const { return tour_label_ != nullptr ? to_utf8(tour_label_->get_text()) : std::string(); }

// --- The picture key (8.3) ----------------------------------------------------------------

void TerrainPreview::flat_shot() {
    const double now = static_cast<double>(now_usec()) * 1.0e-6;
    if (flat_shot_pending_ || now - flat_shot_last_s_ < terrain::VR_SHOT_MIN_SECONDS) {
        return;  // at most one a second
    }
    flat_shot_last_s_ = now;
    godot::OS* os = godot::OS::get_singleton();
    std::string dir = walk_opts_.shot_dir_given ? walk_opts_.shot_dir
                                                : terrain::default_shot_dir(to_utf8(os->get_environment("UNMAPPED_BUILD_ROOT")),
                                                                            to_utf8(os->get_environment("HOME")));
    while (dir.size() > 1 && dir.back() == '/') {
        dir.pop_back();
    }
    if (godot::DirAccess::make_dir_recursive_absolute(to_godot(dir)) != godot::OK) {
        godot::UtilityFunctions::printerr("TerrainPreview: cannot make the picture directory ", to_godot(dir));
        return;
    }
    const godot::Dictionary t = godot::Time::get_singleton()->get_datetime_dict_from_system(false);
    auto field = [&t](const char* key) { return static_cast<int>(static_cast<int64_t>(t.get(key, 0))); };
    ++vr_shot_seq_;
    flat_shot_path_ = dir + "/" +
                      terrain::vr_shot_file_name(field("year"), field("month"), field("day"), field("hour"), field("minute"), field("second"),
                                                 vr_shot_seq_);
    const godot::Transform3D head = camera_->get_global_transform();
    terrain::VrShotPlace place;
    place.head = terrain::VrVec3{static_cast<double>(head.origin.x), static_cast<double>(head.origin.y), static_cast<double>(head.origin.z)};
    const godot::Vector3 fw = -head.basis.get_column(2);
    place.forward = terrain::VrVec3{static_cast<double>(fw.x), static_cast<double>(fw.y), static_cast<double>(fw.z)};
    const std::array<int, 2> cell = walk_cell_of(static_cast<double>(head.origin.x), static_cast<double>(head.origin.z));
    place.cell_x = cell[0];
    place.cell_y = cell[1];
    place.above = static_cast<double>(head.origin.y - terrain::ground_drawn(scene_.field, head.origin.x, head.origin.z));
    flat_shot_text_ = terrain::vr_shot_line(flat_shot_path_, place, terrain::ShotLine::flat);
    flat_shot_pending_ = true;
    // The window's view as shown, after this frame is drawn.
    godot::RenderingServer::get_singleton()->connect("frame_post_draw", callable_mp(this, &TerrainPreview::flat_shot_capture),
                                                     godot::Object::CONNECT_ONE_SHOT);
}

void TerrainPreview::flat_shot_capture() {
    flat_shot_pending_ = false;
    const godot::Ref<godot::ViewportTexture> tex = get_viewport() != nullptr ? get_viewport()->get_texture() : godot::Ref<godot::ViewportTexture>();
    godot::Ref<godot::Image> image = tex.is_valid() ? tex->get_image() : godot::Ref<godot::Image>();
    if (image.is_null()) {
        godot::UtilityFunctions::printerr("TerrainPreview: the picture ", to_godot(flat_shot_path_), " was not saved: no image from the window");
        return;
    }
    // The encode and the write on a worker thread, as the VR pictures.
    vr_shot_workers_.emplace_back([this, image, path = flat_shot_path_, text = flat_shot_text_]() mutable {
        image->convert(godot::Image::FORMAT_RGB8);
        const godot::Error e = image->save_png(to_godot(path));
        image.unref();
        const std::lock_guard<std::mutex> lock(vr_shot_m_);
        vr_shot_done_.emplace_back(text, e == godot::OK ? std::string() : "cannot write " + path);
    });
}

}  // namespace unmapped
