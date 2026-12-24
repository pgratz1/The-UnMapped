// Real vegetation and rock models of the preview (spec V3D-08 6, 7.4, 9):
// loading the prepared glb files and their maps once per process, the
// materials, the meshes of the near tier and the scenes of Terrain3D's
// far tier, the tints, key V and the bench's model line.
//
// The assets are not Godot resources: game/assets/vegetation/.gdignore
// keeps the editor from importing them. Each file is read with
// FileAccess::get_file_as_bytes, a glb is parsed by GLTFDocument from the
// bytes with an empty base path (the glb holds no image, so nothing is
// loaded through ResourceLoader and nothing is written), and each image is
// decoded from its bytes (W47).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <set>
#include <tuple>
#include <string>
#include <utility>
#include <vector>

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/base_material3d.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/gltf_document.hpp>
#include <godot_cpp/classes/gltf_mesh.hpp>
#include <godot_cpp/classes/gltf_node.hpp>
#include <godot_cpp/classes/gltf_state.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/importer_mesh.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/packed_scene.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/boulders.hpp"
#include "terrain/near_cells.hpp"
#include "terrain/rock_footprint.hpp"
#include "terrain/species.hpp"
#include "terrain/terrain_preview.hpp"
#include "terrain/wind.hpp"

namespace unmapped {

namespace {

std::uint64_t now_usec() { return godot::Time::get_singleton()->get_ticks_usec(); }

godot::String to_godot(const std::string& text) { return godot::String::utf8(text.c_str(), static_cast<int64_t>(text.size())); }

double srgb_to_linear(double c) { return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); }

// Headset feedback 1: the linear mean of the covered foliage texels, each
// weighted by the shaders' leafiness (green over red and blue, smoothstep
// 1.04 to 1.25), so bark in an atlas or an impostor does not count.
std::array<double, 3> leafy_mean(const std::vector<std::uint8_t>& rgb, const std::vector<std::uint8_t>& op) {
    std::array<double, 3> s{};
    double n = 0.0;
    for (std::size_t i = 0; i < op.size(); i += 5) {
        if (op[i] < 128) {
            continue;
        }
        const double r = srgb_to_linear(rgb[3 * i] / 255.0);
        const double g = srgb_to_linear(rgb[3 * i + 1] / 255.0);
        const double b = srgb_to_linear(rgb[3 * i + 2] / 255.0);
        const double t = std::clamp((g / std::max({r, b, 0.002}) - 1.04) / (1.25 - 1.04), 0.0, 1.0);
        const double w = t * t * (3.0 - 2.0 * t);
        s[0] += w * r;
        s[1] += w * g;
        s[2] += w * b;
        n += w;
    }
    if (!(n > 0.0)) {
        return {0.0, 0.0, 0.0};
    }
    return {s[0] / n, s[1] / n, s[2] / n};
}

float srgb_encode(float c) {
    const double v = std::clamp(static_cast<double>(c), 0.0, 1.0);
    return static_cast<float>(v <= 0.0031308 ? v * 12.92 : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055);
}

// V3D-02 6.2's map colours (sRGB): crown, needles, shrub, trunk, snag.
constexpr const char* ROCK_DETAIL_PATH = "res://assets/rock/rock_boulder_dry/rock_boulder_dry_diff_1k.jpg";  // V3D-14 6.13
constexpr std::uint32_t MAP_CROWN = 0x3F6A2E;
constexpr std::uint32_t MAP_NEEDLES = 0x2B4A2C;
constexpr std::uint32_t MAP_SHRUB = 0x55663A;
constexpr std::uint32_t MAP_TRUNK = 0x5A4632;
constexpr std::uint32_t MAP_SNAG = 0x4E453C;
constexpr double TINT_K = 0.25;  // 6.4
// V3D-09 tune 2: c6 cell gains (compute_open_tints) and far dead impostors.
constexpr double C6_CELL_LUMA_SHARE = 0.9;
// The fern pass's cover tints (c8 to c11): one fern green (linear; sRGB
// 88, 110, 48) for bracken and ferns, and a brightness lift per kind.
constexpr std::array<double, 3> FERN_GREEN_LIN = {0.0976, 0.1559, 0.0296};
constexpr std::array<double, 4> SCAN_COVER_LIFT = {1.1, 1.1, 1.0, 1.05};
constexpr double C6_CELL_GAIN_MAX = 3.0;
// As tuned (V3D-08 tuning round): leaves and impostors take the map
// colour's hue at 0.6, so spruce (an olive-grey atlas) reads dark green and
// a forest seen from kilometres away is green, not olive-black; bark keeps
// 6.4's 0.25.
constexpr double TINT_K_FOLIAGE = 0.6;
constexpr float IMPOSTOR_CROWN_SHADE = 0.94f;  // also the class shader's default

}  // namespace

// The leaf and impostor shader (V3D-08 tuning round). A StandardMaterial3D
// with cull disabled flips the normal of a back face, so a card whose
// normal leans up is lit as if it faced the ground from behind: impostors
// read black from half the directions. Here the authored normal is used on
// both faces and bent towards straight up (leaves 0.45, impostors 0.85), so
// a tree is lit about as the ground from every side and every LOD agrees.
// Impostors do not receive shadows (shadows_disabled): their top card
// would shade their own side cards. Each instance's colour carries a small
// hue and value jitter from a hash of its origin, the same at every LOD.
// The tint is linear and not clamped.
std::string lod_fade_glsl(Part part) {
    // V3D-08 second tuning round (Paul, 2026-11-29: tree pop-in): each
    // instance switches LOD at its own distance, the nominal switch times
    // 1 + LOD_SPREAD (h - 0.5) with h a hash of its origin (the same at
    // every LOD), and crosses over a dither band of +-LOD_SOFT of that
    // distance. LOD k keeps a pixel where t < out_k and LOD k + 1 where
    // t >= 1 - in_k+1 = out_k (t the screen's interleaved gradient noise),
    // so the two LODs together cover each pixel once. The distance is to
    // the main camera (the global uniform unmapped_camera), so the shadow
    // pass picks the same LOD as the view.
    switch (part) {
        case Part::declarations:
            return R"(global uniform vec3 unmapped_camera;
global uniform float unmapped_lod_scale;
global uniform float unmapped_impostor_scale;
uniform float lod_in = 0.0;
uniform float lod_out = 0.0;
uniform bool lod_in_impostor = false;
uniform bool lod_out_impostor = false;
uniform float lod_spread = )" + std::to_string(terrain::LOD_SPREAD) + R"(;
uniform float lod_soft = )" + std::to_string(terrain::LOD_SOFT) + R"(;
varying flat vec2 lod_fade;
)";
        case Part::vertex:
            return R"(	{
		vec3 lo = MODEL_MATRIX[3].xyz;
		uint lh = uint(int(floor(lo.x * 4.0)) + 1048576) * 2246822519u;
		lh ^= uint(int(floor(lo.z * 4.0)) + 1048576) * 3266489917u;
		lh ^= lh >> 13u;
		lh *= 668265263u;
		lh ^= lh >> 16u;
		float lk = 1.0 + lod_spread * (float(lh & 65535u) / 65535.0 - 0.5);
		float ld = distance(lo, unmapped_camera);
		float si = lod_in * lk * (lod_in_impostor ? unmapped_impostor_scale : unmapped_lod_scale);
		float so = lod_out * lk * (lod_out_impostor ? unmapped_impostor_scale : unmapped_lod_scale);
		lod_fade = vec2(lod_in > 0.0 ? smoothstep(si * (1.0 - lod_soft), si * (1.0 + lod_soft), ld) : 1.0,
		                lod_out > 0.0 ? 1.0 - smoothstep(so * (1.0 - lod_soft), so * (1.0 + lod_soft), ld) : 1.0);
		if (lod_fade.x <= 0.0 || lod_fade.y <= 0.0) {
			VERTEX = vec3(0.0);  // every pixel would be discarded: no triangles
		}
	}
)";
        case Part::fragment:
            return R"(	{
		float lt = fract(52.9829189 * fract(dot(FRAGCOORD.xy, vec2(0.06711056, 0.00583715))));
		if (lt < 1.0 - lod_fade.x || lt >= lod_fade.y) {
			discard;
		}
	}
)";
    }
    return {};
}

// V3D-14 r10 (6.16): the foliage specular as a GLSL constant.
std::string foliage_specular_glsl() {
    return "const float FOLIAGE_SPECULAR = " + std::to_string(terrain::FOLIAGE_SPECULAR) + ";\n";
}

std::string foliage_shader_code(bool impostor, bool sway) {
    sway = sway && !impostor;  // V3D-14 7.2: impostor cards never sway
    std::string code = "shader_type spatial;\nrender_mode cull_disabled, depth_draw_opaque";
    code += impostor ? ", shadows_disabled;\n" : ";\n";
    code += foliage_specular_glsl();
    code += lod_fade_glsl(Part::declarations);
    if (sway) {
        code += terrain::sway_glsl_declarations(terrain::SwayTarget::leaf);
    }
    code += R"(uniform sampler2D albedo_tex : source_color, filter_linear_mipmap_anisotropic;
uniform sampler2D normal_tex : hint_normal, filter_linear_mipmap_anisotropic;
uniform bool use_normal_map = false;
uniform vec3 tint = vec3(1.0);
uniform vec3 bark_tint = vec3(1.0);
uniform vec3 backlight_colour : source_color = vec3(0.0);
uniform float up_bend = 0.45;
uniform float crown_shade = 1.0;
// V3D-16 part 9: LOD 1's leaves times the model's measured lod1_shade where
// LOD 1 casts no shadow and LOD 0 does (unmapped_lod1_shade 1).
uniform float lod1_shade = 1.0;
global uniform float unmapped_lod1_shade;
uniform float jitter = 0.10;
varying vec3 vary;
void vertex() {
	vec3 o = MODEL_MATRIX[3].xyz;
	uint hx = uint(int(floor(o.x * 2.0)) + 262144) * 2654435761u;
	hx ^= uint(int(floor(o.z * 2.0)) + 262144) * 2246822519u;
	hx ^= hx >> 15u;
	hx *= 739982445u;
	hx ^= hx >> 12u;
	float h1 = float(hx & 65535u) / 65535.0 - 0.5;
	float h2 = float(hx >> 16u) / 65535.0 - 0.5;
	vary = vec3(1.0 + jitter * h1 + 0.5 * jitter * h2, 1.0 + 0.5 * jitter * h2, 1.0 - jitter * h1 + 0.5 * jitter * h2);
)";
    if (sway) {
        code += terrain::sway_glsl_block(terrain::SwayTarget::leaf);  // V3D-14 7.3: before the LOD block
    }
    code += lod_fade_glsl(Part::vertex);
    code += R"(}
void fragment() {
)";
    code += lod_fade_glsl(Part::fragment);
    code += R"(	vec4 a = texture(albedo_tex, UV);
	// Headset feedback 1: the foliage tint only on foliage texels; bark
	// in a leaf atlas (LOLIPOP's trunk bases) or an impostor (the trunk)
	// takes the bark's tint, as the model's bark does.
	float leafy = smoothstep(1.04, 1.25, a.g / max(max(a.r, a.b), 0.002));
	ALBEDO = a.rgb * mix(bark_tint, tint, leafy) * COLOR.rgb * vary * crown_shade * mix(1.0, lod1_shade, unmapped_lod1_shade);
	ALPHA = a.a;
	ALPHA_SCISSOR_THRESHOLD = 0.5;
	vec3 n = FRONT_FACING ? NORMAL : -NORMAL;
	vec3 up = (VIEW_MATRIX * vec4(0.0, 1.0, 0.0, 0.0)).xyz;
	NORMAL = normalize(mix(n, up, up_bend));
	if (use_normal_map) {
		NORMAL_MAP = texture(normal_tex, UV).rgb;
		NORMAL_MAP_DEPTH = 0.5;
	}
	ROUGHNESS = 0.9;
	SPECULAR = FOLIAGE_SPECULAR;
	BACKLIGHT = backlight_colour;
}
)";
    return code;
}

