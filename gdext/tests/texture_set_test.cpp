// Spec V3D-07 12.1, U70 to U79: the real ground textures (texture_set.hpp)
// and the options and constants of the lighting pass (look.hpp). U70 and
// U71 read the committed set under game/assets/terrain/ and write nothing.

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "terrain/detail.hpp"
#include "terrain/ground.hpp"
#include "terrain/look.hpp"
#include "terrain/texture_set.hpp"
#include "worldgen/core/sha256.hpp"

using namespace unmapped::terrain;

namespace {

std::filesystem::path assets_root() { return std::filesystem::path(UNMAPPED_SOURCE_DIR) / "game" / "assets" / "terrain"; }

std::vector<std::uint8_t> read_all(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::string read_text(const std::filesystem::path& p) {
    const auto bytes = read_all(p);
    return {bytes.begin(), bytes.end()};
}

std::uint32_t lcg(std::uint32_t& s) {
    s = s * 1664525u + 1013904223u;
    return s >> 8;
}

std::int64_t own_fdiv(std::int64_t a, std::int64_t b) { return (a % b != 0 && a < 0) ? a / b - 1 : a / b; }

std::int64_t own_isqrt(std::int64_t v) {
    std::int64_t lo = 0;
    std::int64_t hi = 3037000499;  // floor(sqrt(2^63 - 1))
    while (lo < hi) {
        const std::int64_t mid = lo + (hi - lo + 1) / 2;
        if (mid <= v / mid) {
            lo = mid;
        } else {
            hi = mid - 1;
        }
    }
    return lo;
}

// The test's own copy of 5.3.
std::array<std::int64_t, 3> own_unit(std::int64_t x, std::int64_t y, std::int64_t z) {
    const std::int64_t d = own_isqrt(x * x + y * y + z * z);
    if (d == 0) {
        return {0, 0, 4096};
    }
    return {own_fdiv(8192 * x + d, 2 * d), own_fdiv(8192 * y + d, 2 * d), own_fdiv(8192 * z + d, 2 * d)};
}

std::uint8_t own_fold(std::int64_t c, int ao) {
    const std::int64_t q = (255 + ao) / 2;
    return static_cast<std::uint8_t>(std::clamp<std::int64_t>(own_fdiv(255 * 4096 + c * q + 4096, 8192), 0, 255));
}

std::vector<std::uint8_t> own_pack_normal(int S, const std::vector<std::uint8_t>& nrm, const std::vector<std::uint8_t>& rough,
                                          const std::vector<std::uint8_t>& ao) {
    std::vector<std::uint8_t> out;
    std::vector<std::array<std::int64_t, 3>> u(static_cast<std::size_t>(S * S));
    std::vector<int> a(static_cast<std::size_t>(S * S));
    std::vector<int> r(static_cast<std::size_t>(S * S));
    for (std::size_t i = 0; i < u.size(); ++i) {
        u[i] = own_unit(2 * nrm[3 * i] - 255, 2 * nrm[3 * i + 1] - 255, 2 * nrm[3 * i + 2] - 255);
        a[i] = ao.empty() ? 255 : ao[i];
        r[i] = rough[i];
    }
    int s = S;
    while (true) {
        for (std::size_t i = 0; i < static_cast<std::size_t>(s * s); ++i) {
            out.push_back(own_fold(u[i][0], a[i]));
            out.push_back(own_fold(u[i][1], a[i]));
            out.push_back(own_fold(u[i][2], a[i]));
            out.push_back(static_cast<std::uint8_t>(r[i]));
        }
        if (s == 1) {
            break;
        }
        const int h = s / 2;
        std::vector<std::array<std::int64_t, 3>> nu(static_cast<std::size_t>(h * h));
        std::vector<int> na(static_cast<std::size_t>(h * h));
        std::vector<int> nr(static_cast<std::size_t>(h * h));
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < h; ++x) {
                std::array<std::int64_t, 3> sum{0, 0, 0};
                int sa = 0;
                int sr = 0;
                for (int dy = 0; dy < 2; ++dy) {
                    for (int dx = 0; dx < 2; ++dx) {
                        const auto j = static_cast<std::size_t>((2 * y + dy) * s + 2 * x + dx);
                        for (int c = 0; c < 3; ++c) {
                            sum[static_cast<std::size_t>(c)] += u[j][static_cast<std::size_t>(c)];
                        }
                        sa += a[j];
                        sr += r[j];
                    }
                }
                const auto o = static_cast<std::size_t>(y * h + x);
                nu[o] = own_unit(sum[0], sum[1], sum[2]);
                na[o] = (sa + 2) >> 2;
                nr[o] = (sr + 2) >> 2;
            }
        }
        u = nu;
        a = na;
        r = nr;
        s = h;
    }
    return out;
}

