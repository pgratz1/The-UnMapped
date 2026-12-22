// The ground cover tier of the preview (spec V3D-08 5): cover cells of
// 32 m around the camera, filled by worker tasks with cover_candidates and
// cover_buffer (plain C++, no Godot call), drawn per cell and kind by two
// MultiMeshInstance3D (LOD 0 within 24 m, LOD 1 beyond) under the node
// GroundCover, with a shader that fades each instance out (a screen-space
// dither, as the trees' LOD crossfade) over its own quarter of the ring from
// COVER_FULL to COVER_END (5.3; it shrank them before headset feedback 1).
//
// Threads: as the near tier (terrain_preview_near.cpp). A task reads only
// its CoverSlot, the CoverInputs (which point into TerrainScene's buffers)
// and the tints; it writes only its slot. cover_close() waits for every
// task before the scene's buffers change or the scene exits.

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>

#include <godot_cpp/classes/geometry_instance3d.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/worker_thread_pool.hpp>
#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/species.hpp"
#include "terrain/terrain_preview.hpp"
#include "terrain/wind.hpp"

namespace unmapped {

namespace {

// r16: c6's cards each take a height of 1 +- COVER_CARD_VARY / 2 and are mirrored or not.
constexpr float COVER_CARD_VARY = 0.4f;

std::uint64_t now_usec() { return godot::Time::get_singleton()->get_ticks_usec(); }

// 5.3. The instance origin is MODEL_MATRIX[3] (the multimesh's own node is
// at the origin); a shrunk instance is degenerate and draws no fragment.
// As tuned (V3D-08 tuning round): the normal is the authored one on both
// faces (a cull-disabled back face is otherwise lit from below) bent
// towards straight up, all the way for grass, ferns and litter, so tufts
// take the ground's light and show no dark faces; grass darkens towards its
// base (base_dark at the root, full colour from 70 % of the height up), so
// it blends into the ground; each instance stretches its height by up to
// +-stretch and leans by up to `lean` of its height, from two hashes of its
// custom data, and its colour carries a small yellow-green jitter.
constexpr const char* COVER_SHADER_HEAD = R"(shader_type spatial;
render_mode cull_disabled, depth_draw_opaque;
)";
constexpr const char* COVER_SHADER = R"(uniform sampler2D albedo_tex : source_color, filter_linear_mipmap_anisotropic, repeat_disable;
uniform float cover_full = 48.0;
uniform float cover_end = 80.0;
uniform float cover_height = 0.6;
uniform float up_bend = 1.0;
uniform float base_dark = 1.0;
uniform float luma_cap = 0.0;
uniform float lean = 0.0;
uniform float stretch = 0.0;
uniform vec2 atlas_grid = vec2(1.0, 1.0);
uniform float cell_gain[8];
uniform float card_vary = 0.0;
uniform sampler2D normal_tex : hint_normal, filter_linear_mipmap_anisotropic, repeat_disable;
varying vec3 tint;
varying float hfrac;
varying flat vec2 atlas_offset;
varying flat float cover_fade;
varying flat float cover_shift;
varying flat float card_flip;
void vertex() {
	// r16 (Paul's run of 2026-12-18: a meadow herb mirrored across an axis):
	// c6's three cards (a star at 60 degrees) show one atlas cell, so from
	// most sides two of them read as mirror images of each other. With
	// card_vary each card (its index from its direction in the model) is
	// mirrored or not and takes its own height, by a hash of the instance.
	card_flip = 0.0;
	if (card_vary > 0.0) {
		float ck = mod(floor(atan(VERTEX.z, VERTEX.x) / 1.0471976 + 0.5), 3.0);
		float ch = fract(INSTANCE_CUSTOM.y * (17.3 + 5.1 * ck) + INSTANCE_CUSTOM.x * (3.7 + 2.3 * ck) + 0.37 * ck);
		card_flip = ch > 0.5 ? 1.0 : 0.0;
		VERTEX.y *= 1.0 + card_vary * (fract(ch * 7.7) - 0.5);
	}
	vec3 o = MODEL_MATRIX[3].xyz;
	float d = distance(o, CAMERA_POSITION_WORLD);
	float keep = clamp((cover_end - d) / (cover_end - cover_full), 0.0, 1.0);
	// Headset feedback 1: an instance fades in (dithered, no blending)
	// over a quarter of the ring instead of growing into place.
	cover_fade = clamp((1.25 * keep - INSTANCE_CUSTOM.x) * 4.0, 0.0, 1.0);  // full at keep 1, gone at 0
	float s = cover_fade > 0.0 ? 1.0 : 0.0;
	float h2 = fract(INSTANCE_CUSTOM.x * 7.31 + INSTANCE_CUSTOM.y * 3.17);
	float h3 = fract(INSTANCE_CUSTOM.y * 13.7 + INSTANCE_CUSTOM.x * 5.3);
	hfrac = clamp(VERTEX.y / cover_height, 0.0, 1.0);
	VERTEX.y *= 1.0 + stretch * (2.0 * h2 - 1.0);
	float a = 6.2831853 * h3;
	VERTEX.xz += vec2(cos(a), sin(a)) * (lean * h2 * VERTEX.y);
SWAY_BLOCK	VERTEX *= s;
	float j = h3 - 0.5;
	tint = COLOR.rgb * vec3(1.0 + 0.14 * j, 1.0, 1.0 - 0.14 * j);
	float cell = floor(INSTANCE_CUSTOM.z * 8.0 + 0.5);
	atlas_offset = vec2(mod(cell, atlas_grid.x) / atlas_grid.x, floor(cell / atlas_grid.x) / atlas_grid.y);
	tint *= cell_gain[clamp(int(cell), 0, 7)];
	cover_shift = fract(INSTANCE_CUSTOM.y * 41.7);
	LOD_VERTEX
}
void fragment() {
	LOD_FRAGMENT
	if (cover_fade < 1.0) {
		float ct = fract(52.9829189 * fract(dot(FRAGCOORD.xy + vec2(17.0, 5.0), vec2(0.06711056, 0.00583715))) + cover_shift);
		if (ct >= cover_fade) {
			discard;
		}
	}
#ifdef STONE
	// Headset feedback 5 (T): a stone is a closed boulder mesh, opaque, lit
	// by its own normals and the boulder's normal map.
	ALBEDO = texture(albedo_tex, UV).rgb * tint;
	NORMAL_MAP = texture(normal_tex, UV).rgb;
	ROUGHNESS = 0.9;
	SPECULAR = 0.3;
#else
	vec2 cuv = UV;
	if (card_flip > 0.5) {
		cuv.x = 1.0 / atlas_grid.x - cuv.x;  // the card's cell mirrored (c6's cards span one cell)
	}
	vec4 a = texture(albedo_tex, cuv + atlas_offset);
	// V3D-14 r10 (6.16): a texel far above its atlas's mean is held to
	// luma_cap (the tint maps the mean onto the ground; c7's pale seed heads
	// glowed at 3 to 4 times the ground). 0: no cap.
	if (luma_cap > 0.0) {
		float al = dot(a.rgb, vec3(0.2126, 0.7152, 0.0722));
		if (al > luma_cap) {
			a.rgb *= luma_cap / al;
		}
	}
	ALBEDO = a.rgb * tint * mix(base_dark, 1.0, smoothstep(0.0, 0.7, hfrac));
	ALPHA = a.a;
	ALPHA_SCISSOR_THRESHOLD = 0.5;
	vec3 n = FRONT_FACING ? NORMAL : -NORMAL;
	NORMAL = normalize(mix(n, (VIEW_MATRIX * vec4(0.0, 1.0, 0.0, 0.0)).xyz, up_bend));
	ROUGHNESS = 0.92;
	SPECULAR = 0.2;
#endif
}
)";

}  // namespace

