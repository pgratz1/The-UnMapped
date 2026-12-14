// V3D-14 12.1, part 1: U305 (sun), U306 (time), U307 (light table), U317
// (the left X, as part 1 builds it) and U318 (options and status, part 1's
// items). U308 to U316 belong to parts 2 to 4.

#include <doctest/doctest.h>

#include <cmath>
#include <optional>
#include <string>

#include "terrain/atmosphere.hpp"
#include "terrain/look.hpp"
#include "terrain/perf.hpp"
#include "terrain/rock_relief.hpp"
#include "terrain/vr_move.hpp"

using namespace unmapped::terrain;

namespace {

double angle_diff(double a, double b) {
    double d = std::fmod(a - b + 540.0, 360.0) - 180.0;
    return std::abs(d);
}

double norm(const std::array<double, 3>& v) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

double flat_ground(double, double) { return 0.0; }

VrInput focused() {
    VrInput in;
    in.focused = true;
    in.head.position = {0.0, 1.6, 0.0};
    in.head.forward = {0.0, 0.0, -1.0};
    in.head.up = {0.0, 1.0, 0.0};
    in.hand = in.head;
    return in;
}

}  // namespace

TEST_CASE("U305 sun: noon, afternoon, sunrise and sunset, monotony, symmetry, moon, unit vectors") {
    const SunAngles noon = sun_angles(12 * 60);
    CHECK(angle_diff(noon.azimuth_deg, 180.0) < 1e-9);
    CHECK(std::abs(noon.elevation_deg - (90.0 - 52.0 + 4.5)) < 1e-9);
    const SunAngles aft = sun_angles(13 * 60 + 32);
    CHECK(angle_diff(aft.azimuth_deg, 210.0) < 0.3);
    CHECK(std::abs(aft.elevation_deg - 39.0) < 0.3);
    // As built: the viewer's afternoon is V3D-07's 210/39 exactly.
    CHECK(sun_angles_shown(13 * 60 + 32).azimuth_deg == 210.0);
    CHECK(sun_angles_shown(13 * 60 + 32).elevation_deg == 39.0);
    CHECK(sun_angles_shown(13 * 60 + 31).elevation_deg == sun_angles(13 * 60 + 31).elevation_deg);
    CHECK(std::lround(sunrise_minutes()) == 5 * 60 + 37);
    CHECK(std::lround(sunset_minutes()) == 18 * 60 + 23);
    // The elevation crosses 0 within a minute of sunrise and sunset.
    CHECK(sun_angles(5 * 60 + 36).elevation_deg < 0.5);
    CHECK(sun_angles(5 * 60 + 38).elevation_deg > -0.5);
    for (int t = 1; t <= 720; ++t) {
        REQUIRE(sun_angles(t).elevation_deg > sun_angles(t - 1).elevation_deg);
    }
    for (int t = 721; t < 1440; ++t) {
        REQUIRE(sun_angles(t).elevation_deg < sun_angles(t - 1).elevation_deg);
    }
    for (int k = 1; k < 720; k += 7) {
        const SunAngles m = sun_angles(720 - k);
        const SunAngles a = sun_angles(720 + k);
        CHECK(std::abs(m.elevation_deg - a.elevation_deg) < 1e-9);
        CHECK(angle_diff(m.azimuth_deg, 360.0 - a.azimuth_deg) < 1e-9);
    }
    for (int t = 0; t < 1440; t += 13) {
        const auto s = sun_direction(t);
        const auto m = moon_direction(t);
        CHECK(std::abs(norm(s) - 1.0) < 1e-9);
        CHECK(std::abs(norm(m) - 1.0) < 1e-9);
        CHECK(s[0] == -m[0]);
        CHECK(s[1] == -m[1]);
        CHECK(s[2] == -m[2]);
        // The light travels down while the sun is up.
        CHECK((s[1] < 0.0) == (sun_angles(t).elevation_deg > 0.0));
    }
    // The same frame as V3D-07's sun_direction(azimuth, elevation).
    const auto d7 = unmapped::terrain::sun_direction(210.0f, 39.0f);
    const auto d = light_direction(SunAngles{210.0, 39.0});
    for (int i = 0; i < 3; ++i) {
        CHECK(std::abs(static_cast<double>(d7[static_cast<std::size_t>(i)]) - d[static_cast<std::size_t>(i)]) < 1e-6);
    }
    // Presets as 5.1's table (approximately).
    CHECK(std::abs(sun_angles(6 * 60).elevation_deg - 3.6) < 0.1);
    CHECK(std::abs(sun_angles(9 * 60).elevation_deg - 29.7) < 0.1);
    CHECK(std::abs(sun_angles(18 * 60).elevation_deg - 3.6) < 0.1);
    CHECK(std::abs(sun_angles(18 * 60 + 50).elevation_deg + 4.1) < 0.1);
    CHECK(std::abs(sun_angles(23 * 60).elevation_deg + 32.0) < 0.5);
}

