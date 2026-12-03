#pragma once

// Vassalage (spec docs/specs/fa-01-vassalage.md): a beaten or threatened
// realm submits to a stronger one and becomes its vassal; it pays tribute in
// people, answers its overlord's calls to war, may be protected by it, and
// may rebel in a war of independence; a bond also ends when the overlord
// falls, weakens, releases it, takes it wholly into its realm or lets it go
// as its bloc grows too great.
//
// VassalageSubsystem runs in steps T2, T6 and Q4 after AlliancesSubsystem
// (2.1). It is conflict's VassalView and VassalTerms (2.3). Keyed draws only
// (streams hist.vassalage.*); integer arithmetic only; members hold ids. It
// changes State only through open_relation and close_relation (kind
// vassal) and the conflict seams of 2.3.

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/data/content.hpp"
#include "worldgen/history/conflict.hpp"
#include "worldgen/history/engine.hpp"
#include "worldgen/history/figures_view.hpp"
#include "worldgen/history/peoples.hpp"

namespace worldgen::history {

class AlliancesSubsystem;
class RelationsSubsystem;

// A temper record {steady, warlike, peaceable, grasping, just} (1).
using TemperRecord = std::array<std::int64_t, 5>;

// Definition history.vassalage (13.2), field for field. The defaults are the
// code default of a hand-made tuning: every rule off (invariant I0).
struct VassalageTuning {
    std::int64_t vassals_max = 0;
    std::int64_t submit_permille = 0, submit_force_permille = 1000;
    std::int64_t submit_min_disposition = -1000, submit_full_disposition = 1000, submit_disposition_floor = 1000;
    TemperRecord submit_temper_overlord{1000, 1000, 1000, 1000, 1000};
    TemperRecord submit_temper_vassal{1000, 1000, 1000, 1000, 1000};
    std::int64_t submit_max_permille = 1000;
    std::int64_t threat_permille = 0, threat_force_permille = 1000;
    std::int64_t tribute_years = 50, tribute_permille = 0;
    TemperRecord tribute_temper{1000, 1000, 1000, 1000, 1000};
    std::int64_t call_defend_permille = 0, call_attack_permille = 0;
    std::int64_t call_weary_years = 0, call_weary_permille = 1000, call_busy_permille = 0;
    TemperRecord call_temper{1000, 1000, 1000, 1000, 1000};
    std::int64_t call_cold_floor = 1000, forfeit_permille = 0, refuse_grudge = 0, defiance_max = 0;
    std::int64_t protect_permille = 0;
    TemperRecord protect_temper{1000, 1000, 1000, 1000, 1000};
    std::int64_t vassal_wars_max = 2, abandoned_years = 0;
    std::int64_t rebel_permille = 0, rebel_max_permille = 1000, rebel_min_years = 0, rebel_bar_years = 0;
    std::int64_t rebel_force_permille = 1000, rebel_strength_cap = 1000, rebel_busy_permille = 1000;
    std::int64_t rebel_hate_permille = 0, rebel_abandoned_permille = 1000;
    TemperRecord rebel_temper{1000, 1000, 1000, 1000, 1000};
    TemperRecord rebel_overlord_temper{1000, 1000, 1000, 1000, 1000};
    std::int64_t weak_force_permille = 0, weak_years = 100;
    std::int64_t release_permille = 0, release_min_years = 0, release_min_disposition = 0;
    TemperRecord release_temper{1000, 1000, 1000, 1000, 1000};
    std::int64_t absorb_permille = 0, absorb_min_years = 0, absorb_force_permille = 0, absorb_min_disposition = 0;
    TemperRecord absorb_temper{1000, 1000, 1000, 1000, 1000};
    std::int64_t submit_memory = 0, join_memory = 0, refuse_memory = 0, rebel_memory = 0, release_memory = 0;
    // FA-01a 3.1 (optional fields, absent = 0).
    std::int64_t rebel_defiant_permille = 0, call_resent_years = 0, release_reason_years = 0;

