#pragma once

// P6-06 5 (spec docs/specs/p6-06-spellbooks.md): the fate of a place at the
// end of history, as pure functions of committed rows. Written for the copies
// of books (stage spellbooks) and to be called unchanged by P6-07's placed
// chronicles: what became of a thing kept at a site when its town was sacked,
// ruined or left, or its site ended.
//
// Determinism (15): integer ids only; every lookup a binary search over rows
// in key order; "first" by seq; nothing depends on pointer values.

#include <cstdint>
#include <span>
#include <string_view>

#include "worldgen/db/writer.hpp"

namespace worldgen::derive {

// 5.2: the outcome codes of place_fate (P6-06 8.2's state 1 to 3).
inline constexpr std::int64_t FATE_KEPT = 1;
inline constexpr std::int64_t FATE_LEFT = 2;
inline constexpr std::int64_t FATE_PLUNDERED = 3;

// The committed rows the helpers read, each in key order (ascending id;
// participants ascending (event, seq)). P6-07 10.1: this is a precondition of
// every lookup (binary searches); a caller runs check_place_world once before
// the first lookup, in every build.
struct PlaceWorld {
    std::span<const db::SettlementRow> settlements;
    std::span<const db::CivilizationRow> civilizations;
    std::span<const db::EventRow> events;
    std::span<const db::EventParticipantRow> event_participants;
    std::span<const db::SiteRow> sites;
    std::span<const db::DerivedSiteRow> derived_sites;
};

// P6-07 10.1: an O(n) pass over every span of w; FatalError "places: <table>
// rows are not in key order" (settlement, civilization, event,
// event_participant, site, derived_site) for the first span out of order.
void check_place_world(const PlaceWorld& w);

// The first participant (by seq) of event e in role `role`, the role found
// by key through the compiled event catalogue; 0 when none. participants in
// ascending (event, seq). The one lookup of a role for places and spellbooks
// (P6-06 audit A2).
[[nodiscard]] std::int64_t first_in_role(std::span<const db::EventParticipantRow> participants, const db::EventRow& e,
                                         std::string_view role);

// 2: settlement u stands at E (it exists and its ruined_year is NULL).
[[nodiscard]] bool settlement_stands(const PlaceWorld& w, std::int64_t settlement);
// 2: site s (of either table) is open at E: a site row with ended_year NULL,
// or any derived_site row. False for an id of neither table.
[[nodiscard]] bool site_open_at_end(const PlaceWorld& w, std::int64_t site);
// The settlement column of site s of either table; FatalError "places: site
// s<id> does not exist" for an id of neither table.
[[nodiscard]] std::int64_t site_settlement(const PlaceWorld& w, std::int64_t site);

// 5.1: plunder_target(u).
enum class PlunderKind : std::uint8_t {
    none = 0,     // u is not a sacked town (standing, or ruined by another kind of event)
    capital = 1,  // carried to the sacker's standing capital
    lost = 2,     // the sacker has no standing capital (ended, none, u itself, or ruined)
};
struct Plunder {
    PlunderKind kind = PlunderKind::none;
    std::int64_t capital = 0;  // C when kind is capital
    std::int64_t sack = 0;     // u.ruin_event when u is a sacked town
    std::int64_t sacker = 0;   // S, the sack's attacker (0 when it names none)
    friend bool operator==(const Plunder&, const Plunder&) = default;
};
[[nodiscard]] Plunder plunder_target(const PlaceWorld& w, std::int64_t settlement);

// 5.2: place_fate(s) for a thing at site s whose reason is `event`.
struct FateOptions {
    bool plunder = true;        // F1 and F2 apply
    bool keeper_ended = false;  // F3 needs the keeper alive (a sanctum's following ended: F4)
};
struct PlaceFate {
    int rule = 0;      // 1 to 4: F1 to F4
    bool lost = false; // F2: no row
    std::int64_t state = 0, site = 0, settlement = 0, from_site = 0, event = 0;
    friend bool operator==(const PlaceFate&, const PlaceFate&) = default;
};
[[nodiscard]] PlaceFate place_fate(const PlaceWorld& w, std::int64_t site, std::int64_t event, const FateOptions& o);

// P6-07 10.2: the smallest derived_site id of kind 15 (ruin) with that
// settlement; 0 none.
[[nodiscard]] std::int64_t ruin_site_of(const PlaceWorld& w, std::int64_t settlement);

// P6-07 10.2: settlement_fate(u) for a thing kept in settlement u whose reason
// is `event` (o.keeper_ended is ignored); rule 1 to 4 for S1 to S4: S1
// plundered to the sacker's capital, S2 lost (lost true, the other fields as
// S4), S3 kept in u standing, S4 left at u's ruin. FatalError "places:
// settlement u<id> does not exist".
[[nodiscard]] PlaceFate settlement_fate(const PlaceWorld& w, std::int64_t settlement, std::int64_t event,
                                        const FateOptions& o);

}  // namespace worldgen::derive