double shader_length(const std::uint8_t* t) {
    double l = 0.0;
    for (int c = 0; c < 3; ++c) {
        const double v = static_cast<double>(t[c]) / 255.0 * 2.0 - 1.0;
        l += v * v;
    }
    return std::sqrt(l);
}

std::uint8_t own_rock(std::uint64_t seed, std::int64_t x, std::int64_t z) {
    const std::int64_t v = own_fdiv(700 * static_cast<std::int64_t>(noise_octave(patch_key(seed, 5), 2048, x, z)) +
                                        300 * static_cast<std::int64_t>(noise_octave(patch_key(seed, 6), 512, x, z)),
                                    1000);
    return v < -ROCK_PATCH_T ? 15 : v > ROCK_PATCH_T ? 16 : 11;
}

// The tuning round's ground part of the macro colour (rock share 0), the
// test's own copy.
std::array<int, 3> own_ground_macro(std::uint64_t seed, std::int64_t x, std::int64_t z) {
    auto N = [seed](int k, std::int32_t lambda, std::int64_t a, std::int64_t b) {
        return static_cast<std::int64_t>(noise_octave(patch_key(seed, k), lambda, a, b));
    };
    auto drop = [](std::int64_t span, std::int64_t v) { return (span * (32767 - std::clamp<std::int64_t>(v, -32767, 32767))) >> 16; };
    const std::int64_t zl = own_fdiv(900 * N(9, 2048, x, z) + 600 * N(10, 512, x, z) + 400 * N(11, 128, x, z), 1000);
    const std::int64_t g = 255 - drop(MACRO_GROUND_SPAN, zl) - drop(MACRO_SHORT_SPAN, own_fdiv(1600 * N(12, 24, x, z), 1000));
    const std::int64_t h = N(13, 1024, x, z);
    const std::int64_t r = h < 0 ? g - ((MACRO_HUE * -h) >> 15) : g;
    const std::int64_t b = h > 0 ? g - ((MACRO_HUE * h) >> 15) : g;
    return {static_cast<int>(r), static_cast<int>(g), static_cast<int>(b)};
}

// A control word: base, overlay, blend.
std::uint32_t ctl(std::uint32_t base, std::uint32_t overlay, std::uint32_t blend) { return (base << 27) | (overlay << 22) | (blend << 14); }

double lin(double u) { return u <= 0.04045 ? u / 12.92 : std::pow((u + 0.055) / 1.055, 2.4); }
double Y(const std::array<double, 3>& v) { return 0.2126 * v[0] + 0.7152 * v[1] + 0.0722 * v[2]; }

const char* GOOD_MANIFEST = R"(version = 1
budget_bytes = 1000
[[asset]]
name = "a"
source = "Poly Haven"
page = "p"
licence = "CC0-1.0"
licence_url = "u"
fetched = "2026-11-28"
size_m = 2
processing = "none"
  [[asset.file]]
  map = "colour"
  file = "a.jpg"
  url = "u"
  bytes = 10
  sha256 = "0000000000000000000000000000000000000000000000000000000000000000"
  width = 4
  height = 4
[licence]
file = "L.txt"
url = "u"
sha256 = "0000000000000000000000000000000000000000000000000000000000000000"
)";

