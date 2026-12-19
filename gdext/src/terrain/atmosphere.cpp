#include "terrain/atmosphere.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace unmapped::terrain {

namespace {

constexpr double PI = 3.14159265358979323846;
constexpr double DEG = PI / 180.0;

}  // namespace

// --- 5.1 ------------------------------------------------------------------------------------

std::optional<int> parse_time(std::string_view text) {
    for (const TimePreset& p : TIME_PRESETS) {
        if (text == p.name) {
            return p.minutes;
        }
    }
    if (text.size() != 5 || text[2] != ':') {
        return std::nullopt;
    }
    for (const std::size_t i : {std::size_t{0}, std::size_t{1}, std::size_t{3}, std::size_t{4}}) {
        if (text[i] < '0' || text[i] > '9') {
            return std::nullopt;
        }
    }
    const int h = (text[0] - '0') * 10 + (text[1] - '0');
    const int m = (text[3] - '0') * 10 + (text[4] - '0');
    if (h > 23 || m > 59) {
        return std::nullopt;
    }
    return h * 60 + m;
}

std::string time_text(int minutes) {
    const int t = ((minutes % 1440) + 1440) % 1440;
    char buf[8];
    std::snprintf(buf, sizeof buf, "%02d:%02d", t / 60, t % 60);
    return buf;
}

const char* time_preset_name(int minutes) noexcept {
    for (const TimePreset& p : TIME_PRESETS) {
        if (p.minutes == minutes) {
            return p.name;
        }
    }
    return nullptr;
}

int time_step(int minutes, int dir) noexcept {
    const int n = static_cast<int>(TIME_PRESETS.size());
    if (dir >= 0) {
        for (const TimePreset& p : TIME_PRESETS) {
            if (p.minutes > minutes) {
                return p.minutes;
            }
        }
        return TIME_PRESETS[0].minutes;  // after night, dawn
    }
    for (int i = n - 1; i >= 0; --i) {
        if (TIME_PRESETS[static_cast<std::size_t>(i)].minutes < minutes) {
            return TIME_PRESETS[static_cast<std::size_t>(i)].minutes;
        }
    }
    return TIME_PRESETS[static_cast<std::size_t>(n - 1)].minutes;  // before dawn, night
}

// --- 5.2 ------------------------------------------------------------------------------------

SunAngles sun_angles(int minutes) noexcept {
    const double phi = SUN_LAT_DEG * DEG;
    const double delta = SUN_DECL_DEG * DEG;
    const double h = 15.0 * (static_cast<double>(minutes) / 60.0 - 12.0) * DEG;
    const double sin_e = std::sin(phi) * std::sin(delta) + std::cos(phi) * std::cos(delta) * std::cos(h);
    SunAngles a;
    a.elevation_deg = std::asin(std::clamp(sin_e, -1.0, 1.0)) / DEG;
    double az = std::atan2(-std::cos(delta) * std::sin(h), std::sin(delta) * std::cos(phi) - std::cos(delta) * std::sin(phi) * std::cos(h)) / DEG;
    if (az < 0.0) {
        az += 360.0;
    }
    if (az >= 360.0) {
        az -= 360.0;
    }
    a.azimuth_deg = az;
    return a;
}

SunAngles sun_angles_shown(int minutes) noexcept {
    if (minutes == TIME_DEFAULT_MINUTES) {
        return SunAngles{SUN7_AZIMUTH, SUN7_ELEVATION};
    }
    return sun_angles(minutes);
}

std::array<double, 3> light_direction(const SunAngles& a) noexcept {
    const double az = a.azimuth_deg * DEG;
    const double el = a.elevation_deg * DEG;
    return {-std::cos(el) * std::sin(az), -std::sin(el), std::cos(el) * std::cos(az)};
}

std::array<double, 3> sun_direction(int minutes) noexcept { return light_direction(sun_angles(minutes)); }

std::array<double, 3> moon_direction(int minutes) noexcept {
    const std::array<double, 3> s = sun_direction(minutes);
    return {-s[0], -s[1], -s[2]};
}

double sunrise_minutes() noexcept {
    const double h0 = std::acos(-std::tan(SUN_LAT_DEG * DEG) * std::tan(SUN_DECL_DEG * DEG)) / DEG;
    return (12.0 - h0 / 15.0) * 60.0;
}

double sunset_minutes() noexcept {
    const double h0 = std::acos(-std::tan(SUN_LAT_DEG * DEG) * std::tan(SUN_DECL_DEG * DEG)) / DEG;
    return (12.0 + h0 / 15.0) * 60.0;
}

// --- 5.3 ------------------------------------------------------------------------------------

