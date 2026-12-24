// V3D-10 performance for VR (spec docs/specs/v3d-10-performance.md): the
// --perf run over the fixed camera paths (6), the quality levels and key P
// (8), the stereo proxy's setup (7) and the picture metric's command (9.2).
// The paths, figures, lines and tables are plain C++ in perf.hpp; this file
// only drives them and reads the engine's timers.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/performance.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/classes/xr_server.hpp>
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

}  // namespace

// --- Quality (8) -------------------------------------------------------------------------

void TerrainPreview::apply_quality_settings(const terrain::QualitySettings& q) {
    shadow_distance_ = q.shadow_distance;
    shadow_splits_ = q.shadow_splits;
    shadow_split1_pm_ = q.shadow_split1;
    if (q.shadow_atlas != shadow_atlas_set_) {
        shadow_atlas_set_ = q.shadow_atlas;
        godot::RenderingServer::get_singleton()->directional_shadow_atlas_set_size(q.shadow_atlas, true);
    }
    veg_shadows_ = q.veg_shadows != terrain::VegShadows::off;
    veg_cards_ = q.veg_shadows == terrain::VegShadows::on;
    ssao_q_ = q.ssao;
    cover_radius_ = static_cast<double>(q.cover_radius);
    cover_density_ = q.cover_density;
    if (!veg_whole_map_) {
        veg_radius_ = static_cast<double>(q.veg_radius);
        instance_cap_ = q.instance_cap;
    }
    far_end_ = q.far_end;
    lod_scale_pm_ = q.lod_scale;
    impostor_scale_pm_ = q.impostor_scale;
    fog_on_ = q.fog;
    render_scale_pm_ = q.render_scale;
    water_fade_q_ = q.water_fade;  // V3D-12 6.2
    water_glint_q_ = q.water_glint_soft;
}

terrain::QualitySettings TerrainPreview::quality_in_force() const {
    terrain::QualitySettings q;
    q.shadow_distance = shadow_distance_;
    q.shadow_splits = shadow_splits_;
    q.shadow_split1 = shadow_split1_pm_;
    q.shadow_atlas = shadow_atlas_set_ > 0 ? shadow_atlas_set_ : 4096;
    q.veg_shadows = !veg_shadows_ ? terrain::VegShadows::off : veg_cards_ ? terrain::VegShadows::on : terrain::VegShadows::cards;
    q.ssao = ssao_q_;
    q.cover_radius = static_cast<int>(cover_radius_);
    q.cover_density = cover_density_;
    q.veg_radius = static_cast<int>(veg_radius_);
    q.instance_cap = instance_cap_;
    q.far_end = far_end_;
    q.lod_scale = lod_scale_pm_;
    q.impostor_scale = impostor_scale_pm_;
    q.fog = fog_on_;
    q.render_scale = render_scale_pm_;
    q.alpha_edge = terrain::AlphaEdge::scissor;
    q.water_fade = water_fade_q_;
    q.water_glint_soft = water_glint_q_;
    return q;
}

std::string TerrainPreview::quality_status_line() const {
    if (look_v3d09_) {
        return "quality: V3D-09 (--look-v3d09 all)";
    }
    terrain::QualitySettings wanted = quality_in_force();
    return terrain::quality_status(quality_, qover_names_, terrain::quality_needs_reopen(drawn_, wanted));
}

void TerrainPreview::apply_quality_runtime() {
    // 8.2: the 3D render scale (bilinear) and the LOD switch scale. At flat
    // both are 1, Godot's and the shaders' defaults.
    godot::RenderingServer::get_singleton()->global_shader_parameter_set(LOD_SCALE_GLOBAL, static_cast<float>(lod_scale_pm_) / 1000.0f);
    godot::RenderingServer::get_singleton()->global_shader_parameter_set(IMPOSTOR_SCALE_GLOBAL, impostor_scale());
    // V3D-16 part 9: LOD 1's measured shade where LOD 0 alone casts.
    godot::RenderingServer::get_singleton()->global_shader_parameter_set(
        LOD1_SHADE_GLOBAL, terrain::lod1_shade_share(!veg_shadows_on() ? terrain::VegShadows::off
                                                     : veg_cards_      ? terrain::VegShadows::on
                                                                       : terrain::VegShadows::cards));
    if (godot::Viewport* vp = get_viewport(); vp != nullptr && render_scale_pm_ != 1000) {
        vp->set_scaling_3d_mode(godot::Viewport::SCALING_3D_MODE_BILINEAR);
        vp->set_scaling_3d_scale(static_cast<float>(render_scale_pm_) / 1000.0f);
    } else if (vp != nullptr && vp->get_scaling_3d_scale() != 1.0f) {
        vp->set_scaling_3d_scale(1.0f);
    }
}

// --- V3D-16 r13 (part 7): --vr-lean switched while running ----------------------------------------

void TerrainPreview::apply_shadow_range() {
    // The shadow distance and the first split alone (apply_light sets them
    // with everything else).
    for (godot::DirectionalLight3D* light : {sun_, moon_}) {
        if (light != nullptr) {
            light->set_param(godot::Light3D::PARAM_SHADOW_MAX_DISTANCE, static_cast<float>(shadow_distance_));
            light->set_param(godot::Light3D::PARAM_SHADOW_SPLIT_1_OFFSET, shadow_split1_now());
        }
    }
    // The light's direction is the same: its roll (V3D-14 6.13) is kept, so
    // the shadow grid does not move.
}

