// The near tier of the preview's vegetation (spec V3D-03 7, 8, 9.2, 12):
// worker tasks, the near nodes, the HUD line and the bench's additions.
//
// Threads: a worker task (compute_near_slot) reads only its NearSlot and
// the VegetationInputs, which point into TerrainScene's buffers; it writes
// only its slot's buffers, counts and time. It makes no Godot call. The
// main thread fills a slot before add_task and reads it only after
// is_task_completed and wait_for_task_completion. near_close() waits for
// every task before the scene's buffers change (another world, key G) or
// the scene exits, so no task outlives its inputs and no result reaches a
// later world.

#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <utility>

#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/geometry_instance3d.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/performance.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/scene_tree_timer.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/worker_thread_pool.hpp>
#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/placeholder_meshes.hpp"
#include "terrain/species.hpp"
#include "terrain/terrain_preview.hpp"

namespace unmapped {

namespace {

std::uint64_t now_usec() { return godot::Time::get_singleton()->get_ticks_usec(); }

godot::String to_godot(const std::string& text) {
    return godot::String::utf8(text.c_str(), static_cast<int64_t>(text.size()));
}

godot::String ms(std::uint64_t usec) { return to_godot(terrain::one_decimal(static_cast<double>(usec) / 1000.0)); }

godot::String num(std::uint64_t v) { return godot::String::num_int64(static_cast<int64_t>(v)); }

double static_mb() {
    return godot::Performance::get_singleton()->get_monitor(godot::Performance::MEMORY_STATIC) / (1024.0 * 1024.0);
}

constexpr std::uint64_t SETTLE_TIMEOUT_USEC = 30000000;  // 30 s (9.1, 12)

// V3D-09: every candidate of the cell by species_pick_capped. Model LOD 0
// and 1 of every tree, snag and shrub (the far tier's too: it draws only the
// class impostors), per (slot, variant); the impostors of the cell's own
// (not far) instances per class; reeds and slots without a mesh as V3D-07.
void compute_slot_v9(NearSlot& s, int i, int j) {
    const int n = s.inputs->layout->n;
    const std::vector<terrain::Candidate> cands =
        terrain::place_candidates(*s.inputs, std::clamp(16 * i, 0, n), std::clamp(16 * j, 0, n), std::clamp(16 * i + 16, 0, n),
                                  std::clamp(16 * j + 16, 0, n));
    std::vector<int> slot_of;  // variant model -> index into v9_sets
    slot_of.assign(s.models->variants.size(), -1);
    std::array<std::vector<terrain::Instance>, terrain::VEGETATION_KINDS> placeholder;
    float f[16];
    for (const terrain::Candidate& c : cands) {
        const bool far = terrain::is_far(c, s.threshold);
        if (c.kind == 3) {
            if (!far) {
                placeholder[3].push_back(c.instance);
            }
            continue;
        }
        const NearPick pick = near_pick(*s.inputs, *s.world, *s.caps, *s.models, s.tint_mode, c, f);  // V3D-15 6.4
        if (pick.out == NearPick::Out::none) {
            continue;
        }
        if (pick.out == NearPick::Out::placeholder) {
            if (!far) {
                placeholder[c.kind].push_back(c.instance);
            }
            continue;
        }
        const VariantModel* vm = pick.vm;
        const int index = static_cast<int>(vm - s.models->variants.data());
        int& k = slot_of[static_cast<std::size_t>(index)];
        if (k < 0) {
            k = static_cast<int>(s.v9_sets.size());
            s.v9_sets.emplace_back(index, std::vector<float>());
        }
        for (std::size_t ch = 0; ch < 3; ++ch) {
            f[12 + ch] *= vm->tint[ch];
        }
        auto& buf = s.v9_sets[static_cast<std::size_t>(k)].second;
        buf.insert(buf.end(), f, f + 16);
        if (vm->cls >= 0 && vm->cell >= 0) {
            f[15] = static_cast<float>(vm->cell) / 31.0f;
            if (!far) {
                auto& imp = s.imp[static_cast<std::size_t>(vm->cls)];
                imp.insert(imp.end(), f, f + 16);
            }
            if (vm->cls < 4) {
                auto& sh = s.shadow[static_cast<std::size_t>(vm->cls)];
                sh.insert(sh.end(), f, f + 16);
            }
        }
    }
    for (std::size_t k = 0; k < placeholder.size(); ++k) {
        const std::size_t set = terrain::PLACEHOLDER_SET + k;
        s.counts[set] = static_cast<std::uint32_t>(placeholder[k].size());
        if (!placeholder[k].empty()) {
            s.buffers[set] = terrain::instance_buffer(placeholder[k], s.tint_mode);
        }
    }
}

}  // namespace

NearPick near_pick(const terrain::VegetationInputs& inputs, const terrain::SpeciesWorld& world, const terrain::TileCapTable& caps,
                   const RealModelSet& models, std::uint8_t tint_mode, const terrain::Candidate& c, float* f) {
    NearPick out;
    const terrain::SpeciesPick p = terrain::species_pick_capped(world, caps, c);
    if (!p.drawn) {
        return out;
    }
    out.slot = p.slot;
    const VariantModel* vm = models.variant(p.slot, p.variant);
    if (vm == nullptr) {
        out.out = NearPick::Out::placeholder;
        return out;
    }
    terrain::instance_floats(c.instance, p.slot, tint_mode, 1.0f, f);
    int outcome = 0;
    vm = models.clear_branches(inputs, caps, c.instance, p.slot, p.variant, f, outcome);  // V3D-13 13x
    if (vm == nullptr) {
        return out;
    }
    out.out = NearPick::Out::model;
    out.vm = vm;
    return out;
}

namespace {

// The work of one task: plain C++ on the slot and the shared inputs.
void compute_slot(NearSlot& s) {
    const auto t0 = std::chrono::steady_clock::now();
    const int i = s.cell % s.m;
    const int j = s.cell / s.m;
    if (s.v9) {
        compute_slot_v9(s, i, j);
    }
    const auto instances = s.v9 ? std::array<std::vector<terrain::Instance>, terrain::VEGETATION_KINDS>{}
                                : terrain::near_instances(*s.inputs, i, j, s.threshold);
    if (s.v9) {
        // done above
    } else if (!s.real) {
        // V3D-07's sets: one per kind, 16 + kind.
        for (std::size_t k = 0; k < instances.size(); ++k) {
            const std::size_t set = terrain::PLACEHOLDER_SET + k;
            s.counts[set] = static_cast<std::uint32_t>(instances[k].size());
            s.buffers[set] = terrain::instance_buffer(instances[k], s.tint_mode);
        }
    } else {
        // V3D-08 6.2: each instance to its species slot, placement order kept within a set.
        std::array<std::vector<terrain::Instance>, terrain::DRAW_SETS> split;
        for (std::size_t k = 0; k < instances.size(); ++k) {
            for (const terrain::Instance& in : instances[k]) {
                const int d = terrain::species_draw_at(static_cast<int>(k), in, s.mask);
                split[static_cast<std::size_t>(d >= 0 ? d : terrain::PLACEHOLDER_SET + (-1 - d))].push_back(in);
            }
        }
        for (std::size_t set = 0; set < split.size(); ++set) {
            s.counts[set] = static_cast<std::uint32_t>(split[set].size());
            if (!split[set].empty()) {
                s.buffers[set] = terrain::instance_buffer(split[set], s.tint_mode);
            }
        }
    }
    const auto t1 = std::chrono::steady_clock::now();
    s.usec = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count());
    if (s.boulders != nullptr) {
        // V3D-06 11: the cell's boulders on the same task.
        const auto boulders = terrain::near_boulders(*s.boulders, i, j);
        if (!s.real) {
            for (std::size_t k = 0; k < boulders.size(); ++k) {
                s.boulder_counts[k] = static_cast<std::uint32_t>(boulders[k].size());
                s.boulder_buffers[k] = terrain::boulder_buffer(boulders[k]);
            }
        } else {
            std::array<std::vector<terrain::Boulder>, terrain::BOULDER_SETS> split;
            for (std::size_t k = 0; k < boulders.size(); ++k) {
                for (const terrain::Boulder& b : boulders[k]) {
                    const int d = terrain::species_draw(terrain::ROCK_KIND, b.ground, b.hash, s.mask);
                    split[d >= 0 ? static_cast<std::size_t>(3 + d - 10) : k].push_back(b);
                }
            }
            for (std::size_t k = 0; k < split.size(); ++k) {
                s.boulder_counts[k] = static_cast<std::uint32_t>(split[k].size());
                if (split[k].empty()) {
                    continue;
                }
                if (k < 3 || s.rock_tints == nullptr) {
                    s.boulder_buffers[k] = terrain::boulder_buffer(split[k]);
                } else if (s.ground && s.boulder_tone != nullptr && s.boulder_tone->ok) {
                    // V3D-13 13x: toward the drawn ground on any ground, snow by its share.
                    s.boulder_buffers[k] = terrain::boulder_buffer_ground(split[k], static_cast<int>(k) - 3, *s.ground, *s.boulder_tone);
                } else if (s.ground) {
                    s.boulder_buffers[k] = terrain::boulder_buffer_toned(split[k], *s.rock_tints, *s.ground);
                } else {
                    s.boulder_buffers[k] = terrain::boulder_buffer_tinted(split[k], *s.rock_tints);
                }
            }
        }
        const auto t2 = std::chrono::steady_clock::now();
        s.boulder_usec = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(t2 - t1).count());
    }
}

