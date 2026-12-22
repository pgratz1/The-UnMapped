// V3D-16 part 0, measurement and attribution (spec docs/specs/v3d-16-frame-cost.md
// section 5): --hide and --attribute (5.3), the main thread's spans (5.4),
// the flat tour run --tour-run (5.5) and --debug-draw overdraw. The rules,
// plans, poses and lines are plain C++ in frame_cost.hpp; this file reads
// and sets the engine. Nothing here runs unless its option is given.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <unordered_map>
#include <string>

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/environment.hpp>
#include <godot_cpp/classes/fog_volume.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/rendering_device.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/visual_instance3d.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/classes/world_environment.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/terrain_preview.hpp"

namespace unmapped {

namespace {

godot::String to_godot(const std::string& text) { return godot::String::utf8(text.c_str(), static_cast<int64_t>(text.size())); }

std::string to_utf8(const godot::String& text) {
    const godot::CharString utf8 = text.utf8();
    return {utf8.get_data(), static_cast<std::size_t>(utf8.length())};
}

std::uint64_t now_usec() { return godot::Time::get_singleton()->get_ticks_usec(); }

bool headless() { return godot::DisplayServer::get_singleton()->get_name() == "headless"; }

std::uint64_t ms_to_us(double ms) { return ms > 0.0 ? static_cast<std::uint64_t>(std::llround(ms * 1000.0)) : 0u; }

godot::Environment* environment_of(godot::Node* preview) {
    auto* env_node = godot::Object::cast_to<godot::WorldEnvironment>(preview->get_node_or_null("WorldEnvironment"));
    if (env_node == nullptr) {
        return nullptr;
    }
    const godot::Ref<godot::Environment> env = env_node->get_environment();
    return env.is_valid() ? env.ptr() : nullptr;
}

constexpr auto CAST_OFF = godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF;
constexpr auto CAST_ONLY = godot::GeometryInstance3D::SHADOW_CASTING_SETTING_SHADOWS_ONLY;

}  // namespace

// --- 5.4 Spans ---------------------------------------------------------------------------------

TerrainPreview::CostSpan::CostSpan(TerrainPreview* s, terrain::Span sp) : self(s), span(sp) {
    if (self->spans_on_) {
        self->spans_.begin(span, now_usec());
    }
}

TerrainPreview::CostSpan::~CostSpan() {
    if (self->spans_on_) {
        self->spans_.end(span, now_usec());
    }
}

// --- 5.3 Hiding -------------------------------------------------------------------------------

bool TerrainPreview::cost_name_hides(terrain::CostRoot root, const godot::StringName& name) const {
    return cost_name_hidden_ >= 0 &&
           terrain::name_class_matches(attrib_names_[static_cast<std::size_t>(cost_name_hidden_)], root, to_utf8(godot::String(name)));
}

void TerrainPreview::cost_apply_node(godot::GeometryInstance3D* node, const terrain::CostNodeClass& k, bool name_hidden) {
    const std::uint64_t id = node->get_instance_id();
    const std::uint32_t mask = node->get_layer_mask();
    if (name_hidden || terrain::cost_node_hidden(k, cost_hidden_)) {
        if (mask != 0) {
            cost_masks_[id] = mask;
            node->set_layer_mask(0);
        }
    } else if (mask == 0) {
        const auto it = cost_masks_.find(id);
        node->set_layer_mask(it != cost_masks_.end() ? it->second : 1u);
        if (it != cost_masks_.end()) {
            cost_masks_.erase(it);
        }
    }
    const auto cast = node->get_cast_shadows_setting();
    if (terrain::cost_node_uncast(k, cost_hidden_)) {
        if (cast != CAST_OFF) {
            cost_casts_[id] = static_cast<int>(cast);
            node->set_cast_shadows_setting(CAST_OFF);
        }
    } else if (const auto it = cost_casts_.find(id); it != cost_casts_.end()) {
        node->set_cast_shadows_setting(static_cast<godot::GeometryInstance3D::ShadowCastingSetting>(it->second));
        cost_casts_.erase(it);
    }
}

void TerrainPreview::cost_hide_node(godot::GeometryInstance3D* node, terrain::CostRoot root) {
    const terrain::CostNodeClass k = terrain::cost_node_class(root, to_utf8(node->get_name()), node->get_cast_shadows_setting() == CAST_ONLY);
    cost_apply_node(node, k, cost_name_hides(root, node->get_name()));
}

void TerrainPreview::cost_sweep(godot::Node* root, terrain::CostRoot kind, bool recurse) {
    if (root == nullptr) {
        return;
    }
    const int32_t n = root->get_child_count();
    for (int32_t i = 0; i < n; ++i) {
        godot::Node* child = root->get_child(i);
        if (auto* gi = godot::Object::cast_to<godot::GeometryInstance3D>(child); gi != nullptr) {
            // A node this sweep uncast keeps its class by the setting it had.
            const auto it = cost_casts_.find(gi->get_instance_id());
            const bool shadow_only = it != cost_casts_.end() ? it->second == static_cast<int>(CAST_ONLY) : gi->get_cast_shadows_setting() == CAST_ONLY;
            cost_apply_node(gi, terrain::cost_node_class(kind, to_utf8(gi->get_name()), shadow_only), cost_name_hides(kind, gi->get_name()));
        }
        if (recurse && child->get_child_count() > 0) {
            cost_sweep(child, kind, true);
        }
    }
}

void TerrainPreview::cost_set_hidden(terrain::CostMask mask) {
    using terrain::CostClass;
    cost_hidden_ = mask;
    if (godot::OS::get_singleton()->get_environment("UNMAPPED_COST_IMPOSTORS") == "far") {
        cost_hidden_ &= ~terrain::cost_bit(CostClass::impostors);  // the near sweep keeps the class impostors
    }
    cost_sweep(near_root_, terrain::CostRoot::near, false);
    cost_hidden_ = mask;
    cost_sweep(boulders_root_, terrain::CostRoot::boulders, false);
    cost_sweep(cover_root_, terrain::CostRoot::cover, false);
    cost_sweep(inland_water_, terrain::CostRoot::water, false);
    cost_sweep(markers_root_, terrain::CostRoot::markers, true);
    for (int32_t i = 0; i < get_child_count(); ++i) {
        godot::Node* c = get_child(i);
        if (godot::String(c->get_name()).begins_with("PlacedRock")) {
            cost_sweep(c, terrain::CostRoot::crags, true);
        }
    }
    // Single nodes: the class by what they are.
    auto single = [this](godot::GeometryInstance3D* node, CostClass c) {
        if (node != nullptr) {
            terrain::CostNodeClass k;
            k.cls = c;
            cost_apply_node(node, k);
        }
    };
    single(sea_, CostClass::water);
    single(low_fog_, CostClass::lowfog);
    single(low_fog_lite_, CostClass::lowfog);
    single(precip_[0].node, CostClass::precip);
    single(precip_[1].node, CostClass::precip);
    single(motes_, CostClass::motes);
    for (godot::Node3D* v : fog_volumes_) {
        if (auto* vi = godot::Object::cast_to<godot::VisualInstance3D>(v); vi != nullptr) {
            const std::uint64_t id = vi->get_instance_id();
            if (cost_hides(CostClass::lowfog) && vi->get_layer_mask() != 0) {
                cost_masks_[id] = vi->get_layer_mask();
                vi->set_layer_mask(0);
            } else if (!cost_hides(CostClass::lowfog) && vi->get_layer_mask() == 0) {
                const auto it = cost_masks_.find(id);
                vi->set_layer_mask(it != cost_masks_.end() ? it->second : 1u);
            }
        }
    }
    // Terrain3D: its mesh by its render layers (0: neither drawn nor cast),
    // its shadow by its own switch, the far cards by the instancer's mode.
    if (terrain_ != nullptr) {
        auto prop = [this](const char* name, std::optional<std::int64_t>& saved, bool hide, std::int64_t off) {
            if (hide && !saved) {
                saved = static_cast<std::int64_t>(terrain_->get(name));
                terrain_->set(name, off);
            } else if (!hide && saved) {
                terrain_->set(name, *saved);
                saved.reset();
            }
        };
        // r5: Terrain3D's mesher copies the render layers when it is set up
        // and its update() applies only that copy, so a new value reaches
        // the clipmap's instances only when the mesher is set up again
        // (the levels' count moved away and back: the same mesh as before).
        const bool layers_was = cost_terrain_layers_.has_value();
        prop("render_layers", cost_terrain_layers_, cost_hides(CostClass::terrain), 0);
        if (layers_was != cost_terrain_layers_.has_value()) {
            const std::int64_t lods = terrain_->get("mesh_lods");
            terrain_->set("mesh_lods", lods > 1 ? lods - 1 : lods + 1);
            terrain_->set("mesh_lods", lods);
        }
        prop("cast_shadows", cost_terrain_cast_, cost_hides(CostClass::casters_terrain), 0);
        // Engineer's aid (r5): UNMAPPED_COST_IMPOSTORS=near hides only the
        // near tier's class impostors, =far only Terrain3D's far cards.
        const godot::String imp_only = godot::OS::get_singleton()->get_environment("UNMAPPED_COST_IMPOSTORS");
        prop("instancer_mode", cost_instancer_mode_, cost_hides(CostClass::impostors) && imp_only != "near", 0);
    }
    // The sky: the background as a colour, the ambient and reflected light
    // still from the sky (so the lighting is unchanged).
    if (godot::Environment* env = environment_of(this)) {
        if (cost_hides(CostClass::sky) && !cost_sky_.saved) {
            cost_sky_.saved = true;
            cost_sky_.background = static_cast<int>(env->get_background());
            cost_sky_.ambient = static_cast<int>(env->get_ambient_source());
            cost_sky_.reflection = static_cast<int>(env->get_reflection_source());
            if (env->get_ambient_source() == godot::Environment::AMBIENT_SOURCE_BG) {
                env->set_ambient_source(godot::Environment::AMBIENT_SOURCE_SKY);
            }
            if (env->get_reflection_source() == godot::Environment::REFLECTION_SOURCE_BG) {
                env->set_reflection_source(godot::Environment::REFLECTION_SOURCE_SKY);
            }
            env->set_background(godot::Environment::BG_COLOR);
        } else if (!cost_hides(CostClass::sky) && cost_sky_.saved) {
            cost_sky_.saved = false;
            env->set_background(static_cast<godot::Environment::BGMode>(cost_sky_.background));
            env->set_ambient_source(static_cast<godot::Environment::AmbientSource>(cost_sky_.ambient));
            env->set_reflection_source(static_cast<godot::Environment::ReflectionSource>(cost_sky_.reflection));
        }
    }
    apply_light();          // shadows: the light's switch (apply_light reads cost_hidden_)
    wind_globals_[0] = -1.0f;  // sway: set again (wind_set_globals reads cost_hidden_)
    wind_set_globals();
}

void TerrainPreview::cost_frame() {
    // Placed rocks follow the camera (crags_frame): while rocks or their
    // shadows are hidden, the new ones are swept every 15 frames.
    if ((cost_hidden_ & (terrain::cost_bit(terrain::CostClass::rocks) | terrain::cost_bit(terrain::CostClass::casters_rocks))) == 0) {
        return;
    }
    if (++cost_sweep_frames_ < 15) {
        return;
    }
    cost_sweep_frames_ = 0;
    for (int32_t i = 0; i < get_child_count(); ++i) {
        godot::Node* c = get_child(i);
        if (godot::String(c->get_name()).begins_with("PlacedRock")) {
            cost_sweep(c, terrain::CostRoot::crags, true);
        }
    }
}

TerrainPreview::CostCensus TerrainPreview::cost_census(terrain::CostClass c) const {
    using terrain::CostClass;
    CostCensus out;
    auto drawn = [](const godot::GeometryInstance3D* gi) { return gi->is_visible_in_tree() && gi->get_layer_mask() != 0; };
    auto instances = [](godot::GeometryInstance3D* gi) -> std::uint64_t {
        if (auto* mmi = godot::Object::cast_to<godot::MultiMeshInstance3D>(gi); mmi != nullptr) {
            const godot::Ref<godot::MultiMesh> mm = mmi->get_multimesh();
            if (mm.is_null()) {
                return 0;
            }
            const int32_t vis = mm->get_visible_instance_count();
            return static_cast<std::uint64_t>(std::max(0, vis < 0 ? mm->get_instance_count() : vis));
        }
        return 1;
    };
    const bool caster_class = c == CostClass::casters_near || c == CostClass::casters_rocks;
    std::function<void(godot::Node*, terrain::CostRoot, bool)> walk = [&](godot::Node* root, terrain::CostRoot kind, bool recurse) {
        if (root == nullptr) {
            return;
        }
        for (int32_t i = 0; i < root->get_child_count(); ++i) {
            godot::Node* child = root->get_child(i);
            if (auto* gi = godot::Object::cast_to<godot::GeometryInstance3D>(child); gi != nullptr) {
                const auto it = cost_casts_.find(gi->get_instance_id());
                const bool shadow_only = it != cost_casts_.end() ? it->second == static_cast<int>(CAST_ONLY) : gi->get_cast_shadows_setting() == CAST_ONLY;
                const terrain::CostNodeClass k = terrain::cost_node_class(kind, to_utf8(gi->get_name()), shadow_only);
                if (caster_class) {
                    // A caster class: the nodes casting (a shadow-only node: while on a layer).
                    if (k.caster && *k.caster == c && (shadow_only ? gi->get_layer_mask() != 0 : gi->get_cast_shadows_setting() != CAST_OFF)) {
                        ++out.nodes;
                        out.instances += instances(gi);
                    }
                } else if (k.cls == c && !shadow_only && drawn(gi)) {
                    ++out.nodes;
                    out.instances += instances(gi);
                    // Casting by the node's own setting (casters-* hidden leaves this count).
                    out.casting += (it != cost_casts_.end() ? it->second != static_cast<int>(CAST_OFF) : gi->get_cast_shadows_setting() != CAST_OFF) ? 1u : 0u;
                }
            }
            if (recurse && child->get_child_count() > 0) {
                walk(child, kind, true);
            }
        }
    };
    auto single = [&](godot::GeometryInstance3D* gi) {
        if (gi != nullptr && drawn(gi)) {
            ++out.nodes;
            out.instances += instances(gi);
        }
    };
    auto* self = const_cast<TerrainPreview*>(this);
    switch (c) {
        case CostClass::terrain:
        case CostClass::casters_terrain:
            if (terrain_ != nullptr) {
                const char* prop = c == CostClass::terrain ? "render_layers" : "cast_shadows";
                out.nodes = static_cast<std::int64_t>(terrain_->get(prop)) != 0 ? 1u : 0u;
            }
            break;
        case CostClass::impostors:
            walk(near_root_, terrain::CostRoot::near, false);
            if (terrain_ != nullptr && static_cast<std::int64_t>(terrain_->get("instancer_mode")) != 0) {
                ++out.nodes;  // the far cards
            }
            break;
        case CostClass::near:
        case CostClass::casters_near:
            walk(near_root_, terrain::CostRoot::near, false);
            break;
        case CostClass::rocks:
        case CostClass::casters_rocks:
            walk(boulders_root_, terrain::CostRoot::boulders, false);
            for (int32_t i = 0; i < self->get_child_count(); ++i) {
                godot::Node* ch = self->get_child(i);
                if (godot::String(ch->get_name()).begins_with("PlacedRock")) {
                    walk(ch, terrain::CostRoot::crags, true);
                }
            }
            break;
        case CostClass::cover:
        case CostClass::bog:
            walk(cover_root_, terrain::CostRoot::cover, false);
            break;
        case CostClass::water:
            single(sea_);
            walk(inland_water_, terrain::CostRoot::water, false);
            break;
        case CostClass::whitewater:
            walk(inland_water_, terrain::CostRoot::water, false);
            break;
        case CostClass::markers:
            walk(markers_root_, terrain::CostRoot::markers, true);
            break;
        case CostClass::shadows:
            out.nodes = (sun_ != nullptr && sun_->has_shadow() ? 1u : 0u) + (moon_ != nullptr && moon_->has_shadow() ? 1u : 0u);
            break;
        case CostClass::lowfog:
            single(low_fog_);
            single(low_fog_lite_);
            break;
        case CostClass::sky:
            if (godot::Environment* env = environment_of(self)) {
                out.nodes = env->get_background() == godot::Environment::BG_SKY ? 1u : 0u;
            }
            break;
        case CostClass::precip:
            single(precip_[0].node);
            single(precip_[1].node);
            break;
        case CostClass::motes:
            single(motes_);
            break;
        case CostClass::sway: {
            const godot::Variant v = godot::RenderingServer::get_singleton()->global_shader_parameter_get(WIND_STRENGTH_GLOBAL);
            out.nodes = static_cast<double>(v) > 0.0 ? 1u : 0u;
            break;
        }
    }
    return out;
}

std::string TerrainPreview::cost_census_text(const CostCensus& c) const {
    return "nodes " + std::to_string(c.nodes) + ", instances " + std::to_string(c.instances) + ", casting " + std::to_string(c.casting);
}

// --- 5.3 --attribute --------------------------------------------------------------------------

void TerrainPreview::gpu_pass_sums(std::uint64_t& opaque, std::uint64_t& transparent, std::uint64_t& shadow,
                                  std::vector<std::pair<std::string, std::uint64_t>>* stamps) const {
    opaque = transparent = shadow = 0;
    godot::RenderingDevice* rd = godot::RenderingServer::get_singleton()->get_rendering_device();
    if (rd == nullptr) {
        return;
    }
    const uint32_t n = rd->get_captured_timestamps_count();
    for (uint32_t i = 0; i + 1 < n; ++i) {
        const std::uint64_t a = rd->get_captured_timestamp_gpu_time(i);
        const std::uint64_t b = rd->get_captured_timestamp_gpu_time(i + 1);
        const std::uint64_t us = b > a ? (b - a) / 1000u : 0u;
        if (stamps != nullptr) {
            stamps->emplace_back(to_utf8(rd->get_captured_timestamp_name(i)), us);
        }
        const godot::String name = rd->get_captured_timestamp_name(i).to_lower();
        if (name.contains("shadow")) {
            shadow += us;
        } else if (name.contains("transparent") || name.contains("alpha")) {
            transparent += us;
        } else if (name.contains("opaque")) {
            opaque += us;
        }
    }
}

void TerrainPreview::attrib_start() {
    if (attrib_label_.is_empty() || !scene_.layout) {
        return;
    }
    // r6: with --attribute-ground and no --attribute-only, only the ground's parts are measured.
    attrib_classes_ = attrib_ground_given_ && !attrib_only_given_ ? std::vector<terrain::CostClass>{}
                                                                  : terrain::attribute_classes(hide_opt_, attrib_only_);
    if (!attrib_names_.empty() && !attrib_only_given_) {
        attrib_classes_.clear();  // r12: with --attribute-names and no --attribute-only, only the names
    }
    const std::size_t n_classes = attrib_classes_.size();
    const std::size_t n_slots =
        n_classes + attrib_names_.size() + attrib_ground_.size() + attrib_ground_far_.size() + (attrib_ground_equal_ ? 1u : 0u) + (attrib_sky_haze_ ? 1u : 0u) +
        (attrib_low_fog_lite_ ? 1u : 0u);
    // --perf-frames n (the checks): n frames a measure and at most n a wait.
    const int frames = perf_frames_cap_ > 0 ? perf_frames_cap_ : terrain::ATTRIB_FRAMES;
    const int wait = std::min(frames, terrain::ATTRIB_WAIT);
    attrib_plan_ = terrain::attribute_plan(static_cast<int>(n_slots), frames, terrain::ATTRIB_ROUNDS, wait);
    for (terrain::AttribStep& st : attrib_plan_) {
        if (!st.measure && static_cast<std::size_t>(st.slot) >= n_classes && wait == terrain::ATTRIB_WAIT) {
            st.frames = terrain::ATTRIB_GROUND_WAIT;  // r6: a shader change compiles in the background
        }
    }
    attrib_results_.assign(n_slots, terrain::AttribClassResult{});
    for (std::size_t i = 0; i < n_classes; ++i) {
        attrib_results_[i].cls = attrib_classes_[i];
    }
    for (std::size_t i = 0; i < attrib_names_.size(); ++i) {
        // r12: nodes by name (refused beside the ground's and the low fog's classes, so these are the last slots).
        attrib_results_[n_classes + i].cls = terrain::CostClass::near;
        attrib_results_[n_classes + i].name = "name:" + attrib_names_[i].label;
    }
    for (std::size_t i = 0; i < attrib_ground_.size(); ++i) {
        attrib_results_[n_classes + i].cls = terrain::CostClass::terrain;
        attrib_results_[n_classes + i].name = std::string("ground:") + terrain::ground_part_name(attrib_ground_[i]);
    }
    for (std::size_t i = 0; i < attrib_ground_far_.size(); ++i) {
        // r7: the far blend at a distance (its hidden steps set it, its shown steps the run's own).
        // r11: 0 is the far blend off (the class measures the default against off).
        char name[32];
        if (attrib_ground_far_[i] == 0.0f) {
            std::snprintf(name, sizeof name, "ground:far-off");
        } else {
            std::snprintf(name, sizeof name, "ground:far%g", static_cast<double>(attrib_ground_far_[i]));
        }
        attrib_results_[n_classes + attrib_ground_.size() + i].cls = terrain::CostClass::terrain;
        attrib_results_[n_classes + attrib_ground_.size() + i].name = name;
    }
    if (attrib_ground_equal_) {
        // r8: the shortcut flipped against the run's own in its hidden steps.
        const std::size_t at = n_slots - 1 - (attrib_sky_haze_ ? 1u : 0u) - (attrib_low_fog_lite_ ? 1u : 0u);
        attrib_results_[at].cls = terrain::CostClass::terrain;
        attrib_results_[at].name = "ground:equal-cells";
    }
    if (attrib_sky_haze_) {
        // r9: the sky haze's mode flipped against the run's own in its hidden steps (the last slot but r10's).
        const std::size_t at = n_slots - 1 - (attrib_low_fog_lite_ ? 1u : 0u);
        attrib_results_[at].cls = terrain::CostClass::lowfog;
        attrib_results_[at].name = sky_haze_mode_ == terrain::SkyHazeMode::pass ? "lowfog:sky-haze-sky" : "lowfog:sky-haze-pass";
    }
    if (attrib_low_fog_lite_) {
        // r10: the lite option flipped against the run's own in its hidden steps (the last slot).
        attrib_results_[n_slots - 1].cls = terrain::CostClass::lowfog;
        attrib_results_[n_slots - 1].name = low_fog_lite_opt_ == terrain::LowFogLite::off ? "lowfog:lite-on" : "lowfog:lite-off";
    }
    if ((!attrib_ground_.empty() || !attrib_ground_far_.empty() || attrib_ground_equal_) && !ground_shader_.is_valid()) {
        godot::UtilityFunctions::push_warning("TerrainPreview: --attribute-ground: the ground has no shader override; only mesh is measured");
    }
    godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
    rs->viewport_set_measure_render_time(get_viewport()->get_viewport_rid(), true);
    if (!headless()) {
        godot::DisplayServer::get_singleton()->window_set_vsync_mode(godot::DisplayServer::VSYNC_DISABLED);
        godot::Engine::get_singleton()->set_max_fps(0);
        godot::OS::get_singleton()->set_low_processor_usage_mode(false);
        rs->connect("frame_post_draw", callable_mp(this, &TerrainPreview::attrib_drawn));
    }
    attrib_phase_ = 1;
    attrib_count_ = 0;
    attrib_step_ = 0;
    attrib_t0_ = now_usec();
    godot::UtilityFunctions::print(terrain::ATTRIB_PREFIX, attrib_label_, ": ", static_cast<int64_t>(attrib_results_.size()), " classes, ",
                                   static_cast<int64_t>(terrain::ATTRIB_ROUNDS), " rounds of ",
                                   static_cast<int64_t>(perf_frames_cap_ > 0 ? perf_frames_cap_ : terrain::ATTRIB_FRAMES), " frames",
                                   headless() ? " (headless: no GPU times, counts only)" : "");
}

void TerrainPreview::attrib_process() {
    near_frame();
    markers_frame(fly_.x, fly_.y, fly_.z);
    attrib_nodes_made_ += perf_diag_cur_.added;
    attrib_nodes_freed_ += perf_diag_cur_.freed;
    perf_diag_cur_.added = 0;
    perf_diag_cur_.freed = 0;
    if (attrib_phase_ == 1) {
        ++attrib_count_;
        const bool settled = near_settled() && cover_settled() && node_ops_.empty();
        const bool late = now_usec() - attrib_t0_ > 30000000u;
        if ((settled && attrib_count_ > 3) || late) {
            // Then the warm-up of V3D-10 (120 frames) before the first step.
            attrib_phase_ = 2;
            attrib_count_ = -terrain::PERF_WARMUP_FRAMES;
            for (int k = 0; k < terrain::COST_CLASS_COUNT; ++k) {
                attrib_census_base_[static_cast<std::size_t>(k)] = cost_census(static_cast<terrain::CostClass>(k));
            }
            godot::UtilityFunctions::print(terrain::ATTRIB_PREFIX, attrib_label_, " settled", late && !settled ? " (not settled after 30 s)" : "",
                                           ": nodes made ", static_cast<int64_t>(attrib_nodes_made_), ", freed ",
                                           static_cast<int64_t>(attrib_nodes_freed_), "; hidden by --hide: ",
                                           static_cast<int64_t>(hide_opt_));
            if (!attrib_names_.empty()) {
                attrib_kinds_census();
            }
            for (int k = 0; k < terrain::COST_CLASS_COUNT; ++k) {
                godot::UtilityFunctions::print(terrain::ATTRIB_PREFIX, attrib_label_, " census at the start: class ",
                                               terrain::COST_CLASS_NAMES[static_cast<std::size_t>(k)], ": ",
                                               to_godot(cost_census_text(attrib_census_base_[static_cast<std::size_t>(k)])));
            }
        }
        return;
    }
    if (headless() && attrib_phase_ == 2) {
        attrib_sample();  // nothing is drawn: a process frame is a frame
    }
}

void TerrainPreview::attrib_kinds_census() const {
    // r12: what the roots hold by kind of node, to choose --attribute-names:
    // nodes, instances and triangles (instances x the mesh's), and of them
    // those whose visibility range holds the camera (to the box's centre, as
    // Godot measures; not culled by the view).
    struct Row {
        std::uint64_t nodes = 0, instances = 0, tris = 0, in_nodes = 0, in_instances = 0, in_tris = 0;
    };
    const godot::Vector3 eye(fly_.x, fly_.y, fly_.z);
    std::unordered_map<std::uint64_t, std::uint64_t> mesh_tris;
    auto tris_of = [&mesh_tris](const godot::Ref<godot::Mesh>& mesh) -> std::uint64_t {
        if (mesh.is_null()) {
            return 0;
        }
        const auto it = mesh_tris.find(mesh->get_instance_id());
        if (it != mesh_tris.end()) {
            return it->second;
        }
        std::uint64_t n = 0;
        if (const godot::Ref<godot::ArrayMesh> am = mesh; am.is_valid()) {
            for (int32_t sfc = 0; sfc < am->get_surface_count(); ++sfc) {
                const int32_t idx = am->surface_get_array_index_len(sfc);
                n += static_cast<std::uint64_t>(idx > 0 ? idx : am->surface_get_array_len(sfc)) / 3u;
            }
        } else {
            n = static_cast<std::uint64_t>(mesh->get_faces().size()) / 3u;
        }
        mesh_tris[mesh->get_instance_id()] = n;
        return n;
    };
    const std::array<std::pair<godot::Node*, terrain::CostRoot>, 4> roots = {{{near_root_, terrain::CostRoot::near},
                                                                             {boulders_root_, terrain::CostRoot::boulders},
                                                                             {cover_root_, terrain::CostRoot::cover},
                                                                             {inland_water_, terrain::CostRoot::water}}};
    const std::array<const char*, 4> root_names = {"near", "boulders", "cover", "water"};
    for (std::size_t r = 0; r < roots.size(); ++r) {
        godot::Node* root = roots[r].first;
        if (root == nullptr) {
            continue;
        }
        std::map<std::string, Row> rows;
        for (int32_t i = 0; i < root->get_child_count(); ++i) {
            auto* gi = godot::Object::cast_to<godot::GeometryInstance3D>(root->get_child(i));
            if (gi == nullptr || !gi->is_visible_in_tree() || gi->get_layer_mask() == 0) {
                continue;
            }
            std::uint64_t inst = 1, tris = 0;
            if (auto* mmi = godot::Object::cast_to<godot::MultiMeshInstance3D>(gi); mmi != nullptr) {
                const godot::Ref<godot::MultiMesh> mm = mmi->get_multimesh();
                if (mm.is_null()) {
                    continue;
                }
                inst = static_cast<std::uint64_t>(std::max(0, mm->get_instance_count()));
                tris = inst * tris_of(mm->get_mesh());
            } else if (auto* mi = godot::Object::cast_to<godot::MeshInstance3D>(gi); mi != nullptr) {
                tris = tris_of(mi->get_mesh());
            }
            const godot::AABB box = gi->get_global_transform().xform(gi->get_aabb());
            const float d = eye.distance_to(box.get_center());
            const float begin = gi->get_visibility_range_begin(), end = gi->get_visibility_range_end();
            const bool in_range = d >= begin - gi->get_visibility_range_begin_margin() && (end <= 0.0f || d <= end + gi->get_visibility_range_end_margin());
            Row& row = rows[terrain::name_kind_key(roots[r].second, to_utf8(godot::String(gi->get_name())))];
            ++row.nodes;
            row.instances += inst;
            row.tris += tris;
            if (in_range) {
                ++row.in_nodes;
                row.in_instances += inst;
                row.in_tris += tris;
            }
        }
        for (const auto& [key, row] : rows) {
            godot::UtilityFunctions::print(terrain::ATTRIB_PREFIX, attrib_label_, " kinds ", root_names[r], " ", to_godot(key), ": nodes ",
                                           static_cast<int64_t>(row.nodes), ", instances ", static_cast<int64_t>(row.instances), ", triangles ",
                                           static_cast<int64_t>(row.tris), "; in range: nodes ", static_cast<int64_t>(row.in_nodes),
                                           ", instances ", static_cast<int64_t>(row.in_instances), ", triangles ",
                                           static_cast<int64_t>(row.in_tris));
        }
    }
}

void TerrainPreview::attrib_drawn() {
    if (attrib_phase_ == 2) {
        attrib_sample();
    }
}

void TerrainPreview::attrib_sample() {
    if (attrib_count_ < 0) {
        ++attrib_count_;  // the warm-up
        return;
    }
    if (attrib_step_ >= attrib_plan_.size()) {
        attrib_finish();
        return;
    }
    const terrain::AttribStep& st = attrib_plan_[attrib_step_];
    const std::size_t lite_n = attrib_low_fog_lite_ ? 1u : 0u;
    const bool lite_slot = attrib_low_fog_lite_ && static_cast<std::size_t>(st.slot) + 1 == attrib_results_.size();  // r10
    const bool haze_slot = attrib_sky_haze_ && static_cast<std::size_t>(st.slot) + 1 + lite_n == attrib_results_.size();  // r9
    const bool name_slot = !attrib_names_.empty() && static_cast<std::size_t>(st.slot) >= attrib_classes_.size();  // r12
    const bool ground_slot = !name_slot && !haze_slot && !lite_slot && static_cast<std::size_t>(st.slot) >= attrib_classes_.size();
    const terrain::CostClass cls = haze_slot || lite_slot ? terrain::CostClass::lowfog
                                   : name_slot ? terrain::CostClass::near
                                   : ground_slot ? terrain::CostClass::terrain
                                                 : attrib_classes_[static_cast<std::size_t>(st.slot)];
    if (attrib_count_ == 0) {
        if (attrib_sky_haze_) {
            const terrain::SkyHazeMode flip =
                sky_haze_mode_ == terrain::SkyHazeMode::pass ? terrain::SkyHazeMode::sky : terrain::SkyHazeMode::pass;
            sky_haze_apply(haze_slot && st.hidden ? flip : sky_haze_mode_);
        }
        if (attrib_low_fog_lite_) {
            const terrain::LowFogLite flip = low_fog_lite_opt_ == terrain::LowFogLite::on ? terrain::LowFogLite::off : terrain::LowFogLite::on;
            low_fog_lite_apply(lite_slot && st.hidden ? flip : low_fog_lite_opt_);
        }
        const terrain::CostMask want =
            hide_opt_ | (st.hidden && !name_slot && !ground_slot && !haze_slot && !lite_slot ? terrain::cost_bit(cls) : 0u);
        const int want_name = st.hidden && name_slot ? st.slot - static_cast<int>(attrib_classes_.size()) : -1;
        if (want != cost_hidden_ || want_name != cost_name_hidden_) {
            cost_name_hidden_ = want_name;
            cost_set_hidden(want);
        }
        // r6: a ground part's slot turns that part off in its hidden steps.
        const std::size_t g = ground_slot ? static_cast<std::size_t>(st.slot) - attrib_classes_.size() : 0u;
        const bool equal_slot = ground_slot && g >= attrib_ground_.size() + attrib_ground_far_.size();
        const bool far_slot = ground_slot && !equal_slot && g >= attrib_ground_.size();
        cost_ground_apply(st.hidden && ground_slot && !far_slot && !equal_slot ? terrain::ground_bit(attrib_ground_[g]) : 0u,
                          st.hidden && far_slot ? attrib_ground_far_[g - attrib_ground_.size()] : -1.0f, st.hidden && equal_slot);
        attrib_frames_.clear();
    }
    if (st.measure && attrib_count_ > 0) {
        // The frame drawn since the last call (the first call of a measure
        // step is still the frame drawn under the wait's state).
        godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
        terrain::AttribFrame f;
        f.gpu_us = ms_to_us(rs->viewport_get_measured_render_time_gpu(get_viewport()->get_viewport_rid()));
        f.calls = rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME);
        f.primitives = rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_TOTAL_PRIMITIVES_IN_FRAME);
        std::vector<std::pair<std::string, std::uint64_t>> stamps;
        gpu_pass_sums(f.opaque_us, f.transparent_us, f.shadow_us, st.hidden ? nullptr : &stamps);
        attrib_passes_.add_frame(stamps);
        attrib_frames_.push_back(f);
    }
    ++attrib_count_;
    if (attrib_count_ <= st.frames) {
        return;
    }
    if (st.measure) {
        terrain::AttribClassResult& r = attrib_results_[static_cast<std::size_t>(st.slot)];
        (st.hidden ? r.without : r.base).push_back(terrain::attrib_measure(attrib_frames_));
        if (st.round == 0 && st.hidden && !name_slot && !ground_slot && !haze_slot && !lite_slot) {
            // T302: the hidden class drawn by nothing; every other class as at the start.
            const CostCensus hidden = cost_census(cls);
            bool others = true;
            std::string differ;
            for (int k = 0; k < terrain::COST_CLASS_COUNT; ++k) {
                const auto other = static_cast<terrain::CostClass>(k);
                if (other == cls || terrain::cost_has(hide_opt_, other)) {
                    continue;
                }
                if (!(cost_census(other) == attrib_census_base_[static_cast<std::size_t>(k)])) {
                    others = false;
                    differ += std::string(differ.empty() ? "" : ", ") + terrain::cost_class_name(other);
                }
            }
            godot::UtilityFunctions::print(terrain::ATTRIB_PREFIX, attrib_label_, " census class ", terrain::cost_class_name(cls), ": ",
                                           to_godot(cost_census_text(attrib_census_base_[static_cast<std::size_t>(cls)])), " -> ",
                                           to_godot(cost_census_text(hidden)), "; other classes unchanged ",
                                           others ? "yes" : to_godot("no (" + differ + ")"));
        }
    }
    ++attrib_step_;
    attrib_count_ = 0;
    if (attrib_step_ >= attrib_plan_.size()) {
        attrib_finish();
    }
}

