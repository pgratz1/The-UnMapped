// T110 (V3D-11 headset feedback 1, the relief preview): a run with --relief
// other than 1 checks that the ground Terrain3D draws, the VR rig's ground,
// a tree and a lake surface all sit on the world's heights mapped by
// Relief::map, and prints the control and colour hashes, which the CMake
// check compares with the k = 1 detail run's (the same places are snow, rock
// and forest at every k). The other checks pin the k = 1 heights and are
// left to the other runs.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include "terrain/detail.hpp"
#include "terrain/terrain_check.hpp"
#include "terrain/terrain_check_internal.hpp"
#include "terrain/terrain_data.hpp"
#include "terrain/terrain_preview.hpp"
#include "terrain/vegetation.hpp"

namespace unmapped {

namespace {

godot::String hex16(std::uint64_t v) {
    char buffer[24];
    std::snprintf(buffer, sizeof buffer, "%016llx", static_cast<unsigned long long>(v));
    return godot::String(buffer);
}

godot::String cm(double metres) { return godot::String::num(metres * 100.0, 2) + " cm"; }

}  // namespace

bool relief_run(const TerrainPreview& preview) { return !preview.relief_option().identity(); }

void run_relief_check(TerrainPreview& preview, const TerrainCheckOptions& options, TerrainChecker& c) {
    const TerrainScene& scene = preview.scene();
    const terrain::Relief& rel = preview.relief_option();
    const terrain::GroundField& field = scene.field;
    const terrain::Layout& fl = field.layout;
    const terrain::Layout& layout = *scene.layout;
    const int n = layout.n;
    const bool present = options.expect_terrain3d == "present";
    c.check(field.relief.k == rel.k, "T110 the field carries relief " + godot::String(terrain::relief_label(rel.k).c_str()));
    if (scene.plan == nullptr || scene.detail_spacing == 0) {
        c.check(false, "T110 needs a ground-detail run");
        return;
    }
    // The world's own field, unscaled, from the plan (the check's own build).
    const terrain::GroundField own = terrain::build_ground_field(*scene.plan);
    c.check(own.heights.size() == field.heights.size(), "T110 the world's field has the drawn field's size");
    if (own.heights.size() != field.heights.size()) {
        return;
    }
    // The drawn field against the mapped world field at every vertex.
    double worst_field = 0.0;
    float own_max = -1e9f;
    float drawn_max = -1e9f;
    for (std::size_t k = 0; k < own.heights.size(); ++k) {
        worst_field = std::max(worst_field, static_cast<double>(std::abs(field.heights[k] - rel.map(own.heights[k]))));
        own_max = std::max(own_max, own.heights[k]);
        drawn_max = std::max(drawn_max, field.heights[k]);
    }
    TerrainChecker::info("T110 relief " + godot::String(terrain::relief_label(rel.k).c_str()) + ": highest ground " +
                         godot::String::num(static_cast<double>(own_max), 1) + " m in the world, " +
                         godot::String::num(static_cast<double>(drawn_max), 1) + " m drawn");
    c.check(worst_field <= 0.02, "T110 every vertex of the drawn field equals the mapped world height within 2 cm (worst " +
                                     cm(worst_field) + ")");

    // Land points: get_height (Terrain3D) and ground_drawn (the VR rig, the
    // flat camera's ground_top) against the mapped world surface.
    godot::Node3D* t3d = preview.terrain_node();
    godot::Object* data = (present && t3d != nullptr) ? static_cast<godot::Object*>(t3d->call("get_data")) : nullptr;
    c.check(!present || data != nullptr, "T110 Terrain3D's data");
    int land = 0;
    double worst_t3d = 0.0;
    double worst_rig = 0.0;
    double worst_top = 0.0;
    for (int k = 0; k < 4096 && land < 48; ++k) {
        const int x = (97 * k + 13) % fl.n;
        const int y = (89 * k + 7) % fl.n;
        const float h = own.heights[static_cast<std::size_t>(y) * static_cast<std::size_t>(fl.n) + static_cast<std::size_t>(x)];
        if (h < 5.0f) {
            continue;
        }
        ++land;
        const terrain::Vec2 w = terrain::cell_to_world(fl, x, y);
        if (data != nullptr) {
            const double g = static_cast<double>(data->call("get_height", godot::Vector3(w.x, 0.0f, w.z)));
            worst_t3d = std::max(worst_t3d, std::abs(g - static_cast<double>(rel.map(h))));
        }
        // Inside the cell square, off the vertices.
        const float X = w.x + 0.37f * fl.spacing;
        const float Z = w.z + 0.71f * fl.spacing;
        worst_rig = std::max(worst_rig, static_cast<double>(std::abs(terrain::ground_drawn(field, X, Z) -
                                                                     rel.map(terrain::ground_drawn(own, X, Z)))));
        worst_top = std::max(worst_top, static_cast<double>(std::abs(terrain::ground_top(field, X, Z) -
                                                                     rel.map(terrain::ground_top(own, X, Z)))));
    }
    c.check(land >= 32 && worst_t3d <= 0.02 && worst_rig <= 0.02 && worst_top <= 0.02,
            "T110 at " + godot::String::num_int64(land) + " land points Terrain3D's get_height (worst " + cm(worst_t3d) +
                "), the VR rig's ground_drawn (" + cm(worst_rig) + ") and the camera's ground_top (" + cm(worst_top) +
                ") equal the mapped world height within 2 cm");

    // A tree: the first instance on ground at least 20 m up stands on the
    // mapped world ground.
    bool tree = false;
    // Headset feedback 2: on the drawn ground less the sink of the drawn slope.
    for (std::size_t kk = 0; kk < scene.placement.kinds.size(); ++kk) {
        for (const terrain::Instance& in : scene.placement.kinds[kk]) {
            const float g = terrain::ground_drawn(own, in.x, in.z);
            if (g < 20.0f) {
                continue;
            }
            const float want = rel.map(g) - terrain::foot_sink(static_cast<int>(kk), in.scale_pm, terrain::ground_drawn_slope(field, in.x, in.z));
            const double d = std::abs(static_cast<double>(in.y) - static_cast<double>(want));
            c.check(d <= 0.02, "T110 a tree at (" + godot::String::num(static_cast<double>(in.x), 1) + ", " +
                                   godot::String::num(static_cast<double>(in.z), 1) + "), world ground " +
                                   godot::String::num(static_cast<double>(g), 2) + " m, stands at " +
                                   godot::String::num(static_cast<double>(in.y), 2) + " m: the mapped ground within 2 cm (" + cm(d) + ")");
            tree = true;
            break;
        }
        if (tree) {
            break;
        }
    }
    c.check(tree, "T110 a tree on land at least 20 m up");

    // A lake: the highest lake cell whose eight neighbours are lake; its
    // surface (e + depth) mapped, against Terrain3D and the drawn field.
    bool lake = false;
    if (!scene.water.empty() && !scene.water_depth.empty()) {
        std::int32_t best = 0;
        int bx = -1;
        int by = -1;
        auto at = [n](int x, int y) { return static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x); };
        for (int y = 1; y + 1 < n; ++y) {
            for (int x = 1; x + 1 < n; ++x) {
                const std::size_t k = at(x, y);
                if (scene.water[k] != 2 || scene.elevation[k] <= 0 || scene.water_depth[k] == 0) {
                    continue;
                }
                const std::int32_t s = scene.elevation[k] + static_cast<std::int32_t>(scene.water_depth[k]);
                bool inner = true;
                for (int dy = -1; dy <= 1 && inner; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        const std::size_t q = at(x + dx, y + dy);
                        if (scene.water[q] != 2 || scene.elevation[q] + static_cast<std::int32_t>(scene.water_depth[q]) != s) {
                            inner = false;
                            break;
                        }
                    }
                }
                if (inner && s > best) {
                    best = s;
                    bx = x;
                    by = y;
                }
            }
        }
        if (bx >= 0) {
            lake = true;
            const float surface = static_cast<float>(best) / 10.0f;
            const terrain::Vec2 w = terrain::cell_to_world(layout, bx, by);
            const double drawn = static_cast<double>(terrain::ground_drawn(field, w.x + 1.3f, w.z + 2.9f));
            double t3 = drawn;
            if (data != nullptr) {
                t3 = static_cast<double>(data->call("get_height", godot::Vector3(w.x, 0.0f, w.z)));
            }
            const double want = static_cast<double>(rel.map(surface));
            c.check(std::abs(drawn - want) <= 0.02 && std::abs(t3 - want) <= 0.02,
                    "T110 the lake at cell (" + godot::String::num_int64(bx) + ", " + godot::String::num_int64(by) + "), surface " +
                        godot::String::num(static_cast<double>(surface), 1) + " m in the world, is drawn at " +
                        godot::String::num(t3, 2) + " m (field " + godot::String::num(drawn, 2) + " m): the mapped surface " +
                        godot::String::num(want, 2) + " m within 2 cm");
        }
    }
    c.check(lake, "T110 a lake on land with a water_depth");

    // The classification: control and colour as at k = 1 (the CMake check
    // compares these with the k = 1 run's detail hashes).
    const godot::Ref<godot::Image> ci = preview.control_image();
    const godot::Ref<godot::Image> co = preview.colour_image();
    if (ci.is_valid() && co.is_valid()) {
        const godot::PackedByteArray cb = ci->get_data();
        const godot::PackedByteArray ob = co->get_data();
        TerrainChecker::info("relief hashes " + hex16(terrain::fnv1a64(cb.ptr(), static_cast<std::size_t>(cb.size()))) + " " +
                             hex16(terrain::fnv1a64(ob.ptr(), static_cast<std::size_t>(ob.size()))));
    } else {
        c.check(false, "T110 control and colour images");
    }
}

}  // namespace unmapped