std::string model_shader_code(bool two_sided, bool snow, bool sway) {
    // Bark, rocks and the plain hulls (as StandardMaterial3D before the
    // second tuning round: albedo map times the sRGB albedo colour times the
    // instance colour, normal map, roughness from the red channel), with the
    // per-instance LOD dither. two_sided: drawn without culling (mirrored
    // instances), the normal turned towards the viewer.
    std::string code = two_sided ? "shader_type spatial;\nrender_mode cull_disabled;\n" : "shader_type spatial;\nrender_mode cull_back;\n";
    code += lod_fade_glsl(Part::declarations);
    if (sway) {
        code += terrain::sway_glsl_declarations(terrain::SwayTarget::bark);
    }
    code += R"(uniform vec4 albedo_colour : source_color = vec4(1.0);
uniform sampler2D albedo_tex : source_color, filter_linear_mipmap_anisotropic;
uniform bool use_albedo = false;
uniform sampler2D normal_tex : hint_normal, filter_linear_mipmap_anisotropic;
uniform bool use_normal_map = false;
uniform sampler2D rough_tex : hint_default_white, filter_linear_mipmap_anisotropic;
uniform bool use_rough = false;
uniform float roughness = 0.9;
void vertex() {
)";
    if (sway) {
        code += terrain::sway_glsl_block(terrain::SwayTarget::bark);  // V3D-14 7.3: before the LOD block
    }
    code += lod_fade_glsl(Part::vertex);
    code += R"(}
void fragment() {
)";
    code += lod_fade_glsl(Part::fragment);
    code += R"(	vec3 c = albedo_colour.rgb * COLOR.rgb;
	if (use_albedo) {
		c *= texture(albedo_tex, UV).rgb;
	}
SNOW	ALBEDO = c;
TWO_SIDED	if (use_normal_map) {
		NORMAL_MAP = texture(normal_tex, UV).rgb;
	}
	ROUGHNESS = use_rough ? texture(rough_tex, UV).r : roughness;
}
)";
    // V3D-13 13x: rocks carry their ground's snow share as 1 - COLOR.a
    // (boulder_buffer_ground) and take the snow's colour on up-facing parts.
    code.replace(code.find("SNOW"), 4,
                 snow ? "\t{\n\t\tfloat sn = 1.0 - COLOR.a;\n\t\tif (sn > 0.01) {\n\t\t\tvec3 wn = (INV_VIEW_MATRIX * vec4(NORMAL, 0.0)).xyz;\n"
                        "\t\t\tc = mix(c, unmapped_snow_colour, sn * smoothstep(0.45, 0.8, wn.y));\n\t\t}\n\t}\n"
                      : "");
    if (snow) {
        code.insert(code.find("uniform vec4 albedo_colour"), "global uniform vec3 unmapped_snow_colour;\n");
        // V3D-14 6.13 (Paul: a boulder of a few metres blurry up close): the
        // models' 1k maps stretched over a scaled boulder give 1 to 2 cm a
        // texel; within ROCK_DETAIL_FAR_M a tileable rock texture laid
        // triplanar in world space (ROCK_DETAIL_PER_M tiles a metre) adds the
        // fine grain the ground has, as a luminance ratio about its mean (the
        // colour stays the model's and the tone's).
        code.insert(code.find("uniform vec4 albedo_colour"),
                    "uniform sampler2D detail_tex : source_color, filter_linear_mipmap_anisotropic, repeat_enable;\n"
                    "uniform bool use_detail = false;\nuniform float detail_mean = 0.2;\n"
                    "varying vec3 rd_pos;\nvarying vec3 rd_nrm;\n");
        code.insert(code.find("void vertex() {\n") + 16,
                    "\trd_pos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;\n\trd_nrm = mat3(MODEL_MATRIX) * NORMAL;\n");
        code.insert(code.find("\tALBEDO = c;"),
                    "\tif (use_detail) {\n"
                    "\t\tfloat rw = " + std::to_string(terrain::ROCK_DETAIL_STRENGTH) + " * (1.0 - smoothstep(" + std::to_string(terrain::ROCK_DETAIL_NEAR_M) + ", " +
                        std::to_string(terrain::ROCK_DETAIL_FAR_M) + ", length(rd_pos - CAMERA_POSITION_WORLD)));\n"
                    "\t\tif (rw > 0.002) {\n"
                    "\t\t\tvec3 bw = pow(abs(normalize(rd_nrm)), vec3(4.0));\n\t\t\tbw /= bw.x + bw.y + bw.z;\n"
                    "\t\t\tvec3 rp = rd_pos * " + std::to_string(terrain::ROCK_DETAIL_PER_M) + ";\n"
                    "\t\t\tvec3 rt = texture(detail_tex, rp.zy).rgb * bw.x + texture(detail_tex, rp.xz).rgb * bw.y + texture(detail_tex, rp.xy).rgb * bw.z;\n"
                    "\t\t\tfloat rl = dot(rt, vec3(0.2126, 0.7152, 0.0722)) / detail_mean;\n"
                    "\t\t\tc *= mix(1.0, clamp(rl, 0.35, 2.0), rw);\n"
                    "\t\t}\n\t}\n");
    }
    code.replace(code.find("TWO_SIDED"), 9, two_sided ? "\tif (dot(NORMAL, VIEW) < 0.0) {\n\t\tNORMAL = -NORMAL;\n\t}\n" : "");
    return code;
}

std::string impostor_class_shader_code() {
    // Headset feedback 2 (cards from above): a model's crown shades its own
    // leaves (tree shadows on), which takes the sun's warm green off them
    // and leaves the sky's light; a card's cards are lit whole. Seen from
    // above the cards drew 6 % greener (crown pixels, 40 to 80 m up, 30 to
    // 60 degrees down, the 1024 forest start). down_tint scales a card's
    // colour by how far the camera looks down on it (dot(VIEW, up), 0 from
    // the side, so the side view of feedback 1 stays as tuned): measured
    // after, crowns R -1.5 to +0.5 %, G +0.9 to +2.5 %, B -4.7 to -0.9 %.
    // V3D-09 8.1: one unit 3-card mesh per class; the instance colour's alpha
    // holds its atlas cell (cell / 31), which sizes the cards (cell_dims: the
    // side cards' half width and height, the top card's height and half
    // size), moves the UV into the cell of the 8 x 4 atlas and picks the
    // cell's tint. Otherwise as the impostor of foliage_shader_code(true).
    std::string code = "shader_type spatial;\nrender_mode cull_disabled, depth_draw_opaque;\n";
    code += foliage_specular_glsl();
    code += lod_fade_glsl(Part::declarations);
    code += R"(uniform sampler2D albedo_tex : source_color, filter_linear_mipmap_anisotropic;
uniform vec4 cell_dims[32];
uniform vec3 cell_tint[32];
uniform vec3 cell_bark[32];
uniform vec4 cell_top[32];
uniform vec4 ref_top = vec4(0.5, 0.0, 0.5, 0.5);
uniform vec3 backlight_colour : source_color = vec3(0.0);
uniform float up_bend = 0.45;
uniform float crown_shade = 0.94;
// V3D-13 13x: a card seen against the sun is dimmed by up to backlit_dim
// (IMPOSTOR_BACKLIT_DIM): the models' visible side is then their shaded
// side, the card's bent normal stays lit from above.
global uniform vec3 unmapped_sun_toward;
uniform float backlit_dim = )" + std::to_string(terrain::IMPOSTOR_BACKLIT_DIM) + R"(;
uniform float jitter = 0.10;
uniform vec3 down_tint = vec3(1.06, 0.84, 1.12);
uniform float card_top_hide = )" + std::to_string(terrain::IMPOSTOR_TOP_HIDE_DEG) + R"(;
uniform float card_top_full = )" + std::to_string(terrain::IMPOSTOR_TOP_FULL_DEG) + R"(;
uniform float card_side_full = )" + std::to_string(terrain::IMPOSTOR_SIDE_FULL_DEG) + R"(;
uniform float card_side_hide = )" + std::to_string(terrain::IMPOSTOR_SIDE_HIDE_DEG) + R"(;
varying vec3 vary;
varying vec3 ctint;
varying vec3 cbark;
varying flat vec2 card_band;
varying flat float backlit;
void vertex() {
	int cell = clamp(int(COLOR.a * 31.0 + 0.5), 0, 31);
	{
		vec2 tc = MODEL_MATRIX[3].xz - unmapped_camera.xz;
		vec2 st = unmapped_sun_toward.xz;
		backlit = length(tc) > 0.01 && length(st) > 0.01 ? max(0.0, dot(normalize(tc), normalize(st))) : 0.0;
	}
	vec4 d = cell_dims[cell];
	// Headset feedback 3 (P): the cards by view angle (species.hpp,
	// impostor_card_weights), per instance from the head centre to the
	// instance's centre; a card keeps the pixels whose dither is in
	// card_band. The shadow pass casts with the side cards only.
	{
		bool top_card = NORMAL.y > 0.9;
		vec3 cv = unmapped_camera - (MODEL_MATRIX * vec4(0.0, 0.5 * d.y, 0.0, 1.0)).xyz;
		float ce = degrees(asin(clamp(cv.y / max(length(cv), 0.001), -1.0, 1.0)));
		float wt = clamp((ce - card_top_hide) / (card_top_full - card_top_hide), 0.0, 1.0);
		float ws = 1.0 - clamp((ce - card_side_full) / (card_side_hide - card_side_full), 0.0, 1.0);
		if (IN_SHADOW_PASS) {
			wt = 0.0;
			ws = 1.0;
		}
		card_band = top_card ? vec2(0.0, wt) : vec2(1.0 - ws, 1.0);
	}
	if (NORMAL.y > 0.9) {
		VERTEX = vec3(VERTEX.x * d.w, d.z, VERTEX.z * d.w);
		vec4 t = cell_top[cell];
		UV = t.xy + (UV - ref_top.xy) / ref_top.zw * t.zw;
	} else {
		VERTEX = vec3(VERTEX.x * d.x, VERTEX.y * d.y, VERTEX.z * d.x);
	}
	UV = (vec2(float(cell % 8), float(cell / 8)) + UV) * vec2(0.125, 0.25);
	ctint = cell_tint[cell];
	cbark = cell_bark[cell];
	vec3 o = MODEL_MATRIX[3].xyz;
	uint hx = uint(int(floor(o.x * 2.0)) + 262144) * 2654435761u;
	hx ^= uint(int(floor(o.z * 2.0)) + 262144) * 2246822519u;
	hx ^= hx >> 15u;
	hx *= 739982445u;
	hx ^= hx >> 12u;
	float h1 = float(hx & 65535u) / 65535.0 - 0.5;
	float h2 = float(hx >> 16u) / 65535.0 - 0.5;
	vary = vec3(1.0 + jitter * h1 + 0.5 * jitter * h2, 1.0 + 0.5 * jitter * h2, 1.0 - jitter * h1 + 0.5 * jitter * h2);
	if (card_band.y <= card_band.x) {
		VERTEX = vec3(0.0);  // the card is hidden at this angle: no triangles
	}
)";
    code += lod_fade_glsl(Part::vertex);
    code += R"(}
void fragment() {
)";
    code += lod_fade_glsl(Part::fragment);
    code += R"(	{
		// The LOD switch's dither pattern, shifted so that it does not
		// line up with the LOD crossfade's.
		float ct = fract(52.9829189 * fract(dot(FRAGCOORD.xy + vec2(113.0, 71.0), vec2(0.06711056, 0.00583715))));
		if (ct < card_band.x || ct >= card_band.y) {
			discard;
		}
	}
	vec4 a = texture(albedo_tex, UV);
	// Headset feedback 1: the foliage tint only on foliage texels; bark
	// in a leaf atlas (LOLIPOP's trunk bases) or an impostor (the trunk)
	// takes the bark's tint, as the model's bark does.
	float leafy = smoothstep(1.04, 1.25, a.g / max(max(a.r, a.b), 0.002));
	vec3 up = (VIEW_MATRIX * vec4(0.0, 1.0, 0.0, 0.0)).xyz;
	ALBEDO = a.rgb * mix(cbark, ctint, leafy) * COLOR.rgb * vary * crown_shade * (1.0 - backlit_dim * backlit) * mix(vec3(1.0), down_tint, clamp(dot(VIEW, up), 0.0, 1.0));
	ALPHA = a.a;
	ALPHA_SCISSOR_THRESHOLD = 0.5;
	vec3 n = FRONT_FACING ? NORMAL : -NORMAL;
	NORMAL = normalize(mix(n, up, up_bend));
	ROUGHNESS = 0.9;
	SPECULAR = FOLIAGE_SPECULAR;
	BACKLIGHT = backlight_colour;
}
)";
    return code;
}

