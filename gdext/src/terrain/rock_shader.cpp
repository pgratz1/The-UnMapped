#include "terrain/rock_shader.hpp"

#include <cmath>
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
    // r9 fissures: the bedding frame (strike, bedding normal, down-dip in the
    // bedding plane) and a per-world offset of the block cells.
    const double dip = static_cast<double>(p.dip_pm) / 1000.0;
    const double nl = std::sqrt(1.0 + dip * dip);
    const double es[3] = {dz == 0.0 ? 0.0 : -dz, 0.0, dx};
    const double en[3] = {dip * dx / nl, 1.0 / nl, dip * dz / nl};
    const double ed[3] = {es[1] * en[2] - es[2] * en[1], es[2] * en[0] - es[0] * en[2], es[0] * en[1] - es[1] * en[0]};
    auto v3 = [](const double* v) { return "vec3(" + fmt(v[0]) + ", " + fmt(v[1]) + ", " + fmt(v[2]) + ")"; };
    s += "const vec3 UNM_ES = " + v3(es) + ";\n";
    s += "const vec3 UNM_EN = " + v3(en) + ";\n";
    s += "const vec3 UNM_ED = " + v3(ed) + ";\n";
    const double dh[3] = {dx, 0.0, dz};
    s += "const vec3 UNM_DH = " + v3(dh) + ";\n";
    s += "const vec3 UNM_FOFF = vec3(" + fmt(ox * 13.0) + ", 0.0, " + fmt(oz * 11.0) + ");\n";
    char cell[160];
    std::snprintf(cell, sizeof cell, "const vec3 UNM_FSPACING = vec3(%.2f, %.2f, %.2f);\n", static_cast<double>(FISSURE_SPACING[0]),
                  static_cast<double>(FISSURE_SPACING[1]), static_cast<double>(FISSURE_SPACING[2]));
    s += cell;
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
// r9 fissures: integer hashes (pcg) and a cheap gradient noise.
vec3 unm_h3(vec3 c) {
	uvec3 v = uvec3(ivec3(c) + ivec3(1048576)) * 1664525u + 1013904223u;
	v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
	v ^= v >> 16u;
	v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
	return vec3(v) * (1.0 / 4294967296.0);
}
vec2 unm_g22(vec2 c) {
	uvec2 v = uvec2(ivec2(c) + ivec2(1048576)) * 1664525u + 1013904223u;
	v.x += v.y * 1664525u; v.y += v.x * 1664525u;
	v ^= v >> 16u;
	v.x += v.y * 1664525u; v.y += v.x * 1664525u;
	v ^= v >> 16u;
	return vec2(v) * (2.0 / 4294967296.0) - 1.0;
}
float unm_fnoise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = p - i;
	vec2 u = f * f * (3.0 - 2.0 * f);
	float a = dot(unm_g22(i), f);
	float b = dot(unm_g22(i + vec2(1.0, 0.0)), f - vec2(1.0, 0.0));
	float c = dot(unm_g22(i + vec2(0.0, 1.0)), f - vec2(0.0, 1.0));
	float d = dot(unm_g22(i + vec2(1.0, 1.0)), f - vec2(1.0, 1.0));
	return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}
