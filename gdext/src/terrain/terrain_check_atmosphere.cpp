// V3D-14 12.2, part 1: T179, T180, T181 and T195 of the terrain check (an
// atmosphere run: --time or --look-v3d13 given). T182 and T183 measure
// pictures and are the engineer's Xvfb runs (the check runs headless, with
// no renderer); T193 and T194 are processes of their own in
// gdext/cmake/terrain_check.cmake.

#include <cmath>
#include <string>

#include <godot_cpp/classes/directional_light3d.hpp>
#include <godot_cpp/classes/environment.hpp>
#include <godot_cpp/classes/procedural_sky_material.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/sky.hpp>
#include <godot_cpp/classes/world_environment.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include "terrain/atmosphere.hpp"
#include "terrain/look.hpp"
#include "terrain/terrain_check_internal.hpp"
#include "terrain/terrain_preview.hpp"

namespace unmapped {

namespace {

godot::String num(double v) { return godot::String::num(v, 6); }

godot::Environment* environment(TerrainPreview& preview) {
    auto* node = godot::Object::cast_to<godot::WorldEnvironment>(preview.get_node_or_null("WorldEnvironment"));
    return node != nullptr && node->get_environment().is_valid() ? node->get_environment().ptr() : nullptr;
}

// The light's travel direction (its -Z axis).
godot::Vector3 travel(const godot::DirectionalLight3D* l) { return -l->get_global_transform().basis.get_column(2).normalized(); }

bool near3(const godot::Vector3& a, const std::array<double, 3>& b, double tol) {
    return std::abs(static_cast<double>(a.x) - b[0]) <= tol && std::abs(static_cast<double>(a.y) - b[1]) <= tol &&
           std::abs(static_cast<double>(a.z) - b[2]) <= tol;
}

bool near_colour(const godot::Color& c, const terrain::Rgb& b, double tol) {
    return std::abs(static_cast<double>(c.r) - b[0]) <= tol && std::abs(static_cast<double>(c.g) - b[1]) <= tol &&
           std::abs(static_cast<double>(c.b) - b[2]) <= tol;
}

bool near_colour(const godot::Color& a, const godot::Color& b, double tol) {
    return std::abs(static_cast<double>(a.r - b.r)) <= tol && std::abs(static_cast<double>(a.g - b.g)) <= tol &&
           std::abs(static_cast<double>(a.b - b.b)) <= tol;
}

double param_f(const godot::Ref<godot::ShaderMaterial>& m, const char* name) {
    return static_cast<double>(m->get_shader_parameter(name));
}

// The number of visible directional lights casting shadows.
int casting_lights(TerrainPreview& preview) {
    int n = 0;
    for (int64_t i = 0; i < preview.get_child_count(); ++i) {
        const auto* l = godot::Object::cast_to<godot::DirectionalLight3D>(preview.get_child(static_cast<int32_t>(i)));
        if (l != nullptr && l->is_visible() && l->has_shadow()) {
            ++n;
        }
    }
    return n;
}

// A token TIME in shader text (not part of a longer identifier).
bool has_time_token(const std::string& code) {
    for (std::size_t at = code.find("TIME"); at != std::string::npos; at = code.find("TIME", at + 1)) {
        const auto ident = [](char ch) { return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_'; };
        const bool before = at > 0 && ident(code[at - 1]);
        const bool after = at + 4 < code.size() && ident(code[at + 4]);
        if (!before && !after) {
            return true;
        }
    }
    return false;
}

void check_v3d13(TerrainPreview& preview, TerrainChecker& c) {
    // T179: --look-v3d13 all draws V3D-13 r21's environment, sun, sky and fog.
    godot::Environment* env = environment(preview);
    godot::DirectionalLight3D* sun = preview.sun_light();
    if (env == nullptr || sun == nullptr) {
        c.check(false, "T179 no environment or sun");
        return;
    }
    const auto d7 = terrain::sun_direction(terrain::SUN_AZIMUTH_DEG, terrain::SUN7_ELEVATION_DEG);
    const godot::Vector3 t = travel(sun);
    const bool sun_ok = near3(t, {d7[0], d7[1], d7[2]}, 1e-5) && std::abs(sun->get_param(godot::Light3D::PARAM_ENERGY) - terrain::SUN7_ENERGY) < 1e-6f &&
                        sun->is_visible() && near_colour(sun->get_color(), terrain::Rgb{1.0, 1.0, 1.0}, 0.0);
    c.check(sun_ok, "T179 sun 210/39 at energy " + num(static_cast<double>(sun->get_param(godot::Light3D::PARAM_ENERGY))) + ", white");
    const godot::Ref<godot::ProceduralSkyMaterial> proc = env->get_sky().is_valid() ? godot::Ref<godot::ProceduralSkyMaterial>(env->get_sky()->get_material())
                                                                                     : godot::Ref<godot::ProceduralSkyMaterial>();
    c.check(proc.is_valid(), "T179 the sky is the scene's ProceduralSkyMaterial");
    const godot::Color hz(terrain::SKY_HORIZON_RGB[0], terrain::SKY_HORIZON_RGB[1], terrain::SKY_HORIZON_RGB[2]);
    const bool fog_ok = env->get_fog_light_color() == hz && env->get_fog_depth_end() == terrain::FOG8_END &&
                        env->get_fog_depth_begin() == terrain::FOG8_BEGIN && env->get_fog_density() == terrain::FOG8_DENSITY;
    c.check(!preview.fog_on() || fog_ok, "T179 fog: V3D-08's colour, begin, end and density");
    const bool amb_ok = std::abs(env->get_ambient_light_energy() - terrain::AMBIENT_ENERGY) < 1e-6f &&
                        near_colour(env->get_ambient_light_color(), terrain::Rgb{terrain::AMBIENT_RGB[0], terrain::AMBIENT_RGB[1], terrain::AMBIENT_RGB[2]}, 1e-6);
    c.check(amb_ok, "T179 ambient 0.8 in V3D-07's colour");
    c.check(preview.get_node_or_null(godot::NodePath(TerrainPreview::MOON_NODE)) == nullptr, "T179 no Moon light");
    c.check(preview.atmosphere_status() == "atmosphere: V3D-13 (--look-v3d13 all)",
            "T179 status: " + godot::String::utf8(preview.atmosphere_status().c_str()));
}

}  // namespace

bool atmosphere_run(const TerrainPreview& preview) { return preview.option_given("--time") || preview.look_v3d13().any(); }

void run_atmosphere_checks(TerrainPreview& preview, TerrainChecker& c) {
    if (preview.look_v3d13().all()) {
        check_v3d13(preview, c);
        return;
    }
    godot::Environment* env = environment(preview);
    godot::DirectionalLight3D* sun = preview.sun_light();
    godot::DirectionalLight3D* moon = preview.moon_light();
    const godot::Ref<godot::ShaderMaterial> mat = preview.atmosphere_sky_material();
    if (env == nullptr || sun == nullptr || moon == nullptr || !mat.is_valid() || !preview.time_moves_sun()) {
        c.check(false, "T180 no environment, sun, moon or sky material, or the time does not move the sun");
        return;
    }
    // T181: the sky shader's code.
    const godot::Ref<godot::Shader> shader = mat->get_shader();
    const godot::String code_g = shader.is_valid() ? shader->get_code() : godot::String();
    const std::string code(code_g.utf8().get_data());
    c.check(env->get_sky().is_valid() && env->get_sky()->get_material() == godot::Ref<godot::Material>(mat) &&
                code.find("atm_star_field") != std::string::npos && code.find("atm_moon") != std::string::npos &&
                code.find("atm_cloud_cover") != std::string::npos && !has_time_token(code) && code.find("POSITION") == std::string::npos,
            "T181 the sky shader holds the star, moon and cloud code, no TIME and no POSITION");
    const int saved = preview.time_minutes();
    int bad180 = 0;
    int bad181 = 0;
    int bad195 = 0;
    godot::String first;
    const auto fail = [&first](int& count, const godot::String& what) {
        if (count++ == 0 && first.is_empty()) {
            first = what;
        }
    };
    for (const terrain::TimePreset& p : terrain::TIME_PRESETS) {
        preview.set_time_minutes(p.minutes);
        const terrain::SkyState st = terrain::sky_state(p.minutes);
        const godot::String at = godot::String(p.name) + ": ";
        // T180: the sun's direction, energy and colour; the moon opposite;
        // exactly one light casting; unmapped_sun_toward toward it.
        const auto dir = terrain::light_direction(terrain::sun_angles_shown(p.minutes));
        if (!near3(travel(sun), dir, 1e-5)) {
            fail(bad180, at + godot::String("sun direction"));
        }
        if (p.minutes != terrain::TIME_DEFAULT_MINUTES && !near3(travel(sun), terrain::sun_direction(p.minutes), 1e-5)) {
            fail(bad180, at + godot::String("sun direction against sun_direction(t)"));
        }
        if (std::abs(static_cast<double>(sun->get_param(godot::Light3D::PARAM_ENERGY)) - st.light.sun_energy) > 1e-6 ||
            !near_colour(sun->get_color(), st.light.sun_colour, 1e-6) || sun->is_visible() != st.sun_visible) {
            fail(bad180, at + godot::String("sun energy, colour or visibility"));
        }
        if (!near3(travel(moon), {-dir[0], -dir[1], -dir[2]}, 1e-5) || moon->is_visible() != st.moon_visible ||
            std::abs(static_cast<double>(moon->get_param(godot::Light3D::PARAM_ENERGY)) - st.moon_energy) > 1e-6) {
            fail(bad180, at + godot::String("moon direction, energy or visibility"));
        }
        const bool shadows = sun->has_shadow() || moon->has_shadow();
        if (shadows && (casting_lights(preview) != 1 || sun->has_shadow() != st.sun_casts || moon->has_shadow() == st.sun_casts)) {
            fail(bad180, at + godot::String("not exactly one casting light, or the wrong one"));
        }
        const godot::Variant tv = godot::RenderingServer::get_singleton()->global_shader_parameter_get(TerrainPreview::SUN_TOWARD_GLOBAL);
        if (tv.get_type() == godot::Variant::VECTOR3) {
            const godot::Vector3 toward = tv;
            const godot::Vector3 want = st.sun_casts ? -travel(sun) : -travel(moon);
            if (toward.distance_to(want) > 1e-5f) {
                fail(bad180, at + godot::String("unmapped_sun_toward"));
            }
        }
        if (env->get_ambient_light_energy() < static_cast<float>(terrain::AMBIENT_FLOOR) - 1e-6f ||
            std::abs(static_cast<double>(env->get_ambient_light_energy()) - st.light.ambient_energy) > 1e-6 ||
            !near_colour(env->get_ambient_light_color(), st.light.ambient_colour, 1e-6)) {
            fail(bad180, at + godot::String("ambient"));
        }
        // T181: the sky material's parameters equal the core's.
        const terrain::SkyUniforms u = terrain::sky_uniforms(st, true, true);
        const godot::Vector3 sd = mat->get_shader_parameter("atm_sun_dir");
        const godot::Vector3 md = mat->get_shader_parameter("atm_moon_dir");
        if (static_cast<bool>(mat->get_shader_parameter("atm_on")) != u.atm_on || !near3(sd, u.sun_toward, 1e-6) || !near3(md, u.moon_toward, 1e-6) ||
            std::abs(param_f(mat, "atm_stars") - u.stars) > 1e-6 || std::abs(param_f(mat, "atm_moon") - u.moon) > 1e-6 ||
            std::abs(param_f(mat, "atm_glow") - u.glow) > 1e-6 || std::abs(param_f(mat, "atm_sun_disc") - u.sun_disc) > 1e-6 ||
            std::abs(param_f(mat, "atm_sun_sky") - u.sun_sky) > 1e-6 || std::abs(param_f(mat, "atm_cloud_cover") - u.cloud_cover) > 1e-6) {
            fail(bad181, at + godot::String("sky uniforms"));
        }
        if (u.atm_on && (!near_colour(mat->get_shader_parameter("sky_top_color"), u.top, 1e-6) ||
                         !near_colour(mat->get_shader_parameter("sky_horizon_color"), u.horizon, 1e-6))) {
            fail(bad181, at + godot::String("zenith or horizon colour"));
        }
        // T195: the sky's ground colour is the sea (as lit) mixed toward the
        // fog colour by FOG8_DENSITY, and the fog's colour is the horizon.
        if (preview.fog_on()) {
            const godot::Color horizon(static_cast<float>(st.light.horizon[0]), static_cast<float>(st.light.horizon[1]),
                                       static_cast<float>(st.light.horizon[2]));
            const godot::Color sea_rgb = [&preview]() {
                const std::uint32_t rgb = preview.scene().sea_rgb;
                return godot::Color(static_cast<float>((rgb >> 16) & 0xFF) / 255.0f, static_cast<float>((rgb >> 8) & 0xFF) / 255.0f,
                                    static_cast<float>(rgb & 0xFF) / 255.0f);
            }();
            const auto k = static_cast<float>(terrain::sea_light_factor(st.light));
            const godot::Color sea = k < 1.0f ? godot::Color(sea_rgb.r * k, sea_rgb.g * k, sea_rgb.b * k) : sea_rgb;
            const godot::Color want = sea.lerp(horizon, terrain::FOG8_DENSITY);
            const godot::Color ground = mat->get_shader_parameter("ground_horizon_color");
            const godot::Color bottom = mat->get_shader_parameter("ground_bottom_color");
            if (!near_colour(env->get_fog_light_color(), horizon, 1e-6) || !near_colour(ground, want, 1e-5) || !near_colour(bottom, want, 1e-5)) {
                fail(bad195, at + godot::String("ground ") + godot::String(godot::Variant(ground)) + " against " + godot::String(godot::Variant(want)));
            }
        }
    }
    c.check(bad180 == 0, "T180 sun, moon, one casting light, unmapped_sun_toward and ambient at each of the 7 presets" +
                             (first.is_empty() ? godot::String() : " (first: " + first + ")"));
    c.check(bad181 == 0, "T181 the sky material's parameters equal the core's at each preset");
    c.check(bad195 == 0, "T195 the sky's ground is the sea mixed toward the fog colour at each preset (fog " +
                             godot::String(preview.fog_on() ? "on" : "off") + ")");
    preview.set_time_minutes(saved);
    const std::string status = preview.atmosphere_status();
    const std::string want = "atmosphere: time " + terrain::time_text(saved);
    c.check(status.rfind(want, 0) == 0, "T180 status: " + godot::String::utf8(status.c_str()));
}

}  // namespace unmapped