// V3D-14 7.3 (r11): the cover shader, with the sway block after the lean
// (sway) or without it (stones, --look-v3d13 wind).
std::string cover_shader_code(bool sway) {
    std::string code = std::string(COVER_SHADER_HEAD) + lod_fade_glsl(Part::declarations) + (sway ? terrain::sway_glsl_declarations(terrain::SwayTarget::cover) : std::string()) + COVER_SHADER;
    code.replace(code.find("LOD_VERTEX"), 10, lod_fade_glsl(Part::vertex));
    code.replace(code.find("LOD_FRAGMENT"), 12, lod_fade_glsl(Part::fragment));
    code.replace(code.find("SWAY_BLOCK"), 10, sway ? terrain::sway_glsl_block(terrain::SwayTarget::cover) : std::string());
    return code;
}

namespace {

// Per kind: up_bend, base_dark, lean, stretch (c0 grass, c1 dry grass, c2
// fern, c3 litter, c4 twigs, c5 stones; V3D-09 c6 meadow herbs, c7 tall
// grass; the fern pass c8 bracken, c9 ferns, c10 reeds, c11 silver grass).
constexpr std::array<std::array<float, 4>, terrain::COVER_KIND_COUNT_V9> COVER_LOOK = {{
    {1.0f, 0.75f, 0.35f, 0.35f},
    {1.0f, 0.75f, 0.35f, 0.35f},
    {1.0f, 0.7f, 0.1f, 0.25f},
    {1.0f, 1.0f, 0.0f, 0.0f},
    {0.3f, 1.0f, 0.0f, 0.0f},
    {0.0f, 1.0f, 0.0f, 0.0f},
    {0.8f, 0.85f, 0.15f, 0.25f},
    {1.0f, 0.75f, 0.35f, 0.3f},
    {1.0f, 0.8f, 0.05f, 0.15f},
    {1.0f, 0.8f, 0.05f, 0.15f},
    {0.8f, 0.8f, 0.12f, 0.15f},
    {0.9f, 0.75f, 0.15f, 0.2f},
}};

void compute_cover(CoverSlot& s) {
    const auto t0 = std::chrono::steady_clock::now();
    const int i = s.cell % s.m;
    const int j = s.cell / s.m;
    if (s.v9) {
        // V3D-09 3.4 and 7.4: kinds c0 to c7 with atlas cells and corruption.
        const auto list = terrain::cover_candidates_v9(*s.inputs, i, j, s.cover9);
        for (std::size_t k = 0; k < list.size(); ++k) {
            s.counts[k] = static_cast<std::uint32_t>(list[k].size());
            s.buffers[k] = terrain::cover_buffer(list[k], (*s.tints)[k]);
        }
        // Engineer's aid (V3D-14 r10): UNMAPPED_COVER_COUNT=1 prints the reeds
        // (c10) and tall grass (c7, the sedges' kind) of every cover cell built.
        static const bool count_log = std::getenv("UNMAPPED_COVER_COUNT") != nullptr;
        if (count_log && list.size() > 10) {
            godot::UtilityFunctions::print("COVERCOUNT ", i, " ", j, " reeds ", static_cast<int64_t>(list[10].size()), " tall ",
                                           static_cast<int64_t>(list[7].size()));
        }
    } else {
        const auto list = terrain::cover_candidates(*s.inputs, i, j);
        for (std::size_t k = 0; k < list.size(); ++k) {
            s.counts[k] = static_cast<std::uint32_t>(list[k].size());
            s.buffers[k] = terrain::cover_buffer(list[k], (*s.tints)[k]);
        }
    }
    const auto t1 = std::chrono::steady_clock::now();
    s.usec = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count());
}

}  // namespace

