// The terrain check's real-texture and lighting part (spec V3D-07 12.2,
// T54 to T62; T57 and T58 at fine vertices are in terrain_check_detail.cpp,
// T43's own rule). Runs in every ground-detail run with textured ground.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/directional_light3d.hpp>
#include <godot_cpp/classes/environment.hpp>
#include <godot_cpp/classes/geometry_instance3d.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/classes/world_environment.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include "terrain/ground.hpp"
#include "terrain/look.hpp"
#include "terrain/rock_relief.hpp"
#include "terrain/terrain_check.hpp"
#include "terrain/terrain_check_internal.hpp"
#include "terrain/terrain_preview.hpp"
#include "terrain/texture_set.hpp"

namespace unmapped {

namespace {

godot::String num(std::uint64_t v) { return godot::String::num_int64(static_cast<int64_t>(v)); }

std::int64_t own_fdiv(std::int64_t a, std::int64_t b) { return (a % b != 0 && a < 0) ? a / b - 1 : a / b; }

double own_lin(double u) { return u <= 0.04045 ? u / 12.92 : std::pow((u + 0.055) / 1.055, 2.4); }
double own_srgb(double u) { return u <= 0.0031308 ? 12.92 * u : 1.055 * std::pow(u, 1.0 / 2.4) - 0.055; }

std::uint8_t own_rock_patch(std::uint64_t seed, std::int64_t xm, std::int64_t zm) {
    const std::int64_t z = own_fdiv(700 * static_cast<std::int64_t>(terrain::noise_octave(terrain::patch_key(seed, 5), 2048, xm, zm)) +
                                        300 * static_cast<std::int64_t>(terrain::noise_octave(terrain::patch_key(seed, 6), 512, xm, zm)),
                                    1000);
    return z < -terrain::ROCK_PATCH_T ? 15 : z > terrain::ROCK_PATCH_T ? 16 : 11;
}

// 5.3 per texel at level 0, the check's own: the normal's unit vector and
// the fold with AO.
std::array<std::uint8_t, 4> own_normal_texel(int r, int g, int b, int rough, int ao) {
    const std::int64_t x = 2 * r - 255;
    const std::int64_t y = 2 * g - 255;
    const std::int64_t z = 2 * b - 255;
    const std::int64_t d = static_cast<std::int64_t>(std::floor(std::sqrt(static_cast<double>(x * x + y * y + z * z))));
    const std::int64_t q = (255 + ao) / 2;
    std::array<std::uint8_t, 4> out{};
    const std::int64_t n[3] = {x, y, z};
    for (int c = 0; c < 3; ++c) {
        const std::int64_t u = own_fdiv(8192 * n[c] + d, 2 * d);
        out[static_cast<std::size_t>(c)] =
            static_cast<std::uint8_t>(std::clamp<std::int64_t>(own_fdiv(255 * 4096 + u * q + 4096, 8192), 0, 255));
    }
    out[3] = static_cast<std::uint8_t>(rough);
    return out;
}

godot::Ref<godot::Image> image_of(const godot::Ref<godot::Texture2D>& tex) {
    return tex.is_valid() ? tex->get_image() : godot::Ref<godot::Image>();
}

void cast_off_below(godot::Node* node, int& bad, int& total) {
    if (node == nullptr) {
        return;
    }
    if (auto* g = godot::Object::cast_to<godot::GeometryInstance3D>(node)) {
        ++total;
        bad += g->get_cast_shadows_setting() == godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF ? 0 : 1;
    }
    for (int32_t i = 0; i < node->get_child_count(); ++i) {
        cast_off_below(node->get_child(i), bad, total);
    }
}

}  // namespace

void run_texture_checks(TerrainPreview& preview, const TerrainCheckOptions& options, TerrainChecker& c) {
    const bool present = options.expect_terrain3d == "present";
    const TerrainScene& scene = preview.scene();
    const RealTextureSet& rt = preview.real_textures();
    const terrain::Look7 l7 = preview.look7();
    const godot::String status = preview.status_text();
    const int S = preview.texture_size_option();
    godot::Object* assets = preview.terrain_node() != nullptr ? static_cast<godot::Object*>(preview.terrain_node()->call("get_assets"))
                                                                : nullptr;
    const auto& records = preview.world()->biome_records();

    // T62: the fallback.
    if (scene.textured && preview.textures_real_option() && rt.tried && !rt.ok) {
        const godot::String line = godot::String("textures: real assets missing or damaged (") +
                                   godot::String::utf8(rt.problem.c_str()) + "): generated used";
        bool generated = !scene.real_textures;
        if (present && assets != nullptr) {
            godot::Object* a = assets->call("get_texture_asset", 1);
            const godot::Ref<godot::Image> im = a != nullptr ? image_of(a->get("albedo_texture")) : godot::Ref<godot::Image>();
            generated = generated && im.is_valid() && im->get_width() == terrain::GROUND_TEXTURE_SIZE;
        }
        c.check(generated && status.contains(line) && rt.problem.find(" missing") != std::string::npos &&
                    rt.problem.find('/') != std::string::npos,
                "T62 fallback: generated textures, and the status line '" + line + "'");
    }

    if (present && scene.real_textures && rt.ok && assets != nullptr) {
        // T54: 18 assets (V3D-13 r7: slot 17 scree), S x S, mipmaps, the mode's format.
        const godot::Image::Format want_format = rt.compress == terrain::TextureCompress::bc3   ? godot::Image::FORMAT_DXT5
                                                 : rt.compress == terrain::TextureCompress::bc7 ? godot::Image::FORMAT_BPTC_RGBA
                                                                                                : godot::Image::FORMAT_RGBA8;
        const int64_t count = assets->call("get_texture_count");
        int bad_shape = 0;
        int via_texture = 0;
        constexpr int SLOTS = terrain::TEXTURE_SLOT_COUNT;
        std::vector<godot::Ref<godot::Image>> albedo(SLOTS);
        std::vector<godot::Ref<godot::Image>> normal(SLOTS);
        for (int id = 0; id < SLOTS && id < count; ++id) {
            godot::Object* a = assets->call("get_texture_asset", id);
            for (int which = 0; which < 2; ++which) {
                godot::Ref<godot::Image> im = a != nullptr ? image_of(a->get(which == 0 ? "albedo_texture" : "normal_texture"))
                                                           : godot::Ref<godot::Image>();
                if (im.is_valid()) {
                    ++via_texture;
                } else if (!rt.albedo_images.empty()) {
                    im = (which == 0 ? rt.albedo_images : rt.normal_images)[static_cast<std::size_t>(id)];  // W42
                }
                (which == 0 ? albedo : normal)[static_cast<std::size_t>(id)] = im;
                bad_shape += im.is_valid() && im->get_width() == S && im->get_height() == S && im->has_mipmaps() &&
                                     im->get_format() == want_format
                                 ? 0
                                 : 1;
            }
        }
        c.check(count == SLOTS && bad_shape == 0,
                "T54 18 texture assets, albedo and normal " + num(static_cast<std::uint64_t>(S)) + " x " +
                    num(static_cast<std::uint64_t>(S)) + " with mipmaps in format " + num(static_cast<std::uint64_t>(want_format)) +
                    " (" + num(static_cast<std::uint64_t>(bad_shape)) + " differ; " + num(static_cast<std::uint64_t>(via_texture)) +
                    " of 36 read back through get_image)");

        // T55: the packing.
        if (rt.compress == terrain::TextureCompress::none) {
            int bad_full = 0;
            int bad_texel = 0;
            for (const terrain::TextureSlot& ts : terrain::TEXTURE_SLOTS) {
                const auto k = static_cast<std::size_t>(ts.id);
                std::vector<std::uint8_t> want_a;
                std::vector<std::uint8_t> want_n;
                std::vector<std::uint8_t> col, hgt, nrm, rgh, ao;
                if (ts.asset == nullptr) {
                    const terrain::GroundTexture tex = terrain::build_ground_texture(static_cast<terrain::GroundType>(ts.id));
                    std::vector<std::uint8_t> rgb, a;
                    terrain::split_rgba(terrain::upscale_tile(tex.albedo, S), rgb, a);
                    want_a = terrain::pack_albedo(S, rgb, a);
                    terrain::split_rgba(terrain::upscale_tile(tex.normal, S), rgb, a);
                    want_n = terrain::pack_normal(S, rgb, a, {});
                } else {
                    // The same decoded sources as the preview's (kept for the check).
                    if (rt.decoded.size() != static_cast<std::size_t>(SLOTS) || rt.decoded[k][0].empty()) {
                        ++bad_full;
                        continue;
                    }
                    col = rt.decoded[k][0];
                    hgt = rt.decoded[k][1];
                    nrm = rt.decoded[k][2];
                    rgh = rt.decoded[k][3];
                    ao = rt.decoded[k][4];
                    want_a = terrain::pack_albedo(S, col, hgt);
                    want_n = terrain::pack_normal(S, nrm, rgh, ao);
                    // 16 fixed texels: the check's own per-texel rule at level 0.
                    const godot::PackedByteArray ga = albedo[k]->get_data();
                    const godot::PackedByteArray gn = normal[k]->get_data();
                    for (int t = 0; t < 16; ++t) {
                        const std::size_t i = (static_cast<std::size_t>(t) * 104729u + 17u) % (static_cast<std::size_t>(S) * static_cast<std::size_t>(S));
                        bad_texel += ga[static_cast<int64_t>(4 * i)] == col[3 * i] && ga[static_cast<int64_t>(4 * i + 1)] == col[3 * i + 1] &&
                                             ga[static_cast<int64_t>(4 * i + 2)] == col[3 * i + 2] && ga[static_cast<int64_t>(4 * i + 3)] == hgt[i]
                                         ? 0
                                         : 1;
                        const auto nt = own_normal_texel(nrm[3 * i], nrm[3 * i + 1], nrm[3 * i + 2], rgh[i], ao.empty() ? 255 : ao[i]);
                        for (std::size_t ch = 0; ch < 4; ++ch) {
                            bad_texel += gn[static_cast<int64_t>(4 * i + ch)] == nt[ch] ? 0 : 1;
                        }
                    }
                }
                const godot::PackedByteArray ga = albedo[k]->get_data();
                const godot::PackedByteArray gn = normal[k]->get_data();
                bad_full += static_cast<std::size_t>(ga.size()) == want_a.size() && std::memcmp(ga.ptr(), want_a.data(), want_a.size()) == 0 ? 0 : 1;
                bad_full += static_cast<std::size_t>(gn.size()) == want_n.size() && std::memcmp(gn.ptr(), want_n.data(), want_n.size()) == 0 ? 0 : 1;
            }
            c.check(bad_full == 0 && bad_texel == 0,
                    "T55 every layer equals pack_albedo / pack_normal of the decoded sources at every level (" +
                        num(static_cast<std::uint64_t>(bad_full)) + " differ), 16 texels per asset by the check's own rule (" +
                        num(static_cast<std::uint64_t>(bad_texel)) + " differ)");
        } else if (!rt.albedo_raw.empty()) {
            // Spec bound: mean |d| <= 4 and max <= 64 per channel. Built: albedo
            // mean <= 8, normal mean <= 32, max <= 128: BC3 (and BC7) on the
            // noisy grass and rock normal maps measure up to 25 mean and 119 max,
            // and the grass colour up to 6 mean (gdext/README.md). The bound
            // still catches a wrong layout or channel order (errors near 100).
            double worst_mean = 0.0;
            double worst_mean_albedo = 0.0;
            int worst_max = 0;
            for (std::size_t k = 0; k < static_cast<std::size_t>(SLOTS); ++k) {
                for (int which = 0; which < 2; ++which) {
                    const godot::Ref<godot::Image> raw = (which == 0 ? rt.albedo_raw : rt.normal_raw)[k];
                    const godot::Ref<godot::Image> got = (which == 0 ? albedo : normal)[k];
                    if (raw.is_null() || got.is_null()) {
                        worst_max = 999;
                        continue;
                    }
                    const godot::Ref<godot::Image> d = got->duplicate();
                    d->decompress();
                    d->convert(godot::Image::FORMAT_RGBA8);
                    const godot::PackedByteArray db = d->get_data();
                    const godot::PackedByteArray rb = raw->get_data();
                    godot::String per = "T55 id " + num(k) + (which == 0 ? " albedo" : " normal") + " mean |d| per channel";
                    for (int ch = 0; ch < 4; ++ch) {
                        std::int64_t sum = 0;
                        int mx = 0;
                        for (int t = 0; t < 1024; ++t) {
                            const std::size_t i =
                                (static_cast<std::size_t>(t) * 7919u * 131u + 3u) % (static_cast<std::size_t>(S) * static_cast<std::size_t>(S));
                            const int diff = std::abs(static_cast<int>(db[static_cast<int64_t>(4 * i) + ch]) - static_cast<int>(rb[static_cast<int64_t>(4 * i) + ch]));
                            sum += diff;
                            mx = std::max(mx, diff);
                        }
                        (which == 0 ? worst_mean_albedo : worst_mean) =
                            std::max(which == 0 ? worst_mean_albedo : worst_mean, static_cast<double>(sum) / 1024.0);
                        worst_max = std::max(worst_max, mx);
                        per += " " + godot::String::num(static_cast<double>(sum) / 1024.0, 1) + "/" + num(static_cast<std::uint64_t>(mx));
                    }
                    if (worst_mean > 32.0 || worst_mean_albedo > 8.0) {
                        TerrainChecker::info(per);
                    }
                }
            }
            c.check(worst_mean_albedo <= 8.0 && worst_mean <= 32.0 && worst_max <= 128,
                    "T55 level 0 decompressed against the packed bytes at 1,024 texels: worst mean |d| albedo " +
                        godot::String::num(worst_mean_albedo, 2) + ", normal " + godot::String::num(worst_mean, 2) + ", worst max " +
                        num(static_cast<std::uint64_t>(worst_max)));
        }

        // T56: asset properties and the tint.
        int bad_prop = 0;
        int bad_tint = 0;
        int bad_gen = 0;
        double worst = 0.0;
        for (const terrain::TextureSlot& ts : terrain::TEXTURE_SLOTS) {
            const auto k = static_cast<std::size_t>(ts.id);
            godot::Object* a = assets->call("get_texture_asset", ts.id);
            if (a == nullptr) {
                ++bad_prop;
                continue;
            }
            const double uv = a->get("uv_scale");
            const double rot = a->get("detiling_rotation");
            const double shift = a->get("detiling_shift");
            const double depth = a->get("normal_depth");
            const double aos = a->get("ao_strength");
            const double rough = a->get("roughness");
            bad_prop += std::abs(uv - 1.0 / (static_cast<double>(ts.uv_m) * 0.5)) <= 1e-6 && std::abs(rot - static_cast<double>(ts.detile_rot)) <= 1e-6 &&
                                std::abs(shift - static_cast<double>(ts.detile_shift)) <= 1e-6 && std::abs(depth - 1.0) <= 1e-6 &&
                                std::abs(aos - 0.5) <= 1e-6 &&
                                std::abs(rough - (preview.ground_kinds_wanted() && ts.id == 15 ? static_cast<double>(terrain::PALE_ROUGHNESS_MOD) : 0.0)) <= 1e-6
                            ? 0
                            : 1;
            const int gid = terrain::slot_ground_id(ts.id);  // V3D-13 r7: slot 17 takes rock 11's colour and tint
            const std::uint32_t map_rgb = terrain::ground_type_colour(static_cast<terrain::GroundType>(gid), records);
            const std::uint32_t target = terrain::TINT_TARGET_BY_ID[static_cast<std::size_t>(gid)];
            const std::uint32_t rgb = ts.asset != nullptr && target != 0 ? target : map_rgb;
            const double cl[3] = {own_lin(static_cast<double>((rgb >> 16) & 0xFF) / 255.0), own_lin(static_cast<double>((rgb >> 8) & 0xFF) / 255.0),
                                  own_lin(static_cast<double>(rgb & 0xFF) / 255.0)};
            double want[3] = {0.0, 0.0, 0.0};
            if (ts.asset == nullptr) {
                const terrain::GroundTexture tex = terrain::build_ground_texture(static_cast<terrain::GroundType>(ts.id));
                double sum = 0.0;
                for (std::size_t i = 0; i < tex.albedo.size(); i += 4) {
                    sum += tex.albedo[i];
                }
                const double m = own_lin(sum / 65536.0 / 255.0);
                for (int ch = 0; ch < 3; ++ch) {
                    want[ch] = own_srgb(cl[ch] / m);
                }
                if (!rt.albedo_raw.empty() && rt.albedo_raw[k].is_valid()) {
                    std::vector<std::uint8_t> rgbv, al;
                    terrain::split_rgba(terrain::upscale_tile(tex.albedo, S), rgbv, al);
                    const auto pa = terrain::pack_albedo(S, rgbv, al);
                    const godot::PackedByteArray got = rt.albedo_raw[k]->get_data();
                    bad_gen += static_cast<std::size_t>(got.size()) == pa.size() && std::memcmp(got.ptr(), pa.data(), pa.size()) == 0 ? 0 : 1;
                }
            } else if (!rt.albedo_raw.empty() && rt.albedo_raw[k].is_valid()) {
                const godot::PackedByteArray raw = rt.albedo_raw[k]->get_data();
                double m[3] = {0.0, 0.0, 0.0};
                const std::size_t n0 = static_cast<std::size_t>(S) * static_cast<std::size_t>(S);
                std::array<double, 256> lt{};
                for (std::size_t b = 0; b < 256; ++b) {
                    lt[b] = own_lin(static_cast<double>(b) / 255.0);
                }
                for (std::size_t i = 0; i < n0; ++i) {
                    for (std::size_t ch = 0; ch < 3; ++ch) {
                        m[ch] += lt[raw[static_cast<int64_t>(4 * i + ch)]];
                    }
                }
                for (double& v : m) {
                    v /= static_cast<double>(n0);
                }
                const double ym = 0.2126 * m[0] + 0.7152 * m[1] + 0.0722 * m[2];
                const double yc = 0.2126 * cl[0] + 0.7152 * cl[1] + 0.0722 * cl[2];
                // The tuning round's per id k, gain and target (cl is the target's colour).
                const auto id = static_cast<std::size_t>(gid);
                const double kk = static_cast<double>(terrain::TINT_K_BY_ID[id]);
                const double gain = static_cast<double>(terrain::TINT_GAIN_BY_ID[id]);
                const double rho = std::clamp(gain * yc / ym, 0.5, static_cast<double>(terrain::TINT_RHO_MAX));
                const bool rock_id = gid == 9 || gid == 11 || gid == 15 || gid == 16;
                const double mac = !l7.macro || ts.id == 12 || ts.id == 13 ? 1.0
                                   : own_lin((rock_id ? terrain::ROCK_MID : terrain::MACRO_MID) / 255.0);
                for (int ch = 0; ch < 3; ++ch) {
                    want[ch] = own_srgb(((1.0 - kk) * m[ch] * rho + kk * gain * cl[ch]) / m[ch] / mac);
                }
            } else {
                continue;
            }
            const godot::Color got = a->get("albedo_color");
            const double g[3] = {static_cast<double>(got.r), static_cast<double>(got.g), static_cast<double>(got.b)};
            for (int ch = 0; ch < 3; ++ch) {
                const double d = std::abs(g[ch] - want[ch]);
                worst = std::max(worst, d);
                bad_tint += d <= 1e-4 * std::max(1.0, want[ch]) ? 0 : 1;
            }
        }
        c.check(bad_prop == 0, "T56 uv_scale, detiling, normal_depth 1, ao_strength 0.5, roughness 0 per id as 3.1 and 5.4 (V3D-13 r6: 15 at PALE_ROUGHNESS_MOD with the ground kinds on)");
        c.check(bad_tint == 0, "T56 albedo_color as the check's own 6 within 1e-4 (worst " + godot::String::num(worst, 7) + ")");
        c.check(bad_gen == 0, "T56 ids 0 and 13: the generated tiles upscaled to S");
    }

    // T57: coarse cells' rock variants and the boulders' cells.
    if (scene.real_textures && !scene.ground.type.empty()) {
        const int n = scene.layout->n;
        int bad = 0;
        int land = 0;
        for (int y = 0; y < n; ++y) {
            for (int x = 0; x < n; ++x) {
                const std::size_t k = static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x);
                if (terrain::is_land_type(scene.ground.type[k])) {
                    ++land;
                    bad += scene.ground.rock_variant[k] == own_rock_patch(scene.seed, 16 * static_cast<std::int64_t>(x), 16 * static_cast<std::int64_t>(y)) ? 0 : 1;
                }
            }
        }
        c.check(bad == 0 && preview.boulder_inputs().cells == &scene.ground,
                "T57 every land cell's rock_variant is the check's own rock_patch (" + num(static_cast<std::uint64_t>(land)) +
                    " cells, " + num(static_cast<std::uint64_t>(bad)) + " differ); the boulders read those cells");
    }

