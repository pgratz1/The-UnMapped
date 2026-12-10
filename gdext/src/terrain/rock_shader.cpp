#include "terrain/rock_shader.hpp"

#include "terrain/ground_relief.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace unmapped::terrain {

namespace {

std::string fmt(double v) {
    char b[48];
    std::snprintf(b, sizeof b, "%.6f", v);
    return b;
}

// r14: how far (m) a crack of the widest half-width w reaches from its
// plane, core and shoulder, plus a margin: the coarse search reads a set's
// fine warp only within it.
double fissure_reach(float w) {
    return static_cast<double>(w) * (1.0 + static_cast<double>(FISSURE_SHOULDER[0])) + static_cast<double>(FISSURE_SHOULDER[1]) + 0.02;
}

std::size_t count_of(std::string_view text, std::string_view what) {
    std::size_t n = 0;
    for (std::size_t at = text.find(what); at != std::string_view::npos; at = text.find(what, at + what.size())) {
        ++n;
    }
    return n;
}

}  // namespace

std::string rock_shader_functions(const RockShaderParams& p) {
    const double len = std::sqrt(static_cast<double>(p.dx) * p.dx + static_cast<double>(p.dz) * p.dz);
    const double dx = len > 0.0 ? p.dx / len : 1.0;
    const double dz = len > 0.0 ? p.dz / len : 0.0;
    const double ox = static_cast<double>(p.seed % 977u) * 0.731;
    const double oz = static_cast<double>((p.seed / 977u) % 983u) * 0.587;
    std::string s;
    s += std::string(ROCK_SHADER_MARK) + ": functions (spec V3D-13 4.8)\n";
    s += "const float UNM_DIP = " + fmt(static_cast<double>(p.dip_pm) / 1000.0) + ";\n";
    s += "const vec2 UNM_DIR = vec2(" + fmt(dx) + ", " + fmt(dz) + ");\n";
    s += "const vec2 UNM_OFF = vec2(" + fmt(ox) + ", " + fmt(oz) + ");\n";
    // Fissures (4.8 r13): the strike (the joints' normal), the horizontal dip
    // direction and up (their in-plane axes).
    const double es[3] = {dz == 0.0 ? 0.0 : -dz, 0.0, dx};
    const double dh[3] = {dx, 0.0, dz};
    const double up[3] = {0.0, 1.0, 0.0};
    // r13: the cross cracks' planes at FISSURE_CROSS_ANGLE_DEG to the joints'
    // (a sign per world): normal CN, horizontal in-plane axis CU.
    const double ca = static_cast<double>(FISSURE_CROSS_ANGLE_DEG) * 3.141592653589793 / 180.0 * ((p.seed >> 7) % 2u == 0u ? 1.0 : -1.0);
    const double cn[3] = {std::cos(ca) * es[0] + std::sin(ca) * dh[0], 0.0, std::cos(ca) * es[2] + std::sin(ca) * dh[2]};
    const double cu[3] = {-std::sin(ca) * es[0] + std::cos(ca) * dh[0], 0.0, -std::sin(ca) * es[2] + std::cos(ca) * dh[2]};
    auto v3 = [](const double* v) { return "vec3(" + fmt(v[0]) + ", " + fmt(v[1]) + ", " + fmt(v[2]) + ")"; };
    auto f3 = [](const float* v) {
        return "vec3(" + fmt(static_cast<double>(v[0])) + ", " + fmt(static_cast<double>(v[1])) + ", " + fmt(static_cast<double>(v[2])) + ")";
    };
    s += "const vec3 UNM_ES = " + v3(es) + ";\n";
    s += "const vec3 UNM_DH = " + v3(dh) + ";\n";
    s += "const vec3 UNM_UP = " + v3(up) + ";\n";
    s += "const vec3 UNM_CN = " + v3(cn) + ";\n";
    s += "const vec3 UNM_CU = " + v3(cu) + ";\n";
    s += "const vec3 UNM_FOFF = vec3(" + fmt(ox * 13.0) + ", 0.0, " + fmt(oz * 11.0) + ");\n";
    char cell[1024];
    std::snprintf(cell, sizeof cell,
                  "const vec4 UNM_FBAND = vec4(%.2f, %.2f, %.2f, %.2f);\nconst vec3 UNM_FKEEP = vec3(%.2f, %.2f, %.2f);\n"
                  "const vec4 UNM_FWD = vec4(%.2f, %.2f, %.2f, %.2f);\nconst vec2 UNM_FWP = vec2(%.2f, %.2f);\nconst vec3 UNM_FWC = vec3(%.2f, %.2f, %.2f);\n"
                  "const float UNM_FAREA = %.6f;\nconst vec2 UNM_FEMPTY = vec2(%.2f, %.2f);\n"
                  "const vec2 UNM_FIS_ANG = vec2(%.2f, %.2f);\nconst float UNM_NZ_INV = %.6f;\n"
                  "const vec2 UNM_FHW_D = vec2(%.3f, %.3f);\nconst vec2 UNM_FHW_P = vec2(%.3f, %.3f);\nconst vec2 UNM_FHW_C = vec2(%.3f, %.3f);\n"
                  "const vec3 UNM_FSHOULDER = vec3(%.2f, %.3f, %.2f);\nconst vec2 UNM_FSHADE = vec2(%.2f, %.2f);\nconst vec3 UNM_FREACH = vec3(%.2f, %.2f, %.2f);\n",
                  static_cast<double>(FISSURE_JOINT_BAND), static_cast<double>(FISSURE_PARALLEL_BAND), static_cast<double>(FISSURE_CROSS_BAND),
                  static_cast<double>(FISSURE_CROSS_PIECE), static_cast<double>(FISSURE_JOINT_KEEP), static_cast<double>(FISSURE_PARALLEL_KEEP),
                  static_cast<double>(FISSURE_CROSS_KEEP), static_cast<double>(FISSURE_JOINT_WARP[0]), static_cast<double>(FISSURE_JOINT_WARP[1]),
                  static_cast<double>(FISSURE_JOINT_WARP[2]), static_cast<double>(FISSURE_JOINT_WARP[3]), static_cast<double>(FISSURE_PARALLEL_WARP[0]),
                  static_cast<double>(FISSURE_PARALLEL_WARP[1]), static_cast<double>(FISSURE_CROSS_WARP[0]), static_cast<double>(FISSURE_CROSS_WARP[1]),
                  static_cast<double>(FISSURE_CROSS_WARP[2]), 1.0 / static_cast<double>(FISSURE_AREA_SCALE), static_cast<double>(FISSURE_AREA_EMPTY[0]),
                  static_cast<double>(FISSURE_AREA_EMPTY[1]), static_cast<double>(FISSURE_ANGLE_FADE[0]), static_cast<double>(FISSURE_ANGLE_FADE[1]),
                  1.0 / FISSURE_NOISE_CELLS, static_cast<double>(FISSURE_MAJOR_HALF_WIDTH[0]), static_cast<double>(FISSURE_MAJOR_HALF_WIDTH[1]),
                  static_cast<double>(FISSURE_MINOR_HALF_WIDTH[0]), static_cast<double>(FISSURE_MINOR_HALF_WIDTH[1]),
                  static_cast<double>(FISSURE_CROSS_HALF_WIDTH[0]), static_cast<double>(FISSURE_CROSS_HALF_WIDTH[1]), static_cast<double>(FISSURE_SHOULDER[0]),
                  static_cast<double>(FISSURE_SHOULDER[1]), static_cast<double>(FISSURE_SHOULDER[2]), static_cast<double>(FISSURE_SHOULDER_SHADE[0]),
                  static_cast<double>(FISSURE_SHOULDER_SHADE[1]), fissure_reach(FISSURE_MAJOR_HALF_WIDTH[1]), fissure_reach(FISSURE_MINOR_HALF_WIDTH[1]),
                  fissure_reach(FISSURE_CROSS_HALF_WIDTH[1]));
    s += cell;
    s += "const vec3 UNM_FDEEP = " + f3(FISSURE_DEEP_ALBEDO) + ";\n";
    s += "const vec3 UNM_FMINPX = " + f3(FISSURE_MIN_PX) + ";\n";
    s += "const vec2 UNM_FPXFADE = vec2(" + fmt(static_cast<double>(FISSURE_PX_FADE[0])) + ", " + fmt(static_cast<double>(FISSURE_PX_FADE[1])) + ");\n";
    s += "uniform sampler2D " + std::string(FISSURE_NOISE_PARAM) + " : filter_linear, repeat_enable;\n";
    s += "const float UNM_NZ_SIZE = " + std::to_string(FISSURE_NOISE_SIZE) + ".0;\nconst int UNM_NZ_MASK = " + std::to_string(FISSURE_NOISE_SIZE - 1) + ";\n";
    s += R"(float unm_h21(vec2 c) {
	uvec2 q = uvec2(ivec2(floor(c)) + ivec2(1048576));
	uint h = (q.x * 1597334677u) ^ (q.y * 3812015801u);
	h = (h ^ (h >> 16u)) * 2246822519u;
	h ^= h >> 13u;
	return float(h) * (1.0 / 4294967296.0);
}
vec2 unm_g2(vec2 c) {
	float a = unm_h21(c) * 6.2831853;
	return vec2(cos(a), sin(a));
}
float unm_gnoise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = p - i;
	vec2 u = f * f * (3.0 - 2.0 * f);
	float a = dot(unm_g2(i), f);
	float b = dot(unm_g2(i + vec2(1.0, 0.0)), f - vec2(1.0, 0.0));
	float c = dot(unm_g2(i + vec2(0.0, 1.0)), f - vec2(0.0, 1.0));
	float d = dot(unm_g2(i + vec2(1.0, 1.0)), f - vec2(1.0, 1.0));
	return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}
