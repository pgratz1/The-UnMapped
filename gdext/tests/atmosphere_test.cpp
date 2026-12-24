// V3D-14 12.1, part 1: U305 (sun), U306 (time), U307 (light table), U317
// (the left X, as part 1 builds it) and U318 (options and status, part 1's
// items); part 2: U308 (indicators), U309 (kernel and weight), U310 (fairy
// stand-in), U311 (combination) and U318's mood options and status. U312 to
// U316 belong to parts 3 and 4.

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>

#include "terrain/atmosphere.hpp"
#include "terrain/look.hpp"
#include "terrain/corruption.hpp"
#include "terrain/moods.hpp"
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
    CHECK(std::string("--look-v3d13 x") + LOOK_V3D13_REFUSAL == "--look-v3d13 x: all, or a comma list of sky, time, moods, wind, mist, weather");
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
    CHECK(cloud_threshold(0.282) == doctest::Approx(0.5685));
    CHECK(cloud_threshold(0.498) == doctest::Approx(0.5000));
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
    CHECK_FALSE(shadow_filter_hard(ShadowFilter::automatic, true).has_value());  // 6.13 (r8): soft in stereo again
    CHECK_FALSE(shadow_filter_hard(ShadowFilter::automatic, false).has_value());
    CHECK(shadow_filter_hard(ShadowFilter::soft, true) == std::optional<bool>(false));
    CHECK(shadow_filter_hard(ShadowFilter::hard, false) == std::optional<bool>(true));
}

// --- V3D-14 part 2 ----------------------------------------------------------------------------

namespace {

// A hand field: n x n cells, biome ids 1..12 as table `biome`'s keys.
struct HandField {
    std::vector<std::uint8_t> biome;
    std::vector<std::uint16_t> corruption;
    std::vector<std::uint16_t> region;
    MoodField f;
    explicit HandField(int n) : biome(static_cast<std::size_t>(n * n), 4), corruption(static_cast<std::size_t>(n * n), 0),
                                region(static_cast<std::size_t>(n * n), 1) {
        static const char* keys[] = {"", "ocean", "lake", "temperate_forest", "grassland", "marsh", "highland_moor",
                                     "alpine", "blighted_waste", "heath", "steppe", "wet_woodland", "fen"};
        f.n = n;
        for (int id = 1; id <= 12; ++id) {
            f.set_biome_key(id, keys[id]);
        }
        bind();
    }
    void bind() {
        f.biome = biome;
        f.corruption = corruption;
        f.region = region;
    }
    void set(int x, int y, std::uint8_t b) { biome[static_cast<std::size_t>(y * f.n + x)] = b; }
};

// 6.2 by brute force over the whole map (cells outside the radius skipped by d).
MoodValues brute_kernel(const MoodField& f, int x, int y, int r) {
    std::array<std::int64_t, MOOD_COUNT> sum{};
    std::int64_t ws = 0;
    for (int qy = 0; qy < f.n; ++qy) {
        for (int qx = 0; qx < f.n; ++qx) {
            const std::int64_t dx = 16 * (qx - x);
            const std::int64_t dy = 16 * (qy - y);
            std::int64_t d = static_cast<std::int64_t>(std::sqrt(static_cast<double>(dx * dx + dy * dy)));
            while (d * d > dx * dx + dy * dy) {
                --d;
            }
            while ((d + 1) * (d + 1) <= dx * dx + dy * dy) {
                ++d;
            }
            if (d >= r) {
                continue;
            }
            const MoodValues i = mood_indicators(f, qx, qy);
            for (std::size_t m = 0; m < MOOD_COUNT; ++m) {
                sum[m] += (r - d) * i[m];
            }
            ws += r - d;
        }
    }
    MoodValues k{};
    for (std::size_t m = 0; m < MOOD_COUNT; ++m) {
        k[m] = static_cast<int>(sum[m] / ws);
    }
    return k;
}

std::int64_t centre_mm(int i, int n) { return 16000 * static_cast<std::int64_t>(i) - 8000 * static_cast<std::int64_t>(n); }

}  // namespace

