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

float side_stretch(float ny) noexcept {
    const float s = std::sqrt(std::max(0.0f, 1.0f - ny * ny));
    return 1.0f / std::max(s * STEEP_SNAP_COS, 1e-6f);
}

std::string steep_shader_functions() {
    std::string s;
    s += std::string(STEEP_MARK) + ": functions (spec V3D-13 20.1)\n";
    s += "const vec2 UNM_SIDE_NY = vec2(" + f6(STEEP_SIDE_NY[0]) + ", " + f6(STEEP_SIDE_NY[1]) + ");\n";
    s += R"(// The drawn face's normal from the screen derivatives of the vertex position.
vec3 unm_face_normal(vec3 dx, vec3 dy) {
	vec3 n = cross(dy, dx);
	float l = length(n);
	n = l > 1e-12 ? n / l : vec3(0.0, 1.0, 0.0);
	return n.y < 0.0 ? -n : n;
}
// Top-down where the face is gentle, the side projection where it is steep;
// over the band each pixel takes one of the two with the probability of its
// share (a screen dither: sampling both cost 0.2 to 0.3 ms in stereo).
void accumulate_material(vec3 base_ddx, vec3 base_ddy, const mat3 TNB, const float weight, const ivec3 index,
			const uint control, const vec2 texture_weight, const ivec2 texture_id, const vec3 i_normal,
			float h, inout material mat, const float unm_dither) {
	float s = 1.0 - smoothstep(UNM_SIDE_NY.x, UNM_SIDE_NY.y, i_normal.y);
	// One projection per pixel, chosen against the pixel's dither over the band.
	unm_accumulate_projected(base_ddx, base_ddy, TNB, weight, index, control, texture_weight, texture_id, i_normal, h, mat, s > unm_dither);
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
        for (const std::string_view a : {FN_DEF, FN_TAIL, PROJ_IF, DDY, CALLS[0], CALLS[1], CALLS[2], CALLS[3]}) {
            anchors.push_back(a);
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
        replace_once(FN_TAIL, "float h, inout material mat, const bool unm_side) {" + mark);
        replace_once(PROJ_IF, "if (unm_side) {" + mark);
        replace_once(DDY, std::string(DDY) + "\n\tvec3 unm_pn = unm_face_normal(base_ddx, base_ddy);" + mark +
                                    "\n\tfloat unm_dither = fract(52.9829189 * fract(dot(FRAGCOORD.xy, vec2(0.06711056, 0.00583715))));" + mark);
        for (int k = 0; k < 4; ++k) {
            const std::string i = std::to_string(3 - k);
            replace_once(CALLS[k], "unm_pn, h[" + i + "], mat, unm_dither);" + mark);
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
