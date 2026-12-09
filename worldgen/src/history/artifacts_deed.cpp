// The corrupted ruler's dark deed (spec docs/specs/p5-11b-dark-deed.md 3,
// 4): at every event 117 whose temper has deeds on, the realm commits one act,
// chosen by a keyed weighted draw (stream hist.artifacts.deed) among the acts
// its situation allows, with tyranny always possible (its act from
// hist.artifacts.deed_act). The possibility of each act is the target
// function of the subsystem that commits it (4.1), so an act found possible
// always commits; the commit goes through that subsystem's seam (4.4).
//
// Both draws are keyed (t, a, c, jkey) at the period year t of the
// corruption draw, as that draw is, so a deferred evaluation draws the same
// values. Weights are summed in int64 over the candidates in ascending code.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "artifacts_internal.hpp"
#include "conflict_internal.hpp"
#include "worldgen/core/checked.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/history/alliances.hpp"
#include "worldgen/history/artifacts.hpp"
#include "worldgen/history/conflict.hpp"
#include "worldgen/history/draw.hpp"
#include "worldgen/history/figures.hpp"
#include "worldgen/history/pantheon.hpp"
#include "worldgen/history/relations.hpp"
#include "worldgen/history/vassalage.hpp"

namespace worldgen::history {

using namespace conflict_detail;
using namespace artifacts_detail;

namespace {

constexpr std::int64_t WARLIKE_TEMPER = 1;
constexpr std::int64_t GRASPING_TEMPER = 3;

}  // namespace

void ArtifactsSubsystem::set_alliance_seams(AlliancesSubsystem* alliances) noexcept {
    alliances_ = alliances;
    allied_ = alliances;
}

// 7: the record for a warlike (1) or a grasping (3) corruption; any other
// temper has no deeds (the code default record).
const std::array<std::int64_t, DEED_COUNT>& ArtifactsSubsystem::deed_weights(std::int64_t temper) const {
    static const std::array<std::int64_t, DEED_COUNT> NONE{};
    if (temper == WARLIKE_TEMPER) {
        return tuning_.deed_weight_warlike;
    }
    if (temper == GRASPING_TEMPER) {
        return tuning_.deed_weight_grasping;
    }
    return NONE;
}

bool ArtifactsSubsystem::deeds_on(std::int64_t temper) const {
    std::int64_t sum = 0;
    for (const std::int64_t w : deed_weights(temper)) {
        sum = checked_add(sum, w);
    }
    return sum > 0;
}

// 5.3: min(n x cast_repeat_permille, cast_repeat_max_permille), n the events
// 117 and 118 of a appended so far.
std::int64_t ArtifactsSubsystem::repeat_term(std::int64_t a) const {
    const auto it = corruptions_of_.find(a);
    const std::int64_t n = it == corruptions_of_.end() ? 0 : it->second;
    return std::min(checked_mul(n, tuning_.cast_repeat_permille), tuning_.cast_repeat_max_permille);
}

// 3.2: in Q4 a successful corruption whose temper has deeds on needs a budget
// of 2 (the 117 and its deed); else its period waits, unevaluated.
bool ArtifactsSubsystem::deed_budget_ok(const StepContext& ctx, std::int64_t c, std::int64_t u, std::int64_t p) const {
    if (ctx.step() != Step::q4 || u >= p) {
        return true;
    }
    const std::int64_t warlike = floor_div(checked_mul(p, tuning_.corrupt_warlike_permille), 1000);
    const std::int64_t temper = u < warlike ? WARLIKE_TEMPER : GRASPING_TEMPER;
    return !deeds_on(temper) || ctx.quiet_events_left(c) >= 2;
}

// 4.1: whether deed d is possible for c now (read live; no draw).
bool ArtifactsSubsystem::deed_possible(const StepContext& ctx, std::int64_t c, std::int64_t d) const {
    switch (d) {
        case DEED_WAR: return conflict_ != nullptr && ctx.step() == Step::t3 && conflict_->deed_war_target(ctx, c) != 0;
        case DEED_CLAIM: return conflict_ != nullptr && conflict_->deed_claim_target(ctx, c).has_value();
        case DEED_BETRAY: return allied_ != nullptr && allied_->deed_betray_target(ctx, c) != 0;
        case DEED_EXPEL: return relations_ != nullptr && relations_->expel_target(ctx, c).has_value();
        case DEED_SUPPRESS:
            // FA-05 7 item 10 (FA-04a audit A3): suppress_target reads only the corrupted realm's own rows
            // (cult_in_ (k, c) and faith_of_[c]), so realm ends still pending in this step (another realm's
            // fall) cannot change what it finds. The realm itself has not ended: a corruption is judged only
            // for a reigning ruler of a living realm.
            if (ctx.state().civ(c).ended_year.has_value()) {
                throw FatalError("history: artifacts: a deed suppression judged for the ended realm c" +
                                 std::to_string(c));
            }
            return pantheon_ != nullptr && pantheon_->suppress_target(ctx, c) != 0;
        case DEED_EXILE: return figures_ != nullptr && figures_->exile_target(c) != 0;
        case DEED_TYRANNY: return true;
        default: return false;
    }
}

// 3.3: the first d of the candidates whose running weight exceeds u.
std::int64_t ArtifactsSubsystem::choose_deed(const StepContext& ctx, std::int64_t c, std::int64_t a,
                                             std::int64_t temper, std::int64_t t, std::int64_t jkey) const {
    if (!deeds_on(temper)) {
        return DEED_NONE;  // I5: no draw
    }
    const std::array<std::int64_t, DEED_COUNT>& w = deed_weights(temper);
    std::array<std::int64_t, DEED_COUNT> cand{};  // the weight of each candidate (0: not one)
    std::int64_t total = 0;
    for (std::size_t i = 0; i < DEED_COUNT; ++i) {
        const auto d = static_cast<std::int64_t>(i) + 1;
        if (w[i] > 0 && deed_possible(ctx, c, d)) {
            cand[i] = w[i];
            total = checked_add(total, w[i]);
        }
    }
    if (total <= 0) {
        // The data check artifacts_deed_fallback keeps tyranny >= 1 when any
        // weight is set, so tyranny is always a candidate.
        fail("history: artifacts: no deed is possible for c" + int_text(c) + " at ar" + int_text(a));
    }
    // D_at(hist.artifacts.deed; t; a, c, jkey), called directly as the
    // corruption draw is (t may lie before the step).
    const auto u = static_cast<std::int64_t>(
        pick(draw(keys_[DEED], word(t), word(a), word(c), word(jkey)), static_cast<std::uint64_t>(total)));
    std::int64_t run = 0;
    for (std::size_t i = 0; i < DEED_COUNT; ++i) {
        if (cand[i] == 0) {
            continue;
        }
        run = checked_add(run, cand[i]);
        if (run > u) {
            return static_cast<std::int64_t>(i) + 1;
        }
    }
    fail("history: artifacts: the deed draw of c" + int_text(c) + " at ar" + int_text(a) + " found no deed");
}

// 3.3: warlike 1 or 2, grasping 3 or 4 (kind 120's act).
std::int64_t ArtifactsSubsystem::choose_act(std::int64_t c, std::int64_t a, std::int64_t temper, std::int64_t t,
                                            std::int64_t jkey) const {
    const std::int64_t base = temper == WARLIKE_TEMPER ? 1 : 3;
    return base + static_cast<std::int64_t>(pick(draw(keys_[DEED_ACT], word(t), word(a), word(c), word(jkey)), 2));
}

// 4.2: the deed's event(s) through the committing subsystem's seam; every one
// cites e (the 117).
void ArtifactsSubsystem::commit(StepContext& ctx, std::int64_t d, std::int64_t c, std::int64_t a, std::int64_t e,
                                std::int64_t act) {
    const std::string refusal = "history: artifacts: deed " + int_text(d) + " of c" + int_text(c) + " at e" +
                                int_text(e) + " cannot be committed";
    if (!deed_possible(ctx, c, d)) {
        fail(refusal);
    }
    switch (d) {
        case DEED_WAR: {
            const std::int64_t b = conflict_->deed_war_target(ctx, c);
            const std::int64_t w = conflict_->deed_declare(ctx, c, b);
            // L-B9: the war is answered in its own step, alliances first.
            if (allied_ != nullptr) {
                allied_->answer_declaration(ctx, w, true);
            }
            if (vassalage_ != nullptr) {  // FA-01 12: the vassals' calls, after the allies'
                vassalage_->answer_declaration(ctx, w);
            }
            figures_->answer_declaration(ctx, w);
            break;
        }
        case DEED_CLAIM: {
            const std::optional<std::pair<std::int64_t, std::int64_t>> target = conflict_->deed_claim_target(ctx, c);
            (void)conflict_->deed_claim(ctx, c, target->first, target->second, e);
            break;
        }
        case DEED_BETRAY:
            (void)allied_->deed_betray(ctx, c, allied_->deed_betray_target(ctx, c), e, tuning_.deed_betray_grudge);
            break;
        case DEED_EXPEL: {
            const std::optional<std::pair<std::int64_t, std::int64_t>> target = relations_->expel_target(ctx, c);
            (void)relations_->deed_expel(ctx, target->first, target->second, e);
            break;
        }
        case DEED_SUPPRESS: (void)pantheon_->deed_suppress(ctx, pantheon_->suppress_target(ctx, c), c, e); break;
        case DEED_EXILE: (void)figures_->deed_exile(ctx, c, figures_->exile_target(c), e); break;
        case DEED_TYRANNY: tyranny(ctx, c, a, e, act); break;
        default: fail(refusal);
    }
    stats_.deeds[static_cast<std::size_t>(d - 1)] += 1;
}

// 6.1 kind 120: at seat(c) and its region, else c's home region with no
// settlement; the ruler is the reign's figure (named by corrupt_reign when
// name_rulers is true).
void ArtifactsSubsystem::tyranny(StepContext& ctx, std::int64_t c, std::int64_t a, std::int64_t e, std::int64_t act) {
    const std::int64_t seat = seat_of(c);
    const std::int64_t region = seat != 0 ? ctx.state().settlement(seat).region : ctx.state().civ(c).home_region;
    EventSpec spec = point_event(ctx, "tyranny", region, seat);
    spec.participants = {civ_role("civilization", c)};
    if (const std::int64_t ruler = figures_->reign_brief(c).figure; ruler != 0) {
        spec.participants.push_back(figure_role("ruler", ruler));
    }
    spec.participants.push_back(artifact_role(a));
    spec.values = {act};
    spec.causes = {e};
    (void)ctx.append(spec);
}

}  // namespace worldgen::history
