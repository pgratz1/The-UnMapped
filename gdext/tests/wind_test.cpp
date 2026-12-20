// V3D-14 part 3 (r11, section 7): wind and the low mist (wind.hpp). U312 the
// direction and strength, U400 the sway mirror, U401 the shaders' text, U402
// the mist's cell channels, U403 the time factors and place weight, U404 the
// noise texture, U405 the window, U406 options and status.

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "terrain/atmosphere.hpp"
#include "terrain/flat_walk.hpp"
#include "terrain/moods.hpp"
#include "terrain/species.hpp"
#include "terrain/terrain_data.hpp"
#include "terrain/vegetation.hpp"
#include "terrain/water.hpp"
#include "terrain/wind.hpp"

using namespace unmapped::terrain;

namespace {

std::size_t count_of(const std::string& text, const std::string& token) {
    std::size_t n = 0;
    for (std::size_t at = text.find(token); at != std::string::npos; at = text.find(token, at + token.size())) {
        ++n;
    }
    return n;
}

bool has_token(const std::string& text, const std::string& token) {
    for (std::size_t at = text.find(token); at != std::string::npos; at = text.find(token, at + 1)) {
        const bool l = at == 0 || !(std::isalnum(static_cast<unsigned char>(text[at - 1])) || text[at - 1] == '_');
        const std::size_t e = at + token.size();
        const bool r = e >= text.size() || !(std::isalnum(static_cast<unsigned char>(text[e])) || text[e] == '_');
        if (l && r) {
            return true;
        }
    }
    return false;
}

// A field of n x n cells with one biome id per cell (by key) and a corruption grid.
struct Field {
    std::vector<std::uint8_t> biome;
    std::vector<std::uint16_t> corruption;
    std::vector<std::uint16_t> region;
    MoodField f;
    explicit Field(int n) : biome(static_cast<std::size_t>(n * n), 0), corruption(static_cast<std::size_t>(n * n), 0), region(static_cast<std::size_t>(n * n), 1) {
        f.n = n;
        f.set_biome_key(1, "marsh");
        f.set_biome_key(2, "wet_woodland");
        f.set_biome_key(3, "temperate_forest");
        f.set_biome_key(4, "blighted_waste");
        f.biome = biome;
        f.corruption = corruption;
        f.region = region;
    }
    void refresh() {
        f.biome = biome;
        f.corruption = corruption;
        f.region = region;
    }
};

}  // namespace

TEST_CASE("U312 wind direction and strength") {
    // The eight D8 codes (0 east, clockwise in the map's view: 2 south, 6 north).
    const double r = std::sqrt(0.5);
    const std::array<std::array<double, 2>, 8> want = {{{1, 0}, {r, r}, {0, 1}, {-r, r}, {-1, 0}, {-r, -r}, {0, -1}, {r, -r}}};
    for (int c = 0; c < 8; ++c) {
        const WindDirection d = wind_direction(c);
        CHECK(!d.assumed);
        CHECK(d.code == c);
        CHECK(d.x == doctest::Approx(want[static_cast<std::size_t>(c)][0]).epsilon(1e-12));
        CHECK(d.z == doctest::Approx(want[static_cast<std::size_t>(c)][1]).epsilon(1e-12));
    }
    const WindDirection none = wind_direction(std::nullopt);
    CHECK(none.assumed);
    CHECK(none.code == 7);
    CHECK(std::string(wind_direction_name(7)) == "NE");
    CHECK(wind_direction(9).assumed);
    MoodValues w{};
    CHECK(wind_strength_pm(w, WIND_BASE_PM, std::nullopt) == 250);
    // One division truncating toward zero over the sum in mood order.
    w[mi(Mood::corrupt)] = 333;  // -105 -> -34.965
    w[mi(Mood::steppe)] = 1;     // +300 -> 0.3
    const std::int64_t sum = 333LL * -105 + 1LL * 300;
    CHECK(wind_strength_pm(w, 250, std::nullopt) == static_cast<int>(250 + sum / 1000));
    w = {};
    w[mi(Mood::steppe)] = 1000;
    w[mi(Mood::high)] = 1000;
    CHECK(wind_strength_pm(w, 900, std::nullopt) == 1000);  // clamped
    w = {};
    w[mi(Mood::canopy)] = 1000;
    w[mi(Mood::corrupt)] = 1000;
    CHECK(wind_strength_pm(w, 200, std::nullopt) == 0);
    CHECK(wind_strength_pm(w, 250, 700) == 700);
    // wind_base_pm moves it one for one.
    w = {};
    w[mi(Mood::moor)] = 500;
    for (int b = 100; b <= 400; b += 50) {
        CHECK(wind_strength_pm(w, b + 1, std::nullopt) - wind_strength_pm(w, b, std::nullopt) == 1);
    }
}

