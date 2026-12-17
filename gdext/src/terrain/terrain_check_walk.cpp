// V3D-15 11.2: T250 to T253, the flat walk's terrain checks (a --check run
// with --walk-check; docs/specs/v3d-15-flat-walk.md). The scene's real walk
// (its field, water and collision cells) is driven through the check hooks
// of TerrainPreview at dt 1/60, synchronously; the collision cells it needs
// are built on the main thread as it goes (late builds, excluded from the
// query time as the interactive run excludes them).

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/terrain_check.hpp"
#include "terrain/terrain_check_internal.hpp"
#include "terrain/terrain_preview.hpp"

namespace unmapped {

namespace {

godot::String to_godot(const std::string& text) { return godot::String::utf8(text.c_str(), static_cast<int64_t>(text.size())); }

std::string fmt(const char* f, double a) {
    char buf[64];
    std::snprintf(buf, sizeof buf, f, a);
    return buf;
}

struct Motion {
    std::vector<double> acc;  // |vertical acceleration| per frame, m/s^2
    double step_max = 0.0;    // the largest per-frame vertical step, m
    void add(const std::vector<double>& y, double dt) {
        for (std::size_t i = 1; i < y.size(); ++i) {
            step_max = std::max(step_max, std::abs(y[i] - y[i - 1]));
        }
        for (std::size_t i = 1; i + 1 < y.size(); ++i) {
            acc.push_back(std::abs(y[i + 1] - 2.0 * y[i] + y[i - 1]) / (dt * dt));
        }
    }
    [[nodiscard]] double p99() const {
        if (acc.empty()) {
            return 0.0;
        }
        std::vector<double> a = acc;
        std::sort(a.begin(), a.end());
        return a[std::min(a.size() - 1, static_cast<std::size_t>(0.99 * static_cast<double>(a.size())))];
    }
    [[nodiscard]] double max() const { return acc.empty() ? 0.0 : *std::max_element(acc.begin(), acc.end()); }
    [[nodiscard]] std::string text() const {
        return "vertical acceleration p99 " + fmt("%.2f", p99()) + ", max " + fmt("%.2f", max()) + " m/s^2, largest step " +
               fmt("%.3f", step_max) + " m per frame";
    }
};

#ifdef NDEBUG
constexpr bool BUDGET_ENFORCED = true;
#else
constexpr bool BUDGET_ENFORCED = false;  // a debug build's times are not the budget's
#endif

}  // namespace

bool walk_check_run(const TerrainPreview& preview) { return preview.option_given("--walk-check"); }

void run_walk_checks(TerrainPreview& preview, TerrainChecker& c) {
    const TerrainScene& scene = preview.scene();
    const terrain::FlyState start = preview.start_state();
    const double x0 = static_cast<double>(start.x), z0 = static_cast<double>(start.z);
    const std::array<int, 2> start_cell = preview.walk_cell_of(x0, z0);
    TerrainChecker::info(godot::String("walk check from cell ") + godot::String::num_int64(start_cell[0]) + " " +
                         godot::String::num_int64(start_cell[1]));

    // --- T250 and T253: eight headings, 15 s each, W held, no jumps.
    constexpr double DT = 1.0 / 60.0;
    constexpr int FRAMES = 900;
    Motion walk, old;
    bool eye_ok = true, outside_ok = true, progress_ok = true;
    double eye_low = 1e30, progress_min = 1e30;
    std::uint64_t q_sum = 0, q_max = 0, q_n = 0, place_max = 0;
    std::uint64_t first_place = 0;
    for (int h = 0; h < 8; ++h) {
        const double heading = 45.0 * h;
        const terrain::FreeResult r = preview.walk_check_place(x0, z0, heading);
        (void)r;
        place_max = std::max(place_max, preview.walk_place_build_usec());
        if (h == 0) {
            first_place = preview.walk_place_build_usec();
        }
        const terrain::WalkState& s = preview.walk_state();
        const double sx = s.x, sz = s.z;
        std::vector<double> ys{s.camera_y}, olds;
        olds.push_back(static_cast<double>(terrain::fly_floor_ground(terrain::ground_top(scene.field, static_cast<float>(s.x), static_cast<float>(s.z)),
                                                                     preview.water_level_at(static_cast<float>(s.x), static_cast<float>(s.z)),
                                                                     terrain::GROUND_MARGIN)));
        const terrain::WalkWorld world = preview.walk_world();
        for (int f = 0; f < FRAMES; ++f) {
            terrain::WalkInput in;
            in.keys.w = true;
            std::uint64_t q = 0;
            (void)preview.walk_check_step(in, DT, q);
            q_sum += q;
            q_max = std::max(q_max, q);
            ++q_n;
            const terrain::WalkState& w = preview.walk_state();
            ys.push_back(w.camera_y);
            const auto fx = static_cast<float>(w.x), fz = static_cast<float>(w.z);
            // The old fly camera pressed onto its floor on the same path
            // (ground_top + 2 m: the steps of section 3).
            olds.push_back(static_cast<double>(terrain::fly_floor_ground(terrain::ground_top(scene.field, fx, fz), preview.water_level_at(fx, fz),
                                                                         terrain::GROUND_MARGIN)));
            const double above = w.camera_y - static_cast<double>(terrain::ground_drawn(scene.field, fx, fz));
            eye_low = std::min(eye_low, above);
            eye_ok = eye_ok && above >= 1.2;
            outside_ok = outside_ok && terrain::shape_holding(world.collide, terrain::WalkVec2{w.x, w.z}) == nullptr;
        }
        const terrain::WalkState& e = preview.walk_state();
        const double dist = std::hypot(e.x - sx, e.z - sz);
        progress_min = std::min(progress_min, dist / (terrain::WALK_MPS * DT * FRAMES));
        progress_ok = progress_ok && dist >= 0.6 * terrain::WALK_MPS * DT * FRAMES;
        walk.add(ys, DT);
        old.add(olds, DT);
    }
    c.check(walk.p99() <= 6.0 && walk.max() <= 20.0, "T250 the walk's eye: " + to_godot(walk.text()));
    TerrainChecker::info("T250 the old fly camera's floor on the same paths (information): " + to_godot(old.text()));
    c.check(eye_ok, "T250 eye at least 1.2 m above the drawn ground (lowest " + to_godot(fmt("%.2f", eye_low)) + " m)");
    c.check(outside_ok, "T250 no frame inside a blocking shape");
    c.check(progress_ok, "T250 progress at least 60 % of the straight distance on every heading (least " +
                             to_godot(fmt("%.0f", 100.0 * progress_min)) + " %)");
    const double q_mean_ms = q_n > 0 ? static_cast<double>(q_sum) / static_cast<double>(q_n) / 1000.0 : 0.0;
    const double q_max_ms = static_cast<double>(q_max) / 1000.0;
    const double place_ms = static_cast<double>(first_place) / 1000.0;
    const godot::String budget = to_godot("query mean " + fmt("%.4f", q_mean_ms) + " ms, max " + fmt("%.3f", q_max_ms) + " ms over " +
                                          std::to_string(q_n) + " frames; 3 x 3 build at the first placement " + fmt("%.2f", place_ms) +
                                          " ms (largest " + fmt("%.2f", static_cast<double>(place_max) / 1000.0) + " ms); cells cached " +
                                          std::to_string(preview.walk_cells_cached()));
    if (BUDGET_ENFORCED) {
        c.check(q_mean_ms <= 0.05 && q_max_ms <= 0.2 && place_ms <= 15.0, "T253 budget: " + budget);
    } else {
        TerrainChecker::info("T253 budget (debug build, not enforced): " + budget);
    }

    // --- T251: the shapes match what is drawn (near cell of the start, the
    // 5 x 5 cells round it).
    const int m = preview.near_grid_side();
    if (!scene.v9 || m <= 0) {
        TerrainChecker::info("T251 skipped: not the V3D-09 near tier");
    } else {
        const auto in_area = [&](double X, double Z) {
            const std::array<int, 2> k = preview.walk_cell_of(X, Z);
            return std::abs(k[0] - start_cell[0]) <= 2 && std::abs(k[1] - start_cell[1]) <= 2;
        };
        std::vector<std::array<double, 2>> drawn;
        std::set<int> quads;
        for (int dy = -2; dy <= 2; ++dy) {
            for (int dx = -2; dx <= 2; ++dx) {
                quads.insert(((start_cell[1] + dy) / 16) * m + (start_cell[0] + dx) / 16);
            }
        }
        const RealModelSet& models = preview.real_models();
        for (const int q : quads) {
            for (const auto& [index, buf] : preview.near_v9_sets_now(q)) {
                const VariantModel& vm = models.variants[static_cast<std::size_t>(index)];
                if (vm.stems.empty()) {
                    continue;  // shrubs and rocks do not block
                }
                for (std::size_t k = 0; k + 16 <= buf.size(); k += 16) {
                    const double X = static_cast<double>(buf[k + 3]), Z = static_cast<double>(buf[k + 11]);
                    if (in_area(X, Z)) {
                        drawn.push_back({X, Z});
                    }
                }
            }
        }
        // Placeholder picks are drawn by the placeholder sets or the far tier.
        float f[16];
        std::size_t placeholders = 0;
        for (const terrain::Candidate& cand : terrain::place_candidates(preview.vegetation_inputs(), start_cell[0] - 2, start_cell[1] - 2,
                                                                        start_cell[0] + 3, start_cell[1] + 3)) {
            if (!terrain::tree_kind_blocks(cand.kind)) {
                continue;
            }
            const NearPick pick = near_pick(preview.vegetation_inputs(), preview.species_world(), scene.caps, models, 0, cand, f);
            if (pick.out == NearPick::Out::placeholder && in_area(static_cast<double>(cand.instance.x), static_cast<double>(cand.instance.z))) {
                drawn.push_back({static_cast<double>(cand.instance.x), static_cast<double>(cand.instance.z)});
                ++placeholders;
            }
        }
        std::vector<std::array<double, 2>> owners;
        for (int dy = -2; dy <= 2; ++dy) {
            for (int dx = -2; dx <= 2; ++dx) {
                for (const terrain::Shape& s : preview.walk_build_cell(start_cell[0] + dx, start_cell[1] + dy, true)) {
                    if (s.what != terrain::ObstacleWhat::tree || !in_area(s.ox, s.oz)) {
                        continue;
                    }
                    bool seen = false;
                    for (const auto& o : owners) {
                        seen = seen || (o[0] == s.ox && o[1] == s.oz);
                    }
                    if (!seen) {
                        owners.push_back({s.ox, s.oz});
                    }
                }
            }
        }
        const auto near_any = [](const std::array<double, 2>& p, const std::vector<std::array<double, 2>>& set) {
            for (const auto& q : set) {
                if (std::hypot(p[0] - q[0], p[1] - q[1]) <= 0.05) {
                    return true;
                }
            }
            return false;
        };
        std::size_t no_shape = 0, no_tree = 0;
        for (const auto& d : drawn) {
            no_shape += near_any(d, owners) ? 0u : 1u;
        }
        for (const auto& o : owners) {
            no_tree += near_any(o, drawn) ? 0u : 1u;
        }
        c.check(!drawn.empty() && no_shape == 0 && no_tree == 0,
                "T251 the stem circles match the drawn trees: " + godot::String::num_int64(static_cast<int64_t>(drawn.size())) + " drawn (" +
                    godot::String::num_int64(static_cast<int64_t>(placeholders)) + " placeholders), " +
                    godot::String::num_int64(static_cast<int64_t>(owners.size())) + " with circles; without a circle " +
                    godot::String::num_int64(static_cast<int64_t>(no_shape)) + ", circles without a tree " +
                    godot::String::num_int64(static_cast<int64_t>(no_tree)));
    }

    // --- T252: placements. A cell centre in a trunk or boulder near the start.
    {
        const terrain::WalkWorld world = preview.walk_world();
        bool found = false;
        const int n = scene.layout->n;
        for (int r = 0; r <= 40 && !found; ++r) {
            for (int dy = -r; dy <= r && !found; ++dy) {
                for (int dx = -r; dx <= r && !found; ++dx) {
                    if (std::max(std::abs(dx), std::abs(dy)) != r) {
                        continue;
                    }
                    const int cx = start_cell[0] + dx, cy = start_cell[1] + dy;
                    if (cx < 0 || cy < 0 || cx >= n || cy >= n) {
                        continue;
                    }
                    const terrain::Vec2 w = terrain::cell_to_world(*scene.layout, cx, cy);
                    const terrain::Shape* held = terrain::shape_holding(world.collide, terrain::WalkVec2{w.x, w.z});
                    if (held == nullptr || held->what == terrain::ObstacleWhat::rock) {
                        continue;
                    }
                    found = true;
                    const terrain::FreeResult res = preview.walk_check_place(static_cast<double>(w.x), static_cast<double>(w.z), 0.0);
                    const terrain::WalkState& s = preview.walk_state();
                    const bool out = terrain::shape_holding(world.collide, terrain::WalkVec2{s.x, s.z}) == nullptr;
                    c.check(res.found && res.moved > 0.0 && out,
                            "T252 cell " + godot::String::num_int64(cx) + " " + godot::String::num_int64(cy) + " (centre in a " +
                                terrain::obstacle_word(held->what) + "): " + to_godot(terrain::walk_free_line(res)));
                }
            }
        }
        if (!found) {
            c.check(false, "T252 no cell centre in a trunk or boulder within 40 cells of the start");
        }
        const terrain::TourParse tour = terrain::parse_tour("on foot: --at " + std::to_string(start_cell[0]) + " " + std::to_string(start_cell[1]) +
                                                            "\nhigh: --at " + std::to_string(start_cell[0]) + " " + std::to_string(start_cell[1]) +
                                                            " --above 30\nlow: --at " + std::to_string(start_cell[0]) + " " +
                                                            std::to_string(start_cell[1]) + " --above 2.2 --heading 90\n");
        bool modes = tour.error.empty() && tour.places.size() == 3;
        std::string got;
        for (const terrain::TourPlace& p : tour.places) {
            preview.walk_tour_place(p);
            got += preview.walk_state().mode == terrain::WalkMode::walk ? " walk" : " fly";
        }
        modes = modes && got == " walk fly walk";
        c.check(modes, "T252 a tour of a walk, a fly (--above 30) and a walk (--above 2.2) stop gives:" + to_godot(got));
    }
}

}  // namespace unmapped
