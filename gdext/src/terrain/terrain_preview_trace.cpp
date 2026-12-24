// The frame trace and its replay (frame_trace.hpp holds the file, the
// writer, the analysis and the report; this file reads the engine).
//
// --trace <file>: one record per drawn frame (headless: per process frame)
// from vr_drawn, handed to a TraceWriter (no file write, no allocation in the
// frame path); at the end the file is closed, read back and its summary
// printed after the UNMAPPED-VR line. vr_view.sh passes --trace beside the
// run's log.
//
// --replay <trace> [--replay-speed s|frames] [--replay-window t0 t1]
// [--replay-log file]: after a settle at the first pose, the camera follows
// the recorded head poses at the recorded times (or one record a frame),
// each frame's cost and node work is kept, and a census of what the camera
// would draw is taken every second and at the trace's incidents; at the end
// the report (UNMAPPED-REPLAY lines) and quit.

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/geometry_instance3d.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/xr_interface.hpp>
#include <godot_cpp/variant/plane.hpp>
#include <godot_cpp/variant/typed_array.hpp>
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

std::uint32_t ms_to_us32(double ms) { return ms > 0.0 ? static_cast<std::uint32_t>(std::llround(ms * 1000.0)) : 0u; }

std::uint32_t clamp32(std::uint64_t v) { return static_cast<std::uint32_t>(std::min<std::uint64_t>(v, UINT32_MAX)); }

terrain::VrVec3 vec(const godot::Vector3& v) { return {static_cast<double>(v.x), static_cast<double>(v.y), static_cast<double>(v.z)}; }

constexpr double RAD_TO_DEG = 57.29577951308232;

void print_lines(const std::string& text) {
    std::size_t a = 0;
    while (a < text.size()) {
        std::size_t e = text.find('\n', a);
        if (e == std::string::npos) {
            e = text.size();
        }
        godot::UtilityFunctions::print(to_godot(text.substr(a, e - a)));
        a = e + 1;
    }
}

// The pose of a node as the trace keeps it.
void pose_into(const godot::Transform3D& t, terrain::TraceRecord& r) {
    r.x = t.origin.x;
    r.y = t.origin.y;
    r.z = t.origin.z;
    const terrain::VrVec3 f = vec(-t.basis.get_column(2));
    r.heading_deg = static_cast<float>(terrain::vr_heading_deg(f));
    r.pitch_deg = static_cast<float>(terrain::vr_pitch_deg(f));
    const godot::Vector3 right = t.basis.get_column(0).normalized();
    r.roll_deg = static_cast<float>(std::asin(std::clamp(static_cast<double>(right.y), -1.0, 1.0)) * RAD_TO_DEG);
}

std::uint64_t pipelines_total() {
    godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
    return rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_PIPELINE_COMPILATIONS_DRAW) +
           rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_PIPELINE_COMPILATIONS_MESH) +
           rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_PIPELINE_COMPILATIONS_SURFACE) +
           rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_PIPELINE_COMPILATIONS_SPECIALIZATION);
}

}  // namespace

// --- The trace --------------------------------------------------------------------------------

void TerrainPreview::trace_open() {
    if (trace_path_.empty() || trace_ || !scene_.layout) {
        return;
    }
    std::error_code ec;
    const std::filesystem::path p(trace_path_);
    if (p.has_parent_path()) {
        std::filesystem::create_directories(p.parent_path(), ec);
    }
    terrain::TraceHeader h;
    h.world = to_utf8(world_path_);
    h.map = scene_.layout->n;
    h.relief = static_cast<double>(relief_.k);  // the drawn scale of the relief reading: 0.4 at --relief 1
    h.quality = terrain::quality_name(quality_);
    if (vr_active_) {
        h.view = vr_session_.iface().is_valid() && vr_session_.iface()->get_name() != godot::StringName("OpenXR") ? "vr proxy" : "vr";
    } else {
        h.view = stereo_.is_valid() ? "flat, stereo proxy" : "flat";
    }
    h.refresh = vr_session_.hz();
    const godot::PackedStringArray args = godot::OS::get_singleton()->get_cmdline_user_args();
    for (int64_t i = 0; i < args.size(); ++i) {
        h.options += (i > 0 ? " " : "") + to_utf8(args[i]);
    }
    auto w = std::make_unique<terrain::TraceWriter>();
    std::string error;
    if (!w->open(trace_path_, h, error)) {
        godot::UtilityFunctions::printerr("TerrainPreview: trace: ", to_godot(error), "; no trace");
        return;
    }
    trace_ = std::move(w);
    trace_t0_ = 0;
    trace_frame_ = 0;
    trace_last_process_ = 0;
    vr_measure_open();  // the frame hooks (vr_drawn; headless perf_frame_begin)
    spans_on_ = true;   // V3D-16 5.4
    spans_.reset();
    godot::UtilityFunctions::print("TerrainPreview: trace ", to_godot(trace_path_));
    trace_states_.clear();
    trace_state_event("start");  // V3D-14 r17 (10.5)
}