TEST_CASE("U400 sway mirror") {
    // Fade: 1 to R - 9, 0 from R, monotone.
    for (const double R : {30.0, 20.0, 5.0}) {
        CHECK(sway_fade(0.0, R) == 1.0);
        CHECK(sway_fade(std::max(R - 9.0, 0.0), R) == 1.0);
        CHECK(sway_fade(R, R) == 0.0);
        CHECK(sway_fade(R + 3.0, R) == 0.0);
        double last = 1.0;
        for (double d = 0.0; d <= R + 1.0; d += 0.05) {
            const double f = sway_fade(d, R);
            CHECK(f <= last + 1e-15);
            last = f;
        }
    }
    CHECK(sway_fade(0.0, 0.0) == 0.0);
    // R_imp from lod_switch: trees 150 m and shrubs 80 m at LOD 2's start,
    // times (1 - 0.2)(1 - 0.06); at the vr impostor scale 0.8 (the scale
    // the LOD 1 to 2 switch reads) 90.2 m and 48.1 m, flat 112.8 and 60.2.
    const double tree = impostor_reach_unit(0);
    const double shrub = impostor_reach_unit(5);
    CHECK(tree == doctest::Approx(112.8).epsilon(1e-4));
    CHECK(shrub == doctest::Approx(60.16).epsilon(1e-4));
    CHECK(tree * 0.8 == doctest::Approx(90.24).epsilon(1e-4));
    CHECK(shrub * 0.8 == doctest::Approx(48.128).epsilon(1e-4));
    CHECK(sway_reach(30.0, tree * 0.8) == 30.0);
    CHECK(sway_reach(60.0, shrub * 0.8) == doctest::Approx(48.128));
    CHECK(impostor_reach_unit(10) > 0.0);  // rocks have LOD 2 but never sway (class still)
    CHECK(model_sway_class(ROCK_KIND) == SwayClass::still);
    CHECK(model_sway_class(4) == SwayClass::still);
    CHECK(model_sway_class(STUMP_KIND) == SwayClass::still);
    CHECK(model_sway_class(DEAD_KIND) == SwayClass::dead);
    CHECK(cover_sway_class(5) == SwayClass::still);
    CHECK(cover_sway_class(3) == SwayClass::still);
    CHECK(cover_sway_class(4) == SwayClass::still);
    CHECK(cover_sway_class(10) == SwayClass::grass);
    CHECK(cover_sway_class(9) == SwayClass::herb);

    std::uint64_t k = 12345;
    const auto rnd = [&k]() {
        k = mix64(k + 0x9E3779B97F4A7C15ull);
        return static_cast<double>(k >> 11) / 9007199254740992.0;
    };
    SwayInput base;
    base.dir = {std::sqrt(0.5), -std::sqrt(0.5)};
    base.reach = 30.0;
    // Exactly 0 at s 0, D 0, h <= h0 and h = 0.
    for (const SwayClass c : {SwayClass::grass, SwayClass::tree, SwayClass::shrub, SwayClass::dead}) {
        SwayInput in = base;
        in.look = sway_look(c, true);
        in.model = c != SwayClass::grass;
        in.height = 10.0;
        in.h_world = 10.0;
        in.local_y = 9.0;
        in.t = 3.3;
        in.p = {5.0, 9.0, 2.0};
        in.strength = 0.0;
        CHECK(sway_offset(in) == std::array<double, 3>{0.0, 0.0, 0.0});
        in.strength = 1.0;
        in.reach = 0.0;
        CHECK(sway_offset(in) == std::array<double, 3>{0.0, 0.0, 0.0});
        in.reach = 30.0;
        in.local_y = in.look.h0 * in.height;
        if (in.look.flutter == 0.0) {
            CHECK(sway_offset(in) == std::array<double, 3>{0.0, 0.0, 0.0});
        } else {
            const std::array<double, 3> d = sway_offset(in);
            CHECK(d[0] == 0.0);
            CHECK(d[2] == 0.0);  // the bough part; only the leaves' flutter moves there
        }
        in.local_y = -1.0;  // below the origin: h 0
        CHECK(sway_offset(in) == std::array<double, 3>{0.0, 0.0, 0.0});
        in.shadow = true;
        in.shadows_sway = false;
        in.local_y = 9.0;
        CHECK(sway_offset(in) == std::array<double, 3>{0.0, 0.0, 0.0});
    }
    // Bound |d| <= 1.05 s A + s flutter over 10,000 keyed samples.
    double worst = 0.0;
    for (int i = 0; i < 10000; ++i) {
        const SwayClass c = static_cast<SwayClass>(1 + static_cast<int>(rnd() * 5.0) % 5);
        SwayInput in = base;
        in.look = sway_look(c, rnd() < 0.5);
        in.model = c == SwayClass::tree || c == SwayClass::shrub || c == SwayClass::dead;
        in.height = 1.0 + 20.0 * rnd();
        in.h_world = in.height * (0.5 + rnd());
        in.local_y = in.height * (1.2 * rnd() - 0.1);
        in.u = rnd();
        in.t = 3600.0 * rnd();
        in.p = {16000.0 * (rnd() - 0.5), 300.0 * rnd(), 16000.0 * (rnd() - 0.5)};
        in.o = {in.p[0] + rnd() - 0.5, in.p[1] - 1.0, in.p[2] + rnd() - 0.5};
        in.head = {in.o[0] + 40.0 * (rnd() - 0.5), in.o[1] + 1.7, in.o[2] + 40.0 * (rnd() - 0.5)};
        in.strength = rnd();
        const std::array<double, 3> d = sway_offset(in);
        const double a = in.model ? in.look.amp * in.h_world : in.look.amp;
        const double bound = 1.05 * in.strength * a + in.strength * in.look.flutter;
        const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        worst = std::max(worst, len / std::max(bound, 1e-12));
        CHECK(len <= bound + 1e-12);
    }
    CHECK(worst > 0.5);
    // Gusts travel downwind at 4.07 m/s: g(x + 4.07 dt, t + dt) = g(x, t).
    for (double t = 0.0; t < 50.0; t += 3.7) {
        for (double x = -1000.0; x < 1000.0; x += 137.0) {
            CHECK(sway_gust(x + 37.0 * 0.11 * 2.5, t + 2.5) == doctest::Approx(sway_gust(x, t)).epsilon(1e-9));
        }
    }
    CHECK(37.0 * 0.11 == doctest::Approx(4.07));
    // The same offset for two meshes sharing O, H and P (LOD 0 and LOD 1 at the swap).
    SwayInput a = base;
    a.look = sway_look(SwayClass::tree, false);
    a.model = true;
    a.height = 18.0;
    a.h_world = 18.0;
    a.local_y = 12.0;
    a.p = {100.0, 40.0, 80.0};
    a.o = {100.5, 30.0, 80.2};
    a.head = {90.0, 31.7, 85.0};
    a.strength = 0.6;
    a.t = 12.3;
    a.u = 0.37;
    SwayInput b = a;
    CHECK(sway_offset(a) == sway_offset(b));
}

