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

// r18: how far (m) from its (unwarped) plane a disc of the set can draw:
// its warp's amplitude (the noise reaches about +-1.4), the slab edge's ramp
// and tone reach (joints) or the core (minor cracks), and a margin.
double fissure_reach(int set) {
    if (set == 0) {
        return 1.4 * static_cast<double>(FISSURE_JOINT_WARP[0] + FISSURE_JOINT_WARP[1]) + static_cast<double>(FISSURE_TONE_REACH[1]) + 0.1;
    }
    return 1.4 * static_cast<double>(FISSURE_MINOR_WARP) + static_cast<double>(FISSURE_MINOR_STEP_HALF[1]) + 0.3;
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
    const double es[3] = {dz == 0.0 ? 0.0 : -dz, 0.0, dx};
    const double dh[3] = {dx, 0.0, dz};
    auto v3 = [](const double* v) { return "vec3(" + fmt(v[0]) + ", " + fmt(v[1]) + ", " + fmt(v[2]) + ")"; };
    auto v2 = [](float a, float b) { return "vec2(" + fmt(static_cast<double>(a)) + ", " + fmt(static_cast<double>(b)) + ")"; };
    auto v4 = [](float a, float b, float c, float d) {
        return "vec4(" + fmt(static_cast<double>(a)) + ", " + fmt(static_cast<double>(b)) + ", " + fmt(static_cast<double>(c)) + ", " + fmt(static_cast<double>(d)) + ")";
    };
    // The strike and the horizontal dip direction (the seams' frame).
    s += "const vec3 UNM_ES = " + v3(es) + ";\n";
    s += "const vec3 UNM_DH = " + v3(dh) + ";\n";
    // Fissures (4.8 r18, round 7): two sets of joint discs. Per set: cell, keep, radius range.
    s += "const vec3 UNM_FOFF = vec3(" + fmt(ox * 13.0) + ", 0.0, " + fmt(oz * 11.0) + ");\n";
    s += "const vec4 UNM_FJ = " + v4(FISSURE_JOINT_CELL, FISSURE_JOINT_KEEP, FISSURE_JOINT_RADIUS[0], FISSURE_JOINT_RADIUS[1]) + ";\n";
    s += "const vec4 UNM_FM = " + v4(FISSURE_MINOR_CELL, FISSURE_MINOR_KEEP, FISSURE_MINOR_RADIUS[0], FISSURE_MINOR_RADIUS[1]) + ";\n";
    s += "const vec2 UNM_FREACH = " + v2(static_cast<float>(fissure_reach(0)), static_cast<float>(fissure_reach(1))) + ";\n";
    s += "const float UNM_FAREA = " + fmt(1.0 / static_cast<double>(FISSURE_AREA_SCALE)) + ";\n";
    s += "const vec2 UNM_FEMPTY = " + v2(FISSURE_AREA_EMPTY[0], FISSURE_AREA_EMPTY[1]) + ";\n";
    s += "const vec2 UNM_FWS = " + v2(FISSURE_WARP_SCALE[0], FISSURE_WARP_SCALE[1]) + ";\n";
    s += "const vec3 UNM_FWA = vec3(" + fmt(static_cast<double>(FISSURE_JOINT_WARP[0])) + ", " + fmt(static_cast<double>(FISSURE_JOINT_WARP[1])) + ", " +
         fmt(static_cast<double>(FISSURE_MINOR_WARP)) + ");\n";
    s += "const vec4 UNM_FHW = " + v4(FISSURE_MAJOR_HALF_WIDTH[0], FISSURE_MAJOR_HALF_WIDTH[1], FISSURE_MINOR_HALF_WIDTH[0], FISSURE_MINOR_HALF_WIDTH[1]) + ";\n";
    s += "const vec4 UNM_FSTEP = " + v4(FISSURE_STEP[0], FISSURE_STEP[1], FISSURE_STEP_HALF[0], FISSURE_STEP_HALF[1]) + ";\n";
    s += "const vec4 UNM_FMSTEP = " + v4(FISSURE_MINOR_STEP[0], FISSURE_MINOR_STEP[1], FISSURE_MINOR_STEP_HALF[0], FISSURE_MINOR_STEP_HALF[1]) + ";\n";
    s += "const vec3 UNM_FTONE = vec3(" + fmt(static_cast<double>(FISSURE_TONE)) + ", " + fmt(static_cast<double>(FISSURE_TONE_REACH[0])) + ", " +
         fmt(static_cast<double>(FISSURE_TONE_REACH[1])) + ");\n";
    s += "const vec3 UNM_FLIP = vec3(" + fmt(static_cast<double>(FISSURE_LIP_SHADE[0])) + ", " + fmt(static_cast<double>(FISSURE_LIP_SHADE[1])) + ", " +
         fmt(static_cast<double>(FISSURE_LIP_SHADE[2])) + ");\n";
    s += "const vec2 UNM_FDARK = " + v2(FISSURE_CORE_DARK, FISSURE_FAR_DARK) + ";\n";
    s += "const vec2 UNM_FMINPX = " + v2(FISSURE_MIN_PX[0], FISSURE_MIN_PX[1]) + ";\n";
    s += "const vec2 UNM_FPXFADE = " + v2(FISSURE_PX_FADE[0], FISSURE_PX_FADE[1]) + ";\n";
    s += "const vec2 UNM_FIS_ANG = " + v2(FISSURE_ANGLE_FADE[0], FISSURE_ANGLE_FADE[1]) + ";\n";
    s += "const float UNM_NZ_INV = " + fmt(1.0 / FISSURE_NOISE_CELLS) + ";\n";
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
// Fissures (r18, round 7): a pcg hash of a lattice cell and a salt (four
// values in [0, 1), 24 bits each), and the noise texture (value, d/dq, an
// independent value in .w) at q in noise cells.
vec4 unm_hd(ivec3 c, uint salt) {
	uvec4 v = uvec4(uvec3(c + ivec3(1048576)), salt) * 1664525u + 1013904223u;
	v.x += v.y * v.w; v.y += v.z * v.x; v.z += v.x * v.y; v.w += v.y * v.z;
	v ^= v >> 16u;
	v.x += v.y * v.w; v.y += v.z * v.x; v.z += v.x * v.y; v.w += v.y * v.z;
	return vec4(v >> 8u) * (1.0 / 16777216.0);
}
vec4 unm_nz(vec2 q) {
	return textureLod(unm_fis_noise, q * UNM_NZ_INV, 0.0);
}
// r14: the same, filtered in the shader. The hardware's bilinear weights have
// 8 bits, which moves a large-scale warp in visible slices.
vec4 unm_nz_exact(vec2 q) {
	vec2 t = q * (UNM_NZ_INV * UNM_NZ_SIZE) - 0.5;
	vec2 f = fract(t);
	ivec2 a = ivec2(floor(t)) & ivec2(UNM_NZ_MASK);
	ivec2 b = (a + ivec2(1)) & ivec2(UNM_NZ_MASK);
	vec4 v0 = mix(texelFetch(unm_fis_noise, a, 0), texelFetch(unm_fis_noise, ivec2(b.x, a.y), 0), f.x);
	vec4 v1 = mix(texelFetch(unm_fis_noise, ivec2(a.x, b.y), 0), texelFetch(unm_fis_noise, b, 0), f.x);
	return mix(v0, v1, f.y);
}
// r18: the disc of a lattice cell of a set (st: cell, keep, radius range),
// if the cell holds one: centre, unit normal (uniform over the sphere),
// radius and a spare hash in .w of the return (the width), else w < 0.
vec4 unm_fis_disc(ivec3 c, vec4 st, uint salt, out vec3 ctr, out vec3 nrm) {
	vec4 ha = unm_hd(c, salt);
	ctr = (vec3(c) + 0.3 + 0.4 * ha.xyz) * st.x;
	nrm = vec3(0.0, 1.0, 0.0);
	if (ha.w >= st.y) {
		return vec4(-1.0);
	}
	vec4 hb = unm_hd(c, salt + 1u);
	float z = 2.0 * hb.x - 1.0;
	float ph = 6.2831853 * hb.y;
	float r = sqrt(max(1.0 - z * z, 0.0));
	nrm = vec3(r * cos(ph), z, r * sin(ph));
	return vec4(mix(st.z, st.w, hb.z), hb.w, 0.0, 1.0);
}
// r18: the nearest disc of a set to p within `reach` of its plane and inside
// its rim (nothing is drawn beyond it): of the 8 lattice cells nearest p. Returns its cell
// (.xyz) and 1 in .w when found; d.x its signed distance (unwarped plane),
// d.y the second nearest's distance (abs), d.z its radius, d.w the width hash.
ivec4 unm_fis_nearest(vec3 p, vec4 st, uint salt, float reach, out vec3 ctr, out vec3 nrm, out vec4 d) {
	vec3 pc = p / st.x;
	ivec3 c0 = ivec3(floor(pc));
	ivec3 sd = ivec3(step(vec3(0.5), fract(pc))) * 2 - 1;
	ivec4 best = ivec4(0);
	d = vec4(1e9, 1e9, 1.0, 0.0);
	for (int k = 0; k < 8; k++) {
		ivec3 c = c0 + ivec3(k & 1, (k >> 1) & 1, (k >> 2) & 1) * sd;
		vec3 cc;
		vec3 nn;
		vec4 dk = unm_fis_disc(c, st, salt, cc, nn);
		if (dk.w < 0.0) {
			continue;
		}
		vec3 r = p - cc;
		float dd = dot(r, nn);
		if (abs(dd) >= reach || dot(r, r) - dd * dd >= dk.x * dk.x) {
			continue;
		}
		if (abs(dd) < abs(d.x)) {
			d.y = abs(d.x);
			d.x = dd;
			d.zw = dk.xy;
			ctr = cc;
			nrm = nn;
			best = ivec4(c, 1);
		} else if (abs(dd) < d.y) {
			d.y = abs(dd);
		}
	}
	return best;
}
// A pixel's width across a trace (m): the screen derivatives of the position
// along the across direction ua.
float unm_px_across(vec3 ua, vec3 dpx, vec3 dpy) {
	return max(max(abs(dot(ua, dpx)), abs(dot(ua, dpy))), 1e-5);
}
// r18: a trace's frame on the drawn surface from its (warped) plane gradient
// G: the across direction (.xyz) and the rate across it (.w), as length of G
// along the surface.
vec4 unm_fis_across(vec3 G, vec3 n) {
	vec3 gs = G - n * dot(G, n);
	float gl = sqrt(max(dot(gs, gs), 1e-6));
	return vec4(gs / gl, gl);
}
// r18: the dark core's coverage of a pixel: the box |ds| < hw filtered by the
// pixel's box across the trace (pxa), drawn at least minpx pixels wide; a
// widened core darkens by `far` of the full darkness.
float unm_fis_core(float ds, float hw, float pxa, float minpx, float far) {
	float he = max(hw, 0.5 * minpx * pxa);
	float c = clamp((min(ds + 0.5 * pxa, he) - max(ds - 0.5 * pxa, -he)) / pxa, 0.0, 1.0);
	float wn = clamp(he / max(hw, 1e-5) - 1.0, 0.0, 1.0);
	return c * mix(1.0, far, wn) * (1.0 - smoothstep(UNM_FPXFADE.x, UNM_FPXFADE.y, pxa));
}
// r18: a slab edge across a trace at ds (m along the surface): one side
// (side) stands proud by st over a ramp of ra0 either side (the normal's
// tilt along ua, the across direction; the ramp at least 0.75 pixel), the
// shade under the lip on the low side (its coverage, at least UNM_FLIP.y
// pixels wide at UNM_FLIP.z darkness from afar) and the dark core of
// half-width hw (at least minpx pixels, at `far` of its darkness).
void unm_fis_edge(float ds, float hw, float side, float st, float ra0, vec3 ua, float pxa, float minpx, float far, float on, inout float cv, inout float lip, inout vec3 grad) {
	float ra = max(ra0, 0.75 * pxa);
	float t = clamp((ds * side + ra) / (2.0 * ra), 0.0, 1.0);
	grad += ua * (side * st * 3.0 * t * (1.0 - t) / ra * on);
	lip = max(lip, unm_fis_core(ds * side + ra0, ra0, pxa, UNM_FLIP.y, UNM_FLIP.z) * on);
	cv = max(cv, unm_fis_core(ds, hw, pxa, minpx, far) * step(1e-4, hw) * on);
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
		// Seams: bedding lines 6 m apart, most dropped, broken along strike;
		// r13: none where the surface lies near the bedding (a smear, not a line).
		vec3 g_sig = vec3(UNM_DIP * UNM_DIR.x, 1.0, UNM_DIP * UNM_DIR.y);
		float seam_ang = smoothstep(UNM_FIS_ANG.x, UNM_FIS_ANG.y, length(g_sig - w_normal * dot(g_sig, w_normal)) / length(g_sig));
		float s6 = unm_sig * (1.0 / 6.0);
		float cell = floor(s6 + 0.5);
		float d_seam = (s6 - cell) * 6.0 + 0.35 * unm_gnoise(v_vertex.xz * (1.0 / 3.0) + vec2(cell * 1.7, 0.0)) + 0.12 * unm_gnoise(v_vertex.xz * 1.1 + UNM_OFF);
		float along = dot(v_vertex.xz, unm_strike);
		// r18 (round 7): a fifth of the seams kept, in shorter pieces, so that they
		// no longer read as ruled hatching beside the sparse joints.
		float keep = step(0.8, unm_h21(vec2(cell, 17.0)));
		float brk = smoothstep(0.05, 0.25, unm_gnoise(vec2(along * (1.0 / 9.0), cell * 3.1) + UNM_OFF));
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
		// Fissures (r18, round 7): joint discs, the nearest of each set only.
		// J, the joints, to unm_fis_far: a slab edge (height step, tone) with
		// a dark core where the gap opens; M, the minor joints, to
		// unm_fis_near: short slab edges with a hairline core.
		float fis_mul = 1.0;
		float fis_ao = 1.0;
		float fis_cv = 0.0;
		vec3 fis_grad = vec3(0.0);
		float fis_w = smoothstep(0.25, 0.8, unm_rock) * (1.0 - smoothstep(unm_fis_far.x, unm_fis_far.y, unm_dist));
		if (fis_w > 0.0 && unm_dist < unm_fis_end) {
			vec3 uf_p = v_vertex + UNM_FOFF;
			vec3 uf_n = w_normal;
			float uf_fine = 1.0 - smoothstep(0.3, 0.6, unm_px);  // the fine warp: none where it is under a pixel or two
			// The area mask: stretches of tens to hundreds of metres with no fissure.
			vec4 uf_g = unm_nz_exact(vec2(uf_p.x + 0.37 * uf_p.y, uf_p.z - 0.29 * uf_p.y) * UNM_FAREA + vec2(37.0, 11.0));
			float uf_area = smoothstep(UNM_FEMPTY.x, UNM_FEMPTY.y, uf_g.w) * fis_w;
			float uf_lip = 0.0;
			float uf_tone = 1.0;
			vec3 uj_c;
			vec3 uj_n;
			vec4 uj_d;
			ivec4 uj = ivec4(0);
			if (uf_area > 0.0) {
				uj = unm_fis_nearest(uf_p, UNM_FJ, 11u, UNM_FREACH.x, uj_c, uj_n, uj_d);
			}
			if (uj.w == 1) {
				// The joint's frame in its plane; its warp (curving the trace), opening and slab edge.
				vec3 uj_t1 = normalize(cross(uj_n, abs(uj_n.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
				vec3 uj_t2 = cross(uj_n, uj_t1);
				vec3 uj_r = uf_p - uj_c;
				vec4 uj_h = unm_hd(uj.xyz, 13u);
				vec2 uj_q = vec2(dot(uj_r, uj_t1), dot(uj_r, uj_t2)) + uj_h.xy * 50.0;
				vec4 uj_a = unm_nz_exact(uj_q * (1.0 / UNM_FWS.x));
				vec4 uj_b = uf_fine > 0.0 ? unm_nz(uj_q * (1.0 / UNM_FWS.y) + vec2(13.0, 7.0)) : vec4(0.0, 0.0, 0.0, 0.5);
				float uj_wv = UNM_FWA.x * uj_a.x + UNM_FWA.y * uf_fine * uj_b.x;
				vec2 uj_wg = (UNM_FWA.x / UNM_FWS.x) * uj_a.yz + (UNM_FWA.y * uf_fine / UNM_FWS.y) * uj_b.yz;
				vec3 uj_G = uj_n + uj_t1 * uj_wg.x + uj_t2 * uj_wg.y;
				vec4 uj_x = unm_fis_across(uj_G, uf_n);
				float uj_pxa = unm_px_across(uj_x.xyz, unm_dpx, unm_dpy);
				float uj_ds = (uj_d.x + uj_wv) / uj_x.w;  // along the surface
				// Along the trace: tapering to nothing at the disc's rim; the gap opens and closes.
				float uj_rho = sqrt(max(dot(uj_r, uj_r) - uj_d.x * uj_d.x, 0.0)) / uj_d.z;
				float uj_along = 1.0 - smoothstep(0.5, 1.0, uj_rho);
				float uj_on = smoothstep(UNM_FIS_ANG.x + 0.1, UNM_FIS_ANG.y + 0.1, uj_x.w / length(uj_G)) * uj_along * uf_area;
				float uj_open = smoothstep(0.35, 0.65, uj_a.w) * smoothstep(0.2, 0.5, uj_b.w);
				// The slab edge: one side (by the hash) stands proud by a step over a
				// ramp; the core only where the gap opens, at its width along the trace.
				float uj_st = (UNM_FSTEP.x + (UNM_FSTEP.y - UNM_FSTEP.x) * uj_h.w) * (0.45 + 0.55 * smoothstep(0.2, 0.6, uj_a.w));
				float uj_hw = (UNM_FHW.x + (UNM_FHW.y - UNM_FHW.x) * uj_d.w * uj_d.w) * uj_open * uj_along * (0.7 + 0.6 * uj_b.w);
				unm_fis_edge(uj_ds, uj_hw, uj_h.z < 0.5 ? -1.0 : 1.0, uj_st, UNM_FSTEP.z + (UNM_FSTEP.w - UNM_FSTEP.z) * uj_h.w, uj_x.xyz, uj_pxa, UNM_FMINPX.x,
					UNM_FDARK.y * smoothstep(0.0, 0.4, uj_open * uj_along), uj_on, fis_cv, uf_lip, fis_grad);
				// The two slabs' tones differ near the joint (none where another disc is as near).
				float uj_tw = (1.0 - smoothstep(UNM_FTONE.y, UNM_FTONE.z, abs(uj_d.x))) * smoothstep(0.0, 1.5, uj_d.y - abs(uj_d.x)) * uj_on;
				uf_tone = 1.0 + UNM_FTONE.x * (2.0 * fract(uj_h.x * 7.0) - 1.0) * sign(uj_ds) * uj_tw;
			}
			if (unm_dist < unm_fis_near.y && uf_area > 0.0) {
				// M, the minor joints: short slab edges metres apart, a hairline core.
				vec3 um_c;
				vec3 um_n;
				vec4 um_d;
				ivec4 um = unm_fis_nearest(uf_p, UNM_FM, 21u, UNM_FREACH.y, um_c, um_n, um_d);
				if (um.w == 1) {
					vec3 um_t1 = normalize(cross(um_n, abs(um_n.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
					vec3 um_t2 = cross(um_n, um_t1);
					vec3 um_r = uf_p - um_c;
					vec4 um_h = unm_hd(um.xyz, 23u);
					vec2 um_q = vec2(dot(um_r, um_t1), dot(um_r, um_t2)) + um_h.xy * 50.0;
					vec4 um_b = unm_nz(um_q * (1.0 / UNM_FWS.y) + vec2(29.0, 3.0));
					vec3 um_G = um_n + (UNM_FWA.z / UNM_FWS.y) * (um_t1 * um_b.y + um_t2 * um_b.z);
					vec4 um_x = unm_fis_across(um_G, uf_n);
					float um_pxa = unm_px_across(um_x.xyz, unm_dpx, unm_dpy);
					float um_ds = (um_d.x + UNM_FWA.z * um_b.x) / um_x.w;
					float um_along = 1.0 - smoothstep(0.4, 1.0, sqrt(max(dot(um_r, um_r) - um_d.x * um_d.x, 0.0)) / um_d.z);
					float um_on = smoothstep(UNM_FIS_ANG.x, UNM_FIS_ANG.y, um_x.w / length(um_G)) * um_along * uf_area *
						(1.0 - smoothstep(unm_fis_near.x, unm_fis_near.y, unm_dist));
					float um_hw = (UNM_FHW.z + (UNM_FHW.w - UNM_FHW.z) * um_d.w) * smoothstep(0.3, 0.6, um_b.w) * um_along;
					unm_fis_edge(um_ds, um_hw, um_h.z < 0.5 ? -1.0 : 1.0, (UNM_FMSTEP.x + (UNM_FMSTEP.y - UNM_FMSTEP.x) * um_h.w) * um_along,
						UNM_FMSTEP.z + (UNM_FMSTEP.w - UNM_FMSTEP.z) * um_h.w, um_x.xyz, um_pxa, UNM_FMINPX.y, 0.5, um_on, fis_cv, uf_lip, fis_grad);
				}
			}
			// The shade under the lips and the slabs' tone; a little ambient occlusion under the lips.
			fis_mul = uf_tone * (1.0 - UNM_FLIP.x * uf_lip);
			fis_ao = 1.0 - 0.35 * uf_lip;
			float uf_gl = length(fis_grad);
			fis_grad *= uf_gl > 3.0 ? 3.0 / uf_gl : 1.0;
		}
		float dark = clamp(0.55 * seam.x + 0.45 * joint.x + 0.35 * crack, 0.0, 0.8) * unm_rock;
		mat.albedo_height.rgb *= (1.0 - dark) * fis_mul;
		mat.ao *= (1.0 - 0.5 * dark) * fis_ao;
		// r18: the core darkens the rock's own colour by its coverage of the
		// pixel (not a black of its own); the texture's normal is flattened in it.
		if (fis_cv > 0.0) {
			mat.albedo_height.rgb *= mix(1.0, UNM_FDARK.x, fis_cv);
			mat.ao *= mix(1.0, 0.45, fis_cv);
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

std::array<float, 4> fissure_cell_hash(int x, int y, int z, std::uint32_t salt) {
    // unm_hd: pcg4d of the cell (offset by 2^20) and the salt, 24 bits each.
    std::uint32_t v[4] = {static_cast<std::uint32_t>(x + 1048576), static_cast<std::uint32_t>(y + 1048576), static_cast<std::uint32_t>(z + 1048576), salt};
    for (std::uint32_t& e : v) {
        e = e * 1664525u + 1013904223u;
    }
    const auto mixv = [&v]() {
        v[0] += v[1] * v[3];
        v[1] += v[2] * v[0];
        v[2] += v[0] * v[1];
        v[3] += v[1] * v[2];
    };
    mixv();
    for (std::uint32_t& e : v) {
        e ^= e >> 16;
    }
    mixv();
    std::array<float, 4> out{};
    for (std::size_t i = 0; i < 4; ++i) {
        out[i] = static_cast<float>(static_cast<double>(v[i] >> 8) * (1.0 / 16777216.0));
    }
    return out;
}

std::vector<FissureDisc> fissure_discs(int set, const std::array<double, 3>& lo, const std::array<double, 3>& hi) {
    const double cell = static_cast<double>(set == 0 ? FISSURE_JOINT_CELL : FISSURE_MINOR_CELL);
    const float keep = set == 0 ? FISSURE_JOINT_KEEP : FISSURE_MINOR_KEEP;
    const float* rr = set == 0 ? FISSURE_JOINT_RADIUS : FISSURE_MINOR_RADIUS;
    const std::uint32_t salt = set == 0 ? 11u : 21u;
    std::array<int, 3> a{}, b{};
    for (std::size_t i = 0; i < 3; ++i) {
        a[i] = static_cast<int>(std::floor(lo[i] / cell));
        b[i] = static_cast<int>(std::ceil(hi[i] / cell));
    }
    std::vector<FissureDisc> out;
    for (int z = a[2]; z < b[2]; ++z) {
        for (int y = a[1]; y < b[1]; ++y) {
            for (int x = a[0]; x < b[0]; ++x) {
                const std::array<float, 4> ha = fissure_cell_hash(x, y, z, salt);
                if (ha[3] >= keep) {
                    continue;
                }
                const std::array<float, 4> hb = fissure_cell_hash(x, y, z, salt + 1u);
                FissureDisc d;
                const int c[3] = {x, y, z};
                for (std::size_t i = 0; i < 3; ++i) {
                    d.c[i] = (c[i] + 0.3 + 0.4 * static_cast<double>(ha[i])) * cell;
                }
                const double zz = 2.0 * static_cast<double>(hb[0]) - 1.0;
                const double ph = 6.2831853 * static_cast<double>(hb[1]);
                const double r = std::sqrt(std::max(1.0 - zz * zz, 0.0));
                d.n = {r * std::cos(ph), zz, r * std::sin(ph)};
                d.r = static_cast<double>(rr[0]) + static_cast<double>(rr[1] - rr[0]) * static_cast<double>(hb[2]);
                out.push_back(d);
            }
        }
    }
    return out;
}

}  // namespace unmapped::terrain
