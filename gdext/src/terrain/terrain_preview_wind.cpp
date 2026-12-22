// Spec V3D-14 part 3 (r11, section 7): wind and the swirling low mist, the
// scene side. The wind's global shader parameters (7.1), set only on
// change; the mist's window texture (7.5), built from the mood field, the
// level water and the drawn ground on a worker task when the head has moved
// more than 32 cells from its centre (the first build waits), the keyed
// noise texture, the head's mist value and the low-fog pass's uniforms; the
// keys Alt+Z and Alt+N and the status items. The core is wind.hpp.
//
// Threads: the task reads only mood_field_ (its spans point into the
// scene's layers), water_ and scene_.field, and writes only mist_build_.
// mist_close() waits for it before any of those change (a world reopen, a
// quality change, exit).

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/worker_thread_pool.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/atmosphere.hpp"
#include "terrain/moods.hpp"
#include "terrain/terrain_preview.hpp"
#include "terrain/wind.hpp"

namespace unmapped {

namespace {

godot::String gs(const std::string& s) { return godot::String::utf8(s.c_str()); }

int nearest_cell(float v, float origin, int n) {
    const int c = static_cast<int>(std::lround(static_cast<double>(v - origin) / 16.0));
    return std::clamp(c, 0, std::max(n - 1, 0));
}

}  // namespace

void TerrainPreview::wind_open() {
    // At each world open (after moods_open): the direction from the climate
    // row (read with the layers, water or not), the window due again.
    wind_dir_ = terrain::wind_direction(scene_.wind_toward);
    mist_dirty_ = true;
    mist_window_ = terrain::MistWindow{};
    mist_head_ = terrain::MistWeight{};
    mist_near_ = 0;
    mist_quarter_ = -1;
    wind_globals_ = {-1.0f, -1.0f, -1.0f, -1.0f, -1.0f};
}

void TerrainPreview::wind_set_globals() {
    // 7.1: set only on change.
    godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
    // V3D-16 5.3: --hide sway sets the sway blocks' strength to 0.
    const std::array<float, 5> want = {wind_on() && !cost_hides(terrain::CostClass::sway) ? static_cast<float>(wind_strength_now_) / 1000.0f : 0.0f,
                                       static_cast<float>(wind_radius_),
                                       wind_shadows_ ? 1.0f : 0.0f, static_cast<float>(wind_dir_.x), static_cast<float>(wind_dir_.z)};
    if (want[0] != wind_globals_[0]) {
        rs->global_shader_parameter_set(WIND_STRENGTH_GLOBAL, want[0]);
    }
    if (want[1] != wind_globals_[1]) {
        rs->global_shader_parameter_set(WIND_RADIUS_GLOBAL, want[1]);
    }
    if (want[2] != wind_globals_[2]) {
        rs->global_shader_parameter_set(WIND_SHADOWS_GLOBAL, want[2]);
    }
    if (want[3] != wind_globals_[3] || want[4] != wind_globals_[4]) {
        rs->global_shader_parameter_set(WIND_DIR_GLOBAL, godot::Vector2(want[3], want[4]));
    }
    wind_globals_ = want;
}

terrain::MistTime TerrainPreview::mist_time_now() const {
    const int minutes = time_moves_sun() ? time_minutes_ : terrain::TIME_DEFAULT_MINUTES;
    return terrain::mist_time(terrain::elevation_cd(terrain::sun_angles_shown(minutes).elevation_deg));
}

std::string TerrainPreview::wind_mist_status() const {
    if (look13_.all()) {
        return {};
    }
    terrain::WindStatus ws;
    ws.as_v3d13 = look13_.wind;
    ws.on = wind_on();
    ws.strength_pm = terrain::wind_strength_pm(mood_applied_, wind_base_pm_, wind_strength_opt_);  // the moods as now, also before wind_update
    ws.dir_code = wind_dir_.code;
    ws.assumed = wind_dir_.assumed;
    ws.radius_m = wind_radius_;
    ws.shadows = wind_shadows_;
    terrain::MistStatus ms;
    ms.as_v3d13 = look13_.mist;
    ms.on = mist_on() && fog_on();
    ms.head = mist_head_;
    return terrain::wind_status_text(ws) + ", " + terrain::mist_status_text(ms);
}

void TerrainPreview::mist_close() {
    if (mist_build_.busy) {
        godot::WorkerThreadPool::get_singleton()->wait_for_task_completion(mist_build_.task);
    }
    mist_build_ = MistBuild{};
}

void TerrainPreview::mist_build_task() {
    // Worker: reads mood_field_, water_ and scene_.field only (see above).
    terrain::MistSourceData src;
    src.field = &mood_field_;
    src.moods_off = mist_build_.off;
    src.water = water_new_ && water_.grid.v > 1 ? &water_ : nullptr;
    src.ground = &scene_.field;
    src.origin = scene_.layout ? scene_.layout->origin : 0.0f;
    mist_build_.result = terrain::build_mist_window(src, mist_build_.cx, mist_build_.cy);
    const terrain::MistCell* centre = mist_build_.result.at(mist_build_.cx, mist_build_.cy);
    mist_build_.base_y = centre != nullptr ? static_cast<double>(centre->floor) : 0.0;
    const std::vector<float> texels = terrain::mist_texels(mist_build_.result, mist_build_.base_y);
    godot::PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(texels.size() * sizeof(float)));
    std::memcpy(bytes.ptrw(), texels.data(), texels.size() * sizeof(float));
    godot::Ref<godot::Image> im = godot::Image::create_from_data(terrain::MIST_WINDOW, terrain::MIST_WINDOW, false, godot::Image::FORMAT_RGBAF, bytes);
    if (im.is_valid()) {
        im->convert(godot::Image::FORMAT_RGBAH);  // RGBA16F, 128 KB
    }
    mist_build_.image = im;
}