TEST_CASE("U306 time: HH:MM, refusals, presets, next and previous") {
    CHECK(parse_time("00:00") == 0);
    CHECK(parse_time("23:59") == 1439);
    CHECK(parse_time("13:32") == 812);
    for (const char* bad : {"24:00", "12:60", "1:30", "12:3", "ab:cd", "", "12-30", "noonish", "Noon", "12:300"}) {
        CHECK_FALSE(parse_time(bad).has_value());
    }
    CHECK(std::string("--time 25:00") + TIME_REFUSAL ==
          "--time 25:00: HH:MM (00:00 to 23:59) or dawn, morning, noon, afternoon, dusk, twilight, night");
    CHECK(parse_time("dawn") == 360);
    CHECK(parse_time("morning") == 540);
    CHECK(parse_time("noon") == 720);
    CHECK(parse_time("afternoon") == 812);
    CHECK(parse_time("dusk") == 1080);
    CHECK(parse_time("twilight") == 1130);
    CHECK(parse_time("night") == 1380);
    CHECK(TIME_DEFAULT_MINUTES == 812);
    CHECK(time_text(812) == "13:32");
    CHECK(time_text(5) == "00:05");
    CHECK(std::string(time_preset_name(1130)) == "twilight");
    CHECK(time_preset_name(1131) == nullptr);
    // Next in cycle order, wrapping at night to dawn; previous the reverse.
    int t = 360;
    for (const int want : {540, 720, 812, 1080, 1130, 1380, 360}) {
        t = time_step(t, 1);
        CHECK(t == want);
    }
    for (const int want : {1380, 1130, 1080, 812, 720, 540, 360}) {
        t = time_step(t, -1);
        CHECK(t == want);
    }
    // From a non-preset time: the next preset later in the day (and wrap).
    CHECK(time_step(600, 1) == 720);
    CHECK(time_step(1400, 1) == 360);
    CHECK(time_step(100, 1) == 360);
    CHECK(time_step(600, -1) == 540);
    CHECK(time_step(100, -1) == 1380);
}

TEST_CASE("U307 light table: rows, continuity, clamps, the 39 row") {
    for (const LightRow& r : LIGHT_TABLE) {
        const LightRow got = light_at(r.elevation_deg);
        CHECK(got.sun_energy == r.sun_energy);
        CHECK(got.ambient_energy == r.ambient_energy);
        for (std::size_t i = 0; i < 3; ++i) {
            CHECK(got.horizon[i] == r.horizon[i]);
            CHECK(got.zenith[i] == r.zenith[i]);
            CHECK(got.ambient_colour[i] == r.ambient_colour[i]);
        }
    }
    // Continuous: no jump larger than the slope allows over 0.001 degrees.
    for (double e = -20.0; e < 62.0; e += 0.37) {
        const LightRow a = light_at(e);
        const LightRow b = light_at(e + 0.001);
        CHECK(std::abs(a.sun_energy - b.sun_energy) < 1e-3);
        CHECK(std::abs(a.ambient_energy - b.ambient_energy) < 1e-3);
        CHECK(std::abs(a.horizon[0] - b.horizon[0]) < 1e-3);
        CHECK(a.ambient_energy >= AMBIENT_FLOOR);
    }
    CHECK(light_at(-40.0).ambient_energy == LIGHT_TABLE.front().ambient_energy);
    CHECK(light_at(80.0).sun_energy == LIGHT_TABLE.back().sun_energy);
    // The sun is dark below -3 and every value interpolates linearly.
    CHECK(light_at(-5.0).sun_energy == 0.0);
    CHECK(std::abs(light_at(3.0).sun_energy - 0.30) < 1e-12);
    // The 39 row is V3D-07 9.1's light and V3D-08's horizon, to the float.
    const LightRow r39 = light_at(39.0);
    CHECK(static_cast<float>(r39.sun_energy) == SUN7_ENERGY);
    CHECK(static_cast<float>(r39.ambient_energy) == AMBIENT_ENERGY);
    for (std::size_t i = 0; i < 3; ++i) {
        CHECK(static_cast<float>(r39.ambient_colour[i]) == AMBIENT_RGB[i]);
        CHECK(static_cast<float>(r39.horizon[i]) == SKY_HORIZON_RGB[i]);
        CHECK(r39.sun_colour[i] == 1.0);
        CHECK(r39.zenith[i] == PROCEDURAL_SKY_TOP[i]);
    }
    CHECK(sea_light_factor(r39) == 1.0);
    CHECK(sea_light_factor(light_at(-30.0)) < 0.35);
    // The default state is V3D-13's; every other preset is not.
    CHECK(sky_state(812).v3d13_sky);
    CHECK_FALSE(sky_state(720).v3d13_sky);
    const SkyState night = sky_state(1380);
    CHECK(night.stars == 1.0);
    CHECK_FALSE(night.sun_casts);
    CHECK_FALSE(night.sun_visible);
    CHECK(night.moon_visible);
    CHECK(std::abs(night.moon_energy - MOON_ENERGY) < 1e-12);
    CHECK(sky_state(812).stars == 0.0);
    CHECK(sky_state(812).moon_energy == 0.0);
    CHECK(sky_state(1130).moon_visible);  // twilight: the moon rises opposite
    CHECK_FALSE(sky_state(1130).sun_casts);
    CHECK(sky_state(1080).sun_casts);
}