// A line's darkness (0..1) at signed distance d of half-width w, widened to
// the pixel footprint px (same units) with its strength scaled down; and the
// groove's slope d(height)/d(|d|) per unit depth in .y.
vec2 unm_line(float d, float w, float px) {
	float we = max(w, px);
	float s = clamp(abs(d) / we, 0.0, 1.0);
	float k = w / we;
	return vec2((1.0 - s * s * (3.0 - 2.0 * s)) * k, 6.0 * s * (1.0 - s) / we * k);
}
// Ridged gradient-noise cracks on one plane; px: metres per pixel.
// r7 (4.7): the bilinear share of the rock kinds' textures (11, 15, 16, 17)
// over a pixel's four control words; continuous across cell edges.
bool unm_kind_id(uint id) {
	return id == 11u || id == 15u || id == 16u || id == 17u;
}
float unm_kind_share(uvec4 c, vec4 w) {
	float s = 0.0;
	for (int i = 0; i < 4; i++) {
		float bl = float(c[i] >> 14u & 0xFFu) * (1.0 / 255.0);
		s += w[i] * ((unm_kind_id(c[i] >> 27u & 0x1Fu) ? 1.0 - bl : 0.0) + (unm_kind_id(c[i] >> 22u & 0x1Fu) ? bl : 0.0));
	}
	return clamp(s, 0.0, 1.0);
}
// Fissures: a pcg hash of three integers, a hash of one, and the noise
// texture (value, d/dq, an independent value in .w) at q in noise cells.
vec3 unm_h3(vec3 c) {
	uvec3 v = uvec3(ivec3(c) + ivec3(1048576)) * 1664525u + 1013904223u;
	v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
	v ^= v >> 16u;
	v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
	return vec3(v) * (1.0 / 4294967296.0);
}
float unm_hj(float j, float salt) {
	uint h = uint(int(j) + 1048576) * 747796405u + uint(salt) * 2891336453u;
	h = (h ^ (h >> 16u)) * 2246822519u;
	h ^= h >> 13u;
	return float(h) * (1.0 / 4294967296.0);
}
vec4 unm_nz(vec2 q) {
	return textureLod(unm_fis_noise, q * UNM_NZ_INV, 0.0);
}
// r14: the same, filtered in the shader. The hardware's bilinear weights have
// 8 bits, so the area sample (a texel spans 40 m) moved a warp in steps of
// some 16 cm with jumps of centimetres: the stepped slices and saw-teeth of
// round 4 up close.
vec4 unm_nz_exact(vec2 q) {
	vec2 t = q * (UNM_NZ_INV * UNM_NZ_SIZE) - 0.5;
	vec2 f = fract(t);
	ivec2 a = ivec2(floor(t)) & ivec2(UNM_NZ_MASK);
	ivec2 b = (a + ivec2(1)) & ivec2(UNM_NZ_MASK);
	vec4 v0 = mix(texelFetch(unm_fis_noise, a, 0), texelFetch(unm_fis_noise, ivec2(b.x, a.y), 0), f.x);
	vec4 v1 = mix(texelFetch(unm_fis_noise, ivec2(a.x, b.y), 0), texelFetch(unm_fis_noise, b, 0), f.x);
	return mix(v0, v1, f.y);
}
// r13: the planes of a set near phase t (in bands): one plane in each band
// at 0.2 to 0.8 of it, a hashed share `keep` of them present. Returns the
// nearest present plane's signed distance (bands), the second's, and the
// nearest's index; `all` the nearest of every plane (signed distance, index):
// the edges of the joint blocks the cross cracks keep to.
vec3 unm_near(float t, float keep, float salt, out vec2 all) {
	float i = floor(t);
	vec3 r = vec3(1e9, 1e9, i);
	all = vec2(1e9, i);
	for (int k = -2; k <= 2; k++) {
		float j = i + float(k);
		float dd = t - (j + 0.2 + 0.6 * unm_hj(j, salt));
		if (abs(dd) < abs(all.x)) {
			all = vec2(dd, j);
		}
		if (unm_hj(j, salt + 101.0) < keep) {
			if (abs(dd) < abs(r.x)) {
				r.y = r.x;
				r.x = dd;
				r.z = j;
			} else if (abs(dd) < abs(r.y)) {
				r.y = dd;
			}
		}
	}
	return r;
}
// A pixel's width across a trace (m): the screen derivatives of the position
// along the across direction ua (r13; a pixel's longest footprint smeared a
// trace seen at a grazing angle into a soft band).
float unm_px_across(vec3 ua, vec3 dpx, vec3 dpy) {
	return max(max(abs(dot(ua, dpx)), abs(dot(ua, dpy))), 1e-5);
}
// r14 (round 5): one narrow crack. ds the signed distance (m along the
// surface), hw the core's half-width, on the trace's weight, ua the across
// direction, pxa a pixel across it (m). The dark core is the box |ds| < hw
// filtered by the pixel's box across the trace (exact coverage: smooth
// edges at any angle and distance, no steps); a soft darkened shoulder of
// UNM_FSHOULDER.x x hw + UNM_FSHOULDER.y m beyond it, whose dip tilts the
// normal a little towards the crack where it spans a few pixels. No
// parallax, no floor, no lip.
// r17 (round 6): mp.x the core's least width on screen (pixels): a core
// narrower than that is drawn that wide, still an exact coverage, at full
// darkness (round 5 let it thin and pale under a pixel, and the cracks
// vanished from the middle distance). mp.y 1 for the minor sets: at the
// least width their darkness follows the true width below a quarter of a
// pixel, so they fade sooner. Every set fades where a pixel across its
// trace exceeds UNM_FPXFADE (m): grazing views, where planes metres apart
// would merge into stripes. The shoulder only where it spans a pixel.
void unm_crack(float ds, float hw, float on, vec3 ua, float pxa, vec2 mp, inout float core, inout float sh, inout vec3 grad) {
	float sw = UNM_FSHOULDER.x * hw + UNM_FSHOULDER.y;
	float he = max(hw, 0.5 * mp.x * pxa);
	float ad = abs(ds);
	if (on <= 0.0 || ad > max(hw + sw, he) + pxa) {
		return;
	}
	float pf = 1.0 - smoothstep(UNM_FPXFADE.x, UNM_FPXFADE.y, pxa);
	float vis = on * pf;
	// Widened (wn 1 where the true core is at most half the least width):
	// the trace's weight only gates it, so a weak joint is not a grey hairline.
	float wn = clamp(he / max(hw, 1e-5) - 1.0, 0.0, 1.0);
	float dk = mix(1.0, clamp(8.0 * hw / pxa, 0.0, 1.0), mp.y);
	float c = clamp((min(ds + 0.5 * pxa, he) - max(ds - 0.5 * pxa, -he)) / pxa, 0.0, 1.0);
	core = max(core, c * mix(on, smoothstep(0.0, 0.35, on), wn) * pf * dk);
	float svis = vis * smoothstep(0.5, 1.5, sw / pxa);
	float sl = sw + pxa;
	float t = clamp((ad - max(hw - 0.5 * pxa, 0.0)) / sl, 0.0, 1.0);
	sh = max(sh, (1.0 - t) * (1.0 - t) * svis);
	// The shoulder's dip, UNM_FSHOULDER.z x its width deep: the height's slope.
	grad += ua * (sign(ds) * 2.0 * UNM_FSHOULDER.z * (1.0 - t) * sw / sl * svis * smoothstep(1.5, 4.0, sw / pxa));
}
float unm_cracks(vec2 uv, float px) {
	float n1 = unm_gnoise(uv * (1.0 / 1.6) + UNM_OFF);
	float n2 = unm_gnoise(uv * (1.0 / 0.5) + UNM_OFF.yx + vec2(7.3, 2.1));
	float m = smoothstep(-0.25, 0.05, unm_gnoise(uv * (1.0 / 6.0) + UNM_OFF * 0.5));
	float c1 = unm_line(n1, 0.022, px * 0.9 / 1.6).x;
	float c2 = unm_line(n2, 0.05, px * 0.9 / 0.5).x * 0.6;
	return max(c1, c2) * m;
}
)";
    return s;
}