const std::array<LightRow, 8> LIGHT_TABLE = {{
    // r10 (6.16, Paul: night "a bit too bright"): ambient -18 0.85 -> 0.55,
    // -8 1.05 -> 0.80, -3 1.15 -> 1.05; MOON_ENERGY 0.45 -> 0.30.
    {-18.0, 0.0, {1.00, 0.55, 0.32}, 0.55, {0.44, 0.52, 0.73}, {0.022, 0.030, 0.062}, {0.13, 0.15, 0.22}},
    {-8.0, 0.0, {1.00, 0.55, 0.32}, 0.80, {0.50, 0.55, 0.76}, {0.035, 0.045, 0.100}, {0.16, 0.16, 0.23}},
    {-3.0, 0.0, {1.00, 0.55, 0.32}, 1.05, {0.58, 0.55, 0.68}, {0.10, 0.13, 0.25}, {0.45, 0.33, 0.30}},
    {0.0, 0.15, {1.00, 0.55, 0.32}, 0.95, {0.62, 0.58, 0.64}, {0.18, 0.24, 0.40}, {0.78, 0.52, 0.38}},
    {6.0, 0.45, {1.00, 0.78, 0.58}, 0.72, {0.68, 0.70, 0.78}, {0.24, 0.36, 0.58}, {0.74, 0.66, 0.60}},
    {20.0, 0.72, {1.00, 0.93, 0.84}, 0.78, {0.70, 0.74, 0.82}, {0.30, 0.42, 0.62}, {0.66, 0.66, 0.68}},
    {39.0, 0.83, {1.0, 1.0, 1.0}, 0.8, {0.70, 0.74, 0.82}, PROCEDURAL_SKY_TOP, {0.6463, 0.6558, 0.6708}},
    {60.0, 0.86, {1.0, 1.0, 1.0}, 0.8, {0.70, 0.74, 0.82}, PROCEDURAL_SKY_TOP, {0.6463, 0.6558, 0.6708}},
}};

LightRow light_at(double e) noexcept {
    if (e <= LIGHT_TABLE.front().elevation_deg) {
        return LIGHT_TABLE.front();
    }
    if (e >= LIGHT_TABLE.back().elevation_deg) {
        return LIGHT_TABLE.back();
    }
    for (std::size_t i = 0; i + 1 < LIGHT_TABLE.size(); ++i) {
        const LightRow& a = LIGHT_TABLE[i];
        const LightRow& b = LIGHT_TABLE[i + 1];
        if (e == a.elevation_deg) {
            return a;
        }
        if (e < b.elevation_deg) {
            const double k = (e - a.elevation_deg) / (b.elevation_deg - a.elevation_deg);
            const auto lerp = [k](double x, double y) { return x + (y - x) * k; };
            const auto lerp3 = [&lerp](const Rgb& x, const Rgb& y) { return Rgb{lerp(x[0], y[0]), lerp(x[1], y[1]), lerp(x[2], y[2])}; };
            LightRow r;
            r.elevation_deg = e;
            r.sun_energy = lerp(a.sun_energy, b.sun_energy);
            r.sun_colour = lerp3(a.sun_colour, b.sun_colour);
            r.ambient_energy = std::max(AMBIENT_FLOOR, lerp(a.ambient_energy, b.ambient_energy));
            r.ambient_colour = lerp3(a.ambient_colour, b.ambient_colour);
            r.zenith = lerp3(a.zenith, b.zenith);
            r.horizon = lerp3(a.horizon, b.horizon);
            return r;
        }
    }
    return LIGHT_TABLE.back();
}

// --- 5.4, 5.5 --------------------------------------------------------------------------------

