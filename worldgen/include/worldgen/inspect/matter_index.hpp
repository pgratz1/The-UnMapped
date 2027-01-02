#pragma once

// P6-09b 15 to 17 (spec docs/specs/p6-09b-great-matter.md), amended by
// P6-09e 16 to 18 (docs/specs/p6-09e-matter-sides.md: sides, endings,
// rumours, links; world report v23): MatterIndex, the
// one reader path of the twelve matter tables (the report, the dossier and the
// viewer load through it), the words of the codes, the block [great_matter]
// of the world report v23, the dossier of `report --matter`, and the rings of
// `render --markers --matter`.
//
// Sorted vectors with binary search; no unordered container. The index holds
// no pointer to the indexes it was loaded with.

#include <functional>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "worldgen/db/reader.hpp"
#include "worldgen/db/result.hpp"
#include "worldgen/inspect/render.hpp"

namespace worldgen::history {
struct LoadedHistory;
}

namespace worldgen::inspect {

class SiteIndex;
class HookIndex;

// A matter is a state of the present: it is shown in the final year of the history only.
[[nodiscard]] constexpr bool matter_visible(std::int64_t year, std::int64_t end_year) noexcept { return year == end_year; }

struct MatterPlace {
    int seq = 0, role = 0, form = 0;
    std::int64_t site = 0, settlement = 0, region = 0, x = 0, y = 0, structure = 0;
    int ref_type = 0;
    std::int64_t ref_id = 0;
    friend bool operator==(const MatterPlace&, const MatterPlace&) = default;
};
struct MatterActor {
    int seq = 0, role = 0, type = 0;
    std::int64_t ref = 0, event = 0;
    // P6-09e 8 to 10.
    int side = 0, stance = 0, toward_type = 0;
    std::int64_t toward = 0;
    int want = 0, want_type = 0;
    std::int64_t want_ref = 0;
    int ending = 0;
    friend bool operator==(const MatterActor&, const MatterActor&) = default;
};
struct MatterEvent {
    std::int64_t event = 0;
    int role = 0;
    friend bool operator==(const MatterEvent&, const MatterEvent&) = default;
};
struct MatterKey {
    int seq = 0, type = 0;
    std::int64_t ref = 0;
    int cls = 0, place = 0;
    std::int64_t holder_civ = 0;
    int reason = 0, reason_type = 0;  // P6-09e 12.2
    std::int64_t reason_ref = 0;
    friend bool operator==(const MatterKey&, const MatterKey&) = default;
};
// P6-09e: one row of matter_side, matter_ending, matter_rumour, matter_link (fields as the columns).
struct MatterSide {
    int seq = 0, rule = 0, lead = 0, want = 0, want_type = 0;
    std::int64_t want_ref = 0;
    int ending = 0, voice = 0, open_type = 0;
    std::int64_t open_ref = 0;
    int service = 0, service_type = 0;
    std::int64_t service_ref = 0, service_hook = 0;
    int place = 0;
    // r3 9.2.2: the actor seq of each co-lead, in the order merged. Not a
    // stored column: MatterIndex::load fills it from the recomputation of
    // GM7; from_rows leaves it as given (empty by default). It is empty
    // when the index is loaded without history, sites and hooks: such a
    // load succeeds only for a world that did not run the stage, and
    // nothing is recomputed in it.
    std::vector<int> co_leads;
    friend bool operator==(const MatterSide&, const MatterSide&) = default;
};
struct MatterEnding {
    int seq = 0, outcome = 0, object_type = 0;
    std::int64_t object = 0;
    int gainer_type = 0;
    std::int64_t gainer = 0;
    int loser_type = 0;
    std::int64_t loser = 0;
    int seal = 0, side = 0;
    friend bool operator==(const MatterEnding&, const MatterEnding&) = default;
};
struct MatterRumour {
    int matter = 0, seq = 0, side = 0, source = 0;
    std::int64_t settlement = 0;
    int point_type = 0;
    std::int64_t point_ref = 0;
    int place = 0;
    friend bool operator==(const MatterRumour&, const MatterRumour&) = default;
};
struct MatterLink {
    int a = 0, b = 0, tie = 0, type = 0;
    std::int64_t ref = 0;
    friend bool operator==(const MatterLink&, const MatterLink&) = default;
};
struct MatterEntry {
    int id = 0, kind = 0, state = 0, floor = 0;
    std::int64_t score = 0;
    int subject_type = 0;
    std::int64_t subject = 0;
    std::string title;
    std::int64_t year = 0, event = 0, origin_event = 0, chronicle = 0;
    std::vector<MatterPlace> places;
    std::vector<MatterActor> actors;
    std::vector<MatterEvent> events;
    std::vector<MatterKey> keys;
    std::vector<std::pair<std::int64_t, int>> hooks;  // (hook id, tie), ascending
    std::vector<MatterSide> sides;      // P6-09e, ascending seq
    std::vector<MatterEnding> endings;  // ascending seq
    std::vector<MatterRumour> rumours;  // ascending seq
    friend bool operator==(const MatterEntry&, const MatterEntry&) = default;
};
// The side of rule 11 of a matter, or null.
[[nodiscard]] const MatterSide* dark_side(const MatterEntry& m) noexcept;
// 6.1 over the stored rows: two sides s < t with openers whose wants are
// opposed (derive::matter_opposed) over equivalent objects.
[[nodiscard]] bool two_sided(const MatterEntry& m) noexcept;
struct MatterDungeon {
    std::int64_t structure = 0;
    int matter = 0, tie = 0;
    friend bool operator==(const MatterDungeon&, const MatterDungeon&) = default;
};
// One row of matter_kind (the viewer's labels).
struct MatterKindEntry {
    int id = 0;
    std::string key, label;
    friend bool operator==(const MatterKindEntry&, const MatterKindEntry&) = default;
};

class MatterIndex {
public:
    // 15: the checks GM0 to GM10, the first failure returned (corrupt_layer;
    // meta_value_invalid for GM1). history, sites and hooks may be null only
    // in a world that did not run the stage (else corrupt_layer "matter: the
    // tables cannot be checked without the history"). A FatalError of
    // places.hpp is returned as "matter: places: ...".
    [[nodiscard]] static db::Result<MatterIndex> load(const db::WorldReader& world,
                                                      const history::LoadedHistory* history, const SiteIndex* sites,
                                                      const HookIndex* hooks);
    // A test seam; ran() true.
    [[nodiscard]] static MatterIndex from_rows(std::vector<MatterEntry> rows, std::vector<MatterDungeon> dungeons,
                                               std::vector<MatterLink> links = {});

