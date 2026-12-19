// P6-08: the generator engineer's own checks of the plan arithmetic (D16,
// the offsets and bearings, floor division, the point codec, the field
// tables). The spec's tests and golden files are the test writer's.

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "worldgen/derive/plans.hpp"

using namespace worldgen::derive;

TEST_CASE("p6-08 engineer: floor division, modulo and rounding") {
    CHECK(plan_div(-1, 16) == -1);
    CHECK(plan_div(-16, 16) == -1);
    CHECK(plan_div(-17, 16) == -2);
    CHECK(plan_mod(-1, 16) == 15);
    CHECK(plan_mod(17, 16) == 1);
    CHECK(plan_rnd(5, 10) == 1);    // 0.5 rounds up
    CHECK(plan_rnd(-5, 10) == 0);   // -0.5 rounds up
    CHECK(plan_rnd(-6, 10) == -1);
    CHECK(plan_isqrt(0) == 0);
    CHECK(plan_isqrt(99) == 9);
    CHECK(plan_isqrt(100) == 10);
}

TEST_CASE("p6-08 engineer: D16 offsets have about the right length and their bearing is their direction") {
    for (std::int64_t k = 0; k < 16; ++k) {
        for (const std::int64_t r : {std::int64_t{8}, std::int64_t{50}, std::int64_t{140}}) {
            const PlanVec v = plan_off(r, k);
            const std::int64_t len = plan_isqrt(plan_len2(v));
            CHECK(len >= r - 1);
            CHECK(len <= r + 1);
            CHECK(plan_bearing(v) == static_cast<int>(k));
        }
        CHECK(plan_off(0, k) == PlanVec{});
    }
    CHECK(plan_bearing(PlanVec{}) == 0);
    CHECK(plan_dir(-1) == 15U);
    CHECK(plan_dir(16) == 0U);
}

TEST_CASE("p6-08 engineer: the point codec round-trips and refuses junk") {
    const std::vector<PlanVec> pts{{0, 0}, {-5, 7}, {300, -300}, {-1, -1}, {64, 0}};
    const std::vector<std::uint8_t> blob = encode_plan_points(pts);
    const std::optional<std::vector<PlanVec>> back = decode_plan_points(blob);
    REQUIRE(back.has_value());
    CHECK(*back == pts);
    std::vector<std::uint8_t> cut = blob;
    cut.pop_back();
    CHECK_FALSE(decode_plan_points(cut).has_value());
    CHECK_FALSE(decode_plan_points(std::vector<std::uint8_t>{0x80}).has_value());
}

TEST_CASE("p6-08 engineer: the field tables") {
    std::set<std::string> kit_names, tuning_names;
    for (const PlanFieldSpec& f : plan_kit_fields()) {
        kit_names.insert(f.name);
        CHECK(f.min <= f.max);
    }
    for (const PlanFieldSpec& f : plans_fields()) {
        tuning_names.insert(f.name);
        CHECK(f.min <= f.max);
    }
    CHECK(kit_names.size() == PLAN_KIT_FIELD_COUNT);
    CHECK(tuning_names.size() == PLANS_FIELD_COUNT);
    // The shipped defaults are inside their ranges and pass the checks.
    const PlansTuning t;
    for (std::size_t k = 0; k < PLANS_FIELD_COUNT; ++k) {
        CHECK(plans_field(t, k) >= plans_fields()[k].min);
        CHECK(plans_field(t, k) <= plans_fields()[k].max);
    }
    CHECK_FALSE(plans_order_problem(t).has_value());
    CHECK_FALSE(plans_values_problem(t).has_value());
    PlansTuning bad = t;
    bad.slot = {450, 250, 650};
    bad.r_min[0] = 40;
    const std::optional<std::string> p = plans_order_problem(bad);
    REQUIRE(p.has_value());
    CHECK(p->find("r_min_hamlet is above r_max_hamlet") != std::string::npos);
    CHECK(p->find("; plans: slots are not ascending") != std::string::npos);
}

TEST_CASE("p6-08 engineer: no settlement gives no plan at any thread count") {
    PlanInputs in;
    in.n = 4;
    const PlansOutput one = derive_plans(in, 1);
    const PlansOutput four = derive_plans(in, 4);
    CHECK(one.plans.empty());
    CHECK(four.plans.empty());
    CHECK(one.counters == four.counters);
}
