#pragma once

// The pantheon, divine interventions and cults (spec
// docs/specs/p5-08-pantheon-cults.md): each god's regard for each realm from
// the deeds its domain cares about, the gods' acts (bless, curse, champion,
// monster, mark) in T5 of tick years, the gods' flare-up of a quiet age, and
// the cults that grow from an act (founding, spread, faith, suppression,
// hiding, endings).
//
// PantheonSubsystem runs in T4 and Q4 after FiguresSubsystem (6.12 item 3);
// it is the engine's intervention source and applier, the third tension
// source, and the DivineView of peoples and conflict (7.1). Keyed draws only
// (the streams hist.pantheon.*); integer arithmetic only; members hold ids.
// It changes State only through set_population and
// PeoplesSubsystem::note_reduction (a pestilence), open_relation and
// close_relation (kinds cult_in, faith_of), and the seams of the monsters
// (sites, sent monsters) and the figures (champions, prophets).

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/data/content.hpp"
#include "worldgen/db/writer.hpp"
#include "worldgen/history/engine.hpp"
#include "worldgen/stages/regions.hpp"

namespace worldgen::history {

class AllianceView;
class VassalView;
class ConflictSubsystem;
class FiguresSubsystem;
class MonstersSubsystem;
class PeoplesSubsystem;

// 7.1: what peoples and conflict read of the gods' acts. Unset: 0, 0, false.
class DivineView {
public:
    virtual ~DivineView() = default;
    // [-900, 1000]: the effects of c in force at `year` and a sacred shrine
    // at `settlement`.
    [[nodiscard]] virtual std::int64_t growth_permille(std::int64_t civ, std::int64_t settlement,
                                                       std::int64_t year) const = 0;
    // [-500, 500].
    [[nodiscard]] virtual std::int64_t force_permille(std::int64_t civ, std::int64_t year) const = 0;
    // A profane shrine's region in its years.
    [[nodiscard]] virtual bool shunned(std::int64_t region, std::int64_t year) const = 0;
    // P5-11 12.1: the largest event id among the acts on civ whose valour
    // (valour true) or defeat (false) is in force at `year`; 0 none. A
    // default for views that keep no acts.
    [[nodiscard]] virtual std::int64_t force_act(std::int64_t civ, std::int64_t year, bool valour) const {
        (void)civ;
        (void)year;
        (void)valour;
        return 0;
    }
    // P5-11 r4 7.9: c's open faith_of (the faction, its from_year and its
    // cult_adopted; all 0 none), a faction's god, and the faction whose
    // cult_founded or cult_adopted opened temple `site` (0 when it is not a
    // temple). Defaults for views that keep no cults.
    struct Faith {
        std::int64_t faction = 0, since = 0, event = 0;
    };
    [[nodiscard]] virtual Faith faith(std::int64_t civ) const {
        (void)civ;
        return {};
    }
    [[nodiscard]] virtual std::int64_t faction_god(std::int64_t faction) const {
        (void)faction;
        return 0;
    }
    [[nodiscard]] virtual std::int64_t temple_faction(std::int64_t site) const {
        (void)site;
        return 0;
    }
    // P5-11 6.13 (integration E3): whether temple `site` is open and would
    // stay open through the pantheon's next closing pass (6.10's code 4)
    // given the events already written. True for views that keep no temples.
    [[nodiscard]] virtual bool temple_lasts(const State& state, std::int64_t site) const {
        (void)state;
        (void)site;
        return true;
    }
    // FA-02 2.2: the followings with an open hidden_in row at `settlement`,
    // ascending. Default empty. By value (FA-05 7 item 2, FA-02 audit A2): a
    // copy that stays valid when the hidden rows change.
    [[nodiscard]] virtual std::vector<std::int64_t> hidden_in(std::int64_t settlement) const {
        (void)settlement;
        return {};
    }
};

// The bound of 5 (H2).
inline constexpr std::int64_t MAX_FACTIONS = 100000;

// 4.3: one deed. who: 0 kin, 1 any, 2 foe.
struct GodDeed {
    std::string kind, role;
    std::int64_t points = 0;
    std::int64_t who = 1;
    std::string against;