    friend bool operator==(const VassalageTuning&, const VassalageTuning&) = default;
};

// The loaded definition. FatalError "history: tuning: the content has no
// definition history.vassalage" when it is absent.
[[nodiscard]] VassalageTuning vassalage_tuning_from(const data::ContentSet& content);

// 1: the factor chain, p = min(10^6, p x f div 1000) for each factor in
// order, then min(p, cap). Fatal on a negative base or factor.
[[nodiscard]] std::int64_t factor_chain(std::int64_t base, std::span<const std::int64_t> factors, std::int64_t cap);

// 14.1: the codes of vassal_freed's `how`.
enum class FreedHow : std::int64_t {
    won = 0,
    truce = 1,
    overlord_fell = 2,
    overlord_submitted = 3,
    overlord_weak = 4,
    released = 5,
    let_go = 6
};

// Counts for the calibration sweep: not stored in the world.
struct VassalageStats {
    std::int64_t submitted = 0, submitted_war = 0, submitted_threat = 0;
    std::int64_t tribute_events = 0, tribute_people = 0, forfeits = 0;
    std::int64_t calls_joined = 0, calls_refused = 0, calls_excused = 0;
    std::int64_t protected_calls = 0, protection_refused = 0;
    std::int64_t rebellions = 0, rebellions_won = 0, rebellions_truce = 0, rebellions_lost = 0;
    std::array<std::int64_t, 7> freed{};  // by how
    std::int64_t absorbed = 0, ceded_submission = 0, ceded_defiance = 0;
};

class VassalageSubsystem final : public Subsystem, public VassalView, public VassalTerms {
public:
    VassalageSubsystem(PeoplesSubsystem& peoples, ConflictSubsystem& conflict, AlliancesSubsystem& alliances,
                       RelationsSubsystem& relations, const data::ContentSet& content);
    // Test seam: a hand-made tuning.
    VassalageSubsystem(PeoplesSubsystem& peoples, ConflictSubsystem& conflict, AlliancesSubsystem& alliances,
                       RelationsSubsystem& relations, VassalageTuning tuning);
    VassalageSubsystem(const VassalageSubsystem&) = delete;
    VassalageSubsystem& operator=(const VassalageSubsystem&) = delete;

    // The figures (set once by the stage; nullptr: no temper, every record's steady).
    void set_figures(const FigureView* figures) noexcept { figures_ = figures; }

    [[nodiscard]] std::span<const Step> steps() const override;  // T2, T6, Q4
    void run(StepContext& context) override;

    // VassalView (2.3).
    [[nodiscard]] std::int64_t overlord(std::int64_t c) const override;
    [[nodiscard]] std::span<const std::int64_t> vassals(std::int64_t c) const override;
    [[nodiscard]] std::int64_t bond_event(std::int64_t vassal) const override;

    // VassalTerms (2.3).
    [[nodiscard]] bool submits(const StepContext& context, std::int64_t war, std::int64_t winner,
                               std::int64_t loser) const override;
    [[nodiscard]] std::vector<std::pair<std::int64_t, std::int64_t>> submit_budget(
        const StepContext& context, std::int64_t vassal, std::int64_t overlord) const override;
    void submit(StepContext& context, std::int64_t vassal, std::int64_t overlord, std::int64_t how,
                std::int64_t cause) override;
    void rebellion_ended(StepContext& context, std::int64_t war, std::int64_t winner, std::int64_t end_event) override;

    // 12: 4.2 and 4.3 now, for a war declared outside conflict's T2; the war
    // is not read again from the log.
    void answer_declaration(StepContext& context, std::int64_t war);

    [[nodiscard]] const VassalageTuning& tuning() const noexcept { return tuning_; }
    [[nodiscard]] const VassalageStats& stats() const noexcept { return stats_; }

private:
    struct Bond {
        std::int64_t overlord = 0, since = 0, event = 0, next_tribute = 0;
        std::int64_t weak_since = 0, defiance = 0, abandoned_until = 0, abandoned_war = 0, barred_until = 0;
        // FA-01a 1.7: counted refusals since the bond or its last lost rebellion, the last of
        // them, and the last vassal_joined_war of the bond.
        std::int64_t refusals = 0, last_refusal = 0, last_service = 0;
        // The last overlord_defended of the bond (reading R-2 of the FA-01a notes).
        std::int64_t last_defended = 0;
        bool closed = false;  // 6.1: the overlord fell; the vassal_freed waits for a quiet step's budget
    };