void TerrainPreview::cover_open() {
    ++cover_generation_;
    const bool want = ground_cover_opt_ && look8_.cover && scene_.tiers && scene_.layout && terrain_ != nullptr &&
                      !scene_.ground.type.empty() && models_.ok;
    if (!want) {
        return;
    }
    bool any = false;
    for (int c = 0; c < terrain::COVER_KIND_COUNT; ++c) {
        any = any || !models_.cover_lods[static_cast<std::size_t>(c)].empty();
    }
    // V3D-09 3.4: c6 and c7, the atlas cells, the corruption grid.
    cover_v9_ = look9_.cover;
    cover9_ = terrain::CoverV9{};
    for (int c = 0; c < terrain::COVER_KIND_COUNT_V9; ++c) {
        if (const terrain::ModelAsset* a = models_.manifest.cover_asset(c); a != nullptr) {
            cover9_.cells[static_cast<std::size_t>(c)] = a->cells;
        }
    }
    if (scene_.corruption) {
        cover9_.corruption = scene_.corruption_grid.c;
    }
    if (!any) {
        return;
    }
    cover_root_ = memnew(godot::Node3D);
    cover_root_->set_name("GroundCover");
    cover_root_->set_visible(cover_visible_);
    add_child(cover_root_);
    cover_inputs_ = terrain::CoverInputs{};
    cover_inputs_.layout = &*scene_.layout;
    cover_inputs_.elevation = scene_.elevation;
    cover_inputs_.water = scene_.water;
    cover_inputs_.water_depth = scene_.water_depth;
    cover_inputs_.cells = &scene_.ground;
    cover_inputs_.field = &scene_.field;
    cover_inputs_.control = scene_.control;
    if (scene_.detail_spacing != 0 && (control_image_.is_valid() || !cover_control_.is_empty())) {
        if (control_image_.is_valid()) {
            cover_control_ = control_image_->get_data();
        }
        const auto v = static_cast<std::size_t>(scene_.field.layout.n);
        if (static_cast<std::size_t>(cover_control_.size()) == v * v * sizeof(std::uint32_t)) {
            cover_inputs_.control = std::span<const std::uint32_t>(reinterpret_cast<const std::uint32_t*>(cover_control_.ptr()), v * v);
        }
    }
    cover_inputs_.plan = scene_.plan.get();
    cover_inputs_.seed = scene_.seed;
    cover_inputs_.density_pm = cover_density_;
    // V3D-10 reduction round 2: reeds on open wet ground only.
    cover_inputs_.reeds_open = !look_v3d09_ && !look_v3d09_reeds_;
    cover_inputs_.trees = scene_.vegetation && veg_inputs_.layout != nullptr ? &veg_inputs_ : nullptr;
    cover_inputs_.rocks = rock_exclusion_.on() ? &rock_exclusion_ : nullptr;  // headset feedback 3 (N)
    cover_inputs_.water_filter = water_new_ ? &water_filter_ : nullptr;  // V3D-12 4.3
    cover_inputs_.river_cells = water_new_ && scene_.detail_spacing != 0;
    cover_inputs_.bog = bog_plants_ && water_new_ && !look_v3d09_;  // V3D-14 6.12
    // Engineer's aid (V3D-14 r10): UNMAPPED_BOG_R9=1 builds the shore reeds as r9 did.
    cover_inputs_.bog_r9 = !godot::OS::get_singleton()->get_environment("UNMAPPED_BOG_R9").is_empty();
    cover_inputs_.rock_look = look_.rock;  // headset feedback 5 (T): a stone's rock patch, as the boulders'
    const float full = static_cast<float>(cover_radius_ * static_cast<double>(terrain::COVER_FULL) / terrain::COVER_RADIUS_DEFAULT);
    const float end = static_cast<float>(cover_radius_ * static_cast<double>(terrain::COVER_END) / terrain::COVER_RADIUS_DEFAULT);
    godot::Ref<godot::Shader> shader;
    shader.instantiate();
    // Second tuning round: the models' LOD dither block is part of the
    // shader (unmapped_camera), but cover switches LOD 0 to 1 at 24 m by
    // node as before (below LOD_DITHER_MIN; its instances scale in and out).
    // V3D-14 7.3 (r11): the sway block after the lean (cover_shader_code);
    // stones never sway.
    const std::string code = cover_shader_code(wind_built());
    shader->set_code(godot::String::utf8(code.c_str(), static_cast<int64_t>(code.size())));
    // Headset feedback 5 (T): stones drawn with a boulder model get the
    // STONE variant (culled back faces, normal map).
    godot::Ref<godot::Shader> stone_shader;
    if (models_.stone_slot >= 0) {
        std::string sc = cover_shader_code(false);
        sc.replace(0, std::string(COVER_SHADER_HEAD).size(), "shader_type spatial;\nrender_mode cull_back, depth_draw_opaque;\n#define STONE\n");
        stone_shader.instantiate();
        stone_shader->set_code(godot::String::utf8(sc.c_str(), static_cast<int64_t>(sc.size())));
    }
    for (int c = 0; c < (cover_v9_ ? terrain::COVER_KIND_COUNT_V9 : terrain::COVER_KIND_COUNT); ++c) {
        godot::Ref<godot::ShaderMaterial> m;
        m.instantiate();
        m->set_shader(c == 5 && stone_shader.is_valid() ? stone_shader : shader);
        m->set_shader_parameter("albedo_tex", models_.cover_albedo[static_cast<std::size_t>(c)]);
        if (c == 5 && stone_shader.is_valid()) {
            m->set_shader_parameter("normal_tex", models_.cover_normal[5]);
        }
        m->set_shader_parameter("cover_full", full);
        m->set_shader_parameter("cover_end", end);
        const auto& look = COVER_LOOK[static_cast<std::size_t>(c)];
        m->set_shader_parameter("cover_height", terrain::COVER_TARGET_M_V9[static_cast<std::size_t>(c)]);
        if (const int cells = cover9_.cells[static_cast<std::size_t>(c)]; cells > 1) {
            // The cards cover atlas cell 0: c6 4 x 2 cells of 512; the fern
            // pass's atlases (prep_scan_cover.py) 2 x 1 for two cells, 2 x 2
            // for three or four.
            const godot::Vector2 grid = c == 6 ? godot::Vector2(4.0f, 2.0f) : cells <= 2 ? godot::Vector2(2.0f, 1.0f) : cells <= 4 ? godot::Vector2(2.0f, 2.0f) : godot::Vector2(4.0f, 2.0f);
            m->set_shader_parameter("atlas_grid", grid);
        }
        godot::PackedFloat32Array gains;
        gains.resize(8);
        for (int k = 0; k < 8; ++k) {
            gains.set(k, c == 6 ? static_cast<double>(c6_cell_gain_[static_cast<std::size_t>(k)]) : 1.0);
        }
        m->set_shader_parameter("cell_gain", gains);
        m->set_shader_parameter("card_vary", c == 6 ? COVER_CARD_VARY : 0.0f);  // r16: c6's mirrored cards
        m->set_shader_parameter("up_bend", look[0]);
        m->set_shader_parameter("base_dark", look[1]);
        m->set_shader_parameter("lean", look[2]);
        m->set_shader_parameter("stretch", look[3]);
        static_assert(terrain::COVER_LUMA_CAP.size() == static_cast<std::size_t>(terrain::COVER_KIND_COUNT_V9));
        m->set_shader_parameter("luma_cap", static_cast<float>(terrain::cover_luma_cap(c, models_.cover_mean[static_cast<std::size_t>(c)])));  // r10 (6.16)
        if (wind_built() && !(c == 5 && stone_shader.is_valid())) {
            // V3D-14 7.2 (r11): the kind's sway; its reach is min(D, cover end) in the shader.
            const terrain::SwayLook sl = terrain::sway_look(terrain::cover_sway_class(c), false);
            m->set_shader_parameter("sway_amp", static_cast<float>(sl.amp));
            m->set_shader_parameter("sway_h0", static_cast<float>(sl.h0));
            m->set_shader_parameter("sway_freq", static_cast<float>(sl.freq));
            m->set_shader_parameter("sway_height", terrain::COVER_TARGET_M_V9[static_cast<std::size_t>(c)]);
        }
        // r11 (V3D-12 headset feedback 7, item 3): cover switches LOD per
        // instance, at its own distance (the models' dither block), not by
        // node: a node's range is measured to its 32 m cell's centre, so
        // with the switch at 8 m (vr) every plant of a cell flipped at once,
        // the nearest ones too, back and forth with the head. Over a wide
        // dither band (COVER_LOD_SOFT) the two LODs cross-fade.
        const float sw = static_cast<float>(cover_radius_ * static_cast<double>(terrain::COVER_LOD1_FROM) / terrain::COVER_RADIUS_DEFAULT);
        m->set_shader_parameter("lod_soft", terrain::COVER_LOD_SOFT);
        godot::Ref<godot::ShaderMaterial> far = m->duplicate();
        m->set_shader_parameter("lod_out", sw);
        far->set_shader_parameter("lod_in", sw);
        cover_materials_[static_cast<std::size_t>(c)] = m;
        cover_materials_far_[static_cast<std::size_t>(c)] = far;
    }
    cover_held_ = {};
    cover_ = std::make_unique<terrain::NearCells>(terrain::build_cover_grid(*scene_.layout, scene_.field),
                                                  terrain::cover_params(cover_radius_, quality_ == terrain::Quality::vr && !look_v3d09_ ? terrain::COVER_LEAD_VR : 0.0));
}