void TerrainPreview::lean_set(bool on) {
    // Nothing is rebuilt: the shadow range on the lights, the LOD scales in
    // the shaders' globals and on the live nodes' ranges (rerange_frame, over
    // a few frames), the small plants' shadows by small_shadows_frame.
    if (look_v3d09_ || !scene_.layout) {
        return;
    }
    const std::uint64_t t0 = now_usec();
    const int lod_before = lod_scale_pm_;
    const int imp_before = impostor_scale_pm_;
    lean_ = on;
    terrain::lean_into(qover_, small_shadows_m_, on ? lean_on_set_ : lean_off_set_, on);
    const terrain::ResolvedQuality rq = terrain::resolve_quality(quality_, qover_);
    qover_names_ = rq.overrides;
    apply_quality_settings(rq.settings);
    apply_shadow_range();
    const bool scales = lod_before != lod_scale_pm_ || imp_before != impostor_scale_pm_;
    if (scales) {
        ++rerange_epoch_;
        rerange_pending_ = true;
        cover_rerange();
        if (terrain::lean_scale_grows(lod_before, imp_before, lod_scale_pm_, impostor_scale_pm_)) {
            rerange_globals_ = true;  // the shaders' scales after the nodes' ranges
        } else {
            rerange_globals_ = false;
            apply_quality_runtime();
            water_apply_quality();
        }
    }
    small_dirty_ = true;
    const godot::String line = to_godot(quality_status_line());
    for (godot::String& s : status_lines_) {
        if (s.begins_with("quality: ")) {
            s = line;
        }
    }
    godot::UtilityFunctions::print("TerrainPreview: vr: lean ", on ? "on" : "off", ": lod scale ", lod_scale_pm_, ", impostor scale ", impostor_scale_pm_,
                                   ", small plant shadows ", small_shadows_m_, " m, shadows to ", shadow_distance_, " m (first split ",
                                   shadow_distance_ * shadow_split1_pm_ / 1000, " m); ", static_cast<int64_t>(node_live_.size()), " near nodes, ",
                                   static_cast<int64_t>(now_usec() - t0), " us");
    trace_state_event(on ? "lean on" : "lean off");
}

bool TerrainPreview::cycle_quality() {
    if (look_v3d09_ || !scene_.layout) {
        return false;
    }
    quality_ = quality_ == terrain::Quality::flat ? terrain::Quality::vr : terrain::Quality::flat;
    // r17: the set that is the default of quality vr does not follow the
    // run to flat; it comes back with vr if it was on.
    if (lean_auto_) {
        if (quality_ == terrain::Quality::flat && lean_) {
            lean_parked_ = true;
            lean_ = false;
            terrain::lean_into(qover_, small_shadows_m_, lean_off_set_, false);
        } else if (quality_ == terrain::Quality::vr && lean_parked_) {
            lean_parked_ = false;
            lean_ = true;
            terrain::lean_into(qover_, small_shadows_m_, lean_on_set_, true);
        }
    }
    const terrain::ResolvedQuality rq = terrain::resolve_quality(quality_, qover_);
    qover_names_ = rq.overrides;
    apply_quality_settings(rq.settings);
    // Node and environment items now; the near tier and the cover are
    // rebuilt with their new radius, density and shadow cards (they refill
    // over the next frames); the far budget and far end wait for the next
    // open (quality_status says so).
    apply_light();
    apply_fog();
    apply_quality_runtime();
    water_apply_quality();  // V3D-12 6.2
    if (scene_.tiers) {
        cover_close();
        mist_close();  // V3D-14 7.5
        precip_close();  // V3D-14 r21 8.4: the drops' height map task reads the field
        near_close();
        near_open();
        cover_open();
        prewarm_open();
    }
    const godot::String line = to_godot(quality_status_line());
    bool replaced = false;
    for (godot::String& s : status_lines_) {
        if (s.begins_with("quality: ")) {
            s = line;
            replaced = true;
        }
    }
    if (!replaced) {
        status_lines_.push_back(line);
    }
    show_status();
    return true;
}

// --- Stereo proxy (7) -------------------------------------------------------------------

godot::Ref<StereoProxyInterface> TerrainPreview::make_stereo_interface(int eye_w, int eye_h) { return make_stereo_proxy(eye_w, eye_h); }

void TerrainPreview::drop_stereo_interface(const godot::Ref<StereoProxyInterface>& iface) {
    if (iface.is_null()) {
        return;
    }
    iface->uninitialize();
    if (godot::XRServer* xr = godot::XRServer::get_singleton(); xr != nullptr) {
        xr->remove_interface(iface);
    }
}

