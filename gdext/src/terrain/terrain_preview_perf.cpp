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
    fog_on_ = q.fog;
    render_scale_pm_ = q.render_scale;
}

terrain::QualitySettings TerrainPreview::quality_in_force() const {
    terrain::QualitySettings q;
    q.shadow_distance = shadow_distance_;
    q.shadow_splits = shadow_splits_;
    q.veg_shadows = !veg_shadows_ ? terrain::VegShadows::off : veg_cards_ ? terrain::VegShadows::on : terrain::VegShadows::cards;
    q.ssao = ssao_q_;
    q.cover_radius = static_cast<int>(cover_radius_);
    q.cover_density = cover_density_;
    q.veg_radius = static_cast<int>(veg_radius_);
    q.instance_cap = instance_cap_;
    q.far_end = far_end_;
    q.lod_scale = lod_scale_pm_;
    q.fog = fog_on_;
    q.render_scale = render_scale_pm_;
    q.alpha_edge = terrain::AlphaEdge::scissor;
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
    if (godot::Viewport* vp = get_viewport(); vp != nullptr && render_scale_pm_ != 1000) {
        vp->set_scaling_3d_mode(godot::Viewport::SCALING_3D_MODE_BILINEAR);
        vp->set_scaling_3d_scale(static_cast<float>(render_scale_pm_) / 1000.0f);
    } else if (vp != nullptr && vp->get_scaling_3d_scale() != 1.0f) {
        vp->set_scaling_3d_scale(1.0f);
    }
}

bool TerrainPreview::cycle_quality() {
    if (look_v3d09_ || !scene_.layout) {
        return false;
    }
    quality_ = quality_ == terrain::Quality::flat ? terrain::Quality::vr : terrain::Quality::flat;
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
    if (scene_.tiers) {
        cover_close();
        near_close();
        near_open();
        cover_open();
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

godot::Ref<StereoProxyInterface> TerrainPreview::make_stereo_interface(int eye_w, int eye_h) {
    godot::Ref<StereoProxyInterface> iface;
    iface.instantiate();
    iface->set_eye_size(eye_w, eye_h);
    godot::XRServer* xr = godot::XRServer::get_singleton();
    if (xr == nullptr) {
        return {};
    }
    xr->add_interface(iface);
    if (!iface->initialize()) {
        xr->remove_interface(iface);
        return {};
    }
    return iface;
}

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
    perf_begin_path();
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
}

void TerrainPreview::perf_frame_begin() { perf_frame_t0_ = now_usec(); }

void TerrainPreview::perf_pre_draw() { perf_main_us_ = perf_frame_t0_ > 0 ? now_usec() - perf_frame_t0_ : 0; }

void TerrainPreview::perf_drawn() {
    // 6.2: the frame time between successive frame_post_draw signals.
    const std::uint64_t now = now_usec();
    if (perf_phase_ == PerfPhase::run && static_cast<int>(perf_samples_.size()) < perf_k_) {
        perf_record(now - perf_last_);
    }
    perf_last_ = now;
}

void TerrainPreview::perf_process() {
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
            const bool settled = near_settled() && (!cover_ || cover_->settled());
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
            if (++perf_count_ >= terrain::PERF_WARMUP_FRAMES) {
                perf_phase_ = PerfPhase::run;
                perf_k_ = 0;
                perf_samples_.clear();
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
                perf_apply_pose(perf_k_);
                near_frame();
                markers_frame(fly_.x, fly_.y, fly_.z);
                update_hud();
                perf_attach_max_ = std::max(perf_attach_max_, near_stats_.attach_usec);
                ++perf_k_;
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
    perf_results_.push_back(std::move(r));
    if (++perf_index_ < static_cast<int>(perf_paths_.size())) {
        perf_begin_path();
        return;
    }
    perf_phase_ = PerfPhase::done;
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
