// Spec V3D-14 part 4 (8, r17): weather, the scene side (weather.hpp holds
// the rules). The kind is chosen once at open (auto from the start cell's
// climate, or --weather) and stepped by Alt+U or the left trigger; it sets
// the base of 6.5 (mood_base_now), the sky (apply_atmosphere), the light
// (apply_light), the wind base and the mist (part 3), and draws rain and
// snow as world-anchored keyed drops ("Rain", "Snow": children of the
// preview, never of the camera or head, R6) and the storm's soft flash.

#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <limits>

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/environment.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/quad_mesh.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/worker_thread_pool.hpp>
#include <godot_cpp/classes/world_environment.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/ground.hpp"
#include "terrain/moods.hpp"
#include "terrain/terrain_preview.hpp"
#include "terrain/weather.hpp"

namespace unmapped {

namespace {

godot::String gs(const std::string& s) { return godot::String::utf8(s.c_str()); }

std::uint64_t now_usec() { return godot::Time::get_singleton()->get_ticks_usec(); }

std::int64_t to_mm(float v) { return static_cast<std::int64_t>(std::llround(static_cast<double>(v) * 1000.0)); }

constexpr std::size_t PRECIP_CACHE_MAX = 64;
constexpr int PRECIP_WARM_FRAMES = 12;  // r22: frames the drop shader is drawn (amount 0) after the world opens
// r20 (8.4): the height map under the drops: 1 m a texel, the drops' cells
// and a margin for the drift (a blizzard's flakes travel up to 28 m).
constexpr double HMAP_STEP_M = 1.0;
constexpr double HMAP_MARGIN_M = 32.0;
// r21: the rock tops are read this far from the anchor cell's centre (the
// rain's radius 40 m, the head anywhere in the 16 m cell).
constexpr double PRECIP_ROCK_REACH_M = 52.0;

bool section_times_on() {
    static const bool on = godot::OS::get_singleton()->get_environment("UNMAPPED_SECTION_TIMES") == "1";
    return on;
}

}  // namespace

TerrainPreview::SectionTime::SectionTime(const char* n) : name(n), t0(now_usec()), on(section_times_on()) {}

TerrainPreview::SectionTime::~SectionTime() {
    if (!on) {
        return;
    }
    const std::uint64_t us = now_usec() - t0;
    if (us >= 300) {
        char line[160];
        std::snprintf(line, sizeof line, "TerrainPreview: time: %s %.2f ms (frame %llu)", name, static_cast<double>(us) / 1000.0,
                      static_cast<unsigned long long>(godot::Engine::get_singleton()->get_process_frames()));
        godot::UtilityFunctions::print(line);
    }
}

const terrain::WeatherRow* TerrainPreview::weather_now() const noexcept {
    return look13_.weather ? nullptr : &terrain::weather_row(weather_);
}

double TerrainPreview::weather_sun_factor() const noexcept {
    const terrain::WeatherRow* w = weather_now();
    return w != nullptr ? w->sun : 1.0;
}

double TerrainPreview::weather_shadow_factor() const noexcept {
    const terrain::WeatherRow* w = weather_now();
    return w != nullptr ? w->shadow_opacity : 1.0;
}

void TerrainPreview::weather_open() {
    // 8.1: at the start cell (a reopen keeps the choice); r19: and again at
    // each jump while the weather is auto (weather_choose_auto).
    if (!weather_chosen_ && scene_.layout) {
        if (weather_opt_ >= 0) {
            weather_ = static_cast<terrain::Weather>(weather_opt_);
            weather_auto_ = false;
        } else {
            weather_auto_ = true;
            weather_choose_auto(godot::Vector3(start_.x, 0.0f, start_.z));
        }
        weather_chosen_ = true;
    }
    precip_cache_.clear();
    precip_cell_ = terrain::AnchorCell{-1, -1};
    precip_close();
    precip_quarter_ = -1;
    precip_make_systems();
    if (low_fog_ == nullptr && scene_.layout && fog_on()) {
        // r22 (C): the low-fog pass made now and drawn as a no-op while the
        // drops' shader warms (low_fog_update hides it after).
        low_fog_make();
        low_fog_mat_->set_shader_parameter("density", 0.0f);
        low_fog_mat_->set_shader_parameter("sky_haze", 0.0f);
        low_fog_mat_->set_shader_parameter("mist_on", false);
        low_fog_->set_visible(true);
        if (low_fog_lite_ != nullptr) {
            // V3D-16 r10 (part 4): the lite material warms with it.
            low_fog_lite_mat_->set_shader_parameter("density", 0.0f);
            low_fog_lite_mat_->set_shader_parameter("sky_haze", 0.0f);
            low_fog_lite_->set_visible(true);
        }
        low_fog_warm_frames_ = PRECIP_WARM_FRAMES;
    }
    weather_apply_values();
    apply_light();
    apply_fog();
}

bool TerrainPreview::weather_choose_auto(const godot::Vector3& at) {
    // r19 (8.1): the area (land region, else a 64-cell block) holding the
    // place chooses; the region sums are made once (one pass over the map).
    if (!weather_auto_ || !scene_.layout) {
        return false;
    }
    if (!weather_sums_made_) {
        weather_sums_ = terrain::weather_region_sums(scene_.region, scene_.rainfall, scene_.temperature);
        weather_sums_made_ = true;
    }
    const int n = scene_.layout->n;
    const terrain::AnchorCell c = terrain::anchor_head_cell(to_mm(at.x), to_mm(at.z), n);
    const terrain::Weather before = weather_;
    weather_auto_info_ = terrain::weather_auto(scene_.seed, n, c.x, c.y, scene_.rainfall, scene_.temperature, scene_.region, weather_sums_);
    weather_ = weather_auto_info_.kind;
    return weather_ != before;
}

void TerrainPreview::weather_apply_values() {
    // 8.2's wind base (7.1) and mist (7.5): the one input each that part 4 sets.
    const terrain::WeatherRow* w = weather_now();
    wind_base_pm_ = w != nullptr ? w->wind_base_pm : terrain::WIND_BASE_PM;  // r19: a storm turned to snow is the snowstorm, with the storm's wind
    mist_weather_pm_ = w != nullptr ? w->mist_pm : 1000;
}

void TerrainPreview::set_weather(terrain::Weather w) {
    const SectionTime st_all("set_weather");
    weather_ = w;
    weather_auto_ = false;
    weather_chosen_ = true;
    weather_apply_values();
    apply_light();
    apply_fog();
    if (godot::Node3D* view = view_node(); view != nullptr && view->is_inside_tree()) {
        mood_update(view->get_global_position(), true);
        wind_update(view->get_global_position());
        low_fog_update(view->get_global_position());
        precip_update(view->get_global_position(), true);
    }
}

void TerrainPreview::step_weather(int dir) {
    if (look13_.weather) {
        status_lines_.push_back("weather: fixed with --look-v3d13 weather");
        show_status();
        godot::UtilityFunctions::print("TerrainPreview: atmosphere: the weather is fixed with --look-v3d13 weather");
        return;
    }
    set_weather(terrain::weather_step(weather_, dir));
    const std::string line = atmosphere_status();
    status_lines_.push_back(gs(line));
    show_status();
    print_atmosphere_status();
    trace_state_event("weather step");
}

std::string TerrainPreview::weather_status() const {
    terrain::WeatherStatus s;
    s.as_v3d13 = look13_.weather;
    s.kind = weather_;
    s.from_auto = weather_auto_;
    s.layers = weather_auto_info_.layers;
    s.rain_mm = weather_auto_info_.rain_mm;
    s.temp_tenths = weather_auto_info_.temp_tenths;
    s.area = weather_auto_ ? terrain::weather_area_text(weather_auto_info_.area) : std::string();
    s.sigma_pm = precip_now_.sigma_pm;
    s.precip_off = !precip_opt_;
    s.lightning_off = !lightning_opt_;
    return terrain::weather_status_text(s);
}

void TerrainPreview::weather_frame() {
    if (low_fog_warm_frames_ > 0 && --low_fog_warm_frames_ == 0) {
        if (godot::Node3D* v = view_node(); v != nullptr && v->is_inside_tree()) {
            low_fog_update(v->get_global_position());  // r22: hidden unless wanted
        }
    }
    if (precip_warm_frames_ > 0 && --precip_warm_frames_ == 0) {
        // r22 (8.4): the warm-up is over: the systems as the weather wants them.
        for (PrecipSystem& s : precip_) {
            if (s.per_cell == 0 && s.node != nullptr) {
                s.node->set_visible(false);
            }
        }
    }
    godot::Node3D* view = view_node();
    if (view != nullptr && view->is_inside_tree()) {
        precip_update(view->get_global_position(), false);
    }
    // 8.5: the storm's soft flash on the stage clock (none when frozen).
    double f = 0.0;
    const terrain::WeatherRow* w = weather_now();
    if (w != nullptr && weather_ == terrain::Weather::storm && lightning_opt_) {
        const bool frozen = scripted_ || wind_time_opt_.has_value();
        f = terrain::lightning_envelope(scene_.seed, static_cast<double>(clock_value_), frozen);
    }
    if (f != flash_) {
        flash_ = f;
        auto* env_node = godot::Object::cast_to<godot::WorldEnvironment>(get_node_or_null("WorldEnvironment"));
        if (env_node != nullptr && env_node->get_environment().is_valid()) {
            const godot::Ref<godot::Environment> env = env_node->get_environment();
            env->set_ambient_light_energy(static_cast<float>(mood_look_now().ambient_energy + terrain::FLASH_AMBIENT_ADD * f));
            env->set_bg_energy_multiplier(static_cast<float>(1.0 + terrain::FLASH_SKY_ADD * f));
        }
    }
}

int TerrainPreview::precip_drops_in_reach() const noexcept {
    int total = 0;
    for (std::size_t k = 0; k < precip_.size(); ++k) {
        const PrecipSystem& s = precip_[k];
        if (s.node != nullptr && s.node->is_visible() && s.mm.is_valid()) {
            const int amount = k == 0 ? precip_now_.rain_pm : precip_now_.snow_pm;
            total += static_cast<int>(static_cast<std::int64_t>(s.mm->get_instance_count()) * amount / 1000);
        }
    }
    return total;
}

void TerrainPreview::precip_hide() {
    if (precip_warm_frames_ > 0) {
        return;  // r22: drawn (amount 0) while the shader warms
    }
    for (PrecipSystem& s : precip_) {
        if (s.node != nullptr && s.node->is_visible()) {
            s.node->set_visible(false);
        }
    }
}

void TerrainPreview::precip_update(const godot::Vector3& head, bool force) {
    const SectionTime st_all("precip_update");
    const terrain::WeatherRow* w = weather_now();
    if (w == nullptr || w->precip == terrain::Precip::none || !scene_.layout) {
        precip_now_ = terrain::PrecipAmounts{};
        precip_hide();
        return;
    }
    const int n = scene_.layout->n;
    const std::int64_t x_mm = to_mm(head.x);
    const std::int64_t z_mm = to_mm(head.z);
    const float g = terrain::ground_top(scene_.field, head.x, head.z);
    const std::int64_t above_mm = to_mm(head.y - g);
    int sigma = 1000;
    if (w->precip != terrain::Precip::snow) {
        const std::optional<std::int64_t> t = terrain::temperature_at(scene_.temperature, n, x_mm, z_mm);
        sigma = t ? terrain::snow_share_pm(*t, above_mm) : 0;
    }
    const int canopy = mood_applied_[terrain::mi(terrain::Mood::canopy)];
    const SectionTime st_a("precip amounts");
    precip_now_ = terrain::precip_amounts(*w, sigma, canopy, above_mm, precip_opt_);
    // R8, 10.4 r17: the status when sigma crosses a multiple of 0.25.
    const int q = w->precip == terrain::Precip::snow ? 4 : precip_now_.sigma_pm / 250;
    if (q != precip_quarter_) {
        const bool first = precip_quarter_ < 0;
        precip_quarter_ = q;
        if (!first && !force) {
            print_atmosphere_status();
        }
    }
    const terrain::AnchorCell head_cell = terrain::anchor_head_cell(x_mm, z_mm, n);
    const bool vr = quality_ == terrain::Quality::vr;
    // r21 (8.4): the height map comes from a worker (scripted runs: at once,
    // so their pictures are the same every run); the drops follow the map's cell.
    const bool fresh = precip_map_collect(scripted_);
    if (!(head_cell == precip_hmap_cell_) && !(precip_job_.busy && precip_job_.cell == head_cell)) {
        if (!precip_job_.busy) {
            precip_map_start(head_cell);
            if (scripted_ && precip_map_collect(true)) {
                force = true;
            }
        }
    }
    const terrain::AnchorCell cell = precip_hmap_cell_;
    if (precip_hmap_.is_null() || std::abs(cell.x - head_cell.x) > 1 || std::abs(cell.y - head_cell.y) > 1) {
        precip_hide();  // after a jump: none until the new place's map is in
        precip_cell_ = terrain::AnchorCell{-1, -1};
        return;
    }
    if (force) {
        // A weather or time step or a jump: the drift is taken at once (the
        // drops are laid out anew anyway); a new map cell alone is no step.
        precip_[0].drift_reset = true;
        precip_[1].drift_reset = true;
    }
    force = force || fresh;
    for (int k = 0; k < 2; ++k) {
        PrecipSystem& s = precip_[static_cast<std::size_t>(k)];
        const int amount = k == 0 ? precip_now_.rain_pm : precip_now_.snow_pm;
        const int per_cell = k == 0 ? terrain::precip_per_cell(precip_now_.rain_kind, vr) : terrain::snow_per_cell(precip_now_.snow_heavy, vr);  // r19
        if (amount <= 0 || per_cell <= 0) {
            if (s.node != nullptr && s.node->is_visible()) {
                s.node->set_visible(false);
            }
            continue;
        }
        if (force || !(cell == precip_cell_) || per_cell != s.per_cell || s.node == nullptr || !s.node->is_visible()) {
            precip_rebuild(k, cell, per_cell);
        }
        const SectionTime st_u(k == 0 ? "precip_set_uniforms rain" : "precip_set_uniforms snow");
        precip_set_uniforms(k);
    }
    precip_cell_ = cell;
}

void TerrainPreview::precip_set_uniforms(int kind) {
    PrecipSystem& s = precip_[static_cast<std::size_t>(kind)];
    if (!s.mat.is_valid()) {
        return;
    }
    const bool snow = kind == 1;
    const int amount = snow ? precip_now_.snow_pm : precip_now_.rain_pm;
    // The drift from the wind (strength in steps of 50 per mille, so the
    // drops do not creep while the moods change the strength).
    const int strength = wind_strength_now_ / 50 * 50;
    const std::array<double, 2> drift = terrain::precip_drift({wind_dir_.x, wind_dir_.z}, strength, snow, snow && precip_now_.snow_heavy);
    const double speed = snow ? terrain::snow_speed(precip_now_.snow_heavy) : terrain::RAIN_SPEED_MPS;  // r19: a blizzard falls faster
    // r21 (8.4): a new drift is taken by the lives that begin after it, once
    // every life begun before the last change has ended.
    terrain::precip_drift_update(s.drift, drift, static_cast<double>(clock_value_), terrain::PRECIP_COLUMN_M / speed, s.drift_reset);
    s.drift_reset = false;
    // The colour follows the light level and the weather's grey (8.4 r17).
    const terrain::MoodLook ml = mood_look_now();
    const double lvl = time_moves_sun() ? terrain::mood_light_level(sky_state_now().light) : 1.0;
    terrain::Rgb c{};
    for (std::size_t i = 0; i < 3; ++i) {
        c[i] = snow ? std::array<double, 3>{0.95, 0.96, 1.0}[i] * (0.30 + 0.70 * lvl)
                    : (0.5 * ml.fog[i] + 0.5 * std::array<double, 3>{0.86, 0.89, 0.93}[i]) * (0.25 + 0.75 * lvl);
    }
    double min_angle = terrain::PRECIP_MIN_ANGLE_VR;
    if (!vr_active_ && !stereo_.is_valid() && camera_ != nullptr && get_viewport() != nullptr) {
        const double h = static_cast<double>(get_viewport()->get_visible_rect().size.y);
        if (h > 0.0) {
            min_angle = std::max(min_angle, terrain::PRECIP_MIN_PIXELS * static_cast<double>(camera_->get_fov()) * 3.14159265358979323846 / 180.0 / h);
        }
    }
    const std::array<float, 12> want = {static_cast<float>(amount) / 1000.0f, static_cast<float>(s.drift.a[0]), static_cast<float>(s.drift.a[1]),
                                        static_cast<float>(c[0]), static_cast<float>(c[1]), static_cast<float>(c[2]), static_cast<float>(min_angle),
                                        static_cast<float>(speed),
                                        static_cast<float>(snow ? (precip_now_.snow_heavy ? terrain::BLIZZARD_SIZE_M : terrain::SNOW_SIZE_M) : terrain::RAIN_WIDTH_M),
                                        static_cast<float>(s.drift.b[0]), static_cast<float>(s.drift.b[1]), static_cast<float>(std::max(s.drift.t_switch, -1.0e30))};
    if (want == s.uniforms) {
        return;
    }
    if (want[0] != s.uniforms[0]) {
        s.mat->set_shader_parameter("amount", want[0]);
    }
    if (want[1] != s.uniforms[1] || want[2] != s.uniforms[2]) {
        s.mat->set_shader_parameter("drift_a", godot::Vector2(want[1], want[2]));
    }
    if (want[9] != s.uniforms[9] || want[10] != s.uniforms[10]) {
        s.mat->set_shader_parameter("drift_b", godot::Vector2(want[9], want[10]));
    }
    if (want[11] != s.uniforms[11]) {
        s.mat->set_shader_parameter("t_switch", want[11]);
    }
    if (want[3] != s.uniforms[3] || want[4] != s.uniforms[4] || want[5] != s.uniforms[5]) {
        s.mat->set_shader_parameter("colour", godot::Color(want[3], want[4], want[5]));
    }
    if (want[6] != s.uniforms[6]) {
        s.mat->set_shader_parameter("min_angle", want[6]);
    }
    if (want[7] != s.uniforms[7]) {
        s.mat->set_shader_parameter("speed", want[7]);
    }
    if (want[8] != s.uniforms[8]) {
        s.mat->set_shader_parameter("width", want[8]);  // r19: a blizzard's flakes are larger
    }
    s.uniforms = want;
}

void TerrainPreview::precip_map_start(terrain::AnchorCell cell) {
    precip_job_.busy = true;
    precip_job_.cell = cell;
    precip_job_.vr = quality_ == terrain::Quality::vr;
    if (scripted_) {
        precip_map_task();
        precip_job_.task = -1;
        return;
    }
    precip_job_.task = godot::WorkerThreadPool::get_singleton()->add_task(callable_mp(this, &TerrainPreview::precip_map_task), false, "drops' height map");
}

void TerrainPreview::precip_map_task() {
    // r21 (8.4): on a worker (reads the field, the water model and the rock
    // placement, all fixed while a world is open; precip_close waits before
    // they change). The ground: the drawn ground, a water surface or the sea;
    // the rocks: the drawn triangles of the boulders, the large and medium
    // crag pieces and the markers (houses, walls, ruins) round the map.
    const auto t0 = std::chrono::steady_clock::now();
    const terrain::AnchorCell cell = precip_job_.cell;
    const int n = scene_.layout->n;
    const double x0 = static_cast<double>(terrain::anchor_corner_mm(cell.x - terrain::PRECIP_REACH_CELLS, n)) / 1000.0 - HMAP_MARGIN_M;
    const double z0 = static_cast<double>(terrain::anchor_corner_mm(cell.y - terrain::PRECIP_REACH_CELLS, n)) / 1000.0 - HMAP_MARGIN_M;
    const int N = static_cast<int>(std::lround((16.0 * (2 * terrain::PRECIP_REACH_CELLS + 1) + 2.0 * HMAP_MARGIN_M) / HMAP_STEP_M)) + 1;
    const double half = 0.5 * HMAP_STEP_M * (N - 1);
    // The rocks within PRECIP_ROCK_REACH_M of the cell's centre: where the
    // drops are drawn (the radius round a head in the cell, 40 m for rain);
    // beyond it a drop falls to the ground (into a rock, where the depth test
    // hides it). The whole map's rocks were up to 1.2 million triangles and
    // half a second.
    std::vector<terrain::PrecipTri> tris;
    for (const WalkTri& t : walk_mesh_triangles(x0 + half, z0 + half, PRECIP_ROCK_REACH_M, false)) {
        if (t.what == terrain::ObstacleWhat::rock || t.what == terrain::ObstacleWhat::boulder || t.what == terrain::ObstacleWhat::marker) {
            tris.push_back(terrain::PrecipTri{t.a, t.b, t.c});
        }
    }
    const auto ground = [this](double X, double Z) {
        const auto fx = static_cast<float>(X), fz = static_cast<float>(Z);
        float g = std::max(terrain::SEA_LEVEL_M, terrain::ground_top(scene_.field, fx, fz));
        if (const std::optional<float> wl = water_level_at(fx, fz)) {
            g = std::max(g, *wl);
        }
        return static_cast<double>(g);
    };
    precip_job_.map = terrain::build_precip_map(x0, z0, HMAP_STEP_M, N, ground, tris);
    precip_job_.tris = tris.size();
    // r22: the drops of the map's cells, both kinds, the most a cell holds.
    precip_job_.cells.clear();
    for (const terrain::AnchorCell& c : terrain::precip_cells(cell, n)) {
        for (int kind = 0; kind < 2; ++kind) {
            PrecipCellCache e;
            precip_cell_data(c, kind, precip_max_per_cell(kind, precip_job_.vr), e);
            precip_job_.cells.push_back(std::move(e));
        }
    }
    precip_job_.usec = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count());
}

