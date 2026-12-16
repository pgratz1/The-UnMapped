// lint-selftest-path: worldgen/src/derive/selftest_derive.cpp
// Self-test snippet: scanned as derivation library code (spec P6-03 12:
// keyed draws only, stream 162 for the routes). The sequential generator is
// banned here as in history code (rule history-sequential-rng, extended to
// DERIVE_DIRS by the P6-03 delta audit). Not compiled.
#include "worldgen/core/rng.hpp"  // expect: history-sequential-rng
#include "worldgen/history/draw.hpp"

namespace worldgen::derive {

std::int64_t bad_offset(std::uint64_t key, std::uint64_t x) {
    Rng rng(key);  // expect: history-sequential-rng
    const std::uint64_t b = splitmix64_next(x);  // expect: history-sequential-rng
    return static_cast<std::int64_t>(rng.next() ^ b);
}

// Allowed: the keyed draws of stream 162 (the wander lattice and the side
// points), and names that merely contain the letters.
std::uint64_t good_offset(std::uint64_t key, std::uint64_t ax, std::uint64_t ay) {
    const std::uint64_t mag = history::pick(history::draw(key, 1U, ax, ay, 0U), 7U);
    const std::uint64_t side = history::pick(history::draw(key, 1U, ax, ay, 1U), 2U);
    const char* text = "Rng rng(key)";  // Rng only in a literal and this comment
    std::uint64_t RngSteps = 0;
    return mag + side + RngSteps + (text != nullptr ? 1U : 0U);
}

}  // namespace worldgen::derive
