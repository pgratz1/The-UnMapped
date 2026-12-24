#include "terrain/perf.hpp"

#include <algorithm>
#include <cmath>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <mutex>
#include <thread>

namespace unmapped::terrain {

namespace {

constexpr double PI = 3.14159265358979323846;

std::vector<std::string> split(const std::string& text, char sep) {
    std::vector<std::string> out;
    std::size_t start = 0;
    while (true) {
        const std::size_t at = text.find(sep, start);
        out.push_back(text.substr(start, at == std::string::npos ? std::string::npos : at - start));
        if (at == std::string::npos) {
            break;
        }
        start = at + 1;
    }
    return out;
}

float wrap_heading(double h) {
    double v = std::fmod(h, 360.0);
    if (v < 0.0) {
        v += 360.0;
    }
    return static_cast<float>(v);
}

std::string num(std::uint64_t v) { return std::to_string(v); }

}  // namespace

std::optional<std::vector<PerfPath>> parse_perf_paths(const std::string& text) {
    if (text == "all") {
        return std::vector<PerfPath>{PerfPath::walk, PerfPath::rough, PerfPath::mountain, PerfPath::far, PerfPath::fly};
    }
    if (text == "water") {
        return std::vector<PerfPath>{PerfPath::shore, PerfPath::river, PerfPath::stream};
    }
    if (text.empty()) {
        return std::nullopt;
    }
    std::array<bool, PERF_PATH_COUNT> seen{};
    for (const std::string& item : split(text, ',')) {
        bool found = false;
        for (int p = 0; p < PERF_PATH_COUNT; ++p) {
            if (item == PERF_PATH_NAMES[static_cast<std::size_t>(p)]) {
                if (seen[static_cast<std::size_t>(p)]) {
                    return std::nullopt;
                }
                seen[static_cast<std::size_t>(p)] = true;
                found = true;
            }
        }
        if (!found) {
            return std::nullopt;
        }
    }
    std::vector<PerfPath> out;
    for (int p = 0; p < PERF_PATH_COUNT; ++p) {
        if (seen[static_cast<std::size_t>(p)]) {
            out.push_back(static_cast<PerfPath>(p));
        }
    }
    return out;
}

std::array<int, 2> scaled_cell(std::array<int, 2> cell1024, int n) noexcept {
    return {cell1024[0] * n / 1024, cell1024[1] * n / 1024};
}

std::array<int, 2> nearest_usable(int n, const std::function<bool(int, int)>& usable, int x, int y) {
    if (!usable || usable(x, y)) {
        return {x, y};
    }
    // Ring by ring (Chebyshev radius r); a hit at ring r may still be beaten
    // by a cell of a ring up to r * sqrt(2), so the search runs on to there.
    std::int64_t best_d2 = std::numeric_limits<std::int64_t>::max();
    std::array<int, 2> best = {x, y};
    int stop = n;
    for (int r = 1; r <= stop && r <= n; ++r) {
        for (int yy = y - r; yy <= y + r; ++yy) {
            for (int xx = x - r; xx <= x + r; ++xx) {
                if (std::max(std::abs(xx - x), std::abs(yy - y)) != r || xx < 0 || yy < 0 || xx >= n || yy >= n) {
                    continue;
                }
                const std::int64_t dx = xx - x;
                const std::int64_t dy = yy - y;
                const std::int64_t d2 = dx * dx + dy * dy;
                if (d2 > best_d2 || !usable(xx, yy)) {
                    continue;
                }
                if (d2 < best_d2 || yy < best[1] || (yy == best[1] && xx < best[0])) {
                    best_d2 = d2;
                    best = {xx, yy};
                }
            }
        }
        if (best_d2 != std::numeric_limits<std::int64_t>::max() && stop == n) {
            stop = static_cast<int>(std::ceil(std::sqrt(static_cast<double>(best_d2)))) + 1;
        }
    }
    return best;
}

int fly_frames(float length_m) noexcept {
    const double L = static_cast<double>(length_m);
    const double slow = 200.0 / PERF_STEPS_PER_S;
    const double fast = 800.0 / PERF_STEPS_PER_S;
    const double slow_end = slow * PERF_FLY_SLOW_FRAMES;  // 12,000 m
    if (L < slow_end) {
        return static_cast<int>(std::floor(L / slow)) + 1;
    }
    const int more = static_cast<int>(std::floor((L - slow_end) / fast)) + 1;
    return PERF_FLY_SLOW_FRAMES + std::min(PERF_FLY_FAST_MAX, more);
}

double fly_distance(int k) noexcept {
    const double slow = 200.0 / PERF_STEPS_PER_S;
    const double fast = 800.0 / PERF_STEPS_PER_S;
    if (k <= PERF_FLY_SLOW_FRAMES) {
        return slow * k;
    }
    return slow * PERF_FLY_SLOW_FRAMES + fast * (k - PERF_FLY_SLOW_FRAMES);
}

PerfPlan plan_path(PerfPath path, const PerfWorld& world) {
    PerfPlan plan;
    plan.path = path;
    const Layout& layout = *world.layout;
    const int n = layout.n;
    auto start_at = [&](int x, int y, bool move) {
        plan.asked_x = x;
        plan.asked_y = y;
        const std::array<int, 2> c = move ? nearest_usable(n, world.usable, x, y) : std::array<int, 2>{x, y};
        plan.cell_x = c[0];
        plan.cell_y = c[1];
        const Vec2 w = cell_to_world(layout, c[0], c[1]);
        plan.x0 = w.x;
        plan.z0 = w.z;
    };
    switch (path) {
        case PerfPath::walk:
            if (world.forest_found) {
                start_at(world.forest_x, world.forest_y, false);
            } else {
                start_at(n / 2, n / 2, false);
            }
            plan.heading0 = world.forest_north ? 0.0f : 180.0f;
            plan.frames = PERF_WALK_FRAMES;
            break;
        case PerfPath::rough: {
            const std::array<int, 2> c = scaled_cell(PERF_ROUGH_CELL, n);
            start_at(c[0], c[1], true);
            plan.heading0 = PERF_ROUGH_HEADING;
            plan.frames = PERF_WALK_FRAMES;
            break;
        }
        case PerfPath::mountain: {
            const std::array<int, 2> c = scaled_cell(PERF_MOUNTAIN_CELL, n);
            start_at(c[0], c[1], true);
            plan.y0 = world.ground(plan.x0, plan.z0) + PERF_MOUNTAIN_ABOVE;
            if (world.peak_found) {
                const Vec2 p = cell_to_world(layout, world.peak_x, world.peak_y);
                const double dx = static_cast<double>(p.x) - static_cast<double>(plan.x0);
                const double dz = static_cast<double>(p.z) - static_cast<double>(plan.z0);
                plan.heading0 = dx == 0.0 && dz == 0.0 ? 0.0f : wrap_heading(std::atan2(dx, -dz) * 180.0 / PI);
            }
            plan.frames = PERF_MOUNTAIN_FRAMES;
            break;
        }
        case PerfPath::far: {
            const std::array<int, 2> c = scaled_cell(PERF_FAR_CELL, n);
            start_at(c[0], c[1], true);
            plan.y0 = PERF_FAR_ALTITUDE;
            plan.heading0 = 0.0f;
            plan.frames = PERF_FAR_FRAMES;
            break;
        }
        case PerfPath::fly:
            start_at(std::clamp(world.forest_column, 0, n - 1), n - 1, false);
            plan.heading0 = 0.0f;
            plan.length_m = layout.spacing * static_cast<float>(n - 1);
            plan.frames = fly_frames(plan.length_m);
            break;
        case PerfPath::shore:
        case PerfPath::river:
        case PerfPath::stream: {
            // V3D-12 6.4: the --at-water place, standing at eye height.
            const auto& place = world.water[static_cast<std::size_t>(static_cast<int>(path) - static_cast<int>(PerfPath::shore))];
            start_at(n / 2, n / 2, false);
            if (place) {
                plan.x0 = (*place)[0];
                plan.z0 = (*place)[1];
                plan.heading0 = (*place)[2];
                const CellHit hit = world_to_cell(layout, plan.x0, plan.z0);
                plan.cell_x = plan.asked_x = hit.x;
                plan.cell_y = plan.asked_y = hit.y;
            }
            plan.y0 = world.ground(plan.x0, plan.z0) + PERF_EYE_M;
            plan.frames = PERF_WATER_FRAMES;
            break;
        }
    }
    return plan;
}

PerfPose path_pose(const PerfPlan& plan, int k, const PerfWorld& world) {
    PerfPose pose;
    const double t = static_cast<double>(k) / PERF_STEPS_PER_S;
    switch (plan.path) {
        case PerfPath::walk:
        case PerfPath::rough: {
            const double h = static_cast<double>(plan.heading0) * PI / 180.0;
            const double d = static_cast<double>(PERF_WALK_M_PER_S) * t;
            pose.x = static_cast<float>(static_cast<double>(plan.x0) + std::sin(h) * d);
            pose.z = static_cast<float>(static_cast<double>(plan.z0) - std::cos(h) * d);
            pose.y = world.ground(pose.x, pose.z) + PERF_EYE_M;
            pose.heading_deg = wrap_heading(static_cast<double>(plan.heading0) + 60.0 * std::sin(2.0 * PI * t / 8.0));
            pose.pitch_deg = static_cast<float>(-5.0 + 10.0 * std::sin(2.0 * PI * t / 5.0));
            break;
        }
        case PerfPath::mountain:
            // Stands 20 m up; yaw +-90 degrees over 20 s, pitch +5 to +25.
            pose.x = plan.x0;
            pose.z = plan.z0;
            pose.y = plan.y0;
            pose.heading_deg = wrap_heading(static_cast<double>(plan.heading0) + 90.0 * std::sin(2.0 * PI * t / 20.0));
            pose.pitch_deg = static_cast<float>(15.0 - 10.0 * std::cos(2.0 * PI * t / 20.0));
            break;
        case PerfPath::far:
            pose.x = plan.x0;
            pose.z = plan.z0;
            pose.y = plan.y0;
            pose.heading_deg = wrap_heading(360.0 * t / 30.0);
            pose.pitch_deg = -35.0f;
            break;
        case PerfPath::fly: {
            const double d = std::min(fly_distance(k), static_cast<double>(plan.length_m));
            pose.x = plan.x0;
            pose.z = static_cast<float>(static_cast<double>(plan.z0) - d);
            pose.y = std::max(world.ground(pose.x, pose.z) + PERF_FLY_ABOVE, PERF_FLY_ABOVE);
            pose.heading_deg = 0.0f;
            pose.pitch_deg = -8.0f;
            break;
        }
        case PerfPath::shore:
        case PerfPath::river:
        case PerfPath::stream:
            // Stands; yaw heading + 70 sin(2 pi t / 12 s), pitch -8 (stream -15) + 6 sin(2 pi t / 7 s).
            pose.x = plan.x0;
            pose.z = plan.z0;
            pose.y = plan.y0;
            pose.heading_deg = wrap_heading(static_cast<double>(plan.heading0) + 70.0 * std::sin(2.0 * PI * t / 12.0));
            pose.pitch_deg = static_cast<float>((plan.path == PerfPath::stream ? -15.0 : -8.0) + 6.0 * std::sin(2.0 * PI * t / 7.0));
            break;
    }
    return pose;
}

std::uint64_t percentile(std::vector<std::uint64_t> values, int q) {
    if (values.empty()) {
        return 0;
    }
    std::sort(values.begin(), values.end());
    const auto n = static_cast<std::uint64_t>(values.size());
    const std::uint64_t rank = (static_cast<std::uint64_t>(q) * n + 99) / 100;  // ceil(q n / 100)
    return values[static_cast<std::size_t>(std::clamp<std::uint64_t>(rank, 1, n) - 1)];
}

std::string ms_truncated(std::uint64_t usec) {
    const std::uint64_t tenths = usec / 100;
    return num(tenths / 10) + "." + num(tenths % 10);
}

std::string perf_view_text(const PerfView& view) {
    std::string s = std::to_string(view.width) + "x" + std::to_string(view.height);
    if (view.eye_width > 0) {
        s += std::string(view.route_b ? " stereo-b " : " stereo ") + std::to_string(view.eye_width) + "x" + std::to_string(view.eye_height);
    }
    return s;
}

PerfFigures perf_figures(std::span<const PerfSample> samples) {
    PerfFigures f;
    std::vector<std::uint64_t> frame;
    std::vector<std::uint64_t> gpu;
    std::vector<std::uint64_t> render;
    std::vector<std::uint64_t> main;
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const PerfSample& s = samples[i];
        frame.push_back(s.frame_us);
        gpu.push_back(s.gpu_us);
        render.push_back(s.render_cpu_us);
        main.push_back(s.main_us);
        f.frame_max = std::max(f.frame_max, s.frame_us);
        if (i > 0) {
            f.frame_max_after_first = std::max(f.frame_max_after_first, s.frame_us);
            f.over_22_2_after_first += s.frame_us > 22200 ? 1u : 0u;
            f.excused_after_first += excused_frame(s.frame_us, s.main_us, s.render_cpu_us, s.gpu_us) ? 1u : 0u;
        }
        f.excused += excused_frame(s.frame_us, s.main_us, s.render_cpu_us, s.gpu_us) ? 1u : 0u;
        f.over_11_1 += s.frame_us > 11100 ? 1u : 0u;
        f.over_13_9 += s.frame_us > 13900 ? 1u : 0u;
        f.over_22_2 += s.frame_us > 22200 ? 1u : 0u;
        f.calls_max = std::max(f.calls_max, s.calls);
        f.triangles_max = std::max(f.triangles_max, s.triangles);
        f.objects_max = std::max(f.objects_max, s.objects);
    }
    f.frame_median = percentile(frame, 50);
    f.frame_p95 = percentile(frame, 95);
    f.frame_p99 = percentile(frame, 99);
    f.gpu_median = percentile(gpu, 50);
    f.gpu_p95 = percentile(gpu, 95);
    f.render_median = percentile(render, 50);
    f.render_p95 = percentile(render, 95);
    f.main_median = percentile(main, 50);
    f.main_p95 = percentile(main, 95);
    return f;
}

