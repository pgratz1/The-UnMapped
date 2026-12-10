#pragma once

// The six guilds (spec docs/specs/fa-03-guilds.md): every world has a
// company of arms and a college of mages (the bright side), a war band and a
// dark college (the dark side), a thieves' guild and an assassins' guild
// (both sides). Each is founded in history by a fitting figure of the
// chronicle (or a founder of record), keeps a mother house, opens chapters
// in towns, follows its realms' capitals, spreads along alliance, trade and
// vassal links or by word, and may be driven out of a realm.
//
// GuildsSubsystem runs in steps T4, T6 (the last year only) and Q4 after
// PantheonSubsystem (3.1). Keyed draws only (streams hist.guilds.*);
// integer arithmetic only; members hold ids. It changes State only through
// open_relation and close_relation (kind chapter); guild factions are
// appended through the pantheon's add_faction_seam, houses through the
// monsters' site seams, founders of record through the figures'
// raise_founder.

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "worldgen/data/content.hpp"
#include "worldgen/db/writer.hpp"
#include "worldgen/history/engine.hpp"
#include "worldgen/history/names.hpp"
#include "worldgen/history/renaming.hpp"
#include <optional>

namespace worldgen::history {

// FA-05 5.3: a guild founding's occasion older than this many years opens "In
// the years after" (value `opener` = occasion + 8). Report wording, not a rule.
inline constexpr std::int64_t OCCASION_LATE_YEARS = 100;

// FA-05 5.3: the 132's `opener` from its `occasion`, the cited occasion
// event's year and the 132's year: 0 with no occasion, the occasion when the
// event is at most OCCASION_LATE_YEARS old, else occasion + 8.
[[nodiscard]] constexpr std::int64_t guild_opener(std::int64_t occasion, std::int64_t occasion_year,
                                                 std::int64_t year) noexcept {
    return occasion == 0 ? 0 : occasion_year >= year - OCCASION_LATE_YEARS ? occasion : occasion + 8;
}

class AllianceView;
class ConflictSubsystem;
class FiguresSubsystem;
class MonstersSubsystem;
class PantheonSubsystem;
class PeoplesSubsystem;
class VassalView;

// One guild definition (10.2), field for field; side 0 both, 1 bright, 2
// dark; founders are fit codes 0 to 7; founder_ages 3 general, 4 hero, 5
// caster.
struct GuildDef {
    std::string key;
    std::int64_t order = 1;
    std::string title, noun, work;
    std::int64_t side = 0, hidden = 0;
    std::vector<std::int64_t> founders;
    std::int64_t founder_ages = 3;
    std::int64_t min_kind = 3, open_permille = 0, late_permille = 1000;
    std::vector<std::string> forms, emblems, house_forms;
    std::vector<std::int64_t> occasions;  // FA-03a 3.2: occasion classes 1 to 8, data order

    friend bool operator==(const GuildDef&, const GuildDef&) = default;
};

// Definition history.guilds (10.4), field for field. The defaults are the
// code default of a hand-made tuning: nothing happens (I0).
struct GuildsTuning {
    std::int64_t enabled = 0;
    std::int64_t found_permille = 0, founder_skill_min = 0, founder_battles_min = 0, founder_slain_min = 0;
    std::int64_t grow_permille = 0, realm_chapters_max = 1, reopen_years = 0;
    std::int64_t spread_permille = 0, spread_step_max = 1, word_permille = 0, word_years = 0;
    std::array<std::int64_t, 3> drive_motive_permille{1000, 1000, 1000};  // just, dark, war (motives 0 to 2)
    std::int64_t return_years = 0;
    // FA-03a 3.1 (generator 0.38.0): drive_permille is replaced by drive_ppm.
    std::int64_t drive_ppm = 0, record_span_permille = 0, record_margin_years = 0, occasion_years = 0;
    std::int64_t return_permille = 0;

