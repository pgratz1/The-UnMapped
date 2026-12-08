// Placed rock of the 3D terrain preview (spec V3D-13 5, part 13b; r6's 5.0a):
// the scene side. The pieces are placed once at load (crags.cpp, plain C++);
// here they become MultiMesh nodes: LOD 0 per 256 m chunk and LOD 1 per
// 512 m chunk, made while the camera is near enough and freed behind it,
// and LOD 2 (one hull per family, the large pieces only) per 2,048 m tile,
// made at open. Each instance fades at its own end (55 x its size) and
// switches LOD at its own distance in the shader, so a node's box never
// decides a switch. The chunks' instance buffers are made on a worker
// thread; the main thread only makes and frees nodes, within a time budget
// per frame (5.0a item 6).

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <chrono>
#include <cstring>
#include <deque>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/texture2d_array.hpp>
#include <godot_cpp/classes/geometry_instance3d.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/crags.hpp"
#include "terrain/detail.hpp"
#include "terrain/rock_relief.hpp"
#include "terrain/species.hpp"
#include "terrain/terrain_preview.hpp"
#include "terrain/texture_set.hpp"
#include "world_file.hpp"

namespace unmapped {

namespace {

godot::String to_godot(const std::string& text) { return godot::String::utf8(text.c_str(), static_cast<int64_t>(text.size())); }
std::uint64_t now_usec() { return godot::Time::get_singleton()->get_ticks_usec(); }

// The rock shader (5.0b items 4 to 6): triplanar rock of the piece's own
// material (an array of CRAG_MATERIALS layers: albedo with roughness in
// alpha, and normals) in world space with a per-piece offset and a sharp
// blend, toned to the ground's rock at the piece (the ground ids' tinted mean
// colours by the piece's texture weights, keeping 30 % of the material's own
// hue); weathering by a coarser read of the same texture; over the lowest
// BASE_BLEND_M above the ground the ground's own rock texture and normal take
// over (no contact shade); snow on up-facing parts (5.6); the occlusion baked
// from concavity (UV.x). No dither: LOD switches are per-instance hard
// switches between meshes of the same outline, and a piece ends by sinking
// into the ground over the last quarter before its end.
std::string crag_shader_code(bool normal_maps) {
    std::string code = "shader_type spatial;\nrender_mode cull_back;\n";
    code += R"(global uniform vec3 unmapped_camera;
global uniform float unmapped_lod_scale;
uniform float lod_in = 0.0;
uniform float lod_out = 0.0;
uniform float sink_end = 1.0e6;
uniform int switch_side = 0;  // 1: LOD 0 ends at the switch, 2: LOD 1 starts there
uniform float lod_switch = )" + std::to_string(terrain::CRAG_LOD0_END) + R"(;
uniform float switch_min = )" + std::to_string(terrain::CRAG_SWITCH_MIN) + R"(;
uniform float switch_per_end = )" + std::to_string(terrain::CRAG_SWITCH_PER_END) + R"(;
uniform float lod_spread = )" + std::to_string(terrain::LOD_SPREAD) + R"(;
uniform sampler2DArray rock_alb : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2DArray rock_nrm : filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D albedo_a : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D albedo_b : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D albedo_c : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D snow_tex : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec3 repeat_m = vec3(0.25);
uniform vec3 tint_a = vec3(1.0);
uniform vec3 tint_b = vec3(1.0);
uniform vec3 tint_c = vec3(1.0);
uniform vec3 gmean_a = vec3(0.16);
uniform vec3 gmean_b = vec3(0.16);
uniform vec3 gmean_c = vec3(0.16);
uniform vec3 mat_mean[4];
uniform float mat_tone[4];
uniform float rock_repeat = 0.5;
uniform float snow_repeat = 0.25;
uniform vec3 snow_tint = vec3(1.0);
uniform bool use_tex = false;
uniform bool use_rock = false;
uniform float ao_strength = 1.0;
uniform float base_blend_m = 0.4;
uniform float var_amp = 0.07;
uniform float var_freq = 2.2;
varying vec3 w_pos;
varying vec3 w_nrm;
varying float v_ao;
varying float v_h;
varying flat float v_layer;
varying flat float v_weather;
varying flat vec2 v_t;
varying flat vec3 v_tint;
varying flat vec3 v_off;
varying flat vec3 v_up;
varying flat float v_blend;
float hash13(vec3 p) {
	p = fract(p * 0.1031);
	p += dot(p, p.zyx + 31.32);
	return fract((p.x + p.y) * p.z);
}
// Value noise in [-1, 1] with its gradient.
vec4 noised(vec3 x) {
	vec3 i = floor(x);
	vec3 w = fract(x);
	vec3 u = w * w * (3.0 - 2.0 * w);
	vec3 du = 6.0 * w * (1.0 - w);
	float a = hash13(i);
	float b = hash13(i + vec3(1.0, 0.0, 0.0));
	float c = hash13(i + vec3(0.0, 1.0, 0.0));
	float d = hash13(i + vec3(1.0, 1.0, 0.0));
	float e = hash13(i + vec3(0.0, 0.0, 1.0));
	float f = hash13(i + vec3(1.0, 0.0, 1.0));
	float g = hash13(i + vec3(0.0, 1.0, 1.0));
	float h = hash13(i + vec3(1.0, 1.0, 1.0));
	float k1 = b - a, k2 = c - a, k3 = e - a, k4 = a - b - c + d, k5 = a - c - e + g, k6 = a - b - e + f, k7 = -a + b + c - d + e - f - g + h;
	float v = a + k1 * u.x + k2 * u.y + k3 * u.z + k4 * u.x * u.y + k5 * u.y * u.z + k6 * u.z * u.x + k7 * u.x * u.y * u.z;
	vec3 dv = du * vec3(k1 + k4 * u.y + k6 * u.z + k7 * u.y * u.z, k2 + k5 * u.z + k4 * u.x + k7 * u.z * u.x, k3 + k6 * u.x + k5 * u.y + k7 * u.x * u.y);
	return vec4(2.0 * v - 1.0, 2.0 * dv);
}
void vertex() {
	vec3 lo = MODEL_MATRIX[3].xyz;
	uint lh = uint(int(floor(lo.x * 4.0)) + 1048576) * 2246822519u;
	lh ^= uint(int(floor(lo.z * 4.0)) + 1048576) * 3266489917u;
	lh ^= lh >> 13u;
	lh *= 668265263u;
	lh ^= lh >> 16u;
	float lk = (1.0 + lod_spread * (float(lh & 65535u) / 65535.0 - 0.5)) * unmapped_lod_scale;
	float ld = distance(lo, unmapped_camera);
	// Per-instance variation (5.0b item 3): a keyed displacement in unit space, radial from the
	// piece's core so that corners shared by creased faces move together, two octaves.
	vec3 vs = vec3(float(lh & 1023u), float((lh >> 10u) & 1023u), float((lh >> 20u) & 1023u)) * 0.0137;
	float amp = var_amp * (0.6 + 0.8 * float((lh >> 7u) & 255u) / 255.0);
	vec4 n1 = noised(VERTEX * var_freq + vs);
	vec4 n2 = noised(VERTEX * (2.6 * var_freq) + vs.zxy);
	vec3 rd = normalize(VERTEX - vec3(0.0, 0.35, 0.0) + vec3(1e-4));
	VERTEX += rd * amp * (n1.x + 0.35 * n2.x);
	vec3 gr = amp * (var_freq * n1.yzw + 0.35 * 2.6 * var_freq * n2.yzw);
	vec3 nrm = normalize(NORMAL - (gr - dot(gr, NORMAL) * NORMAL));
	float H = length(MODEL_MATRIX[1].xyz);
	v_h = (VERTEX.y - INSTANCE_CUSTOM.x) * H;
	// The switch between LOD 0 and 1 by the piece's size (crag_switch).
	float sw = INSTANCE_CUSTOM.w > lod_switch ? clamp(INSTANCE_CUSTOM.w * switch_per_end, switch_min, lod_switch) : lod_switch;
	float lin = switch_side == 2 ? sw : lod_in;
	float lo2 = switch_side == 1 ? sw : lod_out;
	if (ld < lin * lk || ld >= min(lo2, INSTANCE_CUSTOM.w) * lk) {
		VERTEX = vec3(0.0);
	} else {
		float e = min(INSTANCE_CUSTOM.w, sink_end) * lk;
		VERTEX.y -= 1.05 * smoothstep(0.75 * e, e, ld);
	}
	w_pos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	// The normal through the inverse transpose (the columns are orthogonal: axes times width, height, depth).
	vec3 c0 = MODEL_MATRIX[0].xyz, c1 = MODEL_MATRIX[1].xyz, c2 = MODEL_MATRIX[2].xyz;
	w_nrm = normalize(c0 * (nrm.x / dot(c0, c0)) + c1 * (nrm.y / dot(c1, c1)) + c2 * (nrm.z / dot(c2, c2)));
	v_ao = UV.x;
	v_layer = floor(INSTANCE_CUSTOM.y);
	v_weather = fract(INSTANCE_CUSTOM.y);
	v_t = vec2(floor(INSTANCE_CUSTOM.z / 256.0), mod(INSTANCE_CUSTOM.z, 256.0)) / 255.0;
	v_up = normalize(MODEL_MATRIX[1].xyz);
	v_blend = clamp(0.06 * min(length(MODEL_MATRIX[0].xyz), length(MODEL_MATRIX[2].xyz)), base_blend_m, 1.8);
	v_off = vec3(float(lh & 255u), float((lh >> 8u) & 255u), float((lh >> 16u) & 255u)) * 0.0371;
	int li = clamp(int(v_layer), 0, 3);
	vec3 T = max(0.0, 1.0 - v_t.x - v_t.y) * gmean_a + v_t.x * gmean_b + v_t.y * gmean_c;
	vec3 M = max(mat_mean[li], vec3(1e-3));
	vec3 lw = vec3(0.2126, 0.7152, 0.0722);
	vec3 target = mix(T, M * (dot(T, lw) / dot(M, lw)), 0.45) * mat_tone[li];
	v_tint = target / M;
}
vec3 tri_albedo(sampler2D t, vec3 p, vec3 b) {
	return texture(t, p.zy).rgb * b.x + texture(t, p.xz).rgb * b.y + texture(t, p.xy).rgb * b.z;
}
vec4 tri_rock(vec3 p, vec3 b, float layer) {
	return texture(rock_alb, vec3(p.zy, layer)) * b.x + texture(rock_alb, vec3(p.xz, layer)) * b.y + texture(rock_alb, vec3(p.xy, layer)) * b.z;
}
vec3 tri_rock_normal(vec3 p, vec3 b, vec3 n, float layer) {
	vec3 tx = texture(rock_nrm, vec3(p.zy, layer)).xyz * 2.0 - 1.0;
	vec3 ty = texture(rock_nrm, vec3(p.xz, layer)).xyz * 2.0 - 1.0;
	vec3 tz = texture(rock_nrm, vec3(p.xy, layer)).xyz * 2.0 - 1.0;
	tx = vec3(tx.xy + n.zy, abs(tx.z) * n.x);
	ty = vec3(ty.xy + n.xz, abs(ty.z) * n.y);
	tz = vec3(tz.xy + n.xy, abs(tz.z) * n.z);
	return normalize(tx.zyx * b.x + ty.xzy * b.y + tz.xyz * b.z);
}
void fragment() {
	vec3 n = normalize(w_nrm);
	vec3 b = pow(abs(n), vec3(8.0));
	b /= (b.x + b.y + b.z);
	vec3 alb = vec3(0.42, 0.40, 0.38);
	float rough = 0.85;
	vec3 wn = n;
	if (use_rock) {
		vec3 p = w_pos * rock_repeat + v_off;
		vec4 a = tri_rock(p, b, v_layer);
		alb = a.rgb * v_tint;
		rough = mix(0.82, 1.0, a.a);
		// Weathering: a coarser read of the same texture darkens and lightens patches.
		vec3 q = w_pos * (rock_repeat * 0.17) + v_off.zxy;
		float m = dot(tri_rock(q, b, v_layer).rgb * v_tint, vec3(0.333)) / max(dot(v_tint * mat_mean[clamp(int(v_layer), 0, 3)], vec3(0.333)), 1e-3);
		alb *= mix(1.0, clamp(0.55 + 0.5 * m, 0.6, 1.25), v_weather);
NORMAL_ROCK	}
	if (use_tex) {
		// The base: the ground's own rock texture and its normal.
		float gb = 1.0 - smoothstep(0.0, v_blend, v_h);
		if (gb > 0.001) {
			float wa = max(0.0, 1.0 - v_t.x - v_t.y);
			// Triplanar here too: a top projection streaks down the steep sides of a low piece.
			vec3 g = wa * tint_a * tri_albedo(albedo_a, w_pos * repeat_m.x, b) + v_t.x * tint_b * tri_albedo(albedo_b, w_pos * repeat_m.y, b) +
			         v_t.y * tint_c * tri_albedo(albedo_c, w_pos * repeat_m.z, b);
			alb = mix(alb, g, 0.9 * gb);
			wn = normalize(mix(wn, v_up, 0.75 * gb));
			rough = mix(rough, 0.95, gb);
		}
	}
	alb *= COLOR.rgb;
	float snow_a = COLOR.a;
	if (snow_a > 0.45) {
		// The ground's snow wins from a snow line of 128 (V3D-04 4.4).
		float lim = 0.65 - 0.25 * snow_a;
		float s = smoothstep(lim, lim + 0.12, wn.y) * smoothstep(0.45, 0.6, snow_a);
		vec3 sp = w_pos * snow_repeat;
		vec3 sc = use_tex ? texture(snow_tex, sp.xz).rgb * snow_tint : vec3(0.86);
		alb = mix(alb, sc, s);
	}
	ALBEDO = alb * mix(1.0, v_ao, ao_strength);
	NORMAL = normalize((VIEW_MATRIX * vec4(wn, 0.0)).xyz);
	ROUGHNESS = rough;
	SPECULAR = 0.2;
}
)";
    const std::string line = normal_maps ? "\t\twn = tri_rock_normal(p, b, n, v_layer);\n" : "";
    code.replace(code.find("NORMAL_ROCK"), std::string("NORMAL_ROCK").size(), line);
    return code;
}

godot::Ref<godot::ArrayMesh> to_mesh(const terrain::CragMesh& m, const godot::Ref<godot::Material>& material) {
    const std::size_t count = m.vertices();
    godot::PackedVector3Array vertices;
    godot::PackedVector3Array normals;
    godot::PackedVector2Array uvs;
    vertices.resize(static_cast<int64_t>(count));
    normals.resize(static_cast<int64_t>(count));
    uvs.resize(static_cast<int64_t>(count));
    for (std::size_t v = 0; v < count; ++v) {
        const auto i = static_cast<int64_t>(v);
        vertices.set(i, godot::Vector3(m.positions[3 * v], m.positions[3 * v + 1], m.positions[3 * v + 2]));
        normals.set(i, godot::Vector3(m.normals[3 * v], m.normals[3 * v + 1], m.normals[3 * v + 2]));
        uvs.set(i, godot::Vector2(m.ao[v], m.positions[3 * v + 1]));
    }
    godot::Array arrays;
    arrays.resize(godot::Mesh::ARRAY_MAX);
    arrays[godot::Mesh::ARRAY_VERTEX] = vertices;
    arrays[godot::Mesh::ARRAY_NORMAL] = normals;
    arrays[godot::Mesh::ARRAY_TEX_UV] = uvs;
    godot::Ref<godot::ArrayMesh> mesh;
    mesh.instantiate();
    mesh->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, arrays);
    mesh->surface_set_material(0, material);
    return mesh;
}