void TerrainPreview::cover_close() {
    godot::WorkerThreadPool* pool = godot::WorkerThreadPool::get_singleton();
    for (CoverSlot& slot : cover_slots_) {
        if (slot.busy) {
            pool->wait_for_task_completion(slot.task);
            slot = CoverSlot{};
        }
    }
    cover_results_.clear();
    node_ops_flush(1);
    cover_nodes_.clear();
    cover_inputs_ = terrain::CoverInputs{};
    cover_control_ = godot::PackedByteArray();
    if (cover_root_ != nullptr) {
        if (!exiting_ && cover_root_->get_parent() == this) {
            remove_child(cover_root_);
            cover_root_->queue_free();
        }
        cover_root_ = nullptr;
    }
    cover_.reset();
}

void TerrainPreview::compute_cover_slot(int slot) { compute_cover(cover_slots_[static_cast<std::size_t>(slot)]); }

void TerrainPreview::finish_cover_slot(CoverSlot& slot) {
    const int q = slot.cell;
    if (slot.generation == cover_generation_ && cover_ != nullptr) {
        CoverResult result;
        std::uint64_t n = 0;
        for (std::size_t k = 0; k < result.buffers.size(); ++k) {
            result.buffers[k] = std::move(slot.buffers[k]);
            result.counts[k] = slot.counts[k];
            n += slot.counts[k];
        }
        cover_results_[q] = std::move(result);
        cover_->computed(q, n);
        cover_usec_sum_ += slot.usec;
        cover_usec_max_ = std::max(cover_usec_max_, slot.usec);
        ++cover_cells_done_;
    }
    slot = CoverSlot{};
}