void TerrainPreview::attrib_finish() {
    if (attrib_phase_ == 3) {
        return;
    }
    attrib_phase_ = 3;
    cost_name_hidden_ = -1;
    cost_set_hidden(hide_opt_);
    for (const terrain::AttribClassResult& r : attrib_results_) {
        godot::UtilityFunctions::print(to_godot(terrain::attrib_line(to_utf8(attrib_label_), r)));
    }
    godot::UtilityFunctions::print(to_godot(terrain::attrib_close_line(to_utf8(attrib_label_), attrib_results_)));
    godot::UtilityFunctions::print(to_godot(attrib_passes_.line(to_utf8(attrib_label_))));
    godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
    godot::UtilityFunctions::print(terrain::ATTRIB_PREFIX, attrib_label_, " nodes made ", static_cast<int64_t>(attrib_nodes_made_), ", freed ",
                                   static_cast<int64_t>(attrib_nodes_freed_), " in the whole run; adapter \"", rs->get_video_adapter_name(), "\"",
                                   perf_virtual_ ? ", display virtual" : "");
    if (!headless()) {
        rs->disconnect("frame_post_draw", callable_mp(this, &TerrainPreview::attrib_drawn));
    }
    get_tree()->quit(0);
}

// --- r8 (part 2b): --ground-equal-cells -----------------------------------------------------------

