// lint-selftest-path: worldgen/src/history/selftest_local_chance.cpp
// Self-test snippet: history-local-chance (FA-05 7 item 6). The chance tests
// of P3-05 3.3 live only in chance.hpp; a local copy is reported. Not compiled.
#include "chance.hpp"
#include "worldgen/history/draw.hpp"

namespace worldgen::history {

namespace {

bool chance_pm(std::uint64_t u, std::int64_t p) {  // expect: history-local-chance
    constexpr std::int64_t one_raw = std::int64_t{1} << 32;
    const std::int64_t raw = std::min(one_raw, floor_div(checked_mul(std::max<std::int64_t>(0, p), one_raw), 1000));
    return chance(u, Fx::from_raw(raw));  // expect: history-local-chance
}

inline bool chance_scaled(std::uint64_t u, std::int64_t p, std::int64_t scale) noexcept {  // expect: history-local-chance
    return history::chance(u, Fx::from_raw(p * scale));  // expect: history-local-chance
}

}  // namespace

bool other(std::uint64_t u, std::int64_t p) {
    const auto chance_ppm = [](std::uint64_t v, std::int64_t q) { return v < static_cast<std::uint64_t>(q); };  // expect: history-local-chance
    return chance_ppm(u, p);
}

// Allowed: the shared helpers, a wrapper that calls chance_scaled, members,
// declarations, other names, and the words in comments and literals.
using chance_detail::chance_pm;
bool chance_ppb(std::uint64_t u, std::int64_t p) {
    return chance_detail::chance_scaled(u, p, 1000000000);
}
bool chance_ppm(std::uint64_t u, std::int64_t p);
bool uses(std::uint64_t u, std::int64_t p, Gauge& r) {
    const auto chance_of = [&](std::int64_t x) { return x * p; };
    const char* text = "bool chance_pm(u, p) { return chance(u, x); }";  // chance( in a comment
    return chance_pm(u, p) && chance_detail::chance_ppm(u, chance_of(2)) && r.chance(u) && text != nullptr;
}

}  // namespace worldgen::history
