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
    char fades[256];
    std::snprintf(fades, sizeof fades,
                  "\tconst vec2 unm_seam_fade = vec2(%.1f, %.1f);\n\tconst vec2 unm_joint_fade = vec2(%.1f, %.1f);\n"
                  "\tconst vec2 unm_crack_fade = vec2(%.1f, %.1f);\n",
                  static_cast<double>(SEAM_FADE[0]), static_cast<double>(SEAM_FADE[1]), static_cast<double>(JOINT_FADE[0]),
                  static_cast<double>(JOINT_FADE[1]), static_cast<double>(CRACK_FADE[0]), static_cast<double>(CRACK_FADE[1]));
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
	if (unm_rock > 0.01 && unm_dist < unm_seam_fade.y) {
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
		float dark = clamp(0.55 * seam.x + 0.45 * joint.x + 0.35 * crack, 0.0, 0.8) * unm_rock;
		mat.albedo_height.rgb *= 1.0 - dark;
		mat.ao *= 1.0 - 0.5 * dark;
		// Grooves: the analytic gradients of the seam and joint profiles.
		vec3 g_sig = vec3(UNM_DIP * UNM_DIR.x, 1.0, UNM_DIP * UNM_DIR.y);
		vec3 g_j = vec3(unm_strike.x, 0.0, unm_strike.y);
		vec3 grad = (seam.y * sign(d_seam) * 0.06) * g_sig + (joint.y * sign(d_joint) * 0.03) * g_j;
		grad -= w_normal * dot(grad, w_normal);
		grad *= unm_rock;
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