float srgb_to_linear(float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); }

constexpr float STREAM_STEP_M = 24.0f;      // re-evaluate the wanted chunks after this much movement
constexpr std::uint64_t FRAME_BUDGET_US = 1000;
constexpr int FREES_PER_FRAME = 4;  // node making and freeing per frame (at least one of each)

float rect_distance(float x, float z, float x0, float z0, float side) {
    const float dx = std::max({x0 - x, 0.0f, x - (x0 + side)});
    const float dz = std::max({z0 - z, 0.0f, z - (z0 + side)});
    return std::sqrt(dx * dx + dz * dz);
}

// The rock materials, loaded from game/assets/rock/ (5.0b item 5).
constexpr float ROCK_MATERIAL_M = 3.5f;  // metres per repeat
struct RockArrays {
    bool ok = false;
    godot::Ref<godot::Texture2DArray> albedo;
    godot::Ref<godot::Texture2DArray> normal;
    std::array<std::array<float, 3>, terrain::CRAG_MATERIALS> mean{};
    double ms = 0.0;
};

godot::Ref<godot::Image> load_jpg(const godot::String& path) {
    const godot::PackedByteArray bytes = godot::FileAccess::get_file_as_bytes(path);
    if (bytes.is_empty()) {
        return {};
    }
    godot::Ref<godot::Image> image;
    image.instantiate();
    if (image->load_jpg_from_buffer(bytes) != godot::OK || image->is_empty()) {
        return {};
    }
    return image;
}