std::string TerrainPreview::ground_equal_apply(std::string code, terrain::GroundEqualMode mode) const {
    if (mode == terrain::GroundEqualMode::off) {
        return code;
    }
    terrain::GroundEqualPatch ep = terrain::patch_ground_equal_cells(std::move(code), mode);
    if (!ep.missing.empty()) {
        godot::UtilityFunctions::push_warning(godot::String::utf8(("TerrainPreview: --ground-equal-cells: not applied; anchors not found: " + ep.missing).c_str()));
    }
    return std::move(ep.code);
}

// --- r6 (part 1b): the ground's parts --------------------------------------------------------------

void TerrainPreview::cost_ground_apply(terrain::GroundMask m, float far_m, bool equal_flip) {
    m |= cost_ground_;
    const terrain::GroundMask mesh = terrain::ground_bit(terrain::GroundPart::mesh);
    const terrain::GroundMask text = m & ~mesh;
    const float far = far_m < 0.0f ? ground_blend_far_ : far_m;
    // r8: the run's shortcut, or (equal_flip) on when the run's is off and off otherwise.
    const terrain::GroundEqualMode eq =
        !equal_flip ? ground_equal_ : (ground_equal_ == terrain::GroundEqualMode::off ? terrain::GroundEqualMode::on : terrain::GroundEqualMode::off);
    if (ground_shader_.is_valid() && (text != ground_applied_ || far != ground_far_applied_ || eq != ground_equal_applied_)) {
        // r7: the far blend first (its text keeps every part's anchor), r8 the shortcut, then the parts.
        const terrain::GroundFarPatch fp = terrain::patch_ground_blend_far(ground_code_, far, ground_far_pick_);
        ground_shader_->set_code(to_godot(terrain::patch_cost_ground(ground_equal_apply(fp.code, eq), text).code));
        ground_applied_ = text;
        ground_far_applied_ = fp.missing.empty() ? far : 0.0f;
        ground_equal_applied_ = eq;
    }
    if (terrain_ != nullptr) {
        const std::int64_t now = terrain_->get("mesh_size");
        if (ground_mesh_size_ == 0) {
            ground_mesh_size_ = now;
        }
        const std::int64_t want = (m & mesh) != 0 ? std::max<std::int64_t>(8, ground_mesh_size_ / 2) : ground_mesh_size_;
        if (want != now) {
            terrain_->set("mesh_size", want);
        }
    }
}

