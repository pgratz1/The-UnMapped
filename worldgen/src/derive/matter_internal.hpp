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
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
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
    std::int64_t n_d = 0, age = 0;  // P6-09e 5
    // P6-09e 9.2: what the side rules of the kind read besides the core:
    // K9: V, every vassal by (since, id); K14: the realms named as
    // `civilization` by a counted civ_seceded, ascending, distinct.
    std::vector<Id> aux;
};
// 6: the total order, largest first.
[[nodiscard]] bool cand_before(const Cand& a, const Cand& b) noexcept;

// 5, 7.2: the thresholds of the kinds, shipped or relaxed.
struct Thresholds {
    std::int64_t relic_min_corruptions = 0, scourge_min_raids = 0, refuge_max_towns = 0, refuge_min_lost = 0,
                 fallen_min_towns = 0, fallen_min_years = 0, fallen_min_remnants = 0, war_min_years = 0,
                 dominion_min_vassals = 0, faith_min_towns = 0, blight_min_strength = 0;
    std::int64_t besieged_min_lost = 0, besieged_permille = 0, enmity_min_wars = 0;  // P6-09e 4.4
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

    // --- P6-09e ---
    // 0: the heart entity of a heart.
    [[nodiscard]] static Ref heart_entity(const Loc& heart);
    // 0: the war_declared events naming both realms, ascending; wars(p, q) is their number.
    [[nodiscard]] const std::vector<Id>& war_events(Id p, Id q) const;
    [[nodiscard]] std::int64_t wars(Id p, Id q) const { return static_cast<std::int64_t>(war_events(p, q).size()); }
    // Every pair (smaller id, larger id) with a war_declared, ascending.
    [[nodiscard]] const std::map<std::pair<Id, Id>, std::vector<Id>>& war_pairs() const noexcept { return wars_; }
    // The causes of an event (event_cause rows with event = it), ascending.
    [[nodiscard]] const std::vector<Id>& causes_of(Id event) const;
    // The events naming both realms as type-3 participants, ascending.
    [[nodiscard]] std::vector<Id> naming_both(Id p, Id q) const;
    // A relation row of that kind in force at E from (a_type, a) to (b_type, b).
    [[nodiscard]] bool in_force(std::string_view kind, Id a_type, Id a, Id b_type, Id b) const;
    // A realm-to-realm row of that kind in force at E joining p and q, in either order.
    [[nodiscard]] bool joined(std::string_view kind, Id p, Id q) const;
    // The realms joined to c by a realm-to-realm row of that kind in force, ascending, distinct.
    [[nodiscard]] const std::vector<Id>& partners(std::string_view kind, Id c) const;
    [[nodiscard]] bool at_odds(Id p, Id q) const { return joined("war", p, q) || joined("enmity", p, q); }
    // The since_event of the vassal row in force with a_id v and b_id o; 0 none.
    [[nodiscard]] Id vassal_since(Id v, Id o) const;
    // 0: S(o) and M(o).
    [[nodiscard]] Id serves(Id order) const;
    [[nodiscard]] Id master(Id order) const;
    // 0: aggrieved vassal v of overlord o.
    [[nodiscard]] bool aggrieved(Id v, Id o) const;
    // 0: evil god, evil race, evil realm (a realm of an evil race, live or not).
    [[nodiscard]] bool evil_god(Id god) const;
    [[nodiscard]] bool evil_realm(Id civ) const;
    // A cult: a faction of kind 1, not ended; an order: of kind 3, not ended.
    [[nodiscard]] bool is_cult(Id faction) const;
    [[nodiscard]] bool is_order(Id faction) const;
    // The standing settlements of the hidden_in rows in force of a cult, ascending, distinct.
    [[nodiscard]] std::vector<Id> hidden_towns(Id cult, bool standing_only) const;
    // 7.2 step 7: the holder of a heart; 0 none.
    [[nodiscard]] Id heart_holder(const Loc& heart) const;
    // 12.1: where the voice of a lead is found; form 0 none.
    [[nodiscard]] Loc court_of(Id type, Id id) const;
    // 10.2: H(obj), (0, 0) none.
    [[nodiscard]] Ref holder_of_object(Id type, Id id) const;
    // The latest race_relation band of two races; -1 none.
    [[nodiscard]] std::int64_t race_band(Id a, Id b) const;