void TerrainPreview::mist_start_build(int cx, int cy, bool wait) {
    mist_build_.cx = cx;
    mist_build_.cy = cy;
    mist_build_.off = moods_off_mask();
    mist_build_.busy = true;
    if (wait) {
        mist_build_task();
        mist_build_.task = 0;
        mist_build_.busy = false;
        mist_take_build();
        return;
    }
    mist_build_.task = godot::WorkerThreadPool::get_singleton()->add_task(callable_mp(this, &TerrainPreview::mist_build_task), false, "low mist window");
}

void TerrainPreview::mist_take_build() {
    // Main thread: the old window serves until this one is ready.
    mist_window_ = std::move(mist_build_.result);
    mist_base_y_ = mist_build_.base_y;
    ++mist_builds_;
    if (mist_build_.image.is_valid()) {
        if (mist_tex_.is_null()) {
            mist_tex_ = godot::ImageTexture::create_from_image(mist_build_.image);
        } else {
            mist_tex_->update(mist_build_.image);
        }
    }
    mist_build_.image.unref();
}

void TerrainPreview::wind_update(const godot::Vector3& head, bool wait) {
    if (!scene_.layout) {
        return;
    }
    // 7.1: the strength from the applied moods (W').
    wind_strength_now_ = terrain::wind_strength_pm(mood_applied_, wind_base_pm_, wind_strength_opt_);
    wind_set_globals();
    if (!mist_built()) {
        return;
    }
    const int n = scene_.layout->n;
    const float origin = scene_.layout->origin;
    const int hx = nearest_cell(head.x, origin, n);
    const int hy = nearest_cell(head.z, origin, n);
    // A finished task's window is taken first.
    if (mist_build_.busy && godot::WorkerThreadPool::get_singleton()->is_task_completed(mist_build_.task)) {
        godot::WorkerThreadPool::get_singleton()->wait_for_task_completion(mist_build_.task);
        mist_build_.busy = false;
        mist_take_build();
    }
    if (mist_build_.busy && wait) {
        godot::WorkerThreadPool::get_singleton()->wait_for_task_completion(mist_build_.task);
        mist_build_.busy = false;
        mist_take_build();
    }
    if (!mist_build_.busy && (mist_dirty_ || terrain::mist_window_stale(mist_window_, hx, hy))) {
        // The first window (and a check's) is built at once; later ones on a worker.
        mist_dirty_ = false;
        mist_start_build(hx, hy, wait || !mist_window_.valid());
    }
    const terrain::MistTime f = mist_time_now();
    const auto x_mm = static_cast<std::int64_t>(std::llround(static_cast<double>(head.x) * 1000.0));
    const auto z_mm = static_cast<std::int64_t>(std::llround(static_cast<double>(head.z) * 1000.0));
    const bool active = mist_on() && fog_on();
    mist_head_ = active ? terrain::mist_head(mist_window_, x_mm, z_mm, f, mist_weather_pm_) : terrain::MistWeight{};
    mist_near_ = active ? terrain::mist_near(mist_window_, hx, hy, f, mist_weather_pm_) : 0;
    mist_ceiling_ = terrain::mist_ceiling(mist_window_, hx, hy).value_or(-1.0e5);
    // 10.4: the status when the head's mist crosses a multiple of 0.25.
    const int q = terrain::mist_quarter(mist_head_.m);
    if (mist_quarter_ >= 0 && q != mist_quarter_) {
        mist_quarter_ = q;
        print_atmosphere_status();
    }
    mist_quarter_ = q;
}