void TerrainPreview::stereo_open() {
    stereo_ = make_stereo_interface((*stereo_size_)[0], (*stereo_size_)[1]);
    if (stereo_.is_null()) {
        refuse("--stereo-proxy: the XR server refused the proxy interface");
        return;
    }
    godot::XRServer::get_singleton()->set_primary_interface(stereo_);
    apply_shadow_filter();  // V3D-14 r5: hard in stereo
    if (camera_ != nullptr) {
        stereo_->set_head(camera_->get_global_transform());
    }
    // Route A: the window's own viewport draws both eyes through the
    // multiview path (an HMD's path); the interface blits them to the window.
    get_viewport()->set_use_xr(true);
    godot::UtilityFunctions::print("TerrainPreview: stereo proxy (route A, XR interface ", StereoProxyInterface::NAME, "): two views of ",
                                   (*stereo_size_)[0], "x", (*stereo_size_)[1], ", head centre for every distance rule");
}

void TerrainPreview::stereo_close() {
    if (stereo_.is_null()) {
        return;
    }
    if (get_viewport() != nullptr) {
        get_viewport()->set_use_xr(false);
    }
    drop_stereo_interface(stereo_);
    stereo_.unref();
}

// --- The bench (6) --------------------------------------------------------------------------

terrain::PerfWorld TerrainPreview::perf_world() const {
    terrain::PerfWorld w;
    w.layout = &*scene_.layout;
    w.forest_x = scene_.forest.x;
    w.forest_y = scene_.forest.y;
    w.forest_north = scene_.forest.north;
    w.forest_found = scene_.forest.found;
    w.forest_column = scene_.forest_column;
    w.peak_x = scene_.peak.x;
    w.peak_y = scene_.peak.y;
    w.peak_found = scene_.peak.found;
    const TerrainScene* sc = &scene_;
    w.ground = [sc](float X, float Z) { return terrain::ground_top(sc->field, X, Z); };
    const int n = scene_.layout->n;
    w.usable = [sc, n](int x, int y) {
        const auto i = static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
        if (i >= sc->elevation.size() || sc->elevation[i] <= 0) {
            return false;  // the sea
        }
        if (!sc->water_depth.empty() && sc->water_depth[i] > 0) {
            return false;  // a lake
        }
        return sc->ground.rock.empty() || sc->ground.rock[i] < 128;  // not rock
    };
    if (water_.grid.v != 0) {
        // V3D-12 6.4: the --at-water places of the three water paths.
        const std::array<terrain::AtWater, 3> places = {terrain::AtWater::beach, terrain::AtWater::river, terrain::AtWater::stream};
        for (std::size_t k = 0; k < places.size(); ++k) {
            if (const std::optional<terrain::WaterPlace> p = terrain::at_water_place(places[k], water_inputs_, water_)) {
                w.water[k] = std::array<float, 3>{p->cam_x, p->cam_z, p->heading_deg};
            }
        }
        // Engineer's aid (V3D-12 r11, item 5): UNMAPPED_PERF_STREAM_AT="x z
        // heading" stands the stream path at another place (m, degrees).
        const godot::PackedStringArray at = godot::OS::get_singleton()->get_environment("UNMAPPED_PERF_STREAM_AT").split(" ", false);
        if (at.size() == 3) {
            w.water[2] = std::array<float, 3>{static_cast<float>(at[0].to_float()), static_cast<float>(at[1].to_float()), static_cast<float>(at[2].to_float())};
        }
    }
    return w;
}

std::uint64_t TerrainPreview::late_total() const {
    return (near_ ? near_->counts().late : 0) + (cover_ ? cover_->counts().late : 0);
}

void TerrainPreview::perf_start() {
    // 6.1: vsync off and no frame cap for the run; neither is restored.
    if (!headless()) {
        godot::DisplayServer::get_singleton()->window_set_vsync_mode(godot::DisplayServer::VSYNC_DISABLED);
    }
    godot::Engine::get_singleton()->set_max_fps(0);
    godot::OS::get_singleton()->set_low_processor_usage_mode(false);
    godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
    rs->viewport_set_measure_render_time(get_viewport()->get_viewport_rid(), true);
    if (!headless()) {
        rs->connect("frame_post_draw", callable_mp(this, &TerrainPreview::perf_drawn));
        rs->connect("frame_pre_draw", callable_mp(this, &TerrainPreview::perf_pre_draw));
    }
    get_tree()->connect("process_frame", callable_mp(this, &TerrainPreview::perf_frame_begin));
    perf_index_ = 0;
    perf_results_.clear();
    perf_split_ = godot::OS::get_singleton()->get_environment("UNMAPPED_PERF_SPLIT") == "1";
    // Armed by the first measured frame; until then loading and the first
    // settle may take as long as they take.
    perf_watchdog_ = std::make_unique<terrain::PerfWatchdog>();
    perf_begin_path();
    perf_watch_state();
}

void TerrainPreview::perf_apply_pose(int k) {
    const terrain::PerfPose p = terrain::path_pose(perf_plan_, k, perf_world());
    fly_.x = p.x;
    fly_.y = p.y;
    fly_.z = p.z;
    fly_.heading_deg = p.heading_deg;
    fly_.pitch_deg = p.pitch_deg;
    apply_camera();
}

