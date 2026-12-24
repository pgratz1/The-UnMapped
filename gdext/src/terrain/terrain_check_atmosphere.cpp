// V3D-14 12.2, part 1: T179, T180, T181 and T195 of the terrain check (an
// atmosphere run: --time, --look-v3d13 or --moods given); part 2: T184 to
// T187 (T185's luma ratio is measured on pictures by the engineer). T182 and T183 measure
// pictures and are the engineer's Xvfb runs (the check runs headless, with
// no renderer); T193 and T194 are processes of their own in
// gdext/cmake/terrain_check.cmake.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/directional_light3d.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/environment.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/procedural_sky_material.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/sky.hpp>
#include <godot_cpp/classes/world_environment.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include "terrain/shadow_fit.hpp"
#include "terrain/atmosphere.hpp"
#include "terrain/ground.hpp"
#include "terrain/look.hpp"
#include "terrain/moods.hpp"
#include "terrain/terrain_data.hpp"
#include "terrain/terrain_check_internal.hpp"
#include "terrain/terrain_preview.hpp"
#include "terrain/weather.hpp"

namespace unmapped {

namespace {

godot::String num(double v) { return godot::String::num(v, 6); }

godot::Environment* environment(TerrainPreview& preview) {
    auto* node = godot::Object::cast_to<godot::WorldEnvironment>(preview.get_node_or_null("WorldEnvironment"));
    return node != nullptr && node->get_environment().is_valid() ? node->get_environment().ptr() : nullptr;
}

// The light's travel direction (its -Z axis).
godot::Vector3 travel(const godot::DirectionalLight3D* l) { return -l->get_global_transform().basis.get_column(2).normalized(); }

bool near3(const godot::Vector3& a, const std::array<double, 3>& b, double tol) {
    return std::abs(static_cast<double>(a.x) - b[0]) <= tol && std::abs(static_cast<double>(a.y) - b[1]) <= tol &&
           std::abs(static_cast<double>(a.z) - b[2]) <= tol;
}

bool near_colour(const godot::Color& c, const terrain::Rgb& b, double tol) {
    return std::abs(static_cast<double>(c.r) - b[0]) <= tol && std::abs(static_cast<double>(c.g) - b[1]) <= tol &&
           std::abs(static_cast<double>(c.b) - b[2]) <= tol;
}

bool near_colour(const godot::Color& a, const godot::Color& b, double tol) {
    return std::abs(static_cast<double>(a.r - b.r)) <= tol && std::abs(static_cast<double>(a.g - b.g)) <= tol &&
           std::abs(static_cast<double>(a.b - b.b)) <= tol;
}

double param_f(const godot::Ref<godot::ShaderMaterial>& m, const char* name) {
    return static_cast<double>(m->get_shader_parameter(name));
}

// The number of visible directional lights casting shadows.
int casting_lights(TerrainPreview& preview) {
    int n = 0;
    for (int64_t i = 0; i < preview.get_child_count(); ++i) {
        const auto* l = godot::Object::cast_to<godot::DirectionalLight3D>(preview.get_child(static_cast<int32_t>(i)));
        if (l != nullptr && l->is_visible() && l->has_shadow()) {
            ++n;
        }
    }
    return n;
}

// A token TIME in shader text (not part of a longer identifier).
bool has_time_token(const std::string& code) {
    for (std::size_t at = code.find("TIME"); at != std::string::npos; at = code.find("TIME", at + 1)) {
        const auto ident = [](char ch) { return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_'; };
        const bool before = at > 0 && ident(code[at - 1]);
        const bool after = at + 4 < code.size() && ident(code[at + 4]);
        if (!before && !after) {
            return true;
        }
    }
    return false;
}

void check_v3d13(TerrainPreview& preview, TerrainChecker& c) {
    // T179: --look-v3d13 all draws V3D-13 r21's environment, sun, sky and fog.
    godot::Environment* env = environment(preview);
    godot::DirectionalLight3D* sun = preview.sun_light();
    if (env == nullptr || sun == nullptr) {
        c.check(false, "T179 no environment or sun");
        return;
    }
    const auto d7 = terrain::sun_direction(terrain::SUN_AZIMUTH_DEG, terrain::SUN7_ELEVATION_DEG);
    const godot::Vector3 t = travel(sun);
    const bool sun_ok = near3(t, {static_cast<double>(d7[0]), static_cast<double>(d7[1]), static_cast<double>(d7[2])}, 1e-5) && std::abs(sun->get_param(godot::Light3D::PARAM_ENERGY) - terrain::SUN7_ENERGY) < 1e-6f &&
                        sun->is_visible() && near_colour(sun->get_color(), terrain::Rgb{1.0, 1.0, 1.0}, 0.0);
    c.check(sun_ok, "T179 sun 210/39 at energy " + num(static_cast<double>(sun->get_param(godot::Light3D::PARAM_ENERGY))) + ", white");
    const godot::Ref<godot::ProceduralSkyMaterial> proc = env->get_sky().is_valid() ? godot::Ref<godot::ProceduralSkyMaterial>(env->get_sky()->get_material())
                                                                                     : godot::Ref<godot::ProceduralSkyMaterial>();
    c.check(proc.is_valid(), "T179 the sky is the scene's ProceduralSkyMaterial");
    const godot::Color hz(terrain::SKY_HORIZON_RGB[0], terrain::SKY_HORIZON_RGB[1], terrain::SKY_HORIZON_RGB[2]);
    const bool fog_ok = env->get_fog_light_color() == hz && env->get_fog_depth_end() == terrain::FOG8_END &&
                        env->get_fog_depth_begin() == terrain::FOG8_BEGIN && env->get_fog_density() == terrain::FOG8_DENSITY;
    c.check(!preview.fog_on() || fog_ok, "T179 fog: V3D-08's colour, begin, end and density");
    const bool amb_ok = std::abs(env->get_ambient_light_energy() - terrain::AMBIENT_ENERGY) < 1e-6f &&
                        near_colour(env->get_ambient_light_color(), terrain::Rgb{static_cast<double>(terrain::AMBIENT_RGB[0]), static_cast<double>(terrain::AMBIENT_RGB[1]), static_cast<double>(terrain::AMBIENT_RGB[2])}, 1e-6);
    c.check(amb_ok, "T179 ambient 0.8 in V3D-07's colour");
    c.check(preview.get_node_or_null(godot::NodePath(TerrainPreview::MOON_NODE)) == nullptr, "T179 no Moon light");
    c.check(preview.atmosphere_status() == "atmosphere: V3D-13 (--look-v3d13 all)",
            "T179 status: " + godot::String::utf8(preview.atmosphere_status().c_str()));
}


// The check's own base of 6.5 for a sky state (5.3's row, V3D-08's fog).
terrain::MoodBase own_base(const terrain::WeatherRow* weather, const terrain::SkyState& st, bool clouds) {
    terrain::MoodBase b;
    b.fog_end = static_cast<double>(terrain::FOG8_END);
    b.fog_begin = static_cast<double>(terrain::FOG8_BEGIN);
    b.fog = st.light.horizon;
    b.zenith = st.light.zenith;
    b.light = terrain::mood_light_level(st.light);
    b.sun_energy = st.light.sun_energy;
    b.ambient_energy = st.light.ambient_energy;
    b.ambient_colour = st.light.ambient_colour;
    b.saturation = static_cast<double>(terrain::GRADE_SATURATION);
    b.cloud_cover = clouds ? terrain::CLOUD_COVER_FAIR : 0.0;
    if (weather != nullptr) {
        terrain::weather_apply_base(b, *weather, clouds);  // part 4 (8.2 r17)
    }
    return b;
}

// T184: the check's own 6.1, 6.2 and 6.3, written apart from moods.cpp.
struct OwnMoods {
    int n = 0;
    std::vector<std::uint8_t> biome;
    std::vector<std::uint16_t> corruption;
    std::vector<std::uint16_t> region;
    std::array<int, 256> kind{};  // 1 blighted, 2 marsh/fen, 3 wet woodland, 4 moor, 5 steppe, 6 forest, 7 alpine
    std::vector<std::int64_t> fae_regions;
    std::vector<std::array<int, 2>> fae_places;

    std::array<std::int64_t, 7> indicator(int x, int y) const {
        std::array<std::int64_t, 7> v{};
        const std::size_t c = static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
        const int k = c < biome.size() ? kind[biome[c]] : 0;
        v[0] = k == 1 ? 600 : 0;
        if (c < corruption.size()) {
            v[0] = std::max<std::int64_t>(v[0], corruption[c]);
        }
        v[1] = k == 2 ? 1000 : k == 3 ? 700 : 0;
        v[2] = k == 4 ? 1000 : 0;
        v[3] = k == 5 ? 1000 : 0;
        v[4] = k == 6 || k == 3 ? 1000 : 0;
        v[5] = k == 7 ? 1000 : 0;
        std::int64_t f = 0;
        if (c < region.size() && std::find(fae_regions.begin(), fae_regions.end(), static_cast<std::int64_t>(region[c])) != fae_regions.end()) {
            f = 350;
        }
        for (const auto& p : fae_places) {
            const std::int64_t sq = 256LL * ((x - p[0]) * (x - p[0]) + (y - p[1]) * (y - p[1]));
            auto d = static_cast<std::int64_t>(std::sqrt(static_cast<double>(sq)));
            while (d * d > sq) {
                --d;
            }
            while ((d + 1) * (d + 1) <= sq) {
                ++d;
            }
            f = std::max<std::int64_t>(f, d <= 150 ? 1000 : d >= 700 ? 0 : (700 - d) * 1000 / 550);
        }
        v[6] = f;
        return v;
    }
    std::array<std::int64_t, 7> kernel(int x, int y, int r) const {
        std::array<std::int64_t, 7> s{};
        std::int64_t ws = 0;
        for (int qy = std::max(0, y - 40); qy <= std::min(n - 1, y + 40); ++qy) {
            for (int qx = std::max(0, x - 40); qx <= std::min(n - 1, x + 40); ++qx) {
                const std::int64_t sq = 256LL * ((qx - x) * (qx - x) + (qy - y) * (qy - y));
                auto d = static_cast<std::int64_t>(std::sqrt(static_cast<double>(sq)));
                while (d * d > sq) {
                    --d;
                }
                while ((d + 1) * (d + 1) <= sq) {
                    ++d;
                }
                if (d >= r) {
                    continue;
                }
                const auto i = indicator(qx, qy);
                for (std::size_t m = 0; m < 7; ++m) {
                    s[m] += (r - d) * i[m];
                }
                ws += r - d;
            }
        }
        for (auto& v : s) {
            v /= ws;
        }
        return s;
    }
    terrain::MoodValues weights(double X, double Z, double above, int r, unsigned off) const {
        const auto xm = static_cast<std::int64_t>(std::llround(X * 1000.0));
        const auto zm = static_cast<std::int64_t>(std::llround(Z * 1000.0));
        const auto am = static_cast<std::int64_t>(std::llround(above * 1000.0));
        const std::int64_t N = n;
        const auto fl = [](std::int64_t a) { return a >= 0 ? a / 16000 : -((-a + 15999) / 16000); };
        const std::int64_t i0 = std::clamp<std::int64_t>(fl(xm + 8000 * N), 0, N - 2);
        const std::int64_t j0 = std::clamp<std::int64_t>(fl(zm + 8000 * N), 0, N - 2);
        const std::int64_t fx = std::clamp<std::int64_t>(xm - (16000 * i0 - 8000 * N), 0, 16000);
        const std::int64_t fz = std::clamp<std::int64_t>(zm - (16000 * j0 - 8000 * N), 0, 16000);
        const auto a = kernel(static_cast<int>(i0), static_cast<int>(j0), r);
        const auto b = kernel(static_cast<int>(i0 + 1), static_cast<int>(j0), r);
        const auto c = kernel(static_cast<int>(i0), static_cast<int>(j0 + 1), r);
        const auto d = kernel(static_cast<int>(i0 + 1), static_cast<int>(j0 + 1), r);
        const std::int64_t g = am <= 40000 ? 1000 : am >= 300000 ? 0 : (300000 - am) * 1000 / 260000;
        const std::int64_t h = am <= 12000 ? 1000 : am >= 35000 ? 0 : (35000 - am) * 1000 / 23000;
        terrain::MoodValues w{};
        for (std::size_t m = 0; m < 7; ++m) {
            const std::int64_t S = 16000;
            std::int64_t v = (a[m] * (S - fx) * (S - fz) + b[m] * fx * (S - fz) + c[m] * (S - fx) * fz + d[m] * fx * fz) / (S * S);
            v = m == 4 ? v * h / 1000 : m == 5 ? std::max(v, 1000 - g) : v * g / 1000;
            w[m] = (off & (1u << m)) != 0 ? 0 : static_cast<int>(v);
        }
        return w;
    }
};

OwnMoods own_moods(const TerrainPreview& preview) {
    OwnMoods o;
    const TerrainScene& sc = preview.scene();
    o.n = sc.layout ? sc.layout->n : 0;
    o.biome = sc.biome;
    if (sc.corruption) {
        o.corruption = sc.corruption_grid.c;
    }
    o.region = sc.region;
    if (preview.world().is_valid()) {
        for (const auto& r : preview.world()->biome_records()) {
            const std::string& k = r.key;
            const int v = k == "blighted_waste" ? 1 : k == "marsh" || k == "fen" ? 2 : k == "wet_woodland" ? 3 : k == "highland_moor" ? 4
                        : k == "steppe" ? 5 : k == "temperate_forest" ? 6 : k == "alpine" ? 7 : 0;
            if (r.id >= 0 && r.id < 256) {
                o.kind[static_cast<std::size_t>(r.id)] = v;
            }
        }
    }
    o.fae_regions = preview.fairy_facts().regions;
    for (const auto& p : preview.fairy_facts().settlements) {
        o.fae_places.push_back({p.x, p.y});
    }
    return o;
}

// The cell with the most cells of kind k within +-6 (sampled every 4th cell), or -1.
std::array<int, 2> find_kind(const OwnMoods& o, int k) {
    std::array<int, 2> best{-1, -1};
    int most = 0;
    for (int y = 8; y < o.n - 8; y += 4) {
        for (int x = 8; x < o.n - 8; x += 4) {
            int count = 0;
            for (int dy = -6; dy <= 6; ++dy) {
                for (int dx = -6; dx <= 6; ++dx) {
                    count += o.kind[o.biome[static_cast<std::size_t>((y + dy) * o.n + x + dx)]] == k ? 1 : 0;
                }
            }
            if (count > most) {
                most = count;
                best = {x, y};
            }
        }
    }
    return best;
}

godot::String mood_text(const terrain::MoodValues& w) {
    godot::String t;
    for (std::size_t m = 0; m < terrain::MOOD_COUNT; ++m) {
        t += (m == 0 ? "" : " ") + godot::String(terrain::MOOD_IDS[m]) + " " + godot::String::num_int64(w[m]);
    }
    return t;
}

void check_moods(TerrainPreview& preview, TerrainChecker& c) {
    const TerrainScene& sc = preview.scene();
    if (!sc.layout || sc.biome.empty()) {
        c.check(false, "T184 no layout or biome layer");
        return;
    }
    godot::Environment* env = environment(preview);
    const OwnMoods own = own_moods(preview);
    const float origin = sc.layout->origin;
    const auto centre = [origin](int i) { return static_cast<double>(origin) + 16.0 * i; };
    const int r = preview.mood_radius();
    const unsigned off = preview.moods_off_mask();
    struct Place {
        const char* what;
        int x, y;
    };
    std::vector<Place> places;
    for (const auto& [what, k] : {std::pair<const char*, int>{"fen or marsh", 2}, {"alpine", 7}, {"steppe", 5}, {"forest", 6}, {"moor", 4}}) {
        const auto at = find_kind(own, k);
        if (at[0] >= 0) {
            places.push_back(Place{what, at[0], at[1]});
        }
    }
    if (sc.corruption) {
        if (const auto peak = terrain::corruption_peak(sc.corruption_grid)) {
            places.push_back(Place{"corruption peak", (*peak)[0], (*peak)[1]});
        }
    }
    if (!own.fae_places.empty()) {
        places.push_back(Place{"faerie settlement", own.fae_places.front()[0], own.fae_places.front()[1]});
    }
    int bad = 0;
    int tried = 0;
    godot::String first;
    godot::String found;
    for (const Place& p : places) {
        for (const auto& [ox, oz, above] : {std::array<double, 3>{0.0, 0.0, 1.7}, {5.3, 11.7, 1.7}, {-9.1, 3.3, 30.0}, {2.0, -7.5, 170.0}}) {
            const double X = centre(p.x) + ox;
            const double Z = centre(p.y) + oz;
            const double g = static_cast<double>(terrain::ground_top(sc.field, static_cast<float>(X), static_cast<float>(Z)));
            const godot::Vector3 head(static_cast<float>(X), static_cast<float>(g + above), static_cast<float>(Z));
            preview.mood_update(head, true);
            // The viewer reads the head as floats: the check from the same floats.
            const double above_f = static_cast<double>(head.y - static_cast<float>(g));
            const terrain::MoodValues want = own.weights(static_cast<double>(head.x), static_cast<double>(head.z), above_f, r, off);
            ++tried;
            if (preview.mood_weights_head() != want || preview.mood_weights_applied() != want) {
                if (bad++ == 0) {
                    first = godot::String(p.what) + ": viewer " + mood_text(preview.mood_weights_head()) + ", check " + mood_text(want);
                }
            }
            if (ox == 0.0 && oz == 0.0) {
                found += godot::String(found.is_empty() ? "" : "; ") + p.what + " (" + godot::String::num_int64(p.x) + " " + godot::String::num_int64(p.y) +
                         ") " + mood_text(want);
            }
        }
    }
    c.check(bad == 0 && tried >= 12, "T184 the viewer's mood weights equal the check's own kernel at " + godot::String::num_int64(tried) +
                                         " head positions (" + found + ")" + (first.is_empty() ? godot::String() : " first: " + first));
    // T185 (fog end) and T186 at the first place of each kind.
    const terrain::SkyState st = terrain::sky_state(preview.time_moves_sun() ? preview.time_minutes() : terrain::TIME_DEFAULT_MINUTES);
    const auto at_head = [&](const Place& p) {
        const double X = centre(p.x);
        const double Z = centre(p.y);
        const float g = terrain::ground_top(sc.field, static_cast<float>(X), static_cast<float>(Z));
        preview.mood_update(godot::Vector3(static_cast<float>(X), g + 1.7f, static_cast<float>(Z)), true);
    };
    for (const Place& p : places) {
        const std::string what = p.what;
        if (what == "corruption peak" && env != nullptr && preview.fog_on()) {
            at_head(p);
            const terrain::MoodLook ml = terrain::mood_combine(own_base(preview.weather_now(), st, preview.option_given("--clouds") ? false : true), preview.mood_weights_applied());
            c.check(env->get_fog_depth_end() == static_cast<float>(ml.fog_end) && preview.mood_weights_applied()[0] > 0,
                    "T185 fog end at the corruption peak " + num(static_cast<double>(env->get_fog_depth_end())) + " m equals 6.5's (corrupt " +
                        godot::String::num_int64(preview.mood_weights_applied()[0]) + ")");
            // r7 (6.11): the water under corruption is murky while the corrupt
            // mood is on, and as before with it off.
            const godot::Ref<godot::ShaderMaterial> wmat = preview.water_material();
            if (wmat.is_valid()) {
                const bool on = preview.water_murk_on() && static_cast<bool>(wmat->get_shader_parameter("murk_on")) &&
                                wmat->get_shader_parameter("murk_tex").get_type() == godot::Variant::OBJECT;
                const unsigned saved = preview.moods_off_mask() == terrain::MOODS_ALL ? 0u : preview.moods_off_mask();
                preview.set_moods_off(saved | 1u);
                const bool murk_off = !preview.water_murk_on() && !static_cast<bool>(wmat->get_shader_parameter("murk_on"));
                preview.set_moods_off(saved);
                at_head(p);
                c.check(on && murk_off, godot::String("T196 murky water under corruption: ") + (on ? "on" : "not on") + " with the corrupt mood, " +
                                       (murk_off ? "off" : "still on") + " with --moods corrupt");
            }
        }
        if (what == "fen or marsh" && env != nullptr && preview.fog_on()) {
            at_head(p);
            const int wm = preview.mood_weights_applied()[1];
            // r7 (6.11): Godot's height fog is off; the low fog pass is drawn
            // with the mist's density, its top over the low ground, and the
            // sky's haze follows the combined fog.
            const bool dens = env->get_fog_height_density() == 0.0f;
            preview.low_fog_update(godot::Vector3(static_cast<float>(centre(p.x)), 0.0f, static_cast<float>(centre(p.y))));
            const terrain::MoodLook lm = preview.mood_look_now();
            const godot::Ref<godot::ShaderMaterial> lf = preview.low_fog_material();
            const bool pass = preview.low_fog_visible() && lf.is_valid() &&
                              std::abs(param_f(lf, "density") - terrain::MOOD_LOW_FOG[1] * wm / 1000.0) < 1e-6 &&
                              // V3D-16 r11: with --sky-haze sky (the default) the sky shader draws the haze and the pass holds 0.
                              std::abs(param_f(lf, "sky_haze") - (preview.sky_haze_in_sky() ? 0.0 : lm.sky_haze)) < 1e-6 && lm.sky_haze > 0.2 &&
                              std::abs(param_f(lf, "top") - preview.low_fog_top()) < 1e-3;
            c.check(wm >= 900 && env->get_fog_depth_end() <= 1200.0f && dens && pass,
                    "T186 at the fen cell: mist " + godot::String::num_int64(wm) + ", fog end " + num(static_cast<double>(env->get_fog_depth_end())) +
                        " m, Godot's height fog " + num(static_cast<double>(env->get_fog_height_density())) + ", low fog pass " +
                        (pass ? "on" : "wrong") + " (density " + num(lf.is_valid() ? param_f(lf, "density") : -1.0) + ", sky haze " +
                        num(lm.sky_haze) + ", top " + num(preview.low_fog_top()) + " m)");
            const unsigned saved = preview.moods_off_mask() == terrain::MOODS_ALL ? 0u : preview.moods_off_mask();
            preview.set_moods_off(saved | (1u << terrain::mi(terrain::Mood::mist)));
            at_head(p);
            terrain::MoodValues w = preview.mood_weights_applied();
            const terrain::MoodLook ml = terrain::mood_combine(own_base(preview.weather_now(), st, true), w);
            preview.low_fog_update(godot::Vector3(static_cast<float>(centre(p.x)), 0.0f, static_cast<float>(centre(p.y))));
            c.check(w[1] == 0 && env->get_fog_height_density() == 0.0f && env->get_fog_depth_end() == static_cast<float>(ml.fog_end) &&
                        (w != terrain::MoodValues{} || (env->get_fog_depth_end() == terrain::FOG8_END && !preview.low_fog_visible())),
                    "T186 --moods mist (off) restores the base: fog end " + num(static_cast<double>(env->get_fog_depth_end())) + " m, others " + mood_text(w) +
                        ", low fog pass " + (preview.low_fog_visible() ? "drawn" : "not drawn"));
            preview.set_moods_off(saved);
        }
    }
    // T187: the fairy stand-in.
    const std::string status = preview.atmosphere_status();
    if (own.fae_places.empty() && own.fae_regions.empty()) {
        c.check(status.find("fairy (stand-in) none") != std::string::npos, "T187 no faerie land: status " + godot::String::utf8(status.c_str()));
    } else {
        int on_land = 0;
        if (!own.fae_places.empty()) {
            at_head(Place{"faerie", own.fae_places.front()[0], own.fae_places.front()[1]});
            on_land = preview.mood_weights_applied()[6];
        }
        // A cell 2 km from every faerie place and not in faerie-held land.
        int away = -1;
        for (int y = 20; y < own.n - 20 && away < 0; y += 7) {
            for (int x = 20; x < own.n - 20 && away < 0; x += 7) {
                bool far = true;
                for (const auto& p : own.fae_places) {
                    far = far && (x - p[0]) * (x - p[0]) + (y - p[1]) * (y - p[1]) >= 125 * 125;
                }
                if (!far) {
                    continue;
                }
                bool near_land = false;
                for (int dy = -12; dy <= 12 && !near_land; ++dy) {
                    for (int dx = -12; dx <= 12 && !near_land; ++dx) {
                        near_land = own.indicator(x + dx, y + dy)[6] != 0;
                    }
                }
                if (!near_land) {
                    at_head(Place{"away", x, y});
                    away = preview.mood_weights_applied()[6];
                }
            }
        }
        c.check(on_land > 0 && away == 0 && status.find("fairy (stand-in) ") != std::string::npos && status.find("fairy (stand-in) none") == std::string::npos,
                "T187 fairy stand-in " + godot::String::num_int64(on_land) + " at a faerie settlement, " + godot::String::num_int64(away) +
                    " 2 km from faerie land; " + godot::String::num_int64(static_cast<int64_t>(own.fae_regions.size())) + " regions, " +
                    godot::String::num_int64(static_cast<int64_t>(own.fae_places.size())) + " settlements");
        // T220 (6.14): fairy motes at the faerie settlement: sparkles by day,
        // fireflies at night, fewer at twilight; none 2 km away and none
        // with --fairy-motes off.
        if (!own.fae_places.empty()) {
            const int saved_time = preview.time_minutes();
            const bool saved_on = preview.fairy_motes_on();
            const auto p = own.fae_places.front();
            const auto count_at = [&](int x, int y, const char* when) {
                preview.set_time_minutes(*terrain::parse_time(when));
                const float X = static_cast<float>(centre(x));
                const float Z = static_cast<float>(centre(y));
                const float g = terrain::ground_top(sc.field, X, Z);
                preview.motes_update(godot::Vector3(X, g + 1.7f, Z), true);
                return std::array<int, 3>{preview.mote_count(terrain::MoteKind::firefly), preview.mote_count(terrain::MoteKind::sparkle),
                                          preview.motes_visible() ? 1 : 0};
            };
            preview.set_fairy_motes(true);
            const auto noon = count_at(p[0], p[1], "noon");
            const auto night = count_at(p[0], p[1], "night");
            const auto dusk = count_at(p[0], p[1], "twilight");
            std::array<int, 3> far{-1, -1, -1};
            if (away >= 0) {
                // the "away" cell of T187 again
                for (int y = 20; y < own.n - 20 && far[0] < 0; y += 7) {
                    for (int x = 20; x < own.n - 20 && far[0] < 0; x += 7) {
                        bool ok = true;
                        for (const auto& q : own.fae_places) {
                            ok = ok && (x - q[0]) * (x - q[0]) + (y - q[1]) * (y - q[1]) >= 125 * 125;
                        }
                        for (int dy = -12; dy <= 12 && ok; ++dy) {
                            for (int dx = -12; dx <= 12 && ok; ++dx) {
                                ok = own.indicator(x + dx, y + dy)[6] == 0;
                            }
                        }
                        if (ok) {
                            far = count_at(x, y, "night");
                        }
                    }
                }
            }
            preview.set_fairy_motes(false);
            const auto none_on = count_at(p[0], p[1], "night");
            preview.set_fairy_motes(saved_on);
            preview.set_time_minutes(saved_time);
            const auto txt = [](const std::array<int, 3>& a) {
                return godot::String::num_int64(a[0]) + " fireflies, " + godot::String::num_int64(a[1]) + " sparkles" + (a[2] != 0 ? " (drawn)" : " (not drawn)");
            };
            const bool good = noon[1] > 0 && noon[0] == 0 && noon[2] == 1 && night[0] > 0 && night[1] == 0 && night[2] == 1 && dusk[0] > 0 &&
                              dusk[0] < night[0] && far[0] == 0 && far[1] == 0 && far[2] == 0 && none_on[0] == 0 && none_on[1] == 0 && none_on[2] == 0;
            c.check(good, "T220 fairy motes at the faerie settlement: noon " + txt(noon) + "; night " + txt(night) + "; twilight " + txt(dusk) +
                              "; 2 km away at night " + txt(far) + "; --fairy-motes off " + txt(none_on));
        }
    }
    if (godot::Node3D* cam = preview.get_viewport() != nullptr ? preview.get_viewport()->get_camera_3d() : nullptr) {
        preview.mood_update(cam->get_global_position(), true);
    }
}


// Part 4 (8, r17): T191 (the precipitation nodes, no pixels) and T192 (each
// weather's values; auto's choice).
void check_weather(TerrainPreview& preview, TerrainChecker& c) {
    // On foot at the view's place (the check's camera may fly higher than
    // the 40 m cut-off of 8.4).
    const godot::Vector3 view = preview.view_position();
    const godot::Vector3 head(view.x, terrain::ground_top(preview.scene().field, view.x, view.z) + 1.7f, view.z);
    const int n = preview.scene().layout ? preview.scene().layout->n : 0;
    const terrain::Weather given = preview.weather_kind();
    // T192: auto is the core's choice at the start cell from the layers' kernels.
    if (preview.weather_from_auto()) {
        const terrain::WeatherAuto& a = preview.weather_auto_info();
        const bool ok = !a.layers ? given == terrain::Weather::clear : given == terrain::weather_from_climate(a.u, a.rain_mm, a.temp_tenths);
        c.check(ok && preview.weather_status().find("(auto: ") != std::string::npos,
                "T192 auto: " + godot::String::utf8(preview.weather_status().c_str()) + ", u " + godot::String::num_int64(a.u));
    }
    // T193 (r19, 8.1): auto over a 20 x 20 grid of places varies by area, is
    // one kind over an area, and storm (with snowstorm) is under 10 % of the
    // places outside the wettest band. The distribution is printed.
    if (n > 0 && !preview.scene().rainfall.empty() && !preview.scene().temperature.empty()) {
        const auto& sc = preview.scene();
        const terrain::WeatherRegionSums sums = terrain::weather_region_sums(sc.region, sc.rainfall, sc.temperature);
        std::array<int, terrain::WEATHER_COUNT> all{};
        std::array<int, terrain::WEATHER_COUNT> land{};
        int land_places = 0;
        int ordinary = 0;
        int ordinary_storm = 0;
        int area_mixed = 0;
        std::vector<std::pair<std::uint64_t, int>> seen;  // area key, kind
        for (int gy = 0; gy < 20; ++gy) {
            for (int gx = 0; gx < 20; ++gx) {
                const int x = (2 * gx + 1) * n / 40;
                const int y = (2 * gy + 1) * n / 40;
                const terrain::WeatherAuto a = terrain::weather_auto(sc.seed, n, x, y, sc.rainfall, sc.temperature, sc.region, sums);
                const int k = static_cast<int>(a.kind);
                ++all[static_cast<std::size_t>(k)];
                if (a.area.region) {
                    ++land_places;
                    ++land[static_cast<std::size_t>(k)];
                }
                if (terrain::rainfall_band(a.rain_mm) < 3) {
                    ++ordinary;
                    ordinary_storm += a.kind == terrain::Weather::storm || a.kind == terrain::Weather::snowstorm ? 1 : 0;
                }
                const std::uint64_t key = a.area.region ? (std::uint64_t{1} << 40) | static_cast<std::uint64_t>(a.area.id)
                                                        : (static_cast<std::uint64_t>(a.area.bx) << 20) | static_cast<std::uint64_t>(a.area.by);
                const auto it = std::find_if(seen.begin(), seen.end(), [&](const auto& e) { return e.first == key; });
                if (it == seen.end()) {
                    seen.emplace_back(key, k);
                } else {
                    area_mixed += it->second != k ? 1 : 0;
                }
            }
        }
        const auto dist = [](const std::array<int, terrain::WEATHER_COUNT>& v) {
            std::string out;
            for (int k = 0; k < terrain::WEATHER_COUNT; ++k) {
                out += (k > 0 ? ", " : "") + std::string(terrain::weather_word(static_cast<terrain::Weather>(k))) + " " + std::to_string(v[static_cast<std::size_t>(k)]);
            }
            return out;
        };
        int kinds = 0;
        for (const int v : all) {
            kinds += v > 0 ? 1 : 0;
        }
        const bool ok = area_mixed == 0 && kinds >= 2 && ordinary_storm * 10 < std::max(ordinary, 1);
        c.check(ok, "T193 auto over 400 places: " + godot::String::utf8(dist(all).c_str()) + "; on land (" + godot::String::num_int64(land_places) +
                        "): " + godot::String::utf8(dist(land).c_str()) + "; areas " + godot::String::num_int64(static_cast<int64_t>(seen.size())) +
                        ", storm outside the wettest band " + godot::String::num_int64(ordinary_storm) + "/" + godot::String::num_int64(ordinary) +
                        ", areas of two kinds " + godot::String::num_int64(area_mixed));
    }
    // T192: each weather's environment values (8.2).
    godot::Environment* env = environment(preview);
    int bad = 0;
    godot::String first;
    for (int k = 0; k < terrain::WEATHER_COUNT; ++k) {
        const auto w = static_cast<terrain::Weather>(k);
        preview.set_weather(w);
        const terrain::WeatherRow& row = terrain::weather_row(w);
        const terrain::MoodLook ml = terrain::mood_combine(own_base(&row, preview.sky_state_now(), !preview.option_given("--clouds")), preview.mood_weights_applied());
        godot::DirectionalLight3D* sun = preview.sun_light();
        const bool fog_ok = env == nullptr || !preview.fog_on() || std::abs(static_cast<double>(env->get_fog_depth_end()) - ml.fog_end) < 0.5;
        const bool sun_ok = sun == nullptr || !sun->has_shadow() ||
                            std::abs(static_cast<double>(sun->get_param(godot::Light3D::PARAM_SHADOW_OPACITY)) - row.shadow_opacity) < 1e-4 ||
                            std::abs(static_cast<double>(sun->get_param(godot::Light3D::PARAM_SHADOW_OPACITY)) - row.shadow_opacity * static_cast<double>(terrain::SHADOW_OPACITY9)) < 1e-4;
        const bool status_ok = preview.weather_status().rfind(std::string("weather ") + row.word, 0) == 0;
        const godot::Ref<godot::ShaderMaterial> mat = preview.atmosphere_sky_material();
        const bool cover_ok = !mat.is_valid() || std::abs(param_f(mat, "atm_cloud_cover") - ml.cloud_cover) < 1e-6;
        if (!(fog_ok && sun_ok && status_ok && cover_ok)) {
            ++bad;
            if (first.is_empty()) {
                first = godot::String(row.name) + (fog_ok ? "" : " fog") + (sun_ok ? "" : " shadow") + (status_ok ? "" : " status") + (cover_ok ? "" : " cover");
            }
        }
    }
    c.check(bad == 0, "T192 the six weathers' fog end, shadow opacity, cloud cover and status (8.2)" + (first.is_empty() ? godot::String() : " (first: " + first + ")"));
    // T191: rain and snow nodes: children of the preview, world-anchored drops.
    preview.set_weather(terrain::Weather::rain);
    preview.precip_update(head, true);
    godot::MultiMeshInstance3D* rain = preview.rain_node();
    const terrain::PrecipAmounts& am = preview.precip_now();
    const bool vr = preview.quality_level() == terrain::Quality::vr;
    if (preview.option_given("--precip") && !preview.option_given("--look-v3d13")) {
        const bool off = am.rain_pm == 0 && am.snow_pm == 0;
        bool anchored = true;
        std::string why;
        if (!off && rain != nullptr) {
            godot::Node* cam = preview.get_viewport() != nullptr ? preview.get_viewport()->get_camera_3d() : nullptr;
            anchored = rain->get_parent() == &preview && (cam == nullptr || !cam->is_ancestor_of(rain));
            const godot::Ref<godot::MultiMesh> mm = rain->get_multimesh();
            const int per = terrain::precip_per_cell(am.rain_kind, vr);
            const terrain::AnchorCell hc = terrain::anchor_head_cell(std::llround(static_cast<double>(head.x) * 1000.0), std::llround(static_cast<double>(head.z) * 1000.0), n);
            const auto cells = terrain::precip_cells(hc, n);
            const bool count_ok = mm.is_valid() && mm->is_using_custom_data() && mm->get_instance_count() == static_cast<int32_t>(cells.size()) * per;
            // The head cell's drops are at their keyed places; moving the head one
            // cell keeps them (the same world points in both builds, U462 in the scene).
            std::vector<terrain::Drop> drops;
            terrain::cell_drops(hc, n, terrain::RAIN_KEY, per, drops);
            const auto has = [&](const godot::Ref<godot::MultiMesh>& m, const terrain::Drop& d) {
                const float X = static_cast<float>(static_cast<double>(d.x_mm) / 1000.0);
                const float Z = static_cast<float>(static_cast<double>(d.z_mm) / 1000.0);
                // The buffer, not get_instance_transform: headless that gives the identity (T18).
                const godot::PackedFloat32Array b = m->get_buffer();
                for (int64_t i = 0; i + 15 < b.size(); i += 16) {
                    if (b[i + 3] == X && b[i + 11] == Z) {
                        return true;
                    }
                }
                return false;
            };
            bool kept = count_ok && !drops.empty() && has(mm, drops[0]) && has(mm, drops.back());
            const float centre = static_cast<float>(static_cast<double>(terrain::anchor_corner_mm(hc.x, n) + 8000) / 1000.0);
            const godot::Vector3 moved(centre + 16.0f, head.y, head.z);
            preview.precip_update(moved, true);
            const terrain::AnchorCell hc2 = preview.precip_cell();
            kept = kept && hc2.x == std::min(hc.x + 1, n - 1) && has(rain->get_multimesh(), drops[0]) && has(rain->get_multimesh(), drops.back());
            preview.precip_update(head, true);
            why = std::string(count_ok ? "" : " count") + (kept ? "" : " not kept");
            anchored = anchored && count_ok && kept;
        }
        const bool amounts = off || am.rain_pm == (1000 - am.sigma_pm) * terrain::precip_canopy_pm(preview.mood_weights_applied()[terrain::mi(terrain::Mood::canopy)]) / 1000;
        c.check(!preview.precip_option() ? off : (rain != nullptr && rain->is_visible() && anchored && amounts),
                "T191 rain: node under the preview, keyed drops kept across a cell, amount " + godot::String::num_int64(am.rain_pm) + " per mille, snow share " +
                    godot::String::num_int64(am.sigma_pm) + (why.empty() ? godot::String() : godot::String::utf8(why.c_str())));
        // Snow: the snow node only.
        preview.set_weather(terrain::Weather::snow);
        preview.precip_update(head, true);
        const terrain::PrecipAmounts& sn = preview.precip_now();
        const bool snow_ok = !preview.precip_option() || (preview.snow_node() != nullptr && preview.snow_node()->is_visible() && sn.sigma_pm == 1000 &&
                                                         (preview.rain_node() == nullptr || !preview.rain_node()->is_visible()));
        c.check(snow_ok, "T191 snow: the snow node alone, share 1000");
        // 8.3 at a cold cell: sigma > 0 under rain.
        const std::vector<std::int16_t>& temp = preview.scene().temperature;
        int coldest = -1;
        for (std::size_t i = 0; i < temp.size(); ++i) {
            if (coldest < 0 || temp[i] < temp[static_cast<std::size_t>(coldest)]) {
                coldest = static_cast<int>(i);
            }
        }
        if (coldest >= 0 && n > 0 && temp[static_cast<std::size_t>(coldest)] <= -10) {
            preview.set_weather(terrain::Weather::rain);
            const float X = static_cast<float>(static_cast<double>(terrain::anchor_corner_mm(coldest % n, n) + 8000) / 1000.0);
            const float Z = static_cast<float>(static_cast<double>(terrain::anchor_corner_mm(coldest / n, n) + 8000) / 1000.0);
            const float g = terrain::ground_top(preview.scene().field, X, Z);
            preview.precip_update(godot::Vector3(X, g + 1.7f, Z), true);
            c.check(preview.precip_now().sigma_pm > 0, "T191 rain at the coldest cell falls as snow: share " + godot::String::num_int64(preview.precip_now().sigma_pm));
        }
    }
    preview.set_weather(given);
    preview.precip_update(view, true);
}

}  // namespace

bool atmosphere_run(const TerrainPreview& preview) {
    return preview.option_given("--time") || preview.option_given("--moods") || preview.look_v3d13().any();
}

void run_atmosphere_checks(TerrainPreview& preview, TerrainChecker& c) {
    if (preview.look_v3d13().all()) {
        check_v3d13(preview, c);
        return;
    }
    godot::Environment* env = environment(preview);
    godot::DirectionalLight3D* sun = preview.sun_light();
    godot::DirectionalLight3D* moon = preview.moon_light();
    const godot::Ref<godot::ShaderMaterial> mat = preview.atmosphere_sky_material();
    if (env == nullptr || sun == nullptr || moon == nullptr || !mat.is_valid() || !preview.time_moves_sun()) {
        c.check(false, "T180 no environment, sun, moon or sky material, or the time does not move the sun");
        return;
    }
    // T181: the sky shader's code.
    const godot::Ref<godot::Shader> shader = mat->get_shader();
    const godot::String code_g = shader.is_valid() ? shader->get_code() : godot::String();
    const std::string code(code_g.utf8().get_data());
    c.check(env->get_sky().is_valid() && env->get_sky()->get_material() == godot::Ref<godot::Material>(mat) &&
                code.find("atm_star_field") != std::string::npos && code.find("atm_moon") != std::string::npos &&
                code.find("atm_cloud_cover") != std::string::npos && !has_time_token(code) && code.find("POSITION") == std::string::npos,
            "T181 the sky shader holds the star, moon and cloud code, no TIME and no POSITION");
    // T230 (r10, 6.16): the foliage shaders take FOLIAGE_SPECULAR, no 0.3.
    {
        const std::string leaf = foliage_shader_code(false);
        const std::string card = foliage_shader_code(true);
        const std::string cls = impostor_class_shader_code();
        const std::string decl = "const float FOLIAGE_SPECULAR = " + std::to_string(terrain::FOLIAGE_SPECULAR) + ";";
        bool ok = true;
        for (const std::string* t : {&leaf, &card, &cls}) {
            ok = ok && t->find(decl) != std::string::npos && t->find("SPECULAR = FOLIAGE_SPECULAR;") != std::string::npos &&
                 t->find("SPECULAR = 0.3") == std::string::npos;
        }
        c.check(ok && terrain::FOLIAGE_SPECULAR < 0.3, "T230 leaf, card and class impostor shaders use FOLIAGE_SPECULAR " +
                                                           godot::String::num(terrain::FOLIAGE_SPECULAR, 2));
    }
    // T231 (r10, 6.16): each cover material's luma_cap is cover_luma_cap of
    // its kind and atlas mean: c7 above 0, the others 0.
    {
        int have = 0;
        int bad = 0;
        godot::String got;
        for (int k = 0; k < terrain::COVER_KIND_COUNT_V9; ++k) {
            const godot::Ref<godot::ShaderMaterial> m = preview.cover_material(k);
            if (m.is_null()) {
                continue;
            }
            ++have;
            const double want = terrain::cover_luma_cap(k, preview.cover_mean(k));
            const double v = static_cast<double>(m->get_shader_parameter("luma_cap"));
            if (std::abs(v - want) > 1e-6 || (k == 7) != (want > 0.0)) {
                ++bad;
            }
            got += " c" + godot::String::num_int64(k) + " " + godot::String::num(v, 4);
        }
        c.check(have == 0 || (bad == 0 && have >= 8), "T231 cover luma caps (" + godot::String::num_int64(have) + " kinds):" + got);
    }
    const int saved = preview.time_minutes();
    const int filter_sets = preview.shadow_filter_sets();
    int bad180 = 0;
    int bad181 = 0;
    int bad195 = 0;
    int bad205 = 0;
    godot::String first;
    const auto fail = [&first](int& count, const godot::String& what) {
        if (count++ == 0 && first.is_empty()) {
            first = what;
        }
    };
    for (const terrain::TimePreset& p : terrain::TIME_PRESETS) {
        preview.set_time_minutes(p.minutes);
        const terrain::SkyState st = terrain::sky_state(p.minutes);
        const godot::String at = godot::String(p.name) + ": ";
        // T180: the sun's direction, energy and colour; the moon opposite;
        // exactly one light casting; unmapped_sun_toward toward it.
        const auto dir = terrain::light_direction(terrain::sun_angles_shown(p.minutes));
        if (!near3(travel(sun), dir, 1e-5)) {
            fail(bad180, at + godot::String("sun direction"));
        }
        if (p.minutes != terrain::TIME_DEFAULT_MINUTES && !near3(travel(sun), terrain::sun_direction(p.minutes), 1e-5)) {
            fail(bad180, at + godot::String("sun direction against sun_direction(t)"));
        }
        // Part 2: the moods at the start act on the light (6.5); with every weight 0 the base.
        const terrain::MoodLook ml = terrain::mood_combine(own_base(preview.weather_now(), st, !preview.option_given("--clouds")), preview.mood_weights_applied());
        if (std::abs(static_cast<double>(sun->get_param(godot::Light3D::PARAM_ENERGY)) - ml.sun_energy) > 1e-6 ||
            !near_colour(sun->get_color(), terrain::Rgb{st.light.sun_colour[0] * ml.sun_tint[0], st.light.sun_colour[1] * ml.sun_tint[1], st.light.sun_colour[2] * ml.sun_tint[2]}, 1e-6) ||
            sun->is_visible() != st.sun_visible) {
            fail(bad180, at + godot::String("sun energy, colour or visibility"));
        }
        if (!near3(travel(moon), {-dir[0], -dir[1], -dir[2]}, 1e-5) || moon->is_visible() != st.moon_visible ||
            std::abs(static_cast<double>(moon->get_param(godot::Light3D::PARAM_ENERGY)) - st.moon_energy * ml.sun_factor *
                                                                                                    (preview.weather_now() != nullptr ? preview.weather_now()->sun : 1.0)) > 1e-6) {
            fail(bad180, at + godot::String("moon direction, energy or visibility"));
        }
        const bool shadows = sun->has_shadow() || moon->has_shadow();
        if (shadows && (casting_lights(preview) != 1 || sun->has_shadow() != st.sun_casts || moon->has_shadow() == st.sun_casts)) {
            fail(bad180, at + godot::String("not exactly one casting light, or the wrong one"));
        }
        // T205 (6.13): the casting light rolled so that its y axis is square
        // to the head's position (within SHADOW_ROLL_HOLD_M), its direction kept.
        if (godot::DirectionalLight3D* casting = sun->has_shadow() ? sun : moon->has_shadow() ? moon : nullptr;
            casting != nullptr && preview.shadow_roll_on()) {
            godot::Node3D* cam = preview.get_viewport() != nullptr ? preview.get_viewport()->get_camera_3d() : nullptr;
            const godot::Vector3 head = cam != nullptr ? cam->get_global_position() : godot::Vector3();
            const godot::Vector3 y = casting->get_global_transform().basis.get_column(1).normalized();
            if (std::abs(static_cast<double>(y.dot(head))) > terrain::SHADOW_ROLL_HOLD_M + 1.0) {
                fail(bad205, at + godot::String("casting light's y axis ") + godot::String::num(static_cast<double>(y.dot(head)), 1) + " m from the head");
            }
        }
        const godot::Variant tv = godot::RenderingServer::get_singleton()->global_shader_parameter_get(TerrainPreview::SUN_TOWARD_GLOBAL);
        if (tv.get_type() == godot::Variant::VECTOR3) {
            const godot::Vector3 toward = tv;
            const godot::Vector3 want = st.sun_casts ? -travel(sun) : -travel(moon);
            if (toward.distance_to(want) > 1e-5f) {
                fail(bad180, at + godot::String("unmapped_sun_toward"));
            }
        }
        if (env->get_ambient_light_energy() < static_cast<float>(terrain::AMBIENT_FLOOR) - 1e-6f ||
            std::abs(static_cast<double>(env->get_ambient_light_energy()) - ml.ambient_energy) > 1e-6 ||
            !near_colour(env->get_ambient_light_color(), ml.ambient_colour, 1e-6)) {
            fail(bad180, at + godot::String("ambient"));
        }
        // T181: the sky material's parameters equal the core's.
        terrain::SkyUniforms u = terrain::sky_uniforms(st, true, true);
        if (const terrain::WeatherRow* w = preview.weather_now()) {
            terrain::weather_apply_sky(u, *w, true);
        }
        const godot::Vector3 sd = mat->get_shader_parameter("atm_sun_dir");
        const godot::Vector3 md = mat->get_shader_parameter("atm_moon_dir");
        if (static_cast<bool>(mat->get_shader_parameter("atm_on")) != u.atm_on || !near3(sd, u.sun_toward, 1e-6) || !near3(md, u.moon_toward, 1e-6) ||
            std::abs(param_f(mat, "atm_stars") - u.stars) > 1e-6 || std::abs(param_f(mat, "atm_moon") - u.moon) > 1e-6 ||
            std::abs(param_f(mat, "atm_glow") - u.glow) > 1e-6 || std::abs(param_f(mat, "atm_sun_disc") - u.sun_disc) > 1e-6 ||
            std::abs(param_f(mat, "atm_sun_sky") - u.sun_sky) > 1e-6 || std::abs(param_f(mat, "atm_cloud_cover") - ml.cloud_cover) > 1e-6) {
            fail(bad181, at + godot::String("sky uniforms"));
        }
        if (u.atm_on && (!near_colour(mat->get_shader_parameter("sky_top_color"), u.top, 1e-6) ||
                         !near_colour(mat->get_shader_parameter("sky_horizon_color"), u.horizon, 1e-6))) {
            fail(bad181, at + godot::String("zenith or horizon colour"));
        }
        // T195: the sky's ground colour is the sea (as lit) mixed toward the
        // fog colour by FOG8_DENSITY, and the fog's colour is the horizon.
        if (preview.fog_on()) {
            const godot::Color horizon(static_cast<float>(ml.fog[0]), static_cast<float>(ml.fog[1]), static_cast<float>(ml.fog[2]));
            const godot::Color sea_rgb = [&preview]() {
                const std::uint32_t rgb = preview.scene().sea_rgb;
                return godot::Color(static_cast<float>((rgb >> 16) & 0xFF) / 255.0f, static_cast<float>((rgb >> 8) & 0xFF) / 255.0f,
                                    static_cast<float>(rgb & 0xFF) / 255.0f);
            }();
            const auto k = static_cast<float>(terrain::sea_light_factor(st.light));
            const godot::Color sea = k < 1.0f ? godot::Color(sea_rgb.r * k, sea_rgb.g * k, sea_rgb.b * k) : sea_rgb;
            const godot::Color want = sea.lerp(horizon, terrain::FOG8_DENSITY);
            const godot::Color ground = mat->get_shader_parameter("ground_horizon_color");
            const godot::Color bottom = mat->get_shader_parameter("ground_bottom_color");
            if (!near_colour(env->get_fog_light_color(), horizon, 1e-6) || !near_colour(ground, want, 1e-5) || !near_colour(bottom, want, 1e-5)) {
                fail(bad195, at + godot::String("ground ") + godot::String(godot::Variant(ground)) + " against " + godot::String(godot::Variant(want)));
            }
        }
    }
    // r7 (item 5): a time step never gives the renderer the shadow filter
    // again (Godot re-creates every pipeline on that call: the hitch).
    c.check(preview.shadow_filter_sets() == filter_sets && filter_sets <= 1,
            "T197 the 7 time steps set the shadow filter quality " + godot::String::num_int64(preview.shadow_filter_sets() - filter_sets) +
                " times (" + godot::String::num_int64(filter_sets) + " before)");
    c.check(bad180 == 0, "T180 sun, moon, one casting light, unmapped_sun_toward and ambient at each of the 7 presets" +
                             (first.is_empty() ? godot::String() : " (first: " + first + ")"));
    c.check(bad181 == 0, "T181 the sky material's parameters equal the core's at each preset");
    c.check(bad205 == 0, "T205 the casting light's y axis square to the head (6.13) at each of the 7 presets" +
                             (first.is_empty() ? godot::String() : " (first: " + first + ")"));
    c.check(bad195 == 0, "T195 the sky's ground is the sea mixed toward the fog colour at each preset (fog " +
                             godot::String(preview.fog_on() ? "on" : "off") + ")");
    preview.set_time_minutes(saved);
    if (preview.moods_wanted()) {
        check_moods(preview, c);  // part 2
    }
    const std::string status = preview.atmosphere_status();
    const std::string want = "atmosphere: time " + terrain::time_text(saved);
    c.check(status.rfind(want, 0) == 0, "T180 status: " + godot::String::utf8(status.c_str()));
    run_wind_checks(preview, c);  // part 3 (r11)
    if (preview.option_given("--lightning")) {
        check_weather(preview, c);  // part 4 (r17): the run that names --lightning
    }
}

}  // namespace unmapped