// 4.1: the near tier's visibility range of a kind and LOD.
struct Range {
    float begin;
    float end;
    float margin;
    bool fade;
    bool dither = false;  // real models: begin and end are the nominal switch of the shader's dither
    // Headset feedback 3 (M): begin or end is the model-to-impostor switch
    // (scaled by --impostor-scale, not --lod-scale).
    bool imp_in = false;
    bool imp_out = false;
};

Range near_range(int kind, int lod) {
    const auto full = static_cast<float>(terrain::NEAR_FULL_END);
    const auto fade = static_cast<float>(terrain::NEAR_FADE);
    switch (kind) {
        case 0:
        case 1:
            return lod == 0 ? Range{0.0f, 600.0f, 0.0f, false} : Range{600.0f, full, fade, true};
        case 2:
            return {0.0f, 1000.0f, 0.0f, false};
        case 3:
            return {0.0f, 800.0f, 0.0f, false};
        default:
            return {0.0f, full, fade, true};
    }
}

}  // namespace

std::vector<std::pair<int, std::vector<float>>> TerrainPreview::near_v9_sets_now(int q) const {
    // V3D-15 T251: one near cell's V3D-09 sets as a task computes them.
    if (!near_ || !scene_.v9) {
        return {};
    }
    NearSlot fill;
    fill.cell = q;
    fill.threshold = scene_.far_threshold;
    fill.inputs = &veg_inputs_;
    fill.m = near_->grid().m;
    fill.tint_mode = tier_colours_ ? 1 : 0;
    fill.real = scene_.models_real;
    fill.mask = species_mask();
    fill.v9 = true;
    fill.world = &species_world_;
    fill.caps = &scene_.caps;
    fill.models = &models_;
    compute_slot(fill);
    return std::move(fill.v9_sets);
}

int TerrainPreview::near_grid_side() const { return near_ ? near_->grid().m : 0; }

void TerrainPreview::near_open() {
    ++near_generation_;
    if (!scene_.tiers || terrain_ == nullptr || !scene_.layout) {
        return;
    }
    // V3D-10 reduction round 1 (vr) and round 2 (flat too, Paul 2026-11-29):
    // tile nodes only near their cell. --look-v3d09 all keeps V3D-09's
    // whole node set (T100).
    lazy_tiles_ = !look_v3d09_ && (quality_ == terrain::Quality::vr || scene_.v9);
    node_ops_streaming_ = false;
    near_root_ = memnew(godot::Node3D);
    near_root_->set_name("NearVegetation");
    near_root_->set_visible(trees_visible_);
    add_child(near_root_);
    if (veg_radius_ <= 0.0) {
        return;  // --veg-radius 0: the far tier only
    }
    if (boulders_on_) {
        // V3D-06 11: a sibling of NearVegetation; key T does not hide it.
        boulders_root_ = memnew(godot::Node3D);
        boulders_root_->set_name("NearBoulders");
        add_child(boulders_root_);
        build_boulder_meshes();
    }
    terrain::NearParams params;
    params.radius = veg_radius_;
    params.max_in_flight = veg_threads_ > 0 ? veg_threads_ : 2;
    near_box_above_ = static_cast<float>(scene_.v9            ? terrain::species_box_top_v9()
                                         : scene_.models_real ? terrain::species_box_top()
                                                              : terrain::NEAR_BOX_ABOVE);
    near_ = std::make_unique<terrain::NearCells>(
        terrain::build_near_grid(*scene_.layout, scene_.heights, &scene_.field,
                                 boulders_on_ ? terrain::NEAR_BOX_BELOW_BOULDERS : terrain::NEAR_BOX_BELOW,
                                 static_cast<double>(near_box_above_)),
        params);
}

void TerrainPreview::near_close() {
    // Wait for every running task; its result belongs to the world being
    // closed and is dropped.
    godot::WorkerThreadPool* pool = godot::WorkerThreadPool::get_singleton();
    for (NearSlot& slot : near_slots_) {
        if (slot.busy) {
            pool->wait_for_task_completion(slot.task);
            slot = NearSlot{};
        }
    }
    near_results_.clear();
    prewarm_close();
    node_ops_flush(0);
    node_ops_flush(2);
    near_tiles_.clear();
    near_nodes_.clear();
    boulder_nodes_.clear();
    node_live_.clear();  // V3D-16 r13
    small_nodes_.clear();
    if (boulders_root_ != nullptr) {
        if (!exiting_ && boulders_root_->get_parent() == this) {
            remove_child(boulders_root_);
            boulders_root_->queue_free();
        }
        boulders_root_ = nullptr;
    }
    if (near_root_ != nullptr) {
        // Inside the tree's own exit the children go with the tree.
        if (!exiting_ && near_root_->get_parent() == this) {
            remove_child(near_root_);
            near_root_->queue_free();
        }
        near_root_ = nullptr;
    }
    near_.reset();
    near_stats_ = NearFrameStats{};
}

void TerrainPreview::compute_near_slot(int slot) {
    compute_slot(near_slots_[static_cast<std::size_t>(slot)]);
}

void TerrainPreview::finish_slot(NearSlot& slot) {
    const int q = slot.cell;
    const bool current = slot.generation == near_generation_ && near_ != nullptr;
    if (current) {
        NearResult result;
        std::uint64_t n = 0;
        for (const auto& set : slot.v9_sets) {
            n += set.second.size() / 16;
        }
        result.v9_sets = std::move(slot.v9_sets);
        result.imp = std::move(slot.imp);
        result.shadow = std::move(slot.shadow);
        for (std::size_t k = 0; k < result.buffers.size(); ++k) {
            result.buffers[k] = std::move(slot.buffers[k]);
            result.counts[k] = slot.counts[k];
            n += slot.counts[k];
        }
        std::uint64_t nb = 0;
        for (std::size_t k = 0; k < result.boulder_buffers.size(); ++k) {
            result.boulder_buffers[k] = std::move(slot.boulder_buffers[k]);
            result.boulder_counts[k] = slot.boulder_counts[k];
            nb += slot.boulder_counts[k];
        }
        if (slot.boulders != nullptr) {
            boulder_usec_sum_ += slot.boulder_usec;
            ++boulder_cells_;
            boulder_count_ += nb;
            boulder_cell_max_ = std::max(boulder_cell_max_, nb);
        }
        n += nb;  // 11: boulders count toward max_attach_instances
        near_results_[q] = std::move(result);
        near_->computed(q, n);
        compute_usec_sum_ += slot.usec;
        compute_usec_max_ = std::max(compute_usec_max_, slot.usec);
        ++compute_cells_;
    }
    slot = NearSlot{};
}

