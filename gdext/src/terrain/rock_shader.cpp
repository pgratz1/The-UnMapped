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
    // r11 fissures: the bedding frame (strike, bedding normal, down-dip in the
    // bedding plane), the horizontal dip direction and the four plane sets'
    // frames (normal N, in-plane axes U and V).
    const double dip = static_cast<double>(p.dip_pm) / 1000.0;
    const double nl = std::sqrt(1.0 + dip * dip);
    const double es[3] = {dz == 0.0 ? 0.0 : -dz, 0.0, dx};
    const double en[3] = {dip * dx / nl, 1.0 / nl, dip * dz / nl};
    const double ed[3] = {es[1] * en[2] - es[2] * en[1], es[2] * en[0] - es[0] * en[2], es[0] * en[1] - es[1] * en[0]};
    const double dh[3] = {dx, 0.0, dz};
    const double up[3] = {0.0, 1.0, 0.0};
    const double r2 = std::sqrt(0.5);
    const double dg[3] = {r2 * (es[0] + dh[0]), 0.0, r2 * (es[2] + dh[2])};
    const double dgu[3] = {r2 * (dh[0] - es[0]), 0.0, r2 * (dh[2] - es[2])};
    auto v3 = [](const double* v) { return "vec3(" + fmt(v[0]) + ", " + fmt(v[1]) + ", " + fmt(v[2]) + ")"; };
    s += "const vec3 UNM_ES = " + v3(es) + ";\n";
    s += "const vec3 UNM_EN = " + v3(en) + ";\n";
    s += "const vec3 UNM_ED = " + v3(ed) + ";\n";
    s += "const vec3 UNM_DH = " + v3(dh) + ";\n";
    s += "const vec3 UNM_UP = " + v3(up) + ";\n";
    s += "const vec3 UNM_DG = " + v3(dg) + ";\n";
    s += "const vec3 UNM_DGU = " + v3(dgu) + ";\n";
    s += "const vec3 UNM_FOFF = vec3(" + fmt(ox * 13.0) + ", 0.0, " + fmt(oz * 11.0) + ");\n";
    char cell[640];
    std::snprintf(cell, sizeof cell,
                  "const vec4 UNM_FSPACING = vec4(%.2f, %.2f, %.2f, %.2f);\nconst vec2 UNM_FIS_ANG = vec2(%.2f, %.2f);\n"
                  "const float UNM_NZ_INV = %.6f;\n"
                  "const vec4 UNM_FHW = vec4(%.3f, %.3f, %.3f, %.3f);\nconst vec2 UNM_FDEPTH = vec2(%.2f, %.2f);\n"
                  "const vec2 UNM_FPAR = vec2(%.1f, %.1f);\n",
                  static_cast<double>(FISSURE_MAJOR_SPACING[0]), static_cast<double>(FISSURE_MAJOR_SPACING[1]),
                  static_cast<double>(FISSURE_MINOR_SPACING[0]), static_cast<double>(FISSURE_MINOR_SPACING[1]),
                  static_cast<double>(FISSURE_ANGLE_FADE[0]), static_cast<double>(FISSURE_ANGLE_FADE[1]), 1.0 / FISSURE_NOISE_CELLS,
                  static_cast<double>(FISSURE_MAJOR_HALF_WIDTH[0]), static_cast<double>(FISSURE_MAJOR_HALF_WIDTH[1]),
                  static_cast<double>(FISSURE_MINOR_HALF_WIDTH[0]), static_cast<double>(FISSURE_MINOR_HALF_WIDTH[1]),
                  static_cast<double>(FISSURE_DEPTH[0]), static_cast<double>(FISSURE_DEPTH[1]),
                  static_cast<double>(FISSURE_PARALLAX_FADE[0]), static_cast<double>(FISSURE_PARALLAX_FADE[1]));
    s += cell;
    s += "uniform sampler2D " + std::string(FISSURE_NOISE_PARAM) + " : filter_linear, repeat_enable;\n";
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
// r11 fissures: a pcg hash of three integers, a hash of one, and the noise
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
// One fissure set (r12): planes of normal N (in-plane axes U, V) about sp
// metres apart, warped along N by noise of the in-plane position at 40, 9,
// 2.2 and 0.6 m (amplitudes amp, metres). The distance to the nearest plane
// is taken along the surface (the warped planes' gradient projected on the
// drawn normal n), and a set fades where that rate is small (no smear). The
// trace steps sideways where `blk` changes (the block of another set); its
// half-width (hw: range, hash squared) varies along it and tapers with its
// strength, which pinches out where a smooth noise is low (dens: the share
// present; gentle: flat ground, shorter and narrower major pieces). The
// groove is a trough of depth dep x the half-width with a floor and two
// walls; the eye's ray (vw: towards the eye, par: the parallax's weight)
// meets a wall or the floor in the cross-section. Accumulates the occlusion
// (occ), the worn lip, the tone of the blocks (relief > 0: the major sets)
// and the height gradient, weighted by wgt; returns this set's block.
float unm_fset(vec3 P, vec3 n, vec3 N, vec3 U, vec3 V, float sp, vec2 hwr, float dep, vec4 amp, float dens, float blk, float salt,
		float px, float wgt, vec3 vw, float par, float gentle, float relief, inout float occ, inout float lip, inout float tone, inout vec3 grad) {
	vec2 q = vec2(dot(P, U), dot(P, V)) + vec2(salt * 37.0, salt * 11.0);
	vec4 a = unm_nz(q * (1.0 / 40.0));
	vec4 b = unm_nz(q * (1.0 / 9.0) + vec2(17.0, 5.0));
	vec4 c = unm_nz(q * (1.0 / 2.2) + vec2(3.0, 29.0));
	float f = amp.x * a.x + amp.y * b.x + amp.z * c.x;
	vec2 gf = (amp.x / 40.0) * a.yz + (amp.y / 9.0) * b.yz + (amp.z / 2.2) * c.yz;
	if (amp.w > 0.0) {
		vec4 e = unm_nz(q * (1.0 / 0.6) + vec2(41.0, 13.0));
		f += amp.w * e.x;
		gf += (amp.w / 0.6) * e.yz;
	}
	float t = (dot(P, N) + f) / sp;
	float i = floor(t);
	float best = 1e9;
	float second = 1e9;
	float bj = i;
	for (int k = -1; k <= 1; k++) {
		float j = i + float(k);
		float dd = t - (j + 0.15 + 0.7 * unm_hj(j, salt));
		if (abs(dd) < abs(best)) {
			second = best;
			best = dd;
			bj = j;
		} else if (abs(dd) < abs(second)) {
			second = dd;
		}
	}
	float block = best >= 0.0 ? bj : bj - 1.0;
	vec3 G = N + U * gf.x + V * gf.y;
	vec3 Gs = G - n * dot(G, n);
	float r2 = max(dot(Gs, Gs), 1e-6);
	float ang = smoothstep(UNM_FIS_ANG.x, UNM_FIS_ANG.y, sqrt(r2 / dot(G, G)));
	float pa = sp > 8.0 ? mix(a.w, b.w, gentle) : b.w;
	float str = smoothstep(0.95 - dens, 1.15 - dens, pa + 0.3 * (unm_hj(bj, salt + 5.0) - 0.5));
	float rs = inversesqrt(r2);
	vec3 ua = Gs * rs;
	// Block relief: the blocks either side of a major plane differ in tone
	// and tilt; none midway between two planes, none where the crack is gone.
	if (relief > 0.0) {
		float wb = smoothstep(0.0, 0.35, abs(second) - abs(best)) * ang * wgt * smoothstep(0.0, 0.4, str) * relief;
		vec3 hb = unm_h3(vec3(block, salt + 9.0, blk));
		tone *= 1.0 + wb * 0.16 * (hb.x - 0.5);
		grad += (wb * 0.11) * ((hb.y - 0.5) * U + (hb.z - 0.5) * V);
	}
	float on = ang * str * wgt;
	if (on > 0.0) {
		vec3 h = unm_h3(vec3(bj, blk, salt));
		float ds = (best + 0.16 * (h.x - 0.5)) * sp * rs;
		float hw = mix(hwr.x, hwr.y, h.y) * (0.6 + 0.8 * c.w) * str * sqrt(str) * mix(1.0, 0.6, gentle * step(8.0, sp));
		// Sub-pixel: one pixel wide at most, darkening by coverage.
		float we = max(hw, 0.5 * px);
		float cov = min(hw / we, 1.0);
		float ein = 1.0 - smoothstep(we - 0.5 * px, we + 0.5 * px, abs(ds));
		float res = smoothstep(1.0, 3.0, hw / px);
		// The trough: chipped edges per side, a floor, the ray's visible depth.
		float chip = 0.0;
		if (par > 0.0 && res > 0.0) {
			chip = unm_nz(q * (1.0 / 0.3) + vec2(ds > 0.0 ? 61.0 : 23.0, 7.0)).x;
		}
		float D = dep * hw;
		float fw = 0.25 * hw;
		float hp = hw * (1.0 + 0.3 * chip * (ds > 0.0 ? 1.0 : 0.0));
		float hn = hw * (1.0 + 0.3 * chip * (ds > 0.0 ? 0.0 : 1.0));
		float m = clamp(-dot(vw, ua) / max(dot(vw, n), 0.15), -2.5, 2.5) * par * smoothstep(2.0, 5.0, hw / px);
		float kp = (hp - fw) / D;
		float kn = (hn - fw) / D;
		float zp = kp + m > 1e-4 ? (hp - ds) / (kp + m) : 1e9;
		float zn = kn - m > 1e-4 ? (hn + ds) / (kn - m) : 1e9;
		float zh = clamp(min(zp, zn), 0.0, D);
		float zr = zh / max(D, 1e-5);
		float slope = zh < D ? (zp < zn ? D / max(hp - fw, 1e-5) : -D / max(hn - fw, 1e-5)) : 0.0;
		float inside = step(abs(ds), we);
		// Occlusion by depth (wider: deeper, darker floors); sub-pixel: coverage.
		float cdk = mix(0.45, 0.72, smoothstep(0.05, 0.3, hw));
		float o = cdk * mix(0.5, 0.12 + 0.88 * zr * zr, res) * cov * ein * on;
		occ = max(occ, o);
		grad += ua * (slope * inside * res * on);
		// The worn lip on both sides, rolling into the groove.
		float lw = 0.5 * hw + 0.03;
		float xl = clamp((abs(ds) - we) / max(lw, px), 0.0, 1.0);
		float lv = (1.0 - inside) * (1.0 - xl) * smoothstep(0.5, 2.0, lw / px) * on;
		lip = max(lip, lv);
		grad += ua * (sign(ds) * 0.35 * lv);
	}
	return block;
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
	float unm_px = max(length(dFdx(v_vertex)), length(dFdy(v_vertex)));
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
		// Seams: bedding lines 6 m apart, 40 % dropped, broken along strike.
		float s6 = unm_sig * (1.0 / 6.0);
		float cell = floor(s6 + 0.5);
		float d_seam = (s6 - cell) * 6.0 + 0.35 * unm_gnoise(v_vertex.xz * (1.0 / 3.0) + vec2(cell * 1.7, 0.0)) + 0.12 * unm_gnoise(v_vertex.xz * 1.1 + UNM_OFF);
		float along = dot(v_vertex.xz, unm_strike);
		float keep = step(0.4, unm_h21(vec2(cell, 17.0)));
		float brk = smoothstep(-0.05, 0.15, unm_gnoise(vec2(along * (1.0 / 9.0), cell * 3.1) + UNM_OFF));
		float w_seam = mix(0.06, 0.16, unm_h21(vec2(cell, 5.0))) * (0.6 + 0.8 * clamp(0.5 + unm_gnoise(vec2(along * 0.25, cell)), 0.0, 1.0));
		vec2 seam = unm_line(d_seam, w_seam, unm_sig_px) * (keep * brk * f_seam);
		// Joints: vertical planes across the strike, 9 m apart, between two seams where a hash allows.
		float j9 = along * (1.0 / 9.0) + 0.37 * unm_gnoise(vec2(along * 0.05, unm_sig * 0.05) + UNM_OFF.yx);
		float jcell = floor(j9 + 0.5);
		float d_joint = (j9 - jcell) * 9.0;
		float jkeep = step(0.5, unm_h21(vec2(floor(s6) * 7.0 + 3.0, jcell)));
		// r11: with the fissures on, their major set across the strike replaces the joints.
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
		// Fissures (r11): two major sets to unm_fis_far, two minor ones to
		// unm_fis_near, on solid rock only.
		float fis_mul = 1.0;
		float fis_ao = 1.0;
		vec3 fis_grad = vec3(0.0);
		float fis_w = smoothstep(0.25, 0.8, unm_rock) * (1.0 - smoothstep(unm_fis_far.x, unm_fis_far.y, unm_dist));
		if (fis_w > 0.0 && unm_dist < unm_fis_end) {
			vec3 uf_p = v_vertex + UNM_FOFF;
			// r12: the eye's direction (per view), the parallax's weight, flat ground.
			vec3 uf_vw = normalize(mat3(INV_VIEW_MATRIX) * VIEW);
			float uf_par = 1.0 - smoothstep(UNM_FPAR.x, UNM_FPAR.y, unm_dist);
			float uf_gentle = smoothstep(0.906, 0.94, w_normal.y);
			float uf_occ = 0.0;
			float uf_lip = 0.0;
			float uf_tone = 1.0;
			float uf_ba = unm_fset(uf_p, w_normal, UNM_ES, UNM_DH, UNM_UP, UNM_FSPACING.x, UNM_FHW.xy, UNM_FDEPTH.x, vec4(4.0, 0.9, 0.25, 0.0), 0.78,
				floor(dot(uf_p, UNM_EN) * (1.0 / 30.0)), 1.0, unm_px, fis_w, uf_vw, uf_par, uf_gentle, 1.0, uf_occ, uf_lip, uf_tone, fis_grad);
			float uf_bb = unm_fset(uf_p, w_normal, UNM_EN, UNM_ES, UNM_ED, UNM_FSPACING.y, UNM_FHW.xy, UNM_FDEPTH.x, vec4(4.0, 0.9, 0.25, 0.0), 0.72,
				uf_ba, 2.0, unm_px, fis_w, uf_vw, uf_par, uf_gentle, 1.0, uf_occ, uf_lip, uf_tone, fis_grad);
			if (unm_dist < unm_fis_near.y) {
				float uf_wn = fis_w * (1.0 - smoothstep(unm_fis_near.x, unm_fis_near.y, unm_dist));
				float uf_amp_w = unm_dist < 25.0 ? 0.05 : 0.0;
				unm_fset(uf_p, w_normal, UNM_DH, UNM_ES, UNM_UP, UNM_FSPACING.z, UNM_FHW.zw, UNM_FDEPTH.y, vec4(2.0, 0.6, 0.2, uf_amp_w), 0.88,
					uf_ba, 3.0, unm_px, uf_wn, uf_vw, uf_par, uf_gentle, 0.0, uf_occ, uf_lip, uf_tone, fis_grad);
				unm_fset(uf_p, w_normal, UNM_DG, UNM_DGU, UNM_UP, UNM_FSPACING.w, UNM_FHW.zw, UNM_FDEPTH.y, vec4(2.0, 0.6, 0.2, uf_amp_w), 0.84,
					uf_bb, 4.0, unm_px, uf_wn, uf_vw, uf_par, uf_gentle, 0.0, uf_occ, uf_lip, uf_tone, fis_grad);
			}
			fis_mul = uf_tone * (1.0 - uf_occ) * (1.0 + 0.25 * uf_lip * (1.0 - uf_occ));
			fis_ao = 1.0 - 0.6 * uf_occ;
			float uf_gl = length(fis_grad);
			fis_grad *= uf_gl > 3.0 ? 3.0 / uf_gl : 1.0;
		}
		float dark = clamp(0.55 * seam.x + 0.45 * joint.x + 0.35 * crack, 0.0, 0.8) * unm_rock;
		mat.albedo_height.rgb *= (1.0 - dark) * fis_mul;
		mat.ao *= (1.0 - 0.5 * dark) * fis_ao;
		// Grooves: the analytic gradients of the seam and joint profiles.
		vec3 g_sig = vec3(UNM_DIP * UNM_DIR.x, 1.0, UNM_DIP * UNM_DIR.y);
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

}  // namespace unmapped::terrain
