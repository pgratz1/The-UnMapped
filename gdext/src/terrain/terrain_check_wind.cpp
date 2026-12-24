// V3D-14 12.2, part 3 (r11): wind and the low mist in the terrain check.
// T188 (the materials that sway; in the real-model run), T190 (the wind's
// direction, strength and globals), T260 (the --look-v3d13 wind,mist and
// --wind off --mist off shaders hold neither the block nor the march), T262
// to T264 and T266 (the mist: drawn, status, masks, time of day, the window).
// The pictures of T189, T260 (identity), T261 and T262 (pixels) and the
// bench of T265 are the engineer's Xvfb runs: the check runs headless, with
// no renderer.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include "terrain/atmosphere.hpp"
#include "terrain/moods.hpp"
#include "terrain/species.hpp"
#include "terrain/terrain_check_internal.hpp"
#include "terrain/terrain_data.hpp"
#include "terrain/terrain_preview.hpp"
#include "terrain/wind.hpp"

namespace unmapped {

namespace {

godot::String gs(const std::string& s) { return godot::String::utf8(s.c_str(), static_cast<int64_t>(s.size())); }

std::string code_of(const godot::Ref<godot::Material>& m) {
    const godot::Ref<godot::ShaderMaterial> sm = m;
    if (sm.is_null() || sm->get_shader().is_null()) {
        return {};
    }
    return std::string(sm->get_shader()->get_code().utf8().get_data());
}

bool has_block(const std::string& code) { return code.find("sws * sa * sg * sfade * sh * sh") != std::string::npos; }

bool has_time(const std::string& code) {
    for (std::size_t at = code.find("TIME"); at != std::string::npos; at = code.find("TIME", at + 1)) {
        const auto word = [](char ch) { return std::isalnum(static_cast<unsigned char>(ch)) != 0 || ch == '_'; };
        if ((at == 0 || !word(code[at - 1])) && (at + 4 >= code.size() || !word(code[at + 4]))) {
            return true;
        }
    }
    return false;
}

godot::Vector3 head_at(const TerrainPreview& preview, int x, int y, float above = 1.7f, float ox = 0.0f, float oz = 0.0f) {
    const TerrainScene& sc = preview.scene();
    const float X = sc.layout->origin + 16.0f * static_cast<float>(x) + ox;
    const float Z = sc.layout->origin + 16.0f * static_cast<float>(y) + oz;
    return godot::Vector3(X, terrain::ground_top(sc.field, X, Z) + above, Z);
}

void place(TerrainPreview& preview, const godot::Vector3& head) {
    preview.mood_update(head, true);
    preview.wind_update(head, true);
    preview.low_fog_update(head);
}

bool mist_on_param(const TerrainPreview& preview) {
    const godot::Ref<godot::ShaderMaterial>& m = preview.low_fog_material();
    return m.is_valid() && static_cast<bool>(m->get_shader_parameter("mist_on"));
}

int minutes_of(const char* name) {
    for (const terrain::TimePreset& p : terrain::TIME_PRESETS) {
        if (std::string(p.name) == name) {
            return p.minutes;
        }
    }
    return terrain::TIME_DEFAULT_MINUTES;
}

}  // namespace

void run_wind_model_checks(TerrainPreview& preview, TerrainChecker& c) {
    // T188: the cover, leaf and tree, shrub and dead-tree bark materials hold
    // the sway block with 7.2's uniforms; rock, stone, snag, stump and
    // impostor materials do not; no shader reached here reads TIME.
    if (!preview.models_real()) {
        return;
    }
    int sway = 0, still = 0, bad = 0, timed = 0;
    godot::String first;
    const auto fail = [&](const godot::String& what) {
        if (bad++ == 0) {
            first = what;
        }
    };
    for (const VariantModel& vm : preview.real_models().variants) {
        const terrain::SwayClass cls = terrain::slot_sway_class(vm.slot);  // r14: by sway kind (7.10)
        for (std::size_t l = 0; l < vm.lods.size(); ++l) {
            const godot::Ref<godot::ArrayMesh>& mesh = vm.lods[l];
            if (mesh.is_null()) {
                continue;
            }
            for (int32_t s = 0; s < mesh->get_surface_count(); ++s) {
                const godot::Ref<godot::ShaderMaterial> m = mesh->surface_get_material(s);
                const std::string code = code_of(m);
                if (code.empty()) {
                    continue;
                }
                timed += has_time(code) ? 1 : 0;
                const bool impostor = code.find("shadows_disabled") != std::string::npos;
                const bool hull = static_cast<float>(m->get_shader_parameter("roughness")) == 1.0f && !has_block(code) && cls != terrain::SwayClass::still;
                const bool want = preview.wind_built() && cls != terrain::SwayClass::still && !impostor && !hull;
                if (has_block(code) != want) {
                    fail(godot::String("slot ") + godot::String::num_int64(vm.slot) + " LOD " + godot::String::num_int64(static_cast<int64_t>(l)) + " surface " +
                         godot::String::num_int64(s) + (want ? " has no block" : " sways"));
                }
                if (has_block(code)) {
                    ++sway;
                    const terrain::SwayLook sl = terrain::sway_look(cls, code.find("leaf_flutter") != std::string::npos);
                    const float amp = m->get_shader_parameter("sway_amp");
                    const float h0 = m->get_shader_parameter("sway_h0");
                    const float fr = m->get_shader_parameter("sway_freq");
                    const float reach = m->get_shader_parameter("sway_reach");
                    const float height = m->get_shader_parameter("sway_height");
                    const float rigid = m->get_shader_parameter("sway_rigid");
                    if (std::abs(static_cast<double>(amp) - sl.amp) > 1e-6 || std::abs(static_cast<double>(h0) - sl.h0) > 1e-6 ||
                        std::abs(static_cast<double>(rigid) - sl.rigid) > 1e-6 ||
                        std::abs(static_cast<double>(fr) - sl.freq) > 1e-6 ||
                        std::abs(static_cast<double>(reach) - terrain::impostor_reach_unit(vm.slot)) > 1e-3 || !(height > 0.05f)) {
                        fail(godot::String("slot ") + godot::String::num_int64(vm.slot) + " uniforms " + godot::String::num(static_cast<double>(amp), 4) + " " +
                             godot::String::num(static_cast<double>(h0), 3) + " " + godot::String::num(static_cast<double>(fr), 3) + " " + godot::String::num(static_cast<double>(reach), 2) + " " + godot::String::num(static_cast<double>(height), 2));
                    }
                } else {
                    ++still;
                }
            }
        }
    }
    int cover_sway = 0;
    for (int k = 0; k < terrain::COVER_KIND_COUNT_V9; ++k) {
        const godot::Ref<godot::Material> m = preview.cover_material(k);
        const std::string code = code_of(m);
        if (code.empty()) {
            continue;
        }
        timed += has_time(code) ? 1 : 0;
        const bool stone = code.find("#define STONE") != std::string::npos;
        if (has_block(code) != (preview.wind_built() && !stone)) {
            fail(godot::String("cover c") + godot::String::num_int64(k) + (stone ? " stone sways" : " has no block"));
        }
        if (has_block(code)) {
            ++cover_sway;
            const godot::Ref<godot::ShaderMaterial> sm = m;
            const double amp = static_cast<double>(static_cast<float>(sm->get_shader_parameter("sway_amp")));
            if (std::abs(amp - terrain::sway_look(terrain::cover_sway_class(k), false).amp) > 1e-6) {
                fail(godot::String("cover c") + godot::String::num_int64(k) + " sway_amp " + godot::String::num(amp, 3));
            }
        }
    }
    c.check(bad == 0 && timed == 0 && (!preview.wind_built() || (sway > 0 && cover_sway > 0)),
            "T188 sway block on " + godot::String::num_int64(sway) + " model and " + godot::String::num_int64(cover_sway) +
                " cover materials (leaf, bark of trees, shrubs, dead trees; cover but stones), none on " + godot::String::num_int64(still) +
                " (rocks, snags, stumps, impostors, hulls); no TIME" + (first.is_empty() ? godot::String() : " (first: " + first + ")"));
}

void run_wind_checks(TerrainPreview& preview, TerrainChecker& c) {
    const TerrainScene& sc = preview.scene();
    if (!sc.layout) {
        return;
    }
    const terrain::LookV3d13& l13 = preview.look_v3d13();
    // T260 (r11): --look-v3d13 wind,mist and --wind off --mist off build
    // neither the block nor the march; the shader texts without them are
    // part 2's.
    {
        const bool ok = !has_block(cover_shader_code(false)) && !has_block(foliage_shader_code(false, false)) &&
                        !has_block(model_shader_code(false, false, false)) && !has_block(model_shader_code(true, false, false)) &&
                        !has_block(foliage_shader_code(true, true)) &&
                        terrain::low_fog_mist_shader_code(false) == std::string(terrain::low_fog_shader_code()) &&
                        has_block(cover_shader_code(true)) && has_block(foliage_shader_code(false, true)) && has_block(model_shader_code(false, false, true));
        const bool built = (!l13.wind || !preview.wind_built()) && (!l13.mist || !preview.mist_built());
        c.check(ok && built, godot::String("T260 shaders without the sway block or the march with --look-v3d13 wind,mist or --wind off --mist off (wind ") +
                                 (preview.wind_built() ? "built" : "not built") + ", mist " + (preview.mist_built() ? "built" : "not built") + ")");
    }
    if (!preview.wind_built() && !preview.mist_built()) {
        return;
    }
    const int saved = preview.time_minutes();
    const godot::Vector3 start = preview.view_position();
    // T190: the direction from the climate row, the strength per 7.1 with the
    // check's own sum, the four globals as set.
    {
        const terrain::WindDirection& d = preview.wind_dir();
        const std::optional<std::int64_t> code = preview.scene().wind_toward;
        const int want_code = code && *code >= 0 && *code <= 7 ? static_cast<int>(*code) : 7;
        const auto wc = static_cast<std::size_t>(want_code);
        static constexpr std::array<int, 8> DX = {1, 1, 0, -1, -1, -1, 0, 1};
        static constexpr std::array<int, 8> DZ = {0, 1, 1, 1, 0, -1, -1, -1};
        const double len = std::sqrt(static_cast<double>(DX[wc] * DX[wc] + DZ[wc] * DZ[wc]));
        const bool dir_ok = d.code == want_code && std::abs(d.x - DX[wc] / len) < 1e-12 && std::abs(d.z - DZ[wc] / len) < 1e-12 &&
                            d.assumed == !(code && *code >= 0 && *code <= 7);
        place(preview, start);
        static constexpr std::array<int, 7> DELTA = {-105, -100, 100, 300, -115, 200, 0};  // r13
        std::int64_t sum = 0;
        for (std::size_t m = 0; m < 7; ++m) {
            sum += static_cast<std::int64_t>(preview.mood_weights_applied()[m]) * DELTA[m];
        }
        const int own = preview.option_given("--wind-strength") ? preview.wind_strength_pm() : static_cast<int>(std::clamp<std::int64_t>(preview.wind_base() + sum / 1000, 0, 1000));  // r17: the weather's base
        const std::array<float, 5> g = preview.wind_globals();
        const bool globals = g[0] == (preview.wind_on() ? static_cast<float>(own) / 1000.0f : 0.0f) && g[1] == static_cast<float>(preview.wind_radius()) &&
                             g[2] == (preview.wind_shadows() ? 1.0f : 0.0f) && g[3] == static_cast<float>(d.x) && g[4] == static_cast<float>(d.z);
        c.check(dir_ok && preview.wind_strength_pm() == own && globals,
                "T190 wind toward " + godot::String(terrain::wind_direction_name(d.code)) + " (code " + godot::String::num_int64(want_code) + "), strength " +
                    godot::String::num_int64(preview.wind_strength_pm()) + " (check " + godot::String::num_int64(own) + "), globals " +
                    godot::String::num(static_cast<double>(g[0]), 3) + ", " + godot::String::num(static_cast<double>(g[1]), 1) + " m, shadows " + godot::String::num(static_cast<double>(g[2]), 0));
    }
    if (!preview.mist_built() || !preview.fog_on()) {
        preview.set_time_minutes(saved);
        place(preview, start);
        return;
    }
    const terrain::MoodField& f = preview.mood_field();
    const int n = sc.layout->n;
    // A fen or marsh cell with fen all round (T262), and a fen edge (T264).
    int fx = -1, fy = -1, ex = -1;
    for (int y = 8; y < n - 8 && fx < 0; y += 3) {
        for (int x = 8; x < n - 8; x += 3) {
            bool all = true;
            for (int d = -2; d <= 2 && all; ++d) {
                all = terrain::mood_indicators(f, x + d, y)[terrain::mi(terrain::Mood::mist)] == 1000 &&
                      terrain::mood_indicators(f, x, y + d)[terrain::mi(terrain::Mood::mist)] == 1000;
            }
            if (all) {
                fx = x;
                fy = y;
                break;
            }
        }
    }
    if (fx >= 0) {
        for (int x = fx; x < std::min(n - 8, fx + 200); ++x) {
            if (terrain::mood_indicators(f, x, fy)[terrain::mi(terrain::Mood::mist)] == 0) {
                ex = x;
                break;
            }
        }
    }
    const bool bog_masked = (preview.moods_off_mask() & (1u << terrain::mi(terrain::Mood::mist))) != 0;
    if (fx >= 0 && !bog_masked) {
        // T262: at the fen cell at dusk the pass is drawn with the mist on;
        // the status names the bog; at night the mist is the bog's too.
        preview.set_time_minutes(minutes_of("dusk"));
        place(preview, head_at(preview, fx, fy));
        const std::string st = preview.atmosphere_status();
        const bool dusk_ok = preview.low_fog_visible() && mist_on_param(preview) && st.find(" (bog)") != std::string::npos;
        preview.set_time_minutes(minutes_of("night"));
        place(preview, head_at(preview, fx, fy));
        const bool night_ok = preview.low_fog_visible() && preview.mist_head_value().m > 0;
        // Alt+N turns the march off (the pass stays for the mood).
        preview.toggle_mist();
        const bool off_ok = !mist_on_param(preview) && preview.atmosphere_status().find("mist off") != std::string::npos;
        preview.toggle_mist();
        c.check(dusk_ok && night_ok && off_ok, "T262 fen cell (" + godot::String::num_int64(fx) + " " + godot::String::num_int64(fy) +
                                                   "): pass drawn with mist_on at dusk, status '" + gs(st.substr(st.find("mist"), 22)) +
                                                   "'; at night mist " + godot::String::num_int64(preview.mist_head_value().m) + "; Alt+N off and on");
        // T264: walking 0.25 m steps across the fen edge changes the head's
        // value by at most 17 per mille a step.
        if (ex >= 0) {
            preview.set_time_minutes(minutes_of("dusk"));
            int last = -1, worst = 0, lo = 1000, hi = 0;
            const float span = 16.0f * static_cast<float>(ex - fx + 2);
            for (float s = 0.0f; s <= span; s += 0.25f) {
                const godot::Vector3 h = head_at(preview, fx, fy, 1.7f, s, 0.0f);
                // Waiting: a window left to a worker would be taken whenever the
                // task happened to end, and the reading would follow the machine's load.
                preview.wind_update(h, true);
                const int v = preview.mist_head_value().m;
                if (last >= 0) {
                    worst = std::max(worst, std::abs(v - last));
                }
                lo = std::min(lo, v);
                hi = std::max(hi, v);
                last = v;
            }
            c.check(worst <= 17 && hi > lo, "T264 across the fen edge in 0.25 m steps: largest change " + godot::String::num_int64(worst) +
                                                " per mille a step (" + godot::String::num_int64(hi) + " to " + godot::String::num_int64(lo) + ")");
        }
    } else {
        TerrainChecker::info(godot::String("T262 no fen cell (or the mist mood masked) on this world"));
    }
    // T263: a lake shore with no mood haze: water mist at dusk and twilight
    // with the pass drawn; none and no pass at noon and night.
    {
        int lx = -1, ly = -1;
        const terrain::MistTime dusk_f = terrain::mist_time(0);
        for (int y = 64; y < n - 64 && lx < 0; y += 5) {
            for (int x = 64; x < n - 64 && lx < 0; x += 5) {
                if (preview.water_model().grid.v <= 1) {
                    break;
                }
                const float X = sc.layout->origin + 16.0f * static_cast<float>(x);
                const float Z = sc.layout->origin + 16.0f * static_cast<float>(y);
                const int pts = terrain::level_water_points(preview.water_model(), sc.field, X, Z);
                if (pts == 0 || pts == 9) {
                    continue;
                }
                const terrain::MoodValues ind = terrain::mood_indicators(f, x, y);
                if (ind[terrain::mi(terrain::Mood::mist)] != 0 || ind[terrain::mi(terrain::Mood::corrupt)] > 250 || ind[terrain::mi(terrain::Mood::fairy_standin)] != 0) {
                    continue;
                }
                preview.set_time_minutes(minutes_of("dusk"));
                place(preview, head_at(preview, x, y));
                const terrain::MoodLook ml = preview.mood_look_now();
                if (ml.low_fog == 0.0 && ml.sky_haze == 0.0 && preview.mist_head_value().m > 0) {
                    lx = x;
                    ly = y;
                }
            }
        }
        (void)dusk_f;
        if (lx >= 0) {
            bool ok = true;
            godot::String got;
            for (const char* t : {"dusk", "twilight", "noon", "night"}) {
                preview.set_time_minutes(minutes_of(t));
                place(preview, head_at(preview, lx, ly));
                const bool lit = std::string(t) == "dusk" || std::string(t) == "twilight";
                const std::string st = preview.atmosphere_status();
                const bool none = st.find("mist none") != std::string::npos;
                const bool water = st.find("(water)") != std::string::npos;
                ok = ok && (lit ? (water && preview.low_fog_visible() && mist_on_param(preview)) : (none && !preview.low_fog_visible()));
                got += godot::String(" ") + t + " " + godot::String::num_int64(preview.mist_head_value().m) + (preview.low_fog_visible() ? " pass" : " no pass");
            }
            c.check(ok, "T263 lake shore (" + godot::String::num_int64(lx) + " " + godot::String::num_int64(ly) + "), no mood haze:" + got);
        } else {
            TerrainChecker::info(godot::String("T263 no lake shore without mood haze on this world"));
        }
        // The faerie settlement: mist none (fairy places stay clear).
        if (!preview.fairy_facts().settlements.empty()) {
            const auto& p = preview.fairy_facts().settlements.front();
            preview.set_time_minutes(minutes_of("dusk"));
            place(preview, head_at(preview, p.x, p.y));
            const std::string st = preview.atmosphere_status();
            c.check(st.find("mist none") != std::string::npos, "T263 at the faerie settlement (" + godot::String::num_int64(p.x) + " " +
                                                                    godot::String::num_int64(p.y) + ") at dusk: mist none");
        }
    }
    // T264: a cell with nothing that mists within the window (1 km) and no
    // mood haze: no LowFog drawn.
    {
        preview.set_time_minutes(minutes_of("dusk"));
        int qx = -1;
        for (int y = 96; y < n - 96 && qx < 0; y += 61) {
            for (int x = 96; x < n - 96 && qx < 0; x += 61) {
                place(preview, head_at(preview, x, y));
                const terrain::MistWindow& w = preview.mist_window();
                bool any = false;
                for (const terrain::MistCell& m : w.cells) {
                    any = any || m.bog > 0 || m.evil > 0 || m.water > 0;
                }
                const terrain::MoodLook ml = preview.mood_look_now();
                if (!any && ml.low_fog == 0.0 && ml.sky_haze == 0.0) {
                    qx = x;
                    c.check(!preview.low_fog_visible() && preview.mist_near_value() == 0,
                            "T264 cell (" + godot::String::num_int64(x) + " " + godot::String::num_int64(y) + "), nothing that mists within 1 km: no LowFog drawn");
                }
            }
        }
        if (qx < 0) {
            TerrainChecker::info(godot::String("T264 no cell without bog, evil or still water within 1 km"));
        }
    }
    // T266: moving the head 40 cells rebuilds the window once; the shared
    // cells are equal before and after.
    {
        const int cx = std::clamp(n / 2, 80, n - 80);
        place(preview, head_at(preview, cx, cx));
        const terrain::MistWindow before = preview.mist_window();
        const int builds = preview.mist_builds();
        for (int k = 1; k <= 40; ++k) {
            preview.wind_update(head_at(preview, cx + k, cx), true);
        }
        const terrain::MistWindow& after = preview.mist_window();
        int shared = 0, differ = 0;
        for (int y = cx - 64; y < cx + 64; ++y) {
            for (int x = cx - 64; x < cx + 104; ++x) {
                const terrain::MistCell* a = before.at(x, y);
                const terrain::MistCell* b = after.at(x, y);
                if (a != nullptr && b != nullptr) {
                    ++shared;
                    differ += (a->bog != b->bog || a->evil != b->evil || a->water != b->water || a->fairy != b->fairy || a->floor != b->floor) ? 1 : 0;
                }
            }
        }
        c.check(preview.mist_builds() == builds + 1 && shared > 0 && differ == 0,
                "T266 40 cells: " + godot::String::num_int64(preview.mist_builds() - builds) + " window rebuild, " + godot::String::num_int64(shared) +
                    " shared cells, " + godot::String::num_int64(differ) + " differ");
    }
    preview.set_time_minutes(saved);
    place(preview, start);
}

}  // namespace unmapped
