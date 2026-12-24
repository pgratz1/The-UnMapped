// Spec V3D-14 part 1: the sky state and day and night, the scene side. The
// sun, moon and ambient light are set in apply_light (terrain_preview.cpp)
// from sky_state_now(); the fog and the sky's ground in apply_fog; this
// file holds the moon node, the sky material and the status line.

#include <algorithm>
#include <cmath>
#include <string>

#include <godot_cpp/classes/directional_light3d.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/environment.hpp>
#include <godot_cpp/classes/fog_material.hpp>
#include <godot_cpp/classes/fog_volume.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/quad_mesh.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/procedural_sky_material.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/sky.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/world_environment.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/atmosphere.hpp"
#include "terrain/ground.hpp"
#include "terrain/moods.hpp"
#include "terrain/terrain_preview.hpp"
#include "terrain/shadow_fit.hpp"

namespace unmapped {

namespace {

godot::String gs(const std::string& s) { return godot::String::utf8(s.c_str()); }

std::string u8(const godot::String& s) {
    const godot::CharString c = s.utf8();
    return std::string(c.get_data(), static_cast<std::size_t>(c.length()));
}

godot::Color srgb(const terrain::Rgb& c) {
    return godot::Color(static_cast<float>(c[0]), static_cast<float>(c[1]), static_cast<float>(c[2]));
}

godot::Vector3 vec(const std::array<double, 3>& v) {
    return godot::Vector3(static_cast<float>(v[0]), static_cast<float>(v[1]), static_cast<float>(v[2]));
}

// The ProceduralSkyMaterial's parameters as the engine set them, copied to
// the sky shader so V3D-13's state draws the same sky.
constexpr const char* PROCEDURAL_PARAMS[] = {"sky_top_color",     "sky_horizon_color", "inv_sky_curve",  "ground_bottom_color",
                                             "ground_horizon_color", "inv_ground_curve", "sun_angle_max", "inv_sun_curve",
                                             "exposure",          "sky_cover_modulate"};

}  // namespace

terrain::SkyState TerrainPreview::sky_state_now() const {
    return terrain::sky_state(time_moves_sun() ? time_minutes_ : terrain::TIME_DEFAULT_MINUTES);
}

bool TerrainPreview::time_moves_sun() const {
    return !look13_.time && look_.light && look7().light;
}

void TerrainPreview::atmosphere_ready() {
    // R3: UNMAPPED_ATMOSPHERE=off is --look-v3d13 all (launches through
    // vr_view.sh and Steam).
    if (terrain::atmosphere_env_off(u8(godot::OS::get_singleton()->get_environment("UNMAPPED_ATMOSPHERE")))) {
        look13_.sky = look13_.time = look13_.moods = look13_.wind = look13_.mist = look13_.weather = true;
    }
    if (!look13_.time && moon_ == nullptr) {
        // 5.5: the moon, a second directional light; never in the sky
        // shader's light list (the shader draws its disc itself).
        moon_ = memnew(godot::DirectionalLight3D);
        moon_->set_name(MOON_NODE);
        moon_->set_sky_mode(godot::DirectionalLight3D::SKY_MODE_LIGHT_ONLY);
        moon_->set_shadow(false);
        moon_->set_visible(false);
        add_child(moon_);
    }
    auto* env_node = godot::Object::cast_to<godot::WorldEnvironment>(get_node_or_null("WorldEnvironment"));
    const godot::Ref<godot::Environment> env = env_node != nullptr ? env_node->get_environment() : godot::Ref<godot::Environment>();
    if (!env.is_valid() || !env->get_sky().is_valid()) {
        return;
    }
    procedural_sky_ = env->get_sky()->get_material();
    if (!procedural_sky_.is_valid()) {
        return;
    }
    godot::Ref<godot::Shader> shader;
    shader.instantiate();
    shader->set_code(terrain::atmosphere_sky_shader_code());
    sky_mat_.instantiate();
    sky_mat_->set_shader(shader);
    sky_haze_applied_ = terrain::SkyHazeMode::pass;
    sky_haze_apply(sky_haze_mode_);  // V3D-16 r9 (part 3)
    if (sky_haze_mode_ == terrain::SkyHazeMode::sky) {
        godot::UtilityFunctions::print("TerrainPreview: sky haze: ", sky_haze_patched_ ? "sky" : "sky (anchors missing: pass)");
    }
    sky_ground_pushed_ = false;
    far_sea_pushed_ = false;
    godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
    for (const char* name : PROCEDURAL_PARAMS) {
        const godot::Variant v = rs->material_get_param(procedural_sky_->get_rid(), name);
        if (v.get_type() != godot::Variant::NIL) {  // headless (dummy renderer): the shader's defaults
            sky_mat_->set_shader_parameter(name, v);
        }
    }
    // W91: no TIME and no POSITION in the shader, so in the automatic mode
    // the radiance is redrawn only when a uniform or a light changes.
    env->get_sky()->set_process_mode(godot::Sky::PROCESS_MODE_AUTOMATIC);
}

void TerrainPreview::set_sky_ground(const godot::Color& c) {
    // Each change of a sky parameter redraws the sky's radiance: only when it changes.
    if (sky_ground_pushed_ && c == sky_ground_) {
        return;
    }
    sky_ground_pushed_ = true;
    sky_ground_ = c;
    const godot::Ref<godot::ProceduralSkyMaterial> proc = procedural_sky_;
    if (proc.is_valid()) {
        proc->set_ground_bottom_color(c);
        proc->set_ground_horizon_color(c);
    }
    if (sky_mat_.is_valid()) {
        // The value the procedural material's setters pass.
        sky_mat_->set_shader_parameter("ground_bottom_color", c);
        sky_mat_->set_shader_parameter("ground_horizon_color", c);
    }
}

void TerrainPreview::set_sky_far_sea(const godot::Color& sea) {
    far_sea_ = sea;
    const float blend = fog_on() ? 1.0f : 0.0f;
    if (far_sea_pushed_ && sea == far_sea_last_ && blend == far_blend_last_) {
        return;
    }
    if (sky_mat_.is_valid()) {
        far_sea_pushed_ = true;
        far_sea_last_ = sea;
        far_blend_last_ = blend;
        sky_mat_->set_shader_parameter("atm_far_sea", sea);
        sky_mat_->set_shader_parameter("atm_fog_density", terrain::FOG8_DENSITY);
        sky_mat_->set_shader_parameter("atm_horizon_blend", fog_on() ? 1.0f : 0.0f);
    }
}

void TerrainPreview::apply_atmosphere() {
    if (!sky_mat_.is_valid()) {
        return;
    }
    // --look-v3d13 sky: the scene's ProceduralSkyMaterial, as V3D-13.
    auto* env_node = godot::Object::cast_to<godot::WorldEnvironment>(get_node_or_null("WorldEnvironment"));
    const godot::Ref<godot::Environment> env = env_node != nullptr ? env_node->get_environment() : godot::Ref<godot::Environment>();
    if (env.is_valid() && env->get_sky().is_valid()) {
        const godot::Ref<godot::Material> want = look13_.sky ? procedural_sky_ : godot::Ref<godot::Material>(sky_mat_);
        if (env->get_sky()->get_material() != want) {
            env->get_sky()->set_material(want);
        }
    }
    const terrain::SkyState st = sky_state_now();
    terrain::SkyUniforms u = terrain::sky_uniforms(st, stars_opt_, clouds_opt_);
    if (const terrain::WeatherRow* w = weather_now()) {
        terrain::weather_apply_sky(u, *w, clouds_opt_);  // V3D-14 8.2 (r17)
    }
    if (u.atm_on) {
        sky_mat_->set_shader_parameter("sky_top_color", srgb(u.top));
        sky_mat_->set_shader_parameter("sky_horizon_color", srgb(u.horizon));
    } else if (procedural_sky_.is_valid()) {
        const godot::Ref<godot::ProceduralSkyMaterial> proc = procedural_sky_;
        if (proc.is_valid()) {
            sky_mat_->set_shader_parameter("sky_top_color", proc->get_sky_top_color());
            sky_mat_->set_shader_parameter("sky_horizon_color", proc->get_sky_horizon_color());
        }
    }
    sky_mat_->set_shader_parameter("atm_on", u.atm_on);
    sky_mat_->set_shader_parameter("atm_sun_dir", vec(u.sun_toward));
    sky_mat_->set_shader_parameter("atm_sun_color", srgb(u.sun_colour));
    sky_mat_->set_shader_parameter("atm_sun_sky", u.sun_sky);
    sky_mat_->set_shader_parameter("atm_sun_disc", u.sun_disc);
    sky_mat_->set_shader_parameter("atm_sun_radius", terrain::SUN_DISC_RADIUS_DEG * 3.14159265358979323846 / 180.0);
    sky_mat_->set_shader_parameter("atm_glow", u.glow);
    sky_mat_->set_shader_parameter("atm_glow_color", srgb(u.glow_colour));
    sky_mat_->set_shader_parameter("atm_moon_dir", vec(u.moon_toward));
    sky_mat_->set_shader_parameter("atm_moon", u.moon);
    sky_mat_->set_shader_parameter("atm_moon_radius", terrain::MOON_DISC_RADIUS_DEG * 3.14159265358979323846 / 180.0);
    sky_mat_->set_shader_parameter("atm_stars", u.stars);
    // 5.4: a star's point is 0.035 deg (1.4 pixels of the Quest 3 eye); in a
    // flat window whose pixel is larger, at least STAR_MIN_PIXELS, so no
    // star falls between pixels and twinkles.
    double star_r = terrain::STAR_RADIUS_DEG;
    if (!vr_active_ && camera_ != nullptr && get_viewport() != nullptr) {
        const double h = static_cast<double>(get_viewport()->get_visible_rect().size.y);
        if (h > 0.0) {
            star_r = std::max(star_r, terrain::STAR_MIN_PIXELS * static_cast<double>(camera_->get_fov()) / h);
        }
    }
    sky_mat_->set_shader_parameter("atm_star_radius", star_r * 3.14159265358979323846 / 180.0);
    // V3D-14 6.4: the moor's cloud cover (+0.5 at w 1).
    sky_cloud_cover_ = mood_look_now().cloud_cover;
    sky_mat_->set_shader_parameter("atm_cloud_cover", sky_cloud_cover_);
    sky_mat_->set_shader_parameter("atm_cloud_threshold", terrain::cloud_threshold(sky_cloud_cover_));
    sky_mat_->set_shader_parameter("atm_cloud_lit", srgb(u.cloud_lit));
    sky_mat_->set_shader_parameter("atm_cloud_shade", srgb(u.cloud_shade));
    sky_mat_->set_shader_parameter("atm_cloud_haze", srgb(u.cloud_haze));
    sky_mat_->set_shader_parameter("atm_cloud_light", godot::Vector2(static_cast<float>(u.cloud_light[0]), static_cast<float>(u.cloud_light[1])));
    // r4: the far sea under the depth fog, for the sky's lowest degrees
    // (only on the atmosphere's branch: the default sky is V3D-13's).
    set_sky_far_sea(far_sea_);
}

std::string TerrainPreview::atmosphere_status() const {
    terrain::AtmosphereStatus s;
    s.look = look13_;
    s.minutes = time_minutes_;
    s.light_v3d06 = !look13_.time && !(look_.light && look7().light);
    s.fog_on = fog_on();
    s.fog_end_m = mood_look_now().fog_end;
    terrain::MoodStatus ms;
    ms.as_v3d13 = look13_.moods;
    ms.off = !look13_.moods && moods_off_mask() == terrain::MOODS_ALL;
    ms.w = mood_applied_;
    ms.faeries = fairy_.faeries;
    s.moods = terrain::mood_status_text(ms);
    s.wind_mist = wind_mist_status();  // part 3 (r11)
    s.weather = weather_status();      // part 4 (r17)
    return terrain::atmosphere_status_line(s);
}

void TerrainPreview::print_atmosphere_status() {
    const std::string line = atmosphere_status();
    godot::UtilityFunctions::print("TerrainPreview: ", gs(line));
    if (trace_) {
        godot::UtilityFunctions::print("UNMAPPED-VR-TRACE: atmosphere at frame ", static_cast<int64_t>(trace_frame_), ": ", gs(line));  // 10.5
    }
}

void TerrainPreview::shadow_roll_frame() {
    // V3D-14 6.13: Godot snaps the directional shadow's grid along the
    // light's x and y axes from the world origin with a texel size that
    // changes in its last float bits whenever the head moves, so about 10 km
    // out the grid jumps by a random part of a texel every frame. The light
    // is rolled about its own axis so that its y axis (the coarse one) is
    // square to the head's position: along it the grid stays still. The roll
    // is held until the head is SHADOW_ROLL_HOLD_M off that plane.
    godot::DirectionalLight3D* light = sun_ != nullptr && sun_->has_shadow() ? sun_ : moon_ != nullptr && moon_->has_shadow() ? moon_ : nullptr;
    godot::Node3D* view = view_node();
    if (light == nullptr || view == nullptr || !view->is_inside_tree() || !light->is_inside_tree()) {
        return;
    }
    if (!shadow_roll_on_) {
        return;
    }
    const godot::Basis b = light->get_global_transform().basis;
    const godot::Vector3 zc = b.get_column(2).normalized();
    const terrain::LightAxes axes = terrain::light_axes(terrain::Vec3d{-static_cast<double>(zc.x), -static_cast<double>(zc.y), -static_cast<double>(zc.z)});
    const godot::Vector3 h = view->get_global_position();
    const terrain::Vec3d head{static_cast<double>(h.x), static_cast<double>(h.y), static_cast<double>(h.z)};
    const double roll = terrain::shadow_roll_next(axes.x, axes.y, head, shadow_roll_valid_, shadow_roll_);
    if (shadow_roll_valid_ && roll == shadow_roll_) {
        return;
    }
    shadow_roll_valid_ = true;
    shadow_roll_ = roll;
    ++shadow_rolls_;
    const terrain::LightAxes r = terrain::rolled(axes, roll);
    const auto v = [](const terrain::Vec3d& a) {
        return godot::Vector3(static_cast<float>(a[0]), static_cast<float>(a[1]), static_cast<float>(a[2]));
    };
    light->set_basis(godot::Basis(v(r.x), v(r.y), v(r.z)));
}

void TerrainPreview::set_time_minutes(int minutes) {
    time_minutes_ = ((minutes % 1440) + 1440) % 1440;
    apply_light();
    apply_fog();
}

void TerrainPreview::step_time(int dir) {
    if (look13_.time) {
        status_lines_.push_back("time: fixed with --look-v3d13 time");
        show_status();
        godot::UtilityFunctions::print("TerrainPreview: atmosphere: the time is fixed with --look-v3d13 time");
        return;
    }
    set_time_minutes(terrain::time_step(time_minutes_, dir));
    if (godot::Node3D* view = view_node(); view != nullptr && view->is_inside_tree()) {
        precip_update(view->get_global_position(), true);  // the drops' colour follows the light
    }
    const std::string line = atmosphere_status();
    status_lines_.push_back(gs(line));
    show_status();
    print_atmosphere_status();
    trace_state_event("time step");
}

// --- V3D-14 part 2: place moods ------------------------------------------------------------

bool TerrainPreview::moods_wanted() const noexcept {
    return !look13_.moods && (moods_off_opt_ & terrain::MOODS_ALL) != terrain::MOODS_ALL;
}

unsigned TerrainPreview::moods_off_mask() const noexcept {
    if (!moods_wanted() || !moods_key_on_) {
        return terrain::MOODS_ALL;
    }
    return moods_off_opt_ & terrain::MOODS_ALL;
}

float TerrainPreview::sun_energy_base() const {
    // apply_light's choice before the moods (V3D-04, V3D-07, 5.3).
    if (!look_.light) {
        return terrain::V3D03_SUN_ENERGY;
    }
    if (time_moves_sun()) {
        return static_cast<float>(sky_state_now().light.sun_energy);
    }
    return look7().light ? terrain::SUN7_ENERGY : terrain::SUN_ENERGY;
}

terrain::MoodBase TerrainPreview::mood_base_now() const {
    terrain::MoodBase b;
    const terrain::SkyState st = sky_state_now();
    const bool moves = time_moves_sun();
    b.fog_end = static_cast<double>(terrain::FOG8_END);
    b.fog_begin = static_cast<double>(terrain::FOG8_BEGIN);
    if (look13_.sky) {
        b.fog = {static_cast<double>(terrain::SKY_HORIZON_RGB[0]), static_cast<double>(terrain::SKY_HORIZON_RGB[1]), static_cast<double>(terrain::SKY_HORIZON_RGB[2])};
        b.zenith = terrain::PROCEDURAL_SKY_TOP;
    } else {
        b.fog = st.light.horizon;
        b.zenith = st.light.zenith;
    }
    b.light = moves ? terrain::mood_light_level(st.light) : 1.0;
    b.sun_energy = static_cast<double>(sun_energy_base());
    if (moves) {
        b.ambient_energy = st.light.ambient_energy;
        b.ambient_colour = st.light.ambient_colour;
    } else {
        const auto& rgb = look_.light ? terrain::AMBIENT_RGB : terrain::V3D03_AMBIENT_RGB;
        b.ambient_energy = static_cast<double>(look_.light ? terrain::AMBIENT_ENERGY : terrain::V3D03_AMBIENT_ENERGY);
        b.ambient_colour = {static_cast<double>(rgb[0]), static_cast<double>(rgb[1]), static_cast<double>(rgb[2])};
    }
    b.saturation = static_cast<double>(terrain::GRADE_SATURATION);
    b.cloud_cover = clouds_opt_ ? terrain::CLOUD_COVER_FAIR : 0.0;
    if (const terrain::WeatherRow* w = weather_now()) {
        terrain::weather_apply_base(b, *w, clouds_opt_);  // V3D-14 8.2 (r17); --look-v3d13 weather keeps r16's base
    }
    return b;
}

terrain::MoodLook TerrainPreview::mood_look_now() const { return terrain::mood_combine(mood_base_now(), mood_applied_); }

void TerrainPreview::moods_open() {
    mist_close();  // V3D-14 7.5: the window task reads the field
    precip_close();  // V3D-14 r21 8.4: the drops' height map task reads the field
    mood_field_ = terrain::MoodField{};
    mood_cache_.clear();
    mood_w_ = terrain::MoodValues{};
    mood_applied_ = terrain::MoodValues{};
    mood_quarters_ = {};
    fog_cell_x_ = fog_cell_y_ = -1;
    if (!scene_.layout) {
        return;
    }
    mood_field_.n = scene_.layout->n;
    mood_field_.biome = scene_.biome;
    if (world_.is_valid()) {
        for (const worldgen::inspect::BiomeRecord& r : world_->biome_records()) {
            mood_field_.set_biome_key(r.id, r.key);
        }
    }
    if (scene_.corruption) {
        mood_field_.corruption = scene_.corruption_grid.c;  // 0 when key X is off (no grid)
    }
    mood_field_.region = scene_.region;
    mood_field_.set_fairy(fairy_);
    mote_kernels_.clear();  // 6.14: the motes' kernels follow the field
    motes_cell_ = terrain::AnchorCell{-1, -1};
    wind_open();  // V3D-14 part 3: the direction, the mist window due
}

void TerrainPreview::apply_mood_light() {
    // The part of apply_light the moods change: the casting light's energy
    // and the ambient light (6.5); r7: the light's tint and the murky water.
    const terrain::MoodLook ml = mood_look_now();
    water_set_corruption();
    if (sun_ != nullptr && (ml.sun_tint[0] != 1.0 || ml.sun_tint[1] != 1.0 || ml.sun_tint[2] != 1.0 || sun_tinted_)) {
        const terrain::SkyState st = sky_state_now();
        const terrain::Rgb base = time_moves_sun() ? st.light.sun_colour : terrain::Rgb{1.0, 1.0, 1.0};
        sun_->set_color(godot::Color(static_cast<float>(base[0] * ml.sun_tint[0]), static_cast<float>(base[1] * ml.sun_tint[1]),
                                     static_cast<float>(base[2] * ml.sun_tint[2])));
        sun_tinted_ = ml.sun_tint[0] != 1.0 || ml.sun_tint[1] != 1.0 || ml.sun_tint[2] != 1.0;
    }
    if (sun_ != nullptr) {
        sun_->set_param(godot::Light3D::PARAM_ENERGY, static_cast<float>(ml.sun_energy));
    }
    if (moon_ != nullptr) {
        moon_->set_param(godot::Light3D::PARAM_ENERGY, static_cast<float>(sky_state_now().moon_energy * ml.sun_factor * weather_sun_factor()));
    }
    auto* env_node = godot::Object::cast_to<godot::WorldEnvironment>(get_node_or_null("WorldEnvironment"));
    const godot::Ref<godot::Environment> env = env_node != nullptr ? env_node->get_environment() : godot::Ref<godot::Environment>();
    if (env.is_valid()) {
        env->set_ambient_light_color(godot::Color(static_cast<float>(ml.ambient_colour[0]), static_cast<float>(ml.ambient_colour[1]),
                                                  static_cast<float>(ml.ambient_colour[2])));
        env->set_ambient_light_energy(static_cast<float>(ml.ambient_energy + terrain::FLASH_AMBIENT_ADD * flash_));  // 8.5: a flash on top
    }
}

void TerrainPreview::atmosphere_after_jump() {
    // r13 (Paul's tour, 2026-12-17): after a jump the moods, the wind and the
    // mist window are brought to the new place at once (the window built on
    // this thread), so the status line printed with the jump and the first
    // frame there name and draw the new place's mist, not the old one's.
    if (godot::Node3D* view = view_node(); view != nullptr && view->is_inside_tree()) {
        // r19 (8.1): while the weather is auto, the new place's area chooses it.
        if (weather_choose_auto(view->get_global_position())) {
            weather_apply_values();
            apply_light();
            apply_fog();
            precip_quarter_ = -1;
        }
        {
            const SectionTime st("jump mood_update");
            mood_update(view->get_global_position(), true);
        }
        {
            // r22 (C): the new place's mist window on a worker (it was built
            // on this thread: 5 to 8 ms in a jump's frame); until it is in, no
            // mist (the old window does not reach the new place). Scripted
            // runs and checks still build it at once.
            const SectionTime st("jump wind_update");
            wind_update(view->get_global_position(), scripted_ || check_run_ != nullptr);
        }
        {
            const SectionTime st("jump low_fog_update");
            low_fog_update(view->get_global_position(), true);
        }
        precip_update(view->get_global_position(), true);
    }
}

void TerrainPreview::mood_frame() {
    if (godot::Node3D* view = view_node(); view != nullptr && view->is_inside_tree()) {
        {
            const CostSpan cs(this, terrain::Span::moods);  // V3D-16 5.4
            mood_update(view->get_global_position(), false);
        }
        const CostSpan cs(this, terrain::Span::mist);
        wind_update(view->get_global_position());  // V3D-14 part 3: after the moods (the strength reads W')
        low_fog_update(view->get_global_position());
    }
}

void TerrainPreview::mood_update(const godot::Vector3& head, bool force) {
    const unsigned off = moods_off_mask();
    terrain::MoodValues w{};
    if (scene_.layout) {
        mood_ground_ = terrain::ground_top(scene_.field, head.x, head.z);
    }
    if (off != terrain::MOODS_ALL && scene_.layout) {
        const auto x_mm = static_cast<std::int64_t>(std::llround(static_cast<double>(head.x) * 1000.0));
        const auto z_mm = static_cast<std::int64_t>(std::llround(static_cast<double>(head.z) * 1000.0));
        const auto above_mm = static_cast<std::int64_t>(std::llround(static_cast<double>(head.y - mood_ground_) * 1000.0));
        w = terrain::mood_weights(mood_field_, mood_cache_, x_mm, z_mm, above_mm, mood_radius_, off);
        if (fog_mode_ == terrain::FogMode::volumetric) {
            const terrain::MoodCell c = terrain::mood_cell(x_mm + 8000, z_mm + 8000, mood_field_.n);  // the nearest cell
            if (c.i0 != fog_cell_x_ || c.j0 != fog_cell_y_) {
                place_fog_volumes(c.i0, c.j0);
            }
        }
    }
    mood_w_ = w;
    bool zero = true;
    int step = 0;
    bool end_reached = false;
    for (std::size_t m = 0; m < terrain::MOOD_COUNT; ++m) {
        zero = zero && w[m] == 0;
        step = std::max(step, std::abs(w[m] - mood_applied_[m]));
        end_reached = end_reached || ((w[m] == 0 || w[m] == 1000) && w[m] != mood_applied_[m]);
    }
    const bool apply = force || step >= MOOD_APPLY_STEP || (step > 0 && (zero || end_reached));
    if (apply) {
        mood_applied_ = w;
        apply_mood_light();
        apply_fog();
        // The moor's cloud cover: the sky material only when it moved by
        // 0.01 or more (each change redraws the sky's radiance).
        const double cover = mood_look_now().cloud_cover;
        if (sky_mat_.is_valid() && sky_cloud_cover_ >= 0.0 && (std::abs(cover - sky_cloud_cover_) >= 0.01 || (zero && cover != sky_cloud_cover_))) {
            sky_cloud_cover_ = cover;
            sky_mat_->set_shader_parameter("atm_cloud_cover", cover);
            sky_mat_->set_shader_parameter("atm_cloud_threshold", terrain::cloud_threshold(cover));
        }
        // R8, 10.4: the status when a weight crosses a multiple of 0.25.
        bool crossed = false;
        for (std::size_t m = 0; m < terrain::MOOD_COUNT; ++m) {
            const int q = terrain::mood_quarter(w[m]);
            crossed = crossed || q != mood_quarters_[m];
            mood_quarters_[m] = q;
        }
        if (crossed && !force) {
            print_atmosphere_status();
        }
    } else if (w[terrain::mi(terrain::Mood::mist)] > 0 && fog_on()) {
        // 6.6: the mist's level follows the ground under the head.
        const float h = mood_ground_ + static_cast<float>(terrain::MOOD_MIST_HEIGHT_M);
        if (std::abs(h - mood_fog_height_) > 0.05f) {
            auto* env_node = godot::Object::cast_to<godot::WorldEnvironment>(get_node_or_null("WorldEnvironment"));
            if (env_node != nullptr && env_node->get_environment().is_valid()) {
                mood_fog_height_ = h;
                env_node->get_environment()->set_fog_height(h);
            }
        }
    }
}

void TerrainPreview::mood_probe() {
    // Engineer's aids (V3D-14 part 2): UNMAPPED_MOOD_PROBE="x y;x y;..."
    // prints W' at those cells (1.7 m above the drawn ground);
    // UNMAPPED_MOOD_WALK="x0 y0 x1 y1" walks from cell to cell in 0.25 m
    // steps at 1.7 m and prints the largest change of a weight per metre.
    if (!scene_.layout) {
        return;
    }
    godot::OS* os = godot::OS::get_singleton();
    const float origin = scene_.layout->origin;
    const auto at = [this, origin](double x, double y) {
        const auto X = static_cast<float>(static_cast<double>(origin) + 16.0 * x);
        const auto Z = static_cast<float>(static_cast<double>(origin) + 16.0 * y);
        const auto x_mm = static_cast<std::int64_t>(std::llround(static_cast<double>(X) * 1000.0));
        const auto z_mm = static_cast<std::int64_t>(std::llround(static_cast<double>(Z) * 1000.0));
        return terrain::mood_weights(mood_field_, mood_cache_, x_mm, z_mm, 1700, mood_radius_, moods_off_mask());
    };
    const godot::String probe = os->get_environment("UNMAPPED_MOOD_PROBE");
    for (const godot::String& item : probe.split(";", false)) {
        const godot::PackedStringArray xy = item.strip_edges().split(" ", false);
        if (xy.size() == 2) {
            const terrain::MoodValues w = at(xy[0].to_float(), xy[1].to_float());
            terrain::MoodStatus ms;
            ms.w = w;
            ms.faeries = fairy_.faeries;
            godot::UtilityFunctions::print("UNMAPPED-MOOD-PROBE: ", item.strip_edges(), ": ", gs(terrain::mood_status_text(ms)));
        }
    }
    const godot::PackedStringArray walk = os->get_environment("UNMAPPED_MOOD_WALK").split(" ", false);
    if (walk.size() == 4) {
        const double x0 = walk[0].to_float(), y0 = walk[1].to_float(), x1 = walk[2].to_float(), y1 = walk[3].to_float();
        const double len = 16.0 * std::hypot(x1 - x0, y1 - y0);
        const int steps = static_cast<int>(len / 0.25);
        terrain::MoodValues last = at(x0, y0);
        int worst = 0;
        double worst_at = 0.0;
        for (int i = 1; i <= steps; ++i) {
            const double k = static_cast<double>(i) / steps;
            const terrain::MoodValues w = at(x0 + (x1 - x0) * k, y0 + (y1 - y0) * k);
            for (std::size_t m = 0; m < terrain::MOOD_COUNT; ++m) {
                if (std::abs(w[m] - last[m]) > worst) {
                    worst = std::abs(w[m] - last[m]);
                    worst_at = k * len;
                }
            }
            last = w;
        }
        terrain::MoodStatus a;
        a.w = at(x0, y0);
        a.faeries = fairy_.faeries;
        terrain::MoodStatus b = a;
        b.w = at(x1, y1);
        godot::UtilityFunctions::print("UNMAPPED-MOOD-WALK: ", len, " m in 0.25 m steps: largest change ", worst, " per mille per 0.25 m (", worst * 4,
                                       " per metre) at ", worst_at, " m; from ", gs(terrain::mood_status_text(a)), " to ", gs(terrain::mood_status_text(b)));
    }
}

void TerrainPreview::set_moods_off(unsigned off) {
    moods_off_opt_ = off & terrain::MOODS_ALL;
    fog_cell_x_ = fog_cell_y_ = -1;
    if (godot::Node3D* view = view_node(); view != nullptr && view->is_inside_tree()) {
        mood_update(view->get_global_position(), true);
    }
}

void TerrainPreview::toggle_moods() {
    if (!moods_wanted()) {
        status_lines_.push_back(look13_.moods ? "moods: as V3D-13 (--look-v3d13 moods)" : "moods: off (--moods off)");
        show_status();
        return;
    }
    moods_key_on_ = !moods_key_on_;
    mist_dirty_ = true;  // 7.5: the mist's masks follow the moods
    fog_cell_x_ = fog_cell_y_ = -1;
    if (!moods_key_on_) {
        place_fog_volumes(-1, -1);
    }
    if (godot::Node3D* view = view_node(); view != nullptr && view->is_inside_tree()) {
        mood_update(view->get_global_position(), true);
    }
    const std::string line = atmosphere_status();
    status_lines_.push_back(gs(line));
    show_status();
    print_atmosphere_status();
}

void TerrainPreview::place_fog_volumes(int cx, int cy) {
    // 6.7 (--fog-mode volumetric): FogVolume boxes of 64 m over the blocks
    // with K_mist or K_corrupt >= 500 within 400 m of the head; world
    // anchored, children of the preview (never of the camera, R6).
    fog_cell_x_ = cx;
    fog_cell_y_ = cy;
    auto* env_node = godot::Object::cast_to<godot::WorldEnvironment>(get_node_or_null("WorldEnvironment"));
    const godot::Ref<godot::Environment> env = env_node != nullptr ? env_node->get_environment() : godot::Ref<godot::Environment>();
    const bool on = fog_mode_ == terrain::FogMode::volumetric && cx >= 0 && moods_off_mask() != terrain::MOODS_ALL && scene_.layout;
    fog_boxes_.clear();
    if (on) {
        fog_boxes_ = terrain::fog_boxes(mood_field_, cx, cy, mood_radius_, moods_off_mask());
    }
    if (env.is_valid()) {
        env->set_volumetric_fog_enabled(on);
        if (on) {
            env->set_volumetric_fog_length(static_cast<float>(terrain::VOLUME_LENGTH_M));
            env->set_volumetric_fog_density(0.0f);  // only the boxes
            const terrain::MoodLook ml = mood_look_now();
            env->set_volumetric_fog_albedo(godot::Color(static_cast<float>(ml.fog[0]), static_cast<float>(ml.fog[1]), static_cast<float>(ml.fog[2])));
        }
    }
    while (fog_volumes_.size() < fog_boxes_.size()) {
        auto* v = memnew(godot::FogVolume);
        v->set_shape(godot::RenderingServer::FOG_VOLUME_SHAPE_BOX);
        godot::Ref<godot::FogMaterial> m;
        m.instantiate();
        v->set_material(m);
        add_child(v);
        fog_volumes_.push_back(v);
    }
    for (std::size_t i = 0; i < fog_volumes_.size(); ++i) {
        godot::Node3D* node = fog_volumes_[i];
        if (i >= fog_boxes_.size() || !scene_.layout) {
            node->set_visible(false);
            continue;
        }
        const terrain::Layout& layout = *scene_.layout;
        const terrain::FogBox& b = fog_boxes_[i];
        const float side = 16.0f * static_cast<float>(terrain::VOLUME_BLOCK_CELLS);
        const float x0 = layout.origin + 16.0f * static_cast<float>(b.bx * terrain::VOLUME_BLOCK_CELLS) - 8.0f;
        const float z0 = layout.origin + 16.0f * static_cast<float>(b.by * terrain::VOLUME_BLOCK_CELLS) - 8.0f;
        const float X = x0 + 0.5f * side;
        const float Z = z0 + 0.5f * side;
        const float g = terrain::ground_top(scene_.field, X, Z);
        auto* v = godot::Object::cast_to<godot::FogVolume>(node);
        v->set_size(godot::Vector3(side, static_cast<float>(terrain::VOLUME_HEIGHT_M), side));
        v->set_position(godot::Vector3(X, g + 0.5f * static_cast<float>(terrain::VOLUME_HEIGHT_M) - 4.0f, Z));
        const godot::Ref<godot::FogMaterial> m = v->get_material();
        if (m.is_valid()) {
            const int k = std::max(b.k_mist, b.k_corrupt);
            m->set_density(0.04f * static_cast<float>(k) / 1000.0f);
            m->set_edge_fade(0.4f);
        }
        v->set_visible(true);
    }
}

// --- V3D-14 r7 (6.11): low-lying fog, sky haze, murky water ------------------------------------

double TerrainPreview::low_ground_at(float x, float z) {
    // The LOW_GROUND_PERMILLE quantile of the drawn ground at the cell
    // centres within the mood radius of each of the four cells round the
    // head, bilinear between them (continuous as the head moves; kept for 16
    // cells, computed when the head enters a new cell).
    if (!scene_.layout) {
        return 0.0;
    }
    const int n = scene_.layout->n;
    const float origin = scene_.layout->origin;
    const auto x_mm = static_cast<std::int64_t>(std::llround(static_cast<double>(x) * 1000.0));
    const auto z_mm = static_cast<std::int64_t>(std::llround(static_cast<double>(z) * 1000.0));
    const terrain::MoodCell c = terrain::mood_cell(x_mm, z_mm, n);
    const auto level = [&](int cx, int cy) {
        for (const LowGroundCell& e : low_ground_cache_) {
            if (e.x == cx && e.y == cy) {
                return e.level;
            }
        }
        const int r_cells = mood_radius_ / 16;
        std::vector<float> h;
        h.reserve(static_cast<std::size_t>((2 * r_cells + 1) * (2 * r_cells + 1)));
        for (int dy = -r_cells; dy <= r_cells; ++dy) {
            for (int dx = -r_cells; dx <= r_cells; ++dx) {
                const int qx = cx + dx;
                const int qy = cy + dy;
                if (qx < 0 || qy < 0 || qx >= n || qy >= n || 16 * 16 * (dx * dx + dy * dy) >= mood_radius_ * mood_radius_) {
                    continue;
                }
                h.push_back(terrain::ground_top(scene_.field, origin + 16.0f * static_cast<float>(qx), origin + 16.0f * static_cast<float>(qy)));
            }
        }
        const double v = terrain::low_ground_level(std::move(h));
        if (low_ground_cache_.size() >= 16) {
            low_ground_cache_.erase(low_ground_cache_.begin());
        }
        low_ground_cache_.push_back(LowGroundCell{cx, cy, v});
        return v;
    };
    const double fx = static_cast<double>(c.fx) / 16000.0;
    const double fz = static_cast<double>(c.fz) / 16000.0;
    const double a = level(c.i0, c.j0) * (1.0 - fx) + level(c.i0 + 1, c.j0) * fx;
    const double b = level(c.i0, c.j0 + 1) * (1.0 - fx) + level(c.i0 + 1, c.j0 + 1) * fx;
    return a * (1.0 - fz) + b * fz;
}

bool TerrainPreview::low_fog_visible() const { return (low_fog_ != nullptr && low_fog_->is_visible()) || low_fog_lite_visible(); }

std::string TerrainPreview::low_fog_code() const {
    std::string code = terrain::low_fog_mist_shader_code(mist_built());  // 7.5: the march, or part 2's text
    if (mist_built() && !godot::OS::get_singleton()->get_environment("UNMAPPED_MIST_DEBUG").is_empty()) {
        // Engineer's aid (tuning): the mist's optical depth as grey, opaque.
        const std::size_t at = code.find("\tALPHA = min(a, max_alpha);");
        if (at != std::string::npos) {
            const std::string mode(godot::OS::get_singleton()->get_environment("UNMAPPED_MIST_DEBUG").utf8().get_data());
            if (mode == "n") {  // the noise and the place weight at the hit point
                code.replace(at, 28,
                             "\tvec3 hp = eye + dir * min(dist, 200.0);\n\tvec2 hq = hp.xz - mist_off;\n"
                             "\tvec4 hc = textureLod(mist_tex, (hp.xz - mist_rect.xy) * mist_rect.z, 0.0);\n"
                             "\tALBEDO = vec3(textureLod(mist_noise, hq / (mist_scale.x * 64.0), 0.0).r, max(max(hc.r * mist_time.x, hc.g * mist_time.y), hc.b * mist_time.z), 0.0);\n\tALPHA = 1.0;");
            } else {
                code.replace(at, 28, "\tALBEDO = vec3(mist_on ? 1.0 - exp(-mist_tau(eye, dir, dist)) : 0.0, tl > 0.0 ? 0.3 : 0.0, 0.0);\n\tALPHA = 1.0;");
            }
        }
    }
    return code;
}

void TerrainPreview::low_fog_make() {
    // V3D-14 r22 (C): made when the world opens (weather_open) and drawn as
    // a no-op (density, haze and mist off) for its first frames, so the first
    // place that wants low fog or mist (a tour jump) neither compiles the
    // shader on this thread (16 ms) nor builds its pipeline.
    if (low_fog_ != nullptr) {
        return;
    }
    godot::Ref<godot::Shader> shader;
    shader.instantiate();
    bool full_ok = false;
    const std::string code = low_fog_pass_code(low_fog_code(), full_ok);
    shader->set_code(godot::String::utf8(code.c_str(), static_cast<int64_t>(code.size())));
    low_fog_mat_.instantiate();
    low_fog_mat_->set_shader(shader);
    low_fog_mat_->set_render_priority(126);  // after every other transparent surface but the fairy motes (6.14), which fog themselves
    godot::Ref<godot::QuadMesh> quad;
    quad.instantiate();
    quad->set_size(godot::Vector2(2.0f, 2.0f));
    const auto node = [this, &quad](const char* name, const godot::Ref<godot::ShaderMaterial>& mat) {
        auto* n = memnew(godot::MeshInstance3D);
        n->set_name(name);
        n->set_mesh(quad);
        n->set_material_override(mat);
        n->set_cast_shadows_setting(godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
        n->set_custom_aabb(godot::AABB(godot::Vector3(-1.0e6f, -1.0e5f, -1.0e6f), godot::Vector3(2.0e6f, 2.0e5f, 2.0e6f)));
        add_child(n);
        return n;
    };
    low_fog_ = node("LowFog", low_fog_mat_);
    sky_haze_pass_patched_ = full_ok;
    if (low_fog_lite_allowed()) {
        // V3D-16 r10 (part 4): the same pass without the march, made now so that
        // it warms with the full one (weather_open) and a switch compiles nothing.
        bool lite_ok = false;
        const std::string lite = low_fog_pass_code(terrain::low_fog_shader_code(), lite_ok);
        godot::Ref<godot::Shader> ls;
        ls.instantiate();
        ls->set_code(godot::String::utf8(lite.c_str(), static_cast<int64_t>(lite.size())));
        low_fog_lite_mat_.instantiate();
        low_fog_lite_mat_->set_shader(ls);
        low_fog_lite_mat_->set_render_priority(126);
        low_fog_lite_ = node("LowFogLite", low_fog_lite_mat_);
        low_fog_lite_->set_visible(false);
        sky_haze_pass_patched_ = full_ok && lite_ok;
    }
}

std::string TerrainPreview::low_fog_pass_code(std::string code, bool& patched) const {
    // r9: in sky mode the pass's alpha times pass_fade.
    patched = false;
    if (sky_haze_applied_ == terrain::SkyHazeMode::sky) {
        terrain::ShaderPatch pp = terrain::patch_sky_haze_pass(std::move(code));
        patched = pp.ok;
        return std::move(pp.code);
    }
    return code;
}

bool TerrainPreview::low_fog_lite_allowed() const {
    // r10: with the march built, the option on (or flipped by the attribution),
    // and none of the engineer's aids that change the march's text or reach.
    godot::OS* os = godot::OS::get_singleton();
    return mist_built() && (low_fog_lite_opt_ == terrain::LowFogLite::on || attrib_low_fog_lite_) &&
           os->get_environment("UNMAPPED_MIST_DEBUG").is_empty() && os->get_environment("UNMAPPED_MIST").is_empty();
}

void TerrainPreview::sky_haze_apply(terrain::SkyHazeMode mode) {
    // V3D-16 r9 (part 3): the sky shader with or without the haze, and the
    // low-fog pass with or without pass_fade (each set only on a change).
    if (mode == sky_haze_applied_ && (sky_haze_patched_ || mode == terrain::SkyHazeMode::pass)) {
        return;
    }
    sky_haze_applied_ = mode;
    if (sky_mat_.is_valid() && sky_mat_->get_shader().is_valid()) {
        sky_haze_patched_ = false;
        if (mode == terrain::SkyHazeMode::sky) {
            const terrain::ShaderPatch sp = terrain::patch_sky_haze_sky(terrain::atmosphere_sky_shader_code());
            sky_haze_patched_ = sp.ok;
            sky_mat_->get_shader()->set_code(godot::String::utf8(sp.code.c_str(), static_cast<int64_t>(sp.code.size())));
        } else {
            sky_mat_->get_shader()->set_code(terrain::atmosphere_sky_shader_code());
        }
    }
    if (low_fog_mat_.is_valid() && low_fog_mat_->get_shader().is_valid()) {
        bool full_ok = false;
        const std::string code = low_fog_pass_code(low_fog_code(), full_ok);
        low_fog_mat_->get_shader()->set_code(godot::String::utf8(code.c_str(), static_cast<int64_t>(code.size())));
        sky_haze_pass_patched_ = full_ok;
        if (low_fog_lite_mat_.is_valid() && low_fog_lite_mat_->get_shader().is_valid()) {
            bool lite_ok = false;
            const std::string lite = low_fog_pass_code(terrain::low_fog_shader_code(), lite_ok);
            low_fog_lite_mat_->get_shader()->set_code(godot::String::utf8(lite.c_str(), static_cast<int64_t>(lite.size())));
            sky_haze_pass_patched_ = full_ok && lite_ok;
        }
    }
}

void TerrainPreview::low_fog_update(const godot::Vector3& head, bool jump) {
    // The pass is drawn only while a mood asks for low fog or sky haze, so
    // with every weight 0 (and with --moods off) nothing changes.
    // V3D-14 7.5 (r11): also while the low mist is near the head (mist_near).
    const terrain::MoodLook ml = mood_look_now();
    const bool mist_wants = mist_on() && mist_near_ > 0 && mist_window_.valid();
    // V3D-16 r9 (part 3): with --sky-haze sky the sky shader draws the haze
    // (the global, linear colour and strength), so the pass is wanted only
    // for the layer's density or the mist, and fades in when it comes back.
    const bool in_sky = sky_haze_in_sky();
    if (in_sky) {
        const bool haze_on = fog_on() && scene_.layout && ml.sky_haze > 0.0;
        const godot::Color lin = godot::Color(static_cast<float>(ml.fog[0]), static_cast<float>(ml.fog[1]), static_cast<float>(ml.fog[2])).srgb_to_linear();
        const godot::Color g(lin.r, lin.g, lin.b, haze_on ? static_cast<float>(ml.sky_haze) : 0.0f);
        if (g != sky_haze_global_) {
            sky_haze_global_ = g;
            godot::RenderingServer::get_singleton()->global_shader_parameter_set(terrain::SKY_HAZE_GLOBAL, godot::Vector4(g.r, g.g, g.b, g.a));
        }
    }
    const bool want = fog_on() && (ml.low_fog > 0.0 || (!in_sky && ml.sky_haze > 0.0) || mist_wants) && scene_.layout;
    if (in_sky) {
        sky_haze_fade_ = jump ? (want ? 1.0 : 0.0) : terrain::sky_haze_fade_step(sky_haze_fade_, get_process_delta_time(), want);
    }
    const bool warming = low_fog_warm_frames_ > 0;
    if (!want) {
        if (low_fog_ != nullptr && low_fog_->is_visible() && !warming) {
            low_fog_->set_visible(false);
        }
        if (low_fog_lite_ != nullptr && low_fog_lite_->is_visible() && !warming) {
            low_fog_lite_->set_visible(false);
        }
        low_fog_lite_last_ = -1;
        return;
    }
    low_fog_make();
    low_fog_top_ = low_ground_at(head.x, head.z) + terrain::LOW_FOG_TOP_M;
    // V3D-16 r10 (part 4): the lite material (no march) while the march would
    // add nothing: its mist_on false (as mist_set_uniforms sets it), or no mist
    // within its reach of the head. Decided with this frame's window and
    // factors, which the march reads too, so either material gives this frame's pixels.
    bool lite = false;
    if (low_fog_lite_ != nullptr) {
        const bool march_on = mist_on() && fog_on() && mist_window_.valid() && mist_tex_.is_valid();
        lite = terrain::low_fog_lite_drawn(low_fog_lite_applied_, mist_built(), march_on, !march_on || mist_clear_now(head));
    }
    const auto set_common = [&](const godot::Ref<godot::ShaderMaterial>& m, bool noop) {
        m->set_shader_parameter("fog_colour", godot::Color(static_cast<float>(ml.fog[0]), static_cast<float>(ml.fog[1]), static_cast<float>(ml.fog[2])));
        m->set_shader_parameter("density", static_cast<float>(ml.low_fog));
        m->set_shader_parameter("top", static_cast<float>(low_fog_top_));
        m->set_shader_parameter("falloff", static_cast<float>(terrain::LOW_FOG_FALLOFF_M));
        m->set_shader_parameter("clear_near", static_cast<float>(terrain::LOW_FOG_CLEAR_M));
        m->set_shader_parameter("ramp", static_cast<float>(terrain::LOW_FOG_RAMP_M));
        // A material drawn only to warm (r22 (C)) blends with alpha 0: the pixels unchanged.
        m->set_shader_parameter("max_alpha", noop ? 0.0f : static_cast<float>(terrain::LOW_FOG_MAX_ALPHA));
        m->set_shader_parameter("sky_haze", in_sky ? 0.0f : static_cast<float>(ml.sky_haze));
        if (sky_haze_pass_patched_) {
            m->set_shader_parameter("pass_fade", in_sky ? static_cast<float>(sky_haze_fade_) : 1.0f);
        }
        m->set_shader_parameter("sky_haze_top", static_cast<float>(terrain::SKY_HAZE_TOP));
        m->set_shader_parameter("horizon_dip", static_cast<float>(terrain::LOW_FOG_HORIZON_DIP));
        m->set_shader_parameter("horizon_span", static_cast<float>(terrain::LOW_FOG_HORIZON_SPAN));
    };
    set_common(low_fog_mat_, lite && warming);
    if (low_fog_lite_mat_.is_valid()) {
        set_common(low_fog_lite_mat_, !lite && warming);
    }
    mist_set_uniforms();  // also while the lite one is drawn: the mist's drift is summed every frame
    godot::MeshInstance3D* show = lite ? low_fog_lite_ : low_fog_;
    godot::MeshInstance3D* other = lite ? low_fog_ : low_fog_lite_;
    if (!show->is_visible()) {
        show->set_visible(true);
    }
    if (other != nullptr && other->is_visible() && !warming) {
        other->set_visible(false);
    }
    const int now = lite ? 1 : 0;
    if (now != low_fog_lite_last_) {
        low_fog_switches_ += low_fog_lite_last_ >= 0 ? 1 : 0;
        // Engineer's aid: UNMAPPED_LOW_FOG_LOG=1 prints the material drawn at each change.
        if (!godot::OS::get_singleton()->get_environment("UNMAPPED_LOW_FOG_LOG").is_empty()) {
            godot::UtilityFunctions::print("TerrainPreview: low fog: ", lite ? "lite" : "full", " at frame ",
                                           static_cast<int64_t>(godot::Engine::get_singleton()->get_frames_drawn()));
        }
    }
    low_fog_lite_last_ = now;
}

void TerrainPreview::water_set_corruption() {
    // Water under corruption is murky and dull (6.11): the corruption grid
    // as a texture over the map, read by the water shader while the corrupt
    // mood is on (else the water is as before, to the byte).
    if (!water_mat_.is_valid()) {
        return;
    }
    const bool on = scene_.corruption && scene_.layout && !scene_.corruption_grid.c.empty() &&
                    (moods_off_mask() & (1u << terrain::mi(terrain::Mood::corrupt))) == 0;
    if (on && murk_tex_.is_null()) {
        const int n = scene_.corruption_grid.n;
        godot::PackedByteArray bytes;
        bytes.resize(static_cast<int64_t>(n) * n);
        std::uint8_t* w = bytes.ptrw();
        for (std::size_t i = 0; i < scene_.corruption_grid.c.size(); ++i) {
            const int c = std::min<int>(scene_.corruption_grid.c[i], 1000);
            w[i] = static_cast<std::uint8_t>((c * 255 + 500) / 1000);
        }
        murk_tex_ = godot::ImageTexture::create_from_image(godot::Image::create_from_data(n, n, false, godot::Image::FORMAT_R8, bytes));
        const float side = 16.0f * static_cast<float>(n);
        water_mat_->set_shader_parameter("murk_tex", murk_tex_);
        water_mat_->set_shader_parameter("murk_rect", godot::Vector4(scene_.layout->origin - 8.0f, scene_.layout->origin - 8.0f, 1.0f / side, 1.0f / side));
    }
    const int want = on ? 1 : 0;
    if (want != murk_on_set_) {
        murk_on_set_ = want;
        water_mat_->set_shader_parameter("murk_on", on);
    }
}

}  // namespace unmapped
