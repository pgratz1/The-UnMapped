#pragma once

// P6-04: the indexes the rules of the stage sites share (private). Built once
// from a SitesInput; every lookup is a binary search over rows in key order or
// an ordered map; nothing depends on pointer values.

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/derive/sites.hpp"
#include "worldgen/history/event_catalogue.hpp"

namespace worldgen::derive::sites_detail {

[[noreturn]] void fail(const std::string& what);
std::string num(std::int64_t v);

template <class Row>
const Row* by_id(std::span<const Row> rows, std::int64_t id) {
    std::size_t lo = 0, hi = rows.size();
    while (lo < hi) {
        const std::size_t mid = lo + (hi - lo) / 2U;
        if (rows[mid].id < id) {
            lo = mid + 1U;
        } else {
            hi = mid;
        }
    }
    return lo < rows.size() && rows[lo].id == id ? &rows[lo] : nullptr;
}

// A battle (2): kinds 22, 23, 71 and 85.
struct Battle {
    std::int64_t id = 0, year = 0, region = 0;
    std::int64_t pass = 0, dead = 0, landing = 0, gate = 0, winner = 0, loser = 0;
};

class Facts {
public:
    explicit Facts(const SitesInput& in);

    const SitesInput& in;

    // Event rows and their parts.
    [[nodiscard]] const db::EventRow* event(std::int64_t id) const;
    [[nodiscard]] std::int64_t role_first(const db::EventRow& e, std::string_view role) const;
    [[nodiscard]] std::int64_t value(const db::EventRow& e, std::string_view key) const;
    [[nodiscard]] std::vector<std::int64_t> causes(std::int64_t event) const;  // ascending
    [[nodiscard]] std::int64_t kind_id(std::string_view key) const { return kind_ids_.at(std::string(key)); }
    [[nodiscard]] bool is_battle_kind(std::int64_t kind) const;

    // Rows by id.
    [[nodiscard]] const db::SettlementRow* settlement(std::int64_t id) const { return by_id(in.settlements, id); }
    [[nodiscard]] const db::SiteRow* site(std::int64_t id) const { return by_id(in.sites, id); }
    [[nodiscard]] const db::FigureRow* figure(std::int64_t id) const { return by_id(in.figures, id); }
    [[nodiscard]] const db::MonsterRow* monster(std::int64_t id) const { return by_id(in.monsters, id); }
    [[nodiscard]] const db::FactionRow* faction(std::int64_t id) const { return by_id(in.factions, id); }
    [[nodiscard]] const db::RegionRow* region_row(std::int64_t id) const { return by_id(in.regions, id); }

    // 2: battles, ascending id.
    [[nodiscard]] const std::vector<Battle>& battles() const noexcept { return battles_; }
    [[nodiscard]] const Battle* battle(std::int64_t id) const;
    // 2: the battle of an 86 (its smallest cause that is a battle), 0 none;
    // 0 also for an event that is not an 86.
    [[nodiscard]] std::int64_t battle_of_fell(std::int64_t event) const;
    // 5.1: whether b is the battle of some 86.
    [[nodiscard]] bool fell_at(std::int64_t battle) const;
    [[nodiscard]] bool barrow_qualifies(const Battle& b, std::int64_t barrow_min_dead) const;

    // 2: a caster's tower (site id), 0 none.
    [[nodiscard]] std::int64_t tower_of(const db::FigureRow& f) const;
    // 5.1 (S-R5): a ruler or caster who died at home.
    [[nodiscard]] bool died_at_home(const db::FigureRow& f) const;
    // The 116s naming f as figure, ascending id.
    [[nodiscard]] std::vector<std::int64_t> buried_events(std::int64_t figure) const;
    // Every (116, figure) pair, ascending (event, figure).
    [[nodiscard]] const std::vector<std::pair<std::int64_t, std::int64_t>>& burials() const noexcept {
        return burials_;
    }
    // 5.1: f is not resting in a barrow (7.1 rule 2) and qualifies for a grave
    // unless it has a tomb; the caller tests the tomb.
    [[nodiscard]] bool rests_in_barrow(const db::FigureRow& f) const;
    // 5.1 with lead ruling L-S2: the origin event of f's grave if f needs one
    // (tomb and barrow aside): its smallest 116, else the event of the open
    // state-5 holding of smallest artifact whose holder is f; 0 none.
    [[nodiscard]] std::int64_t grave_origin(std::int64_t figure) const;
    // L-S2: the figures with no 116 whose grave origin is the holding event e,
    // ascending id.
    [[nodiscard]] std::vector<std::int64_t> holding_graves(std::int64_t event) const;
    // The figures that died at home with death event e, ascending id.
    [[nodiscard]] std::vector<std::int64_t> home_deaths(std::int64_t event) const;