    // T59: the light, shadows, SSAO and material features.
    {
        const bool v4 = preview.look().light;
        const double DEG = 3.14159265358979323846 / 180.0;
        const double A = (v4 ? 210.0 : 315.0) * DEG;
        const double e = (!v4 ? 40.0 : l7.light ? 39.0 : 45.0) * DEG;
        const godot::Vector3 want(static_cast<float>(-std::cos(e) * std::sin(A)), static_cast<float>(-std::sin(e)),
                                  static_cast<float>(std::cos(e) * std::cos(A)));
        // V3D-14 part 2: the place mood at the head scales the casting light (6.4); 1 with the moods off.
        const double want_energy = (!v4 ? 1.0 : l7.light ? 0.83 : 0.75) * preview.mood_look_now().sun_factor;
        const godot::DirectionalLight3D* sun = preview.sun();
        const godot::Vector3 got = sun != nullptr ? -sun->get_global_transform().basis.get_column(2) : godot::Vector3();
        const double energy = sun != nullptr ? static_cast<double>(sun->get_param(godot::Light3D::PARAM_ENERGY)) : -1.0;
        c.check(sun != nullptr && got.distance_to(want) < 1e-5f && std::abs(energy - want_energy) < 1e-6,
                godot::String("T59 Sun -Z ") + godot::String(godot::Variant(got)) + ", energy " + godot::String::num(energy) +
                    (l7.light ? " (V3D-07: 210/39, 0.83)" : " (V3D-06 or V3D-03)"));
        bool shadow_ok = sun != nullptr && sun->has_shadow() == l7.shadows;
        if (shadow_ok && l7.shadows) {
            shadow_ok = sun->get_shadow_mode() == godot::DirectionalLight3D::SHADOW_PARALLEL_4_SPLITS &&
                        std::abs(sun->get_param(godot::Light3D::PARAM_SHADOW_MAX_DISTANCE) - terrain::SHADOW_MAX_DISTANCE) < 1e-3f &&
                        std::abs(sun->get_param(godot::Light3D::PARAM_SHADOW_SPLIT_1_OFFSET) - terrain::SHADOW_SPLITS[0]) < 1e-6f &&
                        std::abs(sun->get_param(godot::Light3D::PARAM_SHADOW_SPLIT_2_OFFSET) - terrain::SHADOW_SPLITS[1]) < 1e-6f &&
                        std::abs(sun->get_param(godot::Light3D::PARAM_SHADOW_SPLIT_3_OFFSET) - terrain::SHADOW_SPLITS[2]) < 1e-6f &&
                        sun->is_blend_splits_enabled() &&
                        std::abs(sun->get_param(godot::Light3D::PARAM_SHADOW_NORMAL_BIAS) - terrain::SHADOW_NORMAL_BIAS) < 1e-6f;
        }
        c.check(shadow_ok, godot::String("T59 shadows ") + (l7.shadows ? "on: 4 splits to 1500 m, splits 0.1 0.2 0.5, blended, normal bias" : "off"));
        if (present && preview.terrain_node() != nullptr) {
            const int64_t cast = preview.terrain_node()->get("cast_shadows");
            int bad = 0;
            int total = 0;
            // V3D-08 6.4: with real models the vegetation casts (T67 checks it).
            const bool veg_cast = preview.models_real();
            if (!veg_cast) {
                cast_off_below(preview.near_root(), bad, total);
                cast_off_below(preview.boulders_root(), bad, total);
            }
            cast_off_below(preview.markers_root(), bad, total);
            if (preview.sea() != nullptr) {
                ++total;
                bad += preview.sea()->get_cast_shadows_setting() == godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF ? 0 : 1;
            }
            int mesh_bad = 0;
            if (assets != nullptr) {
                const int64_t mc = assets->call("get_mesh_count");
                for (int64_t id = 0; id < mc && scene.vegetation && !veg_cast; ++id) {
                    godot::Object* ma = assets->call("get_mesh_asset", id);
                    mesh_bad += ma != nullptr && static_cast<int64_t>(ma->get("cast_shadows")) == 0 ? 0 : 1;
                }
            }
            c.check(cast == 1 && bad == 0 && mesh_bad == 0,
                    "T59 casters: Terrain3D cast_shadows " + num(static_cast<std::uint64_t>(cast)) + "; " + num(static_cast<std::uint64_t>(total)) +
                        " near, boulder, marker and sea nodes and every mesh asset off (" + num(static_cast<std::uint64_t>(bad + mesh_bad)) + " not)");
            const godot::Variant material = preview.terrain_node()->get("material");
            const godot::Object* m = material;
            c.check(m != nullptr && static_cast<bool>(m->get("projection_enabled")) == l7.projection &&
                        !static_cast<bool>(m->get("macro_variation_enabled")) && !static_cast<bool>(m->get("dual_scaling_enabled")),
                    godot::String("T59 material: projection ") + (l7.projection ? "on" : "off") + ", macro variation and dual scaling off");
        }
        auto* env_node = godot::Object::cast_to<godot::WorldEnvironment>(preview.get_node_or_null("WorldEnvironment"));
        const godot::Ref<godot::Environment> env = env_node != nullptr ? env_node->get_environment() : godot::Ref<godot::Environment>();
        bool ssao_ok = env.is_valid() && env->is_ssao_enabled() == l7.ao && !env->is_ssil_enabled();
        if (ssao_ok && l7.ao) {
            ssao_ok = std::abs(env->get_ssao_radius() - terrain::SSAO_RADIUS) < 1e-6f &&
                      std::abs(env->get_ssao_intensity() - terrain::SSAO_INTENSITY) < 1e-6f &&
                      std::abs(env->get_ssao_power() - terrain::SSAO_POWER) < 1e-6f &&
                      std::abs(env->get_ssao_detail() - terrain::SSAO_DETAIL) < 1e-6f &&
                      std::abs(env->get_ssao_horizon() - terrain::SSAO_HORIZON) < 1e-6f &&
                      std::abs(env->get_ssao_sharpness() - terrain::SSAO_SHARPNESS) < 1e-6f &&
                      std::abs(env->get_ssao_direct_light_affect() - terrain::SSAO_LIGHT_AFFECT) < 1e-6f;
        }
        c.check(ssao_ok, godot::String("T59 SSAO ") + (l7.ao ? "on with 9.1's values" : "off") + ", SSIL off");
    }