std::string perf_line(const PerfResult& r) {
    const PerfFigures f = perf_figures(r.samples);
    const auto m = [](std::uint64_t us) { return ms_truncated(us); };
    std::string s = PERF_PREFIX;
    s += PERF_PATH_NAMES[static_cast<std::size_t>(r.path)];
    s += " map " + std::to_string(r.map) + " quality " + r.quality + " view " + perf_view_text(r.view);
    s += std::string(" display ") + (r.virtual_display ? "virtual" : "real");
    s += " gpu \"" + r.adapter + "\" driver \"" + r.driver + "\" refresh " + std::to_string(r.refresh_hz);
    s += ": frames " + num(r.samples.size());
    s += "; frame median " + m(f.frame_median) + ", p95 " + m(f.frame_p95) + ", p99 " + m(f.frame_p99) + ", max " + m(f.frame_max) +
         " ms, over 11.1 " + num(f.over_11_1) + ", over 13.9 " + num(f.over_13_9) + ", over 22.2 " + num(f.over_22_2) + " (excused " +
         num(f.excused) + ")";
    s += "; gpu median " + m(f.gpu_median) + ", p95 " + m(f.gpu_p95) + " ms";
    s += "; render cpu median " + m(f.render_median) + ", p95 " + m(f.render_p95) + " ms";
    s += "; main median " + m(f.main_median) + ", p95 " + m(f.main_p95) + " ms";
    s += "; calls max " + num(f.calls_max) + ", triangles max " + num(f.triangles_max) + ", objects max " + num(f.objects_max);
    s += "; memory static " + ms_truncated(r.memory_static_bytes * 1000 / (1024 * 1024)) + " MB";
    s += "; cells late " + num(r.cells_late) + ", attach max " + num(r.attach_max_us) + " us";
    s += "; cell (" + std::to_string(r.cell_x) + ", " + std::to_string(r.cell_y) + ")";
    if (r.moved) {
        s += " moved from (" + std::to_string(r.asked_x) + ", " + std::to_string(r.asked_y) + ")";
    }
    return s;
}