namespace {

struct Decoded {
    godot::Ref<godot::Image> image;
};

godot::Ref<godot::Image> decode_image(const godot::PackedByteArray& bytes, const std::string& file) {
    godot::Ref<godot::Image> im;
    im.instantiate();
    const bool png = file.size() > 4 && file.substr(file.size() - 4) == ".png";
    const godot::Error e = png ? im->load_png_from_buffer(bytes) : im->load_jpg_from_buffer(bytes);
    if (e != godot::OK || im->is_empty()) {
        return {};
    }
    return im;
}

std::vector<std::uint8_t> image_bytes(const godot::Ref<godot::Image>& im) {
    const godot::PackedByteArray d = im->get_data();
    std::vector<std::uint8_t> out(static_cast<std::size_t>(d.size()));
    if (!out.empty()) {
        std::memcpy(out.data(), d.ptr(), out.size());
    }
    return out;
}

// The meshes of a glb's nodes lod0 .. lod<count-1>, as importer meshes.
bool read_glb(const godot::PackedByteArray& bytes, int count, std::vector<godot::Ref<godot::ImporterMesh>>& out, std::string& problem) {
    godot::Ref<godot::GLTFDocument> doc;
    doc.instantiate();
    godot::Ref<godot::GLTFState> state;
    state.instantiate();
    const godot::Error e = doc->append_from_buffer(bytes, "", state);
    if (e != godot::OK) {
        problem = "glTF parse error " + std::to_string(static_cast<int>(e));
        return false;
    }
    const godot::TypedArray<godot::GLTFNode> nodes = state->get_nodes();
    const godot::TypedArray<godot::GLTFMesh> meshes = state->get_meshes();
    out.assign(static_cast<std::size_t>(count), godot::Ref<godot::ImporterMesh>());
    for (int64_t i = 0; i < nodes.size(); ++i) {
        const godot::Ref<godot::GLTFNode> node = nodes[i];
        if (node.is_null() || node->get_mesh() < 0 || node->get_mesh() >= meshes.size()) {
            continue;
        }
        godot::String name = node->get_original_name();
        if (name.is_empty()) {
            name = node->get_name();
        }
        for (int l = 0; l < count; ++l) {
            if (name == godot::String("lod") + godot::String::num_int64(l)) {
                const godot::Ref<godot::GLTFMesh> gm = meshes[node->get_mesh()];
                out[static_cast<std::size_t>(l)] = gm->get_mesh();
            }
        }
    }
    for (int l = 0; l < count; ++l) {
        if (out[static_cast<std::size_t>(l)].is_null()) {
            problem = "no node lod" + std::to_string(l);
            return false;
        }
    }
    return true;
}

}  // namespace

