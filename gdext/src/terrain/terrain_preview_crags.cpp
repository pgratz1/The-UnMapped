// Placed rock of the 3D terrain preview (spec V3D-13 5, part 13b; r5's 5.0):
// the scene side. The pieces are placed once at load (crags.cpp, plain C++);
// here they become MultiMesh nodes: LOD 0 per 256 m chunk and LOD 1 per
// 512 m chunk, made while the camera is near enough and freed behind it,
// and LOD 2 (one hull per class) per 1,024 m tile, made at open. Each
// instance switches LOD at its own distance in the shader (V3D-08's
// lod_fade_glsl), so a node's box never decides a switch.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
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

// The rock shader: triplanar rock of the piece's id (11, 15 or 16) with its
// normal map, tinted per instance; snow on up-facing parts by the cell's snow
// line (5.6); the baked occlusion (UV.x) and the contact shade of the first
// metre above the ground the piece stands on; the per-instance LOD dither.
std::string crag_shader_code(bool normal_maps) {
    std::string code = "shader_type spatial;\nrender_mode cull_back;\n";
    code += lod_fade_glsl(Part::declarations);
    code += R"(uniform sampler2D albedo_a : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D albedo_b : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D albedo_c : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D normal_a : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D normal_b : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D normal_c : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D snow_tex : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec3 repeat_m = vec3(0.25);      // repeats per metre of a, b, c
uniform float snow_repeat = 0.25;
uniform vec3 snow_tint = vec3(1.0);
uniform bool use_tex = false;
uniform float ao_strength = 1.0;
varying vec3 w_pos;
varying vec3 w_nrm;
varying float v_ao;
varying flat float v_ground;
varying flat float v_id;
void vertex() {
)";
    code += lod_fade_glsl(Part::vertex);
    code += R"(	w_pos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	w_nrm = normalize(mat3(MODEL_MATRIX) * NORMAL);
	v_ao = UV.x;
	v_ground = INSTANCE_CUSTOM.x;
	v_id = INSTANCE_CUSTOM.z;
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
)";
    code += lod_fade_glsl(Part::fragment);
    code += R"(	vec3 n = normalize(w_nrm);
	vec3 b = pow(abs(n), vec3(4.0));
	b /= (b.x + b.y + b.z);
	vec3 alb = vec3(0.42, 0.40, 0.38);
	vec3 wn = n;
	if (use_tex) {
		if (v_id < 0.5) {
			vec3 p = w_pos * repeat_m.x;
			alb = tri_albedo(albedo_a, p, b);
NORMAL_A		} else if (v_id < 1.5) {
			vec3 p = w_pos * repeat_m.y;
			alb = tri_albedo(albedo_b, p, b);
NORMAL_B		} else {
			vec3 p = w_pos * repeat_m.z;
			alb = tri_albedo(albedo_c, p, b);
NORMAL_C		}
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
    for (std::size_t k = 0; k < 3; ++k) {
        const std::string line = normal_maps ? std::string("\t\t\twn = tri_normal(") + names[k] + ", p, b, n);\n" : std::string();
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

int id_slot(std::uint8_t id) { return id == 15 ? 1 : id == 16 ? 2 : 0; }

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
    std::array<std::array<float, 3>, 17> tints{};
    std::array<std::array<godot::Ref<godot::ArrayMesh>, terrain::CRAG_LODS>, terrain::CRAG_PROTOS> meshes;
    std::array<std::array<std::size_t, terrain::CRAG_LODS>, terrain::CRAG_PROTOS> tris{};
    // Materials: LOD 0, LOD 1, LOD 2 and the small pieces' LOD 0.
    std::array<godot::Ref<godot::ShaderMaterial>, 4> materials;
    godot::Node3D* root = nullptr;
    struct Chunk {
        std::vector<godot::MultiMeshInstance3D*> nodes;
        std::uint64_t instances = 0;
        std::uint64_t triangles = 0;
    };
    std::map<int, Chunk> near;   // LOD 0, by chunk (256 m)
    std::map<int, Chunk> mid;    // LOD 1, by mid chunk (512 m)
    std::map<int, Chunk> far;    // LOD 2, by tile (1,024 m)
    int far_tiles = 0;
    bool moved = true;
    float last_x = 1e9f, last_z = 1e9f;
    std::uint64_t made_near = 0, made_mid = 0;
    std::uint64_t small_made = 0;
    double open_ms = 0.0;
    double far_ms = 0.0;
};

void CragSceneDeleter::operator()(CragScene* s) const noexcept { delete s; }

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
}