std::string replaced(std::string s, const std::string& from, const std::string& to) {
    const auto at = s.find(from);
    REQUIRE(at != std::string::npos);
    s.replace(at, from.size(), to);
    return s;
}

}  // namespace

TEST_CASE("U70 the shipped manifest") {
    const std::filesystem::path root = assets_root();
    std::string error;
    const auto m = parse_manifest(read_text(root / MANIFEST_FILE), &error);
    REQUIRE_MESSAGE(m.has_value(), error);
    CHECK(manifest_problem(*m, root, true) == "");
    CHECK(m->total_bytes() <= 200000000u);
    for (const TextureSlot& slot : TEXTURE_SLOTS) {
        if (slot.asset != nullptr) {
            CHECK(m->find(slot.asset) != nullptr);
        }
    }
    for (const auto& a : m->assets) {
        for (const auto& f : a.files) {
            CHECK(std::filesystem::file_size(root / a.name / f.file) < MAX_FILE_BYTES);
        }
    }
    CHECK(worldgen::sha256_hex(read_all(root / m->licence_file)) == m->licence_sha256);
    CHECK(std::filesystem::exists(root / ".gdignore"));
}

TEST_CASE("U71 image headers") {
    const std::filesystem::path root = assets_root();
    const auto m = parse_manifest(read_text(root / MANIFEST_FILE), nullptr);
    REQUIRE(m.has_value());
    int size = 0;
    for (const auto& a : m->assets) {
        for (const auto& f : a.files) {
            const auto bytes = read_all(root / a.name / f.file);
            const auto h = read_image_header(bytes);
            REQUIRE_MESSAGE(h.has_value(), (a.name + "/" + f.file));
            CHECK(h->w == h->h);
            CHECK((h->w & (h->w - 1)) == 0);
            CHECK(h->w == f.width);
            if (size == 0) {
                size = h->w;
            }
            CHECK(h->w == size);
            if (f.map == MapKind::colour || f.map == MapKind::normal_gl) {
                CHECK(h->channels == 3);
            }
            CHECK(h->jpeg);
        }
    }
    CHECK(size == 2048);
    // A PNG header and refusals.
    const std::uint8_t png[26] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A, 0, 0, 0, 13, 'I', 'H', 'D', 'R',
                                  0,    0,   4,   0,   0,    0,    4,    0,    8, 6};
    const auto ph = read_image_header(png);
    REQUIRE(ph.has_value());
    CHECK(ph->w == 1024);
    CHECK(ph->h == 1024);
    CHECK(ph->channels == 4);
    CHECK_FALSE(ph->jpeg);
    const std::uint8_t junk[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    CHECK_FALSE(read_image_header(junk).has_value());
}

TEST_CASE("U72 pack_albedo") {
    for (const int S : {4, 1024, 2048}) {
        std::size_t off = 0;
        for (int k = 0; k < mip_levels(S); ++k) {
            CHECK(mip_offset(S, k) == off);
            const auto s = static_cast<std::size_t>(std::max(1, S >> k));
            off += 4 * s * s;
        }
        CHECK(mip_offset(S, mip_levels(S)) == off);
        CHECK(off == (4 * static_cast<std::size_t>(S) * static_cast<std::size_t>(S) * 4 - 4) / 3 + 0);
    }
    CHECK(mip_levels(2048) == 12);
    std::uint32_t seed = 7;
    const int S = 4;
    std::vector<std::uint8_t> rgb(3 * S * S);
    std::vector<std::uint8_t> h(S * S);
    for (auto& v : rgb) {
        v = static_cast<std::uint8_t>(lcg(seed));
    }
    for (auto& v : h) {
        v = static_cast<std::uint8_t>(lcg(seed));
    }
    const auto out = pack_albedo(S, rgb, h);
    REQUIRE(out.size() == mip_offset(S, 3));
    for (int i = 0; i < S * S; ++i) {
        CHECK(out[static_cast<std::size_t>(4 * i)] == rgb[static_cast<std::size_t>(3 * i)]);
        CHECK(out[static_cast<std::size_t>(4 * i + 3)] == h[static_cast<std::size_t>(i)]);
    }
    // Level 1 texel (1, 0), channel 0: the box of (2, 0), (3, 0), (2, 1), (3, 1), rounded.
    auto at = [&](int x, int y) { return static_cast<int>(rgb[static_cast<std::size_t>(3 * (y * S + x))]); };
    CHECK(out[mip_offset(S, 1) + 4] == static_cast<std::uint8_t>((at(2, 0) + at(3, 0) + at(2, 1) + at(3, 1) + 2) >> 2));
    // Rounding: 1 + 1 + 2 + 2 = 6 gives 2 ((6 + 2) >> 2).
    std::vector<std::uint8_t> r2 = {1, 0, 0, 1, 0, 0, 2, 0, 0, 2, 0, 0};
    std::vector<std::uint8_t> h2 = {0, 0, 0, 0};
    CHECK(pack_albedo(2, r2, h2)[16] == 2);
}