TEST_CASE("V3D-14 U308: mood indicators") {
    HandField h(8);
    h.set(0, 0, 8);   // blighted_waste
    h.set(1, 0, 5);   // marsh
    h.set(2, 0, 12);  // fen
    h.set(3, 0, 11);  // wet_woodland
    h.set(4, 0, 6);   // highland_moor
    h.set(5, 0, 10);  // steppe
    h.set(6, 0, 3);   // temperate_forest
    h.set(7, 0, 7);   // alpine
    h.corruption[static_cast<std::size_t>(8 + 0)] = 450;  // (0, 1): grassland, corruption 450
    h.corruption[0] = 300;                                // blighted_waste and c 300: max is 600
    h.corruption[static_cast<std::size_t>(8 + 1)] = 900;
    h.bind();
    const auto I = [&h](int x, int y, Mood m) { return mood_indicators(h.f, x, y)[mi(m)]; };
    CHECK(I(0, 0, Mood::corrupt) == 600);
    CHECK(I(0, 1, Mood::corrupt) == 450);
    CHECK(I(1, 1, Mood::corrupt) == 900);
    CHECK(I(1, 0, Mood::mist) == 1000);
    CHECK(I(2, 0, Mood::mist) == 1000);
    CHECK(I(3, 0, Mood::mist) == 700);
    CHECK(I(3, 0, Mood::canopy) == 1000);
    CHECK(I(4, 0, Mood::moor) == 1000);
    CHECK(I(5, 0, Mood::steppe) == 1000);
    CHECK(I(6, 0, Mood::canopy) == 1000);
    CHECK(I(6, 0, Mood::mist) == 0);
    CHECK(I(7, 0, Mood::high) == 1000);
    CHECK(mood_indicators(h.f, 2, 2) == MoodValues{});  // grassland, no corruption
    CHECK(mood_indicators(h.f, -1, 0) == MoodValues{});
    CHECK(mood_indicators(h.f, 8, 0) == MoodValues{});
    // Key X off (no grid): only blighted_waste's 600 is left.
    h.f.corruption = {};
    CHECK(I(0, 0, Mood::corrupt) == 600);
    CHECK(I(0, 1, Mood::corrupt) == 0);
    CHECK(I(1, 1, Mood::corrupt) == 0);
    CHECK(biome_mood_indicators("heath") == MoodValues{});
    CHECK(biome_mood_indicators("") == MoodValues{});
}