TEST_CASE("U317 VR inputs (part 1): left X steps the time once per press; unfocused ignored; A and B keep their events") {
    VrConfig cfg;
    VrStart st;
    VrState s;
    VrInput in = focused();
    int steps = 0;
    for (const bool x : {false, true, true, true, false, true, false, false, true}) {
        in.x_left = x;
        steps += vr_step(s, in, 0.01, flat_ground, cfg, st).time_step ? 1 : 0;
    }
    CHECK(steps == 3);
    // Unfocused: no step; nor on refocusing with the button still held.
    in.focused = false;
    in.x_left = true;
    CHECK_FALSE(vr_step(s, in, 0.01, flat_ground, cfg, st).time_step);
    in.focused = true;
    in.x_left = false;
    vr_step(s, in, 0.01, flat_ground, cfg, st);
    // X together with A and B: each keeps its own event.
    in.x_left = true;
    in.a = true;
    const VrEvents ev = vr_step(s, in, 0.01, flat_ground, cfg, st);
    CHECK(ev.time_step);
    CHECK(ev.fly_entered);
    in.x_left = false;
    in.a = false;
    vr_step(s, in, 0.01, flat_ground, cfg, st);
    in.b = true;
    const VrEvents eb = vr_step(s, in, 0.01, flat_ground, cfg, st);
    CHECK(eb.back_to_start);
    CHECK_FALSE(eb.time_step);
}

TEST_CASE("U318 options and status (part 1)") {
    const auto all = parse_look_v3d13("all");
    REQUIRE(all.has_value());
    CHECK(all->all());
    const auto two = parse_look_v3d13("sky,time,sky");
    REQUIRE(two.has_value());
    CHECK(two->sky);
    CHECK(two->time);
    CHECK_FALSE(two->moods);
    CHECK_FALSE(two->all());
    for (const char* bad : {"", "trees", "sky,", "sky,,time", "All"}) {
        CHECK_FALSE(parse_look_v3d13(bad).has_value());
    }
    CHECK(std::string("--look-v3d13 x") + LOOK_V3D13_REFUSAL == "--look-v3d13 x: all, or a comma list of sky, time, moods, wind, weather");
    CHECK(std::string("--stars yes") + ON_OFF_REFUSAL == "--stars yes: on or off");
    CHECK(atmosphere_env_off("off"));
    CHECK_FALSE(atmosphere_env_off(""));
    CHECK_FALSE(atmosphere_env_off("on"));
    AtmosphereStatus s;
    CHECK(atmosphere_status_line(s) == "atmosphere: time 13:32 (afternoon, sun 210/39); fog depth to 16000 m");
    s.minutes = 1380;
    CHECK(atmosphere_status_line(s) == "atmosphere: time 23:00 (night, sun 342/-32); fog depth to 16000 m");
    s.minutes = 600;
    s.fog_on = false;
    CHECK(atmosphere_status_line(s).rfind("atmosphere: time 10:00 (sun ", 0) == 0);
    CHECK(atmosphere_status_line(s).find("; fog off") != std::string::npos);
    s.light_v3d06 = true;
    CHECK(atmosphere_status_line(s).find(", light V3D-06 (the time does not move the sun)") != std::string::npos);
    s.look.time = true;
    CHECK(atmosphere_status_line(s) == "atmosphere: time 10:00 as V3D-13 (--look-v3d13 time); fog off");
    s.look = *all;
    CHECK(atmosphere_status_line(s) == "atmosphere: V3D-13 (--look-v3d13 all)");
    // The sky shader: no TIME, no POSITION (W91, R4); the star, moon and
    // cloud code present; Godot's procedural formula kept.
    const std::string code = atmosphere_sky_shader_code();
    CHECK(code.find("TIME") == std::string::npos);
    CHECK(code.find("POSITION") == std::string::npos);
    CHECK(code.find("atm_star_field") != std::string::npos);
    CHECK(code.find("atm_moon") != std::string::npos);
    CHECK(code.find("atm_cloud_cover") != std::string::npos);
    CHECK(code.find("sky = mix(sky, LIGHT0_COLOR * LIGHT0_ENERGY, clamp(pow(1.0 - c2, inv_sun_curve), 0.0, 1.0));") != std::string::npos);
    // The uniforms of a state.
    const SkyUniforms u = sky_uniforms(sky_state(1380), false, true);
    CHECK(u.atm_on);
    CHECK(u.stars == 0.0);  // --stars off
    CHECK(sky_uniforms(sky_state(1380), true, true).stars == 1.0);
    CHECK_FALSE(sky_uniforms(sky_state(812), true, true).atm_on);
    CHECK(sky_uniforms(sky_state(812), true, true).glow == 0.0);
}

