#pragma once

// P6-07: the lookups the rules of the stage hooks and its reader checks share
// (private). Built once from a HooksInput; every lookup is a binary search over
// rows in key order or an id-keyed ordered map; nothing depends on pointer
// values (relation pointers are kept in table order only).

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "worldgen/derive/hooks.hpp"
#include "worldgen/derive/places.hpp"
#include "worldgen/history/event_catalogue.hpp"

namespace worldgen::derive::hooks_detail {

[[noreturn]] void fail(const std::string& what);
std::string num(std::int64_t v);

template <class Row>
const Row* by_id(std::span<const Row> rows, std::int64_t id) {
    const auto it = std::lower_bound(rows.begin(), rows.end(), id, [](const Row& r, std::int64_t k) { return r.id < k; });
    return it != rows.end() && it->id == id ? &*it : nullptr;
}

inline constexpr std::int64_t T_RACE = 1, T_GOD = 2, T_CIV = 3, T_SETTLEMENT = 4, T_REGION = 5, T_FIGURE = 6,
                              T_FACTION = 7, T_MONSTER = 8, T_SITE = 9, T_ARTIFACT = 10;

// 2, 5.3: one place: a cell, with its site and settlement.
struct Place {
    std::int64_t site = 0, settlement = 0, region = 0, x = 0, y = 0;
    friend bool operator==(const Place&, const Place&) = default;
};

// 6.2: one candidate of a template (5.1), with its rank (7.1).
struct Candidate {
    int templ = 0;
    std::int64_t giver_type = 0, giver_id = 0, target_type = 0, target_id = 0;
    Place place;
    std::int64_t year = 0, event = 0, fallback = 0, floor = 0;
    std::vector<std::int64_t> params;
    std::array<std::int64_t, 3> rank{};
};

class HookFacts {
public:
    explicit HookFacts(const HooksInput& input);
    const HooksInput& in;

    [[nodiscard]] PlaceWorld place_world() const;
    // The catalogue id of an event kind by key; fatal when the catalogue lacks it.
    [[nodiscard]] static std::int64_t kind(std::string_view key);
    [[nodiscard]] const db::EventRow* event(std::int64_t id) const { return by_id(in.events, id); }
    [[nodiscard]] std::int64_t event_kind(std::int64_t id) const;
    // The first participant (by seq) of e in role `role` (by key); 0 none.
    [[nodiscard]] std::int64_t role_first(const db::EventRow& e, std::string_view role) const;
    [[nodiscard]] std::int64_t role_first(std::int64_t event, std::string_view role) const;
    // Some participant of e in role `role` is `id`.
    [[nodiscard]] bool names(const db::EventRow& e, std::string_view role, std::int64_t id) const;
    // The value of key `key` of e (0 when the kind has none or no row).
    [[nodiscard]] std::int64_t value(const db::EventRow& e, std::string_view key) const;
    // The events of a kind, ascending id.
    [[nodiscard]] const std::vector<std::int64_t>& of_kind(std::int64_t kind) const;
    // The events with a participant (type, id), ascending id, no repeats.
    [[nodiscard]] const std::vector<std::int64_t>& of_entity(std::int64_t type, std::int64_t id) const;
    // The events that have `cause` among their causes, ascending id.
    [[nodiscard]] const std::vector<std::int64_t>& caused_by(std::int64_t cause) const;
    // Relation rows of a kind, in table order.
    [[nodiscard]] const std::vector<const db::RelationRow*>& relations(std::string_view kind) const;

