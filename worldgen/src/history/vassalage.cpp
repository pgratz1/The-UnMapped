// Vassalage (spec docs/specs/fa-01-vassalage.md sections 1 to 8).
//
// P3-04 6.9 as 2.3 states it: every loop runs over ids taken before it
// (bonds by vassal ascending, claims by (a, b), declarations by event id);
// members are re-read by id after each append; members hold ids only; every
// draw is keyed by ids stored in the world and a year.

#include "worldgen/history/vassalage.hpp"

#include <algorithm>
#include <array>
#include <initializer_list>
#include <map>
#include <string>
#include <utility>

#include "conflict_internal.hpp"
#include "worldgen/core/checked.hpp"
#include "worldgen/core/hash.hpp"
#include "worldgen/core/streams.hpp"
#include "worldgen/data/schema.hpp"
#include "worldgen/history/alliances.hpp"
#include "worldgen/history/draw.hpp"
#include "worldgen/history/relations.hpp"

namespace worldgen::history {

using namespace conflict_detail;

namespace {

constexpr std::array<Step, 3> STEPS = {Step::t2, Step::t6, Step::q4};

// Index of told_ for kinds 121 to 128.
constexpr std::size_t K_SUBMITTED = 0;
constexpr std::size_t K_TRIBUTE = 1;
constexpr std::size_t K_JOINED = 2;
constexpr std::size_t K_REFUSED = 3;
constexpr std::size_t K_REBELLED = 4;
constexpr std::size_t K_FREED = 5;
constexpr std::size_t K_ABSORBED = 6;
constexpr std::size_t K_DEFENDED = 7;

constexpr std::int64_t CHAIN_BOUND = 1000000;

RelationKey vassal_key(std::int64_t v, std::int64_t o) {
    return civ_relation(v, o, "vassal");
}

std::vector<std::int64_t> sorted_unique(std::vector<std::int64_t> v) {
    v.erase(std::remove(v.begin(), v.end(), std::int64_t{0}), v.end());
    std::stable_sort(v.begin(), v.end());
    v.erase(std::unique(v.begin(), v.end()), v.end());
    return v;
}

TemperRecord temper_record(const data::Record& r, std::string_view name) {
    const data::Record& t = r.get_record(name);
    return TemperRecord{t.get_int("steady"), t.get_int("warlike"), t.get_int("peaceable"), t.get_int("grasping"),
                        t.get_int("just")};
}

// FA-01a 3.1: an optional integer field (absent = 0).
std::int64_t optional_int(const data::Record& r, std::string_view name) {
    const data::Value* v = r.find(name);
    return v != nullptr ? v->as_int() : 0;
}

std::int64_t chain(std::int64_t base, std::initializer_list<std::int64_t> factors, std::int64_t cap) {
    return factor_chain(base, std::span<const std::int64_t>(factors.begin(), factors.size()), cap);
}

}  // namespace

// --- Tuning (13.2) ----------------------------------------------------------------------------------

VassalageTuning vassalage_tuning_from(const data::ContentSet& content) {
    const data::Definition* d = content.find(data::HISTORY_KIND, data::HISTORY_VASSALAGE_ID);
    if (d == nullptr) {
        fail("history: tuning: the content has no definition history.vassalage");
    }
    const data::Record& r = d->record;
    VassalageTuning t;
    t.vassals_max = r.get_int("vassals_max");
    t.submit_permille = r.get_int("submit_permille");
    t.submit_force_permille = r.get_int("submit_force_permille");
    t.submit_min_disposition = r.get_int("submit_min_disposition");
    t.submit_full_disposition = r.get_int("submit_full_disposition");
    t.submit_disposition_floor = r.get_int("submit_disposition_floor");
    t.submit_temper_overlord = temper_record(r, "submit_temper_overlord");
    t.submit_temper_vassal = temper_record(r, "submit_temper_vassal");
    t.submit_max_permille = r.get_int("submit_max_permille");
    t.threat_permille = r.get_int("threat_permille");
    t.threat_force_permille = r.get_int("threat_force_permille");
    t.tribute_years = r.get_int("tribute_years");
    t.tribute_permille = r.get_int("tribute_permille");
    t.tribute_temper = temper_record(r, "tribute_temper");
    t.call_defend_permille = r.get_int("call_defend_permille");
    t.call_attack_permille = r.get_int("call_attack_permille");
    t.call_weary_years = r.get_int("call_weary_years");
    t.call_weary_permille = r.get_int("call_weary_permille");
    t.call_busy_permille = r.get_int("call_busy_permille");
    t.call_temper = temper_record(r, "call_temper");
    t.call_cold_floor = r.get_int("call_cold_floor");
    t.forfeit_permille = r.get_int("forfeit_permille");
    t.refuse_grudge = r.get_int("refuse_grudge");
    t.defiance_max = r.get_int("defiance_max");
    t.protect_permille = r.get_int("protect_permille");
    t.protect_temper = temper_record(r, "protect_temper");
    t.vassal_wars_max = r.get_int("vassal_wars_max");
    t.abandoned_years = r.get_int("abandoned_years");
    t.rebel_permille = r.get_int("rebel_permille");
    t.rebel_max_permille = r.get_int("rebel_max_permille");
    t.rebel_min_years = r.get_int("rebel_min_years");
    t.rebel_bar_years = r.get_int("rebel_bar_years");
    t.rebel_force_permille = r.get_int("rebel_force_permille");
    t.rebel_strength_cap = r.get_int("rebel_strength_cap");
    t.rebel_busy_permille = r.get_int("rebel_busy_permille");
    t.rebel_hate_permille = r.get_int("rebel_hate_permille");
    t.rebel_abandoned_permille = r.get_int("rebel_abandoned_permille");
    t.rebel_temper = temper_record(r, "rebel_temper");
    t.rebel_overlord_temper = temper_record(r, "rebel_overlord_temper");
    t.weak_force_permille = r.get_int("weak_force_permille");
    t.weak_years = r.get_int("weak_years");
    t.release_permille = r.get_int("release_permille");
    t.release_min_years = r.get_int("release_min_years");
    t.release_min_disposition = r.get_int("release_min_disposition");
    t.release_temper = temper_record(r, "release_temper");
    t.absorb_permille = r.get_int("absorb_permille");
    t.absorb_min_years = r.get_int("absorb_min_years");
    t.absorb_force_permille = r.get_int("absorb_force_permille");
    t.absorb_min_disposition = r.get_int("absorb_min_disposition");
    t.absorb_temper = temper_record(r, "absorb_temper");
    t.submit_memory = r.get_int("submit_memory");
    t.join_memory = r.get_int("join_memory");
    t.refuse_memory = r.get_int("refuse_memory");
    t.rebel_memory = r.get_int("rebel_memory");
    t.release_memory = r.get_int("release_memory");
    t.rebel_defiant_permille = optional_int(r, "rebel_defiant_permille");
    t.call_resent_years = optional_int(r, "call_resent_years");
    t.release_reason_years = optional_int(r, "release_reason_years");
    return t;
}

std::int64_t factor_chain(std::int64_t base, std::span<const std::int64_t> factors, std::int64_t cap) {
    if (base < 0) {
        fail("history: vassalage: factor chain base " + int_text(base) + " is negative");
    }
    std::int64_t p = base;
    for (const std::int64_t f : factors) {
        if (f < 0) {
            fail("history: vassalage: factor " + int_text(f) + " is negative");
        }
        p = std::min(CHAIN_BOUND, floor_div(checked_mul(p, f), 1000));
    }
    return std::min(p, cap);
}

// --- Setup -------------------------------------------------------------------------------------------

VassalageSubsystem::VassalageSubsystem(PeoplesSubsystem& peoples, ConflictSubsystem& conflict,
                                       AlliancesSubsystem& alliances, RelationsSubsystem& relations,
                                       const data::ContentSet& content)
    : VassalageSubsystem(peoples, conflict, alliances, relations, vassalage_tuning_from(content)) {}

VassalageSubsystem::VassalageSubsystem(PeoplesSubsystem& /*peoples*/, ConflictSubsystem& conflict,
                                       AlliancesSubsystem& alliances, RelationsSubsystem& relations,
                                       VassalageTuning tuning)
    : conflict_(conflict), alliances_(alliances), relations_(relations), tuning_(tuning) {
    if (tuning_.tribute_years < 1 || tuning_.weak_years < 1 || tuning_.submit_force_permille < 1 ||
        tuning_.threat_force_permille < 1 || tuning_.rebel_force_permille < 1) {
        fail("history: vassalage: a divisor of the tuning is below 1");
    }
}

std::span<const Step> VassalageSubsystem::steps() const {
    return STEPS;
}

void VassalageSubsystem::prepare(const StepContext& ctx) {
    if (prepared_) {
        return;
    }
    const PeoplesTuning pt = peoples_tuning_from(ctx.content());
    switch (ctx.inputs().params.event_intensity) {
        case data::EventIntensity::calm: intensity_ = pt.intensity_calm; break;
        case data::EventIntensity::normal: intensity_ = pt.intensity_normal; break;
        case data::EventIntensity::turbulent: intensity_ = pt.intensity_turbulent; break;
    }
    prepared_ = true;
}

std::uint64_t VassalageSubsystem::key(const StepContext& ctx, std::string_view stream) const {
    return stream_key(ctx.inputs().seed, stream);
}

// --- Reads -------------------------------------------------------------------------------------------

bool VassalageSubsystem::free_civ(const StepContext& ctx, std::int64_t civ) const {
    if (civ < 1 || civ > civ_count(ctx.state())) {
        return false;
    }
    const Civilization& c = ctx.state().civ(civ);
    return !c.ended_year && ctx.visible(c) && !conflict_.lying_low(ctx, civ);
}

std::int64_t VassalageSubsystem::temper(std::int64_t civ) const {
    return figures_ != nullptr ? figures_->temper(civ) : -1;
}

std::int64_t VassalageSubsystem::record(const TemperRecord& r, std::int64_t temper) noexcept {
    return temper >= 0 && temper <= 4 ? r[static_cast<std::size_t>(temper)] : r[0];
}

std::int64_t VassalageSubsystem::force(const StepContext& ctx, std::int64_t civ) const {
    return conflict_.force(ctx, civ);
}

std::int64_t VassalageSubsystem::d(const StepContext& ctx, std::int64_t x, std::int64_t y) const {
    return conflict_.disposition_of(ctx, x, y);
}

std::int64_t VassalageSubsystem::race_of(const StepContext& ctx, std::int64_t civ) const {
    return ctx.state().civ(civ).race;
}

std::int64_t VassalageSubsystem::seat_region(const StepContext& ctx, std::int64_t civ) const {
    const Civilization& c = ctx.state().civ(civ);
    return c.capital != 0 ? ctx.state().settlement(c.capital).region : c.home_region;
}

std::int64_t VassalageSubsystem::bloc_share(const StepContext& ctx, std::int64_t c) const {
    std::int64_t sum = 0;
    for (const std::int64_t m : bloc_members(&alliances_, this, c)) {
        sum = checked_add(sum, conflict_.share(ctx, m));
    }
    return std::min<std::int64_t>(1000, sum);
}

// 7.2: bs(W) + s(L) <= bloc_share_max.
bool VassalageSubsystem::bloc_ok(const StepContext& ctx, std::int64_t overlord, std::int64_t vassal) const {
    return checked_add(bloc_share(ctx, overlord), conflict_.share(ctx, vassal)) <= alliances_.tuning().bloc_share_max;
}

std::int64_t VassalageSubsystem::f_disp(std::int64_t disposition) const {
    const std::int64_t span =
        std::max<std::int64_t>(1, tuning_.submit_full_disposition - tuning_.submit_min_disposition);
    const std::int64_t w = std::clamp<std::int64_t>(
        floor_div(checked_mul(disposition - tuning_.submit_min_disposition, 1000), span), 0, 1000);
    return tuning_.submit_disposition_floor +
           floor_div(checked_mul(1000 - tuning_.submit_disposition_floor, w), 1000);
}

bool VassalageSubsystem::budget(const StepContext& ctx, std::int64_t civ, std::int64_t n) const {
    return ctx.step() != Step::q4 || ctx.quiet_events_left(civ) >= n;
}

std::int64_t VassalageSubsystem::vassal_count(std::int64_t c) const {
    return static_cast<std::int64_t>(vassals(c).size());
}

bool VassalageSubsystem::live_bond(std::int64_t v) const {
    const auto it = bonds_.find(v);
    return it != bonds_.end() && !it->second.closed;
}

bool VassalageSubsystem::abandoned(const StepContext& ctx, const Bond& b) const {
    return b.abandoned_war != 0 && (conflict_.war_open(b.abandoned_war) || ctx.year() <= b.abandoned_until);
}

std::int64_t VassalageSubsystem::telling(std::size_t kind_index) noexcept {
    const std::int64_t n = told_[kind_index];
    told_[kind_index] = n + 1;
    return n % 3;
}

std::int64_t VassalageSubsystem::population(const StepContext& ctx, std::int64_t civ) const {
    return conflict_.seen_population(ctx, civ);
}

// --- VassalView ---------------------------------------------------------------------------------------

std::int64_t VassalageSubsystem::overlord(std::int64_t c) const {
    const auto it = bonds_.find(c);
    return it != bonds_.end() && !it->second.closed ? it->second.overlord : 0;
}

std::span<const std::int64_t> VassalageSubsystem::vassals(std::int64_t c) const {
    const auto it = vassals_of_.find(c);
    if (it == vassals_of_.end()) {
        return {};
    }
    return it->second;
}

std::int64_t VassalageSubsystem::bond_event(std::int64_t vassal) const {
    const auto it = bonds_.find(vassal);
    return it != bonds_.end() && !it->second.closed ? it->second.event : 0;
}

void VassalageSubsystem::rebuild() {
    vassals_of_.clear();
    for (const auto& [v, b] : bonds_) {  // ascending vassal
        if (!b.closed) {
            vassals_of_[b.overlord].push_back(v);
        }
    }
}

// --- Bonds --------------------------------------------------------------------------------------------

void VassalageSubsystem::open_bond(StepContext& ctx, std::int64_t v, std::int64_t o, std::int64_t event) {
    Bond b;
    b.overlord = o;
    b.since = ctx.year();
    b.event = event;
    b.next_tribute = checked_add(ctx.year(), tuning_.tribute_years);
    b.weak_since = -1;
    bonds_[v] = b;
    rebuild();
}

void VassalageSubsystem::close_row(StepContext& ctx, std::int64_t v, std::int64_t o, std::int64_t event) {
    const RelationKey k = vassal_key(v, o);
    if (ctx.state().relations().count(k) != 0) {
        ctx.state().close_relation(k, event);
    }
}

std::int64_t VassalageSubsystem::free_vassal(StepContext& ctx, std::int64_t v, FreedHow how,
                                             std::vector<std::int64_t> causes) {
    const std::int64_t o = bonds_.at(v).overlord;
    EventSpec e = point_event(ctx, "vassal_freed", 0, 0);
    e.participants = {civ_role("vassal", v), civ_role("overlord", o)};
    e.values = {static_cast<std::int64_t>(how), telling(K_FREED)};
    e.causes = sorted_unique(std::move(causes));
    const std::int64_t ev = ctx.append(e);
    close_row(ctx, v, o, ev);
    bonds_.erase(v);
    rebuild();
    stats_.freed[static_cast<std::size_t>(how)] += 1;
    return ev;
}

// --- VassalTerms (3.1, 3.3, 5.3) ------------------------------------------------------------------------

bool VassalageSubsystem::submits(const StepContext& ctx, std::int64_t war, std::int64_t winner,
                                 std::int64_t loser) const {
    // A6.
    if (tuning_.vassals_max <= 0 || tuning_.submit_permille <= 0) {
        return false;
    }
    // A1 (a bond waiting for its freeing counts as one).
    if (!free_civ(ctx, winner) || !free_civ(ctx, loser) || bonds_.count(winner) != 0 || bonds_.count(loser) != 0) {
        return false;
    }
    // A2.
    if (vassal_count(winner) >= tuning_.vassals_max) {
        return false;
    }
    // A3.
    const std::int64_t fw = force(ctx, winner);
    const std::int64_t fl = force(ctx, loser);
    if (checked_mul(fl, 1000) >= checked_mul(tuning_.submit_force_permille, fw)) {
        return false;
    }
    // A4.
    std::vector<std::int64_t> side{winner};
    for (const std::int64_t z : alliances_.allies(winner)) {
        side.push_back(z);
    }
    for (const std::int64_t z : vassals(winner)) {
        side.push_back(z);
    }
    for (const std::int64_t z : side) {
        if (z != loser && conflict_.at_war_except(loser, z, war)) {
            return false;
        }
    }
    // A5.
    if (!bloc_ok(ctx, winner, loser)) {
        return false;
    }
    const std::int64_t r = floor_div(checked_mul(fl, 1000), std::max<std::int64_t>(1, fw));
    const std::int64_t f_weak =
        floor_div(checked_mul(tuning_.submit_force_permille - r, 1000), tuning_.submit_force_permille);
    const std::int64_t p = chain(tuning_.submit_permille,
                                 {f_weak, f_disp(d(ctx, winner, loser)), record(tuning_.submit_temper_overlord, temper(winner)),
                                  record(tuning_.submit_temper_vassal, temper(loser))},
                                 tuning_.submit_max_permille);
    const std::int64_t start = ctx.event_year(war);
    return chance_pm(draw(key(ctx, streams::hist_vassalage_submit), word(start), word(war), word(loser), 0), p);
}

std::vector<std::pair<std::int64_t, std::int64_t>> VassalageSubsystem::submit_budget(const StepContext& ctx,
                                                                                     std::int64_t vassal,
                                                                                     std::int64_t overlord) const {
    std::map<std::int64_t, std::int64_t> need;
    need[vassal] = 1 + (conflict_.foothold_region(ctx, vassal, overlord) != 0 ? 1 : 0);
    for (const std::int64_t u : vassals(vassal)) {
        need[u] += 1;
    }
    return std::vector<std::pair<std::int64_t, std::int64_t>>(need.begin(), need.end());
}

void VassalageSubsystem::submit(StepContext& ctx, std::int64_t v, std::int64_t o, std::int64_t how,
                                std::int64_t cause) {
    prepare(ctx);
    if (bonds_.count(v) != 0 || overlord(o) != 0 || v == o) {
        fail("history: vassalage: submit(" + int_text(v) + ", " + int_text(o) + "): a side is bound");
    }
    // 1.
    EventSpec e = point_event(ctx, "vassal_submitted", seat_region(ctx, v), 0);
    e.participants = {civ_role("vassal", v), civ_role("overlord", o)};
    e.values = {how, telling(K_SUBMITTED)};
    e.causes = sorted_unique({cause});
    const std::int64_t ev = ctx.append(e);
    // 2.
    ctx.state().open_relation(vassal_key(v, o), ev);
    // 3.
    std::vector<std::int64_t> bloc{o};
    for (const std::int64_t z : alliances_.allies(o)) {
        bloc.push_back(z);
    }
    for (const std::int64_t z : vassals(o)) {
        bloc.push_back(z);
    }
    for (const std::int64_t z : sorted_unique(std::move(bloc))) {
        if (z != v) {
            conflict_.forgive(v, z);
        }
    }
    // 4.
    const std::span<const std::int64_t> own = vassals(v);
    const std::vector<std::int64_t> freed(own.begin(), own.end());
    for (const std::int64_t u : freed) {
        (void)free_vassal(ctx, u, FreedHow::overlord_submitted, {ev});
    }
    // 5.
    if (conflict_.yield_footholds(ctx, v, o, ev) != 0) {
        stats_.ceded_submission += 1;
    }
    // 6.
    relations_.credit(race_of(ctx, v), race_of(ctx, o), -tuning_.submit_memory, ev);
    // 7.
    open_bond(ctx, v, o, ev);
    stats_.submitted += 1;
    stats_.submitted_war += how == 0 ? 1 : 0;
    stats_.submitted_threat += how == 1 ? 1 : 0;
}

void VassalageSubsystem::rebellion_ended(StepContext& ctx, std::int64_t war, std::int64_t winner,
                                         std::int64_t end_event) {
    const std::int64_t v = ctx.event_participant(war, "attacker");
    const std::int64_t o = ctx.event_participant(war, "defender");
    if (!live_bond(v) || bonds_.at(v).overlord != o) {
        return;  // the bond ended during the war (reading V-R4)
    }
    if (winner == v) {
        (void)free_vassal(ctx, v, FreedHow::won, {end_event});
        stats_.rebellions_won += 1;
    } else if (winner == 0) {
        (void)free_vassal(ctx, v, FreedHow::truce, {end_event});
        stats_.rebellions_truce += 1;
    } else {
        Bond& b = bonds_.at(v);
        b.barred_until = checked_add(ctx.year(), tuning_.rebel_bar_years);
        b.defiance = 0;
        b.abandoned_until = 0;
        b.abandoned_war = 0;
        b.refusals = 0;  // FA-01a 1.7
        b.last_refusal = 0;
        stats_.rebellions_lost += 1;
    }
}

// --- Run (2.1) ------------------------------------------------------------------------------------------

void VassalageSubsystem::run(StepContext& ctx) {
    prepare(ctx);
    switch (ctx.step()) {
        case Step::t2:
            housekeeping(ctx);
            read_log(ctx);
            rebellions(ctx);
            releases(ctx);  // FA-01a 1.3: before tribute
            tribute(ctx);
            weak_overlords(ctx);
            absorptions(ctx);
            threats(ctx);
            shedding(ctx);
            break;
        case Step::t6: housekeeping(ctx); break;
        case Step::q4:
            housekeeping(ctx);
            releases(ctx);  // FA-01a 1.3: before tribute
            tribute(ctx);
            weak_overlords(ctx);
            absorptions(ctx);
            shedding(ctx);
            break;
        default: break;
    }
}

// 6.1.
void VassalageSubsystem::housekeeping(StepContext& ctx) {
    const State& state = ctx.state();
    std::vector<std::int64_t> keys;
    for (const auto& [v, b] : bonds_) {
        (void)b;
        keys.push_back(v);
    }
    for (const std::int64_t v : keys) {
        const auto it = bonds_.find(v);
        if (it == bonds_.end()) {
            continue;
        }
        const std::int64_t o = it->second.overlord;
        if (state.civ(v).ended_year) {
            close_row(ctx, v, o, state.civ(v).ending_event);
            bonds_.erase(v);
            rebuild();
            continue;
        }
        if (!state.civ(o).ended_year) {
            continue;
        }
        const std::int64_t e = state.civ(o).ending_event;
        close_row(ctx, v, o, e);
        const bool by_vassal = ctx.event_kind(e) == "civ_conquered" && ctx.event_participant(e, "conqueror") == v;
        if (!budget(ctx, v, 1)) {
            bonds_.at(v).closed = true;  // the freeing waits for the next step
            rebuild();
            continue;
        }
        (void)free_vassal(ctx, v, by_vassal ? FreedHow::won : FreedHow::overlord_fell, {e});
    }
}

// 4.2: the log, T2 only.
void VassalageSubsystem::read_log(StepContext& ctx) {
    const std::int64_t last = ctx.last_event_id();
    std::vector<std::int64_t> fresh;
    for (std::int64_t e = cursor_; e <= last; ++e) {
        if (ctx.event_kind(e) == "war_declared") {
            fresh.push_back(e);
        }
    }
    cursor_ = last + 1;
    for (const std::int64_t w : fresh) {
        if (answered_.erase(w) != 0) {
            continue;  // 12: answered in its own step
        }
        answer(ctx, w);
    }
}

void VassalageSubsystem::answer_declaration(StepContext& ctx, std::int64_t war) {
    prepare(ctx);
    if (ctx.event_kind(war) != "war_declared") {
        fail("history: vassalage: answer_declaration: event " + int_text(war) + " is not a war_declared");
    }
    answered_.insert(war);
    answer(ctx, war);
}

void VassalageSubsystem::answer(StepContext& ctx, std::int64_t w) {
    const std::int64_t a = ctx.event_participant(w, "attacker");
    const std::int64_t b = ctx.event_participant(w, "defender");
    if (overlord(b) != 0) {
        protection(ctx, w, a, b);
    }
    const std::span<const std::int64_t> vb = vassals(b);
    const std::vector<std::int64_t> defenders(vb.begin(), vb.end());
    for (const std::int64_t v : defenders) {
        call(ctx, w, v, 0, b, a);
    }
    const std::span<const std::int64_t> va = vassals(a);
    const std::vector<std::int64_t> attackers(va.begin(), va.end());
    for (const std::int64_t v : attackers) {
        call(ctx, w, v, 1, a, b);
    }
}

// 4.3.
void VassalageSubsystem::protection(StepContext& ctx, std::int64_t w, std::int64_t a, std::int64_t b) {
    const std::int64_t o = overlord(b);
    if (o == 0 || o == a || !free_civ(ctx, o) || conflict_.at_war(o, a) || alliances_.allied(o, a) ||
        !conflict_.war_open(w) || !conflict_.reaches(ctx, o, a) ||
        conflict_.open_wars_of(o) >= tuning_.vassal_wars_max) {
        return;
    }
    const std::int64_t sigma = std::min<std::int64_t>(
        1000, floor_div(checked_mul(checked_add(force(ctx, o), force(ctx, b)), 1000),
                        std::max<std::int64_t>(1, force(ctx, a))));
    const std::int64_t busy =
        std::max<std::int64_t>(0, 1000 - checked_mul(tuning_.call_busy_permille, conflict_.open_wars_of(o)));
    const std::int64_t p =
        chain(tuning_.protect_permille, {busy, record(tuning_.protect_temper, temper(o)), sigma}, 1000);
    if (chance_pm(ctx.draw(key(ctx, streams::hist_vassalage_protect), word(w), word(o), 0), p)) {
        EventSpec e = point_event(ctx, "overlord_defended", 0, 0);
        e.participants = {civ_role("overlord", o), civ_role("vassal", b), civ_role("enemy", a)};
        e.values = {telling(K_DEFENDED)};
        e.causes = sorted_unique({w, bond_event(b)});
        const std::int64_t ev = ctx.append(e);
        conflict_.join_war(ctx, w, o, 0, ev);
        relations_.credit(race_of(ctx, b), race_of(ctx, o), tuning_.join_memory, ev);
        stats_.protected_calls += 1;
        Bond& defended = bonds_.at(b);  // FA-01a 1.1 rule 1: a defence clears the grievance
        defended.abandoned_war = 0;
        defended.abandoned_until = 0;
        defended.last_defended = ev;
        return;
    }
    Bond& bond = bonds_.at(b);
    if (bond.last_defended > w) {
        // Reading R-2: a defence written after w's declaration (for another war answered
        // earlier in the same log) already stands; no grievance (V14, F1-0).
        stats_.protection_refused += 1;
        return;
    }
    bond.abandoned_until = checked_add(ctx.year(), tuning_.abandoned_years);
    bond.abandoned_war = w;
    stats_.protection_refused += 1;
}

// 4.2: a call to v (side 0 a defence, 1 an attack).
void VassalageSubsystem::call(StepContext& ctx, std::int64_t w, std::int64_t v, std::int64_t side,
                              std::int64_t partner, std::int64_t enemy) {
    const State& state = ctx.state();
    if (!live_bond(v) || !free_civ(ctx, v) || v == partner || v == enemy || conflict_.at_war(v, enemy) ||
        alliances_.allied(v, enemy) || !conflict_.war_open(w) || !conflict_.reaches(ctx, v, enemy) ||
        ctx.year() < checked_add(state.civ(enemy).founded_year, conflict_.tuning().shelter_years)) {
        return;
    }
    const std::int64_t year = ctx.year();
    const std::pair<std::int64_t, std::int64_t> war_end = conflict_.last_war_end(v);
    const std::int64_t f1 = war_end.second != 0 && war_end.first >= year - tuning_.call_weary_years
                                ? tuning_.call_weary_permille
                                : 1000;
    const std::int64_t f2 =
        std::max<std::int64_t>(0, 1000 - checked_mul(tuning_.call_busy_permille, conflict_.open_wars_of(v)));
    const std::int64_t f3 = record(tuning_.call_temper, temper(v));
    const std::int64_t f4 =
        std::max(tuning_.call_cold_floor, std::min<std::int64_t>(1000, checked_add(1000, d(ctx, v, partner))));
    const std::int64_t base = side == 0 ? tuning_.call_defend_permille : tuning_.call_attack_permille;
    const std::int64_t p = chain(base, {f1, f2, f3, f4}, 1000);
    if (chance_pm(ctx.draw(key(ctx, streams::hist_vassalage_call), word(w), word(v), 0), p)) {
        EventSpec e = point_event(ctx, "vassal_joined_war", 0, 0);
        e.participants = {civ_role("vassal", v), civ_role("overlord", partner), civ_role("enemy", enemy)};
        e.values = {side, telling(K_JOINED)};
        e.causes = sorted_unique({w, bond_event(v)});
        const std::int64_t ev = ctx.append(e);
        conflict_.join_war(ctx, w, v, side, ev);
        relations_.credit(race_of(ctx, v), race_of(ctx, partner), tuning_.join_memory, ev);
        stats_.calls_joined += 1;
        bonds_.at(v).last_service = ev;  // FA-01a 1.7
        return;
    }
    // The motive: the smallest factor below 1000 among codes 1 to 4, the smaller code at a tie.
    const std::array<std::int64_t, 4> f{f1, f2, f3, f4};
    std::int64_t motive = 0;
    for (std::size_t k = 0; k < f.size(); ++k) {
        if (f[k] < 1000 && (motive == 0 || f[k] < f[static_cast<std::size_t>(motive - 1)])) {
            motive = static_cast<std::int64_t>(k) + 1;
        }
    }
    // FA-01a 1.4: a cold refusal in a young bond is still bitter at its submission.
    if (motive == 4 && year - bonds_.at(v).since < tuning_.call_resent_years) {
        motive = 5;
    }
    refusal(ctx, w, v, partner, enemy, motive, motive == 1 ? war_end.second : 0);
}

void VassalageSubsystem::refusal(StepContext& ctx, std::int64_t w, std::int64_t v, std::int64_t partner,
                                 std::int64_t enemy, std::int64_t motive, std::int64_t weary_event) {
    const bool counted = motive != 1 && motive != 2;
    EventSpec e = point_event(ctx, "vassal_refused", 0, 0);
    e.participants = {civ_role("vassal", v), civ_role("overlord", partner), civ_role("enemy", enemy)};
    e.values = {motive, counted ? 1 : 0};
    e.causes = sorted_unique({w, bond_event(v), weary_event});
    (void)telling(K_REFUSED);
    const std::int64_t ev = ctx.append(e);
    stats_.calls_refused += 1;
    if (!counted) {
        stats_.calls_excused += 1;
        return;
    }
    // The forfeit (the last refuge pays none).
    if (!conflict_.last_refuge(ctx, v)) {
        const std::int64_t n = floor_div(checked_mul(population(ctx, v), tuning_.forfeit_permille), 1000);
        if (n > 0) {
            EventSpec t = point_event(ctx, "vassal_tribute", 0, 0);
            t.participants = {civ_role("payer", v), civ_role("payee", partner)};
            (void)telling(K_TRIBUTE);  // the counter advances; a forfeit's telling is 0
            t.values = {n, 0, 1, 0};
            t.causes = {ev};
            const std::int64_t tev = ctx.append(t);
            (void)conflict_.levy_people(ctx, v, n, tev);
            stats_.forfeits += 1;
            stats_.tribute_events += 1;
            stats_.tribute_people = checked_add(stats_.tribute_people, n);
        }
    }
    conflict_.add_grudge_seam(partner, v, tuning_.refuse_grudge);
    relations_.credit(race_of(ctx, v), race_of(ctx, partner), -tuning_.refuse_memory, ev);
    Bond& b = bonds_.at(v);
    b.refusals += 1;  // FA-01a 1.7
    b.last_refusal = ev;
    b.defiance += 1;
    if (tuning_.defiance_max > 0 && b.defiance >= tuning_.defiance_max) {
        const std::int64_t town = conflict_.defiant_town(ctx, v, partner);
        if (town != 0) {
            (void)conflict_.yield_settlement(ctx, town, v, partner, ev);
            stats_.ceded_defiance += 1;
        }
        bonds_.at(v).defiance = 0;
    }
}

// 5.1.
void VassalageSubsystem::rebellions(StepContext& ctx) {
    if (tuning_.rebel_permille <= 0) {
        return;  // R4
    }
    const std::int64_t year = ctx.year();
    std::vector<std::int64_t> keys;
    for (const auto& [v, b] : bonds_) {
        (void)b;
        keys.push_back(v);
    }
    for (const std::int64_t v : keys) {
        if (!live_bond(v)) {
            continue;
        }
        const Bond b = bonds_.at(v);
        const std::int64_t o = b.overlord;
        // R1 to R3.
        if (year - b.since < tuning_.rebel_min_years || year < b.barred_until) {
            continue;
        }
        // R2b (FA-01a 1.2): not while the overlord fights for the vassal.
        if (!free_civ(ctx, v) || !free_civ(ctx, o) || conflict_.attacking_now(v) || conflict_.serving(v, o) ||
            conflict_.serving(o, v) || conflict_.at_war(v, o)) {
            continue;
        }
        if (!conflict_.reaches(ctx, v, o) || conflict_.rebel_goal(ctx, v, o) == 0) {
            continue;
        }
        const std::int64_t wars_o = conflict_.open_wars_of(o);
        const std::int64_t f_o = floor_div(force(ctx, o), std::max<std::int64_t>(1, wars_o));
        const std::int64_t r = floor_div(checked_mul(force(ctx, v), 1000), std::max<std::int64_t>(1, f_o));
        const std::int64_t f_str =
            std::min(tuning_.rebel_strength_cap, floor_div(checked_mul(r, 1000), tuning_.rebel_force_permille));
        const std::int64_t f_busy = wars_o > 0 ? tuning_.rebel_busy_permille : 1000;
        const std::int64_t f_hate =
            1000 + floor_div(checked_mul(tuning_.rebel_hate_permille,
                                         std::min<std::int64_t>(1000, std::max<std::int64_t>(0, -d(ctx, v, o)))),
                             1000);
        const bool is_abandoned = abandoned(ctx, b);  // FA-01a 1.1
        const std::int64_t f_aband = is_abandoned ? tuning_.rebel_abandoned_permille : 1000;
        const std::int64_t f_defy =
            checked_add(1000, checked_mul(tuning_.rebel_defiant_permille, std::min<std::int64_t>(3, b.refusals)));
        const std::int64_t f_temper = record(tuning_.rebel_temper, temper(v));
        const std::int64_t base = floor_div(checked_mul(tuning_.rebel_permille, intensity_), 1000);
        const std::int64_t p = chain(
            base, {f_str, f_busy, f_hate, f_aband, f_defy, f_temper, record(tuning_.rebel_overlord_temper, temper(o))},
            tuning_.rebel_max_permille);
        if (!chance_pm(ctx.draw(key(ctx, streams::hist_vassalage_rebel), word(v), word(o), 0), p)) {
            continue;
        }
        // The motive, the first that holds.
        const std::int64_t corrupt = figures_ != nullptr ? figures_->reign_brief(v).corrupt_event : 0;
        const std::int64_t hatred = relations_.hatred_event(race_of(ctx, v), race_of(ctx, o));
        std::int64_t motive = 0;
        if (corrupt != 0) {
            motive = 5;
        } else if (is_abandoned) {
            motive = 6;
        } else {
            // FA-01a 1.2: codes 1, 2, 3 (with a recorded hatred), 4 and 7 (with a counted
            // refusal), the largest factor above 1000, the smaller code at a tie.
            const std::array<std::pair<std::int64_t, std::int64_t>, 5> f{
                {{1, f_busy}, {2, f_str}, {3, hatred != 0 ? f_hate : 0}, {4, f_temper},
                 {7, b.refusals >= 1 ? f_defy : 0}}};
            std::int64_t best = 1000;
            for (const auto& [code, factor] : f) {
                if (factor > best) {
                    motive = code;
                    best = factor;
                }
            }
        }
        std::vector<std::int64_t> causes{b.event};
        if (motive == 1) {
            const std::vector<std::int64_t> wars = conflict_.open_war_events(o);  // FA-01a 2.3 (A5)
            if (!wars.empty()) {
                causes.push_back(wars.back());
            }
        } else if (motive == 3) {
            causes.push_back(hatred);
        } else if (motive == 5) {
            causes.push_back(corrupt);
        } else if (motive == 6) {
            causes.push_back(b.abandoned_war);
        } else if (motive == 7) {
            causes.push_back(b.last_refusal);
        }
        EventSpec e = point_event(ctx, "vassal_rebelled", seat_region(ctx, v), 0);
        e.participants = {civ_role("rebel", v), civ_role("overlord", o)};
        e.values = {motive, telling(K_REBELLED)};
        e.causes = sorted_unique(std::move(causes));
        const std::int64_t ev = ctx.append(e);
        relations_.credit(race_of(ctx, v), race_of(ctx, o), -tuning_.rebel_memory, ev);
        const std::int64_t w = conflict_.rebel_declare(ctx, v, o, ev);
        alliances_.answer_declaration(ctx, w, false);
        answered_.insert(w);
        answer(ctx, w);
        stats_.rebellions += 1;
    }
}

// 4.1.
void VassalageSubsystem::tribute(StepContext& ctx) {
    const std::int64_t year = ctx.year();
    const std::int64_t last = checked_add(year, ctx.years() - 1);
    const bool quiet = ctx.step() == Step::q4;
    std::vector<std::int64_t> keys;
    for (const auto& [v, b] : bonds_) {
        (void)b;
        keys.push_back(v);
    }
    for (const std::int64_t v : keys) {
        if (!live_bond(v)) {
            continue;
        }
        const Bond b = bonds_.at(v);
        const std::int64_t reach = quiet ? last : year;
        if (reach < b.next_tribute) {
            continue;
        }
        const std::int64_t k = quiet ? 1 + floor_div(last - b.next_tribute, tuning_.tribute_years) : 1;
        std::int64_t n = 0;
        if (!conflict_.last_refuge(ctx, v)) {
            n = floor_div(checked_mul(population(ctx, v), tuning_.tribute_permille), 1000);
            n = floor_div(checked_mul(n, record(tuning_.tribute_temper, temper(b.overlord))), 1000);
            n = checked_mul(n, k);
        }
        if (n > 0) {
            if (!budget(ctx, v, 1)) {
                continue;  // the due waits
            }
            EventSpec e = point_event(ctx, "vassal_tribute", 0, 0);
            e.participants = {civ_role("payer", v), civ_role("payee", b.overlord)};
            e.values = {n, k, 0, telling(K_TRIBUTE)};
            e.causes = {b.event};
            const std::int64_t ev = ctx.append(e);
            (void)conflict_.levy_people(ctx, v, n, ev);
            stats_.tribute_events += 1;
            stats_.tribute_people = checked_add(stats_.tribute_people, n);
        }
        Bond& live = bonds_.at(v);
        live.next_tribute = checked_add(live.next_tribute, checked_mul(k, tuning_.tribute_years));
    }
}

// 6.2.
void VassalageSubsystem::weak_overlords(StepContext& ctx) {
    if (tuning_.weak_force_permille <= 0) {
        return;  // 0: the rule off
    }
    const std::int64_t year = ctx.year();
    std::vector<std::int64_t> keys;
    for (const auto& [v, b] : bonds_) {
        (void)b;
        keys.push_back(v);
    }
    for (const std::int64_t v : keys) {
        if (!live_bond(v)) {
            continue;
        }
        const std::int64_t o = bonds_.at(v).overlord;
        const bool weak =
            checked_mul(force(ctx, o), 1000) < checked_mul(tuning_.weak_force_permille, force(ctx, v));
        Bond& b = bonds_.at(v);
        if (!weak) {
            b.weak_since = -1;
            continue;
        }
        if (b.weak_since < 0) {
            b.weak_since = year;
            continue;
        }
        if (year - b.weak_since < tuning_.weak_years || !budget(ctx, v, 1)) {
            continue;
        }
        (void)free_vassal(ctx, v, FreedHow::overlord_weak, {b.event, conflict_.last_war_end(o).second});
    }
}

// 6.3.
void VassalageSubsystem::releases(StepContext& ctx) {
    if (tuning_.release_permille <= 0) {
        return;
    }
    const std::int64_t year = ctx.year();
    std::vector<std::int64_t> keys;
    for (const auto& [v, b] : bonds_) {
        (void)b;
        keys.push_back(v);
    }
    for (const std::int64_t v : keys) {
        if (!live_bond(v)) {
            continue;
        }
        const Bond b = bonds_.at(v);
        const std::int64_t o = b.overlord;
        if (year - b.since < tuning_.release_min_years || d(ctx, o, v) < tuning_.release_min_disposition ||
            conflict_.serving(v, o)) {
            continue;
        }
        // FA-01a 1.3: the reason, service first, then wars of the overlord's own.
        std::int64_t reason = 0;
        if (b.last_service != 0 && ctx.event_year(b.last_service) >= year - tuning_.release_reason_years) {
            reason = b.last_service;
        } else {
            const std::vector<std::int64_t> own_wars = conflict_.open_principal_wars(o);
            if (!own_wars.empty()) {
                reason = *std::max_element(own_wars.begin(), own_wars.end());
            }
        }
        if (reason == 0) {
            continue;  // no reason: no release and no draw
        }
        std::int64_t p = chain(tuning_.release_permille, {record(tuning_.release_temper, temper(o))}, 1000);
        if (ctx.step() == Step::q4) {
            p = std::min<std::int64_t>(1000, checked_mul(p, ctx.years()));
        }
        if (!chance_pm(ctx.draw(key(ctx, streams::hist_vassalage_release), word(v), word(o), 0), p) ||
            !budget(ctx, v, 1)) {
            continue;
        }
        const std::int64_t ev = free_vassal(ctx, v, FreedHow::released, {b.event, reason});
        relations_.credit(race_of(ctx, v), race_of(ctx, o), tuning_.release_memory, ev);
    }
}

// 6.4.
void VassalageSubsystem::absorptions(StepContext& ctx) {
    if (tuning_.absorb_permille <= 0) {
        return;
    }
    const State& state = ctx.state();
    const std::int64_t year = ctx.year();
    std::vector<std::int64_t> keys;
    for (const auto& [v, b] : bonds_) {
        (void)b;
        keys.push_back(v);
    }
    for (const std::int64_t v : keys) {
        if (!live_bond(v)) {
            continue;
        }
        const Bond b = bonds_.at(v);
        const std::int64_t o = b.overlord;
        if (year - b.since < tuning_.absorb_min_years ||
            checked_mul(force(ctx, v), 1000) > checked_mul(tuning_.absorb_force_permille, force(ctx, o))) {
            continue;
        }
        if (race_of(ctx, v) != race_of(ctx, o) && d(ctx, o, v) < tuning_.absorb_min_disposition) {
            continue;
        }
        std::int64_t kin = 0;
        const std::int64_t nc = civ_count(state);
        for (std::int64_t c = 1; c <= nc; ++c) {
            // FA-01a 2.3 (A2): visible civilizations only.
            kin += (!state.civ(c).ended_year && ctx.visible(state.civ(c)) && state.civ(c).race == race_of(ctx, v))
                       ? 1
                       : 0;
        }
        if (kin <= 1 || conflict_.open_wars_of(v) != 0) {
            continue;
        }
        std::int64_t p = chain(tuning_.absorb_permille, {record(tuning_.absorb_temper, temper(o))}, 1000);
        if (ctx.step() == Step::q4) {
            p = std::min<std::int64_t>(1000, checked_mul(p, ctx.years()));
        }
        if (!chance_pm(ctx.draw(key(ctx, streams::hist_vassalage_absorb), word(v), word(o), 0), p) ||
            !budget(ctx, v, 1)) {
            continue;
        }
        EventSpec e = point_event(ctx, "vassal_absorbed", seat_region(ctx, v), state.civ(v).capital);
        e.participants = {civ_role("vassal", v), civ_role("overlord", o)};
        e.values = {year - b.since, telling(K_ABSORBED)};
        e.causes = {b.event};
        const std::int64_t ev = ctx.append(e);
        conflict_.absorb(ctx, v, o, ev);
        bonds_.erase(v);
        rebuild();
        stats_.absorbed += 1;
    }
}

// 3.2.
void VassalageSubsystem::threats(StepContext& ctx) {
    if (tuning_.threat_permille <= 0 || tuning_.vassals_max <= 0) {
        return;  // B5, B3
    }
    const State& state = ctx.state();
    for (const auto& [a, b] : conflict_.claim_pairs()) {
        if (!conflict_.has_claim(a, b)) {
            continue;
        }
        // B1.
        if (!free_civ(ctx, a) || !free_civ(ctx, b) || bonds_.count(a) != 0 || bonds_.count(b) != 0 ||
            alliances_.allied(a, b)) {
            continue;
        }
        std::vector<std::int64_t> side{a};
        for (const std::int64_t z : alliances_.allies(a)) {
            side.push_back(z);
        }
        for (const std::int64_t z : vassals(a)) {
            side.push_back(z);
        }
        if (std::any_of(side.begin(), side.end(), [this, b](std::int64_t z) { return conflict_.at_war(b, z); })) {
            continue;
        }
        // B2, B3.
        if (ctx.year() < checked_add(state.civ(b).founded_year, conflict_.tuning().shelter_years) ||
            vassal_count(a) >= tuning_.vassals_max || !bloc_ok(ctx, a, b)) {
            continue;
        }
        // B4.
        std::vector<std::int64_t> helpers;
        for (const std::int64_t z : alliances_.allies(b)) {
            helpers.push_back(z);
        }
        for (const std::int64_t z : vassals(b)) {
            helpers.push_back(z);
        }
        std::int64_t sum = force(ctx, b);
        for (const std::int64_t z : sorted_unique(std::move(helpers))) {
            if (z != a && !alliances_.allied(z, a) && conflict_.reaches(ctx, z, a)) {
                sum = checked_add(sum, force(ctx, z));
            }
        }
        const std::int64_t rb = floor_div(checked_mul(sum, 1000), std::max<std::int64_t>(1, force(ctx, a)));
        if (rb >= tuning_.threat_force_permille) {
            continue;
        }
        const std::int64_t f_weak =
            floor_div(checked_mul(tuning_.threat_force_permille - rb, 1000), tuning_.threat_force_permille);
        const std::int64_t base = floor_div(checked_mul(tuning_.threat_permille, intensity_), 1000);
        const std::int64_t p =
            chain(base,
                  {f_weak, f_disp(d(ctx, a, b)), record(tuning_.submit_temper_overlord, temper(a)),
                   record(tuning_.submit_temper_vassal, temper(b))},
                  tuning_.submit_max_permille);
        if (chance_pm(ctx.draw(key(ctx, streams::hist_vassalage_threat), word(a), word(b), 0), p)) {
            submit(ctx, b, a, 1, conflict_.claim_event(a, b));
        }
    }
}

// 7.3.
void VassalageSubsystem::shedding(StepContext& ctx) {
    const std::int64_t lapse = alliances_.tuning().bloc_lapse_share;
    std::vector<std::int64_t> overlords;
    for (const auto& [o, list] : vassals_of_) {
        (void)list;
        overlords.push_back(o);
    }
    for (const std::int64_t o : overlords) {
        if (vassals(o).empty() || !alliances_.allies(o).empty()) {
            continue;
        }
        while (!vassals(o).empty() && bloc_share(ctx, o) > lapse) {
            std::int64_t pick_v = 0;
            std::int64_t pick_s = 0;
            for (const std::int64_t v : vassals(o)) {  // the smallest share, then the larger id
                const std::int64_t s = conflict_.share(ctx, v);
                if (pick_v == 0 || s < pick_s || (s == pick_s && v > pick_v)) {
                    pick_v = v;
                    pick_s = s;
                }
            }
            if (!budget(ctx, pick_v, 1)) {
                break;
            }
            (void)free_vassal(ctx, pick_v, FreedHow::let_go, {bonds_.at(pick_v).event});
        }
    }
}

}  // namespace worldgen::history