void TerrainPreview::perf_begin_path() {
    perf_plan_ = terrain::plan_path(perf_paths_[static_cast<std::size_t>(perf_index_)], perf_world());
    if (perf_frames_cap_ > 0) {
        perf_plan_.frames = std::min(perf_plan_.frames, perf_frames_cap_);
    }
    perf_phase_ = PerfPhase::settle;
    perf_count_ = 0;
    perf_k_ = 0;
    perf_samples_.clear();
    perf_t0_ = now_usec();
    perf_apply_pose(0);
    if (perf_plan_.path == terrain::PerfPath::shore || perf_plan_.path == terrain::PerfPath::river || perf_plan_.path == terrain::PerfPath::stream) {
        // V3D-12 6.3: the ribbon vertices drawn at the start (under 60,000 at flat at P-stream).
        godot::UtilityFunctions::print("TerrainPreview: --perf ", terrain::PERF_PATH_NAMES[static_cast<std::size_t>(perf_plan_.path)],
                                       ": ribbon vertices drawn at the start ", static_cast<int64_t>(ribbon_vertices_drawn(perf_plan_.x0, perf_plan_.z0)),
                                       ", water ", water_new_ ? "v3d12" : "v3d11");
    }
}

void TerrainPreview::perf_record(std::uint64_t frame_us) {
    godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
    const godot::RID vp = get_viewport()->get_viewport_rid();
    terrain::PerfSample s;
    s.frame_us = frame_us;
    s.gpu_us = ms_to_us(rs->viewport_get_measured_render_time_gpu(vp));
    s.render_cpu_us = ms_to_us(rs->viewport_get_measured_render_time_cpu(vp) + rs->get_frame_setup_time_cpu());
    // As built: the main thread's time of the frame, from the scene tree's
    // process_frame to the renderer's frame_pre_draw (every node's process,
    // the near tier's and the cover's attach included). Performance's
    // TIME_PROCESS, which 6.2 names, is the largest process time of the last
    // second, updated once a second, so it cannot give a percentile.
    s.main_us = perf_main_us_;
    s.calls = rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME);
    s.triangles = rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_TOTAL_PRIMITIVES_IN_FRAME);
    s.objects = rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_TOTAL_OBJECTS_IN_FRAME);
    perf_samples_.push_back(s);
    if (perf_watchdog_) {
        perf_watchdog_->arm();
    }
    PerfDiag d = perf_diag_cur_;
    d.setup = static_cast<std::uint32_t>(ms_to_us(rs->get_frame_setup_time_cpu()));
    d.vp_cpu = static_cast<std::uint32_t>(ms_to_us(rs->viewport_get_measured_render_time_cpu(vp)));
    // Round 2: pipeline compilations (Godot's counters are totals).
    const std::uint64_t pd = rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_PIPELINE_COMPILATIONS_DRAW);
    const std::uint64_t pall = pd + rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_PIPELINE_COMPILATIONS_MESH) +
                               rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_PIPELINE_COMPILATIONS_SURFACE) +
                               rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_PIPELINE_COMPILATIONS_SPECIALIZATION);
    if (!perf_samples_.empty() && perf_samples_.size() > 1) {
        d.pipelines = static_cast<std::uint32_t>(pall - std::min(pall, perf_pipelines_last_));
        d.pipe_draw = static_cast<std::uint32_t>(pd - std::min(pd, perf_pipe_draw_last_));
    }
    perf_pipelines_last_ = pall;
    perf_pipe_draw_last_ = pd;
    perf_diag_.push_back(d);
}

void TerrainPreview::perf_watch_state() {
    if (!perf_watchdog_) {
        return;
    }
    const char* phase = perf_phase_ == PerfPhase::settle ? "settle" : perf_phase_ == PerfPhase::warm ? "warm" : perf_phase_ == PerfPhase::run ? "run" : "done";
    const int frame = perf_phase_ == PerfPhase::run ? static_cast<int>(perf_samples_.size()) : perf_count_;
    perf_watchdog_->state(terrain::PERF_PATH_NAMES[static_cast<std::size_t>(perf_plan_.path)], phase, frame);
}

void TerrainPreview::perf_frame_begin() {
    if ((trace_ || replay_phase_ == ReplayPhase::run) && headless()) {
        // Headless nothing is drawn: the process frames stand in for the
        // trace and the replay (interval only; the first one 0).
        const std::uint64_t now = now_usec();
        terrain::VrFrame f;
        f.interval_us = trace_last_process_ > 0 ? now - trace_last_process_ : 0;
        trace_last_process_ = now;
        if (!vr_settled_ && scene_.layout && near_settled() && cover_settled()) {
            vr_settled_ = true;
        }
        f.settled = vr_settled_;
        f.focused = vr_active_ ? vr_focused_ : true;
        trace_frame(f, false);
        if (replay_phase_ == ReplayPhase::run) {
            replay_sample(f.interval_us);
        }
    }
    if (perf_watchdog_) {
        perf_watchdog_->stage("process");
    }
    perf_frame_t0_ = now_usec();
    perf_diag_cur_ = PerfDiag{};
    perf_process_end_ = 0;
}

void TerrainPreview::perf_pre_draw() {
    if (perf_watchdog_) {
        perf_watchdog_->stage("draw");
    }
    const std::uint64_t now = now_usec();
    perf_main_us_ = perf_frame_t0_ > 0 ? now - perf_frame_t0_ : 0;
    if (perf_process_end_ > 0) {
        perf_diag_cur_.tail = static_cast<std::uint32_t>(now - perf_process_end_);
    }
}