bool TerrainPreview::build_real_models() {
    if (models_.tried) {
        return models_.ok;
    }
    models_ = RealModelSet{};
    models_.tried = true;
    models_.branch_check = branch_check_opt_;  // V3D-13 13x: --branch-check
    ++model_builds_;
    const std::uint64_t t_start = now_usec();
    const godot::String root = model_root_.is_empty() ? godot::String(terrain::MODEL_ROOT) : model_root_;
    auto fail = [this](const std::string& problem) {
        models_.ok = false;
        models_.problem = problem;
        models_.mask = 0;
        godot::UtilityFunctions::printerr("TerrainPreview: real models not used: ", to_godot(problem));
        return false;
    };
    // Step 1: the manifest, presence and byte counts.
    std::uint64_t t0 = now_usec();
    const godot::PackedByteArray mbytes = godot::FileAccess::get_file_as_bytes(root + godot::String(terrain::MODEL_MANIFEST_FILE));
    if (mbytes.size() == 0) {
        return fail(std::string(terrain::MODEL_MANIFEST_FILE) + " missing");
    }
    std::string error;
    const std::optional<terrain::ModelManifest> manifest = terrain::parse_model_manifest(
        std::string_view(reinterpret_cast<const char*>(mbytes.ptr()), static_cast<std::size_t>(mbytes.size())), &error);
    if (!manifest) {
        return fail(error);
    }
    if (std::string p = terrain::model_manifest_structure_problem(*manifest); !p.empty()) {
        return fail(p);
    }
    models_.manifest = *manifest;
    struct Files {
        std::array<godot::PackedByteArray, terrain::MODEL_ROLES> bytes;
    };
    std::vector<Files> files(manifest->assets.size());
    for (std::size_t a = 0; a < manifest->assets.size(); ++a) {
        const terrain::ModelAsset& asset = manifest->assets[a];
        for (const terrain::ModelFile& f : asset.files) {
            const godot::String path = root + to_godot(asset.name) + "/" + to_godot(f.file);
            godot::PackedByteArray b = godot::FileAccess::get_file_as_bytes(path);
            if (b.size() == 0) {
                return fail(asset.name + "/" + f.file + " missing");
            }
            if (static_cast<std::uint64_t>(b.size()) != f.bytes) {
                return fail(asset.name + "/" + f.file + ": " + std::to_string(b.size()) + " bytes, the manifest says " +
                            std::to_string(f.bytes));
            }
            models_.file_bytes += f.bytes;
            files[a].bytes[static_cast<std::size_t>(f.role)] = std::move(b);
        }
    }
    models_.read_usec = now_usec() - t0;

    // Step 3: images and materials per asset.
    auto texture = [this](const godot::Ref<godot::Image>& im) {
        models_.video_bytes += static_cast<std::uint64_t>(im->get_data_size());
        return godot::ImageTexture::create_from_image(im);
    };
    auto colour_tex = [&](const godot::PackedByteArray& b, const std::string& file) -> godot::Ref<godot::Texture2D> {
        std::uint64_t t = now_usec();
        godot::Ref<godot::Image> im = decode_image(b, file);
        models_.images_usec += now_usec() - t;
        if (im.is_null()) {
            return {};
        }
        t = now_usec();
        im->convert(godot::Image::FORMAT_RGB8);
        im->generate_mipmaps();
        im->compress(godot::Image::COMPRESS_S3TC);
        models_.compress_usec += now_usec() - t;
        return texture(im);
    };
    auto normal_tex = [&](const godot::PackedByteArray& b, const std::string& file) -> godot::Ref<godot::Texture2D> {
        std::uint64_t t = now_usec();
        godot::Ref<godot::Image> im = decode_image(b, file);
        models_.images_usec += now_usec() - t;
        if (im.is_null()) {
            return {};
        }
        t = now_usec();
        im->convert(godot::Image::FORMAT_RGB8);
        im->generate_mipmaps(true);
        im->compress(godot::Image::COMPRESS_S3TC, godot::Image::COMPRESS_SOURCE_NORMAL);
        models_.compress_usec += now_usec() - t;
        return texture(im);
    };
    auto grey_tex = [&](const godot::PackedByteArray& b, const std::string& file) -> godot::Ref<godot::Texture2D> {
        std::uint64_t t = now_usec();
        godot::Ref<godot::Image> im = decode_image(b, file);
        models_.images_usec += now_usec() - t;
        if (im.is_null()) {
            return {};
        }
        t = now_usec();
        im->convert(godot::Image::FORMAT_L8);
        im->generate_mipmaps();
        im->compress(godot::Image::COMPRESS_S3TC);
        models_.compress_usec += now_usec() - t;
        return texture(im);
    };
    // Colour and opacity to RGBA with coverage-kept mipmaps (7.4); the
    // alpha-weighted linear mean of the colour in *mean.
    auto foliage_tex = [&](const godot::PackedByteArray& cb, const std::string& cf, const godot::PackedByteArray& ob,
                           const std::string& of, std::array<double, 3>* mean, bool summer,
                           std::array<double, 8>* cell_luma = nullptr, std::array<double, 3>* leafy = nullptr) -> godot::Ref<godot::Texture2D> {
        std::uint64_t t = now_usec();
        godot::Ref<godot::Image> c = decode_image(cb, cf);
        godot::Ref<godot::Image> o = decode_image(ob, of);
        models_.images_usec += now_usec() - t;
        if (c.is_null() || o.is_null()) {
            return {};
        }
        t = now_usec();
        c->convert(godot::Image::FORMAT_RGB8);
        o->convert(godot::Image::FORMAT_L8);
        const int w = c->get_width();
        const int h = c->get_height();
        if (o->get_width() != w || o->get_height() != h) {
            o->resize(w, h, godot::Image::INTERPOLATE_LANCZOS);
        }
        std::vector<std::uint8_t> rgb = image_bytes(c);
        const std::vector<std::uint8_t> op = image_bytes(o);
        if (summer) {
            terrain::summer_foliage(rgb);
        }
        if (mean != nullptr) {
            std::array<double, 3> s{};
            double n = 0.0;
            for (std::size_t i = 0; i < op.size(); i += 7) {
                if (op[i] >= 128) {
                    for (std::size_t k = 0; k < 3; ++k) {
                        s[k] += srgb_to_linear(static_cast<double>(rgb[3 * i + k]) / 255.0);
                    }
                    n += 1.0;
                }
            }
            for (std::size_t k = 0; k < 3; ++k) {
                (*mean)[k] = n > 0.0 ? s[k] / n : 0.1;
            }
        }
        if (leafy != nullptr) {
            *leafy = leafy_mean(rgb, op);
        }
        if (cell_luma != nullptr) {
            // V3D-09 tune 2: the covered texels' linear luminance per atlas
            // cell (4 x 2), for c6's per-cell gain.
            std::array<double, 8> s{};
            std::array<double, 8> n{};
            for (int y = 0; y < h; y += 2) {
                for (int x = 0; x < w; x += 2) {
                    const std::size_t i = static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x);
                    if (op[i] < 128) {
                        continue;
                    }
                    const std::size_t cell = static_cast<std::size_t>(std::min(3, x * 4 / w) + 4 * std::min(1, y * 2 / h));
                    s[cell] += 0.2126 * srgb_to_linear(rgb[3 * i] / 255.0) + 0.7152 * srgb_to_linear(rgb[3 * i + 1] / 255.0) +
                               0.0722 * srgb_to_linear(rgb[3 * i + 2] / 255.0);
                    n[cell] += 1.0;
                }
            }
            for (std::size_t k = 0; k < 8; ++k) {
                (*cell_luma)[k] = n[k] > 0.0 ? s[k] / n[k] : 0.0;
            }
        }
        const std::vector<std::uint8_t> packed = terrain::pack_foliage(rgb, op, w, h);
        models_.pack_usec += now_usec() - t;
        if (packed.empty()) {
            return {};
        }
        t = now_usec();
        godot::PackedByteArray data;
        data.resize(static_cast<int64_t>(packed.size()));
        std::memcpy(data.ptrw(), packed.data(), packed.size());
        godot::Ref<godot::Image> im = godot::Image::create_from_data(w, h, true, godot::Image::FORMAT_RGBA8, data);
        im->compress(godot::Image::COMPRESS_S3TC);
        models_.compress_usec += now_usec() - t;
        return texture(im);
    };
    auto file_of = [](const terrain::ModelAsset& a, terrain::ModelRole r) -> std::string {
        const terrain::ModelFile* f = a.file(r);
        return f != nullptr ? f->file : std::string();
    };
    auto material = [](const godot::Ref<godot::Texture2D>& albedo, const godot::Ref<godot::Texture2D>& normal,
                       const godot::Ref<godot::Texture2D>& rough, const std::array<float, 3>& tint, bool alpha) {
        godot::Ref<godot::StandardMaterial3D> m;
        m.instantiate();
        m->set_texture(godot::BaseMaterial3D::TEXTURE_ALBEDO, albedo);
        m->set_albedo(godot::Color(srgb_encode(tint[0]), srgb_encode(tint[1]), srgb_encode(tint[2]), 1.0f));
        m->set_flag(godot::BaseMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, true);  // the instance tint
        if (normal.is_valid()) {
            m->set_feature(godot::BaseMaterial3D::FEATURE_NORMAL_MAPPING, true);
            m->set_texture(godot::BaseMaterial3D::TEXTURE_NORMAL, normal);
        }
        if (rough.is_valid()) {
            m->set_texture(godot::BaseMaterial3D::TEXTURE_ROUGHNESS, rough);
            m->set_roughness_texture_channel(godot::BaseMaterial3D::TEXTURE_CHANNEL_RED);
            m->set_roughness(1.0f);
        } else {
            m->set_roughness(0.9f);
        }
        if (alpha) {
            m->set_transparency(godot::BaseMaterial3D::TRANSPARENCY_ALPHA_SCISSOR);
            m->set_alpha_scissor_threshold(0.5f);
            m->set_cull_mode(godot::BaseMaterial3D::CULL_DISABLED);
            m->set_feature(godot::BaseMaterial3D::FEATURE_BACKLIGHT, true);
        } else {
            m->set_cull_mode(godot::BaseMaterial3D::CULL_BACK);
        }
        return m;
    };
    godot::Ref<godot::Shader> model_shader;
    model_shader.instantiate();
    model_shader->set_code(to_godot(model_shader_code()));
    godot::Ref<godot::Shader> rock_shader;  // V3D-13 13x: with snow
    rock_shader.instantiate();
    rock_shader->set_code(to_godot(model_shader_code(false, true)));
    // V3D-14 6.13: the rocks' near detail (rock_boulder_dry, a tileable 1k map).
    godot::Ref<godot::Texture2D> rock_detail;
    float rock_detail_mean = 0.2f;
    {
        const godot::PackedByteArray bytes = godot::FileAccess::get_file_as_bytes(ROCK_DETAIL_PATH);
        godot::Ref<godot::Image> im = bytes.is_empty() ? godot::Ref<godot::Image>() : decode_image(bytes, ".jpg");
        if (im.is_valid()) {
            im->convert(godot::Image::FORMAT_RGB8);
            const std::vector<std::uint8_t> px = image_bytes(im);
            double sum = 0.0;
            for (std::size_t i = 0; i + 2 < px.size(); i += 3) {
                sum += 0.2126 * srgb_to_linear(px[i] / 255.0) + 0.7152 * srgb_to_linear(px[i + 1] / 255.0) + 0.0722 * srgb_to_linear(px[i + 2] / 255.0);
            }
            rock_detail_mean = px.empty() ? 0.2f : static_cast<float>(sum / static_cast<double>(px.size() / 3));
            im->generate_mipmaps();
            im->compress(godot::Image::COMPRESS_S3TC);
            rock_detail = texture(im);
        }
    }
    // Second tuning round: bark and rocks in the model shader (the LOD dither).
    auto opaque = [&model_shader](const godot::Ref<godot::Texture2D>& albedo, const godot::Ref<godot::Texture2D>& normal,
                                  const godot::Ref<godot::Texture2D>& rough, const std::array<float, 3>& tint) {
        godot::Ref<godot::ShaderMaterial> m;
        m.instantiate();
        m->set_shader(model_shader);
        m->set_shader_parameter("albedo_colour", godot::Color(srgb_encode(tint[0]), srgb_encode(tint[1]), srgb_encode(tint[2]), 1.0f));
        if (albedo.is_valid()) {
            m->set_shader_parameter("albedo_tex", albedo);
            m->set_shader_parameter("use_albedo", true);
        }
        if (normal.is_valid()) {
            m->set_shader_parameter("normal_tex", normal);
            m->set_shader_parameter("use_normal_map", true);
        }
        if (rough.is_valid()) {
            m->set_shader_parameter("rough_tex", rough);
            m->set_shader_parameter("use_rough", true);
        }
        return m;
    };
    auto plain = [&model_shader](const std::array<double, 3>& lin, const std::array<float, 3>& tint) {
        godot::Ref<godot::ShaderMaterial> m;
        m.instantiate();
        m->set_shader(model_shader);
        m->set_shader_parameter("albedo_colour", godot::Color(srgb_encode(static_cast<float>(lin[0]) * tint[0]), srgb_encode(static_cast<float>(lin[1]) * tint[1]),
                                                              srgb_encode(static_cast<float>(lin[2]) * tint[2]), 1.0f));
        m->set_shader_parameter("roughness", 1.0f);
        return m;
    };

    godot::Ref<godot::Shader> leaf_shader;
    leaf_shader.instantiate();
    leaf_shader->set_code(to_godot(foliage_shader_code(false, wind_built())));
    godot::Ref<godot::Shader> impostor_shader;
    impostor_shader.instantiate();
    impostor_shader->set_code(to_godot(foliage_shader_code(true)));
    auto foliage = [&](const godot::Ref<godot::Texture2D>& albedo, const godot::Ref<godot::Texture2D>& normal, const std::array<float, 3>& tint,
                       const std::array<float, 3>& bark_tint, const std::array<double, 3>& mean, bool impostor_card) {
        godot::Ref<godot::ShaderMaterial> m;
        m.instantiate();
        m->set_shader(impostor_card ? impostor_shader : leaf_shader);
        m->set_shader_parameter("albedo_tex", albedo);
        if (normal.is_valid()) {
            m->set_shader_parameter("normal_tex", normal);
            m->set_shader_parameter("use_normal_map", true);
        }
        // Linear and unclamped: 6.4's tint lifts a dark atlas up to 3 times
        // (a StandardMaterial3D's albedo colour clamped it to 1, so spruce
        // stayed at its atlas's near-black).
        m->set_shader_parameter("tint", godot::Vector3(tint[0], tint[1], tint[2]));
        m->set_shader_parameter("bark_tint", godot::Vector3(bark_tint[0], bark_tint[1], bark_tint[2]));
        const float b = impostor_card ? 0.15f : 0.25f;
        m->set_shader_parameter("backlight_colour", godot::Color(b * srgb_encode(static_cast<float>(mean[0])), b * srgb_encode(static_cast<float>(mean[1])),
                                                                 b * srgb_encode(static_cast<float>(mean[2]))));
        m->set_shader_parameter("up_bend", 0.45f);  // headset feedback 1: cards as the leaves (was 0.85)
        if (impostor_card) {
            // Headset feedback 1: a card is the bake's unshaded colour; a
            // model's crown shades its inner leaves. Measured at the 1024
            // forest start without tree shadows: cards 6 % brighter after
            // the foliage-mean match.
            m->set_shader_parameter("crown_shade", IMPOSTOR_CROWN_SHADE);
        }
        return m;
    };

    // V3D-09 3.2: each slot's variants are scaled alike, so that the largest
    // meets the slot's target and the others keep their size relative to it.
    std::array<double, terrain::SPECIES_SLOTS> slot_height{};
    for (const terrain::ModelAsset& a : manifest->assets) {
        if (a.slot >= 0) {
            slot_height[static_cast<std::size_t>(a.slot)] = std::max(slot_height[static_cast<std::size_t>(a.slot)], a.height_m);
        }
    }
    // Materials per asset that owns its maps (D1: the variants of a pack name
    // the owner with `materials` and share its materials).
    struct MatSet {
        bool built = false;
        godot::Ref<godot::Material> bark, bark2, leaf, hull_leaf, hull_bark, rock;
        std::array<double, 3> leaf_mean{};
        std::array<double, 3> leafy_mean{};  // foliage texels only (headset feedback 1)
        bool leafy = false;
        bool needle_atlas = false;  // V3D-14 r14 (7.10): the whole leaf atlas takes the foliage tint
    };
    std::vector<MatSet> mats(manifest->assets.size());
    godot::Ref<godot::Shader> model_shader2;
    model_shader2.instantiate();
    model_shader2->set_code(to_godot(model_shader_code(true)));
    // V3D-14 7.2 (r11): the bark of trees and shrubs (one-sided) and of dead
    // trees (two-sided, mirrored instances) sways with its leaves.
    godot::Ref<godot::Shader> bark_sway_shader;
    godot::Ref<godot::Shader> bark_sway_shader2;
    if (wind_built()) {
        bark_sway_shader.instantiate();
        bark_sway_shader->set_code(to_godot(model_shader_code(false, false, true)));
        bark_sway_shader2.instantiate();
        bark_sway_shader2->set_code(to_godot(model_shader_code(true, false, true)));
    }
    auto build_mats = [&](std::size_t ai) -> bool {
        const terrain::ModelAsset& a = manifest->assets[ai];
        const Files& fb = files[ai];
        auto B = [&fb](terrain::ModelRole r) -> const godot::PackedByteArray& { return fb.bytes[static_cast<std::size_t>(r)]; };
        const bool is_cover = a.cover >= 0;
        const int kind = is_cover ? -1 : terrain::SPECIES[static_cast<std::size_t>(a.slot)].kind;
        // V3D-14 r14 (7.10): a stiff conifer's foliage takes the needles'
        // colour whatever its size (the dwarf pine is a shrub, kind 2).
        const bool conifer = !is_cover && terrain::slot_sway_kind(a.slot) == terrain::SwayKind::stiff_conifer;
        const std::uint32_t leaf_map = kind == 0 ? MAP_CROWN : (kind == 1 || conifer) ? MAP_NEEDLES : MAP_SHRUB;
        const std::uint32_t bark_map = kind == 4 ? MAP_SNAG : MAP_TRUNK;
        MatSet& m = mats[ai];
        m.built = true;
        m.leaf_mean = a.crown_rgb;
        // Broadleaf foliage in summer green (the WOODLAND aspen's atlas was
        // autumn gold); LOLIPOP's atlases are summer already.
        const bool summer = kind == 0 && a.is_woodland();
        if (a.file(terrain::ModelRole::leaf_colour) != nullptr && a.file(terrain::ModelRole::leaf_opacity) != nullptr) {
            const godot::Ref<godot::Texture2D> lt =
                foliage_tex(B(terrain::ModelRole::leaf_colour), file_of(a, terrain::ModelRole::leaf_colour), B(terrain::ModelRole::leaf_opacity),
                            file_of(a, terrain::ModelRole::leaf_opacity), &m.leaf_mean, summer, a.cover == 6 ? &models_.c6_cell_luma : nullptr, &m.leafy_mean);
            const godot::Ref<godot::Texture2D> ln = a.file(terrain::ModelRole::leaf_normal_gl) != nullptr
                                                         ? normal_tex(B(terrain::ModelRole::leaf_normal_gl), file_of(a, terrain::ModelRole::leaf_normal_gl))
                                                         : godot::Ref<godot::Texture2D>();
            if (lt.is_null()) {
                return fail(a.name + ": leaf maps do not decode");
            }
            m.leafy = true;
            const std::array<float, 3> tint = is_cover ? std::array<float, 3>{1.0f, 1.0f, 1.0f} : terrain::model_tint(m.leaf_mean, leaf_map, TINT_K_FOLIAGE);
            // V3D-14 r14 (7.10): a leaf atlas whose mean is no greener than
            // red or blue (the WOODLAND pine shrub's and small pine's olive
            // needles, g/max(r, b) 0.95) fails the shader's leafy test almost
            // everywhere, so it took the bark's tint and drew nearly black
            // (albedo luma about 0.05 against the other conifers' 0.056 x
            // their lift). Such an atlas takes the foliage tint on every
            // texel: bark_tint = tint. The birch (1.02) and every other atlas
            // keep the per-texel test.
            m.needle_atlas = !is_cover && m.leaf_mean[1] < std::max(m.leaf_mean[0], m.leaf_mean[2]);
            if (is_cover) {
                godot::Ref<godot::StandardMaterial3D> lm = material(lt, ln, {}, tint, true);
                m.leaf = lm;
            } else {
                m.leaf = foliage(lt, ln, tint, m.needle_atlas ? tint : terrain::model_tint(a.bark_rgb, bark_map, TINT_K), m.leaf_mean, false);
            }
            m.hull_leaf = plain(m.leaf_mean, tint);
            if (is_cover) {
                models_.cover_albedo[static_cast<std::size_t>(a.cover)] = lt;
                models_.cover_normal[static_cast<std::size_t>(a.cover)] = ln;
                models_.cover_mean[static_cast<std::size_t>(a.cover)] = m.leaf_mean;
            }
        }
        if (a.file(terrain::ModelRole::bark_colour) != nullptr) {
            const godot::Ref<godot::Texture2D> bt = colour_tex(B(terrain::ModelRole::bark_colour), file_of(a, terrain::ModelRole::bark_colour));
            if (bt.is_null()) {
                return fail(a.name + ": bark maps do not decode");
            }
            const godot::Ref<godot::Texture2D> bn = a.file(terrain::ModelRole::bark_normal_gl) != nullptr
                                                         ? normal_tex(B(terrain::ModelRole::bark_normal_gl), file_of(a, terrain::ModelRole::bark_normal_gl))
                                                         : godot::Ref<godot::Texture2D>();
            const godot::Ref<godot::Texture2D> br = a.file(terrain::ModelRole::bark_rough) != nullptr
                                                         ? grey_tex(B(terrain::ModelRole::bark_rough), file_of(a, terrain::ModelRole::bark_rough))
                                                         : godot::Ref<godot::Texture2D>();
            const std::array<float, 3> tint = is_cover ? std::array<float, 3>{1.0f, 1.0f, 1.0f} : terrain::model_tint(a.bark_rgb, bark_map, TINT_K);
            m.bark = is_cover ? godot::Ref<godot::Material>(material(bt, bn, br, tint, false)) : godot::Ref<godot::Material>(opaque(bt, bn, br, tint));
            if (!is_cover && terrain::varied_slot(a.slot)) {
                // V3D-09 as built: dead trees, stumps and snags are mirrored for
                // half their instances: two-sided bark.
                godot::Ref<godot::ShaderMaterial> two = m.bark->duplicate();
                two->set_shader(kind == terrain::DEAD_KIND && bark_sway_shader2.is_valid() ? bark_sway_shader2 : model_shader2);
                m.bark = two;
            } else if (!is_cover && bark_sway_shader.is_valid() && terrain::slot_sway_class(a.slot) != terrain::SwayClass::still) {
                godot::Ref<godot::ShaderMaterial> sw = m.bark;
                sw->set_shader(bark_sway_shader);  // V3D-14 7.2: trees and shrubs
            }
            m.hull_bark = plain(a.bark_rgb, tint);
            if (is_cover) {
                models_.cover_albedo[static_cast<std::size_t>(a.cover)] = bt;
                models_.cover_normal[static_cast<std::size_t>(a.cover)] = bn;
                models_.cover_mean[static_cast<std::size_t>(a.cover)] = a.bark_rgb;
            }
        }
        if (a.file(terrain::ModelRole::rock_colour) != nullptr) {
            const godot::Ref<godot::Texture2D> rt = colour_tex(B(terrain::ModelRole::rock_colour), file_of(a, terrain::ModelRole::rock_colour));
            if (rt.is_null()) {
                return fail(a.name + ": rock maps do not decode");
            }
            const godot::Ref<godot::Texture2D> rn = a.file(terrain::ModelRole::rock_normal_gl) != nullptr
                                                         ? normal_tex(B(terrain::ModelRole::rock_normal_gl), file_of(a, terrain::ModelRole::rock_normal_gl))
                                                         : godot::Ref<godot::Texture2D>();
            const godot::Ref<godot::Texture2D> rr = a.file(terrain::ModelRole::rock_rough) != nullptr
                                                         ? grey_tex(B(terrain::ModelRole::rock_rough), file_of(a, terrain::ModelRole::rock_rough))
                                                         : godot::Ref<godot::Texture2D>();
            // The instance colour carries the patch tint (6.4), so the material stays white.
            m.rock = is_cover ? godot::Ref<godot::Material>(material(rt, rn, rr, {1.0f, 1.0f, 1.0f}, false))
                              : godot::Ref<godot::Material>(opaque(rt, rn, rr, {1.0f, 1.0f, 1.0f}));
            if (!is_cover) {
                godot::Ref<godot::ShaderMaterial> rm = m.rock;
                rm->set_shader(rock_shader);  // V3D-13 13x: snow by the instance's alpha
                if (rock_detail.is_valid() && rock_detail_on_) {
                    rm->set_shader_parameter("detail_tex", rock_detail);
                    rm->set_shader_parameter("detail_mean", rock_detail_mean);
                    rm->set_shader_parameter("use_detail", true);
                }
            }
            if (is_cover) {
                models_.cover_albedo[static_cast<std::size_t>(a.cover)] = rt;
                models_.cover_normal[static_cast<std::size_t>(a.cover)] = rn;
                models_.cover_mean[static_cast<std::size_t>(a.cover)] = a.bark_rgb;
            } else {
                models_.rock_mean[static_cast<std::size_t>(a.slot)] = a.bark_rgb;
                if (models_.rock_albedo[static_cast<std::size_t>(a.slot)].is_null()) {
                    models_.rock_albedo[static_cast<std::size_t>(a.slot)] = rt;
                    models_.rock_normal[static_cast<std::size_t>(a.slot)] = rn;
                }
            }
        }
        if (m.hull_bark.is_null()) {
            m.hull_bark = plain(a.bark_rgb, {1.0f, 1.0f, 1.0f});  // a rock's far hull
        }
        return true;
    };
    for (std::size_t ai = 0; ai < manifest->assets.size(); ++ai) {
        if (manifest->assets[ai].materials.empty()) {
            const std::uint64_t ta = now_usec();
            if (!build_mats(ai)) {
                return false;
            }
            models_.assets_usec += now_usec() - ta;
        }
    }
    // Second tuning round: each LOD's mesh is a copy whose materials carry
    // its own switch distances; V3D-09: copies shared by every variant of a
    // pack (one material per pack and switch, D1).
    // Headset feedback 3 (M): a switch from or to the impostor scales by
    // unmapped_impostor_scale instead of unmapped_lod_scale.
    std::map<std::tuple<std::uint64_t, float, float, bool, bool, std::size_t, float>, godot::Ref<godot::ShaderMaterial>> switched;
    // V3D-14 7.2 (r11): a swaying material takes its asset's sway uniforms
    // (sway_height is the asset's LOD 0 top), so LOD 0 and LOD 1 of an asset
    // carry equal ones and each asset its own material.
    std::size_t sway_asset = 0;
    int sway_slot = -1;
    float sway_top = 1.0f;
    // V3D-16 part 9: `shade` is the asset's lod1_shade on its LOD 1 (1 elsewhere);
    // only a leaf material takes it, and a shade of its own makes a material of its own.
    auto with_switch = [&](const godot::Ref<godot::ArrayMesh>& src, float in_m, float out_m, bool in_imp = false,
                                   bool out_imp = false, float shade = 1.0f) {
        godot::Ref<godot::ArrayMesh> m = src->duplicate();
        for (int32_t si = 0; si < m->get_surface_count(); ++si) {
            const godot::Ref<godot::ShaderMaterial> mat = m->surface_get_material(si);
            if (mat.is_null()) {
                continue;
            }
            const godot::Ref<godot::Shader> msh = mat->get_shader();
            const bool leafy = msh.is_valid() && msh == leaf_shader && wind_built();
            const bool sways = leafy || (msh.is_valid() && (msh == bark_sway_shader || msh == bark_sway_shader2));
            const float leaf_shade = msh.is_valid() && msh == leaf_shader ? shade : 1.0f;
            const auto key = std::make_tuple(static_cast<std::uint64_t>(mat->get_instance_id()), in_m, out_m, in_imp, out_imp,
                                             sways ? sway_asset : SIZE_MAX, leaf_shade);
            auto it = switched.find(key);
            if (it == switched.end()) {
                godot::Ref<godot::ShaderMaterial> c = mat->duplicate();
                c->set_shader_parameter("lod_in", in_m);
                c->set_shader_parameter("lod_out", out_m);
                c->set_shader_parameter("lod_in_impostor", in_imp);
                c->set_shader_parameter("lod_out_impostor", out_imp);
                if (leaf_shade != 1.0f) {
                    c->set_shader_parameter("lod1_shade", leaf_shade);
                }
                if (sways && sway_slot >= 0) {
                    const terrain::SwayLook sl = terrain::sway_look(terrain::slot_sway_class(sway_slot), leafy);  // r14: by sway kind (7.10)
                    c->set_shader_parameter("sway_amp", static_cast<float>(sl.amp));
                    c->set_shader_parameter("sway_h0", static_cast<float>(sl.h0));
                    c->set_shader_parameter("sway_freq", static_cast<float>(sl.freq));
                    c->set_shader_parameter("sway_height", sway_top);
                    c->set_shader_parameter("sway_reach", static_cast<float>(terrain::impostor_reach_unit(sway_slot)));
                    c->set_shader_parameter("sway_rigid", static_cast<float>(sl.rigid));
                    if (leafy) {
                        c->set_shader_parameter("leaf_flutter", static_cast<float>(sl.flutter));
                    }
                }
                it = switched.emplace(key, c).first;
            }
            m->surface_set_material(si, it->second);
        }
        return m;
    };
    models_.variant_index = RealModelSet::no_variants();
    std::vector<std::array<godot::Ref<godot::Image>, 2>> impostor_images(manifest->assets.size());
    std::set<std::string> packs;
    for (std::size_t ai = 0; ai < manifest->assets.size(); ++ai) {
        const terrain::ModelAsset& a = manifest->assets[ai];
        const Files& fb = files[ai];
        auto B = [&fb](terrain::ModelRole r) -> const godot::PackedByteArray& { return fb.bytes[static_cast<std::size_t>(r)]; };
        const bool is_cover = a.cover >= 0;
        if (!is_cover && a.slot >= terrain::SPECIES_SLOTS) {
            continue;
        }
        std::size_t owner = ai;
        if (!a.materials.empty()) {
            const terrain::ModelAsset* o = manifest->find(a.materials);
            owner = o != nullptr ? static_cast<std::size_t>(o - manifest->assets.data()) : ai;
            if (!mats[owner].built) {
                return fail(a.name + ": its materials' asset " + a.materials + " has no maps");
            }
        }
        const MatSet& m = mats[owner];
        const bool first_of_slot = !is_cover && (models_.mask & (1u << static_cast<unsigned>(a.slot))) == 0;
        const int kind = is_cover ? -1 : terrain::SPECIES[static_cast<std::size_t>(a.slot)].kind;
        // V3D-14 r14 (7.10): a stiff conifer's foliage takes the needles'
        // colour whatever its size (the dwarf pine is a shrub, kind 2).
        const bool conifer = !is_cover && terrain::slot_sway_kind(a.slot) == terrain::SwayKind::stiff_conifer;
        const std::uint32_t leaf_map = kind == 0 ? MAP_CROWN : (kind == 1 || conifer) ? MAP_NEEDLES : MAP_SHRUB;
        const std::uint32_t bark_map = kind == 4 ? MAP_SNAG : MAP_TRUNK;
        if (!is_cover) {
            packs.insert(a.is_woodland() ? a.set : a.title.empty() ? a.source + ":" + a.name : a.title);
        }
        // The impostor: its maps decoded for the class atlas (V3D-09 8.1);
        // V3D-08's own material for the first variant of a slot only.
        godot::Ref<godot::Material> impostor;
        std::array<float, 3> impostor_tint{1.0f, 1.0f, 1.0f};
        std::array<float, 3> impostor_bark{1.0f, 1.0f, 1.0f};
        if (a.file(terrain::ModelRole::impostor_colour) != nullptr && a.file(terrain::ModelRole::impostor_opacity) != nullptr) {
            const std::uint64_t ta = now_usec();
            const std::array<double, 3> mean = m.leaf_mean;
            // A standing dead tree's impostor is bark only: it takes the near
            // model's bark tint (its materials' asset's bark colour, the
            // same model_tint the bark material gets), not the leaves' (the
            // derived dead trees share a leafy pack). V3D-09 tune 2 gave it
            // a light weathered grey of its own (0x8C877F at k 0.6), which
            // made the far dead wood up to 3.8 times as bright as the near
            // model (V3D-13 r17, the 2048 headset run: white cut-outs behind
            // dark grey trees); the bake's colour is the bark texture's
            // (within 5 %), so the bark tint alone matches them.
            impostor_tint = kind == terrain::DEAD_KIND ? terrain::model_tint(manifest->assets[owner].bark_rgb, bark_map, TINT_K)
                                                       : terrain::model_tint(mean, m.leafy ? leaf_map : bark_map, m.leafy ? TINT_K_FOLIAGE : TINT_K);
            // The trunk in the impostor takes the near model's bark tint.
            impostor_bark = kind == terrain::DEAD_KIND ? impostor_tint : terrain::model_tint(manifest->assets[owner].bark_rgb, bark_map, TINT_K);
            // The manifest's tint (a.tint) is not taken here: it reaches the
            // card through the instance colour, as it reaches the model
            // (V3D-13 r17: it was applied twice to the far dead trees). The
            // bark material's albedo colour is sRGB-encoded and so clamped at
            // 1; the card's bark tint is clamped the same way.
            for (std::size_t k = 0; k < 3; ++k) {
                impostor_bark[k] = std::min(m.needle_atlas ? impostor_tint[k] : impostor_bark[k], 1.0f);  // r14: a needle atlas, as its leaves
                if (kind == terrain::DEAD_KIND) {
                    impostor_tint[k] = impostor_bark[k];
                }
            }
            godot::Ref<godot::Image> ic = decode_image(B(terrain::ModelRole::impostor_colour), file_of(a, terrain::ModelRole::impostor_colour));
            godot::Ref<godot::Image> io = decode_image(B(terrain::ModelRole::impostor_opacity), file_of(a, terrain::ModelRole::impostor_opacity));
            if (ic.is_null() || io.is_null()) {
                return fail(a.name + ": impostor maps do not decode");
            }
            ic->convert(godot::Image::FORMAT_RGB8);
            io->convert(godot::Image::FORMAT_L8);
            // Headset feedback 1: the bake's foliage is not the atlas's
            // (lighting-free diffuse colour of the whole crown against the
            // atlas texels), so the card takes the leaves' tint times the
            // ratio of their foliage means: a card and its model then draw
            // the same foliage colour.
            if (kind != terrain::DEAD_KIND && m.leafy) {
                const std::array<double, 3> im_mean = leafy_mean(image_bytes(ic), image_bytes(io));
                for (std::size_t k = 0; k < 3; ++k) {
                    if (im_mean[k] > 1e-4 && m.leafy_mean[k] > 1e-4) {
                        impostor_tint[k] *= static_cast<float>(std::clamp(m.leafy_mean[k] / im_mean[k], 0.5, 2.0));
                    }
                }
            }
            // V3D-16 part 9: the card's measured shade (the manifest's card_shade).
            for (std::size_t k = 0; k < 3; ++k) {
                impostor_tint[k] *= static_cast<float>(a.card_shade_pm) / 1000.0f;
                impostor_bark[k] *= static_cast<float>(a.card_shade_pm) / 1000.0f;
            }
            // V3D-08's snags were baked at 1024 x 1024 in the same proportions:
            // every impostor becomes one 512 x 512 atlas cell.
            for (godot::Ref<godot::Image>* im : {&ic, &io}) {
                if ((*im)->get_width() != IMPOSTOR_CELL_PX || (*im)->get_height() != IMPOSTOR_CELL_PX) {
                    (*im)->resize(IMPOSTOR_CELL_PX, IMPOSTOR_CELL_PX, godot::Image::INTERPOLATE_LANCZOS);
                }
            }
            impostor_images[ai] = {ic, io};
            if (first_of_slot) {
                const godot::Ref<godot::Texture2D> it =
                    foliage_tex(B(terrain::ModelRole::impostor_colour), file_of(a, terrain::ModelRole::impostor_colour),
                                B(terrain::ModelRole::impostor_opacity), file_of(a, terrain::ModelRole::impostor_opacity), nullptr,
                                kind == 0 && a.is_woodland());
                if (it.is_null()) {
                    return fail(a.name + ": impostor maps do not decode");
                }
                impostor = foliage(it, {}, impostor_tint, impostor_bark, m.leaf_mean, true);
            }
            models_.assets_usec += now_usec() - ta;
        }

        // The meshes, scaled once so the slot's largest variant is its target (6.1, V3D-09 3.2).
        const std::uint64_t tg = now_usec();
        const int lods = is_cover ? 2 : terrain::SPECIES[static_cast<std::size_t>(a.slot)].lods;
        std::vector<godot::Ref<godot::ImporterMesh>> imeshes;
        std::string problem;
        if (!read_glb(B(terrain::ModelRole::model), lods, imeshes, problem)) {
            return fail(a.name + ": " + problem);
        }
        const float target = is_cover ? terrain::COVER_TARGET_M_V9[static_cast<std::size_t>(a.cover)] : terrain::SPECIES[static_cast<std::size_t>(a.slot)].height_m;
        const double ref = is_cover ? a.height_m : slot_height[static_cast<std::size_t>(a.slot)];
        const float k = target / static_cast<float>(ref);
        std::vector<godot::Ref<godot::ArrayMesh>> out;
        float top0 = 0.0f;
        std::array<float, 4> dims{};
        std::array<std::vector<std::array<float, 3>>, 2> foot_points;
        // Headset feedback 3 (L): LOD 0's bark as triangles, for the ground line.
        std::vector<std::array<float, 3>> bark0_v;
        std::vector<std::int32_t> bark0_i;
        for (int l = 0; l < lods; ++l) {
            const godot::Ref<godot::ImporterMesh>& im = imeshes[static_cast<std::size_t>(l)];
            godot::Ref<godot::ArrayMesh> mesh;
            mesh.instantiate();
            std::uint64_t tris = 0;
            for (int32_t s = 0; s < im->get_surface_count(); ++s) {
                godot::Array arrays = im->get_surface_arrays(s);
                godot::PackedVector3Array v = arrays[godot::Mesh::ARRAY_VERTEX];
                for (int64_t i = 0; i < v.size(); ++i) {
                    v.set(i, v[i] * k);
                }
                arrays[godot::Mesh::ARRAY_VERTEX] = v;
                if (l == 0) {
                    for (int64_t i = 0; i < v.size(); ++i) {
                        top0 = std::max(top0, v[i].y);  // V3D-14 7.2: sway_height
                    }
                }
                const godot::PackedInt32Array idx = arrays[godot::Mesh::ARRAY_INDEX];
                tris += static_cast<std::uint64_t>(idx.size() > 0 ? idx.size() / 3 : v.size() / 3);
                godot::String name;
                const godot::Ref<godot::Material> sm = im->get_surface_material(s);
                if (sm.is_valid()) {
                    name = sm->get_name();
                }
                if (name.is_empty()) {
                    name = im->get_surface_name(s);
                }
                const bool is_impostor = name.begins_with("impostor");
                if (!is_cover && !is_impostor && l < 2 && !name.begins_with("leaf") && !name.begins_with("hull")) {
                    for (int64_t i = 0; i < v.size(); ++i) {
                        const godot::Vector3 p = v[i];
                        foot_points[static_cast<std::size_t>(l)].push_back({p.x, p.y, p.z});
                    }
                    if (l == 0) {
                        const auto base = static_cast<std::int32_t>(bark0_v.size());
                        for (int64_t i = 0; i < v.size(); ++i) {
                            const godot::Vector3 p = v[i];
                            bark0_v.push_back({p.x, p.y, p.z});
                        }
                        if (idx.size() > 0) {
                            for (int64_t i = 0; i < idx.size(); ++i) {
                                bark0_i.push_back(base + idx[i]);
                            }
                        } else {
                            for (int64_t i = 0; i < v.size(); ++i) {
                                bark0_i.push_back(base + static_cast<std::int32_t>(i));
                            }
                        }
                    }
                }
                if (is_impostor && l + 1 == lods && !is_cover) {
                    // V3D-09 8.1: the cards' sizes (side half width and height,
                    // top card height and half size) for the class atlas.
                    const godot::PackedVector3Array nv = arrays[godot::Mesh::ARRAY_NORMAL];
                    for (int64_t i = 0; i < v.size() && i < nv.size(); ++i) {
                        const godot::Vector3 p = v[i];
                        if (nv[i].y > 0.9f) {
                            dims[2] = p.y;
                            dims[3] = std::max({dims[3], std::abs(p.x), std::abs(p.z)});
                        } else {
                            dims[0] = std::max({dims[0], std::abs(p.x), std::abs(p.z)});
                            dims[1] = std::max(dims[1], p.y);
                        }
                    }
                }
                godot::Ref<godot::Material> mat = name.begins_with("hull_leaf") ? m.hull_leaf
                                                  : name.begins_with("hull_bark") ? m.hull_bark
                                                  : is_impostor                   ? impostor
                                                  : name.begins_with("leaf")      ? m.leaf
                                                  : name.begins_with("rock")      ? m.rock
                                                                                  : m.bark;
                if (mat.is_null()) {
                    mat = m.rock.is_valid() ? m.rock : m.bark.is_valid() ? m.bark : m.leaf;
                }
                // Custom channels, bones and weights are not used (LOLIPOP's
                // maple glTF carries a custom channel the importer hands over
                // without its format, which add_surface_from_arrays refuses).
                for (const int64_t ch : {int64_t(godot::Mesh::ARRAY_CUSTOM0), int64_t(godot::Mesh::ARRAY_CUSTOM1), int64_t(godot::Mesh::ARRAY_CUSTOM2),
                                         int64_t(godot::Mesh::ARRAY_CUSTOM3), int64_t(godot::Mesh::ARRAY_BONES), int64_t(godot::Mesh::ARRAY_WEIGHTS)}) {
                    arrays[ch] = godot::Variant();
                }
                const int32_t before = mesh->get_surface_count();
                mesh->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, arrays);
                if (mesh->get_surface_count() != before + 1) {
                    return fail(a.name + ": LOD " + std::to_string(l) + " surface " + std::to_string(s) + " has an array format Godot refuses");
                }
                mesh->surface_set_material(mesh->get_surface_count() - 1, mat);
            }
            if (l < terrain::MAX_MODEL_LODS) {
                models_.tris_per_lod[static_cast<std::size_t>(l)] += tris;
            }
            if (static_cast<std::size_t>(l) < a.tris.size() && tris != static_cast<std::uint64_t>(a.tris[static_cast<std::size_t>(l)])) {
                return fail(a.name + ": LOD " + std::to_string(l) + " has " + std::to_string(tris) + " triangles, the manifest says " +
                            std::to_string(a.tris[static_cast<std::size_t>(l)]));
            }
            out.push_back(mesh);
        }
        models_.gltf_usec += now_usec() - tg;
        if (is_cover) {
            models_.cover_lods[static_cast<std::size_t>(a.cover)] = std::move(out);
            continue;
        }
        const auto slot = static_cast<std::size_t>(a.slot);
        const terrain::SpeciesInfo& sp = terrain::SPECIES[slot];
        const std::vector<godot::Ref<godot::ArrayMesh>> base = out;
        sway_asset = ai;
        sway_slot = a.slot;
        sway_top = top0 > 0.01f ? top0 : 1.0f;
        for (std::size_t l = 0; l < out.size(); ++l) {
            const std::array<float, 2> sw = terrain::lod_tile_switch(a.slot, static_cast<int>(l));  // headset feedback 2 (K)
            const bool imp = sp.kind != terrain::ROCK_KIND;  // the LOD 1 to 2 switch is the impostor's
            out[l] = with_switch(base[l], sw[0], sw[1], imp && l == 2, imp && l == 1, l == 1 ? static_cast<float>(a.lod1_shade_pm) / 1000.0f : 1.0f);
        }
        // V3D-09: the variant.
        int v = 0;
        while (v < terrain::MAX_VARIANTS && models_.variant_index[slot][static_cast<std::size_t>(v)] >= 0) {
            ++v;
        }
        if (v < terrain::MAX_VARIANTS) {
            VariantModel vm;
            vm.slot = a.slot;
            vm.variant = v;
            vm.asset = ai;
            vm.lods = out;
            const int fc = terrain::far_class_of_slot(a.slot);
            vm.cls = fc >= 0 ? fc : sp.kind == 2 ? 4 : -1;
            vm.dims = dims;
            for (std::size_t c = 0; c < 3; ++c) {
                vm.tint[c] = static_cast<float>(a.tint[c]);
            }
            vm.impostor_tint = impostor_tint;
            vm.impostor_bark = impostor_bark;
            for (std::size_t l = 0; l < 2; ++l) {
                vm.foot[l] = terrain::model_foot(foot_points[l]);
                for (const auto& q : vm.foot[l]) {
                    vm.foot_radius = std::max(vm.foot_radius, std::hypot(q[0], q[2]));
                }
            }
            if (sp.kind == terrain::ROCK_KIND) {
                vm.rock_samples = terrain::rock_samples(foot_points[0]);
                // V3D-15 r3: the rock as the walk stands on it (unit diameter).
                vm.walk_points = terrain::decimate_points(foot_points[0], terrain::ROCK_POINT_CELL);
                for (const std::int32_t i : bark0_i) {  // r4: the top grid reads the triangles
                    vm.walk_tris.push_back(bark0_v[static_cast<std::size_t>(i)]);
                }
            } else if (sp.kind != 2) {
                // Trees, snags, dead trees and stumps (shrubs stand as before).
                const std::vector<std::array<float, 3>> pts = terrain::lower_surface_points(bark0_v, bark0_i);
                const terrain::GroundLine gl = a.ground_line_cm >= 0 ? terrain::ground_line_at(pts, static_cast<float>(a.ground_line_cm) / 100.0f)
                                                                     : terrain::model_ground_line(pts, bark0_v);
                vm.lift = gl.lift;
                vm.ring = gl.ring;
                if (sp.kind != terrain::STUMP_KIND) {
                    vm.branches = terrain::branch_profile(bark0_v, bark0_i, gl.trunk_r, gl.lift);  // V3D-13 13x
                }
                // V3D-13 r19: every stem stands on the ground, not only the lowest.
                std::vector<int> stem_counts;
                vm.stems = terrain::stem_feet(bark0_v, bark0_i, &vm.stem_count, &stem_counts);
                vm.circles = terrain::trunk_circles(vm.stems, stem_counts, gl.trunk_r);  // V3D-15 6.4
                vm.walk_profile = terrain::tree_profile(bark0_v, bark0_i);                // V3D-15 r3
                if (sp.kind == terrain::STUMP_KIND || sp.kind == 4 || vm.walk_profile.top - vm.walk_profile.base <= terrain::LOW_WOOD_MAX_M) {
                    // V3D-15 r5 (16.1): the solid of a stump or log.
                    vm.wood_points = terrain::decimate_points(bark0_v, terrain::WOOD_POINT_CELL_M);
                    for (const std::int32_t i : bark0_i) {
                        vm.wood_tris.push_back(bark0_v[static_cast<std::size_t>(i)]);
                    }
                }
                if (walk_keep_tris_) {
                    const double top = vm.walk_profile.base + terrain::TREE_PROFILE_M;
                    for (std::size_t t = 0; t + 3 <= bark0_i.size(); t += 3) {
                        const auto& ta = bark0_v[static_cast<std::size_t>(bark0_i[t])];
                        const auto& tb = bark0_v[static_cast<std::size_t>(bark0_i[t + 1])];
                        const auto& tc = bark0_v[static_cast<std::size_t>(bark0_i[t + 2])];
                        if (static_cast<double>(std::min({ta[1], tb[1], tc[1]})) < top) {
                            vm.walk_tris.insert(vm.walk_tris.end(), {ta, tb, tc});
                        }
                    }
                    vm.walk_tri_diam = terrain::bark_diameters(vm.walk_tris, {});  // r5: the checks' blocking wood
                }
                vm.foot[0].insert(vm.foot[0].end(), vm.stems.begin(), vm.stems.end());
                for (const auto& q : vm.stems) {
                    vm.foot_radius = std::max(vm.foot_radius, std::hypot(q[0], q[2]));
                }
                vm.root_base_r = gl.base_r;
                vm.trunk_r = gl.trunk_r;
            }
            if (vm.cls >= 0 && (dims[0] <= 0.0f || dims[1] <= 0.0f)) {
                return fail(a.name + ": no impostor cards in its last LOD");
            }
            models_.variant_index[slot][static_cast<std::size_t>(v)] = static_cast<std::int16_t>(models_.variants.size());
            models_.variants.push_back(std::move(vm));
        }
        if (!first_of_slot) {
            continue;
        }
        // The far tier's scene of V3D-08 (W48; --look-v3d08 far): MeshLOD0
        // and MeshLOD1 under a Node3D, LOD 1 to 150 m, then the impostor.
        if (sp.far_last_end > 0.0f) {
            godot::Node3D* sroot = memnew(godot::Node3D);
            sroot->set_name(to_godot(a.name));
            models_.far_meshes[slot] = {with_switch(base[1], 0.0f, sp.near[1].end, false, true, static_cast<float>(a.lod1_shade_pm) / 1000.0f),
                                        with_switch(base.back(), sp.near[1].end, 0.0f, true, false)};
            for (std::size_t l = 0; l < 2; ++l) {
                godot::MeshInstance3D* mi = memnew(godot::MeshInstance3D);
                mi->set_name(godot::String("MeshLOD") + godot::String::num_int64(static_cast<int64_t>(l)));
                mi->set_mesh(models_.far_meshes[slot][l]);
                sroot->add_child(mi);
                mi->set_owner(sroot);
            }
            godot::Ref<godot::PackedScene> scene;
            scene.instantiate();
            scene->pack(sroot);
            memdelete(sroot);
            models_.slot_scenes[slot] = scene;
        }
        models_.slot_lods[slot] = out;
        models_.mask |= 1u << static_cast<unsigned>(a.slot);
        ++models_.species;
    }
    use_boulder_for_stones();
    models_.packs = static_cast<int>(packs.size());
    models_.vtable = terrain::variant_table(*manifest);
    {
        const std::uint64_t ta = now_usec();
        if (look9_.species && look9_.far) {
            build_impostor_classes(impostor_images);  // V3D-09 8.1 (not for --look-v3d08 species or far)
        } else {
            models_.v9_problem = "--look-v3d08";
        }
        models_.assets_usec += now_usec() - ta;
    }
    models_.ok = true;
    models_.total_usec = now_usec() - t_start;
    return true;
}

