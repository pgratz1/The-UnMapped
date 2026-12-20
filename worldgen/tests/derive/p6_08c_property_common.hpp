#pragma once

// P6-08c property tests' shared checks (derive_plans_p608c_property_a_test.cpp and _b_, and the slow suite of the golden
// test file): invariants 1 to 26 with an independent scan, `verify`, the stored columns, and the thread checks.

#include <algorithm>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "p6_08c_api.hpp"

namespace p608cprop {

using namespace p608c_f;

inline void report(const std::vector<std::string>& v, const char* what) {
    for (std::size_t i = 0; i < std::min<std::size_t>(v.size(), 10); ++i) MESSAGE(what << ": " << v[i]);
}

// Invariants 1 to 9 (P6-08's scan with the [C] rules of p6_08c_checks.hpp: the build ring from the stored surface, arcs
// tested as lanes, below squares), 10 to 15 (P6-08b's scan with Rules055::c056) and 16 to 23; `load` and `verify` pass;
// canonical blobs; plan_kit has 46 columns and site_plan 23 (r4); PlanIndex's [C] readers agree with the stored parts.
// r4: invariant 15 is hard at 0.56.0 (L-C9), and 16 to 26 include the form (17), towers in the map (20, L-C1), the
// governing building (22, 24), guild halls (25) and shop rows (26).
// `binding_c` false: the fixture plans-055, held to invariants 1 to 15 and 18 (25.6).
inline Scan056 check_world(const std::string& name, const std::string& path, bool binding_c = true) {
    CAPTURE(name);
    const World w = load_world(path);
    REQUIRE_FALSE(w.plan_rows.empty());
    const Tuning t = tuning_of_meta_c(w);
    const Scan s = scan_invariants(w, t, rules_c(w));
    CHECK(s.hard.empty());
    report(s.hard, "1-9");
    const Scan055 b = scan_invariants_055(w, t, rules055_c(w));
    CHECK(b.hard.empty());
    report(b.hard, "10-15");
    for (const std::string& m : b.soft) MESSAGE("reported (B-26): " << m);
    const Scan056 c = scan_invariants_056(w, t);
    if (binding_c) {
        CHECK(c.hard.empty());
        report(c.hard, "16-26");
    } else {
        std::vector<std::string> eighteen;
        for (const std::string& m : c.hard) {
            if (m.rfind("18:", 0) == 0) eighteen.push_back(m);
        }
        CHECK(eighteen.empty());
        report(eighteen, "18");
    }
    CHECK(p608api::index_problem(path).empty());
    const std::string v = p608capi::index_verify(path);
    CHECK_MESSAGE(v.empty(), "verify: " << v);
    for (const Part& p : w.parts) CHECK(encode_points(p.pts) == p.blob);
    for (const auto& k : w.kit_rows) CHECK(k.size() == 46U);
    // r5 (10.16.6): the sliver counters are the plans per value 1 to 5 (an empty plan has sliver 0)
    if (binding_c) {
        const char* names[5] = {"sliver_moved", "sliver_steep", "sliver_ruin", "sliver_forced", "sliver_failed"};
        for (std::size_t i = 0; i < 5; ++i) {
            CAPTURE(names[i]);
            CHECK(c.sliver[i + 1] == meta_int(w, std::string("plans.") + names[i], -1));
        }
    }
    for (const auto& r : w.plan_rows) {
        CHECK(r.size() == 24U);   // r5: sliver last
        const I64 pid = r[0].integer;
        CHECK(p608capi::index_sliver(path, pid) == r[23].integer);
        if (w.parts_of(pid).empty()) CHECK(r[23].integer == 0);
        CHECK(p608capi::index_form(path, pid) == r[22].integer);
        CHECK(p608capi::index_veil(path, pid) == r[20].integer);
        CHECK(p608capi::index_veil_welcome(path, pid) == r[21].integer);
        const auto ps = w.parts_of(pid);
        I64 below = 0;
        for (const Part* p : ps) {
            const bool bl = p->kind == 12 && p->ref >= 1 && p->ref <= static_cast<I64>(ps.size()) && ps[static_cast<std::size_t>(p->ref - 1)]->kind == 11;
            below += bl ? p->use : 0;
            if (p->kind == 12) CHECK(p608capi::index_below_lot(path, pid, p->seq) == bl);
        }
        CHECK(p608capi::index_lots_below(path, pid) == below);
        CHECK(p608capi::index_dwellings(path, pid) == dwellings_of(ps));
    }
    return c;
}

inline void check_threads(std::uint64_t seed, const std::string& tag) {
    const std::string a = p608capi::generated(seed, 512, p608api::shipped(), tag);
    const std::string b = p608capi::generated(seed, 512, p608api::shipped(), tag + "-t4", 4);
    const World wa = load_world(a), wb = load_world(b);
    CHECK(table_hash(wa.kit_rows, 46) == table_hash(wb.kit_rows, 46));
    CHECK(table_hash(wa.plan_rows, 24) == table_hash(wb.plan_rows, 24));
    CHECK(table_hash(wa.part_rows, 8) == table_hash(wb.part_rows, 8));
    for (const std::string& c : counters_c()) CHECK(wa.meta.at("plans." + c) == wb.meta.at("plans." + c));
}

}  // namespace p608cprop