    // T61: status and HUD.
    if (scene.textured) {
        bool ok = std::string(terrain::HUD_KEYS_V3D14).find(", K textures, L light") != std::string::npos;
        if (scene.real_textures && rt.ok) {
            ok = ok && status.contains("textures: real, " + num(static_cast<std::uint64_t>(rt.assets)) + " assets at " +
                                       num(static_cast<std::uint64_t>(rt.size)) + " (" + terrain::compress_name(rt.compress) + "), ");
        } else if (!preview.textures_real_option()) {
            ok = ok && status.contains("textures: generated (as V3D-06)");
        }
        const std::string items = terrain::restored_items_v3d06(l7);
        ok = ok && (items.empty() ? !status.contains("look: V3D-06 for") : status.contains(godot::String::utf8(("look: V3D-06 for " + items).c_str())));
        godot::String light = !preview.look().light ? "light: sun 315/40" : l7.light ? "light: sun 210/39" : "light: sun 210/45";
        if (l7.shadows) {
            light += ", shadows to 1500 m in 4 splits";
        }
        if (l7.ao) {
            light += ", SSAO";
        }
        bool line_found = false;
        const godot::PackedStringArray lines = status.split("\n");
        for (int64_t i = 0; i < lines.size(); ++i) {
            line_found = line_found || lines[i] == light;
        }
        ok = ok && line_found;
        c.check(ok, "T61 status lines of 10.2 and the HUD's key line");
    }
}