std::string rock_shader_pixel_code(bool fissures) {
    std::string s;
    s += std::string(ROCK_SHADER_MARK) + ": pixel (spec V3D-13 4.8)\n";
    char fades[640];
    std::snprintf(fades, sizeof fades,
                  "\tconst vec2 unm_seam_fade = vec2(%.1f, %.1f);\n\tconst vec2 unm_joint_fade = vec2(%.1f, %.1f);\n"
                  "\tconst vec2 unm_crack_fade = vec2(%.1f, %.1f);\n\tconst vec2 unm_fis_near = vec2(%.1f, %.1f);\n"
                  "\tconst vec2 unm_fis_far = vec2(%.1f, %.1f);\n",
                  static_cast<double>(SEAM_FADE[0]), static_cast<double>(SEAM_FADE[1]), static_cast<double>(JOINT_FADE[0]),
                  static_cast<double>(JOINT_FADE[1]), static_cast<double>(CRACK_FADE[0]), static_cast<double>(CRACK_FADE[1]),
                  static_cast<double>(FISSURE_NEAR_FADE[0]), static_cast<double>(FISSURE_NEAR_FADE[1]),
                  static_cast<double>(FISSURE_FAR_FADE[0]), static_cast<double>(FISSURE_FAR_FADE[1]));
    s += fades;
    s += fissures ? "\tconst float unm_fis_end = unm_fis_far.y;\n" : "\tconst float unm_fis_end = 0.0;\n";
    s += R"(	// Derivatives outside any branch.
	vec2 unm_strike = vec2(-UNM_DIR.y, UNM_DIR.x);
	float unm_sig = v_vertex.y + UNM_DIP * dot(v_vertex.xz, UNM_DIR) + 3.5 * unm_gnoise(v_vertex.xz * (1.0 / 40.0) + UNM_OFF);
	float unm_sig_px = length(vec2(dFdx(unm_sig), dFdy(unm_sig)));
	vec3 unm_dpx = dFdx(v_vertex);
	vec3 unm_dpy = dFdy(v_vertex);
	float unm_px = max(length(unm_dpx), length(unm_dpy));
	float unm_dist = length(v_vertex - v_camera_pos);
	float unm_rock = 0.0;
	for (int i = 0; i < 4; i++) {
		ivec2 id = texture_ids[i];
		float r = ((id.x == 11 || id.x == 15 || id.x == 16) ? t_weights[i].x : 0.0) +
			((id.y == 11 || id.y == 15 || id.y == 16) ? t_weights[i].y : 0.0);
		unm_rock = max(unm_rock, r);
	}
	unm_rock = clamp(unm_rock, 0.0, 1.0);
	if (unm_rock > 0.01 && unm_dist < max(unm_seam_fade.y, unm_fis_end)) {
		float f_seam = 1.0 - smoothstep(unm_seam_fade.x, unm_seam_fade.y, unm_dist);
		float f_joint = 1.0 - smoothstep(unm_joint_fade.x, unm_joint_fade.y, unm_dist);
		float f_crack = 1.0 - smoothstep(unm_crack_fade.x, unm_crack_fade.y, unm_dist);
		// Seams: bedding lines 6 m apart, 40 % dropped, broken along strike;
		// r13: none where the surface lies near the bedding (a smear, not a line).
		vec3 g_sig = vec3(UNM_DIP * UNM_DIR.x, 1.0, UNM_DIP * UNM_DIR.y);
		float seam_ang = smoothstep(UNM_FIS_ANG.x, UNM_FIS_ANG.y, length(g_sig - w_normal * dot(g_sig, w_normal)) / length(g_sig));
		float s6 = unm_sig * (1.0 / 6.0);
		float cell = floor(s6 + 0.5);
		float d_seam = (s6 - cell) * 6.0 + 0.35 * unm_gnoise(v_vertex.xz * (1.0 / 3.0) + vec2(cell * 1.7, 0.0)) + 0.12 * unm_gnoise(v_vertex.xz * 1.1 + UNM_OFF);
		float along = dot(v_vertex.xz, unm_strike);
		float keep = step(0.4, unm_h21(vec2(cell, 17.0)));
		float brk = smoothstep(-0.05, 0.15, unm_gnoise(vec2(along * (1.0 / 9.0), cell * 3.1) + UNM_OFF));
		float w_seam = mix(0.06, 0.16, unm_h21(vec2(cell, 5.0))) * (0.6 + 0.8 * clamp(0.5 + unm_gnoise(vec2(along * 0.25, cell)), 0.0, 1.0));
		// r13: none up close either (10 to 25 m), where a seam's soft profile read as a smear.
		vec2 seam = unm_line(d_seam, w_seam, unm_sig_px) * (keep * brk * f_seam * seam_ang * smoothstep(10.0, 25.0, unm_dist));
		// Joints: vertical planes across the strike, 9 m apart, between two seams where a hash allows.
		float j9 = along * (1.0 / 9.0) + 0.37 * unm_gnoise(vec2(along * 0.05, unm_sig * 0.05) + UNM_OFF.yx);
		float jcell = floor(j9 + 0.5);
		float d_joint = (j9 - jcell) * 9.0;
		float jkeep = step(0.5, unm_h21(vec2(floor(s6) * 7.0 + 3.0, jcell)));
		// r11: with the fissures on, their joints replace these.
		vec2 joint = unm_line(d_joint, 0.04, unm_px) * (jkeep * f_joint * (unm_fis_end > 0.0 ? 0.0 : 1.0));
		// Cracks: triplanar on the drawn normal.
		float crack = 0.0;
		if (f_crack > 0.0) {
			vec3 tw = pow(abs(w_normal), vec3(4.0));
			tw /= max(tw.x + tw.y + tw.z, 1e-5);
			if (tw.y > 0.05) { crack += tw.y * unm_cracks(v_vertex.xz, unm_px); }
			if (tw.x > 0.05) { crack += tw.x * unm_cracks(v_vertex.zy + vec2(31.0, 0.0), unm_px); }
			if (tw.z > 0.05) { crack += tw.z * unm_cracks(v_vertex.xy + vec2(0.0, 57.0), unm_px); }
			crack *= f_crack;
		}
		// Fissures (r13): the joints to unm_fis_far, the parallel and cross
		// cracks to unm_fis_near, on solid rock only. Each set first finds its
		// nearest plane from its coarse warp and reads its fine warp only
		// where a groove can be.
		float fis_mul = 1.0;
		float fis_ao = 1.0;
		float fis_cv = 0.0;
		vec3 fis_grad = vec3(0.0);
		float fis_w = smoothstep(0.25, 0.8, unm_rock) * (1.0 - smoothstep(unm_fis_far.x, unm_fis_far.y, unm_dist));
		if (fis_w > 0.0 && unm_dist < unm_fis_end) {
			vec3 uf_p = v_vertex + UNM_FOFF;
			vec3 uf_n = w_normal;
			float uf_gentle = smoothstep(0.906, 0.94, uf_n.y);
			float uf_fine = 1.0 - smoothstep(0.3, 0.6, unm_px);  // the 2.2 m warp: none where it is under a pixel or two
			float uf_sh = 0.0;
			float uf_tone = 1.0;
			vec2 uf_all;
			// D, the joints: the area sample (direction drift, empty stretches) and 40 m.
			vec2 ud_q = vec2(dot(uf_p, UNM_DH), uf_p.y) + vec2(37.0, 11.0);
			vec4 ud_g = unm_nz_exact(ud_q * UNM_FAREA);
			vec4 ud_a = unm_nz_exact(ud_q * (1.0 / 40.0) + vec2(5.0, 3.0));
			float uf_area = smoothstep(UNM_FEMPTY.x, UNM_FEMPTY.y, ud_g.w);
			float ud_fc = UNM_FWD.x * ud_g.x + UNM_FWD.y * ud_a.x;
			vec2 ud_gc = (UNM_FWD.x * UNM_FAREA) * ud_g.yz + (UNM_FWD.y / 40.0) * ud_a.yz;
			float ud_pc = dot(uf_p, UNM_ES) + ud_fc;
			vec3 ud_G = UNM_ES + UNM_DH * ud_gc.x + UNM_UP * ud_gc.y;
			vec3 ud_Gs = ud_G - uf_n * dot(ud_G, uf_n);
			float ud_gl = sqrt(max(dot(ud_Gs, ud_Gs), 1e-6));
			vec3 ud_ua = ud_Gs / ud_gl;
			float ud_pxa = unm_px_across(ud_ua, unm_dpx, unm_dpy);
			vec3 ud_r = unm_near(ud_pc / UNM_FBAND.x, UNM_FKEEP.x, 1.0, uf_all);
			float ud_on = 0.0;
			float ud_str = smoothstep(0.17, 0.37, ud_a.w + 0.3 * (unm_hj(ud_r.z, 6.0) - 0.5)) * uf_area;
			float ud_ang = smoothstep(UNM_FIS_ANG.x, UNM_FIS_ANG.y, ud_gl / length(ud_G));
			// Nothing in an empty stretch, or where the joint has pinched out (but on gentle ground, whose pinch reads the 9 m noise).
			if (uf_area > 0.0 && (ud_str > 0.0 || uf_gentle > 0.0) && abs(ud_r.x) * UNM_FBAND.x < 1.0 + (UNM_FREACH.x + 2.0 * ud_pxa) * ud_gl) {
				// Near a joint: its fine warp, its trace.
				vec4 ud_b = unm_nz(ud_q * (1.0 / 9.0) + vec2(17.0, 5.0));
				vec4 ud_c = uf_fine > 0.0 ? unm_nz(ud_q * (1.0 / 2.2) + vec2(3.0, 29.0)) : vec4(0.0, 0.0, 0.0, 0.5);
				float ud_f = ud_fc + UNM_FWD.z * ud_b.x + UNM_FWD.w * uf_fine * ud_c.x;
				vec2 ud_gf = ud_gc + (UNM_FWD.z / 9.0) * ud_b.yz + (UNM_FWD.w * uf_fine / 2.2) * ud_c.yz;
				ud_G = UNM_ES + UNM_DH * ud_gf.x + UNM_UP * ud_gf.y;
				ud_Gs = ud_G - uf_n * dot(ud_G, uf_n);
				ud_gl = sqrt(max(dot(ud_Gs, ud_Gs), 1e-6));
				ud_ua = ud_Gs / ud_gl;
				ud_pxa = unm_px_across(ud_ua, unm_dpx, unm_dpy);
				ud_ang = smoothstep(UNM_FIS_ANG.x, UNM_FIS_ANG.y, ud_gl / length(ud_G));
				ud_r = unm_near((dot(uf_p, UNM_ES) + ud_f) / UNM_FBAND.x, UNM_FKEEP.x, 1.0, uf_all);
				float ud_pa = mix(ud_a.w, ud_b.w, uf_gentle);
				ud_str = smoothstep(0.17, 0.37, ud_pa + 0.3 * (unm_hj(ud_r.z, 6.0) - 0.5)) * uf_area;
				ud_on = ud_ang * ud_str * fis_w;
				vec3 ud_h = unm_h3(vec3(ud_r.z, 0.0, 1.0));
				float ud_hw = mix(UNM_FHW_D.x, UNM_FHW_D.y, ud_h.y * ud_h.y) * (0.7 + 0.6 * ud_c.w) * ud_str * sqrt(ud_str) * mix(1.0, 0.6, uf_gentle);
				unm_crack(ud_r.x * UNM_FBAND.x / ud_gl, ud_hw, ud_on, ud_ua, ud_pxa, vec2(UNM_FMINPX.x, 0.0), fis_cv, uf_sh, fis_grad);
			}
			// Block relief: the blocks either side of a joint differ in tone and
			// tilt; none midway between two joints, on flat ground or where the
			// joint is gone.
			{
				float wb = smoothstep(0.0, 0.35, abs(ud_r.y) - abs(ud_r.x)) * (1.0 - smoothstep(0.6, 1.0, abs(ud_r.x))) * ud_ang * fis_w *
					smoothstep(0.0, 0.4, ud_str) * (1.0 - uf_gentle);
				vec3 hb = unm_h3(vec3(ud_r.x >= 0.0 ? ud_r.z : ud_r.z - 1.0, 9.0, 1.0));
				uf_tone *= 1.0 + wb * 0.16 * (hb.x - 0.5);
				fis_grad += (wb * 0.11) * ((hb.y - 0.5) * UNM_DH + (hb.z - 0.5) * UNM_UP);
			}
			// The joint block the cross cracks keep to, the distance (m) to its
			// nearest edge and that edge's trace weight.
			float ud_blk = uf_all.x >= 0.0 ? uf_all.y : uf_all.y - 1.0;
			float ud_edge = abs(uf_all.x) * UNM_FBAND.x / ud_gl;
			float ud_edge_on = uf_all.y == ud_r.z ? ud_on : 0.0;
			if (unm_dist < unm_fis_near.y && uf_area > 0.0) {
				float uf_wn = fis_w * (1.0 - smoothstep(unm_fis_near.x, unm_fis_near.y, unm_dist)) * uf_area;
				// P, the parallel cracks: the joints' coarse warp and their own fine one.
				vec3 up_r = unm_near(ud_pc / UNM_FBAND.y, UNM_FKEEP.y, 3.0, uf_all);
				if (abs(up_r.x) * UNM_FBAND.y < 0.85 + (UNM_FREACH.y + 2.0 * ud_pxa) * ud_gl) {
					vec2 up_q = ud_q + vec2(53.0, 17.0);
					vec4 up_b = unm_nz(up_q * (1.0 / 9.0));
					vec4 up_c = uf_fine > 0.0 ? unm_nz(up_q * (1.0 / 2.2) + vec2(9.0, 3.0)) : vec4(0.0, 0.0, 0.0, 0.5);
					float up_f = ud_fc + UNM_FWP.x * up_b.x + UNM_FWP.y * uf_fine * up_c.x;
					vec2 up_gf = ud_gc + (UNM_FWP.x / 9.0) * up_b.yz + (UNM_FWP.y * uf_fine / 2.2) * up_c.yz;
					vec3 up_G = UNM_ES + UNM_DH * up_gf.x + UNM_UP * up_gf.y;
					vec3 up_Gs = up_G - uf_n * dot(up_G, uf_n);
					float up_gl = sqrt(max(dot(up_Gs, up_Gs), 1e-6));
					vec3 up_ua = up_Gs / up_gl;
					up_r = unm_near((dot(uf_p, UNM_ES) + up_f) / UNM_FBAND.y, UNM_FKEEP.y, 3.0, uf_all);
					float up_str = smoothstep(0.35, 0.55, up_b.w + 0.3 * (unm_hj(up_r.z, 8.0) - 0.5));
					float up_on = smoothstep(UNM_FIS_ANG.x, UNM_FIS_ANG.y, up_gl / length(up_G)) * up_str * uf_wn;
					vec3 up_h = unm_h3(vec3(up_r.z, 0.0, 3.0));
					float up_hw = mix(UNM_FHW_P.x, UNM_FHW_P.y, up_h.y * up_h.y) * (0.7 + 0.6 * up_c.w) * up_str * sqrt(up_str);
					unm_crack(up_r.x * UNM_FBAND.y / up_gl, up_hw, up_on, up_ua, unm_px_across(up_ua, unm_dpx, unm_dpy), vec2(UNM_FMINPX.y, 1.0), fis_cv, uf_sh, fis_grad);
				}
				// C, the cross cracks: oblique, in a share of the joint blocks only,
				// ending at a joint (a T) or tapering out (a dead end).
				vec2 uc_q = vec2(dot(uf_p, UNM_CU), uf_p.y) + vec2(71.0, 19.0);
				vec4 uc_g = unm_nz_exact(uc_q * UNM_FAREA + vec2(13.0, 29.0));
				float uc_fc = UNM_FWC.x * uc_g.x;
				vec2 uc_gc = (UNM_FWC.x * UNM_FAREA) * uc_g.yz;
				vec3 uc_G = UNM_CN + UNM_CU * uc_gc.x + UNM_UP * uc_gc.y;
				vec3 uc_Gs = uc_G - uf_n * dot(uc_G, uf_n);
				float uc_gl = sqrt(max(dot(uc_Gs, uc_Gs), 1e-6));
				vec3 uc_ua = uc_Gs / uc_gl;
				float uc_pxa = unm_px_across(uc_ua, unm_dpx, unm_dpy);
				vec3 uc_r = unm_near((dot(uf_p, UNM_CN) + uc_fc) / UNM_FBAND.z, UNM_FKEEP.z, 5.0, uf_all);
				if (abs(uc_r.x) * UNM_FBAND.z < 0.95 + (UNM_FREACH.z + 2.0 * uc_pxa) * uc_gl && unm_h3(vec3(uc_r.z, ud_blk, 7.0)).x < UNM_FBAND.w) {
					vec4 uc_b = unm_nz(uc_q * (1.0 / 9.0) + vec2(31.0, 2.0));
					vec4 uc_c = uf_fine > 0.0 ? unm_nz(uc_q * (1.0 / 2.2) + vec2(19.0, 43.0)) : vec4(0.0, 0.0, 0.0, 0.5);
					float uc_f = uc_fc + UNM_FWC.y * uc_b.x + UNM_FWC.z * uf_fine * uc_c.x;
					vec2 uc_gf = uc_gc + (UNM_FWC.y / 9.0) * uc_b.yz + (UNM_FWC.z * uf_fine / 2.2) * uc_c.yz;
					uc_G = UNM_CN + UNM_CU * uc_gf.x + UNM_UP * uc_gf.y;
					uc_Gs = uc_G - uf_n * dot(uc_G, uf_n);
					uc_gl = sqrt(max(dot(uc_Gs, uc_Gs), 1e-6));
					uc_ua = uc_Gs / uc_gl;
					uc_r = unm_near((dot(uf_p, UNM_CN) + uc_f) / UNM_FBAND.z, UNM_FKEEP.z, 5.0, uf_all);
					float uc_str = smoothstep(0.25, 0.45, uc_b.w + 0.3 * (unm_hj(uc_r.z, 10.0) - 0.5)) *
						max(smoothstep(0.2, 0.8, ud_edge), ud_edge_on) * step(unm_h3(vec3(uc_r.z, ud_blk, 7.0)).x, UNM_FBAND.w);
					float uc_on = smoothstep(UNM_FIS_ANG.x, UNM_FIS_ANG.y, uc_gl / length(uc_G)) * uc_str * uf_wn;
					vec3 uc_h = unm_h3(vec3(uc_r.z, ud_blk, 5.0));
					float uc_hw = mix(UNM_FHW_C.x, UNM_FHW_C.y, uc_h.y * uc_h.y) * (0.7 + 0.6 * uc_c.w) * uc_str * sqrt(uc_str);
					unm_crack(uc_r.x * UNM_FBAND.z / uc_gl, uc_hw, uc_on, uc_ua, unm_px_across(uc_ua, unm_dpx, unm_dpy), vec2(UNM_FMINPX.z, 1.0), fis_cv, uf_sh, fis_grad);
				}
			}
			// r14: the shoulder's soft darkening (the core is replaced below).
			fis_mul = uf_tone * (1.0 - UNM_FSHADE.x * uf_sh);
			fis_ao = 1.0 - UNM_FSHADE.y * uf_sh;
			float uf_gl = length(fis_grad);
			fis_grad *= uf_gl > 3.0 ? 3.0 / uf_gl : 1.0;
		}
		float dark = clamp(0.55 * seam.x + 0.45 * joint.x + 0.35 * crack, 0.0, 0.8) * unm_rock;
		mat.albedo_height.rgb *= (1.0 - dark) * fis_mul;
		mat.ao *= (1.0 - 0.5 * dark) * fis_ao;
		// r14: the crack's dark core replaces the rock's texture (albedo, its
		// normal, roughness) by its coverage of the pixel; nothing of the
		// texture shows over it.
		if (fis_cv > 0.0) {
			mat.albedo_height.rgb = mix(mat.albedo_height.rgb, UNM_FDEEP, fis_cv);
			mat.ao = mix(mat.ao, 0.3, fis_cv);
			mat.normal_rough.a = mix(mat.normal_rough.a, 0.96, fis_cv);
			mat.normal_rough.xz *= 1.0 - fis_cv;
		}
		// Grooves: the analytic gradients of the seam and joint profiles.
		vec3 g_j = vec3(unm_strike.x, 0.0, unm_strike.y);
		vec3 grad = (seam.y * sign(d_seam) * 0.06) * g_sig + (joint.y * sign(d_joint) * 0.03) * g_j;
		grad *= unm_rock;
		grad += fis_grad;
		grad -= w_normal * dot(grad, w_normal);
		mat.normal_rough.x -= dot(grad, w_tangent);
		mat.normal_rough.z -= dot(grad, w_binormal);
	}
)";
    return s;
}