TEST_CASE("U401 sway and mist shader text") {
    for (const SwayTarget t : {SwayTarget::cover, SwayTarget::leaf, SwayTarget::bark}) {
        const std::string block = sway_glsl_block(t);
        const std::string decl = sway_glsl_declarations(t);
        CHECK(count_of(block, "sws * sa * sg * sfade * sh * sh") == 1);
        CHECK(block.find("unmapped_camera") != std::string::npos);
        CHECK(block.find("PROJECTION_MATRIX[3][3]") != std::string::npos);
        CHECK(block.find("unmapped_wind_dir") != std::string::npos);
        CHECK(block.find("unmapped_wind_strength") != std::string::npos);
        CHECK(block.find("unmapped_wind_radius") != std::string::npos);
        CHECK(block.find("unmapped_wind_shadows") != std::string::npos);
        CHECK(block.find("unmapped_wind_time") != std::string::npos);
        for (const char* banned : {"TIME", "CAMERA_POSITION_WORLD", "VIEW_INDEX", "EYE_OFFSET"}) {
            CHECK(!has_token(block, banned));
            CHECK(!has_token(decl, banned));
        }
        for (const char* u : {"sway_amp", "sway_h0", "sway_freq", "sway_height", "sway_reach"}) {
            CHECK(decl.find(std::string("uniform float ") + u) != std::string::npos);
        }
        CHECK((decl.find("leaf_flutter") != std::string::npos) == (t == SwayTarget::leaf));
        CHECK((block.find("leaf_flutter") != std::string::npos) == (t == SwayTarget::leaf));
    }
    // 7.2's per-kind uniforms.
    CHECK(sway_look(SwayClass::grass, false).amp == 0.28);
    CHECK(sway_look(SwayClass::herb, false).amp == 0.16);
    CHECK(sway_look(SwayClass::grass, false).freq == 0.78);
    CHECK(sway_look(SwayClass::tree, true).amp == 0.015);
    CHECK(sway_look(SwayClass::tree, true).h0 == 0.25);
    CHECK(sway_look(SwayClass::tree, true).freq == 0.35);
    CHECK(sway_look(SwayClass::tree, true).flutter == 0.16);
    CHECK(sway_look(SwayClass::tree, false).flutter == 0.0);
    CHECK(sway_look(SwayClass::shrub, true).amp == 0.04);
    CHECK(sway_look(SwayClass::shrub, true).freq == 0.6);
    CHECK(sway_look(SwayClass::shrub, true).flutter == 0.10);
    CHECK(sway_look(SwayClass::dead, false).amp == 0.006);
    CHECK(sway_look(SwayClass::dead, false).h0 == 0.25);
    CHECK(sway_look(SwayClass::still, true).amp == 0.0);
    // The mist march: in the pass only when built, no TIME, and without it
    // the pass is part 2's text exactly.
    const std::string with = low_fog_mist_shader_code(true);
    const std::string without = low_fog_mist_shader_code(false);
    CHECK(without == std::string(low_fog_shader_code()));
    CHECK(count_of(with, "float mist_tau(") == 1);
    CHECK(with.find("mist_tau(eye, dir, dist)") != std::string::npos);
    CHECK(!has_token(with, "TIME"));
    CHECK(!has_token(with, "VIEW_INDEX"));
    CHECK(with.find("ALBEDO = col;") != std::string::npos);
    CHECK(without.find("mist_") == std::string::npos);
}

