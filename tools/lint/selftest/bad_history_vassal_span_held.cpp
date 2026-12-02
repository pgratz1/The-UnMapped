// lint-selftest-path: worldgen/src/history/selftest_vassal_span_held.cpp
// Self-test snippet: scanned as history library code (P3-04 6.9, FA-01
// 19). VassalageSubsystem::vassals(c) returns a std::span into
// vassals_of_[c], which rebuild() clears at every change of a bond; a span
// kept across a call that rebuilds (directly or through free_vassal) reads
// freed memory. Not compiled.
#include "worldgen/history/vassalage.hpp"

namespace worldgen::history {

void VassalageSubsystem::rebuild() {
    vassals_of_.clear();
}

std::int64_t VassalageSubsystem::free_vassal(StepContext& ctx, std::int64_t v) {
    (void)ctx;
    bonds_.erase(v);
    rebuild();
    return 0;
}

void VassalageSubsystem::bad_spans(StepContext& ctx, std::int64_t o) {
    const std::span<const std::int64_t> own = vassals(o);  // expect: history-member-held-reference
    (void)free_vassal(ctx, 3);
    (void)own.size();

    const auto list = vassals(o);  // expect: history-member-held-reference
    rebuild();
    (void)list.front();

    std::span<const std::int64_t> s = this->vassals(o);  // expect: history-member-held-reference
    vassals_of_.clear();
    (void)s.back();
}

// Allowed: copied into a vector before the call; re-fetched after it; the
// span unused after it; a range-for over vassals(.
void VassalageSubsystem::good_spans(StepContext& ctx, std::int64_t o) {
    const std::span<const std::int64_t> own = vassals(o);
    const std::vector<std::int64_t> freed(own.begin(), own.end());
    for (const std::int64_t u : freed) {
        (void)free_vassal(ctx, u);
    }
    (void)free_vassal(ctx, 4);
    const std::span<const std::int64_t> again = vassals(o);
    (void)again.size();
    for (const std::int64_t v : vassals(o)) {
        (void)v;
    }
}

}  // namespace worldgen::history