void TerrainPreview::use_boulder_for_stones() {
    // Headset feedback 5 (T): stone_01 as prepared is a set of about ten
    // pebbles decimated to 80 and 16 triangles, so each pebble is a shard of
    // a few flat facets, and its map is orange and white quartz. The stones
    // take a boulder model instead (slot 10, else 12, else 11): its LOD 2
    // (120 triangles) near, a vertex clustering of it to at most
    // STONE_FAR_TRIS beyond COVER_LOD1_FROM, scaled to STONE_WIDTH_M across
    // with the base at y = 0, with the boulder's colour and normal maps.
    if (models_.cover_lods[5].empty()) {
        return;
    }
    int slot = -1;
    for (const int s : {10, 12, 11}) {
        const auto k = static_cast<std::size_t>(s);
        if ((models_.mask & (1u << static_cast<unsigned>(s))) != 0 && models_.slot_lods[k].size() >= 3 && models_.rock_albedo[k].is_valid()) {
            slot = s;
            break;
        }
    }
    if (slot < 0) {
        return;
    }
    const godot::Ref<godot::ArrayMesh> src = models_.slot_lods[static_cast<std::size_t>(slot)][2];
    // The source as one plain mesh (its surfaces joined).
    terrain::PlainMesh plain;
    bool tangents = true;
    for (int32_t s = 0; s < src->get_surface_count(); ++s) {
        const godot::Array arrays = src->surface_get_arrays(s);
        const godot::PackedVector3Array v = arrays[godot::Mesh::ARRAY_VERTEX];
        const godot::PackedVector3Array n = arrays[godot::Mesh::ARRAY_NORMAL];
        const godot::PackedVector2Array uv = arrays[godot::Mesh::ARRAY_TEX_UV];
        const godot::PackedFloat32Array t = arrays[godot::Mesh::ARRAY_TANGENT];
        const godot::PackedInt32Array ix = arrays[godot::Mesh::ARRAY_INDEX];
        const auto base = static_cast<std::int32_t>(plain.pos.size());
        tangents = tangents && t.size() == 4 * v.size();
        for (int64_t i = 0; i < v.size(); ++i) {
            plain.pos.push_back({v[i].x, v[i].y, v[i].z});
            plain.nrm.push_back(i < n.size() ? std::array<float, 3>{n[i].x, n[i].y, n[i].z} : std::array<float, 3>{0.0f, 1.0f, 0.0f});
            plain.uv.push_back(i < uv.size() ? std::array<float, 2>{uv[i].x, uv[i].y} : std::array<float, 2>{0.0f, 0.0f});
            if (t.size() == 4 * v.size()) {
                plain.tan.push_back({t[4 * i], t[4 * i + 1], t[4 * i + 2], t[4 * i + 3]});
            }
        }
        if (ix.is_empty()) {
            for (int64_t i = 0; i < v.size(); ++i) {
                plain.idx.push_back(base + static_cast<std::int32_t>(i));
            }
        } else {
            for (int64_t i = 0; i < ix.size(); ++i) {
                plain.idx.push_back(base + ix[i]);
            }
        }
    }
    if (!tangents) {
        plain.tan.clear();
    }
    if (plain.pos.empty() || plain.idx.size() < 3) {
        return;
    }
    // Scaled to the stone's width, centred, base at y = 0.
    std::array<float, 3> lo = plain.pos[0];
    std::array<float, 3> hi = plain.pos[0];
    for (const auto& p : plain.pos) {
        for (std::size_t a = 0; a < 3; ++a) {
            lo[a] = std::min(lo[a], p[a]);
            hi[a] = std::max(hi[a], p[a]);
        }
    }
    const float cx = 0.5f * (lo[0] + hi[0]);
    const float cz = 0.5f * (lo[2] + hi[2]);
    float reach = 0.0f;
    for (const auto& p : plain.pos) {
        reach = std::max(reach, std::hypot(p[0] - cx, p[2] - cz));
    }
    const float k = 0.5f * terrain::STONE_WIDTH_M / std::max(reach, 1e-4f);
    float half = 0.0f;
    for (auto& p : plain.pos) {
        p = {(p[0] - cx) * k, (p[1] - lo[1]) * k, (p[2] - cz) * k};
        half = std::max(half, std::hypot(p[0], p[2]));
    }
    auto to_mesh = [](const terrain::PlainMesh& m) {
        godot::PackedVector3Array v;
        godot::PackedVector3Array n;
        godot::PackedVector2Array uv;
        godot::PackedFloat32Array t;
        godot::PackedInt32Array ix;
        for (std::size_t i = 0; i < m.pos.size(); ++i) {
            v.push_back(godot::Vector3(m.pos[i][0], m.pos[i][1], m.pos[i][2]));
            n.push_back(godot::Vector3(m.nrm[i][0], m.nrm[i][1], m.nrm[i][2]));
            uv.push_back(godot::Vector2(m.uv[i][0], m.uv[i][1]));
            if (!m.tan.empty()) {
                for (std::size_t a = 0; a < 4; ++a) {
                    t.push_back(static_cast<double>(m.tan[i][a]));
                }
            }
        }
        for (const std::int32_t i : m.idx) {
            ix.push_back(i);
        }
        godot::Array arrays;
        arrays.resize(godot::Mesh::ARRAY_MAX);
        arrays[godot::Mesh::ARRAY_VERTEX] = v;
        arrays[godot::Mesh::ARRAY_NORMAL] = n;
        arrays[godot::Mesh::ARRAY_TEX_UV] = uv;
        if (!m.tan.empty()) {
            arrays[godot::Mesh::ARRAY_TANGENT] = t;
        }
        arrays[godot::Mesh::ARRAY_INDEX] = ix;
        godot::Ref<godot::ArrayMesh> mesh;
        mesh.instantiate();
        mesh->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, arrays);
        return mesh;
    };
    const terrain::PlainMesh far = terrain::cluster_mesh_to(plain, terrain::STONE_FAR_TRIS);
    const godot::Ref<godot::ArrayMesh> near_mesh = to_mesh(plain);
    const godot::Ref<godot::ArrayMesh> far_mesh = to_mesh(far);
    if (near_mesh->get_surface_count() != 1 || far_mesh->get_surface_count() != 1) {
        return;
    }
    const auto s = static_cast<std::size_t>(slot);
    models_.cover_lods[5] = {near_mesh, far_mesh};
    models_.cover_albedo[5] = models_.rock_albedo[s];
    models_.cover_normal[5] = models_.rock_normal[s];
    models_.cover_mean[5] = models_.rock_mean[s];
    models_.stone_slot = slot;
    models_.stone_tris = {plain.idx.size() / 3, far.idx.size() / 3};
    models_.stone_half_width = half;
    if (bench_) {
        godot::UtilityFunctions::print(("TerrainPreview: stones: boulder slot " + std::to_string(slot) + ", triangles " + std::to_string(models_.stone_tris[0]) +
                                        " and " + std::to_string(models_.stone_tris[1]) + ", half width " + terrain::one_decimal(100.0 * static_cast<double>(half)) + " cm, height " + terrain::one_decimal(100.0 * static_cast<double>(k * (hi[1] - lo[1]))) + " cm")
                                           .c_str());
    }
}