RockShaderPatch patch_rock_shader(std::string_view generated, const RockShaderParams& p) {
    RockShaderPatch out;
    if (!p.rock && !p.relief) {
        out.missing = "nothing to insert";
        return out;
    }
    for (const std::string_view anchor : {ROCK_SHADER_FN_ANCHOR, ROCK_SHADER_ANCHOR}) {
        if (count_of(generated, anchor) != 1) {
            out.missing = std::string(anchor);
            return out;
        }
    }
    const bool sharp = p.rock && p.kind_sharpness >= 0.0f;
    if (sharp) {
        for (const std::string_view anchor : {ROCK_SHARP_STRUCT_ANCHOR, ROCK_SHARP_MAT_ANCHOR, ROCK_SHARP_LINE_ANCHOR}) {
            if (count_of(generated, anchor) != 1) {
                out.missing = std::string(anchor);
                return out;
            }
        }
    }
    if (count_of(generated, ROCK_SHADER_MARK) != 0 || count_of(generated, GROUND_RELIEF_MARK) != 0) {
        out.missing = "already patched";
        return out;
    }
    const std::size_t fn = generated.find(ROCK_SHADER_FN_ANCHOR);
    const std::size_t px = generated.find(ROCK_SHADER_ANCHOR);
    if (px < fn) {
        out.missing = std::string(ROCK_SHADER_ANCHOR);
        return out;
    }
    // The pixel code goes at the start of the anchor's line.
    std::size_t line = generated.rfind('\n', px);
    line = line == std::string_view::npos ? px : line + 1;
    out.code.reserve(generated.size() + 16384);
    out.code.append(generated.substr(0, fn));
    if (p.rock) {
        out.code += rock_shader_functions(p);
        out.code += "\n";
    }
    if (p.relief) {
        // r13 (4.9): the ground relief's functions and pixel code, after the rock's.
        out.code += ground_relief_functions(p.seed);
        out.code += "\n";
    }
    out.code.append(generated.substr(fn, line - fn));
    if (p.rock) {
        out.code += rock_shader_pixel_code(p.fissures);
    }
    if (p.relief) {
        out.code += ground_relief_pixel_code();
    }
    out.code.append(generated.substr(line));
    if (sharp) {
        // r7 (4.7): per pixel, the rock kinds' sharpness by their bilinear
        // share; the struct carries it into accumulate_material.
        auto replace_once = [&](std::string_view what, const std::string& with) {
            const std::size_t at = out.code.find(what);
            out.code.replace(at, what.size(), with);
        };
        char k[32];
        std::snprintf(k, sizeof k, "%.3f", static_cast<double>(p.kind_sharpness));
        replace_once(ROCK_SHARP_STRUCT_ANCHOR, std::string(ROCK_SHARP_STRUCT_ANCHOR) + "\n\tfloat unm_sharp; " + std::string(ROCK_SHARP_MARK));
        replace_once(ROCK_SHARP_MAT_ANCHOR, "material mat = material(vec4(0.0), vec4(0.0), 0., 0., 0., 0., fma(60., mix(blend_sharpness, " +
                                                std::string(k) + ", unm_kind_share(control, weights)), 4.)); " + std::string(ROCK_SHARP_MARK));
        replace_once(ROCK_SHARP_LINE_ANCHOR, "float sharpness = mat.unm_sharp; " + std::string(ROCK_SHARP_MARK));
    }
    return out;
}