double smoothstep01(double edge0, double edge1, double x) noexcept {
    const double t = std::clamp((x - edge0) / (edge1 - edge0), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

SkyState sky_state(int minutes) {
    SkyState s;
    s.minutes = minutes;
    s.sun = sun_angles_shown(minutes);
    s.moon.azimuth_deg = s.sun.azimuth_deg >= 180.0 ? s.sun.azimuth_deg - 180.0 : s.sun.azimuth_deg + 180.0;
    s.moon.elevation_deg = -s.sun.elevation_deg;
    const double e = s.sun.elevation_deg;
    s.light = light_at(e);
    s.sun_visible = e >= SUN_HIDDEN_BELOW_DEG;
    s.sun_casts = e > SUN_CASTS_ABOVE_DEG;
    s.moon_energy = MOON_ENERGY * smoothstep01(0.0, 10.0, s.moon.elevation_deg);
    s.moon_visible = s.moon_energy > 0.0;
    s.moon_disc = smoothstep01(MOON_SKY_ABOVE_DEG, 4.0, s.moon.elevation_deg);
    s.stars = smoothstep01(STAR_FADE_START_DEG, STAR_FADE_FULL_DEG, e);
    if (e >= 0.0) {
        s.glow = e < GLOW_TOP_DEG ? 1.0 - e / GLOW_TOP_DEG : 0.0;
    } else {
        s.glow = std::max(0.0, 1.0 + e / 4.0);  // the afterglow fades out by -4
    }
    s.sun_disc = smoothstep01(-1.0, 1.0, e);
    s.v3d13_sky = minutes == TIME_DEFAULT_MINUTES;
    return s;
}

double sea_light_factor(const LightRow& row) noexcept {
    const double day = 0.83 + 0.5 * 0.8;
    const double now = row.sun_energy + 0.5 * row.ambient_energy;
    return now >= day ? 1.0 : now / day;
}


// --- 5.4 The sky shader ----------------------------------------------------------------------

namespace {

// Godot 4.7.2's ProceduralSkyMaterial (sky_material.cpp, read from the
// engine's text; no sky cover texture, so its two cover lines are empty).
// Kept verbatim in the first branch, so V3D-13's state draws its sky.
constexpr const char* SKY_SHADER = R"(shader_type sky;
render_mode use_debanding;

uniform vec4 sky_top_color : source_color = vec4(0.385, 0.454, 0.55, 1.0);
uniform vec4 sky_horizon_color : source_color = vec4(0.646, 0.656, 0.67, 1.0);
uniform float inv_sky_curve : hint_range(1, 100) = 4.0;
uniform vec4 ground_bottom_color : source_color = vec4(0.2, 0.169, 0.133, 1.0);
uniform vec4 ground_horizon_color : source_color = vec4(0.646, 0.656, 0.67, 1.0);
uniform float inv_ground_curve : hint_range(1, 100) = 30.0;
uniform float sun_angle_max = 0.877;
uniform float inv_sun_curve : hint_range(1, 100) = 22.78;
uniform float exposure : hint_range(0, 128) = 1.0;
uniform sampler2D sky_cover : filter_linear, source_color, hint_default_black;
uniform vec4 sky_cover_modulate : source_color = vec4(1.0, 1.0, 1.0, 1.0);

// V3D-14 5.4 (the viewer sets every value; directions toward the body).
uniform bool atm_on = false;
uniform vec3 atm_sun_dir = vec3(0.0, 1.0, 0.0);
uniform vec3 atm_sun_color : source_color = vec3(1.0);
uniform float atm_sun_sky = 0.0;
uniform float atm_sun_disc = 0.0;
uniform float atm_sun_radius = 0.0096;
uniform float atm_glow = 0.0;
uniform vec3 atm_glow_color : source_color = vec3(1.0, 0.6, 0.35);
uniform vec3 atm_moon_dir = vec3(0.0, -1.0, 0.0);
uniform vec3 atm_moon_color : source_color = vec3(0.86, 0.88, 0.94);
uniform float atm_moon = 0.0;
uniform float atm_moon_radius = 0.0105;
uniform float atm_stars = 0.0;
uniform float atm_star_radius = 0.00061;
uniform float atm_cloud_cover = 0.0;
uniform vec3 atm_far_sea : source_color = vec3(0.0);
uniform float atm_fog_density = 0.75;
uniform float atm_horizon_blend = 0.0;
uniform vec3 atm_cloud_lit : source_color = vec3(0.9);
uniform vec3 atm_cloud_shade : source_color = vec3(0.45);
// r5: the clouds' threshold for the cover (the core's cloud_threshold), the
// haze colour they fade into near the horizon, and the horizontal direction
// toward the light that lights them (sun by day, moon by night).
uniform float atm_cloud_threshold = 1.0;
uniform vec3 atm_cloud_haze : source_color = vec3(0.65);
uniform vec2 atm_cloud_light = vec2(0.0, 1.0);
// r19 (5.11): the clouds' drift with the wind, km on the cloud plane, summed
// on the CPU over the stage clock. A global, so setting it each frame
// changes no material and never redraws the radiance (the clouds are drawn
// in the view only).
global uniform vec2 unmapped_cloud_off;

uint atm_hash(uvec3 v) {
	uint h = v.x * 2376512323u ^ v.y * 3625334849u ^ v.z * 3407524639u;
	h ^= h >> 16u;
	h *= 2146121005u;
	h ^= h >> 15u;
	h *= 2221713035u;
	h ^= h >> 16u;
	return h;
}

float atm_value_noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	uvec2 c = uvec2(ivec2(i) + ivec2(65536));
	float a = float(atm_hash(uvec3(c, 17u)) & 65535u) / 65535.0;
	float b = float(atm_hash(uvec3(c + uvec2(1u, 0u), 17u)) & 65535u) / 65535.0;
	float d = float(atm_hash(uvec3(c + uvec2(0u, 1u), 17u)) & 65535u) / 65535.0;
	float e = float(atm_hash(uvec3(c + uvec2(1u, 1u), 17u)) & 65535u) / 65535.0;
	return mix(mix(a, b, u.x), mix(d, e, u.x), u.y);
}

vec3 atm_face_dir(int face, vec2 uv) {
	if (face == 0) { return vec3(1.0, uv.x, uv.y); }
	if (face == 1) { return vec3(-1.0, uv.x, uv.y); }
	if (face == 2) { return vec3(uv.x, 1.0, uv.y); }
	if (face == 3) { return vec3(uv.x, -1.0, uv.y); }
	if (face == 4) { return vec3(uv.x, uv.y, 1.0); }
	return vec3(uv.x, uv.y, -1.0);
}

// Stars (r4): one per cell of a cube of 1024 cells a face with probability
// 0.12 % (about 1,300 a face), brightness from the hash with few bright
// ones; a point of the radius atm_star_radius (about one pixel) anchored to
// the direction. The 2 x 2 cells nearest the ray, so a point is never cut at
// a cell edge.
float atm_star_field(vec3 d) {
	vec3 a = abs(d);
	int face;
	vec2 uv;
	if (a.x >= a.y && a.x >= a.z) {
		face = d.x > 0.0 ? 0 : 1;
		uv = d.yz / a.x;
	} else if (a.y >= a.z) {
		face = d.y > 0.0 ? 2 : 3;
		uv = d.xz / a.y;
	} else {
		face = d.z > 0.0 ? 4 : 5;
		uv = d.xy / a.z;
	}
	vec2 g = (uv * 0.5 + 0.5) * 1024.0;
	ivec2 base = ivec2(floor(g - 0.5));
	float sum = 0.0;
	for (int j = 0; j < 2; j++) {
		for (int i = 0; i < 2; i++) {
			ivec2 c = clamp(base + ivec2(i, j), ivec2(0), ivec2(1023));
			uint h = atm_hash(uvec3(uvec2(c), uint(face)));
			if (h % 100000u < 120u) {
				uint h2 = atm_hash(uvec3(h, 7u, 11u));
				vec2 jit = vec2(float(h2 & 1023u), float((h2 >> 10u) & 1023u)) / 1023.0;
				vec2 sc = (vec2(c) + 0.15 + 0.7 * jit) / 1024.0 * 2.0 - 1.0;
				vec3 sd = normalize(atm_face_dir(face, sc));
				float k = length(sd - d) / atm_star_radius;
				float b = float((h2 >> 20u) & 1023u) / 1023.0;
				sum += (0.08 + 0.62 * b * b * b * b) * exp(-k * k);
			}
		}
	}
	return sum;
}

// r5: clouds on a plane CLOUD_HEIGHT above the eye, seen by the view
// direction only (at infinity: no parallax between the eyes, no swimming
// with the head). Cover is the share of the sky with n > atm_cloud_threshold.
// r6: five octaves, so the edges break up into wisps; an octave fades to its
// mean where its cells would be finer than about a third of a pixel (by the
// elevation alone, so the pattern stays fixed to the direction and nothing
// shimmers), which also thins the cover toward the horizon. Lit from the
// light's side: a second sample (the three coarse octaves) toward the light
// finds the cloud thinning there; thin edges on the light's side get a rim,
// thick cores a darker base.
float atm_octave_fade(float per_pixel, float freq) {
	return 1.0 - smoothstep(0.12, 0.30, per_pixel * freq);
}

float atm_cloud_noise(vec2 p, float per_pixel) {
	float n = 0.42 * atm_value_noise(p) + 0.25 * atm_value_noise(p * 2.13 + vec2(13.1, 7.7));
	// the finer octaves stretched (wisps rather than crumbs); r7: each along
	// its own direction (37, 98 and 151 degrees) and 1.6 times, so overhead
	// no single direction reads as a smear
	vec2 q1 = vec2(p.x * 0.799 + p.y * 0.602, (p.y * 0.799 - p.x * 0.602) * 1.6);
	vec2 q2 = vec2(p.x * -0.139 + p.y * 0.990, (p.y * -0.139 - p.x * 0.990) * 1.6);
	vec2 q3 = vec2(p.x * -0.875 + p.y * 0.485, (p.y * -0.875 - p.x * 0.485) * 1.6);
	n += 0.17 * mix(0.5, atm_value_noise(q1 * 4.71 + vec2(3.9, 21.4)), atm_octave_fade(per_pixel, 4.71 * 1.6));
	n += 0.10 * mix(0.5, atm_value_noise(q2 * 9.83 + vec2(27.3, 5.2)), atm_octave_fade(per_pixel, 9.83 * 1.6));
	n += 0.06 * mix(0.5, atm_value_noise(q3 * 20.3 + vec2(8.6, 31.9)), atm_octave_fade(per_pixel, 20.3 * 1.6));
	return n;
}

float atm_cloud_coarse(vec2 p) {
	return 0.42 * atm_value_noise(p) + 0.25 * atm_value_noise(p * 2.13 + vec2(13.1, 7.7));
}

vec4 atm_clouds(vec3 d) {
	vec2 p = d.xz / d.y * 2.0 - unmapped_cloud_off;  // cells of 1,000 m on a plane 2,000 m up; r19: drifted downwind
	float per_pixel = 0.0024 / (d.y * d.y);  // plane units per pixel of about 0.07 degrees
	float n = atm_cloud_noise(p, per_pixel);
	float t = atm_cloud_threshold;
	float horizon = smoothstep(0.087, 0.17, d.y);
	float a = smoothstep(t - 0.04, t + 0.08, n);
	a *= a * (0.55 + 0.45 * smoothstep(0.10, 0.40, d.y)) * horizon;  // wisps at the edges; thinner toward the horizon
	if (a <= 0.0) {
		return vec4(0.0);
	}
	float c0 = atm_cloud_coarse(p);
	float c1 = atm_cloud_coarse(p + atm_cloud_light * 0.12);
	float lit = clamp(0.55 + (c0 - c1) * 7.0, 0.0, 1.0);
	// r7: thickness and rim from the coarse field (the fine octaves' mean
	// 0.165 taken off the threshold), so they follow the cloud's large shape:
	// a level of the full noise drew thin bright contour rings inside clouds.
	float tc = t - 0.165;
	float thick = smoothstep(tc + 0.02, tc + 0.22, c0);
	float side = 0.5 + 0.5 * dot(normalize(d.xz), atm_cloud_light);
	float rim = (1.0 - smoothstep(tc - 0.06, tc + 0.14, c0)) * side * side * lit;
	float shade = clamp(0.60 * thick + 0.35 * (1.0 - lit) + 0.25 * (1.0 - side) - 0.6 * rim, 0.0, 1.0);
	vec3 c = mix(atm_cloud_lit * (1.0 + 0.35 * rim), atm_cloud_shade * 0.9, shade);
	// near the horizon the clouds sink into the haze
	c = mix(atm_cloud_haze, c, 0.35 + 0.65 * smoothstep(0.087, 0.45, d.y));
	return vec4(c, a);
}

void sky() {
	float atm_cloud = 0.0;
	if (!atm_on) {
	float v_angle = clamp(EYEDIR.y, -1.0, 1.0);
	vec3 sky = mix(sky_top_color.rgb, sky_horizon_color.rgb, clamp(pow(1.0 - v_angle, inv_sky_curve), 0.0, 1.0));
	if (LIGHT0_ENABLED) {
		float sun_angle = dot(LIGHT0_DIRECTION, EYEDIR);
		float sun_size = cos(LIGHT0_SIZE);
		if (sun_angle > sun_size) {
			sky = LIGHT0_COLOR * LIGHT0_ENERGY;
		} else if (sun_angle > sun_angle_max) {
			float c2 = (sun_size - sun_angle) / (sun_size - sun_angle_max);
			sky = mix(sky, LIGHT0_COLOR * LIGHT0_ENERGY, clamp(pow(1.0 - c2, inv_sun_curve), 0.0, 1.0));
		}
	}
	if (LIGHT1_ENABLED) {
		float sun_angle = dot(LIGHT1_DIRECTION, EYEDIR);
		float sun_size = cos(LIGHT1_SIZE);
		if (sun_angle > sun_size) {
			sky = LIGHT1_COLOR * LIGHT1_ENERGY;
		} else if (sun_angle > sun_angle_max) {
			float c2 = (sun_size - sun_angle) / (sun_size - sun_angle_max);
			sky = mix(sky, LIGHT1_COLOR * LIGHT1_ENERGY, clamp(pow(1.0 - c2, inv_sun_curve), 0.0, 1.0));
		}
	}
	if (LIGHT2_ENABLED) {
		float sun_angle = dot(LIGHT2_DIRECTION, EYEDIR);
		float sun_size = cos(LIGHT2_SIZE);
		if (sun_angle > sun_size) {
			sky = LIGHT2_COLOR * LIGHT2_ENERGY;
		} else if (sun_angle > sun_angle_max) {
			float c2 = (sun_size - sun_angle) / (sun_size - sun_angle_max);
			sky = mix(sky, LIGHT2_COLOR * LIGHT2_ENERGY, clamp(pow(1.0 - c2, inv_sun_curve), 0.0, 1.0));
		}
	}
	if (LIGHT3_ENABLED) {
		float sun_angle = dot(LIGHT3_DIRECTION, EYEDIR);
		float sun_size = cos(LIGHT3_SIZE);
		if (sun_angle > sun_size) {
			sky = LIGHT3_COLOR * LIGHT3_ENERGY;
		} else if (sun_angle > sun_angle_max) {
			float c2 = (sun_size - sun_angle) / (sun_size - sun_angle_max);
			sky = mix(sky, LIGHT3_COLOR * LIGHT3_ENERGY, clamp(pow(1.0 - c2, inv_sun_curve), 0.0, 1.0));
		}
	}
	vec3 ground = mix(ground_bottom_color.rgb, ground_horizon_color.rgb, clamp(pow(1.0 + v_angle, inv_ground_curve), 0.0, 1.0));
	COLOR = mix(ground, sky, step(0.0, EYEDIR.y)) * exposure;
	} else {
		// 5.4: the gradient of 5.3's zenith and horizon, the procedural glow
		// toward the sun that never darkens and the warm glow of a low sun
		// (the clouds are drawn below, in the view only).
		float v_angle = clamp(EYEDIR.y, -1.0, 1.0);
		vec3 sky = mix(sky_top_color.rgb, sky_horizon_color.rgb, clamp(pow(1.0 - v_angle, inv_sky_curve), 0.0, 1.0));
		float sa = dot(atm_sun_dir, EYEDIR);
		if (atm_sun_sky > 0.0 && sa > sun_angle_max) {
			float c2 = (1.0 - sa) / (1.0 - sun_angle_max);
			sky = mix(sky, max(sky, atm_sun_color * atm_sun_sky), clamp(pow(1.0 - c2, inv_sun_curve), 0.0, 1.0));
		}
		if (atm_glow > 0.0) {
			float s = max(sa, 0.0);
			float low = 1.0 - smoothstep(-0.05, 0.5, EYEDIR.y);
			float w = atm_glow * low * (0.55 * pow(s, 4.0) + 0.45 * pow(s, 40.0));
			sky = mix(sky, atm_glow_color, clamp(w, 0.0, 1.0));
		}
		// r4: the lowest 2 degrees of sky lead down to the far sea as the
		// depth fog draws it (the fog mixes in linear colour, at most
		// atm_fog_density), so there is no step at the horizontal.
		vec3 far_sea = mix(atm_far_sea, sky_horizon_color.rgb, atm_fog_density);
		sky = mix(sky, mix(far_sea, sky, smoothstep(0.0, 0.035, v_angle)), atm_horizon_blend);
		vec3 ground = mix(ground_bottom_color.rgb, ground_horizon_color.rgb, clamp(pow(1.0 + v_angle, inv_ground_curve), 0.0, 1.0));
		ground = mix(ground, far_sea, atm_horizon_blend);
		COLOR = mix(ground, sky, step(0.0, EYEDIR.y)) * exposure;
	}
	// The sun and moon discs and the stars, at infinity, in the view only
	// (not in the radiance cubemap: the light they add there is negligible).
	if (!AT_CUBEMAP_PASS && EYEDIR.y > -0.02) {
		// r5: the clouds, in the view only, so the ambient light and the
		// reflections (the radiance cubemap) do not change.
		vec4 cl = vec4(0.0);
		if (atm_cloud_cover > 0.0 && EYEDIR.y > 0.087) {
			cl = atm_clouds(EYEDIR);
			atm_cloud = cl.a;
		}
		vec3 add = vec3(0.0);
		if (atm_sun_disc > 0.0) {
			vec3 sd = (!atm_on && LIGHT0_ENABLED) ? LIGHT0_DIRECTION : atm_sun_dir;
			float r = length(EYEDIR - sd) / atm_sun_radius;
			if (r < 1.0) {
				add += atm_sun_color * atm_sun_disc * (1.0 - smoothstep(0.8, 1.0, r)) * (1.0 - atm_cloud);
			}
		}
		if (atm_moon > 0.0) {
			vec3 md = EYEDIR - atm_moon_dir;
			float mr = length(md);
			if (mr < atm_moon_radius * 1.25) {
				vec3 t1 = normalize(cross(atm_moon_dir, vec3(0.0, 1.0, 0.0)) + vec3(1e-6, 0.0, 0.0));
				vec3 t2 = cross(atm_moon_dir, t1);
				vec2 p = vec2(dot(md, t1), dot(md, t2)) / atm_moon_radius;
				float n = 0.6 * atm_value_noise(p * 3.1 + vec2(1.7, 4.3)) + 0.4 * atm_value_noise(p * 7.3 + vec2(9.2, 2.1));
				float mott = 0.70 + 0.30 * smoothstep(0.35, 0.7, n);
				add += atm_moon_color * atm_moon * mott * (1.0 - smoothstep(0.85, 1.0, length(p))) * (1.0 - atm_cloud);
			}
			add += atm_moon_color * atm_moon * 0.035 * exp(-mr / 0.05);
		}
		if (atm_stars > 0.0 && EYEDIR.y > 0.0) {
			float st = atm_star_field(EYEDIR) * atm_stars * smoothstep(0.0, 0.1, EYEDIR.y) * (1.0 - atm_cloud);
			add += vec3(0.85, 0.9, 1.0) * st;
		}
		COLOR += add * exposure;
		if (atm_cloud > 0.0) {
			COLOR = mix(COLOR, cl.rgb * exposure, atm_cloud);
		}
	}
}
)";

// V3D-14 r7 (6.11): the low-lying fog and the sky's haze, one pass over the
// whole view after the opaque scene (a transparent full-view triangle pair,
// not a plane in the world): each pixel's world position from the depth
// buffer, per eye, and the fog along the eye's ray through a layer whose top
// is `top` (world y): density `density` per metre below the top, falling by e
// every `falloff` metres above it, nothing within `clear_near` of the eye and
// a ramp of `ramp` metres after it. A function of world positions only, so it
// stays on the ground when the head moves. Sky pixels (depth at the far
// plane) also take the haze: `sky_haze` at the horizon, SKY_HAZE_TOP of it
// at the zenith.
constexpr const char* LOW_FOG_SHADER = R"(shader_type spatial;
render_mode unshaded, blend_mix, depth_draw_never, depth_test_disabled, cull_disabled, fog_disabled, shadows_disabled;

uniform sampler2D depth_tex : hint_depth_texture, filter_nearest;
uniform vec3 fog_colour : source_color = vec3(0.6);
uniform float density = 0.0;
uniform float top = 0.0;
uniform float falloff = 5.0;
uniform float clear_near = 6.0;
uniform float ramp = 14.0;
uniform float max_alpha = 0.92;
uniform float sky_haze = 0.0;
uniform float sky_haze_top = 0.4;
uniform float horizon_dip = 0.01;
uniform float horizon_span = 0.10;

void vertex() {
	POSITION = vec4(VERTEX.xy, 1.0, 1.0);
}

// The integral of min(1, exp(-(y - top) / falloff)) along s in [a, b] of the
// ray y = c + s k.
float layer_path(float c, float k, float a, float b) {
	if (b <= a) {
		return 0.0;
	}
	if (abs(k) < 1e-4) {
		return (b - a) * exp(-max(c - top, 0.0) / falloff);
	}
	float st = (top - c) / k;
	float lo_a; float lo_b; float hi_a; float hi_b;
	if (k > 0.0) {
		lo_a = a; lo_b = clamp(st, a, b); hi_a = lo_b; hi_b = b;
	} else {
		hi_a = a; hi_b = clamp(st, a, b); lo_a = hi_b; lo_b = b;
	}
	float e1 = exp(-max(c + hi_a * k - top, 0.0) / falloff);
	float e2 = exp(-max(c + hi_b * k - top, 0.0) / falloff);
	return (lo_b - lo_a) + falloff / abs(k) * abs(e1 - e2);
}

void fragment() {
	float depth = textureLod(depth_tex, SCREEN_UV, 0.0).r;
	vec4 v = INV_PROJECTION_MATRIX * vec4(SCREEN_UV * 2.0 - 1.0, depth, 1.0);
	vec3 view = v.xyz / v.w;
	bool sky = depth <= 0.0;
	vec3 dir = normalize((INV_VIEW_MATRIX * vec4(view, 0.0)).xyz);
	vec3 eye = INV_VIEW_MATRIX[3].xyz;
	float dist = sky ? 6000.0 : length(view);
	float a = 0.0;
	if (density > 0.0) {
		// the ramp: full density from clear_near + ramp, linear before it
		// (the integral of the ramp is half its length at the mean density)
		float s0 = clear_near;
		float s1 = clear_near + ramp;
		float p = 0.5 * layer_path(eye.y, dir.y, s0, min(dist, s1)) * clamp((min(dist, s1) - s0) / ramp, 0.0, 1.0)
			+ layer_path(eye.y, dir.y, s1, dist);
		a = 1.0 - exp(-density * p);
	}
	if (sky && sky_haze > 0.0) {
		float h = sky_haze * mix(sky_haze_top, 1.0, exp(-max(dir.y, 0.0) / 0.25));
		a = 1.0 - (1.0 - a) * (1.0 - h);
	}
	if (sky && density > 0.0 && horizon_span > 0.0) {
		// r13 (Paul, 2026-12-17: a hard edge at the horizon): the far
		// ground just under the horizon lies in the layer along kilometres
		// of its ray, the sky just over it not at all, so the haze ended in
		// a line. The sky takes the haze of a ray horizon_dip under the
		// horizontal (as far as the sky), fading out over horizon_span of
		// dir.y above it.
		vec3 hd = normalize(vec3(dir.x, -horizon_dip, dir.z));
		float hp = 0.5 * layer_path(eye.y, hd.y, clear_near, clear_near + ramp) + layer_path(eye.y, hd.y, clear_near + ramp, dist);
		float ah = 1.0 - exp(-density * hp);
		a = max(a, ah * (1.0 - smoothstep(0.0, horizon_span, dir.y)));
	}
	ALBEDO = fog_colour;
	ALPHA = min(a, max_alpha);
}
)";

}  // namespace