// --- 5.5 The flat tour run ---------------------------------------------------------------------

void TerrainPreview::tour_run_options_done() {
    if (!tour_run_ || tour_.empty()) {
        return;
    }
    const int n = static_cast<int>(tour_.size());
    tour_plan_ = terrain::TourRunPlan{};
    tour_plan_.places.resize(tour_.size());
    tour_plan_.cap = perf_frames_cap_;
    for (const auto& o : tour_pitch_opts_) {
        if (const auto v = terrain::parse_tour_pitch(o[0], o[1], n)) {
            tour_plan_.places[static_cast<std::size_t>(v->first - 1)].pitch_deg = v->second;
        } else {
            refuse(to_godot("--tour-pitch " + o[0] + " " + o[1] + terrain::TOUR_PITCH_REFUSAL));
        }
    }
    for (const auto& o : tour_fly_opts_) {
        if (const auto v = terrain::parse_tour_fly(o[0], o[1], o[2], o[3], n)) {
            tour_plan_.places[static_cast<std::size_t>(v->first - 1)].fly = v->second;
        } else {
            refuse(to_godot("--tour-fly " + o[0] + " " + o[1] + " " + o[2] + " " + o[3] + terrain::TOUR_FLY_REFUSAL));
        }
    }
    for (const auto& o : tour_step_opts_) {
        if (const auto v = terrain::parse_tour_step(o[0], o[1], n)) {
            tour_plan_.places[static_cast<std::size_t>(v->first - 1)].step_weather = v->second;
        } else {
            refuse(to_godot("--tour-step " + o[0] + " " + o[1] + terrain::TOUR_STEP_REFUSAL));
        }
    }
}