    // --- P6-09e r3 (round 2) ---
    // 0: R(p), the realm of an entity: a realm itself, a figure's civ, an
    // order's S(o) else its civ; 0 for any other entity and for a result
    // that is not a live realm.
    [[nodiscard]] Id realm_of(const Ref& p) const;
    // 0: parted(p, q), and the freed realm of the pair (0 when not parted).
    [[nodiscard]] bool parted(Id p, Id q) const { return freed_of(p, q) != 0; }
    [[nodiscard]] Id freed_of(Id p, Id q) const;
    // 0: K(a), the realm that cast the artifact out and has not taken it back; 0 none.
    [[nodiscard]] Id cast_out(Id artifact) const;
    // The largest since_event of the rows of that kind in force at E joining
    // the realms p and q in either order; 0 none.
    [[nodiscard]] Id bond_since(std::string_view kind, Id p, Id q) const;
    // 0: dead(x), the sum of the values dead, winner_dead and loser_dead.
    [[nodiscard]] std::int64_t dead(Id event) const;
    // 4.3.1: W of a K6 candidate with a foe, ascending; empty otherwise.
    [[nodiscard]] std::vector<Id> refuge_wars(const Cand& c) const;

private:
    std::map<Id, Id> covering_;
    std::map<Id, Id> hold_of_;
    std::vector<Id> greats_;
    std::map<Id, std::vector<Id>> covered_;
    std::map<Id, std::vector<Id>> events_at_site_;
    std::map<Id, std::size_t> mark_of_event_;
    std::map<Id, Id> controller_;
    std::vector<Id> empty_;
    std::map<std::pair<Id, Id>, std::vector<Id>> wars_;
    std::map<Id, std::vector<Id>> causes_;
    using ForceKey = std::tuple<std::string, Id, Id, Id, Id>;  // (kind, a_type, a, b_type, b)
    std::set<ForceKey> in_force_;
    std::map<std::tuple<std::string, Id, Id>, Id> bond_since_;  // (kind, smaller realm, larger realm)
    std::map<std::pair<Id, Id>, std::pair<Id, Id>> parted_;     // (smaller, larger) -> (z, the freed realm)
    std::map<std::pair<std::string, Id>, std::vector<Id>, std::less<>> partners_;
    std::map<std::pair<Id, Id>, Id> vassal_since_;
    std::map<Id, Id> serves_;
    std::map<Id, Id> masters_;
    std::set<Id> grievance_;  // the realms that are giver or target of a vassal_grievance hook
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
    // P6-09e 8 to 10.
    int side = 0, stance = 0;
    Id toward_type = 0, toward = 0;
    int want = 0;
    Id want_type = 0, want_ref = 0;
    int ending = 0;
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
    int reason = 0;  // P6-09e 12.2
    Id reason_type = 0, reason_ref = 0;
};
// P6-09e 9: one side.
struct SideOut {
    int rule = 0;
    Id lead_type = 0, lead = 0;
    int want = 0;
    Id want_type = 0, want_ref = 0;
    int lead_seq = 0, ending = 0, voice = 0;  // actor seq, ending seq, actor seq
    Id open_type = 0, open_ref = 0;
    int service = 0;
    Id service_type = 0, service_ref = 0, service_hook = 0;
    int place = 0;  // the seq of its court, 0 none
    // r3: 9.2.2 the co-leads in the order merged, and their actor seqs;
    // 11.1, 11.1.1: the voice as a figure (0 none; a figure lead is its own
    // voice and has 0 here) and, for a voice borrowed by rows 2 to 4, the
    // realm at whose seat the court is.
    std::vector<Ref> co_leads;
    std::vector<int> co_lead_seqs;
    Id voice_figure = 0, court_realm = 0;
};
// P6-09e 10.2: one ending.
struct EndingOut {
    int outcome = 0;
    Id object_type = 0, object = 0, gainer_type = 0, gainer = 0, loser_type = 0, loser = 0;
    int seal = 0, side = 0;
};
// P6-09e 12.5: one rumour row.
struct RumourOut {
    int side = 0, source = 0;
    Id settlement = 0, point_type = 0, point_ref = 0;
    int place = 0;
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
    // P6-09e.
    std::vector<SideOut> sides;
    std::vector<EndingOut> endings;
    std::vector<RumourOut> rumours;
    std::vector<std::pair<Id, int>> hooks;  // 12.3: (hook, tie), ascending hook
    std::vector<Id> victims;                // 9.6: V of the dark thing, ascending (empty outside kinds 1, 2, 3, 5)
    std::vector<Id> victims_plus;           // 9.5.1: V+, ascending (empty outside kinds 1, 2, 3, 5)
    std::size_t advocates = 0;              // 7.2 step 10: the rows it added, the last of `actors`
    int dark_step = 0;                      // 9.6: the step of DARK that gave the lead; 0 none
    bool two_sided = false, sideless = false;
};
// 8 to 11: `great`: as the great matter M1 (keys and the ties of 11).
[[nodiscard]] Composed compose(const MatterFacts& mf, const MatterTuning& t, const Cand& c, bool great);
// 7.2: the widening of a matter that fails the floor test: K13 on step 4,
// and by lead ruling L-B3 the first candidate of an eligible set of 7.1 none
// of whose candidates passes. Rule 1's "other" realm and rule 3's race are
// those of the subject when it is a realm; another subject excludes no realm
// and rule 3 then takes events in ascending id only.
void widen(const MatterFacts& mf, Composed& m);
// Invariant 9: the five counts and the floor test (P6-09e 6.2: the actors of
// steps 1 to 8, so neither voices nor the advocates of step 10).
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