const char* atmosphere_sky_shader_code() noexcept { return SKY_SHADER; }
const char* low_fog_shader_code() noexcept { return LOW_FOG_SHADER; }

SkyUniforms sky_uniforms(const SkyState& s, bool stars_on, bool clouds_on) {
    SkyUniforms u;
    u.atm_on = !s.v3d13_sky;
    u.top = s.light.zenith;
    u.horizon = s.light.horizon;
    const std::array<double, 3> d = light_direction(s.sun);
    u.sun_toward = {-d[0], -d[1], -d[2]};
    u.moon_toward = {d[0], d[1], d[2]};
    u.sun_colour = s.light.sun_colour;
    u.sun_sky = s.light.sun_energy;
    u.sun_disc = SUN_DISC_BRIGHTNESS * s.sun_disc;
    u.glow = GLOW_STRENGTH * s.glow;
    u.glow_colour = GLOW_COLOUR;
    u.moon = MOON_DISC_BRIGHTNESS * s.moon_disc;
    u.stars = stars_on ? s.stars : 0.0;
    // r5: the clouds' cover (part 4's weather will drive it) and their light.
    u.cloud_cover = clouds_on ? CLOUD_COVER_FAIR : 0.0;
    u.cloud_threshold = cloud_threshold(u.cloud_cover);
    const double e = s.sun.elevation_deg;
    const double day = smoothstep01(-4.0, 2.0, e);
    const double sunlit = std::clamp(s.light.sun_energy / 0.83, 0.0, 1.0);
    const double moonlit = s.moon_energy / MOON_ENERGY;
    const Rgb& hz = s.light.horizon;
    for (std::size_t i = 0; i < 3; ++i) {
        const double lit_day = s.light.sun_colour[i] * (0.55 + 0.43 * sunlit);
        const double lit_night = hz[i] * 1.15 + MOON_COLOUR[i] * 0.12 * moonlit;
        double lit = lit_night + (lit_day - lit_night) * day;
        lit += (GLOW_COLOUR[i] - lit) * 0.5 * s.glow;
        u.cloud_lit[i] = std::clamp(lit, 0.0, 1.0);
        u.cloud_shade[i] = std::clamp(hz[i] * 0.6 + s.light.zenith[i] * 0.3, 0.0, 1.0);
        u.cloud_haze[i] = hz[i];
    }
    // Toward the light that lights them: the sun while it casts, else the moon.
    const std::array<double, 3> toward = s.sun_casts ? u.sun_toward : u.moon_toward;
    const double len = std::sqrt(toward[0] * toward[0] + toward[2] * toward[2]);
    if (len > 1e-9) {
        u.cloud_light = {toward[0] / len, toward[2] / len};
    }
    return u;
}