    friend bool operator==(const GuildsTuning&, const GuildsTuning&) = default;
};

// The loaded tuning and definitions (definitions sorted by order). FatalError
// "history: tuning: the content has no definition history.guilds" when the
// tuning is absent.
[[nodiscard]] GuildsTuning guilds_tuning_from(const data::ContentSet& content);
[[nodiscard]] std::vector<GuildDef> guild_defs_from(const data::ContentSet& content);

// Counts for the calibration sweep: not stored in the world.
struct GuildsStats {
    std::int64_t founded = 0, renegade = 0;
    std::array<std::int64_t, 9> by_fit{};
    std::int64_t chapters_opened = 0;
    std::array<std::int64_t, 6> by_how{};
    std::int64_t driven_out = 0, houses_moved = 0, chapters_closed = 0;
    std::array<std::int64_t, 9> by_occasion{};               // FA-03a 1.1
    std::int64_t returns = 0, returns_dropped = 0;           // FA-03a 1.3
};

class GuildsSubsystem final : public Subsystem {
public:
    GuildsSubsystem(PeoplesSubsystem& peoples, const data::ContentSet& content);
    // Test seam: a hand-made tuning and definitions.
    GuildsSubsystem(PeoplesSubsystem& peoples, GuildsTuning tuning, std::vector<GuildDef> defs);
    GuildsSubsystem(const GuildsSubsystem&) = delete;
    GuildsSubsystem& operator=(const GuildsSubsystem&) = delete;

    // 3.2: set once by the stage; figures, pantheon and sites are required
    // when the guilds are enabled (a founding without them is fatal).
    void set_figures(FiguresSubsystem* figures) noexcept { figures_ = figures; }
    void set_pantheon(PantheonSubsystem* pantheon) noexcept { pantheon_ = pantheon; }
    void set_sites(MonstersSubsystem* monsters) noexcept { sites_ = monsters; }
    void set_alliances(const AllianceView* alliances) noexcept { alliances_ = alliances; }
    void set_vassals(const VassalView* vassals) noexcept { vassals_ = vassals; }
    void set_conflict(const ConflictSubsystem* conflict) noexcept { conflict_ = conflict; }

    [[nodiscard]] std::span<const Step> steps() const override;  // T4, T6, Q4
    void run(StepContext& context) override;

    // 12.1: the rows of table guild_kind, ascending id.
    [[nodiscard]] std::vector<db::GuildKindRow> guild_kind_rows() const;

    [[nodiscard]] const GuildsTuning& tuning() const noexcept { return tuning_; }
    [[nodiscard]] const GuildsStats& stats() const noexcept { return stats_; }
    [[nodiscard]] std::span<const GuildDef> defs() const noexcept { return defs_; }

private:
    struct Guild {
        std::int64_t id = 0, kind = 0, civ = 0, founder = 0, founded_year = 0, founding_event = 0;
        std::int64_t side = 0;  // K'(g): 0 both or renegade
        bool renegade = false;
        std::string name, emblem;
        std::int64_t house = 0, house_settlement = 0, house_event = 0;
    };
    struct Candidate {
        std::int64_t figure = 0, fit = 0, place = 0;
    };
    struct Link {
        std::int64_t civ = 0, event = 0;
    };

    void prepare(const StepContext& context);
    [[nodiscard]] const GuildDef& def(std::int64_t kind) const;
    [[nodiscard]] std::int64_t civ_side(const StepContext& context, std::int64_t civ) const;
    // K'(s): the guild kind's side when a race of it is present, else 0.
    [[nodiscard]] std::int64_t guilds_side(std::int64_t kind) const;
    [[nodiscard]] bool live(const StepContext& context, std::int64_t civ) const;
    [[nodiscard]] bool of_side(const StepContext& context, std::int64_t side, std::int64_t civ) const;
    [[nodiscard]] bool barred(std::int64_t g, std::int64_t c, std::int64_t year) const;
    [[nodiscard]] bool standing_visible(const StepContext& context, std::int64_t settlement) const;
    // The capital of c when standing and visible, else c's most populous
    // standing visible settlement; 0 none.
    [[nodiscard]] std::int64_t seat_of(const StepContext& context, std::int64_t civ) const;
    [[nodiscard]] std::int64_t capital_ok(const StepContext& context, std::int64_t civ) const;
    [[nodiscard]] std::vector<std::int64_t> reach(const StepContext& context, std::int64_t g) const;
    [[nodiscard]] std::int64_t chapters_in(const StepContext& context, std::int64_t g, std::int64_t civ) const;
    // The opening event of g's chapter in c's settlements with the smallest settlement id (0 none).
    [[nodiscard]] std::int64_t first_chapter_event(const StepContext& context, std::int64_t g, std::int64_t civ) const;
    [[nodiscard]] std::vector<Link> links(std::int64_t a) const;
    [[nodiscard]] bool budget(const StepContext& context, std::int64_t civ) const;
    [[nodiscard]] std::int64_t over_step(const StepContext& context, std::int64_t p) const;
    // FA-03a 1.1: occ(s, c, Y), the latest event of a class of guild kind s
    // naming c in the year window; (class, event), (0, 0) when none.
    struct Occasion {
        std::int64_t occasion = 0, event = 0;
    };
    [[nodiscard]] Occasion occasion(const StepContext& context, std::int64_t kind, std::int64_t civ) const;
    // FA-03a 1.2: Y_rec(s), computed once per guild kind in prepare.
    void record_years(const StepContext& context);