void TerrainPreview::compute_open_tints() {
    // 6.4: rocks towards their patch's rock texture; 5.3: each cover kind
    // towards its ground's tinted texture mean times COVER_LIFT.
    const auto& records = world_.is_valid() ? world_->biome_records() : std::vector<worldgen::inspect::BiomeRecord>{};
    auto ground_lin = [&](int id) {
        const auto type = static_cast<terrain::GroundType>(id);
        const std::uint32_t rgb = terrain::ground_type_colour(type, records);
        std::array<double, 3> m{srgb_to_linear(((rgb >> 16) & 0xFF) / 255.0), srgb_to_linear(((rgb >> 8) & 0xFF) / 255.0),
                                srgb_to_linear((rgb & 0xFF) / 255.0)};
        if (scene_.real_textures && real_.ok && static_cast<std::size_t>(id) < real_.mean_lin.size() &&
            terrain::TEXTURE_SLOTS[static_cast<std::size_t>(id)].asset != nullptr) {
            const std::array<float, 3> c = terrain::tint_colour(real_.mean_lin[static_cast<std::size_t>(id)], rgb, id, look7().macro);
            for (std::size_t k = 0; k < 3; ++k) {
                m[k] = real_.mean_lin[static_cast<std::size_t>(id)][k] * static_cast<double>(c[k]);
            }
        }
        return m;
    };
    for (int id = 0; id < terrain::GROUND_TYPE_COUNT; ++id) {
        const std::array<double, 3> g = ground_lin(id);
        ground_lin_[static_cast<std::size_t>(id)] = {static_cast<float>(g[0]), static_cast<float>(g[1]), static_cast<float>(g[2])};
    }
    // Rocks: the mean of the rock models' rock maps (any rock slot).
    std::array<double, 3> rock_model{0.0, 0.0, 0.0};
    int rocks = 0;
    for (int slot = 10; slot <= 12; ++slot) {
        if ((models_.mask & (1u << static_cast<unsigned>(slot))) != 0) {
            for (std::size_t k = 0; k < 3; ++k) {
                rock_model[k] += models_.rock_mean[static_cast<std::size_t>(slot)][k];
            }
            ++rocks;
        }
    }
    for (int id = 0; id < 17; ++id) {
        const std::array<double, 3> g = ground_lin(id == 11 || id == 15 || id == 16 ? id : 11);
        for (std::size_t k = 0; k < 3; ++k) {
            const double m = rocks > 0 ? rock_model[k] / rocks : 0.2;
            rock_tints_[static_cast<std::size_t>(id)][k] = static_cast<float>(std::clamp(g[k] / std::max(m, 1e-4), 0.25, 4.0));
        }
    }
    // V3D-13 13x: every texture slot's tinted mean (17, scree, takes rock 11's
    // map colour and tint over its own texture mean) and each rock model
    // set's own mean, for boulder_ground_tone; the snow's for the rock
    // material's snow.
    for (int id = 0; id < terrain::TEXTURE_SLOT_COUNT; ++id) {
        std::array<double, 3> g = ground_lin(std::min(id, terrain::GROUND_TYPE_COUNT - 1));
        if (id >= terrain::GROUND_TYPE_COUNT && scene_.real_textures && real_.ok && static_cast<std::size_t>(id) < real_.mean_lin.size()) {
            const std::uint32_t rgb = terrain::ground_type_colour(terrain::GroundType::rock, records);
            const std::array<float, 3> c = terrain::tint_colour(real_.mean_lin[static_cast<std::size_t>(id)], rgb, 11, look7().macro);
            for (std::size_t k = 0; k < 3; ++k) {
                g[k] = real_.mean_lin[static_cast<std::size_t>(id)][k] * static_cast<double>(c[k]);
            }
        } else if (id >= terrain::GROUND_TYPE_COUNT) {
            g = ground_lin(11);
        }
        for (std::size_t k = 0; k < 3; ++k) {
            boulder_tone_.slot_lin[static_cast<std::size_t>(id)][k] = static_cast<float>(g[k]);
        }
    }
    for (std::size_t m = 0; m < 3; ++m) {
        for (std::size_t k = 0; k < 3; ++k) {
            boulder_tone_.model_mean[m][k] = static_cast<float>(models_.rock_mean[10 + m][k]);
        }
    }
    boulder_tone_.ok = true;
    {
        const auto& sn = boulder_tone_.slot_lin[12];
        godot::RenderingServer::get_singleton()->global_shader_parameter_set(SNOW_GLOBAL, godot::Vector3(sn[0], sn[1], sn[2]));
    }
    for (int c = 0; c < terrain::COVER_KIND_COUNT_V9; ++c) {
        const std::array<double, 3> mean = models_.cover_mean[static_cast<std::size_t>(c)];
        const double lift = (c == 0 || c == 1 || c == 2 || c == 7) ? 1.15 : 1.0;  // as built (spec 1.10)
        if (c == 6) {
            // V3D-09 c6: flowers keep their own colours (a ground tint would
            // turn them grass-green), lifted so that the grade's muted
            // saturation leaves them visible at 10 to 30 m (tuning round; 0.9
            // before).
            for (int id = 0; id < terrain::GROUND_TYPE_COUNT; ++id) {
                cover_tints_[6][static_cast<std::size_t>(id)] = {1.25f, 1.2f, 1.2f};
            }
            // Tune 2 (Paul: broadleaf herbs near black in the meadow): the
            // broadleaf and clover cells are dark leaves (cell 6 sRGB 59, 86,
            // 22, a third of the meadow's luminance) under one fixed tint, so
            // each cell gets a gain up to C6_CELL_LUMA_SHARE of the
            // grassland's tinted luminance (flower cells, already light,
            // keep 1).
            const std::array<double, 3> g = ground_lin(1);
            const double target = C6_CELL_LUMA_SHARE * (0.2126 * g[0] + 0.7152 * g[1] + 0.0722 * g[2]);
            for (std::size_t k = 0; k < 8; ++k) {
                const double l = models_.c6_cell_luma[k] * 1.2;
                c6_cell_gain_[k] = l > 0.0 ? static_cast<float>(std::clamp(target / l, 1.0, C6_CELL_GAIN_MAX)) : 1.0f;
            }
            continue;
        }
        if (c == 5 && models_.stone_slot >= 0) {
            // Headset feedback 5 (T): stones as the boulders, towards the rock
            // patch's colour (rock ids 11, 15, 16; the instance carries its
            // cell's rock id) over the boulder model's own mean.
            for (int id = 0; id < terrain::GROUND_TYPE_COUNT; ++id) {
                const std::array<double, 3> g = ground_lin(id == 11 || id == 15 || id == 16 ? id : 11);
                for (std::size_t k = 0; k < 3; ++k) {
                    cover_tints_[5][static_cast<std::size_t>(id)][k] =
                        static_cast<float>(std::clamp(g[k] / std::max(mean[k], 1e-4), 0.25, 4.0));
                }
            }
            continue;
        }
        if (c >= 8) {
            // The fern pass (c8 to c11): the scans keep most of their own
            // colour. Bracken and ferns are pulled to one fern green (their
            // atlases mix a red-brown autumn frond with green ones), reeds and
            // silver grass keep their hue; all move a third of the way to the
            // ground's luminance, so they sit in the ground's light.
            const std::array<double, 3> own = (c == 8 || c == 9) ? FERN_GREEN_LIN : mean;
            auto lum = [](const std::array<double, 3>& v) { return 0.2126 * v[0] + 0.7152 * v[1] + 0.0722 * v[2]; };
            for (int id = 0; id < terrain::GROUND_TYPE_COUNT; ++id) {
                const std::array<double, 3> g = ground_lin(id);
                const double gain = std::pow(std::max(lum(g), 1e-4) / std::max(lum(own), 1e-4), 1.0 / 3.0) * SCAN_COVER_LIFT[static_cast<std::size_t>(c - 8)];
                for (std::size_t k = 0; k < 3; ++k) {
                    cover_tints_[static_cast<std::size_t>(c)][static_cast<std::size_t>(id)][k] =
                        static_cast<float>(std::clamp(own[k] / std::max(mean[k], 1e-4) * gain, 0.1, 6.0));
                }
            }
            continue;
        }
        for (int id = 0; id < terrain::GROUND_TYPE_COUNT; ++id) {
            const std::array<double, 3> g = ground_lin(id);
            for (std::size_t k = 0; k < 3; ++k) {
                cover_tints_[static_cast<std::size_t>(c)][static_cast<std::size_t>(id)][k] =
                    static_cast<float>(std::clamp(g[k] * lift / std::max(mean[k], 1e-4), 0.1, 6.0));
            }
        }
    }
}