void TerrainPreview::trace_state_event(const std::string& why) {
    // V3D-14 r17 (10.5): the effective quality items, the time, the weather
    // and the motes and drops, as a line now; the sample 90 frames later.
    if (!trace_ || trace_finished_ || trace_states_.size() >= 60000) {
        return;
    }
    terrain::TraceState s;
    s.quality = terrain::quality_name(quality_);
    s.lod_scale_pm = lod_scale_pm_;
    s.impostor_scale_pm = impostor_scale_pm_;
    s.cover_radius_m = static_cast<int>(cover_radius_);
    s.near_radius_m = static_cast<int>(veg_radius_);
    s.far_end_m = far_end_;
    s.shadow_distance_m = shadow_distance_;
    s.shadow_splits = shadow_splits_;
    s.shadow_split1_pm = shadow_split1_pm_;
    s.shadow_atlas = shadow_atlas_set_ > 0 ? shadow_atlas_set_ : 4096;
    s.veg_shadows = veg_shadows_;
    s.ssao = ssao_q_;
    s.render_scale_pm = render_scale_pm_;
    if (godot::Viewport* vp = get_viewport()) {
        s.viewport_scale = static_cast<double>(vp->get_scaling_3d_scale());
        static constexpr std::array<const char*, 5> MODES = {"bilinear", "fsr", "fsr2", "metalfx spatial", "metalfx temporal"};
        const auto mode = static_cast<std::size_t>(vp->get_scaling_3d_mode());
        s.scaling_mode = mode < MODES.size() ? MODES[mode] : "other";
        const auto msaa = static_cast<int>(vp->get_msaa_3d());
        s.msaa = msaa > 0 && msaa < 4 ? 1 << msaa : 0;
        static constexpr std::array<const char*, 3> AA = {"off", "fxaa", "smaa"};
        const auto aa = static_cast<std::size_t>(vp->get_screen_space_aa());
        s.screen_aa = aa < AA.size() ? AA[aa] : "other";
        s.taa = vp->is_using_taa();
        const godot::Vector2 win = vp->get_visible_rect().size;
        s.eye_w = static_cast<int>(win.x);
        s.eye_h = static_cast<int>(win.y);
    }
    if (vr_active_ && vr_session_.iface().is_valid()) {
        const godot::Vector2 eye = vr_session_.iface()->get_render_target_size();
        s.eye_w = static_cast<int>(eye.x);
        s.eye_h = static_cast<int>(eye.y);
        s.view = vr_session_.iface()->get_name() != godot::StringName("OpenXR") ? "vr proxy" : "vr";
    } else if (stereo_.is_valid()) {
        const godot::Vector2 eye = stereo_->get_render_target_size();
        s.eye_w = static_cast<int>(eye.x);
        s.eye_h = static_cast<int>(eye.y);
        s.view = "flat, stereo proxy";
    } else {
        s.view = "flat";
    }
    s.time = terrain::time_text(time_minutes_);
    s.weather = weather_now() != nullptr ? terrain::weather_word(weather_) : "as V3D-13";
    s.wind_pm = wind_strength_now_;
    s.fireflies = mote_counts_[0];
    s.sparkles = mote_counts_[1];
    s.precip = precip_drops_in_reach();
    // r19 (10.5): state 0 in full, later states as their changes since the one before.
    const std::string text = trace_states_.empty() ? terrain::trace_state_text(s) : terrain::trace_state_changes(trace_states_.back(), s);
    trace_state_ = static_cast<std::uint16_t>(trace_states_.size());
    trace_states_.push_back(s);
    godot::UtilityFunctions::print(terrain::TRACE_PREFIX, "state ", static_cast<int64_t>(trace_state_), " at frame ", static_cast<int64_t>(trace_frame_),
                                   " (", to_godot(why), "): ", to_godot(text));
    trace_sample_ = terrain::TraceSampleSum{};
    trace_sample_why_ = why;
    trace_sample_state_ = trace_state_;
    trace_sampling_ = true;
}