RockArrays load_rock_arrays() {
    const std::uint64_t t0 = now_usec();
    RockArrays out;
    godot::TypedArray<godot::Ref<godot::Image>> albs, nrms;
    for (std::size_t k = 0; k < terrain::CRAG_MATERIALS; ++k) {
        const godot::String name = terrain::CRAG_MATERIAL_NAMES[k];
        const godot::String base = "res://assets/rock/" + name + "/" + name;
        godot::Ref<godot::Image> diff = load_jpg(base + godot::String("_diff_1k.jpg"));
        godot::Ref<godot::Image> rough = load_jpg(base + godot::String("_rough_1k.jpg"));
        godot::Ref<godot::Image> nrm = load_jpg(base + godot::String("_nor_gl_1k.jpg"));
        if (diff.is_null() || rough.is_null() || nrm.is_null() || diff->get_width() != 1024 || diff->get_height() != 1024 ||
            rough->get_width() != 1024 || nrm->get_width() != 1024 || nrm->get_height() != 1024) {
            godot::UtilityFunctions::push_warning("TerrainPreview: rock material ", name, " missing or not 1024 square; rock pieces fall back to a flat colour");
            return out;
        }
        diff->convert(godot::Image::FORMAT_RGBA8);
        rough->convert(godot::Image::FORMAT_L8);
        nrm->convert(godot::Image::FORMAT_RGBA8);
        godot::PackedByteArray d = diff->get_data();
        const godot::PackedByteArray r = rough->get_data();
        std::vector<std::uint8_t> rgb;
        rgb.reserve(static_cast<std::size_t>(d.size() / 4 * 3));
        std::uint8_t* dp = d.ptrw();
        const std::uint8_t* rp = r.ptr();
        for (int64_t i = 0; i < d.size() / 4; ++i) {
            rgb.push_back(dp[4 * i]);
            rgb.push_back(dp[4 * i + 1]);
            rgb.push_back(dp[4 * i + 2]);
            dp[4 * i + 3] = rp[i];
        }
        const std::array<double, 3> m = terrain::mean_linear(rgb);
        out.mean[k] = {static_cast<float>(m[0]), static_cast<float>(m[1]), static_cast<float>(m[2])};
        diff->set_data(1024, 1024, false, godot::Image::FORMAT_RGBA8, d);
        diff->generate_mipmaps();
        nrm->generate_mipmaps();
        albs.push_back(diff);
        nrms.push_back(nrm);
    }
    out.albedo.instantiate();
    out.normal.instantiate();
    out.ok = out.albedo->create_from_images(albs) == godot::OK && out.normal->create_from_images(nrms) == godot::OK;
    out.ms = static_cast<double>(now_usec() - t0) / 1000.0;
    return out;
}

}  // namespace

// --- The scene state ----------------------------------------------------------------------------

struct CragScene {
    terrain::WaterGap near_gap;  // the rock plan's with every reach at GAP_MM (CragInputs::gap)
    terrain::CragInputs inputs;
    terrain::CragSet set;
    terrain::CragCoverage coverage;
    terrain::CragHeights heights;
    double coverage_ms = 0.0;
    float far_end = terrain::CRAG_FAR_END_FLAT;
    bool shadows_lod1 = true;
    bool vr = false;
    // The ground's colour map (RGBA8, sRGB) and its spacing, for the workers.
    std::vector<std::uint8_t> colour;
    int cw = 0;
    std::vector<std::uint32_t> control;  // the fine control map (Terrain3D's bits), v x v
    int cv = 0;
    float csp = 8.0f;
    std::array<std::array<godot::Ref<godot::ArrayMesh>, terrain::CRAG_LODS>, terrain::CRAG_PROTOS> meshes;
    std::array<std::array<std::size_t, terrain::CRAG_LODS>, terrain::CRAG_PROTOS> tris{};
    std::array<godot::Ref<godot::ShaderMaterial>, terrain::CRAG_LODS> materials;
    godot::Node3D* root = nullptr;
    struct Chunk {
        std::vector<godot::MultiMeshInstance3D*> nodes;
        std::uint64_t instances = 0;
        std::uint64_t triangles = 0;
        int waiting = 0;  // nodes still to make
    };
    std::map<int, Chunk> near;   // LOD 0, by chunk (256 m)
    std::map<int, Chunk> mid;    // LOD 1, by mid chunk (512 m)
    std::map<int, Chunk> far;    // LOD 2, by tile (2,048 m)
    int far_tiles = 0;
    bool moved = true;
    float last_x = 1e9f, last_z = 1e9f;
    std::uint64_t made_near = 0, made_mid = 0;
    std::uint64_t small_made = 0;
    double open_ms = 0.0;
    double far_ms = 0.0;
    double rock_ms = 0.0;  // loading the rock materials
    bool rock_ok = false;
    std::uint64_t frame_us_max = 0;  // the most main-thread time crags_frame took in one frame
    std::uint64_t worker_us_max = 0;
    // The worker: jobs (lod 0 or 1, key) in, instance buffers per prototype out.
    struct Result {
        int lod = 0;
        int key = 0;
        std::array<std::vector<float>, terrain::CRAG_PROTOS> buffers;
        std::uint64_t small = 0;
        std::uint64_t usec = 0;
    };
    struct Make {
        int lod = 0;
        int key = 0;
        int proto = 0;
        std::vector<float> buffer;
    };
    std::thread worker;
    std::mutex mutex;
    std::condition_variable wake;
    std::deque<std::pair<int, int>> jobs;
    std::vector<Result> done;
    bool stop = false;
    std::set<std::pair<int, int>> pending;  // requested, not yet back (main thread)
    std::deque<Make> makes;                 // nodes to make (main thread)
    std::vector<godot::Node*> frees;        // nodes to free (main thread)