std::string rock_shading_missing_status(std::string_view anchor) {
    return "rock shading: off (anchor missing: " + std::string(anchor) + ")";
}

std::string rock_shading_refusal(std::string_view v) { return "--rock-shading " + std::string(v) + ": on or off"; }

std::string ground_kinds_refusal(std::string_view v) { return "--ground-kinds " + std::string(v) + ": on or off"; }

std::string rock_fissures_refusal(std::string_view v) { return "--rock-fissures " + std::string(v) + ": on or off"; }

namespace {

std::uint32_t nz_hash(std::uint32_t x, std::uint32_t y, std::uint32_t salt) noexcept {
    std::uint32_t h = x * 0x8DA6B343u ^ y * 0xD8163841u ^ salt * 0xCB1AB31Fu;
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return h;
}

// Tileable 2D gradient noise (period FISSURE_NOISE_CELLS) and its derivative.
std::array<double, 3> nz_gradient(double px, double py, std::uint32_t salt) noexcept {
    constexpr int P = FISSURE_NOISE_CELLS;
    const double fx0 = std::floor(px), fy0 = std::floor(py);
    const int ix = static_cast<int>(fx0), iy = static_cast<int>(fy0);
    const double fx = px - fx0, fy = py - fy0;
    const auto g = [&](int cx, int cy) {
        const auto ux = static_cast<std::uint32_t>(((cx % P) + P) % P), uy = static_cast<std::uint32_t>(((cy % P) + P) % P);
        const double a = static_cast<double>(nz_hash(ux, uy, salt)) * (6.283185307179586 / 4294967296.0);
        return std::array<double, 2>{std::cos(a), std::sin(a)};
    };
    const auto ga = g(ix, iy), gb = g(ix + 1, iy), gc = g(ix, iy + 1), gd = g(ix + 1, iy + 1);
    const double va = ga[0] * fx + ga[1] * fy, vb = gb[0] * (fx - 1.0) + gb[1] * fy;
    const double vc = gc[0] * fx + gc[1] * (fy - 1.0), vd = gd[0] * (fx - 1.0) + gd[1] * (fy - 1.0);
    const double ux = fx * fx * (3.0 - 2.0 * fx), uy = fy * fy * (3.0 - 2.0 * fy);
    const double dux = 6.0 * fx * (1.0 - fx), duy = 6.0 * fy * (1.0 - fy);
    const double k = va - vb - vc + vd;
    const double v = va + ux * (vb - va) + uy * (vc - va) + ux * uy * k;
    const double dx = ga[0] + ux * (gb[0] - ga[0]) + uy * (gc[0] - ga[0]) + ux * uy * (ga[0] - gb[0] - gc[0] + gd[0]) + dux * (uy * k + vb - va);
    const double dy = ga[1] + ux * (gb[1] - ga[1]) + uy * (gc[1] - ga[1]) + ux * uy * (ga[1] - gb[1] - gc[1] + gd[1]) + duy * (ux * k + vc - va);
    return {v, dx, dy};
}

}  // namespace