void TerrainPreview::trace_frame(const terrain::VrFrame& f, bool drawn) {
    if (!trace_ || trace_finished_ || !scene_.layout) {
        return;
    }
    godot::Node3D* view = view_node();
    if (view == nullptr || !view->is_inside_tree()) {
        return;
    }
    const auto c0 = std::chrono::steady_clock::now();
    const std::uint64_t now = now_usec();
    if (trace_t0_ == 0) {
        trace_t0_ = now;
    }
    terrain::TraceRecord r;
    r.frame = trace_frame_++;
    r.t_us = now - trace_t0_;
    pose_into(view->get_global_transform(), r);
    r.above = r.y - terrain::ground_drawn(scene_.field, r.x, r.z);
    const terrain::CellHit cell = terrain::world_to_cell(*scene_.layout, r.x, r.z);
    r.cell_x = static_cast<std::int16_t>(cell.x);
    r.cell_y = static_cast<std::int16_t>(cell.y);
    r.interval_us = clamp32(f.interval_us);
    r.main_us = clamp32(f.main_us);
    r.render_cpu_us = clamp32(f.render_cpu_us);
    r.gpu_us = clamp32(f.gpu_us);
    r.flags = static_cast<std::uint8_t>((f.settled ? terrain::TRACE_SETTLED : 0u) | (f.focused ? terrain::TRACE_FOCUSED : 0u) |
                                        (terrain::excused_frame(f.interval_us, f.main_us, f.render_cpu_us, f.gpu_us) ? terrain::TRACE_EXCUSED : 0u) |
                                        (drawn ? terrain::TRACE_DRAWN : 0u));
    if (vr_active_) {
        r.mode = vr_state_.fly ? terrain::TraceMode::fly : terrain::TraceMode::foot;
        r.origin_x = static_cast<float>(vr_state_.origin.x);
        r.origin_y = static_cast<float>(vr_state_.origin.y);
        r.origin_z = static_cast<float>(vr_state_.origin.z);
        r.origin_yaw_deg = static_cast<float>(vr_state_.origin.yaw * RAD_TO_DEG);
    } else {
        r.mode = terrain::TraceMode::flat;
        r.origin_x = r.x;
        r.origin_y = r.y;
        r.origin_z = r.z;
        r.origin_yaw_deg = -r.heading_deg;
    }
    r.tour = static_cast<std::int16_t>(tour_pos_);
    if (tour_run_) {
        // V3D-16 5.5: the tour run counts past the settle and the 1 s after a jump.
        r.flags = static_cast<std::uint8_t>((static_cast<unsigned>(r.flags) & (0xFFu ^ terrain::TRACE_SETTLED)) | (tour_run_counted_ ? terrain::TRACE_SETTLED : 0u) | tour_run_flags_);
    }
    {
        // V3D-16 5.4 (trace v3): what the frame compiled, made, built and attached, and its two largest spans.
        const std::uint64_t pall = pipelines_total();
        r.pipelines = static_cast<std::uint16_t>(std::min<std::uint64_t>(pall - std::min(pall, cost_pipelines_last_), 65535));
        if (cost_pipelines_last_ == 0) {
            r.pipelines = 0;  // the first record: the totals since the start are not this frame's
        }
        cost_pipelines_last_ = pall;
        r.nodes = static_cast<std::uint16_t>(std::min<std::uint32_t>(perf_diag_cur_.added, 65535));
        r.main_cells = static_cast<std::uint16_t>(std::min<std::uint64_t>(walk_cells_main_ - std::min(walk_cells_main_, cost_cells_main_last_), 65535));
        cost_cells_main_last_ = walk_cells_main_;
        r.cells_attached = static_cast<std::uint16_t>(std::min<std::uint32_t>(perf_diag_cur_.cells_attached, 65535));
        spans_.add(terrain::Span::trace, span_trace_us_);
        spans_.finish(f.main_us + span_trace_us_);
        const auto top = spans_.top2();
        r.span1 = static_cast<std::uint16_t>(top[0].first);
        r.span2 = static_cast<std::uint16_t>(top[1].first);
        r.span1_us = static_cast<std::uint16_t>(std::min<std::uint64_t>(top[0].second, 65535));
        r.span2_us = static_cast<std::uint16_t>(std::min<std::uint64_t>(top[1].second, 65535));
        spans_.reset();
    }
    if (drawn) {
        // V3D-14 r17 (10.5): what the frame drew (three counter reads).
        godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
        r.calls = clamp32(rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME));
        r.primitives = clamp32(rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_TOTAL_PRIMITIVES_IN_FRAME));
        r.objects = clamp32(rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_TOTAL_OBJECTS_IN_FRAME));
    }
    r.state = trace_state_;
    r.fireflies = static_cast<std::uint16_t>(std::clamp(mote_counts_[0], 0, 65535));
    r.sparkles = static_cast<std::uint16_t>(std::clamp(mote_counts_[1], 0, 65535));
    r.precip = static_cast<std::uint16_t>(std::clamp(precip_drops_in_reach(), 0, 65535));
    trace_->add(r);
    // r22 (10.5): a state line when the drops in reach change by themselves
    // (none to some or back, or by a quarter), at most two a second; before,
    // a tour jump's line read "precip 0" and the drops that came with the new
    // place's map a moment later went unrecorded.
    if (!trace_states_.empty()) {
        const int drops = static_cast<int>(r.precip);
        const int last = static_cast<int>(trace_states_.back().precip);
        if (drops != last && now >= trace_drops_us_ + 500000 && ((last == 0) != (drops == 0) || std::abs(drops - last) * 4 >= std::max(last, 1))) {
            trace_drops_us_ = now;
            trace_state_event("drops");
        }
    }
    if (trace_sampling_) {
        trace_sample_.add(r);
        if (trace_sample_.frames >= terrain::TRACE_SAMPLE_FRAMES) {
            trace_sampling_ = false;
            godot::UtilityFunctions::print(terrain::TRACE_PREFIX, "sample ", static_cast<int64_t>(trace_sample_state_), " at frame ",
                                           static_cast<int64_t>(r.frame), " (", to_godot(trace_sample_why_), " + ",
                                           static_cast<int64_t>(terrain::TRACE_SAMPLE_FRAMES), " frames): ",
                                           to_godot(terrain::trace_sample_text(trace_sample_)));
        }
    }
    const auto ns = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - c0).count());
    span_trace_us_ = ns / 1000;  // V3D-16 5.4: the record's own time, in the next frame's spans
    trace_cost_ns_ += ns;
    trace_cost_max_ns_ = std::max(trace_cost_max_ns_, ns);
}