TEST_CASE("V3D-14 U309: kernel, bilinear weight and altitude") {
    HandField h(24);
    for (int y = 0; y < 24; ++y) {
        for (int x = 0; x < 24; ++x) {
            h.set(x, y, x < 11 ? 12 : (y < 9 ? 3 : 6));  // fen west; forest and moor east
        }
    }
    h.corruption[static_cast<std::size_t>(5 * 24 + 17)] = 1000;
    h.bind();
    for (const int r : {64, 100, 160}) {
        for (const auto& c : {std::array<int, 2>{0, 0}, {11, 11}, {23, 5}, {10, 9}, {17, 5}}) {
            CHECK(mood_kernel(h.f, c[0], c[1], r) == brute_kernel(h.f, c[0], c[1], r));
        }
    }
    // The cell rule: centres at 16000 (x - N/2) mm; clamped to [0, N - 2].
    const int n = 24;
    MoodCell c = mood_cell(centre_mm(5, n), centre_mm(7, n), n);
    CHECK(c.i0 == 5);
    CHECK(c.j0 == 7);
    CHECK(c.fx == 0);
    CHECK(c.fz == 0);
    c = mood_cell(centre_mm(5, n) - 1, centre_mm(7, n) + 15999, n);
    CHECK(c.i0 == 4);
    CHECK(c.fx == 15999);
    CHECK(c.j0 == 7);
    CHECK(c.fz == 15999);
    c = mood_cell(centre_mm(23, n) + 5000, centre_mm(0, n) - 5000, n);
    CHECK(c.i0 == 22);
    CHECK(c.fx == 16000);
    CHECK(c.j0 == 0);
    CHECK(c.fz == 0);
    // W exact at cell centres; continuous across cell edges (at most the
    // kernel step of 1000 x 16 / R per 16 m, and 1 per mille of rounding per mm).
    MoodKernelCache cache;
    for (int y = 0; y < n - 1; ++y) {
        for (int x = 0; x < n - 1; ++x) {
            CHECK(mood_weights(h.f, cache, centre_mm(x, n), centre_mm(y, n), 0, 160) ==
                  mood_altitude(mood_kernel(h.f, x, y, 160), 0));
        }
    }
    CHECK(cache.computed() > 0);
    int worst = 0;
    MoodValues last = mood_weights(h.f, cache, centre_mm(2, n), centre_mm(9, n) + 333, 1700, 160);
    for (std::int64_t X = centre_mm(2, n) + 250; X <= centre_mm(21, n); X += 250) {
        const MoodValues w = mood_weights(h.f, cache, X, centre_mm(9, n) + 333, 1700, 160);
        for (std::size_t m = 0; m < MOOD_COUNT; ++m) {
            worst = std::max(worst, std::abs(w[m] - last[m]));
        }
        last = w;
    }
    MESSAGE("U309 largest change of a weight per 0.25 m across a fen/moor edge at R 160: ", worst, " per mille");
    CHECK(worst <= 1000 * 16 / 160 / 64 + 2);  // 100 per 16 m, so at most 2 per 0.25 m (rounding: +1)
    // Altitude factors.
    CHECK(mood_ground_factor(0) == 1000);
    CHECK(mood_ground_factor(40000) == 1000);
    CHECK(mood_ground_factor(170000) == 500);
    CHECK(mood_ground_factor(300000) == 0);
    CHECK(mood_ground_factor(299999) == 0);  // 1000 / 260000 truncates
    CHECK(mood_canopy_factor(12000) == 1000);
    CHECK(mood_canopy_factor(23500) == 500);
    CHECK(mood_canopy_factor(35000) == 0);
    MoodValues all{};
    all.fill(800);
    const MoodValues a170 = mood_altitude(all, 170000);
    CHECK(a170[mi(Mood::corrupt)] == 400);
    CHECK(a170[mi(Mood::mist)] == 400);
    CHECK(a170[mi(Mood::fairy_standin)] == 400);
    CHECK(a170[mi(Mood::canopy)] == 0);
    CHECK(a170[mi(Mood::high)] == 800);
    CHECK(mood_altitude(MoodValues{}, 170000)[mi(Mood::high)] == 500);  // flying high is clear
    CHECK(mood_altitude(MoodValues{}, 400000)[mi(Mood::high)] == 1000);
    CHECK(mood_altitude(all, 23500)[mi(Mood::canopy)] == 400);
    // Off bits.
    const MoodValues off = mood_weights(h.f, cache, centre_mm(3, n), centre_mm(3, n), 0, 160, 1u << mi(Mood::mist));
    CHECK(off[mi(Mood::mist)] == 0);
    CHECK(mood_weights(h.f, cache, centre_mm(1, n), centre_mm(3, n), 0, 160)[mi(Mood::mist)] == 1000);
    CHECK(mood_weights(h.f, cache, centre_mm(3, n), centre_mm(3, n), 0, 160, MOODS_ALL) == MoodValues{});
}

TEST_CASE("V3D-14 U310: fairy stand-in") {
    HandField h(80);
    for (int y = 0; y < 80; ++y) {
        for (int x = 40; x < 80; ++x) {
            h.region[static_cast<std::size_t>(y * 80 + x)] = 7;  // the east is region 7
        }
    }
    h.bind();
    FairyFacts none;
    h.f.set_fairy(none);
    CHECK_FALSE(h.f.faeries);
    CHECK(mood_indicators(h.f, 60, 10)[mi(Mood::fairy_standin)] == 0);
    FairyFacts f;
    f.faeries = true;
    f.regions = {7};
    f.settlements = {FairyFacts::Place{10, 40, 3}};
    h.f.set_fairy(f);
    CHECK(h.f.faeries);
    CHECK(mood_indicators(h.f, 60, 10)[mi(Mood::fairy_standin)] == FAIRY_REGION_INDICATOR);
    CHECK(mood_indicators(h.f, 10, 40)[mi(Mood::fairy_standin)] == 1000);
    // The fall of 150 to 700 m: full to 150 m, 0 from 700 m.
    CHECK(mood_indicators(h.f, 10 + 9, 40)[mi(Mood::fairy_standin)] == 1000);  // 144 m
    const int mid = mood_indicators(h.f, 10 + 27, 40)[mi(Mood::fairy_standin)];  // 432 m
    CHECK(mid == corruption_fall(432, 150, 700));
    CHECK(mid > 0);
    CHECK(mid < 1000);
    CHECK(mood_indicators(h.f, 10 + 44, 40 + 30)[mi(Mood::fairy_standin)] == 350);  // in region 7, far from the settlement
    CHECK(mood_indicators(h.f, 10, 40 + 44)[mi(Mood::fairy_standin)] == 0);         // 704 m, region 1
    // Status text with and without faerie land.
    MoodStatus st;
    st.faeries = false;
    CHECK(mood_status_text(st) == "moods corrupt 0.00, mist 0.00, moor 0.00, steppe 0.00, canopy 0.00, high 0.00, fairy (stand-in) none");
    st.faeries = true;
    st.w[mi(Mood::fairy_standin)] = 351;
    CHECK(mood_status_text(st).find("fairy (stand-in) 0.35") != std::string::npos);
}