void TerrainPreview::tour_run_start() {
    if (!tour_run_ || tour_.empty() || !scene_.layout || tour_plan_.places.size() != tour_.size()) {
        return;
    }
    tour_check_cells();
    if (refused_) {
        return;
    }
    for (std::size_t i = 0; i < tour_.size(); ++i) {
        const terrain::TourPlace& p = tour_[i];
        const terrain::Vec2 w = terrain::cell_to_world(*scene_.layout, p.cx, p.cy);
        terrain::TourRunPlace& tp = tour_plan_.places[i];
        tp.x = static_cast<double>(w.x);
        tp.z = static_cast<double>(w.z);
        tp.above = p.above.value_or(terrain::TOUR_EYE_M);
        tp.heading_deg = p.heading.value_or(0.0);
    }
    if (!headless()) {
        godot::DisplayServer* ds = godot::DisplayServer::get_singleton();
        ds->window_set_vsync_mode(tour_run_vsync_ ? godot::DisplayServer::VSYNC_ENABLED : godot::DisplayServer::VSYNC_DISABLED);
        if (walk_opts_.fullscreen) {
            ds->window_set_mode(godot::DisplayServer::WINDOW_MODE_FULLSCREEN);
        }
    }
    godot::Engine::get_singleton()->set_max_fps(0);
    godot::OS::get_singleton()->set_low_processor_usage_mode(false);
    if (hud_ != nullptr) {
        hud_->set_visible(false);  // the HUD's text is not part of the frame measured
    }
    godot::UtilityFunctions::print("TerrainPreview: tour run of ", static_cast<int64_t>(tour_.size()), " places: settle (at most ",
                                   static_cast<int64_t>(terrain::TOUR_SETTLE_MAX_FRAMES), " frames), still ",
                                   static_cast<int64_t>(tour_plan_.frames(0, terrain::TourPhase::still)), ", look ",
                                   static_cast<int64_t>(tour_plan_.frames(0, terrain::TourPhase::look)), " frames at each; vsync ",
                                   tour_run_vsync_ ? "on" : "off", "; trace ", to_godot(trace_path_));
    tour_run_jump(0);
}