void TerrainPreview::near_frame() {
    {
        const CostSpan cs(this, terrain::Span::rocks);  // V3D-16 5.4
        crags_frame();  // V3D-13 part 13b: placed rock's nodes follow the camera
    }
    struct CostFrameAtEnd {
        TerrainPreview* self;
        ~CostFrameAtEnd() { self->cost_frame(); }
    } const cost_frame_at_end{this};  // V3D-16 5.3: rocks placed this frame while a hide is on
    if (prewarm_root_ != nullptr && --prewarm_frames_ <= 0) {
        prewarm_close();
    }
    near_stats_.attached.clear();
    near_stats_.dropped.clear();
    near_stats_.attach_usec = 0;
    near_stats_.in_flight = 0;
    if (!near_) {
        {
            const CostSpan cs(this, terrain::Span::cover);
            cover_frame();  // V3D-08 5.1
        }
        const CostSpan cs(this, terrain::Span::near);
        node_ops_frame();
        return;
    }
    std::optional<CostSpan> near_span(std::in_place, this, terrain::Span::near);
    godot::WorkerThreadPool* pool = godot::WorkerThreadPool::get_singleton();
    // 1. Finished tasks, in slot order (the state does not depend on it).
    for (NearSlot& slot : near_slots_) {
        if (slot.busy && pool->is_task_completed(slot.task)) {
            pool->wait_for_task_completion(slot.task);
            finish_slot(slot);
        }
    }
    // 2. The wanted set.
    terrain::NearViewer viewer;
    viewer.x = static_cast<double>(fly_.x);
    viewer.y = static_cast<double>(fly_.y);
    viewer.z = static_cast<double>(fly_.z);
    viewer.heading_deg = static_cast<double>(fly_.heading_deg);
    near_->update(viewer);
    // 3. Results no longer wanted.
    for (const int q : near_->take_released()) {
        near_results_.erase(q);
    }
    // 4. Drops.
    const std::uint64_t td = now_usec();
    for (const int q : near_->take_drops()) {
        near_free_nodes(q);
        near_stats_.dropped.push_back(q);
    }
    if (!near_stats_.dropped.empty()) {
        perf_diag_cur_.near_drop += static_cast<std::uint32_t>(now_usec() - td);
    }
    // 5. Attach, in priority order.
    const std::uint64_t t0 = now_usec();
    for (const int q : near_->take_attach()) {
        const auto it = near_results_.find(q);
        if (it != near_results_.end()) {
            near_attach(q, it->second);
            near_results_.erase(it);
        }
        near_stats_.attached.push_back(q);
        ++perf_diag_cur_.cells_attached;
    }
    if (!near_stats_.attached.empty()) {
        near_stats_.attach_usec = now_usec() - t0;
        perf_diag_cur_.near_attach += static_cast<std::uint32_t>(near_stats_.attach_usec);
        attach_usec_max_ = std::max(attach_usec_max_, near_stats_.attach_usec);
    }
    // 6. New tasks.
    for (const int q : near_->start_computing()) {
        NearSlot fill;
        fill.busy = true;
        fill.cell = q;
        fill.generation = near_generation_;
        fill.threshold = scene_.far_threshold;
        fill.inputs = &veg_inputs_;
        fill.m = near_->grid().m;
        fill.tint_mode = tier_colours_ ? 1 : 0;
        fill.boulders = boulders_on_ ? &boulder_inputs_ : nullptr;
        fill.real = scene_.models_real;
        fill.mask = species_mask();
        fill.v9 = scene_.v9;
        fill.world = &species_world_;
        fill.caps = &scene_.caps;
        fill.models = &models_;
        fill.rock_tints = &rock_tints_;
        fill.boulder_tone = &boulder_tone_;
        fill.ground = ground_maps_;
        if (veg_threads_ == 0) {
            // --veg-threads 0: on the main thread, at most 2 cells a frame.
            compute_slot(fill);
            finish_slot(fill);
            continue;
        }
        std::size_t index = 0;
        while (index < near_slots_.size() && near_slots_[index].busy) {
            ++index;
        }
        if (index == near_slots_.size()) {
            godot::UtilityFunctions::printerr("TerrainPreview: no free near slot");
            continue;
        }
        near_slots_[index] = std::move(fill);
        near_slots_[index].task = pool->add_task(
            callable_mp(this, &TerrainPreview::compute_near_slot).bind(static_cast<int>(index)), false, "near vegetation");
    }
    near_stats_.in_flight = near_->counts().computing;
    if (lazy_tiles_) {
        near_tiles_frame();
    }
    near_span.reset();
    {
        const CostSpan cs(this, terrain::Span::cover);
        cover_frame();  // V3D-08 5.1: after the vegetation
    }
    near_span.emplace(this, terrain::Span::near);
    lean_at_frame();  // V3D-16 r13
    rerange_frame();
    node_ops_frame();
    small_shadows_frame();
    near_span.reset();
    if (forest_recording_) {
        forest_filled_ += near_stats_.attached.size();
        forest_dropped_ += near_stats_.dropped.size();
        forest_pending_max_ = std::max(forest_pending_max_, near_->counts().pending());
    }
}