    void prepare(const StepContext& context);
    [[nodiscard]] std::uint64_t key(const StepContext& context, std::string_view stream) const;
    [[nodiscard]] bool free_civ(const StepContext& context, std::int64_t civ) const;
    [[nodiscard]] std::int64_t temper(std::int64_t civ) const;
    [[nodiscard]] static std::int64_t record(const TemperRecord& r, std::int64_t temper) noexcept;
    [[nodiscard]] std::int64_t force(const StepContext& context, std::int64_t civ) const;
    [[nodiscard]] std::int64_t d(const StepContext& context, std::int64_t x, std::int64_t y) const;
    [[nodiscard]] std::int64_t race_of(const StepContext& context, std::int64_t civ) const;
    [[nodiscard]] std::int64_t seat_region(const StepContext& context, std::int64_t civ) const;
    [[nodiscard]] std::int64_t bloc_share(const StepContext& context, std::int64_t c) const;
    [[nodiscard]] bool bloc_ok(const StepContext& context, std::int64_t overlord, std::int64_t vassal) const;
    [[nodiscard]] std::int64_t f_disp(std::int64_t disposition) const;
    [[nodiscard]] bool budget(const StepContext& context, std::int64_t civ, std::int64_t n) const;
    [[nodiscard]] std::int64_t vassal_count(std::int64_t c) const;
    [[nodiscard]] bool live_bond(std::int64_t v) const;
    // FA-01a 1.1: the bond is abandoned at the current year.
    [[nodiscard]] bool abandoned(const StepContext& context, const Bond& b) const;
    [[nodiscard]] std::int64_t telling(std::size_t kind_index) noexcept;
    void rebuild();
    void open_bond(StepContext& context, std::int64_t v, std::int64_t o, std::int64_t event);
    // 126 of the bond of v with `how` and causes; closes the row (when open) and drops the bond.
    std::int64_t free_vassal(StepContext& context, std::int64_t v, FreedHow how, std::vector<std::int64_t> causes);
    void close_row(StepContext& context, std::int64_t v, std::int64_t o, std::int64_t event);

    // Rules (2.1).
    void housekeeping(StepContext& context);
    void read_log(StepContext& context);
    void answer(StepContext& context, std::int64_t war);
    void protection(StepContext& context, std::int64_t war, std::int64_t a, std::int64_t b);
    void call(StepContext& context, std::int64_t war, std::int64_t v, std::int64_t side, std::int64_t partner,
              std::int64_t enemy);
    void refusal(StepContext& context, std::int64_t war, std::int64_t v, std::int64_t partner, std::int64_t enemy,
                 std::int64_t motive, std::int64_t weary_event);
    void rebellions(StepContext& context);
    void tribute(StepContext& context);
    void weak_overlords(StepContext& context);
    void releases(StepContext& context);
    void absorptions(StepContext& context);
    void threats(StepContext& context);
    void shedding(StepContext& context);
    [[nodiscard]] std::int64_t population(const StepContext& context, std::int64_t civ) const;

    ConflictSubsystem& conflict_;
    AlliancesSubsystem& alliances_;
    RelationsSubsystem& relations_;
    const FigureView* figures_ = nullptr;
    VassalageTuning tuning_;
    bool prepared_ = false;
    std::int64_t intensity_ = 1000;

    std::map<std::int64_t, Bond> bonds_;                            // by vassal
    std::map<std::int64_t, std::vector<std::int64_t>> vassals_of_;  // ascending, rebuilt at each change
    std::set<std::int64_t> answered_;                               // 12: wars answered early
    std::int64_t cursor_ = 1;
    std::array<std::int64_t, 8> told_{};                            // kinds 121 to 128: events written
    VassalageStats stats_;
};

}  // namespace worldgen::history