TEST_CASE("U73 pack_normal") {
    const int S = 8;
    const std::size_t n0 = S * S;
    std::vector<std::uint8_t> flat(3 * n0);
    for (std::size_t i = 0; i < n0; ++i) {
        flat[3 * i] = 128;
        flat[3 * i + 1] = 128;
        flat[3 * i + 2] = 255;
    }
    std::vector<std::uint8_t> rough(n0, 200);
    std::vector<std::uint8_t> ao255(n0, 255);
    std::vector<std::uint8_t> ao0(n0, 0);
    const auto a = pack_normal(S, flat, rough, ao255);
    const auto b = pack_normal(S, flat, rough, ao0);
    for (int k = 0; k < mip_levels(S); ++k) {
        const std::uint8_t* t = a.data() + mip_offset(S, k);
        CHECK(std::abs(t[0] - 128) <= 1);
        CHECK(std::abs(t[1] - 128) <= 1);
        CHECK(std::abs(t[2] - 255) <= 1);
        CHECK(t[3] == 200);
        const std::uint8_t* u = b.data() + mip_offset(S, k);
        CHECK(std::abs(shader_length(u) - 0.5) <= 1.0 / 127.0);
    }
    // Four different unit normals renormalised at level 1.
    std::vector<std::uint8_t> four = {200, 128, 200, 128, 200, 200, 56, 128, 200, 128, 56, 200};
    std::vector<std::uint8_t> r4 = {10, 20, 30, 40};
    std::vector<std::uint8_t> ao4 = {255, 255, 255, 255};
    const auto c = pack_normal(2, four, r4, ao4);
    const std::uint8_t* l1 = c.data() + mip_offset(2, 1);
    CHECK(std::abs(shader_length(l1) - 255.0 / 255.0) <= 1.0 / 127.0);
    CHECK(std::abs(l1[0] - 128) <= 1);
    CHECK(l1[2] == 255);
    CHECK(l1[3] == static_cast<std::uint8_t>((10 + 20 + 30 + 40 + 2) >> 2));
    // The test's own copy on a 64 x 64 random image.
    std::uint32_t seed = 11;
    const int R = 64;
    std::vector<std::uint8_t> nrm(3 * R * R);
    std::vector<std::uint8_t> rr(R * R);
    std::vector<std::uint8_t> aa(R * R);
    for (auto& v : nrm) {
        v = static_cast<std::uint8_t>(lcg(seed));
    }
    for (auto& v : rr) {
        v = static_cast<std::uint8_t>(lcg(seed));
    }
    for (auto& v : aa) {
        v = static_cast<std::uint8_t>(lcg(seed));
    }
    CHECK(pack_normal(R, nrm, rr, aa) == own_pack_normal(R, nrm, rr, aa));
    CHECK(pack_normal(R, nrm, rr, {}) == own_pack_normal(R, nrm, rr, {}));
}