std::string TerrainPreview::models_bench_line() const {
    if (!models_.tried) {
        return {};
    }
    auto ms = [](std::uint64_t us) { return terrain::one_decimal(static_cast<double>(us) / 1000.0); };
    std::string tris;
    for (std::size_t l = 0; l < models_.tris_per_lod.size(); ++l) {
        tris += (l == 0 ? "" : ", ") + std::to_string(models_.tris_per_lod[l]);
    }
    return "models: " + std::to_string(models_.species) + " species; read " + ms(models_.read_usec) + " ms, gltf " +
           ms(models_.gltf_usec) + " ms, images " + ms(models_.images_usec) + " ms, pack " + ms(models_.pack_usec) +
           " ms (1 threads), compress " + ms(models_.compress_usec) + " ms, assets " + ms(models_.assets_usec) + " ms; files " +
           terrain::one_decimal(static_cast<double>(models_.file_bytes) / 1e6) + " MB; video estimate " +
           terrain::one_decimal(static_cast<double>(models_.video_bytes) / 1e6) + " MB; triangles per LOD " + tris +
           (models_.ok ? "" : "; not used: " + models_.problem);
}

bool TerrainPreview::toggle_models() {
    if (!scene_.layout || !scene_.tiers || current_path_.is_empty()) {
        return false;
    }
    const terrain::FlyState keep = fly_;
    const terrain::FlyState keep_start = start_;
    models_opt_real_ = !(models_opt_real_ && look8_.models);
    look8_.models = true;
    const godot::String path = current_path_;
    if (!open_world(path)) {
        return false;
    }
    fly_ = keep;
    start_ = keep_start;
    apply_camera();
    return true;
}

}  // namespace unmapped