std::vector<float> fissure_noise_texels() {
    constexpr int N = FISSURE_NOISE_SIZE;
    constexpr double per = static_cast<double>(FISSURE_NOISE_CELLS) / N;  // cells per texel
    std::vector<float> out(static_cast<std::size_t>(N) * N * 4);
    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            const double px = (x + 0.5) * per, py = (y + 0.5) * per;
            const std::array<double, 3> w = nz_gradient(px, py, 1u);
            const std::array<double, 3> s = nz_gradient(px, py, 2u);
            float* o = &out[4 * (static_cast<std::size_t>(y) * N + static_cast<std::size_t>(x))];
            // Values scaled to about +-1 (and their derivatives per cell alike); .w 0 to 1.
            o[0] = static_cast<float>(1.4 * w[0]);
            o[1] = static_cast<float>(1.4 * w[1]);
            o[2] = static_cast<float>(1.4 * w[2]);
            o[3] = static_cast<float>(std::clamp(0.5 + 1.1 * s[0], 0.0, 1.0));
        }
    }
    return out;
}

std::array<float, 4> fissure_noise_at(const std::vector<float>& texels, double qx, double qy) {
    constexpr int N = FISSURE_NOISE_SIZE;
    const double x = qx / FISSURE_NOISE_CELLS * N - 0.5, y = qy / FISSURE_NOISE_CELLS * N - 0.5;
    const double fx0 = std::floor(x), fy0 = std::floor(y);
    const double fx = x - fx0, fy = y - fy0;
    const auto wrap = [](double v) { return static_cast<std::size_t>(((static_cast<long long>(v) % N) + N) % N); };
    const std::size_t x0 = wrap(fx0), x1 = wrap(fx0 + 1.0), y0 = wrap(fy0), y1 = wrap(fy0 + 1.0);
    std::array<float, 4> out{};
    for (std::size_t c = 0; c < 4; ++c) {
        const auto at = [&](std::size_t xx, std::size_t yy) { return static_cast<double>(texels[4 * (yy * N + xx) + c]); };
        const double v = (at(x0, y0) * (1.0 - fx) + at(x1, y0) * fx) * (1.0 - fy) + (at(x0, y1) * (1.0 - fx) + at(x1, y1) * fx) * fy;
        out[c] = static_cast<float>(v);
    }
    return out;
}