    void compute(int lod, int key, Result& out) const;
    void instance(const terrain::CragPiece& p, float* o) const;
    void run() {
        for (;;) {
            std::pair<int, int> job;
            {
                std::unique_lock<std::mutex> lock(mutex);
                wake.wait(lock, [this] { return stop || !jobs.empty(); });
                if (stop) {
                    return;
                }
                job = jobs.front();
                jobs.pop_front();
            }
            Result r;
            compute(job.first, job.second, r);
            std::lock_guard<std::mutex> lock(mutex);
            done.push_back(std::move(r));
        }
    }
    void stop_worker() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            stop = true;
            jobs.clear();
        }
        wake.notify_all();
        if (worker.joinable()) {
            worker.join();
        }
    }
    ~CragScene() { stop_worker(); }
};

void CragSceneDeleter::operator()(CragScene* s) const noexcept { delete s; }

void CragScene::instance(const terrain::CragPiece& p, float* o) const {
    terrain::crag_instance(p, o);
    if (cv > 0) {
        // The texture weights of the ground as Terrain3D draws it: the rock ids of the
        // control map's base and overlay (by the blend) at nine points around the piece.
        // Scree (the ground kinds' overlay, V3D-13 4.7) is tinted to the rock around it
        // and takes the colour map unscaled, so it counts as Rock030's grey: a piece on
        // a scree tongue is not given the generator's class (a rust block on grey scree).
        const float rr = std::max(4.0f, 0.4f * p.size);
        std::array<float, 3> w{};
        for (const float oz : {-rr, 0.0f, rr}) {
            for (const float ox : {-rr, 0.0f, rr}) {
                const int xf = std::clamp(static_cast<int>(std::lround((p.fx + ox - set.origin) / csp)), 0, cv - 1);
                const int zf = std::clamp(static_cast<int>(std::lround((p.fz + oz - set.origin) / csp)), 0, cv - 1);
                const std::uint32_t c = control[static_cast<std::size_t>(zf) * static_cast<std::size_t>(cv) + static_cast<std::size_t>(xf)];
                const std::uint32_t base = c >> 27, overlay = (c >> 22) & 0x1Fu, blend = (c >> 14) & 0xFFu;
                const auto add = [&w](std::uint32_t id, float k) {
                    if (id == 11 || id == terrain::SCREE_ID) {
                        w[0] += k;
                    } else if (id == 15) {
                        w[1] += k;
                    } else if (id == 16) {
                        w[2] += k;
                    }
                };
                add(base, static_cast<float>(255u - blend));
                add(overlay, static_cast<float>(blend));
            }
        }
        const float sum = w[0] + w[1] + w[2];
        if (sum > 0.0f) {
            // Packed as crag_instance does: 256 w15 + w16, each 0 to 255.
            o[18] = 256.0f * std::round(255.0f * w[1] / sum) + std::round(255.0f * w[2] / sum);
        }
    }
    if (cw > 0) {
        // The ground's colour map where the piece stands (Terrain3D multiplies the albedo by it).
        const int xf = std::clamp(static_cast<int>(std::lround((p.fx - set.origin) / csp)), 0, cw - 1);
        const int zf = std::clamp(static_cast<int>(std::lround((p.fz - set.origin) / csp)), 0, cw - 1);
        const std::size_t k = 4 * (static_cast<std::size_t>(zf) * static_cast<std::size_t>(cw) + static_cast<std::size_t>(xf));
        for (std::size_t c = 0; c < 3; ++c) {
            o[12 + c] *= srgb_to_linear(static_cast<float>(colour[k + c]) / 255.0f);
        }
    }
}

void CragScene::compute(int lod, int key, Result& out) const {
    const auto t0 = std::chrono::steady_clock::now();
    out.lod = lod;
    out.key = key;
    const int nc = set.chunks;
    std::vector<const terrain::CragPiece*> pieces;
    std::vector<terrain::CragPiece> small;
    const auto add_chunk = [&](int cx, int cz) {
        const std::size_t ck = static_cast<std::size_t>(cz) * static_cast<std::size_t>(nc) + static_cast<std::size_t>(cx);
        for (std::uint32_t i = set.chunk_first[ck]; i < set.chunk_first[ck + 1]; ++i) {
            if (terrain::crag_in_lod(set.pieces[i], lod)) {
                pieces.push_back(&set.pieces[i]);
            }
        }
    };
    if (lod == 0) {
        const int cx = key % nc, cz = key / nc;
        add_chunk(cx, cz);
        const float side = static_cast<float>(terrain::CRAG_CHUNK_M);
        const float x0 = set.origin + side * static_cast<float>(cx), z0 = set.origin + side * static_cast<float>(cz);
        small = terrain::place_small(inputs, x0, z0, x0 + side, z0 + side);
        for (const terrain::CragPiece& p : small) {
            pieces.push_back(&p);
        }
        out.small = small.size();
    } else {
        const int per = terrain::CRAG_MID_CHUNK_M / terrain::CRAG_CHUNK_M;
        const int nm = (nc + per - 1) / per;
        const int mx = key % nm, mz = key / nm;
        for (int cz = mz * per; cz < std::min((mz + 1) * per, nc); ++cz) {
            for (int cx = mx * per; cx < std::min((mx + 1) * per, nc); ++cx) {
                add_chunk(cx, cz);
            }
        }
    }
    for (const terrain::CragPiece* p : pieces) {
        std::vector<float>& buf = out.buffers[p->proto];
        const std::size_t at = buf.size();
        buf.resize(at + terrain::CRAG_FLOATS);
        instance(*p, buf.data() + at);
    }
    out.usec = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count());
}

// --- Options ------------------------------------------------------------------------------------

bool TerrainPreview::crags_option(const godot::String& arg, const godot::PackedStringArray& args, int64_t& i, bool has_one) {
    if (arg == "--no-crags") {
        no_crags_ = true;
        return true;
    }
    if (arg == "--crag-density" && has_one) {
        const godot::String text = args[++i];
        const std::string v = std::string(text.utf8().get_data());
        if (const auto d = terrain::parse_crag_density(v)) {
            crag_density_pm_ = *d;
        } else {
            refuse(to_godot(terrain::crag_density_refusal(v)));
        }
        return true;
    }
    if (arg == "--crag-far-end" && has_one) {
        const godot::String text = args[++i];
        const std::string v = std::string(text.utf8().get_data());
        if (const auto d = terrain::parse_crag_far_end(v)) {
            crag_far_end_m_ = *d;
        } else {
            refuse(to_godot(terrain::crag_far_end_refusal(v)));
        }
        return true;
    }
    return false;
}

// --- Build (at load, before the vegetation, which gives way) ----------------------------------

