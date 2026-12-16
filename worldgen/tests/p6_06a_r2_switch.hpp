#pragma once

// P6-06a r2, section 15 "Drawing that can be seen" (docs/specs/p6-06a-ferries-and-mark-sizes.md r2): the switch for
// the test cases that compare the library's drawing with the r2 rules, or call its new API (`shown_land_marks`,
// `land_mark_pixel` in worldgen/inspect/markers.hpp).
//
// The r2 tests and goldens were written from the spec before the library's r2 drawing existed. The ports
// (derive/p6_03_checks.hpp, derive/p6_05_checks.hpp) follow r2 and run either way; every case that draws with the
// library (draw_land_marks, draw_routes on a ferry, `render --markers`, the P4-04 overlays) or calls the new API starts
// with P606A_REQUIRE_R2(), which returns with a MESSAGE until the switch is on.
//
// INTEGRATION: define UNMAPPED_P606A_R2_API (uncomment the line below) once the library draws by 15; the adapter
// functions shown_land_marks and land_mark_pixel of derive/p6_06a_api_impl.hpp then compile against the real API.

// #define UNMAPPED_P606A_R2_API 1

namespace p606a_r2 {
#if defined(UNMAPPED_P606A_R2_API)
inline constexpr bool LIVE = true;
#else
inline constexpr bool LIVE = false;
#endif
}  // namespace p606a_r2

#define P606A_REQUIRE_R2()                                                                                  \
    do {                                                                                                    \
        if (!p606a_r2::LIVE) {                                                                              \
            MESSAGE("P6-06a r2 drawing not integrated (define UNMAPPED_P606A_R2_API): library drawing not compared"); \
            return;                                                                                         \
        }                                                                                                   \
    } while (false)