float fissure_plane_hash(int j, int salt) {
    std::uint32_t h = static_cast<std::uint32_t>(j + 1048576) * 747796405u + static_cast<std::uint32_t>(salt) * 2891336453u;
    h = (h ^ (h >> 16)) * 2246822519u;
    h ^= h >> 13;
    return static_cast<float>(static_cast<double>(h) * (1.0 / 4294967296.0));
}

std::vector<double> fissure_gaps(float band, float keep, int salt, int planes) {
    std::vector<double> gaps;
    double last = -1.0;
    bool have = false;
    for (int j = 0; j < planes; ++j) {
        if (fissure_plane_hash(j, salt + 101) >= keep) {
            continue;
        }
        const double at = (j + 0.2 + 0.6 * static_cast<double>(fissure_plane_hash(j, salt))) * static_cast<double>(band);
        if (have) {
            gaps.push_back(at - last);
        }
        last = at;
        have = true;
    }
    return gaps;
}

std::vector<double> fissure_crossing_angles(const RockShaderParams& p, int n, double step) {
    // The frame of rock_shader_functions: strike ES, dip direction DH, the
    // cross normal CN and axis CU; the noise offsets of the pixel code.
    const double len = std::sqrt(static_cast<double>(p.dx) * p.dx + static_cast<double>(p.dz) * p.dz);
    const double dx = len > 0.0 ? p.dx / len : 1.0;
    const double dz = len > 0.0 ? p.dz / len : 0.0;
    const double ox = static_cast<double>(p.seed % 977u) * 0.731 * 13.0;
    const double oz = static_cast<double>((p.seed / 977u) % 983u) * 0.587 * 11.0;
    const double es[2] = {dz == 0.0 ? 0.0 : -dz, dx};
    const double dh[2] = {dx, dz};
    const double ca = static_cast<double>(FISSURE_CROSS_ANGLE_DEG) * 3.141592653589793 / 180.0 * ((p.seed >> 7) % 2u == 0u ? 1.0 : -1.0);
    const double cn[2] = {std::cos(ca) * es[0] + std::sin(ca) * dh[0], std::cos(ca) * es[1] + std::sin(ca) * dh[1]};
    const double cu[2] = {-std::sin(ca) * es[0] + std::cos(ca) * dh[0], -std::sin(ca) * es[1] + std::cos(ca) * dh[1]};
    const std::vector<float> tex = fissure_noise_texels();
    const double area = 1.0 / static_cast<double>(FISSURE_AREA_SCALE);
    const auto fd = [](float v) { return static_cast<double>(v); };
    std::vector<double> out;
    out.reserve(static_cast<std::size_t>(n) * static_cast<std::size_t>(n));
    for (int iz = 0; iz < n; ++iz) {
        for (int ix = 0; ix < n; ++ix) {
            const double x = ix * step + ox, z = iz * step + oz;
            // Level ground: the in-plane coordinates (along U, and y = 0).
            const double qd = x * dh[0] + z * dh[1] + 37.0, qdy = 11.0;
            const auto g = fissure_noise_at(tex, qd * area, qdy * area);
            const auto a = fissure_noise_at(tex, qd / 40.0 + 5.0, qdy / 40.0 + 3.0);
            const auto b = fissure_noise_at(tex, qd / 9.0 + 17.0, qdy / 9.0 + 5.0);
            const auto c = fissure_noise_at(tex, qd / 2.2 + 3.0, qdy / 2.2 + 29.0);
            const double gd = fd(FISSURE_JOINT_WARP[0]) * area * fd(g[1]) + fd(FISSURE_JOINT_WARP[1]) / 40.0 * fd(a[1]) +
                              fd(FISSURE_JOINT_WARP[2]) / 9.0 * fd(b[1]) + fd(FISSURE_JOINT_WARP[3]) / 2.2 * fd(c[1]);
            const double vd[2] = {es[0] + dh[0] * gd, es[1] + dh[1] * gd};
            const double qc = x * cu[0] + z * cu[1] + 71.0, qcy = 19.0;
            const auto cg = fissure_noise_at(tex, qc * area + 13.0, qcy * area + 29.0);
            const auto cb = fissure_noise_at(tex, qc / 9.0 + 31.0, qcy / 9.0 + 2.0);
            const auto cc = fissure_noise_at(tex, qc / 2.2 + 19.0, qcy / 2.2 + 43.0);
            const double gc = fd(FISSURE_CROSS_WARP[0]) * area * fd(cg[1]) + fd(FISSURE_CROSS_WARP[1]) / 9.0 * fd(cb[1]) +
                              fd(FISSURE_CROSS_WARP[2]) / 2.2 * fd(cc[1]);
            const double vc[2] = {cn[0] + cu[0] * gc, cn[1] + cu[1] * gc};
            const double cosv = std::abs(vd[0] * vc[0] + vd[1] * vc[1]) / (std::hypot(vd[0], vd[1]) * std::hypot(vc[0], vc[1]));
            out.push_back(std::acos(std::min(1.0, cosv)) * 180.0 / 3.141592653589793);
        }
    }
    return out;
}

}  // namespace unmapped::terrain