// --- P6-09e (matter_sides.cpp, matter_links.cpp, matter_rumours.cpp) ---
// The (type, id) of an actor or object is usable as a lead: an entity that
// exists; a realm live, a faction not ended, a figure alive.
// 9.2, 9.6, 9.3: the sides of the candidate (leads, wants, rules), before the
// actors; sets m.sides, m.victims, m.dark_step.
void build_sides(const MatterFacts& mf, const MatterTuning& t, Composed& m);
// 7.2 steps 8 and 9, 8, 9.5, 10, 11: keepers, voices and openers, stances,
// the side, want and ending of every actor, the endings, the hooks of 12.3,
// the services, the rumours of 12.5, and two_sided of 6.1.
void finish_sides(const MatterFacts& mf, const MatterTuning& t, Composed& m, bool great);
// 8, 9.5, 9.5.1, 10.1, 10.3: the stance, side, want and ending of every
// actor and the advocates of step 10 (again after the widening, which drops
// the advocates of the first pass before it adds its rows).
void assign_stances(const MatterFacts& mf, Composed& m);
// 8: the first of the tests 1 to 7 that p passes against q, as its stance; 0 none. x: X, ascending.
[[nodiscard]] int stance_between(const MatterFacts& mf, Ref p, Ref q, std::span<const Id> x, int last_test);
// 9.4: two wants with their objects are opposed in a matter of that subject and heart.
[[nodiscard]] bool opposed(const Cand& c, int want_a, Ref obj_a, int want_b, Ref obj_b);
// 12.5: the rumour rows of a composed matter.
void compose_rumours(const MatterFacts& mf, const MatterTuning& t, Composed& m);
// 12.4: the links of the stored matters (matter ids 1, 2, ... in order), ascending.
[[nodiscard]] std::vector<db::MatterLinkRow> matter_links(const MatterFacts& mf, std::span<const Composed* const> matters);
// 12.3: the approach town of a heart (N(heart cell, the heart's settlement)); 0 none.
[[nodiscard]] Id approach_town(const MatterFacts& mf, const Loc& heart);
// 9.2: the first core actor of a role and type; 0 none.
[[nodiscard]] Id core_first(const Cand& c, int role, Id type);

// 7: the whole derivation.
struct MatterRun {
    MatterResult result;
};
[[nodiscard]] MatterRun run_matters(const MatterFacts& mf, const MatterTuning& t);

}  // namespace worldgen::derive::matter_detail
