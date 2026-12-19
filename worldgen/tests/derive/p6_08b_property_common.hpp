#pragma once

// P6-08b property tests' shared checks (derive_plans_p608b_property_a_test.cpp and _b_): see those files' heads.

#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_08b_api.hpp"

namespace p608bprop {

using namespace p608b_f;

// Invariants 1 to 9 (P6-08's scan with P6-08b's changes to 5 and 9) and 10 to 15 (22), the reader's verdict, canonical
// blobs, the kit table's 24 columns, and PlanIndex::lots against the stored lot rows. `binding` false: the fixture
// plans-054, held to P6-08's invariants only (25.4).
inline Scan055 check_world(const std::string& name, const std::string& path, bool binding = true) {
    CAPTURE(name);
    const World w = load_world(path);
    REQUIRE_FALSE(w.plan_rows.empty());
    const Scan s = scan_invariants(w, tuning_of_meta(w), rules_of(w));
    CHECK(s.hard.empty());
    for (std::size_t i = 0; i < std::min<std::size_t>(s.hard.size(), 10); ++i) MESSAGE(s.hard[i]);
    const Scan055 b = scan_invariants_055(w, tuning_of_meta(w));
    if (binding) {
        CHECK(b.hard.empty());
        for (std::size_t i = 0; i < std::min<std::size_t>(b.hard.size(), 10); ++i) MESSAGE(b.hard[i]);
    }
    for (const std::string& m : b.soft) MESSAGE("reported (B-26): " << m);
    CHECK(p608api::index_problem(path).empty());
    for (const Part& p : w.parts) CHECK(encode_points(p.pts) == p.blob);
    for (const auto& k : w.kit_rows) {
        CHECK(k.size() == 24U);
        CHECK(k[kit_col("civic")].bytes.size() == 12U);
    }
    for (const auto& r : w.plan_rows) {
        I64 lots = 0;
        for (const Part* p : w.parts_of(r[0].integer)) lots += p->kind == 12 ? p->use : 0;
        CHECK(p608bapi::index_lots(path, r[0].integer) == lots);
    }
    return b;
}

inline void check_threads(std::uint64_t seed, const std::string& tag) {
    const std::string a = p608bapi::generated(seed, 512, p608api::shipped(), tag);
    const std::string b = p608bapi::generated(seed, 512, p608api::shipped(), tag + "-t4", 4);
    const World wa = load_world(a), wb = load_world(b);
    CHECK(table_hash(wa.kit_rows, 24) == table_hash(wb.kit_rows, 24));
    CHECK(table_hash(wa.plan_rows, 20) == table_hash(wb.plan_rows, 20));
    CHECK(table_hash(wa.part_rows, 8) == table_hash(wb.part_rows, 8));
    for (const std::string& c : counters()) CHECK(wa.meta.at("plans." + c) == wb.meta.at("plans." + c));
}

}  // namespace p608bprop