TEST_CASE("U74 upscale_tile") {
    const GroundTexture tex = build_ground_texture(GroundType::grassland);
    CHECK(upscale_tile(tex.albedo, 256) == tex.albedo);
    const int S = 2048;
    const auto big = upscale_tile(tex.albedo, S);
    REQUIRE(big.size() == 4u * S * S);
    // Continuous across the wrap: the step from the last column to the first
    // is no larger than the largest step in the source.
    int src_step = 0;
    for (int y = 0; y < 256; ++y) {
        for (int x = 0; x < 256; ++x) {
            const int a = tex.albedo[static_cast<std::size_t>(4 * (y * 256 + x))];
            const int b = tex.albedo[static_cast<std::size_t>(4 * (y * 256 + (x + 1) % 256))];
            src_step = std::max(src_step, std::abs(a - b));
        }
    }
    for (int y = 0; y < S; y += 61) {
        const int a = big[static_cast<std::size_t>(4 * (y * S + S - 1))];
        const int b = big[static_cast<std::size_t>(4 * (y * S))];
        CHECK(std::abs(a - b) <= src_step);
    }
    // The test's own copy at a few texels.
    for (const auto& [i, j] : {std::pair{0, 0}, std::pair{5, 3}, std::pair{2047, 2047}, std::pair{1000, 17}}) {
        const std::int64_t px = static_cast<std::int64_t>(i) * 256 * 256 / S;
        const std::int64_t py = static_cast<std::int64_t>(j) * 256 * 256 / S;
        const int x0 = static_cast<int>(px >> 8), y0 = static_cast<int>(py >> 8);
        const int x1 = (x0 + 1) % 256, y1 = (y0 + 1) % 256;
        const std::int64_t fx = px % 256, fy = py % 256;
        for (int ch = 0; ch < 4; ++ch) {
            auto t = [&](int x, int y) { return static_cast<std::int64_t>(tex.albedo[static_cast<std::size_t>(4 * (y * 256 + x) + ch)]); };
            const std::int64_t v = t(x0, y0) * (256 - fx) * (256 - fy) + t(x1, y0) * fx * (256 - fy) + t(x0, y1) * (256 - fx) * fy +
                                   t(x1, y1) * fx * fy;
            CHECK(big[static_cast<std::size_t>(4 * (j * S + i) + ch)] == static_cast<std::uint8_t>((v + 32768) >> 16));
        }
    }
}

TEST_CASE("U75 rock_patch") {
    for (const std::uint64_t seed : {0ull, 42ull}) {
        for (int k = 0; k < 64; ++k) {
            const std::int64_t x = 251 * k + 13;
            const std::int64_t z = 977 * k + 5;
            CHECK(rock_patch(seed, x, z) == own_rock(seed, x, z));
        }
    }
    for (const std::uint64_t seed : {42ull, 7ull}) {
        std::array<int, 17> count{};
        int all = 0;
        for (std::int64_t z = 0; z < 16000; z += 64) {
            for (std::int64_t x = 0; x < 16000; x += 64) {
                const std::uint8_t id = rock_patch(seed, x, z);
                REQUIRE((id == 11 || id == 15 || id == 16));
                ++count[id];
                ++all;
            }
        }
        const double share = 100.0 * count[11] / all;
        MESSAGE((std::string("seed ") + std::to_string(seed) + ": 11 " + std::to_string(share) + "%"));
        CHECK(share >= 45.0);
        CHECK(share <= 55.0);
    }
}

