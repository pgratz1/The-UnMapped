// V3D-13 4.10: trees on mountains in the terrain check (spec
// docs/specs/v3d-13-mountains.md 4.10). In every water run with trees and the
// tree line on: T160, the far tier's trees per quarter of the mountains'
// relative height against the same placement without the mountain rule
// (more trees up the slopes, thinning with height, a sparse top quarter, no
// tree past the tree line) and the status line; with it off, the status says so.

#include <array>
#include <cmath>
#include <cstdint>
#include <string>

#include <godot_cpp/variant/utility_functions.hpp>

#include "terrain/alpine.hpp"
#include "terrain/terrain_check.hpp"
#include "terrain/terrain_check_internal.hpp"
#include "terrain/terrain_data.hpp"
#include "terrain/terrain_preview.hpp"
#include "terrain/vegetation.hpp"

namespace unmapped {

namespace {

godot::String num(std::uint64_t v) { return godot::String::num_int64(static_cast<std::int64_t>(v)); }

terrain::AlpineQuarters quarters(const terrain::AlpineFrame& f, const terrain::Placement& p, int n, std::uint64_t* above_line) {
    terrain::AlpineQuarters q;
    for (const std::int16_t m : f.m_pm) {
        q.cells += m >= 500 ? 1u : 0u;
    }
    for (int kind = 0; kind < 2; ++kind) {
        for (const terrain::Instance& it : p.kinds[static_cast<std::size_t>(kind)]) {
            if (above_line != nullptr && it.alpine - 1 >= terrain::ALP_TREE_LINE_T) {
                ++*above_line;
            }
            const terrain::AlpineAt a = terrain::alpine_at(f, static_cast<std::int64_t>(std::floor(it.x)) + 8 * static_cast<std::int64_t>(n),
                                                           static_cast<std::int64_t>(std::floor(it.z)) + 8 * static_cast<std::int64_t>(n));
            if (a.m >= 500) {
                ++q.trees[static_cast<std::size_t>(std::clamp(a.t / 250, 0, 3))];
            }
        }
    }
    return q;
}

}  // namespace

void run_alpine_checks(TerrainPreview& preview, TerrainChecker& c) {
    const TerrainScene& scene = preview.scene();
    const godot::String status = preview.status_text();
    const terrain::AlpineFrame* frame = preview.alpine_frame();
    if (frame == nullptr) {
        c.check(status.find("; tree line off") >= 0 || !scene.vegetation, "T160 tree line off: the status says so");
        return;
    }
    if (!scene.tiers || !scene.vegetation) {
        return;
    }
    const int n = scene.layout->n;
    std::uint64_t above = 0;
    const terrain::AlpineQuarters on = quarters(*frame, scene.placement, n, &above);
    terrain::VegetationInputs off_in = preview.vegetation_inputs();
    off_in.alpine = nullptr;
    off_in.control = {};
    const terrain::FarTier off_tier = terrain::place_far_tier(off_in, preview.instance_cap());
    const terrain::AlpineQuarters off = quarters(*frame, off_tier.placement, n, nullptr);
    const std::uint64_t all = on.trees[0] + on.trees[1] + on.trees[2] + on.trees[3];
    const godot::String line = godot::String(terrain::alpine_quarters_text(on).c_str());
    TerrainChecker::info(line + godot::String("; without the mountain rule ") + num(off.trees[0]) + ", " + num(off.trees[1]) + ", " + num(off.trees[2]) +
                         ", " + num(off.trees[3]));
    c.check(status.find(line) >= 0, godot::String("T160 the status holds '") + line + godot::String("'"));
    c.check(on.trees[1] + on.trees[2] > off.trees[1] + off.trees[2],
            "T160 more trees in the middle half of the mountains with the mountain rule (" + num(on.trees[1] + on.trees[2]) + " against " +
                num(off.trees[1] + off.trees[2]) + ")");
    c.check(on.trees[1] > on.trees[2] && on.trees[2] > on.trees[3], "T160 the forest thins with height (quarters 2 to 4)");
    c.check(on.trees[3] * 20 <= all, "T160 the top quarter is sparse (" + num(on.trees[3]) + " of " + num(all) + ")");
    c.check(above == 0, "T160 no tree past the tree line (" + num(above) + ")");
}

}  // namespace unmapped
