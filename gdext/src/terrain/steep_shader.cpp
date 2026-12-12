#include "terrain/steep_shader.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace unmapped::terrain {

namespace {

// Terrain3D's accumulate_material: renamed, with the projection's choice as
// a parameter; a wrapper of the old name calls it once (spec 20.1).
constexpr std::string_view FN_DEF = "void accumulate_material(";
constexpr std::string_view FN_TAIL = "float h, inout material mat) {";
constexpr std::string_view PROJ_IF = "if (i_normal.y <= 0.7071067811865475) {";
constexpr std::string_view DDY = "vec3 base_ddy = dFdyCoarse(v_vertex);";
constexpr std::string_view CALLS[4] = {"index_normal[3], h[3], mat);", "index_normal[2], h[2], mat);", "index_normal[1], h[1], mat);",
                                       "index_normal[0], h[0], mat);"};
constexpr std::string_view FRAGMENT = "void fragment()";
// The material's start (Terrain3D's, or the rock patch's with its sharpness)
// and the end of the four calls: the blend loop goes around them (r21).
constexpr std::string_view MAT_INIT = "material mat = material(vec4(0.0), vec4(0.0), 0., 0., 0., 0.";
constexpr std::string_view MAT_NORMALIZE = "// normalize accumulated values back to 0.0 - 1.0 range.";
// The end of each texture's weight in accumulate_material.
constexpr std::string_view ID_WEIGHT_END = ")) * weight;";
constexpr std::string_view ID_WEIGHT_SCALED = ")) * weight * unm_pw;";
constexpr std::string_view NORMAL_MAP = "vec3 normal_map = fma(normalize(mat.normal_rough.xzy)";
// The end of Terrain3D's "Apply terrain normals" block (crest code after it).
constexpr std::string_view NORMALS_END = "BINORMAL = mat3(VIEW_MATRIX) * w_binormal;";

std::size_t count_of(std::string_view text, std::string_view what) {
    std::size_t n = 0;
    for (std::size_t at = text.find(what); at != std::string_view::npos; at = text.find(what, at + what.size())) {
        ++n;
    }
    return n;
}

std::string f6(float v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.6f", static_cast<double>(v));
    return b;
}

}  // namespace

float steep_side_share(float ny) noexcept {
    const float t = std::clamp((ny - STEEP_SIDE_NY[0]) / (STEEP_SIDE_NY[1] - STEEP_SIDE_NY[0]), 0.0f, 1.0f);
    return 1.0f - t * t * (3.0f - 2.0f * t);
}

float top_stretch(float ny) noexcept { return 1.0f / std::max(ny, 1e-6f); }

float side_stretch_at(float ny, float cos_off) noexcept {
    const float s = std::sqrt(std::max(0.0f, 1.0f - ny * ny));
    return 1.0f / std::max(s * cos_off, 1e-6f);
}

float side_stretch(float ny) noexcept { return side_stretch_at(ny, STEEP_SNAP_COS); }