TEST_CASE("U76 macro colour") {
    // Ground vertices (no rock): the test's own copy at 64 points.
    for (int k = 0; k < 64; ++k) {
        const std::int64_t x = 331 * k + 7;
        const std::int64_t z = 613 * k + 2;
        MacroPoint p;
        p.xm = x;
        p.zm = z;
        p.h_mm = 250000;
        p.slope_pm = 300;
        p.control = ctl(1, 0, 0);
        const auto m = macro_rgb(42, p);
        const auto o = own_ground_macro(42, x, z);
        CHECK(int{m[0]} == o[0]);
        CHECK(int{m[1]} == o[1]);
        CHECK(int{m[2]} == o[2]);
    }
    // Snow and water bases are untouched.
    MacroPoint sp;
    sp.control = ctl(12, 11, 128);
    CHECK(macro_rgb(42, sp) == std::array<std::uint8_t, 3>{255, 255, 255});
    sp.control = ctl(13, 0, 0);
    CHECK(macro_rgb(42, sp) == std::array<std::uint8_t, 3>{255, 255, 255});
    // Rock share.
    CHECK(rock_share(ctl(1, 0, 0)) == 0);
    CHECK(rock_share(ctl(1, 11, 200)) == 200);
    CHECK(rock_share(ctl(11, 1, 55)) == 200);
    CHECK(rock_share(ctl(15, 16, 90)) == 255);
    CHECK(slope_pm(0, 8000, 0, 0, 4) == 1000);
    CHECK(macro_rock_weight(ctl(1, 0, 0), 2000) == 0);
    CHECK(macro_rock_weight(ctl(9, 0, 0), 0) == UPLAND_SCREE);
    CHECK(macro_rock_weight(ctl(7, 0, 0), UPLAND_SLOPE_LO) == 0);
    CHECK(macro_rock_weight(ctl(7, 0, 0), UPLAND_SLOPE_HI) == 255);
    CHECK(macro_rock_weight(ctl(8, 11, 30), 0) == 30);
    // Ranges and means over a 16 km square: the ground's green channel mean is
    // MACRO_MID, the rock's (on mixed heights and slopes of rock faces)
    // ROCK_MID, each +-3.
    double gsum = 0.0;
    double rsum = 0.0;
    int n = 0;
    int glo = 255;
    int rlo = 255;
    int rhi = 0;
    for (std::int64_t z = 0; z < 16000; z += 32) {
        for (std::int64_t x = 0; x < 16000; x += 32) {
            MacroPoint p;
            p.xm = x;
            p.zm = z;
            p.h_mm = 1000 * ((x * 7 + z * 3) % 2400);
            p.slope_pm = 600 + (x * 13 + z * 5) % 2000;  // rock faces: 31 to 69 degrees
            p.control = ctl(1, 0, 0);
            const int g = macro_rgb(42, p)[1];
            p.control = ctl(11, 11, 0);
            const int r = macro_rgb(42, p)[1];
            glo = std::min(glo, g);
            rlo = std::min(rlo, r);
            rhi = std::max(rhi, r);
            gsum += g;
            rsum += r;
            ++n;
        }
    }
    CHECK(glo >= 255 - MACRO_GROUND_SPAN - MACRO_SHORT_SPAN);
    CHECK(rlo >= 255 - ROCK_SPAN - ROCK_HUE);
    CHECK(rhi - rlo >= ROCK_SPAN / 2);
    MESSAGE("ground mean " << gsum / n << ", rock mean " << rsum / n);
    CHECK(std::abs(gsum / n - MACRO_MID) <= 3.0);
    CHECK(std::abs(rsum / n - ROCK_MID) <= 3.0);
    // Strata: on one rock face the colour changes with the height alone.
    MacroPoint a;
    a.xm = 5000;
    a.zm = 5000;
    a.slope_pm = 1500;
    a.control = ctl(11, 11, 0);
    std::set<int> shades;
    for (std::int64_t h = 0; h < 200; h += 4) {
        a.h_mm = 1000000 + 1000 * h;
        shades.insert(macro_rgb(42, a)[1]);
    }
    CHECK(shades.size() >= 8);
    CHECK(macro_scale(255, 236) == 236);
    CHECK(macro_scale(100, 255) == 100);
    CHECK(macro_mean_lin(1) == lin_byte(static_cast<std::uint8_t>(MACRO_MID)));
    CHECK(macro_mean_lin(11) == lin_byte(static_cast<std::uint8_t>(ROCK_MID)));
    CHECK(macro_mean_lin(12) == 1.0);
    CHECK(macro_mean_lin(9) == lin_byte(static_cast<std::uint8_t>(ROCK_MID)));
}