    // 2: monsters.
    [[nodiscard]] static bool alive_at_end(const db::MonsterRow& m) noexcept { return m.status == 1 || m.status == 2; }
    [[nodiscard]] bool horror(const db::MonsterRow& m) const;
    // The event of largest id of kinds 94 to 99 naming m as monster; 0 none.
    [[nodiscard]] std::int64_t last_deep_event(std::int64_t monster) const;
    // m's seal: the last deep event when it is a 95 or a 99; 0 otherwise.
    [[nodiscard]] std::int64_t seal_of(std::int64_t monster) const;
    // 8.2: the event of largest id of kind 95 or 94 with site M; 0 none.
    [[nodiscard]] std::int64_t mine_event(std::int64_t site) const;
    // 2: a mine's depth.
    [[nodiscard]] std::int64_t mine_depth(std::int64_t site) const;
    // 8.2: the smallest monster living at E with lair_site L; 0 none. (P6-04's
    // "alive at E": no wake test, so a horror is an inhabitant.)
    [[nodiscard]] std::int64_t lair_dweller(std::int64_t site) const;
    // P6-04a 2 "living monster near a cell", the one definition of a lure
    // (4.3, L-P11): alive at E, its kind's wake not 3 (deep), its lair_site a
    // site of kind 1 with ended_year NULL.
    [[nodiscard]] bool living_near(const db::MonsterRow& m) const;
    // Whether site L is the lair_site of some monster living_near.
    [[nodiscard]] bool living_lair(std::int64_t site) const;
    // L-P11: whether regions a and b share a region_border row (either order).
    [[nodiscard]] bool borders(std::int64_t a, std::int64_t b) const;
    // The open holdings (to_year NULL), ascending artifact.
    [[nodiscard]] const std::vector<const db::ArtifactHoldingRow*>& open_holdings() const noexcept {
        return open_holdings_;
    }
    // The first holding (smallest artifact) of state 5 whose event is e; null none.
    [[nodiscard]] const db::ArtifactHoldingRow* burial_holding(std::int64_t event) const;
    // The largest book id with author f; 0 none.
    [[nodiscard]] std::int64_t last_book(std::int64_t figure) const;
    // The settlements of region R in ascending (founded_year, id).
    [[nodiscard]] std::vector<const db::SettlementRow*> region_settlements(std::int64_t region) const;
    // Whether a site of kind 1 names settlement s.
    [[nodiscard]] bool lair_on(std::int64_t settlement) const;