void TerrainPreview::cover_frame() {
    if (!cover_) {
        return;
    }
    godot::WorkerThreadPool* pool = godot::WorkerThreadPool::get_singleton();
    for (CoverSlot& slot : cover_slots_) {
        if (slot.busy && pool->is_task_completed(slot.task)) {
            pool->wait_for_task_completion(slot.task);
            finish_cover_slot(slot);
        }
    }
    terrain::NearViewer viewer;
    viewer.x = static_cast<double>(fly_.x);
    viewer.y = static_cast<double>(fly_.y);
    viewer.z = static_cast<double>(fly_.z);
    viewer.heading_deg = static_cast<double>(fly_.heading_deg);
    cover_->update(viewer);
    for (const int q : cover_->take_released()) {
        cover_results_.erase(q);
    }
    const std::uint64_t td = now_usec();
    bool dropped = false;
    for (const int q : cover_->take_drops()) {
        cover_free_nodes(q);
        dropped = true;
    }
    if (dropped) {
        perf_diag_cur_.cover_drop += static_cast<std::uint32_t>(now_usec() - td);
    }
    const std::uint64_t t0 = now_usec();
    bool attached = false;
    for (const int q : cover_->take_attach()) {
        const auto it = cover_results_.find(q);
        if (it != cover_results_.end()) {
            cover_attach(q, it->second);
            cover_results_.erase(it);
            attached = true;
            ++perf_diag_cur_.cells_attached;  // V3D-16 5.4
        }
    }
    if (attached) {
        cover_attach_max_ = std::max(cover_attach_max_, now_usec() - t0);
        perf_diag_cur_.cover_attach += static_cast<std::uint32_t>(now_usec() - t0);
    }
    for (const int q : cover_->start_computing()) {
        CoverSlot fill;
        fill.busy = true;
        fill.cell = q;
        fill.generation = cover_generation_;
        fill.inputs = &cover_inputs_;
        fill.tints = &cover_tints_;
        fill.m = cover_->grid().m;
        fill.v9 = cover_v9_;
        fill.cover9 = cover9_;
        if (veg_threads_ == 0) {
            compute_cover(fill);
            finish_cover_slot(fill);
            continue;
        }
        std::size_t index = 0;
        while (index < cover_slots_.size() && cover_slots_[index].busy) {
            ++index;
        }
        if (index == cover_slots_.size()) {
            continue;
        }
        cover_slots_[index] = std::move(fill);
        cover_slots_[index].task = pool->add_task(
            callable_mp(this, &TerrainPreview::compute_cover_slot).bind(static_cast<int>(index)), false, "ground cover");
    }
}