double cloud_threshold(double cover) noexcept {
    // (cover, threshold) measured on the shader's noise at full detail (r6:
    // five octaves; p2/scripts/cover2.py, 2.6 million samples).
    static constexpr std::array<std::array<double, 2>, 15> T = {{{0.0, 1.0},
                                                                {0.014, 0.7407},
                                                                {0.033, 0.7066},
                                                                {0.067, 0.6719},
                                                                {0.119, 0.6375},
                                                                {0.191, 0.6031},
                                                                {0.282, 0.5685},
                                                                {0.386, 0.5344},
                                                                {0.498, 0.5000},
                                                                {0.610, 0.4659},
                                                                {0.715, 0.4316},
                                                                {0.763, 0.4144},
                                                                {0.850, 0.3779},
                                                                {0.950, 0.3127},
                                                                {1.0, 0.0}}};
    if (cover <= 0.0) {
        return 1.0;
    }
    for (std::size_t i = 0; i + 1 < T.size(); ++i) {
        if (cover <= T[i + 1][0]) {
            const double k = (cover - T[i][0]) / (T[i + 1][0] - T[i][0]);
            return T[i][1] + (T[i + 1][1] - T[i][1]) * k;
        }
    }
    return 0.0;
}

// --- 10.1 -----------------------------------------------------------------------------------