void TerrainPreview::perf_split_frame(int k) {
    // Diagnosis only (UNMAPPED_PERF_SPLIT=1): during the warm-up, ten frames
    // with every part drawn, then ten without each child of the preview in
    // turn, then ten without each kind of near node (by the name's pattern),
    // printing the triangles and draw calls of the last frame of each step.
    static const char* const patterns[] = {"l0", "l1", "l2", "i", "h", "b"};
    constexpr int STEP = 10;
    const int step = k / STEP;
    const int sub = k % STEP;
    std::vector<godot::Node3D*> tops;
    for (int32_t i = 0; i < get_child_count(); ++i) {
        if (auto* n = godot::Object::cast_to<godot::Node3D>(get_child(i))) {
            tops.push_back(n);
        }
    }
    const int ntop = static_cast<int>(tops.size());
    if (k == 0) {
        perf_split_visible_.clear();
        for (godot::Node3D* n : tops) {
            perf_split_visible_.push_back(n->is_visible());
        }
    }
    const int npat = static_cast<int>(sizeof patterns / sizeof patterns[0]);
    auto apply = [&](int st, bool hide) {
        if (st >= 1 && st <= ntop) {
            godot::Node3D* n = tops[static_cast<std::size_t>(st - 1)];
            const auto i = static_cast<std::size_t>(st - 1);
            n->set_visible(!hide && i < perf_split_visible_.size() && perf_split_visible_[i]);
        } else if (st > ntop && st <= ntop + npat && near_root_ != nullptr) {
            const std::string pat = patterns[st - ntop - 1];
            for (godot::Node3D* root : {near_root_, boulders_root_}) {
                if (root == nullptr) {
                    continue;
                }
                for (int32_t i = 0; i < root->get_child_count(); ++i) {
                    auto* n = godot::Object::cast_to<godot::Node3D>(root->get_child(i));
                    if (n == nullptr) {
                        continue;
                    }
                    const std::string name = to_utf8(n->get_name());
                    // n<q>s<slot>v<v>l<lod>t<k>, n<q>i<c>, n<q>h<c>, b<q>...
                    bool match = false;
                    if (pat == "b") {
                        match = name[0] == 'b';
                    } else if (pat == "i" || pat == "h") {
                        match = name[0] == 'n' && name.find(pat) != std::string::npos && name.find('s') == std::string::npos;
                    } else {
                        match = name[0] == 'n' && name.find(pat) != std::string::npos;
                    }
                    if (match) {
                        n->set_visible(!hide);
                    }
                }
            }
        }
    };
    if (sub == 0) {
        apply(step - 1, false);
        apply(step, true);
    }
    if (sub == STEP - 1) {
        godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
        const std::uint64_t tri = rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_TOTAL_PRIMITIVES_IN_FRAME);
        const std::uint64_t calls = rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME);
        std::string what = "all";
        if (step >= 1 && step <= ntop) {
            what = "without " + to_utf8(tops[static_cast<std::size_t>(step - 1)]->get_name());
        } else if (step > ntop && step <= ntop + npat) {
            what = std::string("without near names ") + patterns[step - ntop - 1];
        } else if (step > ntop + npat) {
            return;
        }
        char line[256];
        std::snprintf(line, sizeof line, "TerrainPreview: perf split %s: %s: triangles %llu, calls %llu",
                      terrain::PERF_PATH_NAMES[static_cast<std::size_t>(perf_plan_.path)], what.c_str(), static_cast<unsigned long long>(tri),
                      static_cast<unsigned long long>(calls));
        godot::UtilityFunctions::print(line);
    }
    if (k == terrain::PERF_WARMUP_FRAMES - 1) {
        apply(step, false);
    }
}