std::array<float, 3> TerrainPreview::cover_node_ranges(int q) const {
    // LOD 0's end, LOD 1's begin and the cover's end of cell q's nodes.
    const terrain::NearBox& box = cover_->grid().boxes[static_cast<std::size_t>(q)];
    const float end = static_cast<float>(cover_radius_ * static_cast<double>(terrain::COVER_END) / terrain::COVER_RADIUS_DEFAULT) + 16.0f;
    const float lod1 = static_cast<float>(cover_radius_ * static_cast<double>(terrain::COVER_LOD1_FROM) / terrain::COVER_RADIUS_DEFAULT) *
                       (lod_scale_pm_ != 1000 ? lod_scale() : 1.0f);  // V3D-10 --lod-scale
    // r11 (V3D-12 feedback 7, item 3): the shaders switch per instance; the
    // nodes' ranges overlap by the instances' spread and band plus half the
    // cell's diagonal (the node's range is to the cell's centre).
    const float half_diag = 0.5f * std::hypot(static_cast<float>(box.x1 - box.x0), static_cast<float>(box.z1 - box.z0));
    const float lod0_end = lod1 * (1.0f + 0.5f * terrain::LOD_SPREAD) * (1.0f + terrain::COVER_LOD_SOFT) + half_diag;
    const float lod1_begin = std::max(0.0f, lod1 * (1.0f - 0.5f * terrain::LOD_SPREAD) * (1.0f - terrain::COVER_LOD_SOFT) - half_diag);
    return {lod0_end, lod1_begin, end};
}