std::vector<std::string> perf_verdict(const std::string& quality, std::span<const PerfResult> results) {
    std::array<bool, 7> miss{};  // V1 to V6 by index 1 to 6
    for (const PerfResult& r : results) {
        const PerfFigures f = perf_figures(r.samples);
        if (quality == "vr") {
            const bool frame_ok = f.frame_p95 <= 9000 && f.frame_p99 <= 11100;
            switch (r.path) {
                case PerfPath::walk:
                    miss[1] = miss[1] || !frame_ok;
                    miss[4] = miss[4] || !(f.gpu_p95 <= 8000 && f.main_p95 <= 6000);
                    break;
                case PerfPath::rough:
                case PerfPath::mountain:
                case PerfPath::far:
                    miss[2] = miss[2] || !frame_ok;
                    break;
                case PerfPath::fly:
                    // Q-V3D-10-8: excused frames over 22.2 do not count.
                    miss[3] = miss[3] || f.over_22_2_after_first > f.excused_after_first || f.over_11_1 * 1000 > 5 * r.samples.size();
                    break;
                case PerfPath::shore:
                case PerfPath::river:
                case PerfPath::stream:
                    miss[1] = miss[1] || !frame_ok;  // V3D-12 6.3: V1's bounds
                    break;
            }
        } else {
            miss[6] = miss[6] || f.frame_p99 > 16700;
        }
    }
    std::vector<std::string> out;
    for (int i = 1; i <= 6; ++i) {
        if (miss[static_cast<std::size_t>(i)]) {
            out.push_back("V" + std::to_string(i));
        }
    }
    return out;
}