namespace {
float smooth(float e0, float e1, float x) {
    const float t = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
// The far direction's lower cosine: within the stretch bound, at most 34.5 degrees off.
float dir_limit(float ny) {
    const float sin_s = std::sqrt(std::max(0.0f, 1.0f - ny * ny));
    return std::clamp(1.0f / (STEEP_MAX_STRETCH * std::max(sin_s, 1e-4f)), STEEP_DIR_MAX_COS, 0.92f);
}
}  // namespace

float steep_dir_share(float ny, float cos_far) noexcept { return 0.5f * smooth(dir_limit(ny), STEEP_SNAP_COS, cos_far); }

float steep_soft(float s, float n, float w) noexcept {
    const float c = 0.5f + (n - 0.5f) * (1.0f - w);
    return std::clamp((s - c) / std::max(w, 1e-6f) + 0.5f, 0.0f, 1.0f);
}

float steep_width(float dist_m) noexcept { return STEEP_FAR_WIDTH + (1.0f - STEEP_FAR_WIDTH) * (1.0f - smooth(STEEP_NEAR_M[0], STEEP_NEAR_M[1], dist_m)); }

std::string steep_shader_functions() {
    std::string s;
    s += std::string(STEEP_MARK) + ": functions (spec V3D-13 20.1, 20.4)\n";
    s += "const vec2 UNM_SIDE_NY = vec2(" + f6(STEEP_SIDE_NY[0]) + ", " + f6(STEEP_SIDE_NY[1]) + ");\n";
    s += "const vec2 UNM_NEAR_M = vec2(" + f6(STEEP_NEAR_M[0]) + ", " + f6(STEEP_NEAR_M[1]) + ");\n";
    s += "const float UNM_FAR_WIDTH = " + f6(STEEP_FAR_WIDTH) + ";\n";
    s += "const float UNM_NOISE_INV = " + f6(1.0f / STEEP_NOISE_M) + ";\n";
    s += "const float UNM_MAX_STRETCH = " + f6(STEEP_MAX_STRETCH) + ";\n";
    s += "const float UNM_DIR_MAX_COS = " + f6(STEEP_DIR_MAX_COS) + ";\n";
    s += "const float UNM_SNAP_COS = " + f6(STEEP_SNAP_COS) + ";\n";
    s += "const float UNM_MIN_W = " + f6(STEEP_MIN_WEIGHT) + ";\n";
    s += R"(// The drawn face's normal from the screen derivatives of the view-space
// position, turned into the world (r21: the world position v_vertex is
// thousands of metres from the origin and its float steps of half a
// millimetre made the derivatives near the camera noisy: speckle).
vec3 unm_face_normal(vec3 dx, vec3 dy) {
	vec3 n = cross(dy, dx);
	float l = length(n);
	n = l > 1e-12 ? n / l : vec3(0.0, 1.0, 0.0);
	return n.y < 0.0 ? -n : n;
}
// World-anchored value noise (nothing here reads the screen).
float unm_hash3(vec3 p) {
	p = fract(p * vec3(0.1031, 0.1030, 0.0973));
	p += dot(p, p.yxz + 33.33);
	return fract((p.x + p.y) * p.z);
}
float unm_noise3(vec3 p) {
	vec3 i = floor(p);
	vec3 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	float a = mix(mix(unm_hash3(i), unm_hash3(i + vec3(1.0, 0.0, 0.0)), f.x),
			mix(unm_hash3(i + vec3(0.0, 1.0, 0.0)), unm_hash3(i + vec3(1.0, 1.0, 0.0)), f.x), f.y);
	float b = mix(mix(unm_hash3(i + vec3(0.0, 0.0, 1.0)), unm_hash3(i + vec3(1.0, 0.0, 1.0)), f.x),
			mix(unm_hash3(i + vec3(0.0, 1.0, 1.0)), unm_hash3(i + vec3(1.0, 1.0, 1.0)), f.x), f.y);
	return smoothstep(0.2, 0.8, mix(a, b, f.z));
}
// A share against a noise value over a width: the share itself at width 1, a switch as the width goes to 0.
float unm_soft(float s, float n, float w) {
	float c = 0.5 + (n - 0.5) * (1.0 - w);
	return clamp((s - c) / max(w, 1e-6) + 0.5, 0.0, 1.0);
}
// Terrain3D's eight side directions without trigonometry: the nearest to
// the face's horizontal direction u (Terrain3D's own snap) and the next
// nearest, 45 degrees from it toward u.
vec2 unm_dir_near(vec2 u) {
	vec2 xz = round(u * 1.3065629648763765);
	return xz * (abs(xz.x) + abs(xz.y) > 1.5 ? 0.7071067811865475 : 1.0);
}
vec2 unm_dir_far(vec2 u, vec2 dn) {
	vec2 perp = vec2(-dn.y, dn.x) * (dot(vec2(-dn.y, dn.x), u) < 0.0 ? -1.0 : 1.0);
	return (dn + perp) * 0.7071067811865475;
}
// The side projection's i_normal: the nearest direction (or the next) at the face's slope.
vec3 unm_side_dir(vec3 n, bool far) {
	float sin_s = length(n.xz);
	vec2 u = n.xz / max(sin_s, 1e-6);
	vec2 dn = unm_dir_near(u);
	vec2 d = far ? unm_dir_far(u, dn) : dn;
	return vec3(d.x * sin_s, n.y, d.y * sin_s);
}
// The pixel's projections: x the side share s, y the next direction's share
// d, z and w the first and last projection sampled (0 top-down, 1 nearest
// side, 2 next side; their weights 1 - s, s (1 - d) and s d). Few values,
// since they stay live across Terrain3D's texture reads.
vec4 unm_projections(vec3 n, vec3 wp, float dist) {
	if (n.y >= UNM_SIDE_NY.y) {
		return vec4(0.0);  // gentle: top-down only
	}
	float s = 1.0 - smoothstep(UNM_SIDE_NY.x, UNM_SIDE_NY.y, n.y);
	float sin_s = length(n.xz);
	vec2 u = n.xz / max(sin_s, 1e-6);
	float c_far = dot(u, unm_dir_far(u, unm_dir_near(u)));
	float c_lim = clamp(1.0 / (UNM_MAX_STRETCH * max(sin_s, 1e-4)), UNM_DIR_MAX_COS, 0.92);
	float d = 0.5 * smoothstep(c_lim, UNM_SNAP_COS, c_far);
	// Near: the shares themselves; farther: a world-anchored switch.
	float w = mix(UNM_FAR_WIDTH, 1.0, 1.0 - smoothstep(UNM_NEAR_M.x, UNM_NEAR_M.y, dist));
	if (w < 0.999) {
		vec3 q = wp * UNM_NOISE_INV;
		if (s > 0.0 && s < 1.0) {
			s = unm_soft(s, unm_noise3(q), w);
		}
		if (d > 0.0) {
			d = unm_soft(d, unm_noise3(q + vec3(17.31, 5.13, 31.77)), w);
		}
	}
	s = s < UNM_MIN_W ? 0.0 : (s > 1.0 - UNM_MIN_W ? 1.0 : s);
	d = d < UNM_MIN_W ? 0.0 : (d > 1.0 - UNM_MIN_W ? 1.0 : d);
	float first = s < 1.0 ? 0.0 : (d < 1.0 ? 1.0 : 2.0);
	float last = s > 0.0 ? (d > 0.0 ? 2.0 : 1.0) : 0.0;
	return vec4(s, d, first, last);
}
// Terrain3D's accumulate_material with the projection given and its weight
// (scaling each texture's weight, so the projections add into one material).
void accumulate_material(vec3 base_ddx, vec3 base_ddy, const mat3 TNB, const float weight, const ivec3 index,
			const uint control, const vec2 texture_weight, const ivec2 texture_id, const vec3 i_normal,
			float h, inout material mat, const bool unm_side, const float unm_pw) {
	unm_accumulate_projected(base_ddx, base_ddy, TNB, weight, index, control, texture_weight, texture_id, i_normal, h, mat, unm_side, unm_pw);
}
)";
    return s;
}

