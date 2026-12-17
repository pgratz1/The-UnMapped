// Spec V3D-14 6.14 (r9): fairy motes and the world anchoring they use
// (motes.hpp). No Godot types.

#include "terrain/motes.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <string>

#include "terrain/vegetation.hpp"

namespace unmapped::terrain {

namespace {

std::int64_t floor_div(std::int64_t a, std::int64_t b) noexcept {
    const std::int64_t q = a / b;
    return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q;
}

// Linear and truncating between (lo, 0) and (hi, 1000), clamped; hi < lo
// runs the other way.
int ramp_permille(std::int64_t v, std::int64_t lo, std::int64_t hi) noexcept {
    if (lo < hi) {
        if (v <= lo) {
            return 0;
        }
        if (v >= hi) {
            return 1000;
        }
        return static_cast<int>((v - lo) * 1000 / (hi - lo));
    }
    if (v >= lo) {
        return 0;
    }
    if (v <= hi) {
        return 1000;
    }
    return static_cast<int>((lo - v) * 1000 / (lo - hi));
}

float unit16(std::uint64_t bits) noexcept { return static_cast<float>(bits & 0xFFFFu) / 65536.0f; }

}  // namespace

// --- Anchoring ------------------------------------------------------------------------------

AnchorCell anchor_head_cell(std::int64_t x_mm, std::int64_t z_mm, int n) noexcept {
    const std::int64_t N = n;
    const std::int64_t hi = std::max<std::int64_t>(0, N - 1);
    AnchorCell c;
    c.x = static_cast<int>(std::clamp<std::int64_t>(floor_div(x_mm + 8000 * N + 8000, ANCHOR_CELL_MM), 0, hi));
    c.y = static_cast<int>(std::clamp<std::int64_t>(floor_div(z_mm + 8000 * N + 8000, ANCHOR_CELL_MM), 0, hi));
    return c;
}

std::vector<AnchorCell> anchor_cells(AnchorCell c, int reach, int n) {
    std::vector<AnchorCell> out;
    for (int y = c.y - reach; y <= c.y + reach; ++y) {
        for (int x = c.x - reach; x <= c.x + reach; ++x) {
            if (x >= 0 && y >= 0 && x < n && y < n) {
                out.push_back(AnchorCell{x, y});
            }
        }
    }
    return out;
}

std::uint64_t anchor_key(std::uint64_t kind_key, AnchorCell c, std::uint32_t id) noexcept {
    const std::uint64_t cell = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(c.x)) << 32) | static_cast<std::uint32_t>(c.y);
    return mix64(mix64(kind_key ^ cell) ^ id);
}

std::array<std::int64_t, 2> anchor_offset_mm(std::uint64_t key) noexcept {
    return {static_cast<std::int64_t>(((key & 0xFFFFu) * 16000u) >> 16), static_cast<std::int64_t>((((key >> 16) & 0xFFFFu) * 16000u) >> 16)};
}

std::int64_t anchor_corner_mm(int i, int n) noexcept { return ANCHOR_CELL_MM * i - 8000 * static_cast<std::int64_t>(n) - 8000; }

// --- Clock ------------------------------------------------------------------------------------

double stage_clock(ClockRun run, std::optional<double> fixed, double since_open_s, std::uint64_t frame) noexcept {
    if (fixed) {
        return *fixed;
    }
    switch (run) {
        case ClockRun::interactive:
            return since_open_s;
        case ClockRun::frames:
            return static_cast<double>(frame) / 90.0;
        case ClockRun::frozen:
            break;
    }
    return 0.0;
}

std::optional<double> parse_wind_time(std::string_view text) {
    double v = 0.0;
    const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), v, std::chars_format::fixed);
    if (text.empty() || ec != std::errc() || ptr != text.data() + text.size() || !(v >= 0.0 && v <= 3600.0)) {
        return std::nullopt;
    }
    return v;
}

// --- Motes -------------------------------------------------------------------------------------

int firefly_time_permille(double sun_elevation_deg) noexcept {
    const auto e = static_cast<std::int64_t>(std::llround(sun_elevation_deg * 100.0));
    return ramp_permille(e, 600, -800);
}

int sparkle_time_permille(double sun_elevation_deg) noexcept {
    const auto e = static_cast<std::int64_t>(std::llround(sun_elevation_deg * 100.0));
    return ramp_permille(e, 200, 1400);
}

MoteCaps mote_caps(double sun_elevation_deg) noexcept {
    return MoteCaps{FIREFLY_PER_CELL * firefly_time_permille(sun_elevation_deg) / 1000,
                    SPARKLE_PER_CELL * sparkle_time_permille(sun_elevation_deg) / 1000};
}

int mote_draw(std::uint64_t key) noexcept { return static_cast<int>(((key >> 32) * 1000u) >> 32); }