void TerrainPreview::tour_run_jump(int place) {
    tour_pos_ = place;
    tour_run_place_ = place;
    tour_run_phase_ = terrain::TourPhase::settle;
    tour_run_k_ = 0;
    tour_run_since_jump_ = 0;
    tour_run_counted_ = false;
    tour_run_flags_ = 0;
    const terrain::PerfPose p = terrain::tour_run_pose(tour_plan_, place, terrain::TourPhase::still, 0,
                                                       [this](double X, double Z) { return static_cast<double>(floor_ground(static_cast<float>(X), static_cast<float>(Z))); });
    fly_.x = p.x;
    fly_.y = p.y;
    fly_.z = p.z;
    fly_.heading_deg = p.heading_deg;
    fly_.pitch_deg = p.pitch_deg;
    apply_camera();
    atmosphere_after_jump();
    trace_state_event("tour place " + std::to_string(place + 1));
    const terrain::TourPlace& tp = tour_[static_cast<std::size_t>(place)];
    godot::UtilityFunctions::print("TerrainPreview: ", to_godot(terrain::tour_line(place, static_cast<int>(tour_.size()), tp.label, tp.cx, tp.cy,
                                                                                    static_cast<double>(fly_.heading_deg))));
}

void TerrainPreview::tour_run_process() {
    const int place = tour_run_place_;
    if (!headless() && vr_measuring_) {
        // r7: a step only after a drawn frame. Godot draws nothing while its
        // window cannot draw (minimised or hidden by the window manager) and
        // then runs its loop at 6.9 ms; the tour would move on unseen.
        if (tour_run_draws_seen_ != UINT64_MAX && vr_draws_ == tour_run_draws_seen_) {
            if (tour_run_held_++ == 0) {
                tour_run_held_us_ = now_usec();
                godot::UtilityFunctions::print("TerrainPreview: tour run: place ", place + 1,
                                               ": no frame drawn (the window cannot draw: minimised or hidden?); the tour waits");
            }
            return;
        }
        tour_run_draws_seen_ = vr_draws_;
        if (tour_run_held_ > 0) {
            char line[160];
            std::snprintf(line, sizeof line, "TerrainPreview: tour run: place %d: drawing again after %.1f s (%d frames held); the place starts again",
                          place + 1, static_cast<double>(now_usec() - tour_run_held_us_) / 1.0e6, tour_run_held_);
            godot::UtilityFunctions::print(line);
            tour_run_held_ = 0;
            tour_run_jump(place);
            return;
        }
    }
    const terrain::TourRunPlace& tp = tour_plan_.places[static_cast<std::size_t>(place)];
    const terrain::PerfPose p = terrain::tour_run_pose(tour_plan_, place, tour_run_phase_, tour_run_k_,
                                                       [this](double X, double Z) { return static_cast<double>(floor_ground(static_cast<float>(X), static_cast<float>(Z))); });
    fly_.x = p.x;
    fly_.y = p.y;
    fly_.z = p.z;
    fly_.heading_deg = p.heading_deg;
    fly_.pitch_deg = p.pitch_deg;
    apply_camera();
    // The collision cells stream on the workers as in the walk (nothing is built here).
    walk_cells_frame(static_cast<double>(p.x), static_cast<double>(p.z), static_cast<double>(p.y) - tp.above, !terrain::tour_stop_walks(tp.above));
    near_frame();
    markers_frame(fly_.x, fly_.y, fly_.z);
    tour_run_counted_ = terrain::tour_run_counted(tour_run_phase_, tour_run_since_jump_);
    tour_run_flags_ = static_cast<std::uint8_t>((tour_run_phase_ != terrain::TourPhase::settle ? terrain::TRACE_DWELL : 0u) |
                                                (tour_run_phase_ == terrain::TourPhase::still ? terrain::TRACE_STILL : 0u));
    if (tour_run_phase_ == terrain::TourPhase::still && tour_run_k_ == tour_plan_.step_frame() && tp.step_weather) {
        set_weather(static_cast<terrain::Weather>(*tp.step_weather));  // --tour-step
        trace_state_event("weather step");
        godot::UtilityFunctions::print("TerrainPreview: tour run: place ", place + 1, " step to ", terrain::weather_word(weather_));
    }
    ++tour_run_since_jump_;
    ++tour_run_k_;
    bool next = false;
    if (tour_run_phase_ == terrain::TourPhase::settle) {
        const bool settled = near_settled() && cover_settled() && node_ops_.empty();
        next = (settled && tour_run_k_ > 3) || tour_run_k_ >= terrain::TOUR_SETTLE_MAX_FRAMES;
        if (next && !settled) {
            godot::UtilityFunctions::print("TerrainPreview: tour run: place ", place + 1, " not settled after ",
                                           static_cast<int64_t>(terrain::TOUR_SETTLE_MAX_FRAMES), " frames");
        }
    } else {
        next = tour_run_k_ >= tour_plan_.frames(place, tour_run_phase_);
    }
    if (!next) {
        return;
    }
    tour_run_phase_ = terrain::tour_next_phase(tour_plan_, place, tour_run_phase_);
    tour_run_k_ = 0;
    if (tour_run_phase_ != terrain::TourPhase::done) {
        return;
    }
    if (place + 1 < static_cast<int>(tour_.size())) {
        tour_run_jump(place + 1);
        return;
    }
    tour_run_finish();
}