TEST_CASE("V3D-14 U311: combination") {
    MoodBase b;
    b.fog = {0.6463, 0.6558, 0.6708};
    b.zenith = PROCEDURAL_SKY_TOP;
    b.sun_energy = 0.83;
    b.ambient_energy = 0.8;
    b.ambient_colour = {0.70, 0.74, 0.82};
    b.saturation = static_cast<double>(GRADE_SATURATION);
    b.cloud_cover = CLOUD_COVER_FAIR;
    // Every weight 0: the base exactly.
    const MoodLook zero = mood_combine(b, MoodValues{});
    CHECK(zero.fog_end == b.fog_end);
    CHECK(zero.fog_begin == b.fog_begin);
    CHECK(zero.fog == b.fog);
    CHECK(zero.sun_energy == b.sun_energy);
    CHECK(zero.ambient_energy == b.ambient_energy);
    CHECK(zero.ambient_colour == b.ambient_colour);
    CHECK(static_cast<float>(zero.saturation) == GRADE_SATURATION);
    CHECK(zero.height_fog_density == 0.0);
    CHECK(zero.sun_scatter == 0.0);
    CHECK(zero.cloud_cover == CLOUD_COVER_FAIR);
    // The min rule is order-independent: the result depends on the weights only.
    MoodValues w{};
    w[mi(Mood::corrupt)] = 300;
    w[mi(Mood::mist)] = 700;
    w[mi(Mood::moor)] = 500;
    w[mi(Mood::canopy)] = 900;
    w[mi(Mood::fairy_standin)] = 200;
    const MoodLook r = mood_combine(b, w);
    double want_end = b.fog_end;
    double want_begin = b.fog_begin;
    for (const Mood m : {Mood::fairy_standin, Mood::canopy, Mood::moor, Mood::mist, Mood::corrupt}) {
        const double k = w[mi(m)] / 1000.0;
        want_end = std::min(want_end, b.fog_end + (MOOD_TARGETS[mi(m)].fog_end - b.fog_end) * k);
        want_begin = std::min(want_begin, b.fog_begin + (MOOD_TARGETS[mi(m)].fog_begin - b.fog_begin) * k);
    }
    CHECK(r.fog_end == doctest::Approx(want_end));
    CHECK(r.fog_begin == doctest::Approx(want_begin));
    // Extension: the largest of steppe and high.
    MoodValues e{};
    e[mi(Mood::steppe)] = 500;
    e[mi(Mood::high)] = 1000;
    CHECK(mood_combine(b, e).fog_end == doctest::Approx(b.fog_end * 1.5));
    e[mi(Mood::high)] = 0;
    CHECK(mood_combine(b, e).fog_end == doctest::Approx(b.fog_end * 1.3));
    e[mi(Mood::mist)] = 1000;
    CHECK(mood_combine(b, e).fog_end == doctest::Approx(MOOD_TARGETS[mi(Mood::mist)].fog_end * 1.3));
    // Factor products.
    double sun = 1.0;
    double amb = 1.0;
    for (std::size_t m = 0; m < MOOD_COUNT; ++m) {
        sun *= 1.0 + (MOOD_TARGETS[m].sun - 1.0) * w[m] / 1000.0;
        amb *= 1.0 + (MOOD_TARGETS[m].ambient - 1.0) * w[m] / 1000.0;
    }
    CHECK(r.sun_energy == doctest::Approx(b.sun_energy * sun));
    CHECK(r.ambient_energy == doctest::Approx(b.ambient_energy * amb));
    // Colour order fixed (r7: corrupt last): canopy at 1 then corrupt at 1 is corrupt's colour.
    MoodValues c{};
    c[mi(Mood::corrupt)] = 1000;
    c[mi(Mood::canopy)] = 1000;
    CHECK(mood_combine(b, c).fog[0] == doctest::Approx(MOOD_CORRUPT_FOG[0]));
    c[mi(Mood::corrupt)] = 0;
    c[mi(Mood::high)] = 1000;
    CHECK(mood_combine(b, c).fog[0] == doctest::Approx(MOOD_CANOPY_FOG[0] + (b.zenith[0] - MOOD_CANOPY_FOG[0]) * MOOD_HIGH_ZENITH));
    // Mist lightens the horizon; the night scales the day colours.
    MoodValues m1{};
    m1[mi(Mood::mist)] = 1000;
    CHECK(mood_combine(b, m1).fog[1] == doctest::Approx(b.fog[1] * MOOD_MIST_LIGHTER));
    CHECK(mood_combine(b, m1).height_fog_density == doctest::Approx(MOOD_MIST_HEIGHT_DENSITY));
    MoodBase night = b;
    night.light = 0.25;
    MoodValues k1{};
    k1[mi(Mood::corrupt)] = 1000;
    CHECK(mood_combine(night, k1).fog[0] == doctest::Approx(MOOD_CORRUPT_FOG[0] * 0.25));
    CHECK(mood_light_level(light_at(39.0)) == 1.0);
    CHECK(mood_light_level(light_at(-18.0)) < 0.3);
    // Saturation clamp and the ambient floor.
    MoodValues s{};
    s[mi(Mood::corrupt)] = 1000;
    s[mi(Mood::moor)] = 1000;
    s[mi(Mood::mist)] = 1000;
    s[mi(Mood::canopy)] = 1000;
    MoodBase grey = b;
    grey.saturation = 0.40;
    CHECK(mood_combine(grey, s).saturation == SATURATION_MIN);
    MoodValues f{};
    f[mi(Mood::fairy_standin)] = 1000;
    f[mi(Mood::high)] = 1000;
    MoodBase vivid = b;
    vivid.saturation = 0.80;
    CHECK(mood_combine(vivid, f).saturation == SATURATION_MAX);
    MoodBase dim = b;
    dim.ambient_energy = 0.3;
    CHECK(mood_combine(dim, s).ambient_energy == AMBIENT_FLOOR);
    // The moor's cloud cover; none with --clouds off.
    MoodValues mo{};
    mo[mi(Mood::moor)] = 1000;
    CHECK(mood_combine(b, mo).cloud_cover == doctest::Approx(CLOUD_COVER_FAIR + MOOD_MOOR_CLOUD));
    MoodBase clear = b;
    clear.cloud_cover = 0.0;
    CHECK(mood_combine(clear, mo).cloud_cover == 0.0);
    CHECK(mood_combine(b, f).sun_scatter == doctest::Approx(MOOD_FAIRY_SCATTER));
}