std::optional<LookV3d13> parse_look_v3d13(std::string_view list) {
    LookV3d13 l;
    if (list == "all") {
        l.sky = l.time = l.moods = l.wind = l.mist = l.weather = true;
        return l;
    }
    if (list.empty()) {
        return std::nullopt;
    }
    std::size_t pos = 0;
    while (pos <= list.size()) {
        const std::size_t comma = list.find(',', pos);
        const std::string_view item = list.substr(pos, comma == std::string_view::npos ? std::string_view::npos : comma - pos);
        if (item == "sky") {
            l.sky = true;
        } else if (item == "time") {
            l.time = true;
        } else if (item == "moods") {
            l.moods = true;
        } else if (item == "wind") {
            l.wind = true;
        } else if (item == "mist") {
            l.mist = true;
        } else if (item == "weather") {
            l.weather = true;
        } else {
            return std::nullopt;
        }
        if (comma == std::string_view::npos) {
            break;
        }
        pos = comma + 1;
    }
    return l;
}

bool atmosphere_env_off(std::string_view value) noexcept { return value == "off"; }

std::optional<ShadowFilter> parse_shadow_filter(std::string_view text) noexcept {
    if (text == "auto") {
        return ShadowFilter::automatic;
    }
    if (text == "soft") {
        return ShadowFilter::soft;
    }
    if (text == "hard") {
        return ShadowFilter::hard;
    }
    return std::nullopt;
}