bool mote_exists(std::uint64_t key, int weight) noexcept { return mote_draw(key) < weight; }

void cell_motes(AnchorCell c, int n, const MoteCaps& caps, const WeightAt& weight_at, std::vector<Mote>& out) {
    const std::int64_t x0 = anchor_corner_mm(c.x, n);
    const std::int64_t z0 = anchor_corner_mm(c.y, n);
    for (const MoteKind kind : {MoteKind::firefly, MoteKind::sparkle}) {
        const bool fly = kind == MoteKind::firefly;
        const int cap = fly ? caps.firefly : caps.sparkle;
        for (int id = 0; id < cap; ++id) {
            const std::uint64_t key = anchor_key(fly ? FIREFLY_KEY : SPARKLE_KEY, c, static_cast<std::uint32_t>(id));
            const std::array<std::int64_t, 2> off = anchor_offset_mm(key);
            const std::int64_t x = x0 + off[0];
            const std::int64_t z = z0 + off[1];
            if (!mote_exists(key, weight_at(x, z))) {
                continue;
            }
            Mote m;
            m.cell = c;
            m.id = static_cast<std::uint32_t>(id);
            m.kind = kind;
            m.x_mm = x;
            m.z_mm = z;
            const auto h = static_cast<int>((((key >> 48) & 0xFFFFu) * static_cast<std::uint64_t>(fly ? FIREFLY_SPAN_MM : SPARKLE_SPAN_MM)) >> 16);
            m.height_mm = (fly ? FIREFLY_LOW_MM : SPARKLE_LOW_MM) + h;
            const std::uint64_t p = mix64(key ^ 0x70686173655F6B31ull);  // "phase_k1"
            m.phase = {unit16(p), unit16(p >> 16), unit16(p >> 32)};
            out.push_back(m);
        }
    }
}

std::vector<Mote> motes_near(AnchorCell head, int n, const MoteCaps& caps, const WeightAt& weight_at) {
    std::vector<Mote> out;
    if (caps.firefly == 0 && caps.sparkle == 0) {
        return out;
    }
    for (const AnchorCell& c : anchor_cells(head, MOTE_REACH_CELLS, n)) {
        cell_motes(c, n, caps, weight_at, out);
    }
    return out;
}

int FairyKernelCache::get(const MoodField& f, int x, int y, int radius_m) {
    for (const Entry& e : entries_) {
        if (e.x == x && e.y == y && e.r == radius_m) {
            return e.k;
        }
    }
    const int k = mood_kernel(f, x, y, radius_m)[mi(Mood::fairy_standin)];
    if (entries_.size() >= CAPACITY) {
        entries_.erase(entries_.begin());
    }
    entries_.push_back(Entry{x, y, radius_m, k});
    return k;
}

int fairy_weight_at(const MoodField& f, FairyKernelCache& cache, std::int64_t x_mm, std::int64_t z_mm, int radius_m) {
    if (!f.faeries || f.n < 2) {
        return 0;
    }
    const MoodCell c = mood_cell(x_mm, z_mm, f.n);
    constexpr std::int64_t S = 16000;
    const std::int64_t k00 = cache.get(f, c.i0, c.j0, radius_m);
    const std::int64_t k10 = cache.get(f, c.i0 + 1, c.j0, radius_m);
    const std::int64_t k01 = cache.get(f, c.i0, c.j0 + 1, radius_m);
    const std::int64_t k11 = cache.get(f, c.i0 + 1, c.j0 + 1, radius_m);
    return static_cast<int>((k00 * (S - c.fx) * (S - c.fz) + k10 * c.fx * (S - c.fz) + k01 * (S - c.fx) * c.fz + k11 * c.fx * c.fz) / (S * S));
}