    // 4.
    void foundings(StepContext& context, bool last_year);
    [[nodiscard]] std::vector<Candidate> candidates(const StepContext& context, std::int64_t kind,
                                                    const std::vector<std::int64_t>& living,
                                                    const std::set<std::int64_t>& tried) const;
    [[nodiscard]] std::int64_t place_of(const StepContext& context, std::int64_t side, std::int64_t fit,
                                        std::int64_t figure) const;
    [[nodiscard]] std::int64_t wild_place(const StepContext& context, std::int64_t side, std::int64_t region) const;
    void found(StepContext& context, std::int64_t kind, std::int64_t figure, std::int64_t fit, std::int64_t place,
               std::int64_t side, Occasion occasion);
    // 4.6 (guilds_names.cpp).
    struct NameResult {
        std::string name, emblem;
    };
    [[nodiscard]] NameResult guild_name(const StepContext& context, std::int64_t kind, std::int64_t culture,
                                        std::int64_t place, std::int64_t founder);
    [[nodiscard]] std::optional<std::size_t> fallback_name(
        NameRegistry& registry, const std::vector<std::pair<RenamedName, std::string>>& attempts,
        const std::string& place);
    [[nodiscard]] std::string house_name(const StepContext& context, const Guild& g, std::int64_t site,
                                         std::int64_t settlement);
    // 5.
    void closings(StepContext& context);
    void capitals(StepContext& context);
    void growth(StepContext& context);
    void spread(StepContext& context);
    void open_chapter(StepContext& context, std::int64_t g, std::int64_t u, std::int64_t how, std::int64_t from,
                      std::int64_t link, std::vector<std::int64_t> causes);
    void close_chapter(StepContext& context, std::int64_t g, std::int64_t u, std::int64_t event);
    // 6, 7, 8.
    void house_moves(StepContext& context);
    void driving_out(StepContext& context);
    void returns(StepContext& context);  // FA-03a 1.3
    void end_sweep(StepContext& context);

    PeoplesSubsystem& peoples_;
    GuildsTuning tuning_;
    std::vector<GuildDef> defs_;  // ascending order (index order - 1)
    FiguresSubsystem* figures_ = nullptr;
    PantheonSubsystem* pantheon_ = nullptr;
    MonstersSubsystem* sites_ = nullptr;
    const AllianceView* alliances_ = nullptr;
    const VassalView* vassals_ = nullptr;
    const ConflictSubsystem* conflict_ = nullptr;

    bool prepared_ = false;
    std::array<std::uint64_t, 10> keys_{};
    std::int64_t end_year_ = 0;
    std::vector<std::pair<std::int64_t, std::int64_t>> race_sides_;  // (race id, side), ascending
    std::array<bool, 3> side_present_{};                             // by side 1, 2
    std::map<std::int64_t, std::map<std::string, std::vector<std::string>, std::less<>>> culture_forms_;

    std::array<std::int64_t, 7> by_kind_{};  // the faction id of guild kind s (0 unfounded)
    std::map<std::int64_t, Guild> guilds_;   // by faction id
    std::map<std::pair<std::int64_t, std::int64_t>, std::int64_t> chapters_;   // (guild, settlement) -> opening event
    std::map<std::pair<std::int64_t, std::int64_t>, std::int64_t> bars_;       // (guild, civ) -> B
    std::map<std::pair<std::int64_t, std::int64_t>, std::int64_t> closed_at_;  // (guild, settlement) -> year
    std::map<std::pair<std::int64_t, std::int64_t>, std::int64_t> closed_by_;  // (guild, settlement) -> closing event
    std::set<std::int64_t> founders_;
    std::array<std::int64_t, 7> record_year_{};  // FA-03a 1.2: Y_rec(s), index s
    // FA-03a 1.3: (guild, civ) -> the guild_driven_out awaiting a return.
    std::map<std::pair<std::int64_t, std::int64_t>, std::int64_t> pending_;
    bool swept_ = false;
    std::string fallback_text_;  // the last name fallback_name chose
    GuildsStats stats_;
};

}  // namespace worldgen::history