void TerrainPreview::perf_print_diag() const {
    // The frames whose main + render cpu exceed 5 ms: their count and the
    // mean of each part, then the 12 longest with every part (microseconds).
    const std::size_t n = std::min(perf_diag_.size(), perf_samples_.size());
    std::vector<std::size_t> idx;
    for (std::size_t i = 0; i < n; ++i) {
        if (perf_samples_[i].main_us + perf_samples_[i].render_cpu_us > 5000) {
            idx.push_back(i);
        }
    }
    auto cost = [this](std::size_t i) { return perf_samples_[i].main_us + perf_samples_[i].render_cpu_us; };
    std::uint64_t sum[16] = {};
    for (const std::size_t i : idx) {
        const PerfDiag& d = perf_diag_[i];
        const std::uint64_t v[16] = {perf_samples_[i].main_us, perf_samples_[i].render_cpu_us, d.head, d.ours, d.tail, d.near_attach,
                                     d.near_drop, d.cover_attach, d.cover_drop, d.setup, d.vp_cpu, d.added, d.freed, d.mm, d.node, d.free};
        for (int k = 0; k < 16; ++k) {
            sum[k] += v[k];
        }
    }
    const std::uint64_t c = idx.empty() ? 1 : idx.size();
    char line[640];
    {
        std::uint64_t mx = 0;
        std::uint64_t o8 = 0;
        std::uint64_t o11 = 0;
        for (std::size_t i = 0; i < n; ++i) {
            const std::uint64_t v = perf_samples_[i].main_us + perf_samples_[i].render_cpu_us;
            mx = std::max(mx, v);
            o8 += v > 8000 ? 1 : 0;
            o11 += v > 11100 ? 1 : 0;
        }
        std::snprintf(line, sizeof line, "TerrainPreview: perf diag %s: main + render cpu max %llu us, over 8 ms %llu, over 11.1 ms %llu",
                      terrain::PERF_PATH_NAMES[static_cast<std::size_t>(perf_plan_.path)], static_cast<unsigned long long>(mx),
                      static_cast<unsigned long long>(o8), static_cast<unsigned long long>(o11));
        godot::UtilityFunctions::print(line);
        // V3D-12 r11 (item 5): the GPU tail, which the v1 line leaves out.
        std::vector<std::uint64_t> gv;
        gv.reserve(n);
        std::uint64_t g_over = 0;
        std::uint64_t g_jump = 0;
        for (std::size_t i = 0; i < n; ++i) {
            gv.push_back(perf_samples_[i].gpu_us);
        }
        const std::uint64_t gmed = terrain::percentile(gv, 50);
        for (std::size_t i = 0; i < n; ++i) {
            g_over += gv[i] > 11100 ? 1u : 0u;
            g_jump += gv[i] > gmed + 3000 ? 1u : 0u;
        }
        std::snprintf(line, sizeof line, "TerrainPreview: perf diag %s: gpu median %llu us, p99 %llu us, max %llu us, over 11.1 ms %llu, over median + 3 ms %llu",
                      terrain::PERF_PATH_NAMES[static_cast<std::size_t>(perf_plan_.path)], static_cast<unsigned long long>(gmed),
                      static_cast<unsigned long long>(terrain::percentile(gv, 99)), static_cast<unsigned long long>(terrain::percentile(gv, 100)),
                      static_cast<unsigned long long>(g_over), static_cast<unsigned long long>(g_jump));
        godot::UtilityFunctions::print(line);
    }
    std::snprintf(line, sizeof line,
                  "TerrainPreview: perf diag %s: frames %zu, over 5 ms (main + render cpu) %zu; their means: main %llu, rcpu %llu, head %llu, "
                  "ours %llu, tail %llu, near attach %llu, near drop %llu, cover attach %llu, cover drop %llu, setup %llu, vp cpu %llu, "
                  "added %llu, freed %llu, mm %llu, node %llu, free %llu",
                  terrain::PERF_PATH_NAMES[static_cast<std::size_t>(perf_plan_.path)], n, idx.size(),
                  static_cast<unsigned long long>(sum[0] / c), static_cast<unsigned long long>(sum[1] / c),
                  static_cast<unsigned long long>(sum[2] / c), static_cast<unsigned long long>(sum[3] / c),
                  static_cast<unsigned long long>(sum[4] / c), static_cast<unsigned long long>(sum[5] / c),
                  static_cast<unsigned long long>(sum[6] / c), static_cast<unsigned long long>(sum[7] / c),
                  static_cast<unsigned long long>(sum[8] / c), static_cast<unsigned long long>(sum[9] / c),
                  static_cast<unsigned long long>(sum[10] / c), static_cast<unsigned long long>(sum[11] / c),
                  static_cast<unsigned long long>(sum[12] / c), static_cast<unsigned long long>(sum[13] / c),
                  static_cast<unsigned long long>(sum[14] / c), static_cast<unsigned long long>(sum[15] / c));
    godot::UtilityFunctions::print(line);
    for (int t = 0; t < 2; ++t) {
        const terrain::NearCells* cells = t == 0 ? near_.get() : cover_.get();
        if (cells == nullptr) {
            continue;
        }
        std::uint64_t by[6] = {};
        const auto& ls = cells->late_states();
        for (std::size_t i = perf_late_from_[static_cast<std::size_t>(t)]; i < ls.size(); ++i) {
            ++by[static_cast<int>(ls[i])];
        }
        std::snprintf(line, sizeof line, "TerrainPreview: perf diag late %s (this path): queued %llu, computing %llu, ready %llu",
                      t == 0 ? "near" : "cover", static_cast<unsigned long long>(by[1]), static_cast<unsigned long long>(by[2]),
                      static_cast<unsigned long long>(by[3]));
        godot::UtilityFunctions::print(line);
    }
    std::sort(idx.begin(), idx.end(), [&cost](std::size_t a, std::size_t b) { return cost(a) != cost(b) ? cost(a) > cost(b) : a < b; });
    auto print_frame = [this, &line](const char* what, std::size_t i) {
        const PerfDiag& d = perf_diag_[i];
        std::snprintf(line, sizeof line,
                      "TerrainPreview: perf diag %s %zu: frame %llu main %llu rcpu %llu | head %u ours %u tail %u | near attach %u drop %u | "
                      "cover attach %u drop %u | setup %u vp %u gpu %llu | added %u freed %u | mm %u node %u free %u (base %u mm %u) | "
                      "pipelines %u (draw %u)",
                      what, i, static_cast<unsigned long long>(perf_samples_[i].frame_us),
                      static_cast<unsigned long long>(perf_samples_[i].main_us),
                      static_cast<unsigned long long>(perf_samples_[i].render_cpu_us), d.head, d.ours, d.tail, d.near_attach, d.near_drop,
                      d.cover_attach, d.cover_drop, d.setup, d.vp_cpu, static_cast<unsigned long long>(perf_samples_[i].gpu_us), d.added,
                      d.freed, d.mm, d.node, d.free, d.free_base, d.free_mm, d.pipelines, d.pipe_draw);
        godot::UtilityFunctions::print(line);
    };
    for (std::size_t r = 0; r < idx.size() && r < 12; ++r) {
        print_frame("frame", idx[r]);
    }
    // Round 2: the longest frame after frame 0 (the summary's fly max), and
    // the frames that compiled pipelines.
    std::size_t worst = 0;
    std::uint64_t pipes = 0;
    std::size_t pipe_frames = 0;
    std::uint64_t added_sum = 0;
    std::uint64_t added_max = 0;
    std::uint64_t freed_sum = 0;
    for (std::size_t i = 1; i < n; ++i) {
        if (perf_samples_[i].frame_us > perf_samples_[worst].frame_us || worst == 0) {
            worst = i;
        }
        pipes += perf_diag_[i].pipelines;
        added_sum += perf_diag_[i].added;
        added_max = std::max<std::uint64_t>(added_max, perf_diag_[i].added);
        freed_sum += perf_diag_[i].freed;
        pipe_frames += perf_diag_[i].pipelines > 0 ? 1u : 0u;
    }
    if (n > 1) {
        print_frame("longest frame", worst);
    }
    const std::uint64_t frames = n > 1 ? n - 1 : 1;
    std::snprintf(line, sizeof line,
                  "TerrainPreview: perf diag %s: pipelines compiled %llu in %zu frames; nodes made per frame mean %.1f, max %llu; freed "
                  "per frame mean %.1f",
                  terrain::PERF_PATH_NAMES[static_cast<std::size_t>(perf_plan_.path)], static_cast<unsigned long long>(pipes), pipe_frames,
                  static_cast<double>(added_sum) / static_cast<double>(frames), static_cast<unsigned long long>(added_max),
                  static_cast<double>(freed_sum) / static_cast<double>(frames));
    godot::UtilityFunctions::print(line);
    std::size_t shown = 0;
    for (std::size_t i = 1; i < n && shown < 6; ++i) {
        if (perf_diag_[i].pipelines > 0) {
            print_frame("pipeline frame", i);
            ++shown;
        }
    }
}