bool TerrainPreview::mist_clear_now(const godot::Vector3& head) const {
    // V3D-16 r10 (part 4): no mist within the march's reach of the head (the window and factors the march reads now).
    if (!scene_.layout || !mist_window_.valid()) {
        return true;
    }
    const int n = scene_.layout->n;
    const float origin = scene_.layout->origin;
    return terrain::mist_clear(mist_window_, nearest_cell(head.x, origin, n), nearest_cell(head.z, origin, n), mist_time_now(), mist_weather_pm_);
}

void TerrainPreview::mist_set_uniforms() {
    // The low-fog pass's march (7.5); low_fog_update calls it while the pass is drawn.
    if (!low_fog_mat_.is_valid() || !mist_built()) {
        return;
    }
    const bool on = mist_on() && fog_on() && mist_window_.valid() && mist_tex_.is_valid();
    low_fog_mat_->set_shader_parameter("mist_on", on);
    if (!on) {
        return;
    }
    if (mist_noise_tex_.is_null()) {
        const std::vector<std::uint8_t> nb = terrain::mist_noise_bytes();
        godot::PackedByteArray bytes;
        bytes.resize(static_cast<int64_t>(nb.size()));
        std::memcpy(bytes.ptrw(), nb.data(), nb.size());
        mist_noise_tex_ = godot::ImageTexture::create_from_image(
            godot::Image::create_from_data(terrain::MIST_NOISE_SIZE, terrain::MIST_NOISE_SIZE, false, godot::Image::FORMAT_RG8, bytes));
        low_fog_mat_->set_shader_parameter("mist_noise", mist_noise_tex_);
        // Engineer's aid (tuning): UNMAPPED_MIST="top,density,range,(unused),patch m,detail m,warp m".
        const godot::PackedStringArray a = godot::OS::get_singleton()->get_environment("UNMAPPED_MIST").split(",", false);
        if (a.size() >= 4) {
            low_fog_mat_->set_shader_parameter("mist_top", a[0].to_float());
            low_fog_mat_->set_shader_parameter("mist_density", a[1].to_float());
            low_fog_mat_->set_shader_parameter("mist_range", a[2].to_float());
            // a[3] (steps) is unused since r16 (7.11: the march takes world-fixed intervals).
        }
        if (a.size() >= 7) {
            low_fog_mat_->set_shader_parameter("mist_scale", godot::Vector3(static_cast<float>(a[4].to_float()), static_cast<float>(a[5].to_float()),
                                                                            static_cast<float>(a[6].to_float())));
        }
    }
    low_fog_mat_->set_shader_parameter("mist_tex", mist_tex_);
    const float origin = scene_.layout ? scene_.layout->origin : 0.0f;
    low_fog_mat_->set_shader_parameter(
        "mist_rect", godot::Vector3(origin + 16.0f * static_cast<float>(mist_window_.x0()) - 8.0f,
                                    origin + 16.0f * static_cast<float>(mist_window_.y0()) - 8.0f, 1.0f / (16.0f * static_cast<float>(terrain::MIST_WINDOW))));
    low_fog_mat_->set_shader_parameter("mist_base_y", static_cast<float>(mist_base_y_));
    low_fog_mat_->set_shader_parameter("mist_ceiling", static_cast<float>(mist_ceiling_));
    const terrain::MistTime f = mist_time_now();
    low_fog_mat_->set_shader_parameter("mist_time", godot::Vector3(static_cast<float>(f.bog) / 1000.0f, static_cast<float>(f.evil) / 1000.0f,
                                                                   static_cast<float>(f.water) / 1000.0f));
    low_fog_mat_->set_shader_parameter("mist_weather", static_cast<float>(mist_weather_pm_) / 1000.0f);
    const double v = 0.25 + static_cast<double>(wind_strength_now_) / 1000.0;
    low_fog_mat_->set_shader_parameter("mist_speed", static_cast<float>(v));
    low_fog_mat_->set_shader_parameter("mist_dir", godot::Vector2(static_cast<float>(wind_dir_.x), static_cast<float>(wind_dir_.z)));
    {
        // r13 (Paul's run in the fen): the drift is summed here, speed times
        // the clock's step, so a change of speed (the wind's strength follows
        // the moods round the head) changes how fast the wisps move, not
        // where they are; v t moved them by the change of v times the whole
        // clock (0.1 m/s at 300 s: 30 m). A clock that stands still or is
        // set back starts again at v t (screenshots and checks: as before).
        const double t = static_cast<double>(clock_value_);
        const std::array<double, 2> d = {static_cast<double>(wind_dir_.x), static_cast<double>(wind_dir_.z)};
        const std::array<double, 2> w = {0.6 * d[0] + 0.15 * d[1], 0.6 * d[1] - 0.15 * d[0]};  // 0.6 dir - 0.15 perp, perp = (-d.z, d.x)
        if (!mist_drift_set_ || t < mist_drift_t_ || t == mist_drift_t_) {
            if (!mist_drift_set_ || t != mist_drift_t_) {
                mist_off_ = {d[0] * v * t, d[1] * v * t};
                mist_off_w_ = {w[0] * v * t, w[1] * v * t};
            }
        } else {
            const double dt = t - mist_drift_t_;
            mist_off_[0] += d[0] * v * dt;
            mist_off_[1] += d[1] * v * dt;
            mist_off_w_[0] += w[0] * v * dt;
            mist_off_w_[1] += w[1] * v * dt;
        }
        mist_drift_set_ = true;
        mist_drift_t_ = t;
        low_fog_mat_->set_shader_parameter("mist_off", godot::Vector2(static_cast<float>(mist_off_[0]), static_cast<float>(mist_off_[1])));
        low_fog_mat_->set_shader_parameter("mist_off_w", godot::Vector2(static_cast<float>(mist_off_w_[0]), static_cast<float>(mist_off_w_[1])));
    }
    // Night (7.5): the combined fog colour times 0.6 + 0.4 x the light level.
    const terrain::MoodLook ml = mood_look_now();
    double k0 = terrain::MIST_NIGHT_FACTOR;
    {
        // Engineer's aid (tuning): UNMAPPED_MIST_LOOK="gate low,gate high,gate slope,night factor".
        const godot::PackedStringArray g = godot::OS::get_singleton()->get_environment("UNMAPPED_MIST_LOOK").split(",", false);
        if (g.size() >= 4) {
            low_fog_mat_->set_shader_parameter("mist_gate", godot::Vector3(static_cast<float>(g[0].to_float()), static_cast<float>(g[1].to_float()),
                                                                           static_cast<float>(g[2].to_float())));
            k0 = g[3].to_float();
        }
    }
    const double k = k0 + (1.0 - k0) * terrain::mood_light_level(sky_state_now().light);
    low_fog_mat_->set_shader_parameter("mist_colour", godot::Color(static_cast<float>(ml.fog[0] * k), static_cast<float>(ml.fog[1] * k),
                                                                   static_cast<float>(ml.fog[2] * k)));
}