bool TerrainPreview::precip_map_collect(bool wait) {
    if (!precip_job_.busy) {
        return false;
    }
    godot::WorkerThreadPool* pool = godot::WorkerThreadPool::get_singleton();
    if (precip_job_.task >= 0) {
        if (!wait && !pool->is_task_completed(precip_job_.task)) {
            return false;
        }
        pool->wait_for_task_completion(precip_job_.task);
        precip_job_.task = -1;
    }
    precip_job_.busy = false;
    const SectionTime st_all("precip_map_collect");
    const terrain::PrecipMap& m = precip_job_.map;
    if (m.n <= 0) {
        return false;
    }
    godot::PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(m.rg.size() * sizeof(float)));
    std::memcpy(bytes.ptrw(), m.rg.data(), m.rg.size() * sizeof(float));
    const godot::Ref<godot::Image> img = godot::Image::create_from_data(m.n, m.n, false, godot::Image::FORMAT_RGF, bytes);
    const bool first = precip_hmap_.is_null();
    if (precip_hmap_.is_valid() && precip_hmap_->get_width() == m.n && precip_hmap_->get_height() == m.n) {
        precip_hmap_->update(img);
    } else {
        precip_hmap_ = godot::ImageTexture::create_from_image(img);
    }
    if (first) {
        char line[200];
        std::snprintf(line, sizeof line, "TerrainPreview: precip: height map %d x %d at 1 m, %zu rock triangles, in %.2f ms (a worker)", m.n, m.n, precip_job_.tris,
                      static_cast<double>(precip_job_.usec) / 1000.0);
        godot::UtilityFunctions::print(line);
    }
    precip_hmap_rect_ = {static_cast<float>(m.x0), static_cast<float>(m.z0), static_cast<float>(m.step), static_cast<float>(m.n)};
    precip_hmap_lo_ = m.lo;
    precip_hmap_hi_ = m.hi;
    precip_hmap_cell_ = precip_job_.cell;
    precip_hmap_usec_ = precip_job_.usec;
    // r22: the cells' drops into the cache (replacing the same cell and kind; oldest out first).
    for (PrecipCellCache& e : precip_job_.cells) {
        precip_cache_.erase(std::remove_if(precip_cache_.begin(), precip_cache_.end(),
                                           [&](const PrecipCellCache& o) { return o.cell == e.cell && o.kind == e.kind; }),
                            precip_cache_.end());
        precip_cache_.push_back(std::move(e));
    }
    precip_job_.cells.clear();
    if (precip_cache_.size() > PRECIP_CACHE_MAX) {
        precip_cache_.erase(precip_cache_.begin(), precip_cache_.begin() + static_cast<std::ptrdiff_t>(precip_cache_.size() - PRECIP_CACHE_MAX));
    }
    return true;
}