void TerrainPreview::tour_run_finish() {
    if (tour_run_finished_) {
        return;
    }
    tour_run_finished_ = true;
    tour_run_place_ = -1;
    trace_finish();  // the UNMAPPED-FLAT line, the trace's summary and its stops (tour_run_finish_lines)
    get_tree()->quit(0);
}

void TerrainPreview::tour_run_finish_lines(const terrain::TraceFile& file) {
    terrain::FlatSummary s;
    s.map = scene_.layout ? scene_.layout->n : 0;
    s.quality = terrain::quality_name(quality_);
    godot::DisplayServer* ds = godot::DisplayServer::get_singleton();
    const godot::Vector2i win = headless() ? godot::Vector2i(get_viewport()->get_visible_rect().size) : ds->window_get_size();
    s.width = win.x;
    s.height = win.y;
    if (stereo_.is_valid()) {
        s.eye_width = stereo_->eye_width();
        s.eye_height = stereo_->eye_height();
    }
    s.refresh_hz = headless() ? 0 : static_cast<int>(std::lround(ds->screen_get_refresh_rate(ds->window_get_current_screen())));
    s.vsync = tour_run_vsync_;
    s.adapter = to_utf8(godot::RenderingServer::get_singleton()->get_video_adapter_name());
    s.virtual_display = perf_virtual_;
    s.frames.reserve(file.records.size());
    for (const terrain::TraceRecord& r : file.records) {
        terrain::VrFrame f;
        f.interval_us = r.interval_us;
        f.main_us = r.main_us;
        f.render_cpu_us = r.render_cpu_us;
        f.gpu_us = r.gpu_us;
        f.settled = r.counted();
        f.focused = true;
        s.frames.push_back(f);
    }
    godot::UtilityFunctions::print(to_godot(terrain::flat_summary_line(s)));
}