void TerrainPreview::perf_drawn() {
    // 6.2: the frame time between successive frame_post_draw signals.
    const std::uint64_t now = now_usec();
    if (perf_phase_ == PerfPhase::run && static_cast<int>(perf_samples_.size()) < perf_k_) {
        perf_record(now - perf_last_);
    }
    perf_last_ = now;
    if (perf_watchdog_) {
        perf_watchdog_->stage("between frames");
        perf_watchdog_->beat();
    }
}

void TerrainPreview::perf_process() {
    struct WatchState {
        TerrainPreview* self;
        ~WatchState() { self->perf_watch_state(); }
    } const watch_state{this};
    if (headless() && perf_watchdog_) {
        perf_watchdog_->beat();  // nothing is drawn: a process frame is a frame
    }
    switch (perf_phase_) {
        case PerfPhase::none:
        case PerfPhase::done:
            return;
        case PerfPhase::settle: {
            // 5: wait for the near tier and the cover at the start (at most 30 s).
            perf_apply_pose(0);
            near_frame();
            markers_frame(fly_.x, fly_.y, fly_.z);
            ++perf_count_;
            const bool settled = near_settled() && cover_settled();
            const double waited = static_cast<double>(now_usec() - perf_t0_) / 1e6;
            if ((settled && perf_count_ > 3) || waited > terrain::PERF_SETTLE_MAX_S) {
                if (!settled) {
                    godot::UtilityFunctions::print("TerrainPreview: --perf ", terrain::PERF_PATH_NAMES[static_cast<std::size_t>(perf_plan_.path)],
                                                   ": near vegetation not settled after 30 s");
                }
                perf_phase_ = PerfPhase::warm;
                perf_count_ = 0;
            }
            return;
        }
        case PerfPhase::warm:
            perf_apply_pose(0);
            near_frame();
            markers_frame(fly_.x, fly_.y, fly_.z);
            if (perf_split_) {
                perf_split_frame(perf_count_);
            }
            if (++perf_count_ >= terrain::PERF_WARMUP_FRAMES) {
                perf_phase_ = PerfPhase::run;
                perf_k_ = 0;
                perf_samples_.clear();
                perf_diag_.clear();
                perf_late_from_ = {near_ ? near_->late_states().size() : 0, cover_ ? cover_->late_states().size() : 0};
                perf_late0_ = late_total();
                perf_attach_max_ = 0;
                cover_attach_max_ = 0;
                perf_last_ = now_usec();
            }
            return;
        case PerfPhase::run:
            if (headless()) {
                // Nothing is drawn: the process frames stand in (T103); the
                // main time is this process frame's so far.
                const std::uint64_t now = now_usec();
                perf_main_us_ = now - perf_frame_t0_;
                if (perf_k_ > static_cast<int>(perf_samples_.size())) {
                    perf_record(now - perf_last_);
                }
                perf_last_ = now;
            }
            if (static_cast<int>(perf_samples_.size()) >= perf_plan_.frames) {
                perf_finish_path();
                return;
            }
            if (perf_k_ < perf_plan_.frames) {
                const std::uint64_t t0 = now_usec();
                perf_diag_cur_.head = perf_frame_t0_ > 0 ? static_cast<std::uint32_t>(t0 - perf_frame_t0_) : 0;
                perf_apply_pose(perf_k_);
                near_frame();
                markers_frame(fly_.x, fly_.y, fly_.z);
                update_hud();
                perf_attach_max_ = std::max(perf_attach_max_, near_stats_.attach_usec);
                ++perf_k_;
                perf_process_end_ = now_usec();
                perf_diag_cur_.ours = static_cast<std::uint32_t>(perf_process_end_ - t0);
            }
            return;
    }
}