    friend bool operator==(const GodDeed&, const GodDeed&) = default;
};

// The fields of 4.1 from favour on (a god definition, or the tuning's
// creator record). bless: 0 plenty, 1 valour; curse: 0 pestilence, 1
// withering, 2 defeat.
struct GodActs {
    std::array<std::int64_t, 3> favour{500, 300, 200};  // bless, champion, mark
    std::array<std::int64_t, 3> wrath{700, 0, 300};     // curse, monster, mark
    std::int64_t bless = 0;
    std::int64_t curse = 0;
    std::vector<std::string> monsters;  // monster definition ids
    std::vector<GodDeed> deeds;

    friend bool operator==(const GodActs&, const GodActs&) = default;
};

// A god definition (4.1), in canonical id order.
struct PantheonGodDef {
    std::string key, name_culture;
    std::int64_t camp = 1;    // 0 good, 1 neutral, 2 evil
    std::int64_t domain = 2;  // 2 war ... 9 ruin
    std::string title;
    GodActs acts;

    friend bool operator==(const PantheonGodDef&, const PantheonGodDef&) = default;
};

// Definition history.pantheon (4.2), field for field. The defaults are the
// code defaults: inert (no act, no cult, no flare).
// FA-05 7 item 1 (FA-02 audit A1): the temper factor of a realm's ruler.
// tau is FiguresSubsystem::temper (0 to 4, or -1 for a realm with no ruler);
// a temper outside 0 to 4 takes `fallback`. P5-08's adoption and suppression
// paths pass 1000 (no lean), FA-02 5.2 and 7.2 pass the `steady` entry t[0].
// The two fallbacks are as built; each call names its own.
[[nodiscard]] inline std::int64_t temper_or(std::int64_t tau, const std::array<std::int64_t, 5>& t,
                                            std::int64_t fallback) noexcept {
    return tau >= 0 && tau < 5 ? t[static_cast<std::size_t>(tau)] : fallback;
}

struct PantheonTuning {
    std::array<std::int64_t, 3> activity_permille{300, 1000, 2500};  // distant, normal, meddling
    std::int64_t regard_max = 400, regard_fade_per_century = 20, regard_memory_years = 300;
    std::int64_t contributions_max = 8, act_threshold = 100, act_permille = 0;
    std::int64_t god_rest_years = 30, pair_rest_years = 100;
    std::int64_t flare_regard = 200, flare_permille = 0;
    std::int64_t bless_years = 50, curse_years = 50;
    std::int64_t plenty_growth_permille = 300, withering_growth_permille = 500;
    std::int64_t valour_permille = 50, defeat_permille = 60, pestilence_toll_permille = 120;
    std::int64_t send_hops = 2, sacred_growth_permille = 200, profane_years = 300;
    std::string champion_epithet = "Chosen of {god}";
    std::int64_t cult_found_permille = 0, cult_fear_permille = 500, cult_spread_permille = 20;
    std::array<std::int64_t, 3> affinity_permille{1000, 500, 100};  // same, near, opposed
    std::int64_t adopt_regard = 50, adopt_permille = 15, suppress_permille = 10;
    std::array<std::int64_t, 5> temper_adopt_permille{1000, 500, 1500, 700, 1000};
    std::array<std::int64_t, 5> temper_suppress_permille{1000, 1500, 500, 1000, 1300};
    std::int64_t faith_points = 60, rival_faith_points = 40, suppress_points = 120;
    std::int64_t hide_permille = 400, sanctum_hops = 3;
    GodActs creator;
    std::int64_t cult_return_years = 0;  // P5-11 12.2 (generator 0.31.0); 0: no bar
    // FA-02 10.2 (generator 0.36.0): appended, optional; these are the code
    // defaults (0.35.0's behaviour).
    std::int64_t spread_step_max = 1, vassal_faith = 0, overlord_faith_permille = 1000;
    std::int64_t convert_permille = 0, convert_regard = 0, convert_margin = 0, convert_min_years = 0;
    std::array<std::int64_t, 5> temper_convert_permille{1000, 1000, 1000, 1000, 1000};
    std::int64_t forsake_points = 0, hidden_permille = 0, hidden_towns_max = 0;
    std::int64_t uncover_permille = 0, uncover_min_years = 50;