TEST_CASE("U402 mist cell channels") {
    CHECK(mist_bog(1000, false) == 1000);
    CHECK(mist_bog(700, false) == 700);
    CHECK(mist_bog(1000, true) == 0);
    CHECK(mist_evil(250, false) == 0);
    CHECK(mist_evil(500, false) == 500);
    CHECK(mist_evil(750, false) == 1000);
    CHECK(mist_evil(1000, false) == 1000);
    CHECK(mist_evil(100, false) == 0);
    CHECK(mist_evil(750, true) == 0);
    for (int n = 0; n <= 9; ++n) {
        CHECK(mist_water(n) == 1000 * n / 9);
    }
    CHECK(mist_water(4) == 444);
    // From a hand field: marsh 1000, wet woodland 700, forest 0; corruption
    // 250, 500, 750; blighted waste 600 -> 700.
    Field fl(8);
    fl.biome[0] = 1;
    fl.biome[1] = 2;
    fl.biome[2] = 3;
    fl.biome[3] = 4;
    fl.corruption[8] = 250;
    fl.corruption[9] = 500;
    fl.corruption[10] = 750;
    fl.refresh();
    MistSourceData src;
    src.field = &fl.f;
    const MistWindow w = build_mist_window(src, 4, 4);
    REQUIRE(w.at(0, 0) != nullptr);
    CHECK(w.at(0, 0)->bog == 1000);
    CHECK(w.at(1, 0)->bog == 700);
    CHECK(w.at(2, 0)->bog == 0);
    CHECK(w.at(3, 0)->evil == 700);
    CHECK(w.at(0, 1)->evil == 0);
    CHECK(w.at(1, 1)->evil == 500);
    CHECK(w.at(2, 1)->evil == 1000);
    CHECK(w.at(8, 0) == nullptr);  // outside the map
    // Masks: the mist mood, the corrupt mood; key X empties the grid.
    src.moods_off = 1u << mi(Mood::mist);
    const MistWindow wm = build_mist_window(src, 4, 4);
    CHECK(wm.at(0, 0)->bog == 0);
    CHECK(wm.at(2, 1)->evil == 1000);
    src.moods_off = 1u << mi(Mood::corrupt);
    const MistWindow wc = build_mist_window(src, 4, 4);
    CHECK(wc.at(0, 0)->bog == 1000);
    CHECK(wc.at(2, 1)->evil == 0);
    CHECK(wc.at(3, 0)->evil == 0);
    fl.f.corruption = {};
    src.moods_off = 0;
    const MistWindow wx = build_mist_window(src, 4, 4);
    CHECK(wx.at(2, 1)->evil == 0);
    CHECK(wx.at(3, 0)->evil == 700);  // blighted waste is a biome, not the grid
}

