#pragma once

// P6-09b: what the files of the stage matter share (private): the lookups
// over a MatterInput (MatterFacts, over the hooks stage's HookFacts), the
// candidate of 4 and the composed matter of 8 to 12. Every lookup is a
// binary search over rows in key order or an id-keyed ordered map; nothing
// depends on pointer values.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "derive/hooks_internal.hpp"
#include "worldgen/derive/matter.hpp"

namespace worldgen::derive::matter_detail {

using hooks_detail::by_id;
using hooks_detail::HookFacts;
using hooks_detail::T_ARTIFACT;
using hooks_detail::T_CIV;
using hooks_detail::T_FACTION;
using hooks_detail::T_FIGURE;
using hooks_detail::T_GOD;
using hooks_detail::T_MONSTER;
using hooks_detail::T_RACE;
using hooks_detail::T_SETTLEMENT;
using hooks_detail::T_SITE;

using Id = std::int64_t;
using Ref = std::pair<Id, Id>;  // (type, id)

[[noreturn]] void fail(const std::string& what);
std::string num(std::int64_t v);

// 4.4: one place in one of four forms; form 0: none.
struct Loc {
    int form = 0;
    Id site = 0, settlement = 0, region = 0, x = 0, y = 0;
    friend bool operator==(const Loc&, const Loc&) = default;
};
// 9.1: the same form and the same site, settlement or region; form 4: the same cell.
[[nodiscard]] bool same_place(const Loc& a, const Loc& b) noexcept;

struct CoreActor {
    int role = 0;
    Id type = 0, id = 0;
};

// 4.1: one candidate.
struct Cand {
    int kind = 0, state = 0;
    Id subject_type = 0, subject = 0;
    Loc heart;
    Id event = 0;
    std::vector<Id> x;  // X(m): ascending, distinct
    std::vector<CoreActor> core;
    std::int64_t bonus = 0, score = 0;
    std::int64_t n_e = 0, n_r = 0, n_u = 0, span = 0;
};
// 6: the total order, largest first.
[[nodiscard]] bool cand_before(const Cand& a, const Cand& b) noexcept;

// 5, 7.2: the thresholds of the kinds, shipped or relaxed.
struct Thresholds {
    std::int64_t relic_min_corruptions = 0, scourge_min_raids = 0, refuge_max_towns = 0, refuge_min_lost = 0,
                 fallen_min_towns = 0, fallen_min_years = 0, fallen_min_remnants = 0, war_min_years = 0,
                 dominion_min_vassals = 0, faith_min_towns = 0, blight_min_strength = 0;
};
[[nodiscard]] Thresholds thresholds_of(const MatterTuning& t, bool relaxed) noexcept;

class MatterFacts {
public:
    explicit MatterFacts(const MatterInput& input);
    const MatterInput& in;
    HookFacts f;

    [[nodiscard]] std::int64_t end_year() const noexcept { return in.world.end_year; }
    [[nodiscard]] const MatterKindData& kind_data(int kind) const;

    // The participants of an event, ascending seq.
    [[nodiscard]] std::span<const db::EventParticipantRow> participants(Id event) const;
    // Some participant of the event is (type, id).
    [[nodiscard]] bool names_entity(Id event, Id type, Id id) const;
    // The first participant (by seq) of that type whose id is not `except`; 0 none.
    [[nodiscard]] Id first_of_type(Id event, Id type, Id except) const;
    // The latest event of xs (ascending) naming (type, id); 0 none.
    [[nodiscard]] Id latest_naming(std::span<const Id> xs, Id type, Id id) const;

    // Places (4.4); form 0 when the entity does not exist.
    [[nodiscard]] Loc site_loc(Id site) const;
    [[nodiscard]] Loc settlement_loc(Id settlement) const;
    [[nodiscard]] Loc region_loc(Id region) const;
    [[nodiscard]] Loc cell_loc(Id region, Id x, Id y) const;
    // 4.8: the seat place of a realm.
    [[nodiscard]] Loc seat_place(Id civ) const;
    // 4.7: loc(a) and its holder realm.
    struct ArtLoc {
        Loc loc;
        Id holder_civ = 0;
    };
    [[nodiscard]] ArtLoc artifact_loc(Id artifact) const;
    // 0: the region name at E.
    [[nodiscard]] std::string region_name_at_end(Id region) const;