TEST_CASE("V3D-14 r7: low fog, sky haze, the corrupt light") {
    MoodBase b;
    b.fog = {0.6463, 0.6558, 0.6708};
    b.zenith = PROCEDURAL_SKY_TOP;
    b.sun_energy = 0.83;
    b.ambient_energy = 0.8;
    b.ambient_colour = {0.70, 0.74, 0.82};
    b.fog_end = static_cast<double>(FOG8_END);
    b.fog_begin = static_cast<double>(FOG8_BEGIN);
    // Every weight 0: no low fog, no haze, the light's colour untouched.
    const MoodLook zero = mood_combine(b, MoodValues{});
    CHECK(zero.low_fog == 0.0);
    CHECK(zero.sky_haze == 0.0);
    CHECK(zero.sun_tint == Rgb{1.0, 1.0, 1.0});
    // The sky's haze follows the combined fog: some for every mood that
    // brings the fog nearer, more the nearer it comes, none for the
    // extending moods; the low fog for mist, corrupt and (a little) moor.
    for (const Mood m : {Mood::corrupt, Mood::mist, Mood::canopy, Mood::moor, Mood::fairy_standin}) {
        MoodValues w{};
        w[mi(m)] = 1000;
        const MoodLook l = mood_combine(b, w);
        CHECK(l.sky_haze > 0.0);
        CHECK(l.sky_haze <= 1.0);
        CHECK(l.low_fog == doctest::Approx(MOOD_LOW_FOG[mi(m)]));
        MoodValues half{};
        half[mi(m)] = 500;
        CHECK(mood_combine(b, half).sky_haze < l.sky_haze);
    }
    MoodValues mist{};
    mist[mi(Mood::mist)] = 1000;
    MoodValues moor{};
    moor[mi(Mood::moor)] = 1000;
    CHECK(mood_combine(b, mist).sky_haze > mood_combine(b, moor).sky_haze);
    CHECK(mood_combine(b, mist).low_fog > 0.0);
    CHECK(mood_combine(b, mist).height_fog_density == 0.0);  // r7: the pass replaces Godot's height fog
    for (const Mood m : {Mood::steppe, Mood::high}) {
        MoodValues w{};
        w[mi(m)] = 1000;
        CHECK(mood_combine(b, w).sky_haze == 0.0);
        CHECK(mood_combine(b, w).low_fog == 0.0);
    }
    // The haze is the extra share of depth fog at SKY_HAZE_REF_M.
    const MoodLook lm = mood_combine(b, mist);
    const double base_share = depth_fog_share(SKY_HAZE_REF_M, b.fog_begin, b.fog_end);
    CHECK(lm.sky_haze == doctest::Approx(SKY_HAZE_GAIN * (depth_fog_share(SKY_HAZE_REF_M, lm.fog_begin, lm.fog_end) - base_share) / (1.0 - base_share)));
    CHECK(depth_fog_share(100.0, 400.0, 16000.0) == 0.0);
    CHECK(depth_fog_share(20000.0, 400.0, 16000.0) == doctest::Approx(static_cast<double>(FOG8_DENSITY)));
    // The corrupt light: a tint toward MOOD_CORRUPT_SUN_TINT and the
    // greenish ambient, by the weight.
    MoodValues k{};
    k[mi(Mood::corrupt)] = 1000;
    CHECK(mood_combine(b, k).sun_tint == MOOD_CORRUPT_SUN_TINT);
    CHECK(mood_combine(b, k).ambient_colour[1] == doctest::Approx(MOOD_CORRUPT_AMBIENT[1]));
    k[mi(Mood::corrupt)] = 500;
    CHECK(mood_combine(b, k).sun_tint[2] == doctest::Approx(1.0 + (MOOD_CORRUPT_SUN_TINT[2] - 1.0) * 0.5));
    // The low ground: the quantile of the heights.
    std::vector<float> h;
    for (int i = 0; i < 100; ++i) {
        h.push_back(static_cast<float>(99 - i));
    }
    CHECK(low_ground_level(h) == doctest::Approx(25.0));
    CHECK(low_ground_level({}) == 0.0);
    CHECK(low_ground_level({7.0f}) == 7.0);
    // The pass's shader reads the depth buffer and has no time term.
    const std::string code = low_fog_shader_code();
    CHECK(code.find("hint_depth_texture") != std::string::npos);
    CHECK(code.find("TIME") == std::string::npos);
    CHECK(code.find("fog_disabled") != std::string::npos);
}

