#pragma once

// P6-08 property tests' shared checks (derive_plans_p608_property_a_test.cpp and _b_): see those files' heads.

#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_08_api.hpp"

namespace p608prop {

using namespace p608_f;

inline void check_world(const std::string& name, const std::string& path, const Tuning& t) {
    CAPTURE(name);
    const World w = load_world(path);
    REQUIRE_FALSE(w.plan_rows.empty());
    const Scan s = scan_invariants(w, t);
    if (p608api::retired_056()) {
        MESSAGE("P6-08 invariant scan superseded at 0.56.0 by the P6-08c tests: not checked");
    } else {
        CHECK(s.hard.empty());
        for (std::size_t i = 0; i < std::min<std::size_t>(s.hard.size(), 10); ++i) MESSAGE(s.hard[i]);
    }
    CHECK(p608api::index_problem(path).empty());
    for (std::size_t i = 0; i < w.plan_rows.size(); ++i) CHECK(w.plan_rows[i][0].integer == static_cast<I64>(i + 1));
    for (const Part& p : w.parts) CHECK(encode_points(p.pts) == p.blob);   // canonical blobs
    // 12, 13: decay 0 for a standing settlement, 1 to 4 for a ruin; unit 1000; axis 0..15; walled 0/1
    for (const auto& r : w.plan_rows) {
        CHECK(r[8].integer == 1000);
        CHECK((r[12].integer >= 0 && r[12].integer <= 15));
        CHECK((r[13].integer == 0 || r[13].integer == 1));
        CHECK((r[14].integer >= 0 && r[14].integer <= 4));
    }
}

inline void check_threads(std::uint64_t seed, const std::string& tag) {
    const std::string a = p608api::generated(seed, 512, p608api::shipped(), tag);
    const std::string b = p608api::generated(seed, 512, p608api::shipped(), tag + "-t4", 4);
    const World wa = load_world(a), wb = load_world(b);
    CHECK(table_hash(wa.kit_rows, 20) == table_hash(wb.kit_rows, 20));
    CHECK(table_hash(wa.plan_rows, 20) == table_hash(wb.plan_rows, 20));
    CHECK(table_hash(wa.part_rows, 8) == table_hash(wb.part_rows, 8));
    for (const char* k : {"plans.empty", "plans.floor_applied", "plans.landmarks_unplaced", "plans.rays_cut"}) CHECK(wa.meta.at(k) == wb.meta.at(k));
}

}  // namespace p608prop
