// combine_rock_maps (spec P6-09f sections 8, 10 item 6 and 12.4, T19): the three decoded maps of a rock material are
// combined only when their sizes and byte counts are exactly those expected. Every buffer is a vector of exactly the
// size it claims to have, or is meant to lack, so that a read beyond it is caught under the address sanitizer.

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ostream>
#include <vector>

#include "terrain/texture_set.hpp"

using namespace unmapped::terrain;

namespace {

using Bytes = std::vector<std::uint8_t>;

constexpr int SIDE = 4;

// n bytes that differ from one another: start, start + 3, ...
Bytes ramp(std::size_t n, int start) {
    Bytes b(n);
    for (std::size_t i = 0; i < n; ++i) b[i] = static_cast<std::uint8_t>((static_cast<std::size_t>(start) + 3U * i) % 256U);
    return b;
}

struct Maps {
    Bytes diffuse = ramp(64, 5);
    Bytes rough = ramp(16, 101);
    Bytes normal = ramp(64, 40);
    int diffuse_w = SIDE, diffuse_h = SIDE;
    int rough_w = SIDE, rough_h = SIDE;
    int normal_w = SIDE, normal_h = SIDE;

    [[nodiscard]] std::optional<RockCombined> combine(int side = SIDE) const {
        return combine_rock_maps(RockMap{diffuse_w, diffuse_h, diffuse}, RockMap{rough_w, rough_h, rough},
                                 RockMap{normal_w, normal_h, normal}, side);
    }
};

}  // namespace

TEST_CASE("P6-09f T19: square maps give the diffuse with the roughness in alpha, and the diffuse's linear mean") {
    const Maps m;
    const auto got = m.combine();
    REQUIRE(got.has_value());
    REQUIRE(got->albedo_rough.size() == 64U);
    std::array<double, 3> sum{};
    for (std::size_t i = 0; i < 16U; ++i) {
        CAPTURE(i);
        for (std::size_t c = 0; c < 3U; ++c) {
            CHECK(got->albedo_rough[4U * i + c] == m.diffuse[4U * i + c]);
            sum[c] += lin_byte(m.diffuse[4U * i + c]);
        }
        CHECK(got->albedo_rough[4U * i + 3U] == m.rough[i]);
    }
    for (std::size_t c = 0; c < 3U; ++c) CHECK(got->mean[c] == doctest::Approx(sum[c] / 16.0).epsilon(1e-12));

    // a flat colour: the mean is that colour's linear value
    Maps flat;
    for (std::size_t i = 0; i < 16U; ++i) {
        flat.diffuse[4U * i] = 255;
        flat.diffuse[4U * i + 1U] = 0;
        flat.diffuse[4U * i + 2U] = 128;
    }
    const auto one = flat.combine();
    REQUIRE(one.has_value());
    CHECK(one->mean[0] == doctest::Approx(1.0));
    CHECK(one->mean[1] == doctest::Approx(0.0));
    CHECK(one->mean[2] == doctest::Approx(lin_byte(128)));
}

TEST_CASE("P6-09f T19: a map of another size gives nothing") {
    SUBCASE("rough 4 x 2, 8 bytes: the reported case") {
        Maps m;
        m.rough_h = 2;
        m.rough = ramp(8, 101);
        CHECK_FALSE(m.combine().has_value());
    }
    SUBCASE("rough 2 x 4, 8 bytes") {
        Maps m;
        m.rough_w = 2;
        m.rough = ramp(8, 101);
        CHECK_FALSE(m.combine().has_value());
    }
    SUBCASE("rough 2 x 8: the right byte count, the wrong shape") {
        Maps m;
        m.rough_w = 2;
        m.rough_h = 8;
        CHECK_FALSE(m.combine().has_value());
    }
    SUBCASE("diffuse of the wrong height") {
        Maps m;
        m.diffuse_h = 2;
        m.diffuse = ramp(32, 5);
        CHECK_FALSE(m.combine().has_value());
    }
    SUBCASE("normal of the wrong height") {
        Maps m;
        m.normal_h = 8;
        m.normal = ramp(128, 40);
        CHECK_FALSE(m.combine().has_value());
    }
    SUBCASE("all three 4 x 4 where 8 is expected") { CHECK_FALSE(Maps{}.combine(8).has_value()); }
}

TEST_CASE("P6-09f T19: a byte count that does not fit the claimed size gives nothing") {
    for (const std::size_t n : {std::size_t{0}, std::size_t{15}, std::size_t{17}}) {
        CAPTURE(n);
        Maps m;
        m.rough = ramp(n, 101);
        CHECK_FALSE(m.combine().has_value());
    }
    for (const std::size_t n : {std::size_t{0}, std::size_t{48}, std::size_t{63}, std::size_t{65}}) {
        CAPTURE(n);
        Maps d;
        d.diffuse = ramp(n, 5);
        CHECK_FALSE(d.combine().has_value());
        Maps normal;
        normal.normal = ramp(n, 40);
        CHECK_FALSE(normal.combine().has_value());
    }
}

TEST_CASE("P6-09f T19: side below 1, and a side whose byte count overflows 32 bits") {
    CHECK_FALSE(Maps{}.combine(0).has_value());
    CHECK_FALSE(Maps{}.combine(-4).has_value());
    const Bytes none;
    for (const int side : {0, -1}) {  // empty maps that agree with the side
        const RockMap empty{side, side, none};
        CHECK_FALSE(combine_rock_maps(empty, empty, empty, side).has_value());
    }
    // 65536 squared is 0 modulo 2^32: computed in 64 bits it is not the 0 bytes given
    const RockMap huge{65536, 65536, none};
    CHECK_FALSE(combine_rock_maps(huge, huge, huge, 65536).has_value());
}