TEST_CASE("V3D-14 U318: mood options and status") {
    CHECK(parse_moods("on") == std::optional<unsigned>(0u));
    CHECK(parse_moods("off") == std::optional<unsigned>(MOODS_ALL));
    CHECK(parse_moods("mist") == std::optional<unsigned>(1u << mi(Mood::mist)));
    CHECK(parse_moods("corrupt,fairy_standin") == std::optional<unsigned>((1u << mi(Mood::corrupt)) | (1u << mi(Mood::fairy_standin))));
    CHECK_FALSE(parse_moods("").has_value());
    CHECK_FALSE(parse_moods("mist,").has_value());
    CHECK_FALSE(parse_moods("fairy").has_value());
    CHECK(std::string("--moods fog") + MOODS_REFUSAL == "--moods fog: on, off, or a comma list of corrupt, mist, moor, steppe, canopy, high, fairy_standin");
    CHECK(parse_mood_radius("64") == std::optional<int>(64));
    CHECK(parse_mood_radius("512") == std::optional<int>(512));
    CHECK_FALSE(parse_mood_radius("63").has_value());
    CHECK_FALSE(parse_mood_radius("513").has_value());
    CHECK_FALSE(parse_mood_radius("1e2").has_value());
    CHECK(std::string("--mood-radius 600") + MOOD_RADIUS_REFUSAL == "--mood-radius 600: 64 to 512");
    CHECK(parse_fog_mode("depth") == FogMode::depth);
    CHECK(parse_fog_mode("volumetric") == FogMode::volumetric);
    CHECK_FALSE(parse_fog_mode("exp").has_value());
    CHECK(std::string("--fog-mode exp") + FOG_MODE_REFUSAL == "--fog-mode exp: depth or volumetric");
    MoodStatus s;
    s.faeries = true;
    s.w = {620, 0, 0, 0, 410, 0, 0};
    CHECK(mood_status_text(s) == "moods corrupt 0.62, mist 0.00, moor 0.00, steppe 0.00, canopy 0.41, high 0.00, fairy (stand-in) 0.00");
    s.off = true;
    CHECK(mood_status_text(s) == "moods off");
    s.as_v3d13 = true;
    CHECK(mood_status_text(s) == "moods as V3D-13");
    AtmosphereStatus a;
    a.minutes = TIME_DEFAULT_MINUTES;
    a.moods = "moods off";
    a.fog_end_m = 1100.0;
    CHECK(atmosphere_status_line(a) == "atmosphere: time 13:32 (afternoon, sun 210/39); moods off; fog depth to 1100 m");
    CHECK(mood_quarter(249) == 0);
    CHECK(mood_quarter(250) == 1);
    CHECK(mood_quarter(1000) == 4);
}