void TerrainPreview::trace_finish() {
    if (!trace_ || trace_finished_) {
        return;
    }
    trace_finished_ = true;
    const std::uint32_t frames = trace_frame_;
    const terrain::TraceWriter::Result res = trace_->finish();
    godot::UtilityFunctions::print(terrain::TRACE_PREFIX, "file ", to_godot(trace_path_), ": records ", static_cast<int64_t>(res.written), " of ",
                                   static_cast<int64_t>(frames), " frames, dropped ", static_cast<int64_t>(res.dropped),
                                   res.write_error ? ", a write failed" : "", "; recording cost mean ",
                                   godot::String::num(frames > 0 ? static_cast<double>(trace_cost_ns_) / 1000.0 / frames : 0.0, 2), " us a frame, max ",
                                   godot::String::num(static_cast<double>(trace_cost_max_ns_) / 1000.0, 1), " us");
    terrain::TraceFile file = terrain::read_trace_file(trace_path_);
    if (!file.error.empty()) {
        godot::UtilityFunctions::printerr("TerrainPreview: trace: ", to_godot(file.error));
        return;
    }
    file.states = trace_states_;  // V3D-14 r17: listed at the summary's end
    if (tour_run_) {
        tour_run_finish_lines(file);  // V3D-16 5.5: the UNMAPPED-FLAT line first
    }
    print_lines(terrain::trace_summary_text(file));
    print_lines(terrain::trace_stops_text(file));  // V3D-16 5.4
}