std::string perf_summary_line(const std::string& quality, const PerfView& view, std::span<const PerfResult> results) {
    std::array<std::string, PERF_PATH_COUNT> p95;
    p95.fill("-");
    std::string fly_max = "-";
    std::string fly_over = "-";
    std::string fly_excused = "-";
    for (const PerfResult& r : results) {
        const PerfFigures f = perf_figures(r.samples);
        p95[static_cast<std::size_t>(r.path)] = ms_truncated(f.frame_p95);
        if (r.path == PerfPath::fly) {
            fly_max = ms_truncated(f.frame_max_after_first);
            fly_over = num(f.over_22_2_after_first);
            fly_excused = num(f.excused_after_first);
        }
    }
    const std::vector<std::string> missed = perf_verdict(quality, results);
    std::string verdict = "met";
    if (!missed.empty()) {
        verdict = "missed: ";
        for (std::size_t i = 0; i < missed.size(); ++i) {
            verdict += (i == 0 ? "" : ", ") + missed[i];
        }
    }
    std::string water;
    if (p95[5] != "-" || p95[6] != "-" || p95[7] != "-") {
        water = ", shore p95 " + p95[5] + ", river p95 " + p95[6] + ", stream p95 " + p95[7];  // V3D-12 6.4
    }
    return std::string(PERF_PREFIX) + "summary " + quality + " " + perf_view_text(view) + ": walk p95 " + p95[0] + ", rough p95 " + p95[1] +
           ", mountain p95 " + p95[2] + ", far p95 " + p95[3] + ", fly max " + fly_max + ", over 22.2 " + fly_over + " (excused " + fly_excused + ")" +
           water + "; verdict " + verdict;
}