void TerrainPreview::near_attach(int q, NearResult& result) {
    // 7.2: per kind with instances and per LOD, a MultiMesh with the
    // slot's buffer and a MultiMeshInstance3D at the origin.
    const terrain::NearBox& box = near_->grid().boxes[static_cast<std::size_t>(q)];
    const godot::AABB aabb(godot::Vector3(static_cast<float>(box.x0), static_cast<float>(box.bot), static_cast<float>(box.z0)),
                           godot::Vector3(static_cast<float>(box.x1 - box.x0), static_cast<float>(box.top - box.bot),
                                          static_cast<float>(box.z1 - box.z0)));
    std::vector<godot::MultiMeshInstance3D*>& nodes = near_nodes_[q];
    const bool shadows = veg_shadows_on();
    auto add_node_box = [&](godot::Node3D* parent, std::vector<godot::MultiMeshInstance3D*>& list, const godot::String& name,
                            const godot::Ref<godot::ArrayMesh>& mesh, const godot::PackedFloat32Array& buffer, std::uint32_t n, Range r,
                            bool cast, const godot::AABB& bbox, bool shadows_only = false, bool tile = false, bool small = false) {
        // The node's range is made from these by node_range when the node is
        // made (V3D-16 r13: and again when --vr-lean switches the scales).
        NodeSpec spec;
        spec.parent = parent;
        spec.name = name;
        spec.mesh = mesh;
        spec.buffer = buffer;
        spec.n = n;
        spec.nb = r.begin;
        spec.ne = r.end;
        spec.imp_in = r.imp_in;
        spec.imp_out = r.imp_out;
        spec.mode = r.dither && tile ? 2 : r.dither ? 1 : 0;
        spec.margin = spec.mode != 0 ? 0.0f : r.margin;
        spec.fade = spec.mode == 0 && r.fade;
        spec.cast = shadows_only ? 2 : cast ? 1 : 0;
        spec.small = small && cast && !shadows_only;
        spec.bbox = bbox;
        if (tile && lazy_tiles_) {
            // V3D-10 reduction round 1, vr: a tile's LOD 0 or 1 node is made
            // only while the cell is near enough for it to be drawn.
            CellTiles& t = near_tiles_[q];
            t.epoch = rerange_epoch_;
            t.need = std::max(t.need, static_cast<double>(node_range(spec.nb, spec.ne, spec.imp_in, spec.imp_out, spec.mode, bbox)[1] + spec.margin));
            t.specs.push_back(std::move(spec));
            return;
        }
        // V3D-10 reduction round 1: the node is made later, under the
        // per-frame budget of node_ops_frame, in this order.
        enqueue_node(0, q, std::move(spec), &list);
    };
    auto add_node = [&](godot::Node3D* parent, std::vector<godot::MultiMeshInstance3D*>& list, const godot::String& name,
                        const godot::Ref<godot::ArrayMesh>& mesh, const godot::PackedFloat32Array& buffer, std::uint32_t n, Range r,
                        bool cast) { add_node_box(parent, list, name, mesh, buffer, n, r, cast, aabb); };
    // V3D-08 as built: LOD 0 and 1 (to 30 to 150 m) are drawn per 64 m tile
    // of the cell, so a node's visibility range (measured to its box) picks
    // the LOD of the trees near the camera, not of the whole 256 m cell.
    // Headset feedback 2 (K): T tiles per side (lod_tiles_per_side), and each
    // tile's box centred on its instances' ground (tile_box), since Godot
    // measures the range to the box's centre.
    auto add_tiled = [&](godot::Node3D* parent, std::vector<godot::MultiMeshInstance3D*>& list, const godot::String& name,
                         const godot::Ref<godot::ArrayMesh>& mesh, const std::vector<float>& data, Range r, bool cast, int T,
                         bool small = false) {
        const double side = (box.x1 - box.x0) / T;
        std::vector<std::vector<float>> tiles(static_cast<std::size_t>(T * T));
        for (std::size_t i = 0; i + 16 <= data.size(); i += 16) {
            const int tx = std::clamp(static_cast<int>((static_cast<double>(data[i + 3]) - box.x0) / side), 0, T - 1);
            const int tz = std::clamp(static_cast<int>((static_cast<double>(data[i + 11]) - box.z0) / side), 0, T - 1);
            auto& t = tiles[static_cast<std::size_t>(tz * T + tx)];
            t.insert(t.end(), data.begin() + static_cast<std::ptrdiff_t>(i), data.begin() + static_cast<std::ptrdiff_t>(i + 16));
        }
        for (int k = 0; k < T * T; ++k) {
            const auto& t = tiles[static_cast<std::size_t>(k)];
            if (t.empty()) {
                continue;
            }
            godot::PackedFloat32Array b;
            b.resize(static_cast<int64_t>(t.size()));
            std::memcpy(b.ptrw(), t.data(), t.size() * sizeof(float));
            float y0 = t[7];
            float y1 = t[7];
            for (std::size_t i = 7; i < t.size(); i += 16) {
                y0 = std::min(y0, t[i]);
                y1 = std::max(y1, t[i]);
            }
            const godot::AABB tb = tile_box(box.x0 + side * (k % T), box.z0 + side * (k / T), side, y0, y1);
            add_node_box(parent, list, name + godot::String("t") + godot::String::num_int64(k), mesh, b, static_cast<std::uint32_t>(t.size() / 16), r, cast,
                         tb, false, true, small);
        }
    };
    auto to_buffer = [](const std::vector<float>& v) {
        godot::PackedFloat32Array buffer;
        buffer.resize(static_cast<int64_t>(v.size()));
        std::memcpy(buffer.ptrw(), v.data(), v.size() * sizeof(float));
        return buffer;
    };
    // V3D-09: per (slot, variant) LOD 0 and 1 in 64 m tiles,
    // n<q>s<slot>v<variant>l<lod>t<k>; per class the impostors, n<q>i<class>.
    for (const auto& [index, data] : result.v9_sets) {
        const VariantModel& vm = models_.variants[static_cast<std::size_t>(index)];
        // As built (gate 2): trees cast from LOD 0 only; past it their shadow
        // is the class impostor's (n<q>h<class>, shadows only), since the
        // LOLIPOP LOD 1 (up to 6,000 triangles) cast 25 M triangles a frame.
        for (int lod = 0; lod < 2 && lod < static_cast<int>(vm.lods.size()); ++lod) {
            const std::array<float, 2> sw = terrain::lod_switch(vm.slot, lod);
            const Range r{sw[0], sw[1], 0.0f, false, true, false, lod == 1};
            const godot::String name = "n" + godot::String::num_int64(q) + "s" + godot::String::num_int64(vm.slot) + "v" +
                                       godot::String::num_int64(vm.variant) + "l" + godot::String::num_int64(lod);
            add_tiled(near_root_, nodes, name, vm.lods[static_cast<std::size_t>(lod)], data, r, shadows && lod == 0, terrain::lod_tiles_per_side(lod),
                      lod == 0 && terrain::small_plant_slot(vm.slot, terrain::SMALL_PLANT_MAX_HEIGHT_M));
        }
    }
    for (int c = 0; c < IMPOSTOR_CLASSES; ++c) {
        const auto& data = result.imp[static_cast<std::size_t>(c)];
        const ImpostorClass& ic = models_.classes[static_cast<std::size_t>(c)];
        if (data.empty() || ic.near_mesh.is_null()) {
            continue;
        }
        const Range r{ic.near_switch[0], ic.near_switch[1], 0.0f, false, true, true, false};
        add_node(near_root_, nodes, "n" + godot::String::num_int64(q) + "i" + godot::String::num_int64(c), ic.near_mesh, to_buffer(data),
                 static_cast<std::uint32_t>(data.size() / 16), r, shadows && c < 4);
    }
    for (int c = 0; c < 4 && shadows && veg_cards_; ++c) {  // V3D-10: --veg-shadows cards drops them
        const auto& data = result.shadow[static_cast<std::size_t>(c)];
        const ImpostorClass& ic = models_.classes[static_cast<std::size_t>(c)];
        if (data.empty() || ic.shadow_mesh.is_null()) {
            continue;
        }
        const std::array<float, 2> sw = terrain::lod_switch(c == 0 ? 0 : c == 1 ? 3 : c == 2 ? 19 : 8, 1);
        add_node_box(near_root_, nodes, "n" + godot::String::num_int64(q) + "h" + godot::String::num_int64(c), ic.shadow_mesh, to_buffer(data),
                     static_cast<std::uint32_t>(data.size() / 16), Range{sw[0], sw[1], 0.0f, false, true, false, true}, true, aabb, true);
    }
    for (int set = 0; set < terrain::DRAW_SETS; ++set) {
        const auto k = static_cast<std::size_t>(set);
        const std::uint32_t n = result.counts[k];
        if (n == 0) {
            continue;
        }
        const godot::PackedFloat32Array buffer = to_buffer(result.buffers[k]);
        if (set >= terrain::PLACEHOLDER_SET) {
            // V3D-07's nodes n<q>k<kind>l<lod>.
            const int kind = set - terrain::PLACEHOLDER_SET;
            for (int lod = 0; lod < terrain::lod_count(kind); ++lod) {
                add_node(near_root_, nodes,
                         "n" + godot::String::num_int64(q) + "k" + godot::String::num_int64(kind) + "l" + godot::String::num_int64(lod),
                         veg_meshes_[static_cast<std::size_t>(kind)][static_cast<std::size_t>(lod)], buffer, n, near_range(kind, lod), false);
            }
            continue;
        }
        // V3D-08 6.3: n<q>s<slot>l<lod>, the species' ranges; the last LOD
        // of trees and snags fades out beyond 1,200 m as V3D-03 4.1.
        const terrain::SpeciesInfo& sp = terrain::SPECIES[k];
        const auto& lods = models_.slot_lods[k];
        for (int lod = 0; lod < static_cast<int>(lods.size()); ++lod) {
            const bool cast = shadows && ((sp.kind == 0 || sp.kind == 1 || sp.kind == 4) ? lod <= 2 : lod == 0);
            const godot::String name =
                "n" + godot::String::num_int64(q) + "s" + godot::String::num_int64(set) + "l" + godot::String::num_int64(lod);
            const std::array<float, 2> sw = terrain::lod_switch(set, lod);
            const bool imp = sp.kind != terrain::ROCK_KIND;
            const Range r{sw[0], sw[1], 0.0f, false, true, imp && lod == 2, imp && lod == 1};
            if (lod <= 1) {
                add_tiled(near_root_, nodes, name, lods[static_cast<std::size_t>(lod)], result.buffers[k], r, cast, terrain::lod_tiles_per_side(lod),
                          lod == 0 && terrain::small_plant_slot(set, terrain::SMALL_PLANT_MAX_HEIGHT_M));
            } else {
                add_node(near_root_, nodes, name, lods[static_cast<std::size_t>(lod)], buffer, n, r, cast);
            }
        }
    }
    if (boulders_root_ == nullptr) {
        return;
    }
    // V3D-06 11: per shape with boulders and LOD, b<q>s<shape>l<lod>;
    // V3D-08: real rocks b<q>r<slot>l<lod>.
    std::vector<godot::MultiMeshInstance3D*>& rocks = boulder_nodes_[q];
    for (int set = 0; set < terrain::BOULDER_SETS; ++set) {
        const auto k = static_cast<std::size_t>(set);
        const std::uint32_t n = result.boulder_counts[k];
        if (n == 0) {
            continue;
        }
        const godot::PackedFloat32Array buffer = to_buffer(result.boulder_buffers[k]);
        if (set < terrain::BOULDER_SHAPES) {
            for (int lod = 0; lod < 2; ++lod) {
                const Range r = lod == 0 ? Range{0.0f, terrain::BOULDER_LOD0_END, 0.0f, false}
                                         : Range{terrain::BOULDER_LOD0_END, terrain::BOULDER_LOD1_END, terrain::BOULDER_FADE, true};
                add_node(boulders_root_, rocks,
                         "b" + godot::String::num_int64(q) + "s" + godot::String::num_int64(set) + "l" + godot::String::num_int64(lod),
                         boulder_meshes_[k][static_cast<std::size_t>(lod)], buffer, n, r, false);
            }
            continue;
        }
        const int slot = 10 + set - 3;
        const auto& lods = models_.slot_lods[static_cast<std::size_t>(slot)];
        for (int lod = 0; lod < static_cast<int>(lods.size()); ++lod) {
            const godot::String name =
                "b" + godot::String::num_int64(q) + "r" + godot::String::num_int64(slot) + "l" + godot::String::num_int64(lod);
            const std::array<float, 2> sw = terrain::lod_switch(slot, lod);
            const Range r{sw[0], sw[1], 0.0f, false, true};
            if (lod <= 1) {
                add_tiled(boulders_root_, rocks, name, lods[static_cast<std::size_t>(lod)], result.boulder_buffers[k], r, shadows && lod == 0,
                          terrain::lod_tiles_per_side(lod));
            } else {
                add_node(boulders_root_, rocks, name, lods[static_cast<std::size_t>(lod)], buffer, n, r, false);
            }
        }
    }
}