void TerrainPreview::perf_finish_path() {
    terrain::PerfResult r;
    r.path = perf_plan_.path;
    r.map = scene_.layout->n;
    r.quality = look_v3d09_ ? "v3d09" : terrain::quality_name(quality_);
    godot::DisplayServer* ds = godot::DisplayServer::get_singleton();
    const godot::Vector2i win = headless() ? godot::Vector2i(get_viewport()->get_visible_rect().size) : ds->window_get_size();
    r.view.width = win.x;
    r.view.height = win.y;
    if (stereo_.is_valid()) {
        r.view.eye_width = stereo_->eye_width();
        r.view.eye_height = stereo_->eye_height();
    }
    r.virtual_display = perf_virtual_;
    godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
    r.adapter = to_utf8(rs->get_video_adapter_name());
    r.driver = to_utf8(rs->get_video_adapter_api_version());
    r.refresh_hz = headless() ? 0 : static_cast<int>(std::lround(ds->screen_get_refresh_rate(ds->window_get_current_screen())));
    r.samples = perf_samples_;
    r.memory_static_bytes = static_cast<std::uint64_t>(godot::Performance::get_singleton()->get_monitor(godot::Performance::MEMORY_STATIC));
    r.cells_late = late_total() - perf_late0_;
    r.attach_max_us = std::max(perf_attach_max_, cover_attach_max_);
    r.cell_x = perf_plan_.cell_x;
    r.cell_y = perf_plan_.cell_y;
    r.moved = perf_plan_.moved();
    r.asked_x = perf_plan_.asked_x;
    r.asked_y = perf_plan_.asked_y;
    godot::UtilityFunctions::print(to_godot(terrain::perf_line(r)));
    perf_print_diag();
    perf_results_.push_back(std::move(r));
    if (++perf_index_ < static_cast<int>(perf_paths_.size())) {
        perf_begin_path();
        return;
    }
    perf_phase_ = PerfPhase::done;
    perf_watchdog_.reset();
    godot::UtilityFunctions::print(to_godot(terrain::perf_summary_line(perf_results_.front().quality, perf_results_.front().view, perf_results_)));
    if (!headless()) {
        rs->disconnect("frame_post_draw", callable_mp(this, &TerrainPreview::perf_drawn));
        rs->disconnect("frame_pre_draw", callable_mp(this, &TerrainPreview::perf_pre_draw));
    }
    get_tree()->disconnect("process_frame", callable_mp(this, &TerrainPreview::perf_frame_begin));
    get_tree()->quit(0);
}

// --- Picture metric (9.2) ------------------------------------------------------------------

int TerrainPreview::run_picture_diff() {
    bool all = true;
    for (std::size_t i = 0; i + 1 < picture_pairs_.size(); i += 2) {
        const godot::Ref<godot::Image> a = godot::Image::load_from_file(picture_pairs_[i]);
        const godot::Ref<godot::Image> b = godot::Image::load_from_file(picture_pairs_[i + 1]);
        terrain::PictureDiff d;
        if (a.is_valid() && b.is_valid()) {
            a->convert(godot::Image::FORMAT_RGB8);
            b->convert(godot::Image::FORMAT_RGB8);
            if (a->get_width() == b->get_width() && a->get_height() == b->get_height()) {
                const godot::PackedByteArray da = a->get_data();
                const godot::PackedByteArray db = b->get_data();
                d = terrain::picture_diff(std::span<const std::uint8_t>(da.ptr(), static_cast<std::size_t>(da.size())),
                                          std::span<const std::uint8_t>(db.ptr(), static_cast<std::size_t>(db.size())),
                                          static_cast<int>(a->get_width()), static_cast<int>(a->get_height()));
            }
        }
        all = all && d.pass;
        char mean[32];
        char share[32];
        std::snprintf(mean, sizeof mean, "%.3f", d.mean_abs);
        std::snprintf(share, sizeof share, "%.3f", d.over16_share * 100.0);
        godot::UtilityFunctions::print(godot::String(terrain::PERF_PREFIX) + "picture " + picture_pairs_[i].get_file() + " " +
                                       picture_pairs_[i + 1].get_file() + ": " +
                                       (d.same_size ? godot::String("mean ") + mean + ", over 16 " + share + " % (" +
                                                          godot::String::num_int64(static_cast<int64_t>(d.over16)) + " px), " +
                                                          (d.pass ? "pass" : "fail")
                                                    : godot::String("not comparable (missing or different sizes), fail")));
    }
    return all ? 0 : 1;
}

}  // namespace unmapped