std::string vr_summary_line(const VrSummary& v) {
    std::vector<std::uint64_t> interval;
    std::vector<std::uint64_t> own;
    std::vector<std::uint64_t> gpu;
    std::vector<std::uint64_t> main;
    std::vector<std::uint64_t> render;
    std::uint64_t total_us = 0;
    std::uint64_t interval_max = 0;
    std::uint64_t own_over = 0;
    std::uint64_t over_16_7 = 0;
    std::uint64_t over_22_2 = 0;
    std::uint64_t excused = 0;
    for (const VrFrame& f : v.frames) {
        if (!f.settled || !f.focused) {
            continue;
        }
        const std::uint64_t o = vr_own_us(f);
        interval.push_back(f.interval_us);
        own.push_back(o);
        gpu.push_back(f.gpu_us);
        main.push_back(f.main_us);
        render.push_back(f.render_cpu_us);
        total_us += f.interval_us;
        interval_max = std::max(interval_max, f.interval_us);
        own_over += o > 11100 ? 1u : 0u;
        over_16_7 += f.interval_us > 16700 ? 1u : 0u;
        over_22_2 += f.interval_us > 22200 ? 1u : 0u;
        excused += excused_frame(f.interval_us, f.main_us, f.render_cpu_us, f.gpu_us) ? 1u : 0u;
    }
    const auto m = [](std::uint64_t us) { return ms_truncated(us); };
    std::string s = VR_PREFIX;
    s += "map " + std::to_string(v.map) + " quality " + v.quality + " eye " + std::to_string(v.eye_width) + "x" + std::to_string(v.eye_height);
    s += " refresh " + std::to_string(v.refresh_hz) + " gpu \"" + v.adapter + "\" runtime \"" + v.runtime + "\"";
    s += ": frames " + num(interval.size()) + ", seconds " + ms_truncated(total_us / 1000);
    s += "; interval median " + m(percentile(interval, 50)) + ", p95 " + m(percentile(interval, 95)) + ", p99 " + m(percentile(interval, 99)) +
         ", max " + m(interval_max) + " ms";
    s += "; own median " + m(percentile(own, 50)) + ", p95 " + m(percentile(own, 95)) + ", p99 " + m(percentile(own, 99)) + " ms";
    s += "; gpu median " + m(percentile(gpu, 50)) + ", p95 " + m(percentile(gpu, 95)) + " ms";
    s += "; main median " + m(percentile(main, 50)) + ", p95 " + m(percentile(main, 95)) + " ms";
    s += "; render cpu median " + m(percentile(render, 50)) + ", p95 " + m(percentile(render, 95)) + " ms";
    s += "; own over 11.1 " + num(own_over) + "; interval over 16.7 " + num(over_16_7) + ", over 22.2 " + num(over_22_2) + " (excused " +
         num(excused) + "); shots " + std::to_string(v.shots);
    return s;
}

