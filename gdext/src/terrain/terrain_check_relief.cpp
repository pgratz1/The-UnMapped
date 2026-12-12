// T110 (V3D-11 headset feedback 1, the relief preview): a run with --relief
// other than 1 checks that the ground Terrain3D draws, the VR rig's ground,
// a tree and a lake surface all sit on the world's heights mapped by
// Relief::map, and prints the control and colour hashes, which the CMake
// check compares with the k = 1 detail run's (the same places are snow, rock
// and forest at every k). The other checks pin the k = 1 heights and are
// left to the other runs.

#include <algorithm>
#include <cstring>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include "terrain/detail.hpp"
#include "terrain/rock_relief.hpp"
#include "terrain/ground_relief.hpp"
#include "terrain/rock_shader.hpp"
#include "terrain/steep_shader.hpp"
#include "terrain/water.hpp"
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

// V3D-13: with the rock relief on, the relief runs are T142's (run_rock_checks).
// P1-07: the default --relief 1 draws the true surface (k 0.4); T110 runs at
// any other --relief, as it ran at any relief other than 1 before.
bool relief_run(const TerrainPreview& preview) {
    return terrain::relief_option(preview.relief_option()) != 1.0f && !preview.rock_relief_on();
}

void run_relief_check(TerrainPreview& preview, const TerrainCheckOptions& options, TerrainChecker& c) {
    const TerrainScene& scene = preview.scene();
    const terrain::Relief& rel = preview.relief_option();
    const terrain::GroundField& field = scene.field;
    const terrain::Layout& fl = field.layout;
    const terrain::Layout& layout = *scene.layout;
    const int n = layout.n;
    const bool present = options.expect_terrain3d == "present";
    c.check(field.relief.k == rel.k, "T110 the field carries relief " + godot::String(terrain::relief_option_label(rel).c_str()));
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
    TerrainChecker::info("T110 relief " + godot::String(terrain::relief_option_label(rel).c_str()) + ": highest ground " +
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
            const float surface = static_cast<float>(terrain::relief_mm(best)) / 1000.0f;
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

namespace unmapped {

namespace {

// T144's bounds at the target (r4, measured on seed 42 at 1024 and seed 49 at 512).
// Seed 42 at 1024: strata 897, ledges 480; seed 49 at 512: strata 853, ledges 425 permille.
constexpr std::int64_t ST_COVER_MIN = 650;
constexpr std::int64_t LEDGE_COVER_MIN = 350;
constexpr std::int64_t LEDGE_COVER_MAX = 650;

// The check's own copy of 4.1's rock weight and 4.3's gates (T144).
std::int64_t own_gate(std::int64_t x, std::int64_t a, std::int64_t b, std::int64_t c, std::int64_t d) {
    if (x <= a) {
        return 0;
    }
    if (x < b) {
        return (x - a) * 1000 / (b - a);
    }
    if (x <= c) {
        return 1000;
    }
    return x < d ? (d - x) * 1000 / (d - c) : 0;
}

std::int64_t own_isqrt(std::int64_t v) {
    std::int64_t r = static_cast<std::int64_t>(std::sqrt(static_cast<double>(v)));
    while (r * r > v) {
        --r;
    }
    while ((r + 1) * (r + 1) <= v) {
        ++r;
    }
    return r;
}

}  // namespace

void run_rock_checks(TerrainPreview& preview, const TerrainCheckOptions& options, TerrainChecker& c) {
    const TerrainScene& scene = preview.scene();
    const terrain::GroundField& field = scene.field;
    const terrain::Layout& fl = field.layout;
    const int v = fl.n;
    // T139: the water's bytes; the CMake check compares them with a
    // --look-v3d12 mountains run of the same options. T143: the field,
    // control and colour hashes of the run (V3D-12's with --look-v3d12 mountains).
    TerrainChecker::info("water hash " + hex16(preview.water_bytes_hash()));
    {
        const godot::Ref<godot::Image> ci = preview.control_image();
        const godot::Ref<godot::Image> co = preview.colour_image();
        if (ci.is_valid() && co.is_valid()) {
            const godot::PackedByteArray cb = ci->get_data();
            const godot::PackedByteArray ob = co->get_data();
            TerrainChecker::info("field hashes " + hex16(terrain::fnv1a64(field.heights.data(), field.heights.size() * sizeof(float))) + " " +
                                 hex16(terrain::fnv1a64(cb.ptr(), static_cast<std::size_t>(cb.size()))) + " " +
                                 hex16(terrain::fnv1a64(ob.ptr(), static_cast<std::size_t>(ob.size()))));
        }
    }
    const godot::String status = preview.status_text();
    if (!preview.rock_relief_on()) {
        c.check(status.find(terrain::ROCK_RELIEF_OFF_STATUS) >= 0 && field.rock.empty(),
                "T143 rock relief off: the status says so and the field holds no R");
        return;
    }
    const terrain::DetailPlan& plan = *scene.plan;
    const terrain::RockPlan& rp = *scene.rock;
    const terrain::Relief& rel = rp.relief;
    // T143: the status lines of 6.
    c.check(status.find(godot::String(terrain::rock_relief_status_text(scene.rock_stats).c_str())) >= 0 &&
                status.find(godot::String(terrain::rock_cover_status_text(scene.rock_cover).c_str())) >= 0,
            "T143 the status holds '" + godot::String(terrain::rock_relief_status_text(scene.rock_stats).c_str()) + "' and '" +
                godot::String(terrain::rock_cover_status_text(scene.rock_cover).c_str()) + "'");
    c.check(field.relief.k == preview.relief_option().k && plan.rock == &rp, "T138 the field and plan carry the rock relief at the run's k");

    // T145 (r5): the rock shader (4.8) as Terrain3D's shader override; r13
    // (4.9): the ground relief's insertion in the same override, also alone.
    if (preview.terrain_node() != nullptr) {
        const godot::Variant material = preview.terrain_node()->get("material");
        const godot::Object* m = material;
        const bool want = preview.rock_shading_wanted() && scene.real_textures;
        const bool want_relief = preview.ground_relief_on();
        bool ok = m != nullptr;
        std::size_t marks = 0;
        std::size_t relief_marks = 0;
        if (ok) {
            const bool on = static_cast<bool>(m->get("shader_override_enabled"));
            const godot::Ref<godot::Shader> sh = m->get("shader_override");
            if (on && sh.is_valid()) {
                const godot::String code = sh->get_code();
                const godot::String mark = godot::String(std::string(terrain::ROCK_SHADER_MARK).c_str());
                for (int64_t at = code.find(mark); at >= 0; at = code.find(mark, at + 1)) {
                    ++marks;
                }
                const godot::String rmark = godot::String(std::string(terrain::GROUND_RELIEF_MARK).c_str());
                for (int64_t at = code.find(rmark); at >= 0; at = code.find(rmark, at + 1)) {
                    ++relief_marks;
                }
            }
            ok = want ? (on && marks == 2 &&
                         preview.rock_shading_status() ==
                             (preview.rock_fissures_wanted() ? terrain::ROCK_SHADING_ON_STATUS : terrain::ROCK_SHADING_NO_FISSURES_STATUS))
                      : (marks == 0 && preview.rock_shading_status() == terrain::ROCK_SHADING_OFF_STATUS);
            ok = ok && on == (want || want_relief) && relief_marks == (want_relief ? 2u : 0u) &&
                 preview.ground_relief_status() == (want_relief ? terrain::GROUND_RELIEF_ON_STATUS : terrain::GROUND_RELIEF_OFF_STATUS);
        }
        c.check(ok && status.find(godot::String(preview.rock_shading_status().c_str())) >= 0 &&
                    status.find(godot::String(preview.ground_relief_status().c_str())) >= 0,
                godot::String("T145 rock shading ") + (want ? "on: the override holds the insertion once" : "off: no rock insertion") +
                    ", ground relief " + (want_relief ? "on: its insertion once" : "off") + " (" +
                    godot::String(preview.rock_shading_status().c_str()) + ", " + godot::String(preview.ground_relief_status().c_str()) + ", " +
                    godot::String::num_int64(static_cast<int64_t>(marks)) + " + " + godot::String::num_int64(static_cast<int64_t>(relief_marks)) +
                    " marks)");
        // T175 (r20, 20): the steep path in the override wherever Terrain3D's
        // projection is on (each projection decided per pixel from the drawn
        // face), and the crest rounding with its texture on the mountain frame.
        std::size_t steep_marks = 0;
        std::size_t crest_marks = 0;
        bool on = false;
        bool screen_free = true;  // T177 (r21, 20.4)
        bool blend_loop = false;
        if (m != nullptr) {
            on = static_cast<bool>(m->get("shader_override_enabled"));
            const godot::Ref<godot::Shader> sh = m->get("shader_override");
            if (on && sh.is_valid()) {
                const godot::String code = sh->get_code();
                const godot::String smark = godot::String(std::string(terrain::STEEP_MARK).c_str());
                for (int64_t at = code.find(smark); at >= 0; at = code.find(smark, at + 1)) {
                    ++steep_marks;
                }
                // T177: the steep path reads nothing of the screen (r20's dither
                // read FRAGCOORD and sparkled as the head moved) and blends the
                // pixel's projections in one loop.
                screen_free = code.find("FRAGCOORD") < 0 && code.find("unm_dither") < 0;
                blend_loop = code.find("for (int unm_k = int(unm_p.z); unm_k <= int(unm_p.w); unm_k++)") >= 0;
                const godot::String cmark = godot::String(std::string(terrain::CREST_MARK).c_str());
                for (int64_t at = code.find(cmark); at >= 0; at = code.find(cmark, at + 1)) {
                    ++crest_marks;
                }
            }
        }
        const bool want_steep = on && preview.look7().projection;
        const bool want_crest = on && preview.alpine_frame() != nullptr;
        c.check(preview.steep_projection_on() == want_steep && steep_marks == (want_steep ? static_cast<std::size_t>(terrain::STEEP_MARK_COUNT) : 0u) &&
                    preview.crest_rounding_on() == want_crest && crest_marks == (want_crest ? 2u : 0u),
                godot::String("T175 steep faces per pixel ") + (want_steep ? "on" : "off") + ", crest rounding " + (want_crest ? "on" : "off") +
                    " (" + godot::String::num_int64(static_cast<int64_t>(steep_marks)) + " + " +
                    godot::String::num_int64(static_cast<int64_t>(crest_marks)) + " marks, " +
                    terrain::crest_status_text(preview.crest_stats()).c_str() + ")");
        c.check(!want_steep || (screen_free && blend_loop),
                godot::String("T177 steep faces blended without the screen: ") + (want_steep ? (screen_free ? "no screen read" : "reads the screen") : "off") +
                    (want_steep ? (blend_loop ? ", blend loop" : ", no blend loop") : ""));
    }

    // T138: 288 vertices, at least 96 with R != 0, against the check's own
    // drawn height (4.4) and Terrain3D's get_height.
    auto own_b = [&plan](int x, int y) {
        std::int64_t h = terrain::field_mm(plan, x, y);
        if (plan.water != nullptr) {
            h = plan.water->carve_mm(plan.water->vertex_mm(x, y), h);
        }
        return h;
    };
    godot::Object* data = nullptr;
    if (options.expect_terrain3d == "present" && preview.terrain_node() != nullptr) {
        data = static_cast<godot::Object*>(preview.terrain_node()->call("get_data"));
    }
    std::vector<std::pair<int, int>> rocky;
    std::vector<std::pair<int, int>> other;
    for (std::int64_t k = 0; k < 4000000 && (rocky.size() < 96 || other.size() < 192); ++k) {
        const int x = static_cast<int>((97 * k + 13) % v);
        const int y = static_cast<int>((89 * k + 7 + k / v) % v);
        if (field.rock.at(x, y) != 0) {
            if (rocky.size() < 96) {
                rocky.emplace_back(x, y);
            }
        } else if (other.size() < 192 && k % 7 == 0) {
            other.emplace_back(x, y);
        }
    }
    double worst_field = 0.0;
    double worst_t3d = 0.0;
    std::size_t r_same = 0;
    std::size_t nonzero = 0;
    std::vector<std::pair<int, int>> all = rocky;
    all.insert(all.end(), other.begin(), other.end());
    for (const auto& [x, y] : all) {
        const std::int64_t b = own_b(x, y);
        const terrain::RockParts parts = terrain::rock_at(rp, plan, x, y, b);
        const float want = rel.map(static_cast<float>(b) / 1000.0f) + static_cast<float>(parts.r) / 1000.0f;
        const float got = field.heights[static_cast<std::size_t>(y) * static_cast<std::size_t>(v) + static_cast<std::size_t>(x)];
        worst_field = std::max(worst_field, static_cast<double>(std::abs(got - want)));
        r_same += parts.r == field.rock.at(x, y) ? 1u : 0u;
        nonzero += parts.r != 0 ? 1u : 0u;
        if (data != nullptr) {
            const terrain::Vec2 w = terrain::cell_to_world(fl, x, y);
            const double g = static_cast<double>(data->call("get_height", godot::Vector3(w.x, 0.0f, w.z)));
            worst_t3d = std::max(worst_t3d, std::abs(g - static_cast<double>(want)));
        }
    }
    c.check(all.size() == 288 && nonzero >= 96 && r_same == all.size() && worst_field <= 0.01 && worst_t3d <= 0.01,
            "T138 at " + godot::String::num_int64(static_cast<int64_t>(all.size())) + " vertices (" +
                godot::String::num_int64(static_cast<int64_t>(nonzero)) + " with R != 0) R equals the field's R (" +
                godot::String::num_int64(static_cast<int64_t>(r_same)) + "), and the field (worst " + cm(worst_field) +
                ") and Terrain3D's get_height (worst " + cm(worst_t3d) + (data == nullptr ? ", not read" : "") +
                ") equal the own drawn height map(B) + R within 1 cm");

    // T142 (field part): control and colour equal the same bands built
    // without the rock relief (which do not depend on k: T110) on every
    // vertex whose 3 x 3 has omega = 0, on three bands of 16 rows.
    {
        terrain::DetailPlan off = plan;
        off.rock = nullptr;
        off.carve_usec = nullptr;
        const godot::Ref<godot::Image> ci = preview.control_image();
        const godot::Ref<godot::Image> co = preview.colour_image();
        std::size_t compared = 0;
        std::size_t differ = 0;
        if (ci.is_valid() && co.is_valid()) {
            const godot::PackedByteArray cb = ci->get_data();
            const godot::PackedByteArray ob = co->get_data();
            const std::size_t total = static_cast<std::size_t>(v) * static_cast<std::size_t>(v);
            std::vector<float> hh(total);
            std::vector<std::uint32_t> cc(total);
            std::vector<std::uint8_t> oo(4 * total);
            for (const int y0 : {v / 4, v / 2, 3 * v / 4}) {
                terrain::build_detail_band(off, y0, y0 + 16, hh, cc, oo);
            }
            // r17: the floor of the mountain stands (4.10.6) is a pass of its own after the trees, on the
            // drawn heights; drawn here on the bands as the preview drew it.
            terrain::apply_mountain_litter(off, preview.litter_trees(), preview.scene().field.heights, cc, oo);
            for (const int y0 : {v / 4, v / 2, 3 * v / 4}) {
                for (int y = y0 + 1; y < y0 + 15; ++y) {
                    for (int x = 1; x + 1 < v; ++x) {
                        bool calm = true;
                        for (int dy = -1; dy <= 1 && calm; ++dy) {
                            for (int dx = -1; dx <= 1 && calm; ++dx) {
                                calm = terrain::kind_omega(rp, plan, x + dx, y + dy) == 0;  // r7: the kinds reach closer to water
                            }
                        }
                        if (!calm) {
                            continue;
                        }
                        const std::size_t k = static_cast<std::size_t>(y) * static_cast<std::size_t>(v) + static_cast<std::size_t>(x);
                        std::uint32_t ctl = 0;
                        std::memcpy(&ctl, cb.ptr() + 4 * k, 4);
                        ++compared;
                        if (ctl != cc[k] || std::memcmp(ob.ptr() + 4 * k, &oo[4 * k], 4) != 0) {
                            ++differ;
                        }
                    }
                }
            }
        }
        c.check(compared > 1000 && differ == 0, "T142 control and colour equal the ground without rock relief on " +
                                                    godot::String::num_int64(static_cast<int64_t>(compared)) +
                                                    " vertices whose 3 x 3 has omega 0 (" +
                                                    godot::String::num_int64(static_cast<int64_t>(differ)) + " differ)");
    }

    // T146 (r6): every control word is drawable (control_drawable), and with
    // the ground kinds on no vertex of the rock layer holds a texture at half
    // or more that none of its four neighbours holds (the lone spots of r5).
    {
        const godot::Ref<godot::Image> ci = preview.control_image();
        if (ci.is_valid()) {
            const godot::PackedByteArray cb = ci->get_data();
            const std::size_t total = static_cast<std::size_t>(v) * static_cast<std::size_t>(v);
            std::vector<std::uint32_t> ctl(total);
            std::memcpy(ctl.data(), cb.ptr(), 4 * total);
            auto share = [](std::uint32_t cw, std::uint32_t id) {
                const std::uint32_t bl = (cw >> 14) & 255u;
                return ((cw >> 27) == id ? 255u - bl : 0u) + (((cw >> 22) & 31u) == id ? bl : 0u);
            };
            std::size_t undrawable = 0, rock = 0, lone = 0;
            for (std::size_t k = 0; k < total; ++k) {
                undrawable += terrain::control_drawable(ctl[k]) ? 0u : 1u;
            }
            if (plan.ground_kinds) {
                for (int y = 1; y + 1 < v; ++y) {
                    for (int x = 1; x + 1 < v; ++x) {
                        if (terrain::kind_omega(rp, plan, x, y) < terrain::KIND_W_MIN) {
                            continue;
                        }
                        ++rock;
                        const std::size_t k = static_cast<std::size_t>(y) * static_cast<std::size_t>(v) + static_cast<std::size_t>(x);
                        for (const std::uint32_t id : {ctl[k] >> 27, (ctl[k] >> 22) & 31u}) {
                            if (share(ctl[k], id) >= 128 && share(ctl[k - 1], id) == 0 && share(ctl[k + 1], id) == 0 &&
                                share(ctl[k - static_cast<std::size_t>(v)], id) == 0 && share(ctl[k + static_cast<std::size_t>(v)], id) == 0) {
                                ++lone;
                                break;
                            }
                        }
                    }
                }
            }
            c.check(undrawable == 0, "T146 every control word is drawable (" + godot::String::num_int64(static_cast<int64_t>(undrawable)) +
                                         " of " + godot::String::num_int64(static_cast<int64_t>(total)) + " not)");
            if (plan.ground_kinds) {
                c.check(rock > 1000 && lone * 1000 <= rock,
                        "T146 lone texture spots on at most 0.1 % of the rock layer's vertices (" +
                            godot::String::num_int64(static_cast<int64_t>(lone)) + " of " + godot::String::num_int64(static_cast<int64_t>(rock)) + ")");
            }
        }
    }

    // T144: the coverage of 6 recomputed (own copy of 4.1 and the gates).
    {
        const terrain::Layout& layout = *scene.layout;
        const int n = layout.n;
        const std::size_t cells = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
        const std::int64_t kq = terrain::relief_kq(rel.k);
        auto E = [&](int x, int y) {
            x = std::clamp(x, 0, n - 1);
            y = std::clamp(y, 0, n - 1);
            return static_cast<std::int64_t>(scene.elevation[static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x)]);
        };
        std::uint64_t count = 0;
        std::uint64_t st = 0;
        std::uint64_t le = 0;
        std::uint64_t gu = 0;
        const terrain::RockPlan* rplan = scene.rock.get();
        // r4: p, the beds' uphill rise, from the world's dip and the cell's aspect (own copy).
        const std::uint64_t dh = terrain::mix64(scene.seed ^ terrain::STRATA_KEY);
        const auto& dir = terrain::DIR16[static_cast<std::size_t>(dh >> 60)];
        const std::int64_t dipg = 320 * (141 + static_cast<std::int64_t>((dh & 0xFFFFFFFFull) % 225u)) / 1000;
        for (int y = 0; y < n; ++y) {
            for (int x = 0; x < n; ++x) {
                const std::size_t k = static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
                const std::uint8_t t = scene.ground.type.size() == cells ? scene.ground.type[k] : 0;
                const bool painted = scene.ground.painted.size() == cells && scene.ground.painted[k] != 0;
                const std::uint8_t w = scene.water.size() == cells ? scene.water[k] : 0;
                if (t > 10 || painted || w != 0 || E(x, y) <= 200) {
                    continue;
                }
                const std::int64_t dx = E(x + 1, y) - E(x - 1, y);
                const std::int64_t dz = E(x, y + 1) - E(x, y - 1);
                const std::int64_t g = own_isqrt(dx * dx + dz * dz);
                const std::int64_t s_t = std::clamp<std::int64_t>((g - 224) * 1000 / (457 - 224), 0, 1000);
                const std::int64_t a_t = t == 9 ? 600 : 0;
                const std::int64_t mw = plan.factors.mw[k];
                const std::int64_t m_t = std::max<std::int64_t>(300, std::clamp<std::int64_t>((mw - 150) * 1000 / 350, 0, 1000));
                if (std::max(s_t, a_t) * m_t / 1000 < 500) {
                    continue;
                }
                const std::int64_t gd = std::min<std::int64_t>(g, 32767) * kq / 1000;
                ++count;
                const std::int64_t ax = rplan != nullptr ? rplan->cells.ax[k] : 1024;
                const std::int64_t az = rplan != nullptr ? rplan->cells.az[k] : 0;
                const std::int64_t pd = dipg * (dir[0] * ax + dir[1] * az);
                const std::int64_t p = gd - (pd >= 0 ? pd / (1024 * 1024) : -((-pd + 1024 * 1024 - 1) / (1024 * 1024)));
                const std::int64_t ws = std::min(own_gate(gd, 68, 116, 381, 554), own_gate(p, 45, 86, 1 << 30, 1 << 30));
                st += ws >= 500 ? 1u : 0u;
                if (ws >= 500 && rplan != nullptr) {
                    le += ws * terrain::ledge_noise(*rplan, 16 * x, 16 * y) / 1000 >= 500 ? 1u : 0u;
                }
                gu += own_gate(gd, 45, 86, 1 << 30, 1 << 30) >= 500 ? 1u : 0u;
            }
        }
        const std::int64_t spm = count > 0 ? static_cast<std::int64_t>(st * 1000 / count) : 0;
        const std::int64_t lpm = count > 0 ? static_cast<std::int64_t>(le * 1000 / count) : 0;
        const std::int64_t gpm = count > 0 ? static_cast<std::int64_t>(gu * 1000 / count) : 0;
        const godot::String line = "rock cover: " + godot::String::num_int64(static_cast<int64_t>(count)) + " cells, strata " +
                                   godot::String::num_int64(spm) + " permille, ledges " + godot::String::num_int64(lpm) +
                                   " permille, gullies " + godot::String::num_int64(gpm) + " permille at relief " +
                                   godot::String(terrain::relief_option_label(rel).c_str());
        c.check(count == scene.rock_cover.cells && spm == scene.rock_cover.strata_pm && lpm == scene.rock_cover.ledges_pm &&
                    gpm == scene.rock_cover.gullies_pm,
                "T144 the check's own " + line + " equals the status's");
        if (kq == terrain::TRUE_KQ) {  // the target: the true surface, --relief 1
            c.check(count >= 200, "T144 at least 200 cells with rk >= 500 (" + godot::String::num_int64(static_cast<int64_t>(count)) +
                                      "; fewer: this world is unfit for the check)");
            c.check(spm >= ST_COVER_MIN && lpm >= LEDGE_COVER_MIN && lpm <= LEDGE_COVER_MAX && gpm >= 800,
                    "T144 at the target, strata >= " + godot::String::num_int64(ST_COVER_MIN) + ", ledges " +
                        godot::String::num_int64(LEDGE_COVER_MIN) + " to " + godot::String::num_int64(LEDGE_COVER_MAX) +
                        " and gullies >= 800 permille (" + line + ")");
        } else {
            TerrainChecker::info("T144 printed, not checked: " + line);
        }
    }
}

}  // namespace unmapped