void TerrainPreview::cover_rerange() {
    // V3D-16 r13: the LOD scale changed while running (--vr-lean): the live
    // cover nodes' ranges again (c<q>k<kind>l<lod>); nodes still queued take
    // theirs when they are made.
    if (!cover_) {
        return;
    }
    for (auto& [q, nodes] : cover_nodes_) {
        const std::array<float, 3> r = cover_node_ranges(q);
        for (godot::MultiMeshInstance3D* node : nodes) {
            if (godot::String(node->get_name()).ends_with("l0")) {
                if (node->get_visibility_range_end() != r[0]) {
                    node->set_visibility_range_end(r[0]);
                }
            } else if (node->get_visibility_range_begin() != r[1]) {
                node->set_visibility_range_begin(r[1]);
            }
        }
    }
}

void TerrainPreview::cover_attach(int q, CoverResult& result) {
    const terrain::NearBox& box = cover_->grid().boxes[static_cast<std::size_t>(q)];
    const godot::AABB aabb(godot::Vector3(static_cast<float>(box.x0), static_cast<float>(box.bot), static_cast<float>(box.z0)),
                           godot::Vector3(static_cast<float>(box.x1 - box.x0), static_cast<float>(box.top - box.bot),
                                          static_cast<float>(box.z1 - box.z0)));
    std::vector<godot::MultiMeshInstance3D*>& nodes = cover_nodes_[q];
    for (int kind = 0; kind < terrain::COVER_KIND_COUNT_V9; ++kind) {
        const auto k = static_cast<std::size_t>(kind);
        const std::uint32_t n = result.counts[k];
        if (n == 0 || models_.cover_lods[k].empty()) {
            continue;
        }
        godot::PackedFloat32Array buffer;
        buffer.resize(static_cast<int64_t>(result.buffers[k].size()));
        std::memcpy(buffer.ptrw(), result.buffers[k].data(), result.buffers[k].size() * sizeof(float));
        for (int lod = 0; lod < 2; ++lod) {
            const auto& lods = models_.cover_lods[k];
            // r11 (item 3): the tall bank plants and the light card kinds
            // keep their LOD 0 at both: their LOD 1 (two cards, or the tall
            // grass decimated to 21 triangles) did not look like LOD 0.
            const bool same = terrain::cover_keeps_lod0(kind);
            const godot::Ref<godot::ArrayMesh> mesh = lods[same ? 0 : std::min<std::size_t>(static_cast<std::size_t>(lod), lods.size() - 1)];
            const godot::String name = "c" + godot::String::num_int64(q) + "k" + godot::String::num_int64(kind) + "l" + godot::String::num_int64(lod);
            const godot::Ref<godot::Material> mat = lod == 0 ? cover_materials_[k] : cover_materials_far_[k];
            // V3D-10 reduction round 1: made under node_ops_frame's budget.
            std::vector<godot::MultiMeshInstance3D*>* out = &nodes;
            node_ops_.push_back(NodeOp{1, q, [this, out, q, k, n, lod, mesh, mat, buffer, name, aabb]() {
                const std::uint64_t m0 = now_usec();
                // The ranges by the LOD scale in force when the node is made (V3D-16 r13).
                const std::array<float, 3> ranges = cover_node_ranges(q);
                const float begin = lod == 0 ? 0.0f : ranges[1];
                const float stop = lod == 0 ? ranges[0] : ranges[2];
                if (lod == 0) {
                    cover_held_[k] += n;
                }
                godot::Ref<godot::MultiMesh> mm;
                mm.instantiate();
                mm->set_transform_format(godot::MultiMesh::TRANSFORM_3D);
                mm->set_use_colors(true);
                mm->set_use_custom_data(true);
                mm->set_mesh(mesh);
                mm->set_instance_count(static_cast<int32_t>(n));
                mm->set_custom_aabb(aabb);  // first: set_buffer then skips the AABB from every instance
                mm->set_buffer(buffer);
                const std::uint64_t m1 = now_usec();
                godot::MultiMeshInstance3D* node = memnew(godot::MultiMeshInstance3D);
                node->set_name(name);
                node->set_multimesh(mm);
                node->set_material_override(mat);
                node->set_cast_shadows_setting(godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
                node->set_custom_aabb(aabb);
                node->set_visibility_range_begin(begin);
                node->set_visibility_range_end(stop);
                node->set_visibility_range_fade_mode(godot::GeometryInstance3D::VISIBILITY_RANGE_FADE_DISABLED);
                node->set_layer_mask(1);
                if (cost_hidden_ != 0) {
                    cost_hide_node(node, terrain::CostRoot::cover);  // V3D-16 5.3
                }
                cover_root_->add_child(node);
                out->push_back(node);
                ++perf_diag_cur_.added;
                perf_diag_cur_.mm += static_cast<std::uint32_t>(m1 - m0);
                perf_diag_cur_.node += static_cast<std::uint32_t>(now_usec() - m1);
            }});
        }
    }
}

void TerrainPreview::cover_free_nodes(int q) {
    node_ops_cancel(1, q);
    const auto it = cover_nodes_.find(q);
    if (it == cover_nodes_.end()) {
        return;
    }
    for (godot::MultiMeshInstance3D* node : it->second) {
        const godot::Ref<godot::MultiMesh> mm = node->get_multimesh();
        if (mm.is_valid()) {
            const std::string name = std::string(godot::String(node->get_name()).utf8().get_data());
            const auto kpos = name.find('k');
            const auto lpos = name.find('l');
            if (kpos != std::string::npos && lpos != std::string::npos && name.substr(lpos + 1) == "0") {
                const int kind = std::stoi(name.substr(kpos + 1, lpos - kpos - 1));
                if (kind >= 0 && kind < terrain::COVER_KIND_COUNT_V9) {
                    const auto n = static_cast<std::uint64_t>(mm->get_instance_count());
                    cover_held_[static_cast<std::size_t>(kind)] -= std::min(cover_held_[static_cast<std::size_t>(kind)], n);
                }
            }
        }
        cover_root_->remove_child(node);
        free_ops_.push_back(node);
    }
    cover_nodes_.erase(it);
}

bool TerrainPreview::toggle_cover() {
    if (cover_root_ == nullptr) {
        return false;
    }
    cover_visible_ = !cover_visible_;
    cover_root_->set_visible(cover_visible_);
    return true;
}

std::string TerrainPreview::cover_bench_line() const {
    if (!cover_) {
        return {};
    }
    const terrain::NearCounts k = cover_->counts();
    std::uint64_t held = 0;
    std::string per;
    for (std::size_t c = 0; c < cover_held_.size(); ++c) {
        held += cover_held_[c];
        per += (c == 0 ? "" : ", ") + std::to_string(cover_held_[c]);
    }
    // Drawn: instances in filled cells within the drawing range.
    std::uint64_t drawn = 0;
    const double end = cover_radius_ * static_cast<double>(terrain::COVER_END) / terrain::COVER_RADIUS_DEFAULT + 16.0;
    for (const int q : cover_->active()) {
        if (cover_->state(q) == terrain::NearState::filled && cover_->distance(q) <= end) {
            drawn += cover_->instances(q);
        }
    }
    const std::uint64_t mean = cover_cells_done_ > 0 ? cover_usec_sum_ / cover_cells_done_ : 0;
    return "cover: cells " + std::to_string(k.filled) + ", instances held " + std::to_string(held) + ", drawn " + std::to_string(drawn) +
           ", per kind " + per + "; compute mean " + std::to_string(mean) + " us, max " + std::to_string(cover_usec_max_) +
           " us; attach max " + std::to_string(cover_attach_max_) + " us; late " + std::to_string(k.late);
}

}  // namespace unmapped