TEST_CASE("V3D-14 U361: r10 night lower, twilight between dusk and night, day rows unchanged") {
    const auto at = [](const char* preset) { return sky_state(*parse_time(preset)); };
    const SkyState night = at("night");
    const SkyState twilight = at("twilight");
    const SkyState dusk = at("dusk");
    // r9: night ambient 0.85 and moon 0.45; r10 lowers both by about a third.
    CHECK(night.light.ambient_energy == doctest::Approx(0.55));
    CHECK(MOON_ENERGY == doctest::Approx(0.30));
    CHECK(night.moon_energy == doctest::Approx(0.30));
    CHECK(night.light.ambient_energy >= AMBIENT_FLOOR);
    // Twilight's ambient: r9 1.128, now lower, still above night's.
    CHECK(twilight.light.ambient_energy < 1.10);
    CHECK(twilight.light.ambient_energy > night.light.ambient_energy);
    CHECK(twilight.light.ambient_energy + twilight.moon_energy > night.light.ambient_energy + night.moon_energy);
    CHECK(dusk.light.ambient_energy + dusk.light.sun_energy > twilight.light.ambient_energy + twilight.moon_energy);
    // The rows from 0 degrees up are r9's (dusk, dawn and the day presets keep their light).
    CHECK(light_at(0.0).ambient_energy == 0.95);
    CHECK(light_at(6.0).ambient_energy == 0.72);
    CHECK(light_at(39.0).ambient_energy == 0.8);
    CHECK(light_at(39.0).sun_energy == 0.83);
    // The sky colours of the night rows are r9's (moon, stars and clouds read as before).
    CHECK(light_at(-18.0).horizon[2] == 0.22);
    CHECK(light_at(-8.0).zenith[2] == 0.100);
    // Cloud light at night does not depend on the moon's energy level.
    const SkyUniforms u = sky_uniforms(night, true, true);
    CHECK(u.cloud_lit[2] == doctest::Approx(std::min(1.0, 0.22 * 1.15 + MOON_COLOUR[2] * 0.12)));
}

TEST_CASE("V3D-14 U362: r10 foliage specular and the cover luminance cap") {
    CHECK(FOLIAGE_SPECULAR == doctest::Approx(0.1));
    const std::array<double, 3> mean = {0.1606, 0.1744, 0.0451};  // lp_tall_grass, alpha-weighted, linear
    const double lum = 0.2126 * mean[0] + 0.7152 * mean[1] + 0.0722 * mean[2];
    CHECK(cover_luma_cap(7, mean) == doctest::Approx(1.8 * lum));
    for (int k = 0; k < 12; ++k) {
        if (k != 7) {
            CHECK(cover_luma_cap(k, mean) == 0.0);
        }
    }
    CHECK(cover_luma_cap(-1, mean) == 0.0);
    CHECK(cover_luma_cap(12, mean) == 0.0);
}