TEST_CASE("U77 tint_colour") {
    const std::uint32_t c_rgb = 0x96AA5A;
    const std::array<double, 3> c = {lin(0x96 / 255.0), lin(0xAA / 255.0), lin(0x5A / 255.0)};
    // Id 1 (grassland: k 0.15, gain 1, the map's colour). Unclamped.
    const double k1 = static_cast<double>(TINT_K_BY_ID[1]);
    const std::array<double, 3> m2 = {0.20, 0.24, 0.10};
    REQUIRE_FALSE(tint_clamped(m2, c_rgb, 1));
    const auto f = tint_colour(m2, c_rgb, 1, false);
    const std::array<double, 3> t = {static_cast<double>(f[0]) * m2[0], static_cast<double>(f[1]) * m2[1],
                                     static_cast<double>(f[2]) * m2[2]};
    CHECK(std::abs(Y(t) - Y(c)) <= 1e-4);
    const double rho = Y(c) / Y(m2);
    for (std::size_t ch = 0; ch < 3; ++ch) {
        CHECK(std::abs(t[ch] - ((1.0 - k1) * m2[ch] * rho + k1 * c[ch])) <= 1e-5);
    }
    // Clamped at TINT_RHO_MAX.
    const std::array<double, 3> dark = {0.002, 0.0025, 0.001};
    REQUIRE(tint_clamped(dark, c_rgb, 1));
    const auto g = tint_colour(dark, c_rgb, 1, false);
    for (std::size_t ch = 0; ch < 3; ++ch) {
        CHECK(std::abs(static_cast<double>(g[ch]) * dark[ch] -
                       ((1.0 - k1) * dark[ch] * static_cast<double>(TINT_RHO_MAX) + k1 * c[ch])) <= 1e-6);
    }
    // Clamped at 0.5 (id 10: k 0.125 since tune 2, gain 1).
    const std::array<double, 3> bright = {0.9, 0.9, 0.9};
    REQUIRE(tint_clamped(bright, 0x202020, 10));
    const auto b = tint_colour(bright, 0x202020, 10, false);
    const double k10 = static_cast<double>(TINT_K_BY_ID[10]);
    CHECK(std::abs(static_cast<double>(b[0]) * 0.9 - ((1.0 - k10) * 0.9 * 0.5 + k10 * lin(0x20 / 255.0))) <= 1e-5);
    // The macro divisor.
    const auto h = tint_colour(m2, c_rgb, 1, true);
    for (std::size_t ch = 0; ch < 3; ++ch) {
        CHECK(std::abs(static_cast<double>(h[ch]) * lin(MACRO_MID / 255.0) - static_cast<double>(f[ch])) <= 1e-5);
    }
    // Marsh (4): its target in place of the map's colour; heath (7): Y(t) = gain Y(c).
    CHECK(tint_target(4, 0x6AA396) == TINT_TARGET_BY_ID[4]);
    CHECK(tint_target(7, 0x94664A) == 0x94664Au);
    const auto hm = tint_colour(m2, 0x94664A, 7, false);
    const std::array<double, 3> ht = {static_cast<double>(hm[0]) * m2[0], static_cast<double>(hm[1]) * m2[1],
                                      static_cast<double>(hm[2]) * m2[2]};
    const std::array<double, 3> hc = {lin(0x94 / 255.0), lin(0x66 / 255.0), lin(0x4A / 255.0)};
    CHECK(std::abs(Y(ht) - static_cast<double>(TINT_GAIN_BY_ID[7]) * Y(hc)) <= 1e-4);
}

