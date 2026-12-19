// Spec V3D-14 part 4 (8, r17): weather, the scene side (weather.hpp holds
// the rules). The kind is chosen once at open (auto from the start cell's
// climate, or --weather) and stepped by Alt+U or the left trigger; it sets
// the base of 6.5 (mood_base_now), the sky (apply_atmosphere), the light
// (apply_light), the wind base and the mist (part 3), and draws rain and
// snow as world-anchored keyed drops ("Rain", "Snow": children of the
// preview, never of the camera or head, R6) and the storm's soft flash.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/environment.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/quad_mesh.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/viewport.hpp>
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
// r20 (8.4): the height map under the drops: 1 m a texel, the drops' cells
// and a margin for the drift (a blizzard's flakes travel up to 28 m).
constexpr double HMAP_STEP_M = 1.0;
constexpr double HMAP_MARGIN_M = 32.0;

}  // namespace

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
    precip_hmap_cell_ = terrain::AnchorCell{-1, -1};
    precip_quarter_ = -1;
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
    for (PrecipSystem& s : precip_) {
        if (s.node != nullptr && s.node->is_visible()) {
            s.node->set_visible(false);
        }
    }
}

void TerrainPreview::precip_update(const godot::Vector3& head, bool force) {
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
    const terrain::AnchorCell cell = terrain::anchor_head_cell(x_mm, z_mm, n);
    const bool vr = quality_ == terrain::Quality::vr;
    if (force || !(cell == precip_hmap_cell_) || precip_hmap_.is_null()) {
        precip_height_map(cell);
    }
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
    const std::array<float, 9> want = {static_cast<float>(amount) / 1000.0f, static_cast<float>(drift[0]), static_cast<float>(drift[1]),
                                       static_cast<float>(c[0]), static_cast<float>(c[1]), static_cast<float>(c[2]), static_cast<float>(min_angle),
                                       static_cast<float>(speed),
                                       static_cast<float>(snow ? (precip_now_.snow_heavy ? terrain::BLIZZARD_SIZE_M : terrain::SNOW_SIZE_M) : terrain::RAIN_WIDTH_M)};
    if (want == s.uniforms) {
        return;
    }
    if (want[0] != s.uniforms[0]) {
        s.mat->set_shader_parameter("amount", want[0]);
    }
    if (want[1] != s.uniforms[1] || want[2] != s.uniforms[2]) {
        s.mat->set_shader_parameter("drift", godot::Vector2(want[1], want[2]));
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

void TerrainPreview::precip_height_map(terrain::AnchorCell cell) {
    // r20 (8.4; Paul's headset run of 2026-12-19 at 520 501: drops ended in
    // mid-air or passed into the slope). Red: the ground a drop ends on (the
    // drawn ground, a water surface or the sea); green: how far a rock's drawn
    // top stands over it (the walk's collision cells where they are built:
    // the walk and VR; 0 elsewhere). One pass when the head enters another
    // anchor cell, shared by rain and snow.
    const std::uint64_t t0 = now_usec();
    const int n = scene_.layout->n;
    const double x0 = static_cast<double>(terrain::anchor_corner_mm(cell.x - terrain::PRECIP_REACH_CELLS, n)) / 1000.0 - HMAP_MARGIN_M;
    const double z0 = static_cast<double>(terrain::anchor_corner_mm(cell.y - terrain::PRECIP_REACH_CELLS, n)) / 1000.0 - HMAP_MARGIN_M;
    const int N = static_cast<int>(std::lround((16.0 * (2 * terrain::PRECIP_REACH_CELLS + 1) + 2.0 * HMAP_MARGIN_M) / HMAP_STEP_M)) + 1;
    godot::PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(N) * N * 8);
    auto* out = reinterpret_cast<float*>(bytes.ptrw());
    float lo = std::numeric_limits<float>::max(), hi = -std::numeric_limits<float>::max();
    std::array<int, 2> list_cell{-1, -1};
    const std::vector<terrain::Shape>* list = nullptr;
    for (int j = 0; j < N; ++j) {
        const double Z = z0 + j * HMAP_STEP_M;
        for (int i = 0; i < N; ++i) {
            const double X = x0 + i * HMAP_STEP_M;
            const auto fx = static_cast<float>(X), fz = static_cast<float>(Z);
            float g = std::max(terrain::SEA_LEVEL_M, terrain::ground_top(scene_.field, fx, fz));
            if (const std::optional<float> wl = water_level_at(fx, fz)) {
                g = std::max(g, *wl);
            }
            double top = -std::numeric_limits<double>::infinity();
            const std::array<int, 2> wc = walk_cell_of(X, Z);
            if (wc != list_cell) {
                list_cell = wc;
                list = walk_cell(wc[0], wc[1], false);  // never built here
            }
            if (list != nullptr) {
                for (const terrain::Shape& sh : *list) {
                    if (sh.kind != terrain::Shape::Kind::rock || !sh.rock || sh.what == terrain::ObstacleWhat::wood) {
                        continue;
                    }
                    const double dx = X - sh.x, dz = Z - sh.z;
                    if (dx * dx + dz * dz <= sh.r * sh.r) {
                        top = std::max(top, terrain::rock_top(*sh.rock, X, Z));
                    }
                }
            }
            const float rise = std::isfinite(top) ? std::max(0.0f, static_cast<float>(top) - g) : 0.0f;
            out[2 * (static_cast<std::size_t>(j) * static_cast<std::size_t>(N) + static_cast<std::size_t>(i))] = g;
            out[2 * (static_cast<std::size_t>(j) * static_cast<std::size_t>(N) + static_cast<std::size_t>(i)) + 1] = rise;
            lo = std::min(lo, g);
            hi = std::max(hi, g + rise);
        }
    }
    const godot::Ref<godot::Image> img = godot::Image::create_from_data(N, N, false, godot::Image::FORMAT_RGF, bytes);
    const bool first = precip_hmap_.is_null();
    if (precip_hmap_.is_valid() && precip_hmap_->get_width() == N && precip_hmap_->get_height() == N) {
        precip_hmap_->update(img);
    } else {
        precip_hmap_ = godot::ImageTexture::create_from_image(img);
    }
    if (first) {
        char line[160];
        std::snprintf(line, sizeof line, "TerrainPreview: precip: height map %d x %d at 1 m in %.2f ms", N, N, static_cast<double>(now_usec() - t0) / 1000.0);
        godot::UtilityFunctions::print(line);
    }
    precip_hmap_rect_ = {static_cast<float>(x0), static_cast<float>(z0), static_cast<float>(HMAP_STEP_M), static_cast<float>(N)};
    precip_hmap_lo_ = lo;
    precip_hmap_hi_ = hi;
    precip_hmap_cell_ = cell;
    precip_hmap_usec_ = now_usec() - t0;
}

void TerrainPreview::precip_rebuild(int kind, terrain::AnchorCell cell, int per_cell) {
    PrecipSystem& s = precip_[static_cast<std::size_t>(kind)];
    const bool snow = kind == 1;
    const int n = scene_.layout->n;
    if (s.node == nullptr) {
        godot::Ref<godot::Shader> shader;
        shader.instantiate();
        shader->set_code(terrain::precip_shader_code());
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
        s.uniforms.fill(-1.0f);
        godot::Ref<godot::QuadMesh> quad;
        quad.instantiate();
        quad->set_size(godot::Vector2(1.0f, 1.0f));
        s.mm.instantiate();
        s.mm->set_transform_format(godot::MultiMesh::TRANSFORM_3D);
        s.mm->set_use_custom_data(true);
        s.mm->set_mesh(quad);
        s.node = memnew(godot::MultiMeshInstance3D);
        s.node->set_name(snow ? "Snow" : "Rain");
        s.node->set_multimesh(s.mm);
        s.node->set_material_override(s.mat);
        s.node->set_cast_shadows_setting(godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
        add_child(s.node);  // R6: never under the camera or head
    }
    s.per_cell = per_cell;
    const std::vector<terrain::AnchorCell> cells = terrain::precip_cells(cell, n);
    const auto cached = [&](terrain::AnchorCell c) {
        return std::find_if(precip_cache_.begin(), precip_cache_.end(),
                            [&](const PrecipCellCache& e) { return e.cell == c && e.kind == kind && e.per_cell == per_cell; });
    };
    const auto in_cells = [&](const PrecipCellCache& e) {
        return e.kind == kind && e.per_cell == per_cell && std::find(cells.begin(), cells.end(), e.cell) != cells.end();
    };
    std::size_t missing = 0;
    for (const terrain::AnchorCell& c : cells) {
        missing += cached(c) == precip_cache_.end() ? 1u : 0u;
    }
    // Make room: the oldest entries not among this rebuild's cells go first.
    for (auto it = precip_cache_.begin(); it != precip_cache_.end() && precip_cache_.size() + missing > PRECIP_CACHE_MAX;) {
        it = in_cells(*it) ? it + 1 : precip_cache_.erase(it);
    }
    std::vector<terrain::Drop> drops;
    for (const terrain::AnchorCell& c : cells) {
        if (cached(c) != precip_cache_.end()) {
            continue;
        }
        drops.clear();
        terrain::cell_drops(c, n, snow ? terrain::SNOW_KEY : terrain::RAIN_KEY, per_cell, drops);
        PrecipCellCache e;
        e.cell = c;
        e.kind = kind;
        e.per_cell = per_cell;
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
        precip_cache_.push_back(std::move(e));
    }
    std::vector<const PrecipCellCache*> parts;
    parts.reserve(cells.size());
    for (const terrain::AnchorCell& c : cells) {
        if (const auto it = cached(c); it != precip_cache_.end()) {
            parts.push_back(&*it);
        }
    }
    std::size_t total = 0;
    for (const PrecipCellCache* e : parts) {
        total += e->data.size();
    }
    godot::PackedFloat32Array buf;
    buf.resize(static_cast<int64_t>(total));
    float* w = buf.ptrw();
    float lo_y = std::numeric_limits<float>::max();
    float hi_y = -std::numeric_limits<float>::max();
    for (const PrecipCellCache* e : parts) {
        std::copy(e->data.begin(), e->data.end(), w);
        w += e->data.size();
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