void TerrainPreview::precip_close() {
    if (precip_job_.busy && precip_job_.task >= 0) {
        godot::WorkerThreadPool::get_singleton()->wait_for_task_completion(precip_job_.task);
    }
    precip_job_ = PrecipMapJob{};
    precip_hmap_cell_ = terrain::AnchorCell{-1, -1};
}

int TerrainPreview::precip_max_per_cell(int kind, bool vr) noexcept {
    return kind == 0 ? std::max(terrain::precip_per_cell(terrain::Precip::rain, vr), terrain::precip_per_cell(terrain::Precip::heavy, vr))
                     : std::max(terrain::snow_per_cell(false, vr), terrain::snow_per_cell(true, vr));
}

void TerrainPreview::precip_cell_data(terrain::AnchorCell c, int kind, int count, PrecipCellCache& e) const {
    const int n = scene_.layout->n;
    std::vector<terrain::Drop> drops;
    drops.reserve(static_cast<std::size_t>(count));
    terrain::cell_drops(c, n, kind == 1 ? terrain::SNOW_KEY : terrain::RAIN_KEY, count, drops);
    e.cell = c;
    e.kind = kind;
    e.per_cell = count;
    e.data.resize(drops.size() * 16);
    e.lo_y = std::numeric_limits<float>::max();
    e.hi_y = -std::numeric_limits<float>::max();
    for (std::size_t i = 0; i < drops.size(); ++i) {
        const terrain::Drop& d = drops[i];
        const auto X = static_cast<float>(static_cast<double>(d.x_mm) / 1000.0);
        const auto Z = static_cast<float>(static_cast<double>(d.z_mm) / 1000.0);
        // The column ends on the drawn ground, a water surface or the sea.
        float Y = std::max(terrain::SEA_LEVEL_M, terrain::ground_top(scene_.field, X, Z));
        if (const std::optional<float> wl = water_level_at(X, Z)) {
            Y = std::max(Y, *wl);
        }
        float* p = e.data.data() + i * 16;
        p[0] = 1.0f; p[1] = 0.0f; p[2] = 0.0f; p[3] = X;
        p[4] = 0.0f; p[5] = 1.0f; p[6] = 0.0f; p[7] = Y;
        p[8] = 0.0f; p[9] = 0.0f; p[10] = 1.0f; p[11] = Z;
        p[12] = d.phase;
        p[13] = d.threshold;
        p[14] = d.wob_a;
        p[15] = d.wob_b;
        e.lo_y = std::min(e.lo_y, Y);
        e.hi_y = std::max(e.hi_y, Y);
    }
}