TEST_CASE("U403 mist time factors and place weight") {
    CHECK(mist_time(-1200).water == 0);
    CHECK(mist_time(-900).water == 500);
    CHECK(mist_time(-600).water == 1000);
    CHECK(mist_time(0).water == 1000);
    CHECK(mist_time(600).water == 1000);
    CHECK(mist_time(1000).water == 500);
    CHECK(mist_time(1400).water == 0);
    CHECK(mist_time(600).bog == 1000);
    CHECK(mist_time(1000).bog == 800);
    CHECK(mist_time(1400).bog == 600);
    CHECK(mist_time(5000).bog == 600);
    CHECK(mist_time(-5000).bog == 1000);
    CHECK(mist_time(-5000).evil == 1000);
    CHECK(mist_time(5000).evil == 1000);
    CHECK(mist_time(1399).bog == 601);  // 1000 - 400 x 799 / 800 truncated toward zero
    // The seven presets (7.5's table).
    for (const TimePreset& p : TIME_PRESETS) {
        const MistTime f = mist_time(elevation_cd(sun_angles_shown(p.minutes).elevation_deg));
        const std::string name = p.name;
        INFO(name << " at " << sun_angles_shown(p.minutes).elevation_deg);
        CHECK(f.evil == 1000);
        if (name == "dawn" || name == "dusk" || name == "twilight") {
            CHECK(f.bog == 1000);
            CHECK(f.water == 1000);
        } else if (name == "night") {
            CHECK(f.bog == 1000);
            CHECK(f.water == 0);
        } else {
            CHECK(f.bog == 600);
            CHECK(f.water == 0);
        }
    }
    // Place weight with fairy 0, 500, 1000 and mist_weather_pm 0, 500, 1000.
    MistCell c;
    c.bog = 1000;
    c.evil = 300;
    c.water = 900;
    const MistTime dusk{1000, 1000, 1000};
    CHECK(mist_weight(c, dusk, 1000).m == 1000);
    CHECK(mist_weight(c, dusk, 1000).source == MistSource::bog);
    CHECK(mist_weight(c, dusk, 500).m == 500);
    CHECK(mist_weight(c, dusk, 0).m == 0);
    CHECK(mist_weight(c, dusk, 0).source == MistSource::none);
    c.fairy = 500;
    CHECK(mist_weight(c, dusk, 1000).m == 500);
    CHECK(mist_weight(c, dusk, 500).m == 250);
    c.fairy = 1000;
    CHECK(mist_weight(c, dusk, 1000).m == 0);
    c.fairy = 0;
    const MistTime noon{600, 1000, 0};
    CHECK(mist_weight(c, noon, 1000).m == 600);
    c.evil = 700;
    CHECK(mist_weight(c, noon, 1000).m == 700);
    CHECK(mist_weight(c, noon, 1000).source == MistSource::evil);
    c = MistCell{};
    c.water = 777;
    CHECK(mist_weight(c, dusk, 1000).source == MistSource::water);
    CHECK(mist_weight(c, noon, 1000).m == 0);
    // The head's value: exact at cell centres, at most 1000 x 0.25 / 16 + 1
    // per 0.25 m.
    Field fl(32);
    for (int y = 0; y < 32; ++y) {
        for (int x = 0; x < 32; ++x) {
            fl.biome[static_cast<std::size_t>(y * 32 + x)] = x < 12 ? 1 : x < 14 ? 2 : 0;
        }
    }
    fl.refresh();
    MistSourceData src;
    src.field = &fl.f;
    const MistWindow w = build_mist_window(src, 16, 16);
    const auto centre = [](int i) { return 16000LL * i - 8000LL * 32; };
    for (int x = 1; x < 30; ++x) {
        const MistWeight h = mist_head(w, centre(x), centre(10), dusk, 1000);
        CHECK(h.m == mist_weight(*w.at(x, 10), dusk, 1000).m);
    }
    int last = mist_head(w, centre(5), centre(10), dusk, 1000).m;
    int worst = 0;
    for (std::int64_t xm = centre(5); xm <= centre(20); xm += 250) {
        const int v = mist_head(w, xm, centre(10) + 3000, dusk, 1000).m;
        worst = std::max(worst, std::abs(v - last));
        last = v;
    }
    CHECK(worst > 0);
    CHECK(worst <= 1000 * 250 / 16000 + 1);
    CHECK(mist_near(w, 16, 10, dusk, 1000) == 700);  // wet woodland 3 cells west
    CHECK(mist_near(w, 17, 10, dusk, 1000) == 0);
}