TEST_CASE("U78 options and constants") {
    CHECK(parse_textures("real") == std::optional<bool>(true));
    CHECK(parse_textures("generated") == std::optional<bool>(false));
    CHECK_FALSE(parse_textures("Real").has_value());
    CHECK(parse_texture_size("2048") == std::optional<int>(2048));
    CHECK(parse_texture_size("1024") == std::optional<int>(1024));
    CHECK_FALSE(parse_texture_size("512").has_value());
    CHECK(parse_texture_compress("bc3") == std::optional<TextureCompress>(TextureCompress::bc3));
    CHECK(parse_texture_compress("bc7") == std::optional<TextureCompress>(TextureCompress::bc7));
    CHECK(parse_texture_compress("none") == std::optional<TextureCompress>(TextureCompress::none));
    CHECK_FALSE(parse_texture_compress("dxt5").has_value());
    const Look7 none;
    CHECK((none.light && none.shadows && none.ao && none.macro && none.projection));
    const auto all = parse_look_v3d06("all");
    REQUIRE(all.has_value());
    CHECK(restored_items_v3d06(*all) == "light, shadows, ao, macro, projection");
    const auto light = parse_look_v3d06("light");
    REQUIRE(light.has_value());
    CHECK(restored_items_v3d06(*light) == "light");
    const auto two = parse_look_v3d06("ao,shadows");
    REQUIRE(two.has_value());
    CHECK(restored_items_v3d06(*two) == "shadows, ao");
    const auto rep = parse_look_v3d06("macro,macro");
    REQUIRE(rep.has_value());
    CHECK(restored_items_v3d06(*rep) == "macro");
    for (const char* bad : {"", "Light", "trees", "ao,", ",ao"}) {
        CHECK_FALSE(parse_look_v3d06(bad).has_value());
    }
    CHECK(restored_items_v3d06(none) == "");
    CHECK(SUN7_ELEVATION_DEG == 39.0f);
    CHECK(SUN7_ENERGY == 0.83f);
    CHECK(SHADOW_MAX_DISTANCE == 1500.0f);
    CHECK(SHADOW_SPLITS == std::array<float, 3>{0.1f, 0.2f, 0.5f});
    CHECK(SHADOW_NORMAL_BIAS == 2.0f);
    CHECK(SSAO_RADIUS == 3.0f);
    CHECK(SSAO_INTENSITY == 1.5f);
    CHECK(SSAO_POWER == 1.5f);
    CHECK(TINT_K == 0.25f);
    CHECK(TINT_RHO_MIN == 0.5f);
    CHECK(TINT_RHO_MAX == 6.0f);
    for (std::size_t id = 0; id < TINT_K_BY_ID.size(); ++id) {
        CHECK(TINT_K_BY_ID[id] >= 0.0f);
        CHECK(TINT_K_BY_ID[id] <= 1.0f);
        CHECK(TINT_GAIN_BY_ID[id] >= 1.0f);
        CHECK(TINT_GAIN_BY_ID[id] <= 1.5f);
    }
}

TEST_CASE("U79 slots and manifest refusals") {
    for (int id = 0; id < GROUND_TYPE_COUNT; ++id) {
        const TextureSlot& s = TEXTURE_SLOTS[static_cast<std::size_t>(id)];
        CHECK(s.id == id);
        CHECK((s.asset == nullptr) == (id == 0 || id == 13));
        CHECK(s.uv_m > 0.0f);
        CHECK(s.detile_rot >= 0.0f);
        CHECK(s.detile_rot <= 1.0f);
        CHECK(s.detile_shift >= 0.0f);
        CHECK(s.detile_shift <= 1.0f);
    }
    std::string error;
    CHECK(parse_manifest(GOOD_MANIFEST, &error).has_value());
    CHECK_FALSE(parse_manifest(replaced(GOOD_MANIFEST,
                                        "  sha256 = \"0000000000000000000000000000000000000000000000000000000000000000\"\n  width", "  width"),
                               &error)
                    .has_value());
    CHECK_FALSE(parse_manifest(replaced(GOOD_MANIFEST, "map = \"colour\"", "map = \"metal\""), &error).has_value());
    const std::string asset = std::string(GOOD_MANIFEST).substr(std::string(GOOD_MANIFEST).find("[[asset]]"),
                                                                 std::string(GOOD_MANIFEST).find("[licence]") -
                                                                     std::string(GOOD_MANIFEST).find("[[asset]]"));
    CHECK_FALSE(parse_manifest(replaced(GOOD_MANIFEST, "[licence]", asset + "[licence]"), &error).has_value());
    CHECK(error.find("duplicate") != std::string::npos);
    CHECK_FALSE(parse_manifest(replaced(GOOD_MANIFEST, "fetched", "colour = 1\nfetched"), &error).has_value());
}