    friend bool operator==(const PantheonTuning&, const PantheonTuning&) = default;
};

// The loaded definition; FatalError "history: tuning: the content has no
// definition history.pantheon" when it is absent.
[[nodiscard]] PantheonTuning pantheon_tuning_from(const data::ContentSet& content);
// The god definitions in canonical id order (none: empty).
[[nodiscard]] std::vector<PantheonGodDef> pantheon_god_defs_from(const data::ContentSet& content);

// Counts for the calibration sweep: not stored in the world.
struct PantheonStats {
    std::array<std::int64_t, 5> acts{};  // bless, curse, champion, monster, mark
    std::int64_t flares = 0, flares_acted = 0, dead = 0;
    std::int64_t cults_founded = 0, spreads = 0, adopted = 0, suppressed = 0, hidden = 0, ended = 0;
    std::int64_t prophets = 0;
    std::int64_t changed = 0, gone_under = 0, uncovered = 0;  // FA-02
};

class PantheonSubsystem final : public Subsystem,
                                public TensionSource,
                                public InterventionSource,
                                public InterventionApplier,
                                public DivineView {
public:
    // The shipped configuration: the tuning and the god definitions of
    // `content`.
    PantheonSubsystem(PeoplesSubsystem& peoples, const data::ContentSet& content);
    // A test seam: a hand-made tuning and god definitions.
    PantheonSubsystem(PeoplesSubsystem& peoples, PantheonTuning tuning, std::vector<PantheonGodDef> gods);
    PantheonSubsystem(const PantheonSubsystem&) = delete;
    PantheonSubsystem& operator=(const PantheonSubsystem&) = delete;

    // 6.12 item 3: set once by the stage. Without the sites no monster is
    // sent and no shrine, temple or sanctum is opened (no mark, no cult);
    // without the figures no champion and no founder.
    void set_sites(MonstersSubsystem* monsters) noexcept { sites_ = monsters; }
    void set_figures(FiguresSubsystem* figures) noexcept { figures_ = figures; }
    void set_alliances(const AllianceView* alliances) noexcept { alliances_ = alliances; }
    // 6.3 champion eligibility: open wars (nullptr: no war counts).
    void set_conflict(const ConflictSubsystem* conflict) noexcept { conflict_ = conflict; }
    // FA-02 2.2: the vassal bonds (nullptr: no vassal link, as 0.35.0).
    void set_vassals(const VassalView* vassals) noexcept { vassals_ = vassals; }

    [[nodiscard]] std::span<const Step> steps() const override;  // T4, Q4; T6 of the last year (finish)
    void run(StepContext& context) override;
    // 6.6 (pure).
    TensionReport tension(const StepContext& context) override;
    // 6.3, the source (pure).
    std::vector<Intervention> interventions(const StepContext& context) override;
    // 6.3, 6.4, the applier.
    void apply(StepContext& context, const Intervention& intervention) override;

    // 7.1.
    [[nodiscard]] std::int64_t growth_permille(std::int64_t civ, std::int64_t settlement,
                                               std::int64_t year) const override;
    [[nodiscard]] std::int64_t force_permille(std::int64_t civ, std::int64_t year) const override;
    [[nodiscard]] bool shunned(std::int64_t region, std::int64_t year) const override;
    [[nodiscard]] std::int64_t force_act(std::int64_t civ, std::int64_t year, bool valour) const override;
    // P5-11 r4 7.9.
    [[nodiscard]] Faith faith(std::int64_t civ) const override;
    [[nodiscard]] std::int64_t faction_god(std::int64_t faction) const override;
    [[nodiscard]] std::int64_t temple_faction(std::int64_t site) const override;
    [[nodiscard]] bool temple_lasts(const State& state, std::int64_t site) const override;
    // FA-02 2.2.
    [[nodiscard]] std::vector<std::int64_t> hidden_in(std::int64_t settlement) const override;

    // P5-11b 4.1 S, 4.4: the smallest faction k with an open cult_in (k, c)
    // of a cult founded in an earlier step, present (not hidden), of a god
    // not of camp 2, and not c's faith; 0 none. deed_suppress writes its
    // cult_suppressed caused by the cult's latest event and `cause`, with
    // the body of 6.10's suppression after its chance draw (the hide draw
    // unchanged), and returns it; fatal when k is not the target.
    [[nodiscard]] std::int64_t suppress_target(const StepContext& context, std::int64_t civ) const;
    std::int64_t deed_suppress(StepContext& context, std::int64_t faction, std::int64_t civ, std::int64_t cause);

    // The rows of table faction (9), ascending id: the cults and, from
    // FA-03, the guilds (kind 2).
    [[nodiscard]] std::vector<db::FactionRow> faction_rows() const;
    // FA-03 3.2: the id the next faction of any kind takes, and a guild row
    // appended with it (fatal unless row.id is that id and row.kind is 2).
    // Every rule of the pantheon acts on factions of kind 1 only.
    [[nodiscard]] std::int64_t next_faction_id() const noexcept {
        return static_cast<std::int64_t>(cults_.size()) + 1;
    }
    void add_faction_seam(const db::FactionRow& row);
    // FA-04 3.4: kind 3 (an order) is accepted by add_faction_seam too.
    // order_state_seam sets the status, ended_year, ending_event and ending
    // of an order's row; fatal unless the row is of kind 3, status is 1, 3,
    // 4 or 5, and (status 3) == (ending 3).
    void order_state_seam(std::int64_t faction, std::int64_t status, std::optional<std::int64_t> ended_year,
                          std::int64_t ending_event, std::int64_t ending);
    // 8.1: the stage's write check.
    [[nodiscard]] bool faction_exists(std::int64_t faction) const noexcept;

    // Inspection (tests, the calibration sweep).
    [[nodiscard]] const PantheonTuning& tuning() const noexcept { return tuning_; }
    [[nodiscard]] const PantheonStats& stats() const noexcept { return stats_; }
    // R(g, c), 0 when the pair has no entry.
    [[nodiscard]] std::int64_t regard(std::int64_t god, std::int64_t civ) const;

private:
    enum ActKind : std::size_t { BLESS = 0, CURSE = 1, CHAMPION = 2, MONSTER = 3, MARK = 4 };
    struct Contribution {
        std::int64_t event = 0, year = 0, points = 0;
    };
    struct PairState {
        std::int64_t regard = 0;
        std::vector<Contribution> contributions;  // append order
        std::optional<std::int64_t> last_act;
    };
    struct GodState {
        std::int64_t id = 0, camp = 1, race = 0;  // race: the creator's race, 0 for the pantheon
        std::string name;
        std::int64_t def = -1;  // FA-02 2.2: index into defs_, -1 the tuning's creator record
        std::vector<std::size_t> monster_kinds;  // indexes of MonstersSubsystem::kinds(), data order
        std::optional<std::int64_t> last_act;
        std::int64_t acts_count = 0;
        std::int64_t live_cult = 0;  // a cult of status 1 or 2, 0 none
    };
    struct Effect {
        std::int64_t kind = 0;  // 1 plenty, 2 withering, 3 valour, 4 defeat
        std::int64_t from = 0, until = 0, event = 0;
    };
    struct Shrine {
        std::int64_t site = 0, region = 0, settlement = 0, origin = 0;
        bool profane = false;
    };
    struct PendingAct {
        std::int64_t event = 0, god = 0, civ = 0;
        std::size_t kind = BLESS;
        bool favourable = true;
        std::int64_t figure = 0;      // a champion
        std::int64_t settlement = 0;  // a mark at a settlement
    };
    struct Cult {
        std::int64_t id = 0;
        std::string name;
        std::int64_t god = 0, civ = 0, founder = 0, seat = 0, seat_settlement = 0;
        std::int64_t founded_year = 0, founding_event = 0;
        std::int64_t status = 1;  // 1 present, 2 hidden, 3 ended
        std::optional<std::int64_t> ended_year;
        std::int64_t ending_event = 0, ending = 0;
        std::int64_t sanctum = 0;
        // FA-03 3.2: 1 a cult, 2 a guild (a row the guilds own; no pantheon rule reads it); FA-04: 3 an order.
        std::int64_t kind = 1, subkind = 0;
    };
    struct Temple {
        std::int64_t site = 0, cult = 0, settlement = 0, civ = 0, origin_event = 0;
        bool open = true;
    };
    struct Candidate {
        std::int64_t god = 0, civ = 0, regard = 0;
    };
    struct Place {
        std::int64_t region = 0, x = 0, y = 0, settlement = 0;
    };

    void prepare(const StepContext& context);
    [[nodiscard]] const GodState& god(std::int64_t id) const;
    [[nodiscard]] const GodActs& acts_of(const GodState& g) const;
    [[nodiscard]] GodState& god(std::int64_t id);
    [[nodiscard]] std::int64_t race_camp(std::int64_t race) const;
    [[nodiscard]] std::int64_t civ_camp(const StepContext& context, std::int64_t civ) const;
    [[nodiscard]] bool kin(const StepContext& context, std::int64_t g, std::int64_t c) const;
    [[nodiscard]] bool foe(const StepContext& context, std::int64_t g, std::int64_t c) const;
    [[nodiscard]] bool alive_visible(const StepContext& context, std::int64_t civ) const;
    [[nodiscard]] std::int64_t activity() const noexcept { return activity_; }

    // 6.2.
    void read_log(StepContext& context);
    // FA-04a 4: the realm ends the log holds past end_cursor_, applied by
    // endings before an entry point outside the pantheon's pass ends a
    // temple or a cult (deed_suppress). No draw.
    void apply_realm_ends(StepContext& context);
    [[nodiscard]] bool realm_end_at(const StepContext& context, std::int64_t event, std::int64_t& civ) const;
    void add(std::int64_t g, std::int64_t c, std::int64_t points, std::int64_t event, std::int64_t year);
    void fade(const StepContext& context);
    // 6.3, 6.4.
    [[nodiscard]] bool is_candidate(const StepContext& context, std::int64_t g, std::int64_t c, const PairState& p,
                                    std::int64_t min_regard) const;
    [[nodiscard]] std::optional<Candidate> best_candidate(const StepContext& context, std::int64_t min_regard) const;
    [[nodiscard]] std::vector<std::int64_t> ranked_causes(const StepContext& context, const PairState& p) const;
    [[nodiscard]] std::array<std::int64_t, 3> kind_weights(const StepContext& context, std::int64_t g, std::int64_t c,
                                                           bool favourable) const;
    [[nodiscard]] bool eligible(const StepContext& context, std::size_t kind, std::int64_t g, std::int64_t c) const;
    [[nodiscard]] bool champion_work(const StepContext& context, std::int64_t c) const;
    [[nodiscard]] std::int64_t home_region(const StepContext& context, std::int64_t c) const;
    [[nodiscard]] std::int64_t capital_region(const StepContext& context, std::int64_t c) const;
    [[nodiscard]] std::vector<std::size_t> sendable_kinds(std::int64_t g) const;
    [[nodiscard]] std::int64_t lair_region(const StepContext& context, std::int64_t c) const;
    [[nodiscard]] std::optional<Place> mark_place(const StepContext& context, std::int64_t c, std::int64_t lead) const;
    [[nodiscard]] std::int64_t act_region(const StepContext& context, std::size_t kind, std::int64_t g,
                                          std::int64_t c, std::int64_t lead) const;
    void spend(std::int64_t g, std::int64_t c, std::int64_t year);
    // 6.6.
    void flare(const StepContext& context);
    // 6.7 to 6.10 (pantheon_cults.cpp).
    void endings(StepContext& context);
    void temples(StepContext& context);
    // Integration E3: the cult rows of the realms ended in the last year.
    void finish(StepContext& context);
    void foundings(StepContext& context);
    void spreads(StepContext& context);
    void faiths(StepContext& context);
    // FA-02 (pantheon_faiths.cpp): the link list of 4, adoption's overlord
    // test, the faith change of 5.2, going under (6), hidden endings (7.1)
    // and uncoverings (7.2).
    struct Link {
        std::int64_t civ = 0, event = 0;
    };
    [[nodiscard]] std::vector<Link> links(std::int64_t a) const;
    [[nodiscard]] std::int64_t overlord_faith(std::int64_t c) const;  // F(Ov(c)) when vassal_faith, else 0
    [[nodiscard]] bool hostile(const StepContext& context, std::int64_t k, std::int64_t c) const;
    bool change_faith(StepContext& context, std::int64_t k, std::int64_t c);
    void creator_and_rivals(const StepContext& context, std::int64_t g, std::int64_t c, std::int64_t event);
    void go_under(StepContext& context, std::int64_t k, std::int64_t c, std::int64_t event,
                  const std::vector<std::int64_t>& temple_towns);
    void hidden_endings(StepContext& context);
    void uncoverings(StepContext& context);
    void close_hidden(StepContext& context, std::int64_t k, std::int64_t u, std::int64_t event);
    void rebuild_hidden_index();
    // The body of a suppression after its chance draw (6.10, P5-11b 4.2):
    // returns the cult_suppressed.
    std::int64_t suppress(StepContext& context, std::int64_t k, std::int64_t c, std::vector<std::int64_t> causes);
    void end_cult(StepContext& context, std::int64_t k, std::int64_t ending, std::int64_t event);
    void end_temple(StepContext& context, Temple& t, std::int64_t ending, std::int64_t event);
    // 6.10 (code 4): the event that the next closing pass ends open temple t
    // with (its settlement's ruin, or the change of owner to a realm outside
    // the cult), 0 when it stays open (also an ending event older than t).
    [[nodiscard]] std::int64_t temple_loss_event(const State& state, const Temple& t) const;
    [[nodiscard]] bool has_open_temple(std::int64_t settlement) const;
    [[nodiscard]] bool cult_in(std::int64_t k, std::int64_t c) const;
    [[nodiscard]] std::int64_t cult_realms(std::int64_t k) const;
    [[nodiscard]] bool opposed_camps(std::int64_t a, std::int64_t b) const noexcept;
    [[nodiscard]] std::vector<std::int64_t> regions_by_hops(const StepContext& context, std::int64_t from,
                                                            std::int64_t hops) const;
    // 4.4: a name of `field` of culture `culture` with {god} = the god's name.
    [[nodiscard]] std::string place_name(const StepContext& context, std::int64_t culture, std::string_view field,
                                         std::uint64_t stream, std::int64_t id, std::int64_t g);
    [[nodiscard]] std::int64_t temper_of(std::int64_t civ) const;

    PeoplesSubsystem& peoples_;
    MonstersSubsystem* sites_ = nullptr;
    FiguresSubsystem* figures_ = nullptr;
    const AllianceView* alliances_ = nullptr;
    const ConflictSubsystem* conflict_ = nullptr;
    const VassalView* vassals_ = nullptr;
    PantheonTuning tuning_;
    std::vector<PantheonGodDef> defs_;
    bool prepared_ = false;
    std::array<std::uint64_t, 14> keys_{};
    std::int64_t activity_ = 1000;  // A
    std::int64_t threshold_ = 0;    // T_d
    std::vector<std::pair<std::int64_t, std::int64_t>> race_camps_;  // (race id, camp), ascending
    std::vector<GodState> gods_;                                     // index id - 1
    // 6.2: (kind key, (god, deed index)) in ascending god, then deed index.
    std::map<std::string, std::vector<std::pair<std::int64_t, std::size_t>>, std::less<>> deeds_by_kind_;
    std::map<std::pair<std::int64_t, std::int64_t>, PairState> pairs_;  // (god, civ)
    std::vector<std::int64_t> drop_next_;  // realms whose ending was read: dropped at the next step
    std::vector<std::vector<Effect>> effects_;  // per civilization (index id - 1)
    std::vector<Shrine> shrines_;               // ascending site
    std::set<std::int64_t> shrine_settlements_;
    std::vector<PendingAct> pending_acts_;      // ascending event
    std::vector<Cult> cults_;                   // index id - 1
    std::vector<Temple> temples_;               // ascending site
    std::map<std::pair<std::int64_t, std::int64_t>, std::int64_t> cult_in_;  // (cult, civ) -> its opening event
    std::map<std::pair<std::int64_t, std::int64_t>, std::int64_t> latest_;   // (cult, civ) -> its latest cult event
    std::map<std::int64_t, std::pair<std::int64_t, std::int64_t>> faith_of_;  // civ -> (cult, cult_adopted)
    std::map<std::int64_t, std::int64_t> faith_since_;  // P5-11 r4 7.9: civ -> the open faith_of's year
    // FA-02 2.3: the open hidden_in rows (faction, settlement) -> their
    // cult_hidden; Moved (1); the followings hidden at each settlement
    // (ascending, rebuilt from hidden_ whenever it changes, for hidden_in()).
    std::map<std::pair<std::int64_t, std::int64_t>, std::int64_t> hidden_;
    std::set<std::int64_t> faith_moved_;
    std::map<std::int64_t, std::int64_t> refuges_;  // FA-02 r2 2.3: open refuge site -> its faction
    std::map<std::int64_t, std::vector<std::int64_t>> hidden_by_settlement_;
    std::map<std::pair<std::int64_t, std::int64_t>, std::int64_t> suppressed_;  // P5-11 12.2: (cult, civ) -> last year
    std::vector<std::pair<std::int64_t, std::int64_t>> ended_realms_;  // (civ, ending event) read this step
    std::int64_t pending_flare_ = 0;
    std::array<std::int64_t, 3> flared_{};  // (god, civ, deed event), 0s none
    std::int64_t phase_seen_ = 0, phase_start_ = 0;
    std::vector<std::pair<std::int64_t, std::string>> culture_keys_;  // (culture id, key), ascending
    stages::PlacenameData placenames_;
    std::int64_t cursor_ = 1;
    // FA-04a 4: the realm ends are collected from end_cursor_ (read_log,
    // finish, apply_realm_ends); the realms ended by apply_realm_ends are
    // given to drop_next_ at the pantheon's next pass, so their pairs drop at
    // the step after that pass as when read_log reads them (reading I-3).
    std::int64_t end_cursor_ = 1;
    std::vector<std::int64_t> drop_later_;
    std::int64_t end_year_ = 0;       // E, the history's span
    bool finished_ = false;           // E3: the finish ran
    std::int64_t settled_cults_ = 0;  // E4: cults founded before this step
    PantheonStats stats_;
};

}  // namespace worldgen::history