TEST_CASE("U404 the mist noise texture") {
    const std::vector<std::uint8_t> a = mist_noise_bytes();
    const std::vector<std::uint8_t> b = mist_noise_bytes();
    REQUIRE(a.size() == 8192);
    CHECK(a == b);
    // Texel (x, y): the top byte and the next of mix64(KEY ^ (y << 32 | x)).
    for (const auto& xy : std::vector<std::array<std::uint64_t, 2>>{{0, 0}, {63, 0}, {5, 17}, {63, 63}}) {
        const std::uint64_t h = mix64(MIST_NOISE_KEY ^ (xy[1] << 32 | xy[0]));
        const std::size_t i = static_cast<std::size_t>(xy[1] * 64 + xy[0]) * 2;
        CHECK(a[i] == static_cast<std::uint8_t>(h >> 56));
        CHECK(a[i + 1] == static_cast<std::uint8_t>(h >> 48));
    }
    std::uint64_t fnv = 0xcbf29ce484222325ull;
    for (const std::uint8_t v : a) {
        fnv = (fnv ^ v) * 0x100000001b3ull;
    }
    MESSAGE("mist noise FNV-1a: " << fnv);
    CHECK(fnv == 8546360685680961165ull);  // pinned (r11)
    CHECK(MIST_NOISE_KEY == 0x6D69737477697370ull);
    // It wraps at 64: the shader samples it with repeat.
    CHECK(MIST_NOISE_SIZE == 64);
}

TEST_CASE("U405 mist window") {
    Field fl(300);
    for (std::size_t i = 0; i < fl.biome.size(); ++i) {
        fl.biome[i] = static_cast<std::uint8_t>((i * 7 / 13) % 3);
    }
    fl.refresh();
    MistSourceData src;
    src.field = &fl.f;
    const MistWindow w = build_mist_window(src, 100, 100);
    CHECK(!mist_window_stale(w, 100, 100));
    CHECK(!mist_window_stale(w, 132, 68));
    CHECK(mist_window_stale(w, 133, 100));
    CHECK(mist_window_stale(w, 100, 67));
    CHECK(mist_window_stale(MistWindow{}, 0, 0));
    // Shared cells are equal across a rebuild.
    const MistWindow w2 = build_mist_window(src, 140, 90);
    int shared = 0;
    for (int y = 0; y < 300; ++y) {
        for (int x = 0; x < 300; ++x) {
            const MistCell* a = w.at(x, y);
            const MistCell* b = w2.at(x, y);
            if (a != nullptr && b != nullptr) {
                ++shared;
                CHECK(a->bog == b->bog);
                CHECK(a->evil == b->evil);
                CHECK(a->water == b->water);
                CHECK(a->floor == b->floor);
            }
        }
    }
    CHECK(shared == (128 - 40) * (128 - 10));
    // Outside the map: 0.
    const MistWindow e = build_mist_window(src, 2, 2);
    CHECK(e.at(-1, 0) == nullptr);
    CHECK(e.cells[0].bog == 0);
    const std::vector<float> tex = mist_texels(e, 0.0);
    CHECK(tex.size() == 128u * 128u * 4u);
    CHECK(tex[0] == 0.0f);
}

