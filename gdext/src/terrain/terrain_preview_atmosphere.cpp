// Spec V3D-14 part 1: the sky state and day and night, the scene side. The
// sun, moon and ambient light are set in apply_light (terrain_preview.cpp)
// from sky_state_now(); the fog and the sky's ground in apply_fog; this
// file holds the moon node, the sky material and the status line.

#include <algorithm>
#include <cmath>
#include <string>

#include <godot_cpp/classes/directional_light3d.hpp>
#include <godot_cpp/classes/environment.hpp>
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
#include "terrain/terrain_preview.hpp"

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
        look13_.sky = look13_.time = look13_.moods = look13_.wind = look13_.weather = true;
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
    if (sky_mat_.is_valid()) {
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
    const terrain::SkyUniforms u = terrain::sky_uniforms(st, stars_opt_, clouds_opt_);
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
    sky_mat_->set_shader_parameter("atm_cloud_cover", u.cloud_cover);
    sky_mat_->set_shader_parameter("atm_cloud_threshold", u.cloud_threshold);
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
    s.fog_end_m = static_cast<double>(terrain::FOG8_END);
    return terrain::atmosphere_status_line(s);
}

void TerrainPreview::print_atmosphere_status() {
    const std::string line = atmosphere_status();
    godot::UtilityFunctions::print("TerrainPreview: ", gs(line));
    if (trace_) {
        godot::UtilityFunctions::print("UNMAPPED-VR-TRACE: atmosphere at frame ", static_cast<int64_t>(trace_frame_), ": ", gs(line));  // 10.5
    }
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
    const std::string line = atmosphere_status();
    status_lines_.push_back(gs(line));
    show_status();
    print_atmosphere_status();
}

}  // namespace unmapped