QualitySettings quality_settings(Quality level) noexcept {
    QualitySettings s;
    if (level == Quality::vr) {
        s.shadow_distance = 400;
        s.shadow_splits = 2;
        // V3D-14 6.13: Godot's float fit far from the origin moves the first
        // split's grid by a random part of a texel every frame along the
        // light's x axis (shadow_fit.hpp); the jitter is at most half a texel,
        // so the texel is made 4 times finer: the first split to 20 m (was
        // 40) and an atlas of 8192 (3.4 cm -> 0.86 cm along x).
        s.shadow_split1 = 50;
        s.shadow_atlas = 8192;
        s.veg_shadows = VegShadows::cards;
        s.ssao = false;
        // Headset feedback 1 (cover pop-in): 64 -> 88 m, so cover is full to
        // 33 m and gone by 55 m; the stereo proxy at the forest start drew
        // 22 % more cover at 96 m for +0.2 ms GPU (9.6 -> 9.8 ms).
        s.cover_radius = 88;
        s.cover_density = 500;
        s.veg_radius = 1536;
        s.instance_cap = 1000000;
        s.far_end = 4000;
        s.lod_scale = 500;  // reduction round 1 (was 700): the 2048 rough spot, LOD 1 dominated
        // Headset feedback 3 (M): billboards seen across a clearing; the
        // model-to-impostor switch at 120 m for trees (was 75 m by
        // lod_scale), 64 m for shrubs (was 40). Stereo proxy, seed 42 at
        // 1024 (Xvfb): triangles max +17 % walk, +28 % rough, +42 % fly
        // against 500; 1000 (150 m) gave +33, +63 and +81 %.
        s.impostor_scale = 800;
        s.fog = true;
        // Headset feedback 1: the Quest 3 under SteamVR asks for 2368 x 2536
        // per eye (the proxy assumed 2064 x 2208); 0.87 draws the proxy's
        // pixel count (sqrt(2064 2208 / (2368 2536)) = 0.871), the GPU cost
        // the 90 Hz budget was tuned at. --render-scale overrides it.
        s.render_scale = 870;
        s.alpha_edge = AlphaEdge::scissor;
        s.water_fade = 800;  // V3D-12 6.2
        s.water_glint_soft = true;
    }
    return s;
}

const char* quality_name(Quality level) noexcept { return level == Quality::vr ? "vr" : "flat"; }

ResolvedQuality resolve_quality(Quality level, const QualityOverrides& g) {
    ResolvedQuality r;
    r.settings = quality_settings(level);
    QualitySettings& s = r.settings;
    auto take = [&r](const auto& opt, auto& field, const char* name) {
        if (opt && *opt != field) {
            field = *opt;
            r.overrides.emplace_back(name);
        }
    };
    const int level_distance = s.shadow_distance;
    take(g.shadow_distance, s.shadow_distance, "shadow-distance");
    if (g.keep_split1_m && s.shadow_distance != level_distance) {
        s.shadow_split1 = shadow_split1_keep(s.shadow_split1, level_distance, s.shadow_distance);  // V3D-16 r13
    }
    take(g.shadow_splits, s.shadow_splits, "shadow-splits");
    take(g.veg_shadows, s.veg_shadows, "veg-shadows");
    take(g.ssao, s.ssao, "ssao");
    take(g.cover_radius, s.cover_radius, "cover-radius");
    take(g.cover_density, s.cover_density, "cover-density");
    take(g.veg_radius, s.veg_radius, "veg-radius");
    take(g.instance_cap, s.instance_cap, "instance-cap");
    take(g.far_end, s.far_end, "far-end");
    take(g.lod_scale, s.lod_scale, "lod-scale");
    take(g.impostor_scale, s.impostor_scale, "impostor-scale");
    take(g.fog, s.fog, "fog");
    take(g.render_scale, s.render_scale, "render-scale");
    take(g.alpha_edge, s.alpha_edge, "alpha-edge");
    take(g.water_fade, s.water_fade, "water-fade");
    take(g.water_glint_soft, s.water_glint_soft, "water-glint");
    return r;
}

int shadow_split1_keep(int level_pm, int level_distance, int distance) noexcept {
    if (distance <= 0) {
        return level_pm;
    }
    const long long pm = (static_cast<long long>(level_pm) * level_distance + distance / 2) / distance;
    return static_cast<int>(pm < 1 ? 1 : pm > 900 ? 900 : pm);
}