TEST_CASE("U406 wind and mist options, keys and status") {
    CHECK(parse_wind_strength("auto") == std::optional<std::optional<int>>(std::optional<int>{}));
    CHECK(parse_wind_strength("0") == std::optional<std::optional<int>>(std::optional<int>{0}));
    CHECK(parse_wind_strength("1000") == std::optional<std::optional<int>>(std::optional<int>{1000}));
    CHECK(!parse_wind_strength("1001"));
    CHECK(!parse_wind_strength("-1"));
    CHECK(!parse_wind_strength("x"));
    CHECK(!parse_wind_strength(""));
    CHECK(parse_wind_radius("0") == 0);
    CHECK(parse_wind_radius("60") == 60);
    CHECK(!parse_wind_radius("61"));
    CHECK(!parse_wind_radius("200"));
    CHECK(std::string(WIND_STRENGTH_REFUSAL) == ": auto or 0 to 1000");
    CHECK(std::string(WIND_RADIUS_REFUSAL) == ": 0 to 60");
    // --look-v3d13 with mist.
    const std::optional<LookV3d13> l = parse_look_v3d13("wind,mist");
    REQUIRE(l);
    CHECK(l->wind);
    CHECK(l->mist);
    CHECK(!l->sky);
    CHECK(parse_look_v3d13("all")->mist);
    CHECK(std::string(LOOK_V3D13_REFUSAL) == ": all, or a comma list of sky, time, moods, wind, mist, weather");
    // Status (10.4).
    WindStatus ws;
    ws.strength_pm = 359;
    CHECK(wind_status_text(ws) == "wind 0.35 toward NE to 30 m");
    ws.shadows = false;
    CHECK(wind_status_text(ws) == "wind 0.35 toward NE to 30 m, shadows still");
    ws.on = false;
    CHECK(wind_status_text(ws) == "wind off");
    ws.as_v3d13 = true;
    CHECK(wind_status_text(ws) == "wind as V3D-13");
    MistStatus ms;
    CHECK(mist_status_text(ms) == "mist none");
    ms.head = {809, MistSource::bog};
    CHECK(mist_status_text(ms) == "mist 0.80 (bog)");
    ms.head = {1000, MistSource::water};
    CHECK(mist_status_text(ms) == "mist 1.00 (water)");
    ms.head = {250, MistSource::evil};
    CHECK(mist_status_text(ms) == "mist 0.25 (evil)");
    ms.on = false;
    CHECK(mist_status_text(ms) == "mist off");
    // The status line carries them after the time.
    AtmosphereStatus as;
    as.wind_mist = "wind 0.25 toward NE to 30 m, mist none";
    CHECK(atmosphere_status_line(as).find("), wind 0.25 toward NE to 30 m, mist none; fog depth") != std::string::npos);
    // Alt+Z and Alt+N; bare letters give the hint (bare N stays the marker jump in the preview).
    CHECK(std::string(alt_key_name('Z')) == "wind");
    CHECK(std::string(alt_key_name('N')) == "mist");
    CHECK(alt_hint('Z') == "view keys need Alt: Alt+Z wind");
    CHECK(std::string(HUD_ALT_KEYS).find(", Z wind, N mist") != std::string::npos);
}

