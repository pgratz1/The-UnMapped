// V3D-16 part 9 (spec 6.9): U505 to U508, the LOD study's plain C++
// (lod_study.hpp).

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "terrain/lod_study.hpp"
#include "terrain/species.hpp"

using namespace unmapped::terrain;

namespace {

std::vector<std::uint8_t> picture(int w, int h, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    std::vector<std::uint8_t> p(4 * static_cast<std::size_t>(w) * static_cast<std::size_t>(h));
    for (std::size_t i = 0; i < p.size(); i += 4) {
        p[i] = r;
        p[i + 1] = g;
        p[i + 2] = b;
        p[i + 3] = 255;
    }
    return p;
}

void put(std::vector<std::uint8_t>& p, int w, int x, int y, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    const std::size_t i = 4 * (static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x));
    p[i] = r;
    p[i + 1] = g;
    p[i + 2] = b;
}

}  // namespace

TEST_CASE("U505 part 9 study_measure: the model's pixels are those that differ from the reference") {
    const int w = 8, h = 6;
    const std::vector<std::uint8_t> ref = picture(w, h, 100, 150, 200);
    std::vector<std::uint8_t> shot = ref;
    put(shot, w, 2, 1, 255, 255, 255);  // white: linear 1
    put(shot, w, 5, 4, 0, 0, 0);        // black: linear 0
    put(shot, w, 3, 3, 100, 150, 203);  // within the threshold: not the model's
    put(shot, w, 4, 3, 100, 154, 200);  // one byte over it
    const StudyMeasure all = study_measure(ref, shot, w, h, nullptr);
    CHECK(all.total == 3);
    CHECK(all.covered == 3);
    CHECK(all.box == StudyRect{2, 1, 5, 4});
    const StudyRect top{0, 0, 7, 2};
    const StudyMeasure m = study_measure(ref, shot, w, h, &top);
    CHECK(m.total == 3);
    CHECK(m.covered == 1);
    CHECK(m.luma == doctest::Approx(1.0));
    CHECK(m.rgb[0] == doctest::Approx(1.0));
    CHECK(m.box == all.box);
    // A rectangle that reaches outside the picture is clipped.
    const StudyRect wide{-5, 3, 99, 99};
    CHECK(study_measure(ref, shot, w, h, &wide).covered == 2);
    // The reference itself holds nothing; sizes that do not fit give nothing.
    CHECK(study_measure(ref, ref, w, h, nullptr).total == 0);
    CHECK(study_measure(ref, ref, w, h, nullptr).box.empty());
    CHECK(study_measure(ref, shot, w, h + 1, nullptr).total == 0);
    CHECK(study_measure(ref, shot, 0, 0, nullptr).total == 0);
}

TEST_CASE("U506 part 9 study_crown_rect: the upper rows of LOD 0's box") {
    CHECK(study_crown_rect(StudyRect{10, 100, 50, 199}, 700) == StudyRect{10, 100, 50, 169});
    CHECK(study_crown_rect(StudyRect{10, 100, 50, 199}, 1000) == StudyRect{10, 100, 50, 199});
    CHECK(study_crown_rect(StudyRect{3, 7, 3, 7}, 700) == StudyRect{3, 7, 3, 7});  // never empty
    CHECK(study_crown_rect(StudyRect{}, 700).empty());
    CHECK(StudyRect{10, 100, 50, 169}.pixels() == 41u * 70u);
    CHECK(StudyRect{}.pixels() == 0);
}

TEST_CASE("U507 part 9 study_scales and study_stops: each state whole at the four switch distances") {
    // The shader draws a level between lod_in x scale and lod_out x scale
    // (trees: LOD 0 to 40 m by the LOD scale, LOD 1 from there to 150 m by the
    // impostor scale, the card from 150 m), each side within a factor of 1.3.
    for (const float d : {10.5f, 14.0f, 20.0f, 90.0f, 120.0f}) {
        const StudyScales a = study_scales(0, d, 150.0f);
        CHECK(40.0f * a.lod > 2.0f * d);
        const StudyScales b = study_scales(1, d, 150.0f);
        CHECK(40.0f * b.lod * 2.0f < d);
        CHECK(150.0f * b.impostor > 2.0f * d);
        const StudyScales c = study_scales(2, d, 150.0f);
        CHECK(150.0f * c.impostor == doctest::Approx(static_cast<double>(0.5f * d)));
        CHECK(600.0f * c.lod > 2.0f * d);  // the card's far side goes by the LOD scale
    }
    // Slot 17 the silver birch (a tree: 40 m and 150 m), slot 6 the juniper (a shrub: 30 m and 80 m).
    const auto tree = study_stops(17);
    CHECK(tree[0].distance_m == doctest::Approx(20.0));
    CHECK(tree[1].distance_m == doctest::Approx(14.0));
    CHECK(tree[2].distance_m == doctest::Approx(120.0));
    CHECK(tree[3].distance_m == doctest::Approx(90.0));
    CHECK((!tree[0].far && !tree[0].lean && !tree[1].far && tree[1].lean && tree[2].far && !tree[2].lean && tree[3].far && tree[3].lean));
    const auto shrub = study_stops(6);
    CHECK(shrub[0].distance_m == doctest::Approx(15.0));
    CHECK(shrub[1].distance_m == doctest::Approx(10.5));
    CHECK(shrub[2].distance_m == doctest::Approx(64.0));
    CHECK(shrub[3].distance_m == doctest::Approx(48.0));
}

TEST_CASE("U508 part 9 the study's table: a header and one line a picture") {
    StudyRow row;
    row.asset = "lp_birch_1";
    row.slot = 17;
    row.variant = 2;
    row.heading_deg = 120;
    row.stop = StudyStop{14.0f, false, true};
    row.state = 1;
    row.rect = StudyRect{0, 0, 9, 9};
    row.m.box = StudyRect{1, 2, 8, 9};
    row.m.total = 70;
    row.m.covered = 50;
    row.m.luma = 5.0;
    row.m.rgb = {2.5, 10.0, 1.0};
    CHECK(study_line(row) == "lp_birch_1\t17\t2\t120\t14.00\tlean\tnear\tlod1\t1\t2\t8\t9\t70\t100\t50\t0.50000\t0.10000\t0.05000\t0.20000\t0.02000\n");
    const std::string header = study_header();
    CHECK(std::count(header.begin(), header.end(), '\t') == 19);
    row.stop.far = true;
    row.stop.lean = false;
    row.state = 2;
    row.m.covered = 0;
    CHECK(study_line(row).find("\tvr\tfar\timpostor\t") != std::string::npos);
}