godot::Vector3 TerrainPreview::view_position() const {
    godot::Node3D* view = view_node();
    return view != nullptr && view->is_inside_tree() ? view->get_global_position() : godot::Vector3();
}

void TerrainPreview::toggle_wind() {
    // Alt+Z (10.2): sway on and off.
    if (!wind_built()) {
        status_lines_.push_back(look13_.wind ? "wind: as V3D-13 (--look-v3d13 wind)" : "wind: off (--wind off)");
        show_status();
        return;
    }
    wind_key_on_ = !wind_key_on_;
    wind_set_globals();
    const std::string line = atmosphere_status();
    status_lines_.push_back(gs(line));
    show_status();
    print_atmosphere_status();
}

void TerrainPreview::toggle_mist() {
    // Alt+N (10.2): the mist on and off.
    if (!mist_built()) {
        status_lines_.push_back(look13_.mist ? "mist: as V3D-13 (--look-v3d13 mist)" : "mist: off (--mist off)");
        show_status();
        return;
    }
    mist_key_on_ = !mist_key_on_;
    if (godot::Node3D* view = view_node(); view != nullptr && view->is_inside_tree()) {
        wind_update(view->get_global_position());
        low_fog_update(view->get_global_position());
    }
    const std::string line = atmosphere_status();
    status_lines_.push_back(gs(line));
    show_status();
    print_atmosphere_status();
}

}  // namespace unmapped