void TerrainPreview::crags_build() {
    crags_.reset();
    rock_exclusion_.crags = nullptr;
    rock_exclusion_.crag_small = nullptr;
    if (no_crags_ || look_v3d12_mountains_ || !scene_.rock || !scene_.plan || !scene_.layout) {
        return;
    }
    auto s = std::unique_ptr<CragScene, CragSceneDeleter>(new CragScene);
    s->vr = quality_ == terrain::Quality::vr;
    s->inputs.rock = scene_.rock.get();
    s->inputs.plan = scene_.plan.get();
    s->inputs.field = &scene_.field;
    s->inputs.cells = &scene_.ground;
    s->near_gap = scene_.rock->gap;
    s->near_gap.ribbon_gap = terrain::GAP_MM;
    s->inputs.gap = &s->near_gap;
    s->inputs.seed = scene_.seed;
    s->inputs.density_pm = crag_density_pm_ >= 0 ? crag_density_pm_ : 1000;
    s->inputs.small_density_pm = crag_density_pm_ >= 0 ? crag_density_pm_ : 1000;
    s->inputs.threads = std::max(1, scene_.detail_threads);
    s->set = terrain::place_crags(s->inputs);
    const std::uint64_t t0 = now_usec();
    s->coverage = terrain::crag_coverage(s->inputs, s->set);
    s->coverage_ms = static_cast<double>(now_usec() - t0) / 1000.0;
    s->far_end = crag_far_end_m_ > 0 ? static_cast<float>(crag_far_end_m_) : s->vr ? terrain::CRAG_FAR_END_VR : terrain::CRAG_FAR_END_FLAT;
    s->shadows_lod1 = !s->vr;
    crags_ = std::move(s);
    rock_exclusion_.crags = &crags_->set;
    rock_exclusion_.crag_small = &crags_->inputs;
    godot::UtilityFunctions::print("TerrainPreview: ", to_godot(terrain::crag_status_text(crags_->set, 0)), "; ",
                                   to_godot(terrain::crag_coverage_text(crags_->coverage)));
    godot::UtilityFunctions::print("TerrainPreview: ", to_godot(terrain::crag_district_text(crags_->coverage)));
    crags_->heights = terrain::crag_heights(crags_->inputs, crags_->set);
    godot::UtilityFunctions::print("TerrainPreview: ", to_godot(terrain::crag_heights_text(crags_->heights)));
}

// --- Nodes --------------------------------------------------------------------------------------

void TerrainPreview::crags_open() {
    if (!crags_) {
        return;
    }
    const std::uint64_t t0 = now_usec();
    CragScene& s = *crags_;
    // Tints: the ground's albedo colour of each rock id with real textures (the ground's own tint), else grey.
    const bool tex = real_.ok && real_.albedo.size() > 16 && real_.albedo[11].is_valid();
    std::array<std::array<float, 3>, 3> tints{};
    for (auto& t : tints) {
        t = {1.0f, 1.0f, 1.0f};
    }
    std::array<float, 3> snow_tint{1.0f, 1.0f, 1.0f};
    if (tex && world_.is_valid()) {
        const auto& records = world_->biome_records();
        const std::array<int, 4> ids = {11, 15, 16, 12};
        for (std::size_t j = 0; j < ids.size(); ++j) {
            const auto k = static_cast<std::size_t>(ids[j]);
            const std::uint32_t rgb = terrain::ground_type_colour(static_cast<terrain::GroundType>(ids[j]), records);
            const std::array<float, 3> c = terrain::tint_colour(real_.mean_lin[k], rgb, ids[j], look7().macro);
            if (ids[j] == 12) {
                snow_tint = c;
            } else {
                tints[j] = c;
            }
        }
    }
    if (s.cw == 0) {
        crags_keep_maps();  // the check keeps the images: read them here
    }
    // The rock materials of 5.0b item 5 (game/assets/rock/): albedo with roughness in alpha, normals.
    const RockArrays rock = load_rock_arrays();
    // The ground's rock tone per id: its tint times its texture's mean (linear).
    std::array<godot::Vector3, 3> gmean{};
    {
        const std::array<int, 3> ids = {11, 15, 16};
        for (std::size_t j = 0; j < 3; ++j) {
            const auto k = static_cast<std::size_t>(ids[j]);
            const bool has = tex && real_.mean_lin.size() > k;
            const std::array<double, 3> m = has ? real_.mean_lin[k] : std::array<double, 3>{0.16, 0.15, 0.14};
            gmean[j] = godot::Vector3(static_cast<float>(m[0]) * tints[j][0], static_cast<float>(m[1]) * tints[j][1], static_cast<float>(m[2]) * tints[j][2]);
        }
    }
    godot::Ref<godot::Shader> full;
    full.instantiate();
    full->set_code(to_godot(crag_shader_code(true)));
    godot::Ref<godot::Shader> plain;
    plain.instantiate();
    plain->set_code(to_godot(crag_shader_code(false)));
    const float ls = lod_scale();
    for (std::size_t m = 0; m < s.materials.size(); ++m) {
        godot::Ref<godot::ShaderMaterial> mat;
        mat.instantiate();
        mat->set_shader(m == 2 ? plain : full);
        const float in = m == 1 ? terrain::CRAG_LOD0_END : m == 2 ? terrain::CRAG_LOD1_END : 0.0f;
        const float out = m == 0 ? terrain::CRAG_LOD0_END : m == 1 ? terrain::CRAG_LOD1_END : s.far_end / ls;
        mat->set_shader_parameter("lod_in", in);
        mat->set_shader_parameter("lod_out", out);
        mat->set_shader_parameter("sink_end", m == 2 ? s.far_end / ls : 1.0e6f);
        mat->set_shader_parameter("switch_side", m == 0 ? 1 : m == 1 ? 2 : 0);
        mat->set_shader_parameter("use_tex", tex);
        mat->set_shader_parameter("use_rock", rock.ok);
        mat->set_shader_parameter("tint_a", godot::Vector3(tints[0][0], tints[0][1], tints[0][2]));
        mat->set_shader_parameter("tint_b", godot::Vector3(tints[1][0], tints[1][1], tints[1][2]));
        mat->set_shader_parameter("tint_c", godot::Vector3(tints[2][0], tints[2][1], tints[2][2]));
        mat->set_shader_parameter("gmean_a", gmean[0]);
        mat->set_shader_parameter("gmean_b", gmean[1]);
        mat->set_shader_parameter("gmean_c", gmean[2]);
        if (rock.ok) {
            mat->set_shader_parameter("rock_alb", rock.albedo);
            mat->set_shader_parameter("rock_nrm", rock.normal);
            godot::PackedVector3Array means;
            godot::PackedFloat32Array tones;
            for (std::size_t k = 0; k < terrain::CRAG_MATERIALS; ++k) {
                means.push_back(godot::Vector3(rock.mean[k][0], rock.mean[k][1], rock.mean[k][2]));
                tones.push_back(terrain::CRAG_MATERIAL_TONE[k]);
            }
            mat->set_shader_parameter("mat_mean", means);
            mat->set_shader_parameter("mat_tone", tones);
            mat->set_shader_parameter("rock_repeat", 1.0f / ROCK_MATERIAL_M);
        }
        if (tex) {
            mat->set_shader_parameter("albedo_a", real_.albedo[11]);
            mat->set_shader_parameter("albedo_b", real_.albedo[15]);
            mat->set_shader_parameter("albedo_c", real_.albedo[16]);
            mat->set_shader_parameter("snow_tex", real_.albedo[12]);
            mat->set_shader_parameter("repeat_m", godot::Vector3(1.0f / terrain::TEXTURE_SLOTS[11].uv_m, 1.0f / terrain::TEXTURE_SLOTS[15].uv_m,
                                                                 1.0f / terrain::TEXTURE_SLOTS[16].uv_m));
            mat->set_shader_parameter("snow_repeat", 1.0f / terrain::TEXTURE_SLOTS[12].uv_m);
            mat->set_shader_parameter("snow_tint", godot::Vector3(snow_tint[0], snow_tint[1], snow_tint[2]));
        }
        s.materials[m] = mat;
    }
    s.rock_ms = rock.ms;
    s.rock_ok = rock.ok;
    // Meshes: every prototype at LOD 0 and 1; LOD 2 one hull per family.
    for (int p = 0; p < terrain::CRAG_PROTOS; ++p) {
        for (int lod = 0; lod < terrain::CRAG_LODS; ++lod) {
            const auto pi = static_cast<std::size_t>(p);
            const auto li = static_cast<std::size_t>(lod);
            if (lod == 2 && p != terrain::CRAG_FAMILY_FIRST[static_cast<std::size_t>(terrain::crag_proto_family(p))]) {
                continue;
            }
            const terrain::CragMesh m = terrain::build_crag_mesh(scene_.seed, p, lod);
            s.meshes[pi][li] = to_mesh(m, s.materials[li]);
            s.tris[pi][li] = m.triangles();
        }
    }
    s.root = memnew(godot::Node3D);
    s.root->set_name("PlacedRock");
    add_child(s.root);
    // Far tiles: the large pieces, one node per family hull.
    const std::uint64_t tf = now_usec();
    const int per = terrain::CRAG_FAR_TILE_M / terrain::CRAG_CHUNK_M;
    const int tiles = (s.set.chunks + per - 1) / per;
    for (int tz = 0; tz < tiles; ++tz) {
        for (int tx = 0; tx < tiles; ++tx) {
            std::array<std::vector<float>, terrain::CRAG_FAMILIES> by;
            for (int cz = tz * per; cz < std::min((tz + 1) * per, s.set.chunks); ++cz) {
                for (int cx = tx * per; cx < std::min((tx + 1) * per, s.set.chunks); ++cx) {
                    const std::size_t k = static_cast<std::size_t>(cz) * static_cast<std::size_t>(s.set.chunks) + static_cast<std::size_t>(cx);
                    for (std::uint32_t i = s.set.chunk_first[k]; i < s.set.chunk_first[k + 1]; ++i) {
                        const terrain::CragPiece& p = s.set.pieces[i];
                        if (terrain::crag_in_lod(p, 2)) {
                            std::vector<float>& b = by[p.family];
                            b.resize(b.size() + terrain::CRAG_FLOATS);
                            s.instance(p, b.data() + b.size() - terrain::CRAG_FLOATS);
                        }
                    }
                }
            }
            bool any = false;
            for (const auto& b : by) {
                any = any || !b.empty();
            }
            if (!any) {
                continue;
            }
            CragScene::Chunk& ch = s.far[tz * tiles + tx];
            const float side = static_cast<float>(terrain::CRAG_FAR_TILE_M);
            for (std::size_t f = 0; f < by.size(); ++f) {
                if (by[f].empty()) {
                    continue;
                }
                const auto proto = static_cast<std::size_t>(terrain::CRAG_FAMILY_FIRST[f]);
                const std::uint32_t n = static_cast<std::uint32_t>(by[f].size() / terrain::CRAG_FLOATS);
                godot::MultiMeshInstance3D* node =
                    crags_node(by[f], n, s.meshes[proto][2], terrain::CRAG_LOD1_END, s.far_end / ls, 0.5f * side * 1.415f, false);
                node->set_name(godot::String("far_") + godot::String::num_int64(tx) + "_" + godot::String::num_int64(tz) + "_" +
                               godot::String::num_int64(static_cast<int64_t>(f)));
                s.root->add_child(node);
                ch.nodes.push_back(node);
                ch.instances += n;
                ch.triangles += n * s.tris[proto][2];
            }
            ++s.far_tiles;
        }
    }
    s.far_ms = static_cast<double>(now_usec() - tf) / 1000.0;
    s.open_ms = static_cast<double>(now_usec() - t0) / 1000.0;
    s.moved = true;
    s.stop = false;
    s.worker = std::thread([&s] { s.run(); });
    godot::UtilityFunctions::print("TerrainPreview: ", to_godot(terrain::crag_status_text(s.set, s.far_tiles)));
    {
        // The tone's inputs: the maps' sizes and the mean colour factor over every 97th piece.
        double sum = 0.0;
        std::size_t n = 0;
        std::array<float, terrain::CRAG_FLOATS> o{};
        for (std::size_t i = 0; i < s.set.pieces.size(); i += 97) {
            s.instance(s.set.pieces[i], o.data());
            sum += static_cast<double>(o[12] + o[13] + o[14]) / 3.0;
            ++n;
        }
        char buf[300];
        std::snprintf(buf, sizeof buf,
                      "rock tone: colour map %d (%.0f m), control %d; mean instance colour %.3f; tints %.2f %.2f %.2f; rock materials %s in %.1f ms",
                      s.cw, static_cast<double>(s.csp), s.cv, n > 0 ? sum / static_cast<double>(n) : 0.0, static_cast<double>(tints[0][0]),
                      static_cast<double>(tints[1][0]), static_cast<double>(tints[2][0]), s.rock_ok ? "loaded" : "missing", s.rock_ms);
        godot::UtilityFunctions::print("TerrainPreview: ", buf);
    }
}