    // Structures: the one covering a site (structure_site role 1 or 2; 0
    // none), the hold of a settlement (owner_type 4; the smallest id; 0
    // none), the great ones (ascending id), a structure's owner site (0 when
    // it is not owned by a site) and the sites it covers (ascending).
    [[nodiscard]] Id covering(Id site) const;
    [[nodiscard]] Id hold_of(Id settlement) const;
    [[nodiscard]] const std::vector<Id>& greats() const noexcept { return greats_; }
    [[nodiscard]] bool is_great(Id structure) const;
    [[nodiscard]] Id owner_site(Id structure) const;
    [[nodiscard]] std::vector<Id> covered_sites(Id structure) const;
    // The events with an event_site row for that site, ascending, distinct.
    [[nodiscard]] const std::vector<Id>& events_at_site(Id site) const;
    // The smallest land_mark row with that event; null none.
    [[nodiscard]] const db::LandMarkTableRow* mark_of_event(Id event) const;
    // The realm of the region_control row of the region with to_year NULL; 0 none.
    [[nodiscard]] Id controller(Id region) const;
    // An entity of an actor type (1, 2, 3, 6, 7, 8) exists.
    [[nodiscard]] bool entity_exists(Id type, Id id) const;

private:
    std::map<Id, Id> covering_;
    std::map<Id, Id> hold_of_;
    std::vector<Id> greats_;
    std::map<Id, std::vector<Id>> covered_;
    std::map<Id, std::vector<Id>> events_at_site_;
    std::map<Id, std::size_t> mark_of_event_;
    std::map<Id, Id> controller_;
    std::vector<Id> empty_;
};

// 5, 6: every candidate of K1 to K11, scored, in the total order. skipped
// counts the candidates dropped by 4.4 and 4.5.
[[nodiscard]] std::vector<Cand> build_candidates(const MatterFacts& mf, const MatterTuning& t, bool relaxed,
                                                 std::int64_t& skipped);
// 5: the candidate of a floor kind (12 or 13), scored; nullopt none.
[[nodiscard]] std::optional<Cand> floor_candidate(const MatterFacts& mf, const MatterTuning& t, int kind);

struct ActorOut {
    int role = 0;
    Id type = 0, id = 0, event = 0;
};
struct PlaceOut {
    int role = 0;
    Loc loc;
    Id ref_type = 0, ref_id = 0;
};
struct KeyOut {
    Id type = 0, ref = 0;
    int cls = 0;
    int place = 0;  // a seq of places
    Id holder = 0;
};
// A matter composed by 8 to 11 (hooks and title apart).
struct Composed {
    Cand cand;
    std::vector<ActorOut> actors;
    std::vector<PlaceOut> places;
    std::vector<std::pair<Id, int>> events;  // (event, role), ascending event
    std::vector<KeyOut> keys;
    Id origin_event = 0, chronicle = 0;
    std::vector<std::pair<Id, int>> great_ties;  // rank 1: (great structure, tie 0 to 5), ascending
    std::int64_t great_keyless = 0, keys_short = 0;
    bool widened = false;
    std::string title;
    bool title_fallback = false;
};
// 8 to 11: `great`: as the great matter M1 (keys and the ties of 11).
[[nodiscard]] Composed compose(const MatterFacts& mf, const MatterTuning& t, const Cand& c, bool great);
// 7.2: the widening of a matter that fails the floor test: K13 on step 4,
// and by lead ruling L-B3 the first candidate of an eligible set of 7.1 none
// of whose candidates passes. Rule 1's "other" realm and rule 3's race are
// those of the subject when it is a realm; another subject excludes no realm
// and rule 3 then takes events in ascending id only.
void widen(const MatterFacts& mf, Composed& m);
// Invariant 9: the five counts and the floor test.
struct Richness {
    std::int64_t places = 0, regions = 0, actors = 0, keys = 0, events = 0;
    [[nodiscard]] bool ok() const noexcept {
        return places >= 3 && regions >= 2 && actors >= 2 && keys >= 2 && events >= 3;
    }
};
[[nodiscard]] Richness richness(const Composed& m);
// 12: the links of a matter, (hook, tie) ascending hook.
[[nodiscard]] std::vector<std::pair<Id, int>> hook_links(const MatterFacts& mf, const Composed& m);
// 10.4: sets m.title and m.title_fallback.
void set_title(const MatterFacts& mf, const MatterTuning& t, Composed& m);

// 7: the whole derivation.
struct MatterRun {
    MatterResult result;
};
[[nodiscard]] MatterRun run_matters(const MatterFacts& mf, const MatterTuning& t);

}  // namespace worldgen::derive::matter_detail