// r9 fissures: the nearest plane of a set with jittered spacing; f in units
// of the set's spacing. Returns (signed distance, the plane's index, the
// index of the block the point is in).
vec3 unm_band(float f, float salt) {
	float i = floor(f);
	float best = 1e9;
	float li = i;
	for (int k = -1; k <= 1; k++) {
		float j = i + float(k);
		float dd = f - (j + 0.15 + 0.7 * unm_h3(vec3(j, salt, 0.0)).x);
		if (abs(dd) < abs(best)) {
			best = dd;
			li = j;
		}
	}
	return vec3(best, li, best >= 0.0 ? li : li - 1.0);
}
// One fissure: d metres from its plane, half-width hw, worn lip bw wide on
// side (+1 or -1); px metres per pixel. Returns (darkness, lip, height slope
// along +d). Widened to the pixel; fainter only by the square root of it.
vec3 unm_fissure(float d, float hw, float bw, float side, float px) {
	vec2 ln = unm_line(d, hw, 0.7 * px);
	ln *= inversesqrt(max(hw / max(hw, 0.7 * px), 1e-3));
	float bwe = max(bw, px);
	float t = clamp((abs(d) - hw) / bwe, 0.0, 1.0);
	float on = step(0.0, d * side) * step(hw, abs(d));
	float lip = (1.0 - t) * on * bw / bwe;
	float ls = on * 6.0 * t * (1.0 - t) / bwe * bw / bwe;
	return vec3(ln.x, lip, sign(d) * (0.12 * ln.y + 0.05 * ls));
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

std::string rock_shader_pixel_code() {
    std::string s;
    s += std::string(ROCK_SHADER_MARK) + ": pixel (spec V3D-13 4.8)\n";
    char fades[512];
    std::snprintf(fades, sizeof fades,
                  "\tconst vec2 unm_seam_fade = vec2(%.1f, %.1f);\n\tconst vec2 unm_joint_fade = vec2(%.1f, %.1f);\n"
                  "\tconst vec2 unm_crack_fade = vec2(%.1f, %.1f);\n\tconst vec2 unm_fis_fade = vec2(%.1f, %.1f);\n"
                  "\tconst vec2 unm_fis_px = vec2(%.2f, %.2f);\n",
                  static_cast<double>(SEAM_FADE[0]), static_cast<double>(SEAM_FADE[1]), static_cast<double>(JOINT_FADE[0]),
                  static_cast<double>(JOINT_FADE[1]), static_cast<double>(CRACK_FADE[0]), static_cast<double>(CRACK_FADE[1]),
                  static_cast<double>(FISSURE_FADE[0]), static_cast<double>(FISSURE_FADE[1]), static_cast<double>(FISSURE_PX_FADE[0]),
                  static_cast<double>(FISSURE_PX_FADE[1]));
    s += fades;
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
	if (unm_rock > 0.01 && unm_dist < max(unm_seam_fade.y, unm_fis_fade.y)) {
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
		vec2 joint = unm_line(d_joint, 0.04, unm_px) * (jkeep * f_joint);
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
		// Fissures (r9): block cells in the bedding frame; a crack is a kept face
		// between the two nearest cells.
		float fis_mul = 1.0;
		float fis_ao = 1.0;
		vec3 fis_grad = vec3(0.0);
		float f_fis = (1.0 - smoothstep(unm_fis_fade.x, unm_fis_fade.y, unm_dist)) * (1.0 - smoothstep(unm_fis_px.x, unm_fis_px.y, unm_px));
		float fis_w = f_fis * smoothstep(0.15, 0.8, unm_rock);
		if (fis_w > 0.0) {
			// Three sets of planes (across the strike, along it, the bedding), warped;
			// a plane of one set is present in a block of the other two by a hash.
			vec3 uf_p = v_vertex + UNM_FOFF;
			vec2 uf_wq = vec2(dot(uf_p, UNM_ES), dot(uf_p, UNM_DH) + 0.7 * uf_p.y);
			vec2 uf_wl = uf_wq * (1.0 / 13.0);
			vec2 uf_wb = uf_wq * (1.0 / 45.0);
			vec3 uf_w = uf_p + 4.0 * vec3(unm_fnoise(uf_wb + vec2(1.7, 6.1)), unm_fnoise(uf_wb + vec2(8.3, 2.2)), unm_fnoise(uf_wb.yx + vec2(4.4, 0.5)))
				+ 1.4 * vec3(unm_fnoise(uf_wl), unm_fnoise(uf_wl + vec2(5.2, 1.3)), unm_fnoise(uf_wl.yx + vec2(9.1, 3.7)))
				+ vec3(0.22 * unm_fnoise(uf_wq * (1.0 / 1.7) + vec2(2.9, 8.1)));
			vec3 uf_a = unm_band(dot(uf_w, UNM_ES) / UNM_FSPACING.x, 1.0);
			vec3 uf_b = unm_band(dot(uf_w, UNM_DH) / UNM_FSPACING.y, 2.0);
			vec3 uf_c = unm_band(dot(uf_w, UNM_EN) / UNM_FSPACING.z, 3.0);
			float uf_dens = smoothstep(-0.25, 0.25, unm_fnoise(uf_wq * (1.0 / 90.0) + vec2(3.3, 7.7)) + 0.5 * unm_fnoise(uf_wq * (1.0 / 30.0) + vec2(6.6, 1.1)));
			vec3 uf_ha = unm_h3(vec3(uf_a.y, uf_b.z, uf_c.z) + vec3(0.0, 0.0, 1024.0));
			vec3 uf_hb = unm_h3(vec3(uf_a.z, uf_b.y, uf_c.z) + vec3(0.0, 2048.0, 0.0));
			vec3 uf_hc = unm_h3(vec3(uf_a.z, uf_b.z, uf_c.y) + vec3(3072.0, 0.0, 0.0));
			vec3 uf_ht = unm_h3(vec3(uf_a.z, uf_b.z, uf_c.z) + vec3(0.0, 0.0, 4096.0));
			float uf_ka = step(uf_ha.x, mix(0.12, 0.9, uf_dens));
			float uf_kb = step(uf_hb.x, mix(0.08, 0.8, uf_dens));
			float uf_kc = step(uf_hc.x, mix(0.04, 0.6, uf_dens));
			// A set fades where the surface is nearly parallel to its planes (a smear, not a trace).
			vec3 uf_dn = vec3(dot(w_normal, UNM_ES), dot(w_normal, UNM_DH), dot(w_normal, UNM_EN));
			vec3 uf_ang = smoothstep(vec3(0.1), vec3(0.35), 1.0 - uf_dn * uf_dn);
			float uf_var = 0.6 + 0.8 * clamp(0.5 + 1.5 * unm_fnoise(uf_wq * 0.25 + vec2(11.0, 2.0)), 0.0, 1.0);
			vec3 uf_hw = min(mix(vec3(0.075), vec3(0.4), vec3(uf_ha.y, uf_hb.y, uf_hc.y) * sqrt(vec3(uf_ha.y, uf_hb.y, uf_hc.y))) * uf_var, vec3(0.4));
			vec3 uf_side = sign(vec3(uf_ha.z, uf_hb.z, uf_hc.z) - 0.5);
			vec3 uf_fa = unm_fissure(uf_a.x * UNM_FSPACING.x, uf_hw.x, mix(0.10, 0.25, uf_hb.z), uf_side.x, unm_px) * (uf_ka * uf_ang.x);
			vec3 uf_fb = unm_fissure(uf_b.x * UNM_FSPACING.y, uf_hw.y, mix(0.10, 0.25, uf_hc.z), uf_side.y, unm_px) * (uf_kb * uf_ang.y);
			vec3 uf_fc = unm_fissure(uf_c.x * UNM_FSPACING.z, uf_hw.z, mix(0.10, 0.25, uf_ha.z), uf_side.z, unm_px) * (uf_kc * uf_ang.z);
			float uf_fill = 1.0 - 0.6 * smoothstep(0.0, 0.15, unm_fnoise(uf_wq * (1.0 / 3.0) + vec2(21.0, 5.0)));
			float uf_fd = 0.85 * max(max(uf_fa.x, uf_fb.x), uf_fc.x) * uf_fill;
			float uf_lip = max(max(uf_fa.y, uf_fb.y), uf_fc.y) * (1.0 - uf_fd);
			float uf_tone = 1.0 + 0.3 * (uf_ht.y - 0.5);
			fis_mul = mix(1.0, uf_tone * (1.0 + 0.25 * uf_lip) * (1.0 - uf_fd), fis_w);
			fis_ao = 1.0 - 0.5 * uf_fd * fis_w;
			fis_grad = (UNM_ES * uf_fa.z + UNM_DH * uf_fb.z + UNM_EN * uf_fc.z) * (uf_fill * fis_w);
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
    for (const std::string_view anchor : {ROCK_SHADER_FN_ANCHOR, ROCK_SHADER_ANCHOR}) {
        if (count_of(generated, anchor) != 1) {
            out.missing = std::string(anchor);
            return out;
        }
    }
    const bool sharp = p.kind_sharpness >= 0.0f;
    if (sharp) {
        for (const std::string_view anchor : {ROCK_SHARP_STRUCT_ANCHOR, ROCK_SHARP_MAT_ANCHOR, ROCK_SHARP_LINE_ANCHOR}) {
            if (count_of(generated, anchor) != 1) {
                out.missing = std::string(anchor);
                return out;
            }
        }
    }
    if (count_of(generated, ROCK_SHADER_MARK) != 0) {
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
    out.code.reserve(generated.size() + 8192);
    out.code.append(generated.substr(0, fn));
    out.code += rock_shader_functions(p);
    out.code += "\n";
    out.code.append(generated.substr(fn, line - fn));
    out.code += rock_shader_pixel_code();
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

}  // namespace unmapped::terrain