TEST_CASE("V3D-14 r5: clouds and the shadow filter") {
    // Clouds: the fair cover by default, none with --clouds off; the
    // threshold falls as the cover grows and hits the measured points.
    const SkyUniforms on = sky_uniforms(sky_state(TIME_DEFAULT_MINUTES), true, true);
    const SkyUniforms off = sky_uniforms(sky_state(TIME_DEFAULT_MINUTES), true, false);
    CHECK(on.cloud_cover == CLOUD_COVER_FAIR);
    CHECK(off.cloud_cover == 0.0);
    CHECK(off.cloud_threshold == 1.0);
    CHECK(cloud_threshold(0.0) == 1.0);
    CHECK(cloud_threshold(0.282) == doctest::Approx(0.58));
    CHECK(cloud_threshold(0.498) == doctest::Approx(0.50));
    CHECK(cloud_threshold(1.0) == doctest::Approx(0.0));
    double last = 2.0;
    for (int c = 0; c <= 100; ++c) {
        const double t = cloud_threshold(c / 100.0);
        CHECK(t < last);
        last = t;
    }
    // Lit warm from the sun at dusk, grey-blue at night, lit from the
    // moon's side when the moon casts; colours in [0, 1].
    const SkyUniforms dusk = sky_uniforms(sky_state(18 * 60), true, true);
    CHECK(dusk.cloud_lit[0] > dusk.cloud_lit[2] + 0.1);
    const SkyUniforms night = sky_uniforms(sky_state(23 * 60), true, true);
    CHECK(night.cloud_lit[2] > night.cloud_lit[0]);
    CHECK(night.cloud_light[0] == doctest::Approx(night.moon_toward[0] / std::hypot(night.moon_toward[0], night.moon_toward[2])));
    for (const SkyUniforms* u : {&on, &dusk, &night}) {
        for (int i = 0; i < 3; ++i) {
            CHECK(u->cloud_lit[static_cast<std::size_t>(i)] >= 0.0);
            CHECK(u->cloud_lit[static_cast<std::size_t>(i)] <= 1.0);
        }
        CHECK(std::hypot(u->cloud_light[0], u->cloud_light[1]) == doctest::Approx(1.0));
    }
    // The clouds are drawn in the view only (not in the radiance pass).
    const std::string code = atmosphere_sky_shader_code();
    CHECK(code.find("vec4 atm_clouds(vec3 d)") != std::string::npos);
    CHECK(code.find("if (!AT_CUBEMAP_PASS && EYEDIR.y > -0.02) {\n\t\t// r5") != std::string::npos);
    // --shadow-filter.
    CHECK(parse_shadow_filter("auto") == ShadowFilter::automatic);
    CHECK(parse_shadow_filter("soft") == ShadowFilter::soft);
    CHECK(parse_shadow_filter("hard") == ShadowFilter::hard);
    CHECK_FALSE(parse_shadow_filter("Hard").has_value());
    CHECK_FALSE(parse_shadow_filter("").has_value());
    CHECK(shadow_filter_hard(ShadowFilter::automatic, true) == std::optional<bool>(true));
    CHECK_FALSE(shadow_filter_hard(ShadowFilter::automatic, false).has_value());
    CHECK(shadow_filter_hard(ShadowFilter::soft, true) == std::optional<bool>(false));
    CHECK(shadow_filter_hard(ShadowFilter::hard, false) == std::optional<bool>(true));
}