void TerrainPreview::enqueue_node(int owner, int q, NodeSpec spec, std::vector<godot::MultiMeshInstance3D*>* out) {
    node_ops_.push_back(NodeOp{owner, q, [this, spec = std::move(spec), out]() {
        const std::uint64_t m0 = now_usec();
        godot::Ref<godot::MultiMesh> mm;
        mm.instantiate();
        mm->set_transform_format(godot::MultiMesh::TRANSFORM_3D);
        mm->set_use_colors(true);
        mm->set_mesh(spec.mesh);
        mm->set_instance_count(static_cast<int32_t>(spec.n));
        mm->set_custom_aabb(spec.bbox);  // first: set_buffer then skips the AABB from every instance
        mm->set_buffer(spec.buffer);
        const std::uint64_t m1 = now_usec();
        godot::MultiMeshInstance3D* node = memnew(godot::MultiMeshInstance3D);
        node->set_name(spec.name);
        node->set_multimesh(mm);
        // V3D-16 r13: the range by the scales in force now; a small plant's
        // tile casts by the viewer's distance (--small-plant-shadows).
        NodeLive live;
        live.nb = spec.nb;
        live.ne = spec.ne;
        live.imp_in = spec.imp_in;
        live.imp_out = spec.imp_out;
        live.mode = spec.mode;
        live.bbox = spec.bbox;
        const std::array<float, 2> range = node_range(spec.nb, spec.ne, spec.imp_in, spec.imp_out, spec.mode, spec.bbox);
        live.begin = range[0];
        live.end = range[1];
        live.epoch = rerange_epoch_;
        live.small = spec.small;
        if (spec.small) {
            const godot::Vector3 lo = spec.bbox.position;
            const godot::Vector3 hi = spec.bbox.position + spec.bbox.size;
            live.casting = terrain::small_plant_tile_casts(
                false, terrain::plan_distance_to_box(static_cast<double>(fly_.x), static_cast<double>(fly_.z), static_cast<double>(lo.x),
                                                     static_cast<double>(lo.z), static_cast<double>(hi.x), static_cast<double>(hi.z)),
                small_shadows_m_);
            small_nodes_.insert(node);
        }
        node_live_.emplace(node, live);
        node->set_cast_shadows_setting(spec.cast == 2                    ? godot::GeometryInstance3D::SHADOW_CASTING_SETTING_SHADOWS_ONLY
                                       : spec.cast == 1 && live.casting ? godot::GeometryInstance3D::SHADOW_CASTING_SETTING_ON
                                                                        : godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
        node->set_custom_aabb(spec.bbox);
        node->set_visibility_range_begin(range[0]);
        node->set_visibility_range_end(range[1]);
        node->set_visibility_range_end_margin(spec.margin);
        node->set_visibility_range_fade_mode(spec.fade ? godot::GeometryInstance3D::VISIBILITY_RANGE_FADE_SELF
                                                       : godot::GeometryInstance3D::VISIBILITY_RANGE_FADE_DISABLED);
        node->set_layer_mask(1);
        if (cost_hidden_ != 0) {
            cost_hide_node(node, spec.parent == boulders_root_ ? terrain::CostRoot::boulders : terrain::CostRoot::near);  // V3D-16 5.3
        }
        spec.parent->add_child(node);
        out->push_back(node);
        ++perf_diag_cur_.added;
        perf_diag_cur_.mm += static_cast<std::uint32_t>(m1 - m0);
        perf_diag_cur_.node += static_cast<std::uint32_t>(now_usec() - m1);
    }});
}

godot::AABB TerrainPreview::tile_box(double x0, double z0, double side, float y0, float y1) const {
    // The instances' ground y0..y1 (origins), and the tallest model above
    // and below it, so that the centre is at their ground.
    const float h = near_box_above_;
    return godot::AABB(godot::Vector3(static_cast<float>(x0), y0 - h, static_cast<float>(z0)),
                       godot::Vector3(static_cast<float>(side), (y1 - y0) + 2.0f * h, static_cast<float>(side)));
}

float TerrainPreview::tile_slack(const godot::AABB& box) const {
    // The farthest an instance origin can be from the box's centre.
    const float dy = std::max(0.0f, box.size.y - 2.0f * near_box_above_);
    return 0.5f * std::sqrt(box.size.x * box.size.x + box.size.z * box.size.z + dy * dy);
}

// --- V3D-16 r13 (part 7): ranges and small plants' shadows switched live ---------------------------

std::array<float, 2> TerrainPreview::node_range(float nb, float ne, bool imp_in, bool imp_out, int mode, const godot::AABB& bbox) const {
    float b = nb;
    float e = ne;
    if (lod_scale_pm_ != 1000 || impostor_scale_pm_ != 1000) {
        // V3D-10 8.2 --lod-scale: every model LOD distance, as the
        // shaders' unmapped_lod_scale does for the dithered switches;
        // headset feedback 3 (M): the impostor's switch by its own scale.
        b *= imp_in ? impostor_scale() : lod_scale();
        e *= imp_out ? impostor_scale() : lod_scale();
    }
    if (mode == 2) {
        // Headset feedback 2 (K): the shader switches LOD 0 and 1 per
        // instance at every distance; the node is drawn wherever any of
        // its instances may be in its range, measured (as Godot does)
        // to the box's centre.
        return terrain::lod_tile_node_range(b, e, tile_slack(bbox));
    }
    if (mode == 1) {
        // Second tuning round: the instances switch in their shader;
        // the node is drawn wherever any of them may still be (its
        // ranges widened by the spread, the dither band and half its
        // box's diagonal).
        return terrain::lod_node_range(b, e, 0.5f * bbox.size.length());
    }
    return {b, e};
}

void TerrainPreview::node_live_drop(godot::MultiMeshInstance3D* node) {
    if (const auto it = node_live_.find(node); it != node_live_.end()) {
        if (it->second.small) {
            small_nodes_.erase(node);
        }
        node_live_.erase(it);
    }
}

void TerrainPreview::small_cast_set(godot::MultiMeshInstance3D* node, bool on) {
    const auto want = on ? godot::GeometryInstance3D::SHADOW_CASTING_SETTING_ON : godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF;
    // While --hide casters-near holds the node's setting (V3D-16 5.3), the
    // held value is what changes.
    const std::uint64_t id = node->get_instance_id();
    if (const auto it = cost_casts_.find(id); it != cost_casts_.end()) {
        it->second = static_cast<int>(want);
        return;
    }
    if (on && cost_hides(terrain::CostClass::casters_near)) {
        cost_casts_[id] = static_cast<int>(want);
        return;
    }
    node->set_cast_shadows_setting(want);
}

void TerrainPreview::small_shadows_frame() {
    // --small-plant-shadows: a tile's casting by the viewer's distance in
    // plan to its square; a setter call only when a tile's state changes.
    if (small_nodes_.empty() || (small_shadows_m_ <= 0 && !small_dirty_)) {
        small_dirty_ = false;
        return;
    }
    small_dirty_ = false;
    const auto x = static_cast<double>(fly_.x);
    const auto z = static_cast<double>(fly_.z);
    const std::uint64_t before = small_switches_;
    for (godot::MultiMeshInstance3D* node : small_nodes_) {
        NodeLive& live = node_live_.at(node);
        const godot::Vector3 lo = live.bbox.position;
        const godot::Vector3 hi = live.bbox.position + live.bbox.size;
        const bool want = terrain::small_plant_tile_casts(
            live.casting,
            terrain::plan_distance_to_box(x, z, static_cast<double>(lo.x), static_cast<double>(lo.z), static_cast<double>(hi.x), static_cast<double>(hi.z)),
            small_shadows_m_);
        if (want != live.casting) {
            live.casting = want;
            small_cast_set(node, want);
            ++small_switches_;
        }
    }
    if (small_switches_ != before && small_log_) {
        // Engineer's aid (UNMAPPED_SMALL_SHADOWS_LOG=1): one line a frame with a switch.
        const std::array<int, 2> now = small_tiles_now();
        godot::UtilityFunctions::print("TerrainPreview: small plant shadows: ", static_cast<int64_t>(small_switches_ - before), " tiles switched at ",
                                       static_cast<int>(x), " ", static_cast<int>(z), "; ", now[1], " of ", now[0], " tiles cast");
    }
}

std::array<int, 2> TerrainPreview::small_tiles_now() const {
    int casting = 0;
    for (godot::MultiMeshInstance3D* node : small_nodes_) {
        casting += node_live_.at(node).casting ? 1 : 0;
    }
    return {static_cast<int>(small_nodes_.size()), casting};
}

void TerrainPreview::lean_at_frame() {
    ++lean_frames_;
    if (lean_at_next_ >= lean_at_.size() || lean_frames_ < lean_at_[lean_at_next_]) {
        return;
    }
    if ((!near_ || near_->settled()) && node_ops_.empty() && prewarm_root_ == nullptr && crags_settled() && !rerange_pending_ && cover_settled()) {
        ++lean_at_next_;
        godot::UtilityFunctions::print("TerrainPreview: [--vr-lean-at: frame ", lean_frames_, "]");
        lean_set(!lean_);
    }
}

void TerrainPreview::rerange_frame() {
    // After --vr-lean switched the scales: every live near node's range
    // again, at most RERANGE_PER_FRAME changed nodes a frame.
    if (!rerange_pending_) {
        return;
    }
    int left = RERANGE_PER_FRAME;
    bool done = true;
    for (auto& [node, live] : node_live_) {
        if (live.epoch == rerange_epoch_) {
            continue;
        }
        if (left == 0) {
            done = false;
            break;
        }
        live.epoch = rerange_epoch_;
        const std::array<float, 2> r = node_range(live.nb, live.ne, live.imp_in, live.imp_out, live.mode, live.bbox);
        if (r[0] != live.begin || r[1] != live.end) {
            if (r[0] != live.begin) {
                node->set_visibility_range_begin(r[0]);
            }
            if (r[1] != live.end) {
                node->set_visibility_range_end(r[1]);
            }
            live.begin = r[0];
            live.end = r[1];
            ++rerange_set_;
            --left;
        }
    }
    if (done) {
        rerange_pending_ = false;
        if (rerange_globals_) {
            // A scale grew: the shaders follow once every node is drawn far enough.
            rerange_globals_ = false;
            apply_quality_runtime();
            water_apply_quality();
        }
    }
}

void TerrainPreview::near_tiles_frame() {
    // V3D-10 reduction round 1, vr: a filled cell's tile nodes (LOD 0 and 1,
    // drawn to `need` metres at most) are made once the cell's box comes
    // within need + TILES_AHEAD of the camera and freed beyond that plus
    // TILES_HYSTERESIS. Nearest cells first.
    std::vector<std::pair<double, int>> in;
    int rerange_cells = RERANGE_CELLS_PER_FRAME;
    for (auto& [q, t] : near_tiles_) {
        if (t.epoch != rerange_epoch_ && rerange_cells-- > 0) {
            // V3D-16 r13: the scales changed (--vr-lean): the cell's need again.
            t.epoch = rerange_epoch_;
            t.need = 0.0;
            for (const NodeSpec& spec : t.specs) {
                t.need = std::max(t.need, static_cast<double>(node_range(spec.nb, spec.ne, spec.imp_in, spec.imp_out, spec.mode, spec.bbox)[1] + spec.margin));
            }
        }
        if (near_->state(q) != terrain::NearState::filled && near_->state(q) != terrain::NearState::dropping) {
            continue;
        }
        const double d = near_->distance(q);
        if (!t.present && d <= t.need + TILES_AHEAD) {
            in.emplace_back(d, q);
        } else if (t.present && d > t.need + TILES_AHEAD + TILES_HYSTERESIS) {
            node_ops_cancel(2, q);
            for (godot::MultiMeshInstance3D* node : t.nodes) {
                node_live_drop(node);
                node->get_parent()->remove_child(node);
                free_ops_.push_back(node);
            }
            t.nodes.clear();
            t.present = false;
        }
    }
    std::sort(in.begin(), in.end());
    for (const auto& [d, q] : in) {
        CellTiles& t = near_tiles_[q];
        t.present = true;
        for (const NodeSpec& spec : t.specs) {
            enqueue_node(2, q, spec, &t.nodes);
        }
    }
}

void TerrainPreview::near_free_nodes(int q) {
    node_ops_cancel(0, q);
    node_ops_cancel(2, q);
    if (const auto t = near_tiles_.find(q); t != near_tiles_.end()) {
        for (godot::MultiMeshInstance3D* node : t->second.nodes) {
            node_live_drop(node);
            node->get_parent()->remove_child(node);
            free_ops_.push_back(node);
        }
        near_tiles_.erase(t);
    }
    const auto it = near_nodes_.find(q);
    if (it != near_nodes_.end()) {
        for (godot::MultiMeshInstance3D* node : it->second) {
            node_live_drop(node);
            near_root_->remove_child(node);
            free_ops_.push_back(node);
        }
        near_nodes_.erase(it);
    }
    const auto rocks = boulder_nodes_.find(q);
    if (rocks != boulder_nodes_.end() && boulders_root_ != nullptr) {
        for (godot::MultiMeshInstance3D* node : rocks->second) {
            node_live_drop(node);
            boulders_root_->remove_child(node);
            free_ops_.push_back(node);
        }
        boulder_nodes_.erase(rocks);
    }
}

bool TerrainPreview::near_settled() const {
    return (!near_ || near_->settled()) && node_ops_.empty() && prewarm_root_ == nullptr && crags_settled() && !rerange_pending_ &&
           lean_at_next_ >= lean_at_.size();  // V3D-16 r13
}

void TerrainPreview::prewarm_open() {
    prewarm_close();
    godot::Node3D* view = view_node();  // V3D-11: the XR head when OpenXR runs
    if (view == nullptr || !scene_.tiers || terrain_ == nullptr || (!scene_.models_real && cover_ == nullptr)) {
        return;
    }
    prewarm_root_ = memnew(godot::Node3D);
    prewarm_root_->set_name("Prewarm");
    view->add_child(prewarm_root_);
    prewarm_frames_ = PREWARM_FRAMES;
    int k = 0;
    auto add = [&](const godot::Ref<godot::ArrayMesh>& mesh, const godot::Ref<godot::Material>& material, int cast, bool custom) {
        if (mesh.is_null()) {
            return;
        }
        // One instance 12 m ahead at a thousandth of its size (a pixel at
        // most): the draw call compiles the pipelines, the picture barely
        // sees it, and only for the frames before anything settles.
        const float x = static_cast<float>(k % 9 - 4) * 0.05f;
        const float y = static_cast<float>((k / 9) % 5 - 2) * 0.05f;
        ++k;
        godot::PackedFloat32Array b;
        constexpr float S = 0.001f;
        const float v[20] = {S, 0.0f, 0.0f, x, 0.0f, S, 0.0f, y, 0.0f, 0.0f, S, -12.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f};
        b.resize(custom ? 20 : 16);
        std::memcpy(b.ptrw(), v, static_cast<std::size_t>(b.size()) * sizeof(float));
        godot::Ref<godot::MultiMesh> mm;
        mm.instantiate();
        mm->set_transform_format(godot::MultiMesh::TRANSFORM_3D);
        mm->set_use_colors(true);
        mm->set_use_custom_data(custom);
        mm->set_mesh(mesh);
        mm->set_instance_count(1);
        mm->set_buffer(b);
        godot::MultiMeshInstance3D* node = memnew(godot::MultiMeshInstance3D);
        node->set_multimesh(mm);
        if (material.is_valid()) {
            node->set_material_override(material);
        }
        node->set_cast_shadows_setting(cast == 2   ? godot::GeometryInstance3D::SHADOW_CASTING_SETTING_SHADOWS_ONLY
                                       : cast == 1 ? godot::GeometryInstance3D::SHADOW_CASTING_SETTING_ON
                                                   : godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
        node->set_extra_cull_margin(16384.0f);
        node->set_layer_mask(1);
        prewarm_root_->add_child(node);
    };
    const godot::Ref<godot::Material> none;
    if (scene_.models_real) {
        for (const VariantModel& vm : models_.variants) {
            for (std::size_t lod = 0; lod < vm.lods.size() && lod < 2; ++lod) {
                add(vm.lods[lod], none, lod == 0 ? 1 : 0, false);
            }
        }
        for (const ImpostorClass& ic : models_.classes) {
            add(ic.near_mesh, none, 1, false);
            add(ic.shadow_mesh, none, 2, false);
        }
        for (const auto& lods : models_.slot_lods) {
            for (std::size_t lod = 0; lod < lods.size(); ++lod) {
                add(lods[lod], none, lod == 0 ? 1 : 0, false);
            }
        }
    }
    for (const auto& kind : veg_meshes_) {
        for (const auto& mesh : kind) {
            add(mesh, none, 0, false);
        }
    }
    if (cover_ != nullptr) {
        for (std::size_t c = 0; c < models_.cover_lods.size(); ++c) {
            for (const auto& mesh : models_.cover_lods[c]) {
                add(mesh, c < cover_materials_.size() ? cover_materials_[c] : none, 0, true);
            }
        }
    }
}

void TerrainPreview::prewarm_close() {
    if (prewarm_root_ == nullptr) {
        return;
    }
    if (!exiting_ && prewarm_root_->get_parent() != nullptr) {
        prewarm_root_->get_parent()->remove_child(prewarm_root_);
        prewarm_root_->queue_free();
    }
    prewarm_root_ = nullptr;
    prewarm_frames_ = 0;
}

bool TerrainPreview::cover_settled() const { return (!cover_ || cover_->settled()) && node_ops_.empty(); }

void TerrainPreview::node_ops_cancel(int owner, int q) {
    std::erase_if(node_ops_, [owner, q](const NodeOp& op) { return op.owner == owner && op.q == q; });
}

void TerrainPreview::node_ops_flush(int owner) {
    // Another world or the scene's exit: nothing queued for the owner is
    // made, and the nodes taken out of the tree are freed now.
    std::erase_if(node_ops_, [owner](const NodeOp& op) { return op.owner == owner; });
    for (godot::Node* node : free_ops_) {
        memdelete(node);
    }
    free_ops_.clear();
}

void TerrainPreview::node_ops_frame() {
    // V3D-10 reduction round 1: making a MultiMesh node costs the main
    // thread about 7 us and the renderer about 9 us the frame it is first
    // drawn, and freeing one about 6 us; a cell of the near tier has up to
    // about 200. So at most NODE_OPS_PER_FRAME nodes are made a frame (more
    // while a backlog of a jump or a reopen drains: an eighth of it), in the
    // order the cells were attached, and as many freed. Once the tiers have
    // settled after an open, a backlog drains at most NODE_OPS_MAX a frame.
    // Round 2: once settled, frees also stop when the frame's node work has
    // taken NODE_OPS_STREAM_USEC (some frees of a MultiMesh take 70 us), but
    // at least NODE_OPS_MIN_FREE go each frame, so a backlog still drains.
    const std::uint64_t t0 = now_usec();
    if (!node_ops_streaming_ && node_ops_.empty() && near_settled() && cover_settled()) {
        node_ops_streaming_ = true;
    }
    // V3D-14 4.4 lever 3: after a jump (a tour step) at most NODE_OPS_PER_FRAME
    // a frame, as walking makes, for terrain::JUMP_CAP_FRAMES (UNMAPPED_JUMP_CAP=off: as before).
    jump_cap_left_ = terrain::jump_cap_frames(jump_cap_left_, std::hypot(static_cast<double>(fly_.x - ops_last_x_), static_cast<double>(fly_.z - ops_last_z_)),
                                              jump_cap_on_);
    ops_last_x_ = fly_.x;
    ops_last_z_ = fly_.z;
    const std::size_t make = terrain::node_ops_make(node_ops_streaming_, jump_cap_left_ > 0, node_ops_.size(), NODE_OPS_PER_FRAME, NODE_OPS_MAX);
    std::size_t done = 0;
    while (!node_ops_.empty() && done < make) {
        NodeOp op = std::move(node_ops_.front());
        node_ops_.pop_front();
        op.make();
        ++done;
    }
    const std::size_t drop = node_ops_streaming_ ? std::min(NODE_OPS_FREE_STREAM, std::max<std::size_t>(NODE_OPS_MIN_FREE, (free_ops_.size() + 7) / 8))
                                                 : std::max(NODE_OPS_PER_FRAME, (free_ops_.size() + 7) / 8);
    const std::uint64_t f0 = now_usec();
    std::size_t freed_n = 0;
    while (!free_ops_.empty() && freed_n < drop) {
        if (node_ops_streaming_ && freed_n >= NODE_OPS_MIN_FREE && now_usec() - t0 > NODE_OPS_STREAM_USEC) {
            break;
        }
        godot::Node* victim = free_ops_.back();
        free_ops_.pop_back();
        auto* mmi = godot::Object::cast_to<godot::MultiMeshInstance3D>(victim);
        if (mmi != nullptr) {
            const std::uint64_t a0 = now_usec();
            godot::Ref<godot::MultiMesh> mm = mmi->get_multimesh();
            mmi->set_multimesh(godot::Ref<godot::MultiMesh>());
            const std::uint64_t a1 = now_usec();
            mm.unref();
            const std::uint64_t a2 = now_usec();
            perf_diag_cur_.free_base += static_cast<std::uint32_t>(a1 - a0);
            perf_diag_cur_.free_mm += static_cast<std::uint32_t>(a2 - a1);
        }
        memdelete(victim);
        ++perf_diag_cur_.freed;
        ++freed_n;
    }
    const bool freed = freed_n > 0;
    perf_diag_cur_.free += static_cast<std::uint32_t>(now_usec() - f0);
    if (done > 0 || freed) {
        const std::uint64_t us = now_usec() - t0;
        near_stats_.attach_usec += us;
        attach_usec_max_ = std::max(attach_usec_max_, near_stats_.attach_usec);
        perf_diag_cur_.near_attach += static_cast<std::uint32_t>(us);
    }
}

std::string TerrainPreview::vegetation_hud_line() const {
    if (!scene_.vegetation || !trees_visible_ || terrain_ == nullptr) {
        return "vegetation off";
    }
    if (!scene_.tiers) {
        return "vegetation whole map " + std::to_string(scene_.placement.kept());
    }
    const terrain::NearCounts k = near_ ? near_->counts() : terrain::NearCounts{};
    return "vegetation near " + std::to_string(k.filled) + " cells, " + std::to_string(k.pending()) + " pending, " +
           std::to_string(k.instances) + " instances; far " + std::to_string(scene_.placement.kept());
}

void TerrainPreview::set_fly_state(const terrain::FlyState& state) {
    fly_ = state;
    apply_camera();
}

terrain::FlyState TerrainPreview::forest_start() const {
    terrain::FlyState s = start_;
    if (!scene_.layout) {
        return s;
    }
    const terrain::Vec2 w = terrain::cell_to_world(*scene_.layout, scene_.forest.x, scene_.forest.y);
    s.x = w.x;
    s.z = w.z;
    s.y = terrain::forest_start_altitude(terrain::ground_top(scene_.field, w.x, w.z));
    s.heading_deg = scene_.forest.north ? 0.0f : 180.0f;
    s.pitch_deg = -8.0f;
    return s;
}

// --- Screenshot and bench phases (9.1, 12) ------------------------------------------

void TerrainPreview::print_tiers_line() {
    if (!scene_.tiers) {
        return;
    }
    const terrain::NearCounts k = near_ ? near_->counts() : terrain::NearCounts{};
    const godot::String settled =
        settled_seen_ ? "settled " + ms(settled_usec_) + " ms after the first frame" : godot::String("not settled within 30 s");
    godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: tiers: far ", num(scene_.placement.kept()), " of ",
                                   num(scene_.far_candidates), " (budget ", num(instance_cap_), "), near radius ",
                                   num(static_cast<std::uint64_t>(veg_radius_)), " m, ", settled, ", near cells ",
                                   num(k.filled), ", near instances ", num(k.instances), ", memory static ",
                                   to_godot(terrain::one_decimal(static_mb())), " MB");
    if (scene_.models_real) {
        godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: ", to_godot(species_bench_line()));  // V3D-09 9
    }
    if (const std::string line = cover_bench_line(); !line.empty()) {
        godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: ", to_godot(line));  // V3D-08 9.3
    }
    if (boulders_on_) {
        // V3D-06 13.3.
        const std::uint64_t mean = boulder_cells_ > 0 ? boulder_usec_sum_ / boulder_cells_ : 0;
        godot::UtilityFunctions::print("UNMAPPED-TERRAIN-BENCH: boulders: near ", num(boulder_count_), " in ",
                                       num(boulder_cells_), " cells, per cell max ", num(boulder_cell_max_),
                                       "; compute mean ", num(mean), " us");
    }
}

void TerrainPreview::start_forest_flight(int index) {
    // 12.1 with the lead's ruling: from the forest cell of column x* nearest
    // to row 7N/8, north or south along the longer run of forest, for
    // min(12 N, 8192) m, 60 m above the ground, pitch -8; first wait for the
    // near tier to settle there.
    forest_index_ = index;
    forest_speed_ = index == 0 ? 200.0f : 800.0f;
    forest_length_ = std::min(12.0f * static_cast<float>(scene_.layout->n), 8192.0f);
    forest_done_ = 0.0f;
    fly_ = forest_start();
    fly_.speed_index = index == 0 ? 4 : 5;
    apply_camera();
    phase_ = Phase::forest_settle;
    phase_frames_ = 0;
    phase_start_usec_ = now_usec();
}

void TerrainPreview::bench_phases(float dt) {
    const std::uint64_t t = now_usec();
    // The view point's settling (12.2): counted once the near tier has run
    // a frame there (view_frames_ > 0 in the drawn bench).
    const bool at_view = (phase_ == Phase::headless_settle && phase_frames_ > 0) || phase_ == Phase::view_settle ||
                         (phase_ == Phase::none && view_frames_ > 0);
    if (view_start_usec_ != 0 && !settled_seen_ && at_view && near_settled()) {
        settled_seen_ = true;
        settled_usec_ = t - view_start_usec_;
    }
    const bool timed_out = t - phase_start_usec_ > SETTLE_TIMEOUT_USEC;
    const bool settled_here = phase_frames_ > 0 && near_settled();
    switch (phase_) {
        case Phase::none:
            return;
        case Phase::screenshot_settle:
            if (settled_here || timed_out) {
                if (!settled_here) {
                    godot::UtilityFunctions::print("TerrainPreview: near vegetation not settled");
                }
                phase_ = Phase::none;
                get_tree()->create_timer(2.0)->connect("timeout", callable_mp(this, &TerrainPreview::take_screenshot));
            }
            return;
        case Phase::headless_settle:
            if (settled_seen_ || timed_out) {
                phase_ = Phase::none;
                print_tiers_line();
                get_tree()->quit(0);
            }
            return;
        case Phase::view_settle:
            if (settled_seen_ || timed_out || !scene_.tiers) {
                print_tiers_line();
                if (scene_.vegetation) {
                    start_forest_flight(0);
                } else {
                    phase_ = Phase::none;
                    start_flight();
                }
            }
            return;
        case Phase::forest_settle:
            if (settled_here || timed_out) {
                phase_ = Phase::forest_fly;
                forest_filled_ = 0;
                forest_dropped_ = 0;
                forest_pending_max_ = 0;
                forest_late0_ = near_ ? near_->counts().late : 0;
                compute_usec_sum_ = 0;
                compute_usec_max_ = 0;
                compute_cells_ = 0;
                attach_usec_max_ = 0;
                forest_recording_ = true;
                forest_t0_ = t;
                frame_usec_.clear();
                last_frame_usec_ = t;
                godot::RenderingServer::get_singleton()->connect(
                    "frame_post_draw", callable_mp(this, &TerrainPreview::bench_flight_frame));
            }
            return;
        case Phase::forest_fly: {
            forest_done_ += forest_speed_ * dt;
            const terrain::FlyState s = forest_start();
            fly_.x = s.x;
            const float along = std::min(forest_done_, forest_length_);
            fly_.z = scene_.forest.north ? s.z - along : s.z + along;
            fly_.y = terrain::ground_top(scene_.field, fly_.x, fly_.z) + 60.0f;
            apply_camera();
            if (forest_done_ >= forest_length_) {
                finish_forest_flight();
            }
            return;
        }
    }
}

void TerrainPreview::finish_forest_flight() {
    forest_recording_ = false;
    godot::RenderingServer::get_singleton()->disconnect("frame_post_draw",
                                                        callable_mp(this, &TerrainPreview::bench_flight_frame));
    std::uint64_t sum = 0;
    std::uint64_t max = 0;
    std::uint64_t over11 = 0;
    std::uint64_t over16 = 0;
    std::uint64_t over33 = 0;
    for (const std::uint64_t f : frame_usec_) {
        sum += f;
        max = std::max(max, f);
        over11 += f > 11100 ? 1u : 0u;
        over16 += f > 16700 ? 1u : 0u;
        over33 += f > 33300 ? 1u : 0u;
    }
    const std::uint64_t mean = frame_usec_.empty() ? 0 : sum / frame_usec_.size();
    const double seconds = static_cast<double>(now_usec() - forest_t0_) / 1e6;
    const double rate = seconds > 0.0 ? static_cast<double>(forest_filled_) / seconds : 0.0;
    const std::uint64_t late = near_ ? near_->counts().late - forest_late0_ : 0;
    const std::uint64_t compute_mean = compute_cells_ == 0 ? 0 : compute_usec_sum_ / compute_cells_;
    godot::UtilityFunctions::print(
        "UNMAPPED-TERRAIN-BENCH: forest flight at ", num(static_cast<std::uint64_t>(forest_speed_)), " m/s, column ",
        scene_.forest.x, ", ", num(static_cast<std::uint64_t>(forest_length_)), " m: frames ",
        num(frame_usec_.size()), ", mean ", ms(mean), ", max ", ms(max), ", over 11.1 ms ", num(over11),
        ", over 16.7 ms ", num(over16), ", over 33.3 ms ", num(over33), "; cells filled ", num(forest_filled_), " (",
        to_godot(terrain::one_decimal(rate)), " per s), dropped ", num(forest_dropped_), ", late ", num(late),
        ", most pending ", num(forest_pending_max_), "; compute mean ", num(compute_mean), " us, max ",
        num(compute_usec_max_), " us; attach max ", num(attach_usec_max_), " us; memory static ",
        to_godot(terrain::one_decimal(static_mb())), " MB");
    if (forest_index_ == 0) {
        start_forest_flight(1);
    } else {
        phase_ = Phase::none;
        start_flight();
    }
}

// Headset feedback 3 (N, O): the sample points of each boulder draw set,
// as compute_slot draws them: the placeholder shapes from their LOD 0 mesh,
// the real rocks (slots 10 to 12) from their model's first variant.
void TerrainPreview::rock_shapes_open() {
    rock_shapes_ = terrain::RockShapes{};
    rock_shapes_.real = scene_.models_real;
    rock_shapes_.mask = species_mask();
    for (int shape = 0; shape < terrain::BOULDER_SHAPES; ++shape) {
        const terrain::MeshData mesh = terrain::build_boulder_mesh(shape, 0);
        std::vector<terrain::RockPoint> v;
        for (std::size_t i = 0; i + 3 <= mesh.positions.size(); i += 3) {
            v.push_back({mesh.positions[i], mesh.positions[i + 1], mesh.positions[i + 2]});
        }
        rock_shapes_.samples[static_cast<std::size_t>(shape)] = terrain::rock_samples(v);
    }
    for (int set = terrain::BOULDER_SHAPES; set < terrain::BOULDER_SETS; ++set) {
        const VariantModel* vm = models_.variant(10 + set - terrain::BOULDER_SHAPES, 0);
        if (vm != nullptr) {
            rock_shapes_.samples[static_cast<std::size_t>(set)] = vm->rock_samples;
        }
    }
}

}  // namespace unmapped