// --- The replay -------------------------------------------------------------------------------

void TerrainPreview::replay_start() {
    if (replay_path_.empty() || !scene_.layout) {
        return;
    }
    replay_file_ = terrain::read_trace_file(replay_path_);
    const godot::String where = godot::String("--replay ") + to_godot(replay_path_);
    if (!replay_file_.error.empty()) {
        refuse(where + godot::String(": ") + to_godot(replay_file_.error));
        get_tree()->quit(1);
        return;
    }
    if (replay_file_.header.map != 0 && replay_file_.header.map != scene_.layout->n) {
        godot::UtilityFunctions::print("TerrainPreview: replay: the trace was recorded on a map of ", replay_file_.header.map, ", this one is ",
                                       scene_.layout->n);
    }
    if (std::abs(replay_file_.header.relief - static_cast<double>(relief_.k)) > 1.0e-3) {
        godot::UtilityFunctions::print(to_godot("TerrainPreview: replay: the trace was recorded at --relief " +
                                                terrain::trace_relief_label(replay_file_.header.relief) + ", this run has --relief " +
                                                terrain::relief_option_label(relief_) + " (heights differ)"));
    }
    const auto& all = replay_file_.records;
    double t0 = all.empty() ? 0.0 : all.front().t_s();
    double t1 = all.empty() ? 0.0 : all.back().t_s();
    if (replay_window_) {
        t0 = std::max(t0, (*replay_window_)[0]);
        t1 = std::min(t1, (*replay_window_)[1]);
    }
    replay_recs_.clear();
    for (const terrain::TraceRecord& r : all) {
        if (r.t_s() >= t0 && r.t_s() <= t1) {
            replay_recs_.push_back(r);
        }
    }
    if (replay_recs_.empty()) {
        refuse(where + godot::String(": no record in the window"));
        get_tree()->quit(1);
        return;
    }
    replay_run_ = terrain::ReplayRun{};
    replay_run_.trace = replay_path_;
    replay_run_.t0 = replay_recs_.front().t_s();
    replay_run_.t1 = replay_recs_.back().t_s();
    replay_run_.speed = replay_speed_;
    replay_run_.records_in_window = replay_recs_.size();
    replay_run_.samples.reserve(replay_recs_.size() * 2 + 64);
    replay_census_at_.clear();
    for (double t = replay_run_.t0; t <= replay_run_.t1; t += 1.0) {
        replay_census_at_.push_back(t);
    }
    for (const terrain::TraceIncident& inc : terrain::replay_incidents(all, replay_run_.t0, replay_run_.t1)) {
        replay_census_at_.push_back(all[inc.worst].t_s());
    }
    std::sort(replay_census_at_.begin(), replay_census_at_.end());
    replay_census_next_ = 0;
    replay_index_ = 0;
    replay_count_ = 0;
    replay_pending_census_ = -1;
    replay_drawn_pending_ = false;
    replay_phase_ = ReplayPhase::settle;
    replay_start_us_ = now_usec();
    vr_measure_open();
    godot::UtilityFunctions::print("TerrainPreview: replay of ", static_cast<int64_t>(replay_recs_.size()), " records (", replay_run_.t0, " to ",
                                   replay_run_.t1, " s) from ", to_godot(replay_path_), ", speed ",
                                   replay_speed_ > 0.0 ? godot::String::num(replay_speed_) : godot::String("frames"));
}

void TerrainPreview::replay_apply(const terrain::TraceRecord& r) {
    fly_.x = r.x;
    fly_.y = r.y;
    fly_.z = r.z;
    fly_.heading_deg = r.heading_deg;
    fly_.pitch_deg = r.pitch_deg;
    apply_camera();
    if (replay_phase_ != ReplayPhase::run) {
        return;
    }
    // What the camera has now, against the record.
    terrain::TraceRecord got;
    pose_into(camera_->get_global_transform(), got);
    const double dx = static_cast<double>(got.x - r.x);
    const double dy = static_cast<double>(got.y - r.y);
    const double dz = static_cast<double>(got.z - r.z);
    replay_run_.max_position_error_m = std::max(replay_run_.max_position_error_m, std::sqrt(dx * dx + dy * dy + dz * dz));
    replay_run_.max_heading_error_deg =
        std::max(replay_run_.max_heading_error_deg,
                 std::abs(terrain::angle_diff_deg(static_cast<double>(got.heading_deg), static_cast<double>(r.heading_deg))));
    replay_run_.max_pitch_error_deg = std::max(replay_run_.max_pitch_error_deg, std::abs(static_cast<double>(got.pitch_deg - r.pitch_deg)));
}