// --- Nodes --------------------------------------------------------------------------------------

namespace {

constexpr float STREAM_STEP_M = 24.0f;   // re-evaluate the wanted chunks after this much movement
constexpr int NEAR_PER_FRAME = 2;        // chunk nodes made per frame at most
constexpr int MID_PER_FRAME = 1;

float rect_distance(float x, float z, float x0, float z0, float side) {
    const float dx = std::max({x0 - x, 0.0f, x - (x0 + side)});
    const float dz = std::max({z0 - z, 0.0f, z - (z0 + side)});
    return std::sqrt(dx * dx + dz * dz);
}

}  // namespace

void TerrainPreview::crags_open() {
    if (!crags_) {
        return;
    }
    const std::uint64_t t0 = now_usec();
    CragScene& s = *crags_;
    // Tints: the ground's albedo colour of each rock id with real textures (the ground's own tint), else grey.
    const bool tex = real_.ok && real_.albedo.size() > 16 && real_.albedo[11].is_valid();
    for (auto& t : s.tints) {
        t = {1.0f, 1.0f, 1.0f};
    }
    std::array<float, 3> snow_tint{1.0f, 1.0f, 1.0f};
    if (tex && world_.is_valid()) {
        const auto& records = world_->biome_records();
        for (const int id : {11, 12, 15, 16}) {
            const auto k = static_cast<std::size_t>(id);
            const std::uint32_t rgb = terrain::ground_type_colour(static_cast<terrain::GroundType>(id), records);
            const std::array<float, 3> c = terrain::tint_colour(real_.mean_lin[k], rgb, id, look7().macro);
            if (id == 12) {
                snow_tint = c;
            } else {
                s.tints[k] = c;
            }
        }
        for (std::size_t k = 0; k < s.tints.size(); ++k) {
            if (k != 11 && k != 15 && k != 16) {
                s.tints[k] = s.tints[11];
            }
        }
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
        const float out = m == 0 ? terrain::CRAG_LOD0_END : m == 1 ? terrain::CRAG_LOD1_END : m == 2 ? s.far_end / ls : terrain::SMALL_END;
        mat->set_shader_parameter("lod_in", in);
        mat->set_shader_parameter("lod_out", out);
        mat->set_shader_parameter("use_tex", tex);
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
    // Meshes: every prototype at LOD 0 and 1; LOD 2 one hull per class.
    for (int p = 0; p < terrain::CRAG_PROTOS; ++p) {
        for (int lod = 0; lod < terrain::CRAG_LODS; ++lod) {
            const auto pi = static_cast<std::size_t>(p);
            const auto li = static_cast<std::size_t>(lod);
            if (lod == 2 && p != terrain::CRAG_CLASS_FIRST[static_cast<std::size_t>(terrain::crag_proto_class(p))]) {
                continue;
            }
            const terrain::CragMesh m = terrain::build_crag_mesh(scene_.seed, p, lod);
            const std::size_t mat = lod == 0 && terrain::crag_proto_class(p) == terrain::CRAG_SMALL ? 3 : li;
            s.meshes[pi][li] = to_mesh(m, s.materials[mat]);
            s.tris[pi][li] = m.triangles();
        }
    }
    s.root = memnew(godot::Node3D);
    s.root->set_name("PlacedRock");
    add_child(s.root);
    // Far tiles: 4 x 4 chunks each, the large class and medium pieces of at least CRAG_FAR_MIN_M.
    const std::uint64_t tf = now_usec();
    const int per = terrain::CRAG_FAR_TILE_M / terrain::CRAG_CHUNK_M;
    const int tiles = (s.set.chunks + per - 1) / per;
    for (int tz = 0; tz < tiles; ++tz) {
        for (int tx = 0; tx < tiles; ++tx) {
            std::array<std::vector<const terrain::CragPiece*>, 2> by;
            for (int cz = tz * per; cz < std::min((tz + 1) * per, s.set.chunks); ++cz) {
                for (int cx = tx * per; cx < std::min((tx + 1) * per, s.set.chunks); ++cx) {
                    const std::size_t k = static_cast<std::size_t>(cz) * static_cast<std::size_t>(s.set.chunks) + static_cast<std::size_t>(cx);
                    for (std::uint32_t i = s.set.chunk_first[k]; i < s.set.chunk_first[k + 1]; ++i) {
                        const terrain::CragPiece& p = s.set.pieces[i];
                        if (p.cls == terrain::CRAG_LARGE || (p.cls == terrain::CRAG_MEDIUM && p.size >= terrain::CRAG_FAR_MIN_M)) {
                            by[p.cls].push_back(&p);
                        }
                    }
                }
            }
            if (by[0].empty() && by[1].empty()) {
                continue;
            }
            CragScene::Chunk& ch = s.far[tz * tiles + tx];
            const float side = static_cast<float>(terrain::CRAG_FAR_TILE_M);
            for (std::size_t c = 0; c < 2; ++c) {
                if (by[c].empty()) {
                    continue;
                }
                const int proto = terrain::CRAG_CLASS_FIRST[c];
                godot::MultiMeshInstance3D* node = crags_node(by[c], s.meshes[static_cast<std::size_t>(proto)][2], terrain::CRAG_LOD1_END,
                                                              s.far_end / ls, 0.5f * side * 1.415f, false);
                node->set_name(godot::String("far_") + godot::String::num_int64(tx) + "_" + godot::String::num_int64(tz) + "_" +
                               godot::String::num_int64(static_cast<int64_t>(c)));
                s.root->add_child(node);
                ch.nodes.push_back(node);
                ch.instances += by[c].size();
                ch.triangles += by[c].size() * s.tris[static_cast<std::size_t>(proto)][2];
            }
            ++s.far_tiles;
        }
    }
    s.far_ms = static_cast<double>(now_usec() - tf) / 1000.0;
    s.open_ms = static_cast<double>(now_usec() - t0) / 1000.0;
    s.moved = true;
    godot::UtilityFunctions::print("TerrainPreview: ", to_godot(terrain::crag_status_text(s.set, s.far_tiles)));
}

godot::MultiMeshInstance3D* TerrainPreview::crags_node(const std::vector<const terrain::CragPiece*>& pieces,
                                                         const godot::Ref<godot::ArrayMesh>& mesh, float in_m, float out_m, float half_diag,
                                                         bool cast) {
    CragScene& s = *crags_;
    godot::PackedFloat32Array buffer;
    buffer.resize(static_cast<int64_t>(pieces.size()) * terrain::CRAG_FLOATS);
    float* out = buffer.ptrw();
    const bool cmap = colour_image_.is_valid() && scene_.plan != nullptr;
    const int cw = cmap ? colour_image_->get_width() : 0;
    for (std::size_t i = 0; i < pieces.size(); ++i) {
        float* o = out + i * terrain::CRAG_FLOATS;
        terrain::crag_instance(*pieces[i], s.tints, o);
        o[18] = static_cast<float>(id_slot(pieces[i]->rock_id));
        if (cmap) {
            // The ground's colour map where the piece stands (Terrain3D multiplies the albedo by it).
            const float sp = static_cast<float>(scene_.plan->s);
            const int xf = std::clamp(static_cast<int>(std::lround((pieces[i]->fx - s.set.origin) / sp)), 0, cw - 1);
            const int zf = std::clamp(static_cast<int>(std::lround((pieces[i]->fz - s.set.origin) / sp)), 0, cw - 1);
            const godot::Color c = colour_image_->get_pixel(xf, zf).srgb_to_linear();
            o[12] *= c.r;
            o[13] *= c.g;
            o[14] *= c.b;
        }
    }
    godot::Ref<godot::MultiMesh> mm;
    mm.instantiate();
    mm->set_transform_format(godot::MultiMesh::TRANSFORM_3D);
    mm->set_use_colors(true);
    mm->set_use_custom_data(true);
    mm->set_mesh(mesh);
    mm->set_instance_count(static_cast<int32_t>(pieces.size()));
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

void TerrainPreview::crags_frame() {
    if (!crags_ || crags_->root == nullptr) {
        return;
    }
    CragScene& s = *crags_;
    const float x = fly_.x, z = fly_.z;
    const float dx = x - s.last_x, dz = z - s.last_z;
    const bool moved = dx * dx + dz * dz > STREAM_STEP_M * STREAM_STEP_M;
    if (!moved && !s.moved) {
        return;
    }
    if (moved) {
        s.last_x = x;
        s.last_z = z;
    }
    s.moved = false;
    const float ls = lod_scale();
    const float spread = 1.0f + 0.5f * terrain::LOD_SPREAD;
    const float soft = 1.0f + terrain::LOD_SOFT;
    const float r0 = terrain::CRAG_LOD0_END * ls * spread * soft + 2.0f * STREAM_STEP_M;
    const float r1 = terrain::CRAG_LOD1_END * ls * spread * soft + 2.0f * STREAM_STEP_M;
    const float o = s.set.origin;
    const int nc = s.set.chunks;
    const int per = terrain::CRAG_MID_CHUNK_M / terrain::CRAG_CHUNK_M;
    const int nm = (nc + per - 1) / per;
    // Drop what is out of reach (with a margin).
    for (auto it = s.near.begin(); it != s.near.end();) {
        const int cx = it->first % nc, cz = it->first / nc;
        const float side = static_cast<float>(terrain::CRAG_CHUNK_M);
        if (rect_distance(x, z, o + side * static_cast<float>(cx), o + side * static_cast<float>(cz), side) > r0 + 64.0f) {
            for (godot::MultiMeshInstance3D* n : it->second.nodes) {
                s.root->remove_child(n);
                n->queue_free();
            }
            it = s.near.erase(it);
        } else {
            ++it;
        }
    }
    for (auto it = s.mid.begin(); it != s.mid.end();) {
        const int cx = it->first % nm, cz = it->first / nm;
        const float side = static_cast<float>(terrain::CRAG_MID_CHUNK_M);
        if (rect_distance(x, z, o + side * static_cast<float>(cx), o + side * static_cast<float>(cz), side) > r1 + 128.0f) {
            for (godot::MultiMeshInstance3D* n : it->second.nodes) {
                s.root->remove_child(n);
                n->queue_free();
            }
            it = s.mid.erase(it);
        } else {
            ++it;
        }
    }
    // Wanted, nearest first, within the per-frame budget.
    auto wanted = [&](int count, float side, float reach, const std::map<int, CragScene::Chunk>& have) {
        std::vector<std::pair<float, int>> want;
        const int lo_x = std::max(0, static_cast<int>(std::floor((x - reach - o) / side)));
        const int hi_x = std::min(count - 1, static_cast<int>(std::floor((x + reach - o) / side)));
        const int lo_z = std::max(0, static_cast<int>(std::floor((z - reach - o) / side)));
        const int hi_z = std::min(count - 1, static_cast<int>(std::floor((z + reach - o) / side)));
        for (int cz = lo_z; cz <= hi_z; ++cz) {
            for (int cx = lo_x; cx <= hi_x; ++cx) {
                const float d = rect_distance(x, z, o + side * static_cast<float>(cx), o + side * static_cast<float>(cz), side);
                if (d <= reach && have.find(cz * count + cx) == have.end()) {
                    want.emplace_back(d, cz * count + cx);
                }
            }
        }
        std::sort(want.begin(), want.end());
        return want;
    };
    const auto near_want = wanted(nc, static_cast<float>(terrain::CRAG_CHUNK_M), r0, s.near);
    int made = 0;
    for (const auto& [d, k] : near_want) {
        if (made >= NEAR_PER_FRAME) {
            s.moved = true;  // more next frame
            break;
        }
        const int cx = k % nc, cz = k / nc;
        const float side = static_cast<float>(terrain::CRAG_CHUNK_M);
        const float x0 = o + side * static_cast<float>(cx), z0 = o + side * static_cast<float>(cz);
        std::array<std::vector<const terrain::CragPiece*>, terrain::CRAG_PROTOS> by;
        const std::size_t ck = static_cast<std::size_t>(k);
        for (std::uint32_t i = s.set.chunk_first[ck]; i < s.set.chunk_first[ck + 1]; ++i) {
            by[s.set.pieces[i].proto].push_back(&s.set.pieces[i]);
        }
        // Small pieces: the chunk's squares (their centres in it).
        const std::vector<terrain::CragPiece> small = terrain::place_small(s.inputs, x0, z0, x0 + side, z0 + side);
        for (const terrain::CragPiece& p : small) {
            by[p.proto].push_back(&p);
        }
        s.small_made += small.size();
        CragScene::Chunk& ch = s.near[k];
        for (int p = 0; p < terrain::CRAG_PROTOS; ++p) {
            const auto pi = static_cast<std::size_t>(p);
            if (by[pi].empty()) {
                continue;
            }
            const bool small_cls = terrain::crag_proto_class(p) == terrain::CRAG_SMALL;
            godot::MultiMeshInstance3D* node = crags_node(by[pi], s.meshes[pi][0], 0.0f, small_cls ? terrain::SMALL_END : terrain::CRAG_LOD0_END,
                                                          0.5f * side * 1.415f + 16.0f, true);
            s.root->add_child(node);
            ch.nodes.push_back(node);
            ch.instances += by[pi].size();
            ch.triangles += by[pi].size() * s.tris[pi][0];
        }
        ++s.made_near;
        ++made;
    }
    const auto mid_want = wanted(nm, static_cast<float>(terrain::CRAG_MID_CHUNK_M), r1, s.mid);
    made = 0;
    for (const auto& [d, k] : mid_want) {
        if (made >= MID_PER_FRAME) {
            s.moved = true;
            break;
        }
        const int mx = k % nm, mz = k / nm;
        std::array<std::vector<const terrain::CragPiece*>, terrain::CRAG_PROTOS> by;
        for (int cz = mz * per; cz < std::min((mz + 1) * per, nc); ++cz) {
            for (int cx = mx * per; cx < std::min((mx + 1) * per, nc); ++cx) {
                const std::size_t ck = static_cast<std::size_t>(cz) * static_cast<std::size_t>(nc) + static_cast<std::size_t>(cx);
                for (std::uint32_t i = s.set.chunk_first[ck]; i < s.set.chunk_first[ck + 1]; ++i) {
                    by[s.set.pieces[i].proto].push_back(&s.set.pieces[i]);
                }
            }
        }
        CragScene::Chunk& ch = s.mid[k];
        const float side = static_cast<float>(terrain::CRAG_MID_CHUNK_M);
        for (int p = 0; p < terrain::CRAG_PROTOS; ++p) {
            const auto pi = static_cast<std::size_t>(p);
            if (by[pi].empty()) {
                continue;
            }
            godot::MultiMeshInstance3D* node =
                crags_node(by[pi], s.meshes[pi][1], terrain::CRAG_LOD0_END, terrain::CRAG_LOD1_END, 0.5f * side * 1.415f + 16.0f, s.shadows_lod1);
            s.root->add_child(node);
            ch.nodes.push_back(node);
            ch.instances += by[pi].size();
            ch.triangles += by[pi].size() * s.tris[pi][1];
        }
        ++s.made_mid;
        ++made;
    }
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
            if (n->get_visibility_range_end() < terrain::SMALL_END * ls) {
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
        std::uint64_t want = 0;
        for (int cz = (k / nm) * per; cz < std::min((k / nm + 1) * per, nc); ++cz) {
            for (int cx = (k % nm) * per; cx < std::min((k % nm + 1) * per, nc); ++cx) {
                const std::size_t ck = static_cast<std::size_t>(cz) * static_cast<std::size_t>(nc) + static_cast<std::size_t>(cx);
                want += s.set.chunk_first[ck + 1] - s.set.chunk_first[ck];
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
                return bad("a LOD 1 node's range does not hold 250 to 1,200 m", k);
            }
            ++nodes;
        }
        if (have != want) {
            return bad("LOD 1 chunk holds " + std::to_string(have) + " instances, the list " + std::to_string(want), k);
        }
    }
    for (const auto& [k, ch] : s.far) {
        for (const godot::MultiMeshInstance3D* n : ch.nodes) {
            if (n->get_cast_shadows_setting() != godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF) {
                return bad("a far node casts shadows", k);
            }
            if (n->get_visibility_range_end() < s.far_end) {
                return bad("a far node ends before the far end", k);
            }
            ++nodes;
        }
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
    char buf[512];
    std::snprintf(buf, sizeof buf,
                  "rock: place %.1f ms, coverage %.1f ms, open %.1f ms (far meshes %.1f ms); live nodes LOD0 %llu LOD1 %llu far %llu; "
                  "instances LOD0 %llu LOD1 %llu far %llu; triangles LOD0 %llu LOD1 %llu far %llu (before culling); "
                  "static %.1f MB, video %.1f MB; small pieces made %llu",
                  s.set.place_ms, s.coverage_ms, s.open_ms, s.far_ms, static_cast<unsigned long long>(nodes[0]),
                  static_cast<unsigned long long>(nodes[1]), static_cast<unsigned long long>(nodes[2]),
                  static_cast<unsigned long long>(inst[0]), static_cast<unsigned long long>(inst[1]),
                  static_cast<unsigned long long>(inst[2]), static_cast<unsigned long long>(tris[0]),
                  static_cast<unsigned long long>(tris[1]), static_cast<unsigned long long>(tris[2]), static_mb, video_mb,
                  static_cast<unsigned long long>(s.small_made));
    godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: ", buf);
    godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: ", to_godot(terrain::crag_status_text(s.set, s.far_tiles)));
    godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: ", to_godot(terrain::crag_coverage_text(s.coverage)));
}

}  // namespace unmapped