godot::MultiMeshInstance3D* TerrainPreview::crags_node(const std::vector<float>& instances, std::uint32_t n,
                                                         const godot::Ref<godot::ArrayMesh>& mesh, float in_m, float out_m, float half_diag,
                                                         bool cast) {
    godot::PackedFloat32Array buffer;
    buffer.resize(static_cast<int64_t>(instances.size()));
    if (!instances.empty()) {
        std::memcpy(buffer.ptrw(), instances.data(), instances.size() * sizeof(float));
    }
    godot::Ref<godot::MultiMesh> mm;
    mm.instantiate();
    mm->set_transform_format(godot::MultiMesh::TRANSFORM_3D);
    mm->set_use_colors(true);
    mm->set_use_custom_data(true);
    mm->set_mesh(mesh);
    mm->set_instance_count(static_cast<int32_t>(n));
    mm->set_buffer(buffer);
    godot::MultiMeshInstance3D* node = memnew(godot::MultiMeshInstance3D);
    node->set_multimesh(mm);
    const float ls = lod_scale();
    const std::array<float, 2> r = terrain::lod_node_range(in_m * ls, out_m * ls, half_diag);
    node->set_visibility_range_begin(r[0]);
    node->set_visibility_range_end(r[1]);
    node->set_cast_shadows_setting(cast ? godot::GeometryInstance3D::SHADOW_CASTING_SETTING_ON
                                        : godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
    return node;
}

void TerrainPreview::crags_close() {
    if (!crags_) {
        return;
    }
    CragScene& s = *crags_;
    s.stop_worker();
    s.done.clear();
    s.pending.clear();
    s.makes.clear();
    for (godot::Node* n : s.frees) {
        if (!exiting_) {
            n->queue_free();
        }
    }
    s.frees.clear();
    if (s.root != nullptr) {
        if (!exiting_ && s.root->get_parent() == this) {
            remove_child(s.root);
            s.root->queue_free();
        }
        s.root = nullptr;
    }
    s.near.clear();
    s.mid.clear();
    s.far.clear();
    s.far_tiles = 0;
}

void TerrainPreview::crags_keep_maps() {
    if (!crags_ || scene_.plan == nullptr || crags_->cw > 0) {
        return;
    }
    CragScene& s = *crags_;
    // The colour map as imported (the corrupted one where V3D-09 made it), at the fine spacing.
    const godot::Ref<godot::Image> colour = imported_colour_image();
    const int v = scene_.plan->v;
    if (colour.is_valid() && colour->get_format() == godot::Image::FORMAT_RGBA8 && colour->get_width() == v) {
        const godot::PackedByteArray data = colour->get_data();
        if (static_cast<std::size_t>(data.size()) >= static_cast<std::size_t>(v) * static_cast<std::size_t>(v) * 4u) {
            s.colour.assign(data.ptr(), data.ptr() + data.size());
            s.cw = v;
            s.csp = static_cast<float>(scene_.plan->s);
        }
    }
    if (control_image_.is_valid() && control_image_->get_format() == godot::Image::FORMAT_RF && control_image_->get_width() == v) {
        const godot::PackedByteArray data = control_image_->get_data();
        if (static_cast<std::size_t>(data.size()) >= static_cast<std::size_t>(v) * static_cast<std::size_t>(v) * 4u) {
            s.control.resize(static_cast<std::size_t>(v) * static_cast<std::size_t>(v));
            std::memcpy(s.control.data(), data.ptr(), s.control.size() * 4u);
            s.cv = v;
        }
    }
}

bool TerrainPreview::crags_settled() const {
    if (!crags_ || crags_->root == nullptr) {
        return true;
    }
    const CragScene& s = *crags_;
    return s.pending.empty() && s.makes.empty() && !s.moved;
}

void TerrainPreview::crags_frame() {
    if (!crags_ || crags_->root == nullptr) {
        return;
    }
    const std::uint64_t t0 = now_usec();
    CragScene& s = *crags_;
    const float x = fly_.x, z = fly_.z;
    const float ls = lod_scale();
    const float spread = 1.0f + 0.5f * terrain::LOD_SPREAD;
    const float soft = 1.0f + terrain::LOD_SOFT;
    const float r0 = terrain::CRAG_LOD0_END * ls * spread * soft + 2.0f * STREAM_STEP_M;
    const float r1 = terrain::CRAG_LOD1_END * ls * spread * soft + 2.0f * STREAM_STEP_M;
    const float o = s.set.origin;
    const int nc = s.set.chunks;
    const int per = terrain::CRAG_MID_CHUNK_M / terrain::CRAG_CHUNK_M;
    const int nm = (nc + per - 1) / per;
    const auto chunk_distance = [&](int lod, int key) {
        const int count = lod == 0 ? nc : nm;
        const float side = static_cast<float>(lod == 0 ? terrain::CRAG_CHUNK_M : terrain::CRAG_MID_CHUNK_M);
        return rect_distance(x, z, o + side * static_cast<float>(key % count), o + side * static_cast<float>(key / count), side);
    };
    const auto keep_reach = [&](int lod) { return lod == 0 ? r0 + 64.0f : r1 + 128.0f; };
    // 1. Results back from the worker: queue their nodes, if still wanted.
    std::vector<CragScene::Result> done;
    {
        std::lock_guard<std::mutex> lock(s.mutex);
        done.swap(s.done);
    }
    for (CragScene::Result& r : done) {
        s.pending.erase({r.lod, r.key});
        s.worker_us_max = std::max(s.worker_us_max, r.usec);
        if (chunk_distance(r.lod, r.key) > keep_reach(r.lod)) {
            continue;
        }
        auto& chunks = r.lod == 0 ? s.near : s.mid;
        if (chunks.find(r.key) != chunks.end()) {
            continue;
        }
        CragScene::Chunk& ch = chunks[r.key];
        s.small_made += r.small;
        for (int p = 0; p < terrain::CRAG_PROTOS; ++p) {
            std::vector<float>& b = r.buffers[static_cast<std::size_t>(p)];
            if (b.empty()) {
                continue;
            }
            ++ch.waiting;
            s.makes.push_back({r.lod, r.key, p, std::move(b)});
        }
        ++(r.lod == 0 ? s.made_near : s.made_mid);
    }
    // 2. Movement: drop what is out of reach, ask for what is wanted (nearest first).
    const float dx = x - s.last_x, dz = z - s.last_z;
    const bool moved = dx * dx + dz * dz > STREAM_STEP_M * STREAM_STEP_M;
    if (moved || s.moved) {
        if (moved) {
            s.last_x = x;
            s.last_z = z;
        }
        s.moved = false;
        for (int lod = 0; lod < 2; ++lod) {
            auto& chunks = lod == 0 ? s.near : s.mid;
            for (auto it = chunks.begin(); it != chunks.end();) {
                if (chunk_distance(lod, it->first) > keep_reach(lod)) {
                    for (godot::MultiMeshInstance3D* n : it->second.nodes) {
                        s.frees.push_back(n);
                    }
                    it = chunks.erase(it);
                } else {
                    ++it;
                }
            }
        }
        // Queued nodes of dropped chunks go too.
        std::erase_if(s.makes, [&](const CragScene::Make& m) {
            const auto& chunks = m.lod == 0 ? s.near : s.mid;
            return chunks.find(m.key) == chunks.end();
        });
        std::vector<std::pair<float, std::pair<int, int>>> want;
        for (int lod = 0; lod < 2; ++lod) {
            const int count = lod == 0 ? nc : nm;
            const float side = static_cast<float>(lod == 0 ? terrain::CRAG_CHUNK_M : terrain::CRAG_MID_CHUNK_M);
            const float reach = lod == 0 ? r0 : r1;
            const auto& have = lod == 0 ? s.near : s.mid;
            const int lo_x = std::max(0, static_cast<int>(std::floor((x - reach - o) / side)));
            const int hi_x = std::min(count - 1, static_cast<int>(std::floor((x + reach - o) / side)));
            const int lo_z = std::max(0, static_cast<int>(std::floor((z - reach - o) / side)));
            const int hi_z = std::min(count - 1, static_cast<int>(std::floor((z + reach - o) / side)));
            for (int cz = lo_z; cz <= hi_z; ++cz) {
                for (int cx = lo_x; cx <= hi_x; ++cx) {
                    const int key = cz * count + cx;
                    const float d = rect_distance(x, z, o + side * static_cast<float>(cx), o + side * static_cast<float>(cz), side);
                    if (d <= reach && have.find(key) == have.end() && s.pending.find({lod, key}) == s.pending.end()) {
                        want.push_back({d, {lod, key}});
                    }
                }
            }
        }
        std::sort(want.begin(), want.end());
        if (!want.empty()) {
            {
                std::lock_guard<std::mutex> lock(s.mutex);
                for (const auto& w : want) {
                    s.jobs.push_back(w.second);
                    s.pending.insert(w.second);
                }
            }
            s.wake.notify_one();
        }
    }
    // 3. Make nodes within the budget (at least one a frame), nearest chunk first in queue order.
    int made = 0;
    while (!s.makes.empty() && (made == 0 || now_usec() - t0 < FRAME_BUDGET_US)) {
        CragScene::Make m = std::move(s.makes.front());
        s.makes.pop_front();
        auto& chunks = m.lod == 0 ? s.near : s.mid;
        const auto it = chunks.find(m.key);
        if (it == chunks.end()) {
            continue;
        }
        const auto pi = static_cast<std::size_t>(m.proto);
        const float side = static_cast<float>(m.lod == 0 ? terrain::CRAG_CHUNK_M : terrain::CRAG_MID_CHUNK_M);
        const std::uint32_t n = static_cast<std::uint32_t>(m.buffer.size() / terrain::CRAG_FLOATS);
        godot::MultiMeshInstance3D* node =
            m.lod == 0 ? crags_node(m.buffer, n, s.meshes[pi][0], 0.0f, terrain::CRAG_LOD0_END, 0.5f * side * 1.415f + 16.0f, true)
                       : crags_node(m.buffer, n, s.meshes[pi][1], terrain::CRAG_SWITCH_MIN, terrain::CRAG_LOD1_END, 0.5f * side * 1.415f + 32.0f,
                                    s.shadows_lod1);
        s.root->add_child(node);
        it->second.nodes.push_back(node);
        it->second.instances += n;
        it->second.triangles += n * s.tris[pi][static_cast<std::size_t>(m.lod)];
        --it->second.waiting;
        ++made;
    }
    // 4. Free within the budget (at least one a frame) and at most FREES_PER_FRAME: the
    // deletion itself (queue_free, the multimesh's buffers) comes at the frame's end,
    // outside this measure, so a count bounds it.
    int freed = 0;
    while (!s.frees.empty() && freed < FREES_PER_FRAME && (freed == 0 || now_usec() - t0 < FRAME_BUDGET_US)) {
        godot::Node* n = s.frees.back();
        s.frees.pop_back();
        s.root->remove_child(n);
        n->queue_free();
        ++freed;
    }
    s.frame_us_max = std::max(s.frame_us_max, now_usec() - t0);
}

// --- For the check (T140) ---------------------------------------------------------------------

const terrain::CragSet* TerrainPreview::crag_set() const noexcept { return crags_ ? &crags_->set : nullptr; }
const terrain::CragInputs* TerrainPreview::crag_inputs() const noexcept { return crags_ ? &crags_->inputs : nullptr; }

bool TerrainPreview::crags_nodes_check(std::string& problem, std::uint64_t& nodes) const {
    nodes = 0;
    if (!crags_) {
        problem = "no placed rock";
        return false;
    }
    const CragScene& s = *crags_;
    const float ls = lod_scale();
    auto bad = [&problem](const std::string& what, int key) {
        problem = what + " (key " + std::to_string(key) + ")";
        return false;
    };
    const int nc = s.set.chunks;
    for (const auto& [k, ch] : s.near) {
        if (ch.waiting > 0) {
            continue;
        }
        const std::size_t ck = static_cast<std::size_t>(k);
        const float side = static_cast<float>(terrain::CRAG_CHUNK_M);
        const float x0 = s.set.origin + side * static_cast<float>(k % nc), z0 = s.set.origin + side * static_cast<float>(k / nc);
        const std::uint64_t want = s.set.chunk_first[ck + 1] - s.set.chunk_first[ck] + terrain::place_small(s.inputs, x0, z0, x0 + side, z0 + side).size();
        std::uint64_t have = 0;
        for (const godot::MultiMeshInstance3D* n : ch.nodes) {
            have += static_cast<std::uint64_t>(n->get_multimesh()->get_instance_count());
            if (n->get_cast_shadows_setting() != godot::GeometryInstance3D::SHADOW_CASTING_SETTING_ON) {
                return bad("a LOD 0 node casts no shadow", k);
            }
            if (n->get_visibility_range_end() < terrain::CRAG_LOD0_END * ls) {
                return bad("a LOD 0 node ends before its range", k);
            }
            ++nodes;
        }
        if (have != want || have != ch.instances) {
            return bad("LOD 0 chunk holds " + std::to_string(have) + " instances, the list " + std::to_string(want), k);
        }
    }
    const int per = terrain::CRAG_MID_CHUNK_M / terrain::CRAG_CHUNK_M;
    const int nm = (nc + per - 1) / per;
    for (const auto& [k, ch] : s.mid) {
        if (ch.waiting > 0) {
            continue;
        }
        std::uint64_t want = 0;
        for (int cz = (k / nm) * per; cz < std::min((k / nm + 1) * per, nc); ++cz) {
            for (int cx = (k % nm) * per; cx < std::min((k % nm + 1) * per, nc); ++cx) {
                const std::size_t ck = static_cast<std::size_t>(cz) * static_cast<std::size_t>(nc) + static_cast<std::size_t>(cx);
                for (std::uint32_t i = s.set.chunk_first[ck]; i < s.set.chunk_first[ck + 1]; ++i) {
                    want += terrain::crag_in_lod(s.set.pieces[i], 1) ? 1u : 0u;
                }
            }
        }
        std::uint64_t have = 0;
        for (const godot::MultiMeshInstance3D* n : ch.nodes) {
            have += static_cast<std::uint64_t>(n->get_multimesh()->get_instance_count());
            const bool cast = n->get_cast_shadows_setting() == godot::GeometryInstance3D::SHADOW_CASTING_SETTING_ON;
            if (cast != s.shadows_lod1) {
                return bad("a LOD 1 node's shadow setting is not the quality's", k);
            }
            if (n->get_visibility_range_begin() > terrain::CRAG_LOD0_END * ls || n->get_visibility_range_end() < terrain::CRAG_LOD1_END * ls) {
                return bad("a LOD 1 node's range does not hold 150 to 600 m", k);
            }
            ++nodes;
        }
        if (have != want) {
            return bad("LOD 1 chunk holds " + std::to_string(have) + " instances, the list " + std::to_string(want), k);
        }
    }
    std::uint64_t far_have = 0, far_want = 0;
    for (const terrain::CragPiece& p : s.set.pieces) {
        far_want += terrain::crag_in_lod(p, 2) ? 1u : 0u;
    }
    for (const auto& [k, ch] : s.far) {
        for (const godot::MultiMeshInstance3D* n : ch.nodes) {
            far_have += static_cast<std::uint64_t>(n->get_multimesh()->get_instance_count());
            if (n->get_cast_shadows_setting() != godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF) {
                return bad("a far node casts shadows", k);
            }
            if (n->get_visibility_range_end() < s.far_end) {
                return bad("a far node ends before the far end", k);
            }
            ++nodes;
        }
    }
    if (far_have != far_want) {
        return bad("the far tiles hold " + std::to_string(far_have) + " instances, the large pieces " + std::to_string(far_want), -1);
    }
    return true;
}

// --- Status and bench (6) ---------------------------------------------------------------------

void TerrainPreview::crags_status(std::vector<godot::String>& lines) const {
    if (!crags_) {
        lines.push_back(terrain::CRAGS_OFF_STATUS);
        return;
    }
    lines.push_back(to_godot(terrain::crag_status_text(crags_->set, crags_->far_tiles)));
    lines.push_back(to_godot(terrain::crag_coverage_text(crags_->coverage)));
    lines.push_back(to_godot(terrain::crag_district_text(crags_->coverage)));
    lines.push_back(to_godot(terrain::crag_heights_text(crags_->heights)));
}

void TerrainPreview::crags_bench() const {
    if (!crags_) {
        godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: rock: off");
        return;
    }
    const CragScene& s = *crags_;
    std::array<std::uint64_t, 3> inst{}, tris{}, nodes{};
    const auto sum = [](const std::map<int, CragScene::Chunk>& m, std::uint64_t& i, std::uint64_t& t, std::uint64_t& n) {
        for (const auto& [k, c] : m) {
            i += c.instances;
            t += c.triangles;
            n += c.nodes.size();
        }
    };
    sum(s.near, inst[0], tris[0], nodes[0]);
    sum(s.mid, inst[1], tris[1], nodes[1]);
    sum(s.far, inst[2], tris[2], nodes[2]);
    const double video_mb = static_cast<double>((inst[0] + inst[1] + inst[2]) * terrain::CRAG_FLOATS * 4) / (1024.0 * 1024.0);
    const double static_mb = static_cast<double>(s.set.bytes()) / (1024.0 * 1024.0);
    char buf[640];
    const auto u = [](std::uint64_t v) { return static_cast<unsigned long long>(v); };
    std::snprintf(buf, sizeof buf,
                  "rock: place %.1f ms, coverage %.1f ms, open %.1f ms (far meshes %.1f ms); live nodes LOD0 %llu LOD1 %llu far %llu; "
                  "instances LOD0 %llu LOD1 %llu far %llu; triangles LOD0 %llu LOD1 %llu far %llu (before culling); "
                  "static %.1f MB, video %.1f MB; small pieces made %llu; stream: main frame max %llu us, worker chunk max %llu us",
                  s.set.place_ms, s.coverage_ms, s.open_ms, s.far_ms, u(nodes[0]), u(nodes[1]), u(nodes[2]), u(inst[0]), u(inst[1]), u(inst[2]),
                  u(tris[0]), u(tris[1]), u(tris[2]), static_mb, video_mb, u(s.small_made), u(s.frame_us_max), u(s.worker_us_max));
    godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: ", buf);
    godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: ", to_godot(terrain::crag_status_text(s.set, s.far_tiles)));
    godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: ", to_godot(terrain::crag_coverage_text(s.coverage)));
}

}  // namespace unmapped