std::string quality_status(Quality level, const std::vector<std::string>& overrides, bool pending) {
    std::string s = std::string("quality: ") + quality_name(level);
    if (pending) {
        s += " from the next open";
    }
    if (!overrides.empty()) {
        s += "; overrides ";
        for (std::size_t i = 0; i < overrides.size(); ++i) {
            s += (i == 0 ? "" : ", ") + overrides[i];
        }
    }
    return s;
}

bool quality_needs_reopen(const QualitySettings& drawn, const QualitySettings& wanted) noexcept {
    return drawn.instance_cap != wanted.instance_cap || drawn.far_end != wanted.far_end;
}

std::optional<Quality> parse_quality(const std::string& text) {
    if (text == "flat") {
        return Quality::flat;
    }
    if (text == "vr") {
        return Quality::vr;
    }
    return std::nullopt;
}

bool parse_look_v3d09(const std::string& text) { return text == "all"; }

std::optional<int> parse_int_range(const std::string& text, int lo, int hi) {
    if (text.empty() || text.size() > 9) {
        return std::nullopt;
    }
    for (const char ch : text) {
        if (ch < '0' || ch > '9') {
            return std::nullopt;
        }
    }
    const int v = std::stoi(text);
    if (v < lo || v > hi) {
        return std::nullopt;
    }
    return v;
}

std::optional<std::array<int, 2>> parse_stereo_size(const std::string& text) {
    const std::size_t at = text.find('x');
    if (at == std::string::npos) {
        return std::nullopt;
    }
    const std::optional<int> w = parse_int_range(text.substr(0, at), 512, 4096);
    const std::optional<int> h = parse_int_range(text.substr(at + 1), 512, 4096);
    if (!w || !h) {
        return std::nullopt;
    }
    return std::array<int, 2>{*w, *h};
}

std::optional<int> parse_shadow_splits(const std::string& text) {
    if (text == "1" || text == "2" || text == "4") {
        return text[0] - '0';
    }
    return std::nullopt;
}

std::optional<VegShadows> parse_veg_shadows(const std::string& text) {
    if (text == "on") {
        return VegShadows::on;
    }
    if (text == "cards") {
        return VegShadows::cards;
    }
    if (text == "off") {
        return VegShadows::off;
    }
    return std::nullopt;
}

std::optional<bool> parse_on_off(const std::string& text) {
    if (text == "on") {
        return true;
    }
    if (text == "off") {
        return false;
    }
    return std::nullopt;
}

std::optional<AlphaEdge> parse_alpha_edge(const std::string& text) {
    if (text == "scissor") {
        return AlphaEdge::scissor;
    }
    return std::nullopt;
}

std::string perf_conflict_refusal(std::span<const std::string> given) {
    for (const char* option : PERF_CONFLICTS) {
        if (std::find(given.begin(), given.end(), std::string(option)) != given.end()) {
            return std::string("--perf cannot be combined with ") + option;
        }
    }
    return {};
}

PictureDiff picture_diff(std::span<const std::uint8_t> a, std::span<const std::uint8_t> b, int w, int h) {
    PictureDiff d;
    const std::size_t pixels = w > 0 && h > 0 ? static_cast<std::size_t>(w) * static_cast<std::size_t>(h) : 0;
    d.same_size = pixels > 0 && a.size() == 3 * pixels && b.size() == 3 * pixels;
    if (!d.same_size) {
        return d;
    }
    std::uint64_t sum = 0;
    for (std::size_t p = 0; p < pixels; ++p) {
        int worst = 0;
        for (std::size_t c = 0; c < 3; ++c) {
            const int diff = std::abs(static_cast<int>(a[3 * p + c]) - static_cast<int>(b[3 * p + c]));
            sum += static_cast<std::uint64_t>(diff);
            worst = std::max(worst, diff);
        }
        d.over16 += worst > 16 ? 1u : 0u;
    }
    d.mean_abs = static_cast<double>(sum) / static_cast<double>(3 * pixels);
    d.over16_share = static_cast<double>(d.over16) / static_cast<double>(pixels);
    d.pass = d.mean_abs <= PICTURE_MEAN_MAX && d.over16_share <= PICTURE_OVER16_MAX;
    return d;
}

// --- The bench's watchdog ----------------------------------------------------------------

std::string perf_hang_line(const char* path, const char* phase, const char* stage, int frame) {
    return std::string(PERF_PREFIX) + "hang path " + path + " phase " + phase + " in " + stage + " frame " + std::to_string(frame);
}

namespace {

std::int64_t steady_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

}  // namespace

struct PerfWatchdog::Impl {
    int timeout_ms = PERF_HANG_TIMEOUT_MS;
    OnHang on_hang;
    std::mutex m;
    std::condition_variable cv;
    bool stop = false;
    std::thread thread;
};