std::optional<bool> shadow_filter_hard(ShadowFilter f, [[maybe_unused]] bool stereo) noexcept {
    switch (f) {
        case ShadowFilter::soft:
            return false;
        case ShadowFilter::hard:
            return true;
        case ShadowFilter::automatic:
            break;
    }
    return std::nullopt;  // V3D-14 6.13: the project's soft filter, flat and in stereo
}

// --- 10.4 -----------------------------------------------------------------------------------

std::string atmosphere_status_line(const AtmosphereStatus& s) {
    if (s.look.all()) {
        return "atmosphere: V3D-13 (--look-v3d13 all)";
    }
    std::string out = "atmosphere: time " + time_text(s.minutes);
    if (s.look.time) {
        out += " as V3D-13 (--look-v3d13 time)";
    } else {
        const SunAngles a = sun_angles_shown(s.minutes);
        long az = std::lround(a.azimuth_deg);
        if (az >= 360) {
            az -= 360;
        }
        const long el = std::lround(a.elevation_deg);
        out += " (";
        if (const char* name = time_preset_name(s.minutes)) {
            out += name;
            out += ", ";
        }
        out += "sun " + std::to_string(az) + "/" + std::to_string(el == 0 ? 0L : el) + ")";
        if (s.light_v3d06) {
            out += ", light V3D-06 (the time does not move the sun)";
        }
    }
    if (!s.weather.empty()) {
        out += ", " + s.weather;
    }
    if (!s.wind_mist.empty()) {
        out += ", " + s.wind_mist;
    }
    if (s.look.sky) {
        out += "; sky as V3D-13";
    }
    if (!s.moods.empty()) {
        out += "; " + s.moods;
    }
    if (s.fog_on) {
        out += "; fog depth to " + std::to_string(std::lround(s.fog_end_m)) + " m";
    } else {
        out += "; fog off";
    }
    return out;
}

double cover_luma_cap(int kind, const std::array<double, 3>& mean_lin) noexcept {
    if (kind < 0 || static_cast<std::size_t>(kind) >= COVER_LUMA_CAP.size()) {
        return 0.0;
    }
    return COVER_LUMA_CAP[static_cast<std::size_t>(kind)] * (0.2126 * mean_lin[0] + 0.7152 * mean_lin[1] + 0.0722 * mean_lin[2]);
}

}  // namespace unmapped::terrain