    // 2: live realm, alive figure, faction not ended, standing settlement, open site.
    [[nodiscard]] bool live(std::int64_t civ) const;
    [[nodiscard]] bool alive(std::int64_t figure) const;
    [[nodiscard]] bool not_ended(std::int64_t faction) const;
    [[nodiscard]] bool stands(std::int64_t settlement) const;
    [[nodiscard]] bool site_open(std::int64_t site) const;
    [[nodiscard]] bool living_monster(std::int64_t monster) const;
    // The giver test of 5.2 by type (3, 4, 6, 7); false for any other type.
    [[nodiscard]] bool giver_ok(std::int64_t type, std::int64_t id) const;
    // 2: cap(c), the seat place of c.
    [[nodiscard]] std::int64_t cap(std::int64_t civ) const;
    [[nodiscard]] Place seat(std::int64_t civ) const;
    // 5.3: the place of a site (either table), a settlement, a region's seed cell.
    [[nodiscard]] Place site_place(std::int64_t site) const;
    [[nodiscard]] Place settlement_place(std::int64_t settlement) const;
    [[nodiscard]] Place region_place(std::int64_t region) const;
    [[nodiscard]] bool site_exists(std::int64_t site) const;
    // 2: N(p, X); 0 none. d2 of two cells.
    [[nodiscard]] std::int64_t nearest_town(const Place& p, std::int64_t exclude) const;
    [[nodiscard]] static std::int64_t d2(std::int64_t ax, std::int64_t ay, std::int64_t bx, std::int64_t by);
    // 2: the ruler at E of c (0 none).
    [[nodiscard]] std::int64_t ruler_at_end(std::int64_t civ) const;
    // The holdings of an artifact, ascending seq; the open holding (null none).
    [[nodiscard]] std::span<const db::ArtifactHoldingRow> holdings(std::int64_t artifact) const;
    [[nodiscard]] const db::ArtifactHoldingRow* open_holding(std::int64_t artifact) const;
    [[nodiscard]] std::int64_t artifact_class(std::int64_t artifact) const;
    // 2: the prize site of an artifact (0 none).
    [[nodiscard]] std::int64_t prize_site(std::int64_t artifact) const;
    [[nodiscard]] const db::DungeonTableRow* dungeon(std::int64_t site) const;
    // The prizes of a site, ascending id.
    [[nodiscard]] std::vector<const db::DungeonPrizeRow*> prizes_of(std::int64_t site) const;
    // The prize dungeons, ascending site id.
    [[nodiscard]] const std::vector<std::int64_t>& prize_dungeons() const noexcept { return prize_sites_; }
    // P6-04 7.1: rest(f), 0 none.
    [[nodiscard]] std::int64_t rest(std::int64_t figure) const;
    // 2: the order seats: L(o) (0 none), o's open seat (0 none).
    [[nodiscard]] std::int64_t last_seat(std::int64_t order) const;
    // 2 (P6-06): the guilds of learning (ascending id) and H(g) (0 none).
    [[nodiscard]] const std::vector<std::int64_t>& learning_guilds() const noexcept { return learning_guilds_; }
    [[nodiscard]] std::int64_t house(std::int64_t guild) const;
    // 2: side of a race (1 bright, 2 dark, 0 unknown).
    [[nodiscard]] std::int64_t race_side(std::int64_t race) const;
    // The count of 118 naming a as artifact.
    [[nodiscard]] std::int64_t bearer_corruptions(std::int64_t artifact) const;
    // The region R of a settlement's owner chronicle etc.
    [[nodiscard]] const db::RegionRow* region(std::int64_t id) const { return by_id(in.regions, id); }
    // In force at event X (2): since_event < X and (until NULL or until_event > X).
    [[nodiscard]] static bool in_force_at(const db::RelationRow& r, std::int64_t x);

private:
    std::map<std::int64_t, std::vector<std::int64_t>> of_kind_;
    std::map<std::pair<std::int64_t, std::int64_t>, std::vector<std::int64_t>> of_entity_;
    std::map<std::int64_t, std::vector<std::int64_t>> caused_by_;
    std::map<std::string, std::vector<const db::RelationRow*>, std::less<>> relations_;
    std::vector<std::int64_t> standing_;  // standing settlements, ascending id
    std::map<std::int64_t, std::pair<std::size_t, std::size_t>> holdings_;  // artifact -> [begin, end)
    std::map<std::int64_t, std::int64_t> prize_site_;  // artifact -> site of the smallest kind-1 prize
    std::vector<std::int64_t> prize_sites_;
    std::map<std::int64_t, std::int64_t> last_seat_;
    std::vector<std::int64_t> learning_guilds_;
    std::map<std::int64_t, std::int64_t> houses_;
    std::map<std::int64_t, std::int64_t> bearer_corruptions_;
    std::vector<std::int64_t> empty_;
    std::vector<const db::RelationRow*> empty_rel_;
};

// 4: the chronicles of the facts.
ChroniclesResult chronicles_of(const HookFacts& f, const HooksTuning& t);

// 6.2: the candidates of template `number` (1 to 24), before duplicates and
// caps; holds: the (target_type, target_id, event) whose condition at E holds
// (before the giver), for H6. rows_so_far: the rows of templates 1 to
// number - 1 after their caps (T16 reads T7's, T24 T6's). skipped counts 5.2's
// drops.
struct TemplateRun {
    std::vector<Candidate> candidates;
    std::set<std::tuple<std::int64_t, std::int64_t, std::int64_t>> holds;
    std::int64_t skipped = 0;
};
TemplateRun template_candidates(const HookFacts& f, int number, const HooksTuning& t,
                                std::span<const db::ChronicleRow> chronicles, std::span<const Candidate> rows_so_far);

// 6.2 T22's giver for chronicle k (natural, else fallback); false when N is 0.
bool chronicle_giver(const HookFacts& f, const db::ChronicleRow& k, Candidate& c);
// 6.2 T22: the candidate of chronicle k (giver resolved); false when dropped.
bool chronicle_candidate(const HookFacts& f, const db::ChronicleRow& k, Candidate& c);

// The full derivation with the regular rows kept for H7, and the conditions
// of every template for H6.
struct HooksRun {
    HooksResult result;
    std::map<int, std::set<std::tuple<std::int64_t, std::int64_t, std::int64_t>>> holds;
};
HooksRun run_hooks(const HookFacts& f, std::span<const db::ChronicleRow> chronicles, const HooksTuning& t);

}  // namespace worldgen::derive::hooks_detail