PerfWatchdog::PerfWatchdog(int timeout_ms, OnHang on_hang) : impl_(std::make_unique<Impl>()) {
    impl_->timeout_ms = timeout_ms;
    timeout_ms_.store(timeout_ms);
    impl_->on_hang = std::move(on_hang);
    impl_->thread = std::thread([this] { loop(); });
}

PerfWatchdog::~PerfWatchdog() {
    {
        const std::lock_guard<std::mutex> lock(impl_->m);
        impl_->stop = true;
    }
    impl_->cv.notify_all();
    impl_->thread.join();
}

void PerfWatchdog::state(const char* path, const char* phase, int frame) noexcept {
    path_.store(path);
    phase_.store(phase);
    frame_.store(frame);
}

void PerfWatchdog::stage(const char* what) noexcept { stage_.store(what); }

void PerfWatchdog::arm() noexcept {
    last_ms_.store(steady_ms());
    armed_.store(true);
}

void PerfWatchdog::beat() noexcept { last_ms_.store(steady_ms()); }

void PerfWatchdog::loop() {
    // Wakes a few times a second at most; a hang is reported within a
    // quarter of the timeout (capped at 1 s) after it is due.
    // The allowance may change (set_timeout_ms), so the step is taken anew.
    std::unique_lock<std::mutex> lock(impl_->m);
    for (;;) {
        const auto step = std::chrono::milliseconds(std::clamp(timeout_ms_.load() / 4, 1, 1000));
        if (impl_->cv.wait_for(lock, step, [this] { return impl_->stop; })) {
            return;
        }
        if (!armed_.load() || steady_ms() - last_ms_.load() < timeout_ms_.load()) {
            continue;
        }
        const std::string line = perf_hang_line(path_.load(), phase_.load(), stage_.load(), frame_.load());
        fired_.store(true);
        if (impl_->on_hang) {
            impl_->on_hang(line);
            return;
        }
        std::fputs((line + "\n").c_str(), stdout);
        std::fflush(stdout);
        std::fflush(stderr);
        std::_Exit(PERF_HANG_EXIT);
    }
}

void VrFrameLog::add(const VrFrame& f) {
    const std::lock_guard<std::timed_mutex> lock(m_);
    frames_.push_back(f);
    count_.store(frames_.size());
}

std::vector<VrFrame> VrFrameLog::take() {
    const std::lock_guard<std::timed_mutex> lock(m_);
    std::vector<VrFrame> out = std::move(frames_);
    frames_.clear();
    count_.store(0);
    return out;
}

std::optional<std::vector<VrFrame>> VrFrameLog::try_copy(int wait_ms) const {
    std::unique_lock<std::timed_mutex> lock(m_, std::defer_lock);
    if (!lock.try_lock_for(std::chrono::milliseconds(wait_ms))) {
        return std::nullopt;
    }
    return frames_;
}

std::string vr_hang_line(int timeout_ms) {
    return "TerrainPreview: vr: the OpenXR runtime stopped answering (no frame for " + std::to_string(timeout_ms / 1000) + " s); quitting";
}

std::string vr_first_frame_line(int timeout_ms) {
    return "TerrainPreview: vr: no first frame was rendered in " + std::to_string(timeout_ms / 1000) + " s; quitting";
}

std::string vr_hang_report(int timeout_ms, const std::string& summary_line, std::size_t frames, bool first_frame_rendered) {
    std::string out = (first_frame_rendered ? vr_hang_line(timeout_ms) : vr_first_frame_line(timeout_ms)) + "\n";
    out += summary_line.empty() ? std::string(VR_PREFIX) + "watchdog: " + std::to_string(frames) + " frames recorded, no summary" : summary_line;
    return out + "\n";
}

std::string vr_end_line(const char* what) {
    return std::string("TerrainPreview: vr: the OpenXR runtime reports ") + what + "; quitting";
}

std::size_t node_ops_make(bool streaming, bool after_jump, std::size_t backlog, std::size_t per_frame, std::size_t max) noexcept {
    const std::size_t share = std::max(per_frame, (backlog + 7) / 8);
    if (!streaming) {
        return share;
    }
    return std::min(after_jump ? per_frame : max, share);
}

int jump_cap_frames(int left, double moved_m, bool on) noexcept {
    if (on && moved_m > JUMP_CUT_M) {
        return JUMP_CAP_FRAMES;
    }
    return left > 0 ? left - 1 : 0;
}

}  // namespace unmapped::terrain
