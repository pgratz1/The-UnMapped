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

// The rock shader: triplanar rock of ids 11, 15 and 16 blended by the
// piece's texture weights (custom y, z) with their normal maps, each tinted
// as the ground's; the instance colour (brightness, family tone, the colour
// map); snow on up-facing parts by the cell's snow line (5.6); the baked
// occlusion (UV.x) and the contact shade of the first metre above the
// ground; the per-instance LOD dither of V3D-08 with the piece's own end
// (custom w) as the fade-out when it comes first.
std::string crag_shader_code(bool normal_maps) {
    std::string code = "shader_type spatial;\nrender_mode cull_back;\n";
    code += R"(global uniform vec3 unmapped_camera;
global uniform float unmapped_lod_scale;
uniform float lod_in = 0.0;
uniform float lod_out = 0.0;
uniform float lod_spread = )" + std::to_string(terrain::LOD_SPREAD) + R"(;
uniform float lod_soft = )" + std::to_string(terrain::LOD_SOFT) + R"(;
uniform sampler2D albedo_a : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D albedo_b : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D albedo_c : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D normal_a : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D normal_b : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D normal_c : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D snow_tex : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec3 repeat_m = vec3(0.25);      // repeats per metre of a, b, c
uniform vec3 tint_a = vec3(1.0);
uniform vec3 tint_b = vec3(1.0);
uniform vec3 tint_c = vec3(1.0);
uniform float snow_repeat = 0.25;
uniform vec3 snow_tint = vec3(1.0);
uniform bool use_tex = false;
uniform float ao_strength = 1.0;
varying vec3 w_pos;
varying vec3 w_nrm;
varying float v_ao;
varying flat float v_ground;
varying flat vec2 v_t;
varying flat vec2 lod_fade;
void vertex() {
	{
		vec3 lo = MODEL_MATRIX[3].xyz;
		uint lh = uint(int(floor(lo.x * 4.0)) + 1048576) * 2246822519u;
		lh ^= uint(int(floor(lo.z * 4.0)) + 1048576) * 3266489917u;
		lh ^= lh >> 13u;
		lh *= 668265263u;
		lh ^= lh >> 16u;
		float lk = (1.0 + lod_spread * (float(lh & 65535u) / 65535.0 - 0.5)) * unmapped_lod_scale;
		float ld = distance(lo, unmapped_camera);
		float si = lod_in * lk;
		float so = min(lod_out, INSTANCE_CUSTOM.w) * lk;
		lod_fade = vec2(lod_in > 0.0 ? smoothstep(si * (1.0 - lod_soft), si * (1.0 + lod_soft), ld) : 1.0,
		                1.0 - smoothstep(so * (1.0 - lod_soft), so * (1.0 + lod_soft), ld));
		if (lod_fade.x <= 0.0 || lod_fade.y <= 0.0) {
			VERTEX = vec3(0.0);
		}
	}
	w_pos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	w_nrm = normalize(mat3(MODEL_MATRIX) * NORMAL);
	v_ao = UV.x;
	v_ground = INSTANCE_CUSTOM.x;
	v_t = INSTANCE_CUSTOM.yz;
}
vec3 tri_albedo(sampler2D t, vec3 p, vec3 b) {
	return texture(t, p.zy).rgb * b.x + texture(t, p.xz).rgb * b.y + texture(t, p.xy).rgb * b.z;
}
vec3 tri_normal(sampler2D t, vec3 p, vec3 b, vec3 n) {
	vec3 tx = texture(t, p.zy).xyz * 2.0 - 1.0;
	vec3 ty = texture(t, p.xz).xyz * 2.0 - 1.0;
	vec3 tz = texture(t, p.xy).xyz * 2.0 - 1.0;
	tx = vec3(tx.xy + n.zy, abs(tx.z) * n.x);
	ty = vec3(ty.xy + n.xz, abs(ty.z) * n.y);
	tz = vec3(tz.xy + n.xy, abs(tz.z) * n.z);
	return normalize(tx.zyx * b.x + ty.xzy * b.y + tz.xyz * b.z);
}
void fragment() {
	{
		float lt = fract(52.9829189 * fract(dot(FRAGCOORD.xy, vec2(0.06711056, 0.00583715))));
		if (lt < 1.0 - lod_fade.x || lt >= lod_fade.y) {
			discard;
		}
	}
	vec3 n = normalize(w_nrm);
	vec3 b = pow(abs(n), vec3(4.0));
	b /= (b.x + b.y + b.z);
	vec3 alb = vec3(0.42, 0.40, 0.38);
	vec3 wn = n;
	if (use_tex) {
		float wa = max(0.0, 1.0 - v_t.x - v_t.y);
		alb = vec3(0.0);
		vec3 nb = vec3(0.0);
		if (wa > 0.01) {
			vec3 p = w_pos * repeat_m.x;
			alb += wa * tint_a * tri_albedo(albedo_a, p, b);
NORMAL_A		}
		if (v_t.x > 0.01) {
			vec3 p = w_pos * repeat_m.y;
			alb += v_t.x * tint_b * tri_albedo(albedo_b, p, b);
NORMAL_B		}
		if (v_t.y > 0.01) {
			vec3 p = w_pos * repeat_m.z;
			alb += v_t.y * tint_c * tri_albedo(albedo_c, p, b);
NORMAL_C		}
		if (dot(nb, nb) > 1e-6) {
			wn = normalize(nb);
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
	float contact = mix(0.6, 1.0, smoothstep(0.0, 1.4, w_pos.y - v_ground));
	float ao = mix(1.0, v_ao, ao_strength) * contact;
	ALBEDO = alb * ao;
	NORMAL = normalize((VIEW_MATRIX * vec4(wn, 0.0)).xyz);
	ROUGHNESS = 0.88;
	SPECULAR = 0.3;
}
)";
    const std::array<const char*, 3> tags = {"NORMAL_A", "NORMAL_B", "NORMAL_C"};
    const std::array<const char*, 3> names = {"normal_a", "normal_b", "normal_c"};
    const std::array<const char*, 3> weights = {"wa", "v_t.x", "v_t.y"};
    for (std::size_t k = 0; k < 3; ++k) {
        const std::string line = normal_maps ? std::string("\t\t\tnb += ") + weights[k] + " * tri_normal(" + names[k] + ", p, b, n);\n"
                                             : std::string("\t\t\tnb += ") + weights[k] + " * n;\n";
        code.replace(code.find(tags[k]), std::string(tags[k]).size(), line);
    }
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

}  // namespace

// --- The scene state ----------------------------------------------------------------------------

struct CragScene {
    terrain::WaterGap near_gap;  // the rock plan's with every reach at GAP_MM (CragInputs::gap)
    terrain::CragInputs inputs;
    terrain::CragSet set;
    terrain::CragCoverage coverage;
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
            o[17] = w[1] / sum;
            o[18] = w[2] / sum;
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
    // Materials.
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
        mat->set_shader_parameter("use_tex", tex);
        mat->set_shader_parameter("tint_a", godot::Vector3(tints[0][0], tints[0][1], tints[0][2]));
        mat->set_shader_parameter("tint_b", godot::Vector3(tints[1][0], tints[1][1], tints[1][2]));
        mat->set_shader_parameter("tint_c", godot::Vector3(tints[2][0], tints[2][1], tints[2][2]));
        if (tex) {
            mat->set_shader_parameter("albedo_a", real_.albedo[11]);
            mat->set_shader_parameter("albedo_b", real_.albedo[15]);
            mat->set_shader_parameter("albedo_c", real_.albedo[16]);
            mat->set_shader_parameter("normal_a", real_.normal[11]);
            mat->set_shader_parameter("normal_b", real_.normal[15]);
            mat->set_shader_parameter("normal_c", real_.normal[16]);
            mat->set_shader_parameter("snow_tex", real_.albedo[12]);
            mat->set_shader_parameter("repeat_m", godot::Vector3(1.0f / terrain::TEXTURE_SLOTS[11].uv_m, 1.0f / terrain::TEXTURE_SLOTS[15].uv_m,
                                                                 1.0f / terrain::TEXTURE_SLOTS[16].uv_m));
            mat->set_shader_parameter("snow_repeat", 1.0f / terrain::TEXTURE_SLOTS[12].uv_m);
            mat->set_shader_parameter("snow_tint", godot::Vector3(snow_tint[0], snow_tint[1], snow_tint[2]));
        }
        s.materials[m] = mat;
    }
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
        char buf[200];
        std::snprintf(buf, sizeof buf, "rock tone: colour map %d (%.0f m), control %d; mean instance colour %.3f; tints %.2f %.2f %.2f",
                      s.cw, static_cast<double>(s.csp), s.cv, n > 0 ? sum / static_cast<double>(n) : 0.0, static_cast<double>(tints[0][0]),
                      static_cast<double>(tints[1][0]), static_cast<double>(tints[2][0]));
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
                       : crags_node(m.buffer, n, s.meshes[pi][1], terrain::CRAG_LOD0_END, terrain::CRAG_LOD1_END, 0.5f * side * 1.415f + 32.0f,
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