std::string crest_shader_functions() {
    std::string s;
    s += std::string(CREST_MARK) + ": functions (spec V3D-13 20.2)\n";
    s += "uniform sampler2D " + std::string(CREST_PARAM) + " : filter_linear, repeat_disable;\n";
    s += "uniform vec3 " + std::string(CREST_MAP_PARAM) + " = vec3(0.0);  // texel uv = xz * x + y; z: strength\n";
    return s;
}

std::string crest_pixel_code() {
    std::string s;
    s += "\t" + std::string(CREST_MARK) + ": pixel (spec V3D-13 20.2)\n";
    s += R"(	if (unm_crest_map.z > 0.0) {
		vec4 ucr = textureLod(unm_crest_tex, v_vertex.xz * unm_crest_map.x + unm_crest_map.y, 0.0);
		float ucr_w = ucr.b * unm_crest_map.z;
		if (ucr_w > 0.002) {
			vec2 ucr_xz = ucr.rg * 2.0 - 1.0;
			vec3 ucr_n = vec3(ucr_xz.x, sqrt(max(1.0 - dot(ucr_xz, ucr_xz), 0.0)), ucr_xz.y);
			w_normal = normalize(mix(w_normal, ucr_n, ucr_w));
			w_tangent = normalize(cross(w_normal, vec3(0.0, 0.0, 1.0)));
			w_binormal = normalize(cross(w_normal, w_tangent));
			if (!flat_terrain_normals) {
				NORMAL = mat3(VIEW_MATRIX) * w_normal;
				TANGENT = mat3(VIEW_MATRIX) * w_tangent;
				BINORMAL = mat3(VIEW_MATRIX) * w_binormal;
			}
		}
	}
)";
    return s;
}