void TerrainPreview::precip_make_systems() {
    if (precip_[0].node != nullptr || !scene_.layout) {
        return;
    }
    godot::Ref<godot::Shader> shader;
    shader.instantiate();
    shader->set_code(terrain::precip_shader_code());
    // A one-texel stand-in for the height map until the first is in (the
    // pipeline does not depend on the texture; the uniform set does).
    godot::PackedByteArray texel;
    texel.resize(8);
    texel.fill(0);
    const godot::Ref<godot::ImageTexture> stand_in = godot::ImageTexture::create_from_image(godot::Image::create_from_data(1, 1, false, godot::Image::FORMAT_RGF, texel));
    const float g = terrain::ground_top(scene_.field, start_.x, start_.z);
    for (int kind = 0; kind < 2; ++kind) {
        PrecipSystem& s = precip_[static_cast<std::size_t>(kind)];
        const bool snow = kind == 1;
        s.mat.instantiate();
        s.mat->set_shader(shader);
        s.mat->set_shader_parameter("snow", snow);
        s.mat->set_shader_parameter("speed", snow ? terrain::SNOW_SPEED_MPS : terrain::RAIN_SPEED_MPS);
        s.mat->set_shader_parameter("column", terrain::PRECIP_COLUMN_M);
        s.mat->set_shader_parameter("wobble", terrain::SNOW_WOBBLE_M);
        s.mat->set_shader_parameter("radius", snow ? terrain::SNOW_RADIUS_M : terrain::RAIN_RADIUS_M);
        s.mat->set_shader_parameter("fade", snow ? terrain::SNOW_FADE_M : terrain::RAIN_FADE_M);
        s.mat->set_shader_parameter("near_cut", terrain::PRECIP_NEAR_M);
        s.mat->set_shader_parameter("width", snow ? terrain::SNOW_SIZE_M : terrain::RAIN_WIDTH_M);
        s.mat->set_shader_parameter("streak", terrain::RAIN_LENGTH_M);
        s.mat->set_shader_parameter("alpha", snow ? terrain::SNOW_ALPHA : terrain::RAIN_ALPHA);
        s.mat->set_shader_parameter("hmap", stand_in);
        s.mat->set_shader_parameter("hmap_near", stand_in);
        s.mat->set_shader_parameter("amount", 0.0f);  // the warm-up draws nothing
        s.uniforms.fill(-1.0f);
        godot::Ref<godot::QuadMesh> quad;
        quad.instantiate();
        quad->set_size(godot::Vector2(1.0f, 1.0f));
        s.mm.instantiate();
        s.mm->set_transform_format(godot::MultiMesh::TRANSFORM_3D);
        s.mm->set_use_custom_data(true);
        s.mm->set_mesh(quad);
        // The warm-up's one drop at the start (amount 0: none shown).
        godot::PackedFloat32Array one;
        one.resize(16);
        float* p = one.ptrw();
        const float d[16] = {1.0f, 0.0f, 0.0f, start_.x, 0.0f, 1.0f, 0.0f, g, 0.0f, 0.0f, 1.0f, start_.z, 0.5f, 0.99f, 0.5f, 0.5f};
        std::copy(std::begin(d), std::end(d), p);
        s.mm->set_instance_count(1);
        s.mm->set_buffer(one);
        s.node = memnew(godot::MultiMeshInstance3D);
        s.node->set_name(snow ? "Snow" : "Rain");
        s.node->set_multimesh(s.mm);
        s.node->set_material_override(s.mat);
        s.node->set_cast_shadows_setting(godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
        s.node->set_custom_aabb(godot::AABB(godot::Vector3(-1.0e5f, -1.0e4f, -1.0e5f), godot::Vector3(2.0e5f, 2.0e4f, 2.0e5f)));
        s.node->set_visible(true);
        s.per_cell = 0;
        add_child(s.node);  // R6: never under the camera or head
    }
    precip_warm_frames_ = PRECIP_WARM_FRAMES;
}

void TerrainPreview::precip_rebuild(int kind, terrain::AnchorCell cell, int per_cell) {
    const SectionTime st_all(kind == 0 ? "precip_rebuild rain" : "precip_rebuild snow");
    precip_make_systems();
    PrecipSystem& s = precip_[static_cast<std::size_t>(kind)];
    const int n = scene_.layout->n;
    s.per_cell = per_cell;
    const std::vector<terrain::AnchorCell> cells = terrain::precip_cells(cell, n);
    const auto cached = [&](terrain::AnchorCell c) {
        return std::find_if(precip_cache_.begin(), precip_cache_.end(),
                            [&](const PrecipCellCache& e) { return e.cell == c && e.kind == kind && e.per_cell >= per_cell; });
    };
    // r22: the map's job lays out its cells' drops; a cell missing here (a
    // test placing the drops by hand) is laid out now.
    for (const terrain::AnchorCell& c : cells) {
        if (cached(c) == precip_cache_.end()) {
            PrecipCellCache e;
            precip_cell_data(c, kind, std::max(per_cell, precip_max_per_cell(kind, quality_ == terrain::Quality::vr)), e);
            precip_cache_.push_back(std::move(e));
        }
    }
    std::vector<const PrecipCellCache*> parts;
    parts.reserve(cells.size());
    for (const terrain::AnchorCell& c : cells) {
        if (const auto it = cached(c); it != precip_cache_.end()) {
            parts.push_back(&*it);
        }
    }
    // A cell's first per_cell drops (the drops are keyed by their number).
    const std::size_t take = static_cast<std::size_t>(per_cell) * 16;
    std::size_t total = 0;
    for (const PrecipCellCache* e : parts) {
        total += std::min(take, e->data.size());
    }
    godot::PackedFloat32Array buf;
    buf.resize(static_cast<int64_t>(total));
    float* w = buf.ptrw();
    float lo_y = std::numeric_limits<float>::max();
    float hi_y = -std::numeric_limits<float>::max();
    for (const PrecipCellCache* e : parts) {
        const std::size_t k = std::min(take, e->data.size());
        std::copy(e->data.begin(), e->data.begin() + static_cast<std::ptrdiff_t>(k), w);
        w += k;
        lo_y = std::min(lo_y, e->lo_y);
        hi_y = std::max(hi_y, e->hi_y);
    }
    s.mm->set_instance_count(static_cast<int32_t>(total / 16));
    s.mm->set_buffer(buf);
    // The cells' box, the column above it and the drift (snow up to 27 m in
    // a storm) round it.
    const float x0 = static_cast<float>(static_cast<double>(terrain::anchor_corner_mm(cell.x - terrain::PRECIP_REACH_CELLS, n)) / 1000.0) - 30.0f;
    const float z0 = static_cast<float>(static_cast<double>(terrain::anchor_corner_mm(cell.y - terrain::PRECIP_REACH_CELLS, n)) / 1000.0) - 30.0f;
    const float side = 16.0f * static_cast<float>(2 * terrain::PRECIP_REACH_CELLS + 1) + 60.0f;
    if (precip_hmap_.is_valid()) {
        // r20: the drops end on the height map's ground or rock tops, wherever the drift took them.
        lo_y = std::min(lo_y, precip_hmap_lo_);
        hi_y = std::max(hi_y, precip_hmap_hi_);
        s.mat->set_shader_parameter("hmap", precip_hmap_);
        s.mat->set_shader_parameter("hmap_near", precip_hmap_);
        s.mat->set_shader_parameter("hmap_rect", godot::Vector4(precip_hmap_rect_[0], precip_hmap_rect_[1], precip_hmap_rect_[2], precip_hmap_rect_[3]));
        s.mat->set_shader_parameter("use_hmap", true);
    }
    if (total > 0) {
        s.node->set_custom_aabb(godot::AABB(godot::Vector3(x0, lo_y - 1.0f, z0),
                                            godot::Vector3(side, hi_y - lo_y + static_cast<float>(terrain::PRECIP_COLUMN_M) + 2.0f, side)));
    }
    if (!s.node->is_visible()) {
        s.node->set_visible(true);
    }
}

}  // namespace unmapped