namespace {

constexpr const char* MOTES_SHADER = R"(shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_disabled, fog_disabled, shadows_disabled, skip_vertex_transform;

// V3D-14 6.14: fairy motes. Each instance is a mote at a fixed world place
// (its transform's origin, deterministic from its cell and id); the wander
// and the blink are functions of the stage clock and its phases (custom
// data: kind, three phases), so it is world-anchored and the same in both
// eyes. A camera-facing quad per eye around one world point.
global uniform float unmapped_wind_time;
global uniform vec3 unmapped_camera;
uniform float radius = 24.0;
uniform float fade = 6.0;
uniform float near_cut = 0.5;
uniform float near_full = 1.0;
uniform float min_angle = 0.0011;
uniform vec3 firefly_colour : source_color = vec3(0.8, 1.0, 0.22);
uniform vec3 sparkle_colour : source_color = vec3(0.92, 0.95, 1.0);
uniform float firefly_gain = 2.2;
uniform float sparkle_gain = 1.4;
uniform float firefly_size = 0.06;
uniform float sparkle_size = 0.04;
uniform float fog_density = 0.0;
uniform float fog_top = 0.0;
uniform float fog_falloff = 5.0;
uniform float fog_clear = 6.0;
uniform float fog_ramp = 14.0;
uniform float fog_max = 0.92;

varying vec3 tint;
varying vec2 quad;

// The low-fog pass's integral (6.11), to the mote's distance.
float layer_path(float c, float k, float a, float b) {
	if (b <= a) {
		return 0.0;
	}
	if (abs(k) < 1e-4) {
		return (b - a) * exp(-max(c - fog_top, 0.0) / fog_falloff);
	}
	float st = (fog_top - c) / k;
	float lo_a; float lo_b; float hi_a; float hi_b;
	if (k > 0.0) {
		lo_a = a; lo_b = clamp(st, a, b); hi_a = lo_b; hi_b = b;
	} else {
		hi_a = a; hi_b = clamp(st, a, b); lo_a = hi_b; lo_b = b;
	}
	float e1 = exp(-max(c + hi_a * k - fog_top, 0.0) / fog_falloff);
	float e2 = exp(-max(c + hi_b * k - fog_top, 0.0) / fog_falloff);
	return (lo_b - lo_a) + fog_falloff / abs(k) * abs(e1 - e2);
}

void vertex() {
	vec4 cd = INSTANCE_CUSTOM;
	float t = unmapped_wind_time;
	float tau = 6.2831853;
	bool fly = cd.x < 0.5;
	vec3 base = MODEL_MATRIX[3].xyz;
	vec3 off;
	float glow;
	if (fly) {
		// wander: slow loops of 9 to 23 s, about 0.3 m/s
		float w1 = tau / (11.0 + 8.0 * cd.y);
		float w2 = tau / (9.0 + 6.0 * cd.z);
		float w3 = tau / (13.0 + 10.0 * cd.w);
		off = vec3(0.55 * sin(t * w1 + tau * cd.z) + 0.25 * sin(t * w2 * 1.7 + tau * cd.w),
			0.22 * sin(t * w3 + tau * cd.y),
			0.55 * cos(t * w1 * 0.83 + tau * cd.w) + 0.25 * cos(t * w2 * 1.3 + tau * cd.y));
		// blink: its own period of 3.5 to 7.5 s, lit about two fifths of it
		float ph = fract(t / (3.5 + 4.0 * cd.w) + cd.y);
		glow = smoothstep(0.0, 0.12, ph) * (1.0 - smoothstep(0.34, 0.52, ph));
	} else {
		// drift: 0.45 m loops of 17 to 30 s
		off = vec3(0.45 * sin(t * tau / (17.0 + 9.0 * cd.y) + tau * cd.z),
			0.30 * sin(t * tau / (23.0 + 7.0 * cd.z) + tau * cd.w),
			0.45 * cos(t * tau / (19.0 + 8.0 * cd.w) + tau * cd.y));
		// twinkle: a soft peak every 2.5 to 5 s over a faint glint
		float s = 0.5 + 0.5 * sin(t * tau / (2.5 + 2.5 * cd.z) + tau * cd.w);
		float s2 = s * s;
		glow = 0.3 + 0.7 * s2 * s2 * s2;
	}
	vec3 c = base + off;
	float d = distance(c, unmapped_camera);
	float a = (1.0 - smoothstep(radius - fade, radius, d)) * smoothstep(near_cut, near_full, d);
	if (fog_density > 0.0) {
		vec3 dir = (c - unmapped_camera) / max(d, 1e-3);
		float s0 = fog_clear;
		float s1 = fog_clear + fog_ramp;
		float p = 0.5 * layer_path(unmapped_camera.y, dir.y, s0, min(d, s1)) * clamp((min(d, s1) - s0) / fog_ramp, 0.0, 1.0)
			+ layer_path(unmapped_camera.y, dir.y, s1, d);
		a *= 1.0 - min(1.0 - exp(-fog_density * p), fog_max);
	}
	float world = fly ? firefly_size : sparkle_size;
	vec3 vc = (VIEW_MATRIX * vec4(c, 1.0)).xyz;
	// never smaller than min_angle (no sub-pixel flicker), the same light spread wider
	float size = max(world, max(-vc.z, 0.0) * min_angle);
	float b = a * glow * (world * world) / (size * size);
	tint = (fly ? firefly_colour * firefly_gain : sparkle_colour * sparkle_gain) * b;
	quad = VERTEX.xy * 2.0;
	VERTEX = vc + vec3(VERTEX.xy * (b > 0.0005 ? size : 0.0), 0.0);
}

void fragment() {
	float r2 = dot(quad, quad);
	ALBEDO = tint;
	ALPHA = exp(-r2 * 5.0) * (1.0 - smoothstep(0.7, 1.0, r2));
}
)";

}  // namespace

const char* motes_shader_code() noexcept { return MOTES_SHADER; }

}  // namespace unmapped::terrain