    [[nodiscard]] const std::vector<MatterEntry>& rows() const noexcept { return rows_; }  // ascending id
    [[nodiscard]] const MatterEntry* great() const noexcept { return rows_.empty() ? nullptr : &rows_.front(); }
    [[nodiscard]] const std::vector<MatterDungeon>& dungeons() const noexcept { return dungeons_; }  // ascending
    [[nodiscard]] const MatterDungeon* dungeon(std::int64_t structure) const;
    // (matter, actor role; 0 = subject), ascending.
    [[nodiscard]] std::vector<std::pair<int, int>> of_entity(int type, std::int64_t id) const;
    // (matter, place role), ascending.
    [[nodiscard]] std::vector<std::pair<int, int>> at_site(std::int64_t site) const;
    [[nodiscard]] std::vector<std::pair<int, int>> at_settlement(std::int64_t s) const;  // site 0 places
    [[nodiscard]] const std::vector<MatterKindEntry>& kinds() const noexcept { return kinds_; }  // ascending id
    [[nodiscard]] bool ran() const noexcept { return ran_; }
    // P6-09e 17: the rumour rows naming a settlement, ascending (matter, seq): what an inn there can tell.
    [[nodiscard]] std::vector<MatterRumour> heard_in(std::int64_t settlement) const;
    // The rows of matter_link, ascending (a, b, tie, type, ref); those with a or b the matter.
    [[nodiscard]] const std::vector<MatterLink>& links() const noexcept { return links_; }
    [[nodiscard]] std::vector<MatterLink> links_of(int matter) const;

private:
    using Key = std::tuple<std::int64_t, std::int64_t, int, int>;  // (key a, key b, matter, role)
    std::vector<MatterEntry> rows_;
    std::vector<MatterDungeon> dungeons_;
    std::vector<MatterKindEntry> kinds_;
    std::vector<MatterLink> links_;
    std::vector<MatterRumour> by_town_;  // ascending (settlement, matter, seq)
    std::vector<Key> by_entity_, by_site_, by_settlement_;
    bool ran_ = false;
    void build();
};

[[nodiscard]] std::string_view matter_kind_word(int kind) noexcept;   // the key; "" otherwise
[[nodiscard]] std::string_view matter_state_word(int state) noexcept;  // "", "at large", "contained", "unredressed"
// P6-09e r3 18.1, the wording the dossier and the viewer share (print only).
// W5: the state word of a matter; "asleep" for state 1 of a matter of kind
// horror_awake or scourge whose subject monster is asleep at E
// (monster.status 2), which the caller reads and passes.
[[nodiscard]] std::string_view matter_state_text(const MatterEntry& m, bool subject_asleep) noexcept;
// W6: the word of a want or outcome in a matter: 12 is "wake" in a scourge.
[[nodiscard]] std::string matter_want_text(const MatterEntry& m, int want);
// W2: the entity printed for an object or a rumour's pointer: a race in a
// last_refuge matter is its heir realm (the first realm in actor order),
// else the heart's site, settlement or region; any other object is itself.
[[nodiscard]] std::pair<int, std::int64_t> matter_object_entity(const MatterEntry& m, int type, std::int64_t ref);
// W1, W2, W6: the phrase "<want word> <object name>" of a want or outcome
// with its object. who: the party it is said of (the lead of the side, the
// gainer of the ending, the actor of an actor line; (0, 0) none). name
// gives the printed name of an entity. `as_ending`: the form of an ending
// line, where a realm that keeps itself reads "<realm> keeps its vassals"
// (kind dominion) or "<realm> keeps what it holds".
[[nodiscard]] std::string matter_object_phrase(const MatterEntry& m, int want, int object_type, std::int64_t object,
                                               int who_type, std::int64_t who,
                                               const std::function<std::string(int, std::int64_t)>& name,
                                               bool as_ending = false);
// W3: the tail of an ending line by its seal and the type of its object:
// "", "; sealed", "; hidden", "; loosed", "; exposed".
[[nodiscard]] std::string_view matter_seal_text(int seal, int object_type) noexcept;
// "", "threat", "bearer", "heir", "warden", "witness", "patron", "fallen", "people", "party", "voice",
// "holder", "keeper", "host", "order"
[[nodiscard]] std::string_view matter_actor_word(int role) noexcept;
// "", "heart", "approach", "stronghold", "key place", "record", "seat", "scar", "court"
[[nodiscard]] std::string_view matter_place_word(int role) noexcept;
// P6-09e. "", "ally of", "enemy of", "vassal of", "refused", "sheltering", "holding", "hunting", "victim of",
// "speaks for", "patron of"
[[nodiscard]] std::string_view matter_stance_word(int stance) noexcept;
// "", "destroy", "keep sealed", "reopen", "recover", "restore", "keep", "throw off", "possess", "expose",
// "keep hidden", "reconcile", "unleash"
[[nodiscard]] std::string_view matter_want_word(int want) noexcept;
// "", "forged for", "taken from", "buried with", "named in", "held by", "lies at", "prize of", "near"
[[nodiscard]] std::string_view matter_reason_word(int reason) noexcept;
// "standing only", "its own work", "against its foe", "against a monster", "a relic to recover",
// "a town to retake", "its god's work", "its part in the matter"
[[nodiscard]] std::string_view matter_service_word(int service) noexcept;
// "", "first party", "named opponent", "faithful of a god", "shielded realm", "claimant", "holder of the heart",
// "keeper of the seal", "enemy or expeller", "successor", "fallback", "dark party"
[[nodiscard]] std::string_view matter_side_rule_word(int rule) noexcept;
// "", "shares", "meets at", "turns on", "shares the hook", "is bound to"
[[nodiscard]] std::string_view matter_link_word(int tie) noexcept;
// "", "seat", "border", "approach"
[[nodiscard]] std::string_view matter_rumour_word(int source) noexcept;
// "free", "heart", "holds a key", "near", "on its land", "kin"
[[nodiscard]] std::string_view matter_tie_word(int tie) noexcept;

// 17: the block [great_matter] of the world report v23 (empty in a world
// that did not run the stage, after the tables were checked).
[[nodiscard]] db::Result<std::string> great_matter_section(const db::WorldReader& world);
// 17: the dossier of `report --matter`; history_missing "the world has no
// great matter record" in a world that did not run the stage.
[[nodiscard]] db::Result<std::string> matter_dossier(const db::WorldReader& world);

// The index of a world that ran the stage, loaded with every reader it needs
// (the path of the two texts above); history_missing as matter_dossier.
[[nodiscard]] db::Result<MatterIndex> load_matter_index(const db::WorldReader& world);

// 17: `render --markers --matter`: a ring of two cells around the heart of
// matter 1 and a one-cell ring around its other places, in MARKER_MATTER,
// drawn above every glyph. rgb as render_rgb lays it out (width x height
// cells at scale k).
inline constexpr Rgb MARKER_MATTER{235, 60, 200};
void draw_matter_rings(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                       const MatterIndex& matters);

}  // namespace worldgen::inspect