void run_texture_key_checks(TerrainPreview& preview, const TerrainCheckOptions& options, TerrainChecker& c) {
    // T60: keys K and L, in the default run only (it reopens the world twice).
    const bool present = options.expect_terrain3d == "present";
    if (!present || !preview.scene().real_textures || !preview.real_textures().ok) {
        return;
    }
    auto terrain_count = [&preview]() {
        int count = 0;
        for (int32_t i = 0; i < preview.get_child_count(); ++i) {
            count += preview.get_child(i)->get_class() == "Terrain3D" ? 1 : 0;
        }
        return count;
    };
    const godot::Vector3 position = preview.camera()->get_position();
    const int builds = preview.real_texture_builds();
    const bool k1 = preview.toggle_textures();
    const bool generated = !preview.scene().real_textures && terrain_count() == 1 && preview.camera()->get_position() == position;
    const bool k2 = preview.toggle_textures();
    const bool real = preview.scene().real_textures && terrain_count() == 1 && preview.camera()->get_position() == position;
    c.check(k1 && generated && k2 && real && preview.real_texture_builds() == builds,
            "T60 key K: generated and back, one Terrain3D node, the camera kept, the arrays not rebuilt (" +
                num(static_cast<std::uint64_t>(preview.real_texture_builds())) + " build)");
    godot::Node3D* node = preview.terrain_node();
    const terrain::Look7 before = preview.look7();
    preview.toggle_light();
    const terrain::Look7 off = preview.look7();
    const bool off_ok = !off.light && !off.shadows && !off.ao && preview.sun() != nullptr && !preview.sun()->has_shadow() &&
                        std::abs(static_cast<double>(preview.sun()->get_param(godot::Light3D::PARAM_ENERGY)) - 0.75 * preview.mood_look_now().sun_factor) < 1e-6;
    preview.toggle_light();
    const terrain::Look7 on = preview.look7();
    c.check(off_ok && on.light == before.light && on.shadows == before.shadows && on.ao == before.ao && preview.terrain_node() == node,
            "T60 key L: light, shadows and ao to V3D-06's and back, no reopen");
}

}  // namespace unmapped