// --- --debug-draw overdraw -----------------------------------------------------------------------

void TerrainPreview::overdraw_report(const godot::Ref<godot::Image>& image) const {
    if (image.is_null()) {
        return;
    }
    // Godot's overdraw shader adds (0.4, 0.8, 0.8) at alpha 0.1 a layer:
    // 0.08 of linear green a layer. The share of pixels at four layers or
    // more is an estimate (tone mapping and the sRGB curve are undone only
    // roughly; the eyes of the stereo proxy are side by side).
    godot::Ref<godot::Image> img = image->duplicate();
    img->convert(godot::Image::FORMAT_RGB8);
    const godot::PackedByteArray d = img->get_data();
    const std::size_t px = static_cast<std::size_t>(d.size()) / 3u;
    std::uint64_t four = 0;
    double layers_sum = 0.0;
    for (std::size_t i = 0; i < px; ++i) {
        const double g = static_cast<double>(d[static_cast<int64_t>(i * 3 + 1)]) / 255.0;
        const double lin = g <= 0.04045 ? g / 12.92 : std::pow((g + 0.055) / 1.055, 2.4);
        const double layers = lin / 0.08;
        layers_sum += layers;
        four += layers >= 3.5 ? 1u : 0u;
    }
    char line[256];
    std::snprintf(line, sizeof line, "UNMAPPED-OVERDRAW v1: %s: pixels %zu, mean layers %.2f, four or more %.2f %% (estimate)",
                  to_utf8(screenshot_path_.get_file()).c_str(), px, px > 0 ? layers_sum / static_cast<double>(px) : 0.0,
                  px > 0 ? 100.0 * static_cast<double>(four) / static_cast<double>(px) : 0.0);
    godot::UtilityFunctions::print(line);
}

}  // namespace unmapped