void TerrainPreview::replay_process() {
    const std::uint64_t now = now_usec();
    switch (replay_phase_) {
        case ReplayPhase::off:
        case ReplayPhase::done:
            return;
        case ReplayPhase::settle:
            replay_apply(replay_recs_.front());
            near_frame();
            markers_frame(fly_.x, fly_.y, fly_.z);
            if ((near_settled() && cover_settled() && node_ops_.empty()) || now - replay_start_us_ > 30000000u) {
                replay_phase_ = ReplayPhase::warm;
                replay_count_ = 0;
            }
            return;
        case ReplayPhase::warm:
            replay_apply(replay_recs_.front());
            near_frame();
            markers_frame(fly_.x, fly_.y, fly_.z);
            if (++replay_count_ >= 90) {
                replay_phase_ = ReplayPhase::run;
                replay_start_us_ = now;
                replay_index_ = 0;
                replay_count_ = 0;
                replay_pipelines_last_ = pipelines_total();
            }
            return;
        case ReplayPhase::run:
            break;
    }
    terrain::TraceRecord r;
    if (replay_speed_ <= 0.0) {
        if (replay_index_ >= replay_recs_.size()) {
            replay_finish();
            return;
        }
        r = replay_recs_[replay_index_++];
        ++replay_run_.records_visited;
        replay_t_ = r.t_s();
    } else {
        const double t = replay_run_.t0 + static_cast<double>(now - replay_start_us_) * 1.0e-6 * replay_speed_;
        if (t > replay_run_.t1) {
            replay_finish();
            return;
        }
        r = terrain::trace_pose_at(replay_recs_, t, replay_index_);
        replay_t_ = t;
    }
    replay_apply(r);
    if (replay_census_next_ < replay_census_at_.size() && replay_census_at_[replay_census_next_] <= replay_t_) {
        while (replay_census_next_ < replay_census_at_.size() && replay_census_at_[replay_census_next_] <= replay_t_) {
            ++replay_census_next_;
        }
        replay_run_.censuses.push_back(replay_census());
        replay_pending_census_ = static_cast<int>(replay_run_.censuses.size()) - 1;
    }
    near_frame();
    markers_frame(fly_.x, fly_.y, fly_.z);
    replay_drawn_pending_ = true;
}

void TerrainPreview::replay_sample(std::uint64_t interval_us) {
    if (!replay_drawn_pending_) {
        return;
    }
    replay_drawn_pending_ = false;
    godot::RenderingServer* rs = godot::RenderingServer::get_singleton();
    const godot::RID vp = get_viewport()->get_viewport_rid();
    terrain::ReplaySample s;
    s.trace_t = replay_t_;
    s.interval_us = clamp32(interval_us);
    s.gpu_us = ms_to_us32(rs->viewport_get_measured_render_time_gpu(vp));
    s.render_cpu_us = ms_to_us32(rs->viewport_get_measured_render_time_cpu(vp) + rs->get_frame_setup_time_cpu());
    s.main_us = clamp32(perf_main_us_);
    s.calls = clamp32(rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME));
    s.primitives = clamp32(rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_TOTAL_PRIMITIVES_IN_FRAME));
    s.objects = clamp32(rs->get_rendering_info(godot::RenderingServer::RENDERING_INFO_TOTAL_OBJECTS_IN_FRAME));
    s.nodes_added = perf_diag_cur_.added;
    s.nodes_freed = perf_diag_cur_.freed;
    s.near_us = perf_diag_cur_.near_attach + perf_diag_cur_.near_drop;
    s.cover_us = perf_diag_cur_.cover_attach + perf_diag_cur_.cover_drop;
    const std::uint64_t pall = pipelines_total();
    s.pipelines = clamp32(pall - std::min(pall, replay_pipelines_last_));
    replay_pipelines_last_ = pall;
    s.census = replay_pending_census_;
    replay_pending_census_ = -1;
    replay_run_.samples.push_back(s);
}

