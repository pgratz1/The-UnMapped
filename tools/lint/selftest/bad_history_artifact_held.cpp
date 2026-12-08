// lint-selftest-path: worldgen/src/history/selftest_artifact_held.cpp
// Self-test snippet: scanned as history library code (P3-04 6.9, P5-11 6.10).
// ArtifactsSubsystem keeps its artifacts in the member vector artifacts_,
// grown by try_make, and each artifact's holdings in the vector holdings,
// grown by open and move and so by every move of 6.7; an Artifact& or a
// Holding& must not be used after such a call in the same block. Not compiled.
#include "worldgen/history/artifacts.hpp"

namespace worldgen::history {

bool ArtifactsSubsystem::try_make(StepContext& ctx, std::int64_t e, const ArtifactOccasion& o, std::int64_t c) {
    (void)ctx;
    (void)e;
    (void)o;
    (void)c;
    artifacts_.push_back(Artifact{});
    return true;
}

void ArtifactsSubsystem::move(std::int64_t id, std::int64_t year, std::int64_t event, Holding h) {
    Artifact& a = artifact(id);
    a.holdings.push_back(h);
    (void)year;
    (void)event;
}

void ArtifactsSubsystem::bad_artifacts(StepContext& ctx, std::int64_t e, const ArtifactOccasion& o, std::int64_t id) {
    const Artifact& a = artifact(id);  // expect: history-member-held-reference
    (void)try_make(ctx, e, o, 1);
    (void)a.civ;

    const Holding& h = open_holding(id);  // expect: history-member-held-reference
    move(id, 0, e, Holding{});
    (void)h.state;

    auto& last = open_holding(id);  // expect: history-member-held-reference
    move(id, 0, e, Holding{});
    (void)last.event;
}

// Allowed: the fields copied first; the reference unused after the move;
// an Artifact& held across a move (move grows holdings, not artifacts_).
void ArtifactsSubsystem::good_artifacts(std::int64_t e, std::int64_t id) {
    const Holding before = open_holding(id);
    move(id, 0, e, Holding{});
    (void)before.state;
    const Holding& h = open_holding(id);
    const std::int64_t state = h.state;
    move(id, 0, e, Holding{});
    (void)state;
    const Artifact& a = artifact(id);
    move(id, 0, e, Holding{});
    (void)a.civ;
}

}  // namespace worldgen::history