TEST_CASE("U450 r14 (7.10) sway kinds: stiff conifers bend as one, less and slower than a birch") {
    // The table of 7.10.
    const std::vector<std::pair<int, SwayKind>> table = {
        {0, SwayKind::broadleaf},         {1, SwayKind::dangly_broadleaf}, {2, SwayKind::stiff_conifer}, {3, SwayKind::stiff_conifer},
        {4, SwayKind::stiff_conifer},     {5, SwayKind::broadleaf},        {6, SwayKind::stiff_conifer}, {7, SwayKind::broadleaf},
        {8, SwayKind::still},             {9, SwayKind::still},            {10, SwayKind::still},        {11, SwayKind::still},
        {12, SwayKind::still},            {13, SwayKind::stiff_conifer},   {14, SwayKind::stiff_conifer}, {15, SwayKind::broadleaf},
        {16, SwayKind::broadleaf},        {17, SwayKind::dangly_broadleaf}, {18, SwayKind::stiff_conifer}, {19, SwayKind::dead},
        {20, SwayKind::dead},             {21, SwayKind::dead},            {22, SwayKind::still},        {23, SwayKind::broadleaf},
        {24, SwayKind::dead},             {25, SwayKind::dead},            {26, SwayKind::dead},         {27, SwayKind::dead},
        {28, SwayKind::dead},
    };
    REQUIRE(table.size() == static_cast<std::size_t>(SPECIES_SLOTS));
    for (const auto& [slot, k] : table) {
        CHECK_MESSAGE(slot_sway_kind(slot) == k, "slot ", slot);
    }
    CHECK(slot_sway_kind(-1) == SwayKind::still);
    CHECK(slot_sway_kind(SPECIES_SLOTS) == SwayKind::still);
    CHECK(slot_sway_class(18) == SwayClass::conifer);
    CHECK(slot_sway_class(14) == SwayClass::conifer_shrub);
    CHECK(slot_sway_class(17) == SwayClass::tree);
    CHECK(slot_sway_class(5) == SwayClass::shrub);
    CHECK(slot_sway_class(26) == SwayClass::dead);
    CHECK(slot_sway_class(22) == SwayClass::still);
    CHECK(std::string(sway_kind_name(SwayKind::stiff_conifer)) == "stiff conifer");
    // Broadleaves and dead trees keep r13's values; conifers: no flutter, rigid, from the foot.
    CHECK(sway_look(slot_sway_class(17), true).amp == sway_look(SwayClass::tree, true).amp);
    for (const SwayClass c : {SwayClass::conifer, SwayClass::conifer_shrub}) {
        const SwayLook l = sway_look(c, true);
        CHECK(l.flutter == 0.0);
        CHECK(l.rigid == 1.0);
        CHECK(l.h0 == 0.0);
        CHECK(l.amp > 0.0);
    }
    CHECK(sway_look(SwayClass::tree, true).rigid == 0.0);
    CHECK(sway_look(SwayClass::conifer, true).freq < sway_look(SwayClass::tree, true).freq);
    CHECK(sway_look(SwayClass::conifer_shrub, true).freq < sway_look(SwayClass::shrub, true).freq);
    // A conifer moves as one: two points at one height and different places
    // in the crown take the same offset; it grows with the square of the height.
    SwayInput a;
    a.dir = {std::sqrt(0.5), -std::sqrt(0.5)};
    a.reach = 30.0;
    a.look = sway_look(SwayClass::conifer, true);
    a.model = true;
    a.height = 10.0;
    a.h_world = 10.0;
    a.o = {100.0, 30.0, 80.0};
    a.head = {95.0, 31.7, 85.0};
    a.strength = 0.25;
    a.u = 0.3;
    for (double t = 0.0; t < 20.0; t += 0.37) {
        a.t = t;
        a.local_y = 8.0;
        a.p = {98.5, 38.0, 81.0};
        SwayInput b = a;
        b.p = {101.7, 38.0, 78.6};
        CHECK(sway_offset(a) == sway_offset(b));
        const std::array<double, 3> top = sway_offset(a);
        SwayInput half = a;
        half.local_y = 4.0;
        const std::array<double, 3> mid = sway_offset(half);
        CHECK(mid[0] == doctest::Approx(top[0] / 4.0));
        CHECK(mid[2] == doctest::Approx(top[2] / 4.0));
        CHECK(top[1] == 0.0);
        SwayInput foot = a;
        foot.local_y = 0.0;
        CHECK(sway_offset(foot) == std::array<double, 3>{0.0, 0.0, 0.0});
    }
    // At equal height and strength the conifer's top travels less than a
    // birch's along the wind (largest over a minute at a gust peak's place).
    auto travel = [](SwayClass c) {
        SwayInput in;
        in.dir = {1.0, 0.0};
        in.reach = 30.0;
        in.look = sway_look(c, false);
        in.model = true;
        in.height = 10.0;
        in.h_world = 10.0;
        in.local_y = 10.0;
        in.strength = 0.25;
        double lo = 1e9, hi = -1e9;
        for (double t = 0.0; t < 60.0; t += 0.01) {
            in.t = t;
            const double x = sway_offset(in)[0];
            lo = std::min(lo, x);
            hi = std::max(hi, x);
        }
        return hi - lo;
    };
    const double conifer = travel(SwayClass::conifer);
    const double birch = travel(SwayClass::tree);
    MESSAGE("10 m top travel at s 0.25: conifer ", conifer, " m, birch ", birch, " m");
    CHECK(conifer < 0.75 * birch);
    CHECK(conifer > 0.01);
    // The shader takes the phase at the origin for models only.
    CHECK(sway_glsl_declarations(SwayTarget::leaf).find("uniform float sway_rigid") != std::string::npos);
    CHECK(sway_glsl_declarations(SwayTarget::bark).find("uniform float sway_rigid") != std::string::npos);
    CHECK(sway_glsl_declarations(SwayTarget::cover).find("sway_rigid") == std::string::npos);
    CHECK(sway_glsl_block(SwayTarget::bark).find("mix(sp.xz, so.xz, sway_rigid)") != std::string::npos);
    CHECK(sway_glsl_block(SwayTarget::cover).find("float sx = dot(sp.xz, unmapped_wind_dir)") != std::string::npos);
}