    // r3, 2 and 8.2a: the restless dead.
    // An artifact whose god is of camp 2.
    [[nodiscard]] bool evil(std::int64_t artifact) const;
    // f has a corruption (a 118 naming it, or a 117 whose ruler it is) and no
    // 119 naming it with an id above its largest corruption.
    [[nodiscard]] bool walks(std::int64_t figure) const;
    // f holds an open state-5 holding of an evil artifact.
    [[nodiscard]] bool buried_with_evil(std::int64_t figure) const;
    // The ruler of a 117 (the smallest a_id of the ruled rows in force); 0 none.
    [[nodiscard]] std::int64_t ruler_of_corruption(const db::EventRow& e) const;
    // Battle b has a cause of kind 118.
    [[nodiscard]] bool butcher_battle(std::int64_t battle) const;
    // The smallest figure of status 4 whose death event is an 86 with battle b; 0 none.
    [[nodiscard]] std::int64_t first_fallen(std::int64_t battle) const;

private:
    const history::EventCatalogue& catalogue_;
    std::map<std::string, std::int64_t> kind_ids_;
    std::vector<std::int64_t> battle_kinds_;  // ascending
    std::vector<Battle> battles_;
    std::map<std::int64_t, std::int64_t> fell_battle_;  // 86 -> battle (0 none)
    std::vector<std::int64_t> fell_battles_;           // ascending, unique, non-zero
    std::vector<std::pair<std::int64_t, std::int64_t>> towers_;  // (figure, event) of 90 and 109, ascending
    std::vector<std::pair<std::int64_t, std::int64_t>> burials_;  // (116, figure), ascending
    std::vector<std::pair<std::int64_t, std::int64_t>> burials_by_figure_;  // (figure, 116), ascending
    std::map<std::int64_t, std::int64_t> deep_last_;   // monster -> largest 94..99 event
    std::map<std::int64_t, std::int64_t> mine_last_;   // site -> largest 94/95 event with it as site
    std::map<std::int64_t, std::int64_t> mine_depth_;  // site -> largest 93 depth
    std::map<std::int64_t, std::int64_t> lair_dweller_;  // site -> smallest monster alive at E
    std::vector<std::int64_t> living_lairs_;              // ascending, unique (living_lair)
    std::vector<std::pair<std::int64_t, std::int64_t>> borders_;  // (a, b) and (b, a), ascending, unique
    std::vector<std::pair<std::int64_t, std::int64_t>> home_deaths_;  // (death_event, figure), ascending
    std::vector<const db::ArtifactHoldingRow*> open_holdings_;
    std::map<std::int64_t, const db::ArtifactHoldingRow*> burial_holding_;  // event -> smallest artifact
    std::map<std::int64_t, std::int64_t> holding_grave_;                    // L-S2: figure -> holding event
    std::vector<std::pair<std::int64_t, std::int64_t>> holding_graves_;    // L-S2: (event, figure), ascending
    std::map<std::int64_t, std::int64_t> last_book_;
    std::vector<std::int64_t> lair_settlements_;  // ascending, unique
    std::vector<std::int64_t> evil_artifacts_;    // ascending
    std::map<std::int64_t, std::int64_t> last_corruption_;  // figure -> largest 117/118
    std::map<std::int64_t, std::int64_t> last_cast_out_;    // figure -> largest 119
    std::vector<std::int64_t> evil_buried_;       // figures, ascending, unique
    std::vector<std::int64_t> butcher_battles_;   // ascending
    std::map<std::int64_t, std::int64_t> first_fallen_;  // battle -> smallest fallen figure
};

// 5.1 and 5.2 over one set of indexes.
[[nodiscard]] std::vector<SiteIntent> intents_of(const Facts& facts, const SitesTuning& t);
// 6.3 for one intent (placed: the rows placed before it, in id order).
[[nodiscard]] Anchor anchor_for(const Facts& facts, const SitesTuning& t, const SiteIntent& intent,
                                std::span<const db::DerivedSiteRow> placed);
// 6: every intent placed in id order, the taken mask updated after each row.
struct Placed {
    std::vector<db::DerivedSiteRow> rows;
    std::vector<int> levels, anchors;
    std::int64_t fallbacks = 0;
};
[[nodiscard]] Placed place_all(const Facts& facts, const SitesTuning& t, std::span<const SiteIntent> intents);

// The derived rows indexed for 7.1 and 8 (by (origin_event, kind) and id).
class DerivedIndex {
public:
    DerivedIndex(const Facts& facts, std::span<const db::DerivedSiteRow> derived);
    // 7.1: rest(f).
    [[nodiscard]] std::int64_t rest(const db::FigureRow& f) const;
    [[nodiscard]] std::int64_t rest_of(std::int64_t figure) const;
    // The key of derived row k (5.2 as S5 identifies it), 0 when none.
    [[nodiscard]] std::int64_t key(std::size_t k) const { return keys_[k]; }
    [[nodiscard]] const std::vector<std::int64_t>& keys() const noexcept { return keys_; }
    [[nodiscard]] const db::DerivedSiteRow* row(std::int64_t id) const;
    // The key of the derived row with id `id` (0 when none or no key).
    [[nodiscard]] std::int64_t key_of(std::int64_t id) const;
    // The derived rows of kind `kind` with origin e, ascending id.
    [[nodiscard]] std::vector<const db::DerivedSiteRow*> of(std::int64_t event, std::int64_t kind) const;
    // r3, 8.2a: F(s), the figures with rest(f) = s, ascending id.
    [[nodiscard]] std::vector<std::int64_t> resting_in(std::int64_t site) const;

private:
    const Facts& facts_;
    std::span<const db::DerivedSiteRow> derived_;
    std::vector<std::int64_t> keys_;
    std::vector<std::pair<std::pair<std::int64_t, std::int64_t>, std::size_t>> by_origin_;  // ((event, kind), k)
    std::vector<std::pair<std::int64_t, std::int64_t>> resting_;  // (rest, figure), ascending
};

// 8 for one site of either table.
[[nodiscard]] std::optional<db::DungeonTableRow> dungeon_for(const Facts& facts, const DerivedIndex& index,
                                                             std::int64_t barrow_min_dead, std::int64_t site,
                                                             std::int64_t kind, std::int64_t settlement,
                                                             std::int64_t origin_event, std::int64_t key,
                                                             std::int64_t site_monster);
[[nodiscard]] std::vector<db::DungeonTableRow> all_dungeons(const Facts& facts, const DerivedIndex& index,
                                                            std::int64_t barrow_min_dead,
                                                            std::span<const db::DerivedSiteRow> derived);
[[nodiscard]] std::vector<db::EventSiteTableRow> all_links(const Facts& facts, const DerivedIndex& index,
                                                           std::span<const db::DerivedSiteRow> derived);

// P6-04a: the plan of 3 steps 2 to 4 (fallen temples, qualifying artifacts,
// groups and the lair rule); it reads P6-04's derived rows (a kind-16 row in
// `derived` is ignored) and no cell of a den.
struct DenGroup {
    std::int64_t key = 0, region = 0, x = 0, y = 0, origin_year = 0, origin_event = 0;
    std::int64_t lair = 0;                 // 4.3: the lair that takes the group; 0 a den
    std::vector<std::int64_t> artifacts;   // ascending
};
struct PrizePlan {
    std::vector<db::DungeonTableRow> dungeons;                // P6-04 8's rows and 4.4's, ascending site
    std::vector<std::pair<std::int64_t, std::int64_t>> laid;  // (artifact, site), qualifying and laid, ascending
    // L-P7: the other open holdings P6-04 8.3 item 1 places in a dungeon (states 3, 5, and 6 at a standing
    // temple), (artifact, site) with the smallest site, ascending artifact. Prize rows of subkind 1; no tenant.
    std::vector<std::pair<std::int64_t, std::int64_t>> laid_other;
    std::vector<std::int64_t> qualifying;                     // 4.1, ascending
    std::vector<DenGroup> groups;                             // 4.2, ascending key
    std::vector<std::size_t> dens;                            // groups with lair 0, in (origin_event, key) order
};
[[nodiscard]] PrizePlan plan_prizes(const Facts& facts, const DerivedIndex& index, const SitesTuning& t,
                                    const PrizesTuning& pt, std::span<const db::DerivedSiteRow> derived);
// 5.2: the dens of plan.dens placed in that order, ids first_id upward, on
// P6-04's final taken mask (`derived`: P6-04's rows).
[[nodiscard]] Placed place_dens(const Facts& facts, const SitesTuning& t, const PrizesTuning& pt,
                                std::span<const db::DerivedSiteRow> derived, const PrizePlan& plan,
                                std::int64_t first_id);
// 3 steps 6 to 9: the final dungeon rows (ascending site), the event_site
// rows (P6-04's and link 4, ascending (event, site)) and the prize rows.
// den_sites: the site id of each entry of plan.dens (0 when that den has no row).
struct PrizeOutcome {
    std::vector<db::DungeonTableRow> dungeons;
    std::vector<db::EventSiteTableRow> links;
    std::vector<db::DungeonPrizeRow> prizes;
    std::vector<std::pair<std::int64_t, int>> tenant_rules;  // (site, T1..T4) of each site the rule ran for
    bool floor_applied = false;                               // L-P10
    // P6-07b 4.8 (all 0 unless the floor of findables runs).
    std::int64_t floor_added = 0, floor_short = 0, floor_guarded = 0, floor_unguarded = 0;
};
[[nodiscard]] PrizeOutcome finish_prizes(const Facts& facts, const DerivedIndex& index, const SitesTuning& t,
                                         const PrizesTuning& pt, std::span<const db::DerivedSiteRow> derived,
                                         const PrizePlan& plan, std::span<const std::int64_t> den_sites);

}  // namespace worldgen::derive::sites_detail
