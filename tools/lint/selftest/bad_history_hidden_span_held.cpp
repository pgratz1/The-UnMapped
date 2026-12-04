// lint-selftest-path: worldgen/src/history/selftest_hidden_span_held.cpp
// Self-test snippet: scanned as history library code (P3-04 6.9, FA-02
// 2.2). PantheonSubsystem::hidden_in(u) returns a std::span into
// hidden_by_settlement_[u], which rebuild_hidden_index() clears at every
// change of a hidden row; a span kept across a call that rebuilds (directly
// or through close_hidden) reads freed memory. Not compiled.
#include "worldgen/history/pantheon.hpp"

namespace worldgen::history {

void PantheonSubsystem::rebuild_hidden_index() {
    hidden_by_settlement_.clear();
}

void PantheonSubsystem::close_hidden(StepContext& ctx, std::int64_t k, std::int64_t u, std::int64_t event) {
    (void)ctx;
    (void)event;
    hidden_.erase({k, u});
    rebuild_hidden_index();
}

void PantheonSubsystem::bad_spans(StepContext& ctx, std::int64_t u) {
    const std::span<const std::int64_t> here = hidden_in(u);  // expect: history-member-held-reference
    close_hidden(ctx, 1, u, 9);
    (void)here.size();

    const auto list = hidden_in(u);  // expect: history-member-held-reference
    rebuild_hidden_index();
    (void)list.front();

    std::span<const std::int64_t> s = this->hidden_in(u);  // expect: history-member-held-reference
    hidden_by_settlement_.clear();
    (void)s.back();
}

// Allowed: copied into a vector before the call; re-fetched after it; a
// range-for over hidden_in(.
void PantheonSubsystem::good_spans(StepContext& ctx, std::int64_t u) {
    const std::span<const std::int64_t> here = hidden_in(u);
    const std::vector<std::int64_t> ks(here.begin(), here.end());
    for (const std::int64_t k : ks) {
        close_hidden(ctx, k, u, 9);
    }
    const std::span<const std::int64_t> again = hidden_in(u);
    (void)again.size();
    for (const std::int64_t k : hidden_in(u)) {
        (void)k;
    }
}

}  // namespace worldgen::history