RockShaderPatch patch_steep_shader(std::string_view code, const SteepShaderParams& p) {
    RockShaderPatch out;
    if (!p.steep && !p.crest) {
        out.missing = "nothing to insert";
        return out;
    }
    if (count_of(code, STEEP_MARK) != 0 || count_of(code, CREST_MARK) != 0) {
        out.missing = "already patched";
        return out;
    }
    std::vector<std::string_view> anchors{FRAGMENT};
    if (p.steep) {
        for (const std::string_view a : {FN_DEF, FN_TAIL, PROJ_IF, DDY, CALLS[0], CALLS[1], CALLS[2], CALLS[3], MAT_INIT, MAT_NORMALIZE}) {
            anchors.push_back(a);
        }
        if (p.debug) {
            anchors.push_back(NORMAL_MAP);
        }
    }
    if (p.crest) {
        anchors.push_back(NORMALS_END);
    }
    for (const std::string_view a : anchors) {
        if (count_of(code, a) != 1) {
            out.missing = std::string(a);
            return out;
        }
    }
    std::string c(code);
    auto replace_once = [&c](std::string_view what, const std::string& with) {
        const std::size_t at = c.find(what);
        c.replace(at, what.size(), with);
    };
    const std::string mark = " " + std::string(STEEP_MARK);
    if (p.steep) {
        replace_once(FN_DEF, "void unm_accumulate_projected(");
        replace_once(FN_TAIL, "float h, inout material mat, const bool unm_side, const float unm_pw) {" + mark);
        // Each texture's weight in the function's body is scaled by the projection's.
        {
            const std::size_t body = c.find("void unm_accumulate_projected(");
            const std::size_t end = c.find("\n}\n", body);
            for (std::size_t at = c.find(ID_WEIGHT_END, body); at != std::string::npos && at < end; at = c.find(ID_WEIGHT_END, at + 1)) {
                c.replace(at, ID_WEIGHT_END.size(), ID_WEIGHT_SCALED);
            }
        }
        replace_once(PROJ_IF, "if (unm_side) {" + mark);
        replace_once(DDY, std::string(DDY) + "\n\tvec3 unm_pn = unm_face_normal(mat3(INV_VIEW_MATRIX) * dFdxCoarse(VERTEX), mat3(INV_VIEW_MATRIX) * dFdyCoarse(VERTEX));" + mark);
        for (int k = 0; k < 4; ++k) {
            const std::string i = std::to_string(3 - k);
            replace_once(CALLS[k], "unm_v, h[" + i + "], mat, unm_k > 0, unm_w);" + mark);
        }
        // The loop over the pixel's projections around the four calls (one
        // iteration on most pixels; dynamic bounds, so the calls are not
        // repeated in the code).
        {
            const std::size_t at = c.find(MAT_INIT);
            std::size_t line = c.find('\n', at);
            line = line == std::string::npos ? c.size() : line + 1;
            c.insert(line, "\tvec4 unm_p = unm_projections(unm_pn, v_vertex, length(VERTEX));\n"
                           "\tfor (int unm_k = int(unm_p.z); unm_k <= int(unm_p.w); unm_k++) {" +
                               mark +
                               "\n"
                               "\tfloat unm_w = unm_k == 0 ? 1.0 - unm_p.x : unm_p.x * (unm_k == 1 ? 1.0 - unm_p.y : unm_p.y);\n"
                               "\tvec3 unm_v = unm_k == 0 ? unm_pn : unm_side_dir(unm_pn, unm_k == 2);\n");
        }
        replace_once(MAT_NORMALIZE, "\t}" + mark + "\n\n\t" + std::string(MAT_NORMALIZE));
        if (p.debug) {
            replace_once(NORMAL_MAP, "{ float unm_ds = 1.0 - smoothstep(UNM_SIDE_NY.x, UNM_SIDE_NY.y, unm_pn.y);\n"
                                     "\tmat.albedo_height.rgb = unm_ds > 0.0 && unm_ds < 1.0 ? vec3(1.0, 0.0, 0.0) : "
                                     "(unm_pn.y > 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(0.0, 0.0, 1.0)); }\n\t" +
                                         std::string(NORMAL_MAP));
        }
    }
    if (p.crest) {
        const std::size_t at = c.find(NORMALS_END);
        const std::size_t close = c.find('}', at);
        std::size_t line = c.find('\n', close);
        line = line == std::string::npos ? c.size() : line + 1;
        c.insert(line, crest_pixel_code());
    }
    std::string fns;
    if (p.steep) {
        fns += steep_shader_functions() + "\n";
    }
    if (p.crest) {
        fns += crest_shader_functions() + "\n";
    }
    c.insert(c.find(FRAGMENT), fns);
    out.code = std::move(c);
    return out;
}

}  // namespace unmapped::terrain
