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
#include <godot_cpp/classes/file_dialog.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/viewport_texture.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/classes/worker_thread_pool.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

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
                   !option_given("--walk-check");
    if (walk_active_ && walk_opts_.fullscreen && godot::DisplayServer::get_singleton()->get_name() != "headless") {
        godot::DisplayServer::get_singleton()->window_set_mode(godot::DisplayServer::WINDOW_MODE_FULLSCREEN);
    }
    if (walk_active_) {
        hud_details_ = false;  // 8.2: the short HUD in interactive runs
    }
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
        return static_cast<double>(terrain::swim_support(terrain::ground_drawn(scene_.field, x, z), water_level_at(x, z),
                                                         static_cast<float>(terrain::EYE_M)));
    };
    w.ground = [this](double X, double Z) {
        return static_cast<double>(terrain::ground_drawn(scene_.field, static_cast<float>(X), static_cast<float>(Z)));
    };
    if (!walk_opts_.no_collide) {
        w.collide.shapes_at = [this](double X, double Z) {
            const std::array<int, 2> c = walk_cell_of(X, Z);
            return walk_cell(c[0], c[1], true);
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
    boost_ = in.keys.ctrl || walk_.latch;
    walk_cells_frame();
    const terrain::WalkWorld world = walk_world();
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
    walk_apply();
    near_frame();
    markers_frame(fly_.x, fly_.y, fly_.z);
    if (!flash_text_.is_empty() && now_usec() >= flash_until_us_) {
        flash_text_ = godot::String();
        show_status();
    }
    vr_shot_drain(false);  // F2's pictures
    update_hud();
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
            walk_cells_clear();  // 6.4: what blocks may have changed
            break;
        default:
            break;
    }
    walk_apply();
}

// --- Collision cells (6.4) --------------------------------------------------------------

std::vector<terrain::Shape> TerrainPreview::walk_build_cell(int cx, int cy, bool trees) const {
    std::vector<terrain::Shape> all;
    if (!scene_.layout) {
        return all;
    }
    const int n = scene_.layout->n;
    if (cx < 0 || cy < 0 || cx >= n || cy >= n) {
        return all;
    }
    const int x0 = std::max(cx - 1, 0), y0 = std::max(cy - 1, 0), x1 = std::min(cx + 2, n), y1 = std::min(cy + 2, n);
    // Trees and snags as the near tier draws them.
    if (trees && scene_.vegetation && !no_trees_ && veg_inputs_.layout != nullptr) {
        float f[16];
        for (const terrain::Candidate& c : terrain::place_candidates(veg_inputs_, x0, y0, x1, y1)) {
            if (!terrain::tree_kind_blocks(c.kind)) {
                continue;
            }
            const double ox = static_cast<double>(c.instance.x), oz = static_cast<double>(c.instance.z);
            const double scale = static_cast<double>(c.instance.scale_pm) / 1000.0;
            const double margin = static_cast<double>(terrain::TREE_ROCK_MARGIN_M[c.kind]) * scale;
            if (scene_.v9) {
                const NearPick pick = near_pick(veg_inputs_, species_world_, scene_.caps, models_, 0, c, f);
                if (pick.out == NearPick::Out::none) {
                    continue;
                }
                if (pick.out == NearPick::Out::model && !pick.vm->circles.empty()) {
                    terrain::place_trunk_circles(pick.vm->circles, f, ox, oz, all);
                    continue;
                }
            }
            all.push_back(terrain::Shape::circle(ox, oz, margin, terrain::ObstacleWhat::tree));
        }
    }
    // Settled boulders of 0.8 m or more.
    if (boulders_on_ && boulder_inputs_.layout != nullptr && boulder_inputs_.field != nullptr) {
        for (const terrain::Boulder& b : terrain::place_boulders(boulder_inputs_, x0, y0, x1, y1)) {
            if (!terrain::boulder_blocks(static_cast<double>(b.d))) {
                continue;
            }
            const int set = terrain::boulder_set(b, rock_shapes_);
            const terrain::BoulderFootprint fp = terrain::boulder_footprint(b, rock_shapes_.samples[static_cast<std::size_t>(set)], scene_.field);
            if (!(fp.reach > 0.0f)) {
                continue;
            }
            std::array<double, 16> r{};
            for (std::size_t k = 0; k < r.size(); ++k) {
                r[k] = static_cast<double>(fp.r[k]);
            }
            terrain::Shape s = terrain::Shape::footprint(static_cast<double>(fp.x), static_cast<double>(fp.z), r);
            s.ox = static_cast<double>(b.x);
            s.oz = static_cast<double>(b.z);
            all.push_back(s);
        }
    }
    // Placed rock: large and medium pieces standing STEP_UP_M or more.
    if (rock_exclusion_.crags != nullptr) {
        const terrain::CragIndex index(*rock_exclusion_.crags, nullptr, x0, y0, x1, y1);
        for (const terrain::CragPiece& p : index.pieces()) {
            if (!terrain::crag_blocks(p.cls, static_cast<double>(p.origin[1] + p.basis[4]), static_cast<double>(p.ground))) {
                continue;
            }
            all.push_back(terrain::Shape::rect(static_cast<double>(p.fx), static_cast<double>(p.fz), static_cast<double>(p.ux),
                                               static_cast<double>(p.uz), static_cast<double>(p.hu), static_cast<double>(p.hv)));
        }
    }
    const terrain::Vec2 c = terrain::cell_to_world(*scene_.layout, cx, cy);
    return terrain::cell_list(all, static_cast<double>(c.x) - 8.0, static_cast<double>(c.z) - 8.0, 16.0);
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
    // Not built yet: on the main thread now (counted late).
    const std::uint64_t t0 = now_usec();
    WalkCell cell;
    cell.shapes = walk_build_cell(cx, cy, trees_visible_);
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
    // 6.4: at a placement, the 3 x 3 cells round the feet on the main thread.
    const std::array<int, 2> c = walk_cell_of(X, Z);
    const std::uint64_t t0 = now_usec();
    const std::uint64_t late_before = walk_cells_late_;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            (void)walk_cell(c[0] + dx, c[1] + dy, true);
        }
    }
    walk_cells_late_ = late_before;  // placement builds are main-thread builds, not late ones
    walk_place_build_usec_ = now_usec() - t0;
}

void TerrainPreview::walk_build_task(int index) {
    WalkBuild& b = walk_builds_[static_cast<std::size_t>(index)];
    const auto t0 = std::chrono::steady_clock::now();
    b.out = walk_build_cell(b.cx, b.cy, b.trees);
    b.usec = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count());
}

void TerrainPreview::walk_cells_frame() {
    if (!scene_.layout) {
        return;
    }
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
    if (walk_opts_.no_collide || walk_.mode != terrain::WalkMode::walk) {
        return;  // fly mode needs no cells; finished tasks are still collected
    }
    // The 5 x 5 cells round the feet, nearest first.
    const std::array<int, 2> c = walk_cell_of(walk_.x, walk_.z);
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
    walk_.walk_s = walk_.fly_s = 0.0;  // once
}

// --- Check hooks (T250 to T253) ----------------------------------------------------------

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