terrain::ReplayCensus TerrainPreview::replay_census() const {
    terrain::ReplayCensus c;
    if (camera_ == nullptr || !camera_->is_inside_tree()) {
        return c;
    }
    const godot::Vector3 eye = camera_->get_global_position();
    const godot::TypedArray<godot::Plane> planes = camera_->get_frustum();
    std::vector<godot::Plane> frustum;
    for (int64_t i = 0; i < planes.size(); ++i) {
        frustum.push_back(planes[i]);
    }
    auto in_frustum = [&frustum](const godot::AABB& box) {
        const godot::Vector3 centre = box.get_center();
        const godot::Vector3 half = box.size * 0.5f;
        for (const godot::Plane& p : frustum) {
            // Outside when even the box's corner nearest the inside is over the plane.
            const float reach = std::abs(p.normal.x) * half.x + std::abs(p.normal.y) * half.y + std::abs(p.normal.z) * half.z;
            if (p.distance_to(centre) - reach > 0.0f) {
                return false;
            }
        }
        return true;
    };
    auto walk = [&](godot::Node* root, terrain::CensusRoot kind) {
        if (root == nullptr) {
            return;
        }
        const int32_t n = root->get_child_count();
        for (int32_t i = 0; i < n; ++i) {
            auto* gi = godot::Object::cast_to<godot::GeometryInstance3D>(root->get_child(i));
            if (gi == nullptr || !gi->is_visible_in_tree()) {
                continue;
            }
            const godot::AABB box = gi->get_global_transform().xform(gi->get_aabb());
            const float d = eye.distance_to(box.get_center());
            const float begin = gi->get_visibility_range_begin();
            const float end = gi->get_visibility_range_end();
            if ((end > 0.0f && d > end + gi->get_visibility_range_end_margin()) || (begin > 0.0f && d < begin)) {
                continue;
            }
            const bool shadow_only = gi->get_cast_shadows_setting() == godot::GeometryInstance3D::SHADOW_CASTING_SETTING_SHADOWS_ONLY;
            if (!shadow_only && !in_frustum(box)) {
                continue;
            }
            const std::string name = to_utf8(gi->get_name());
            const terrain::CensusKind k = shadow_only ? terrain::CensusKind::shadow : terrain::census_kind(kind, name);
            std::uint64_t count = 1;
            if (auto* mmi = godot::Object::cast_to<godot::MultiMeshInstance3D>(gi); mmi != nullptr) {
                const godot::Ref<godot::MultiMesh> mm = mmi->get_multimesh();
                if (mm.is_null()) {
                    continue;
                }
                const int32_t vis = mm->get_visible_instance_count();
                count = static_cast<std::uint64_t>(std::max(0, vis < 0 ? mm->get_instance_count() : vis));
            }
            const auto K = static_cast<std::size_t>(k);
            c.instances[K] += count;
            c.nodes[K] += 1;
        }
    };
    walk(near_root_, terrain::CensusRoot::near);
    walk(boulders_root_, terrain::CensusRoot::boulders);
    walk(cover_root_, terrain::CensusRoot::cover);
    walk(inland_water_, terrain::CensusRoot::water);
    return c;
}

void TerrainPreview::replay_finish() {
    if (replay_phase_ == ReplayPhase::done) {
        return;
    }
    replay_phase_ = ReplayPhase::done;
    print_lines(terrain::replay_report_text(replay_file_, replay_run_));
    if (!replay_log_path_.empty()) {
        std::error_code ec;
        const std::filesystem::path p(replay_log_path_);
        if (p.has_parent_path()) {
            std::filesystem::create_directories(p.parent_path(), ec);
        }
        std::ofstream out(replay_log_path_, std::ios::binary);
        out << terrain::replay_log_text(replay_file_, replay_run_);
        godot::UtilityFunctions::print("TerrainPreview: replay: ", out ? "frames written to " : "cannot write ", to_godot(replay_log_path_));
    }
    trace_finish();
    get_tree()->quit(0);
}

}  // namespace unmapped
