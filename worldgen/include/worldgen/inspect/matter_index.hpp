#pragma once

// P6-09b 15 to 17 (spec docs/specs/p6-09b-great-matter.md): MatterIndex, the
// one reader path of the eight matter tables (the report, the dossier and the
// viewer load through it), the words of the codes, the block [great_matter]
// of the world report v22, the dossier of `report --matter`, and the rings of
// `render --markers --matter`.
//
// Sorted vectors with binary search; no unordered container. The index holds
// no pointer to the indexes it was loaded with.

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
    friend bool operator==(const MatterKey&, const MatterKey&) = default;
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
    friend bool operator==(const MatterEntry&, const MatterEntry&) = default;
};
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
    // 15: the checks GM0 to GM8, the first failure returned (corrupt_layer;
    // meta_value_invalid for GM1). history, sites and hooks may be null only
    // in a world that did not run the stage (else corrupt_layer "matter: the
    // tables cannot be checked without the history"). A FatalError of
    // places.hpp is returned as "matter: places: ...".
    [[nodiscard]] static db::Result<MatterIndex> load(const db::WorldReader& world,
                                                      const history::LoadedHistory* history, const SiteIndex* sites,
                                                      const HookIndex* hooks);
    // A test seam; ran() true.
    [[nodiscard]] static MatterIndex from_rows(std::vector<MatterEntry> rows, std::vector<MatterDungeon> dungeons);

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

private:
    using Key = std::tuple<std::int64_t, std::int64_t, int, int>;  // (key a, key b, matter, role)
    std::vector<MatterEntry> rows_;
    std::vector<MatterDungeon> dungeons_;
    std::vector<MatterKindEntry> kinds_;
    std::vector<Key> by_entity_, by_site_, by_settlement_;
    bool ran_ = false;
    void build();
};

[[nodiscard]] std::string_view matter_kind_word(int kind) noexcept;   // the key; "" otherwise
[[nodiscard]] std::string_view matter_state_word(int state) noexcept;  // "", "at large", "contained", "unredressed"
// "", "threat", "bearer", "heir", "warden", "witness", "patron", "fallen", "people", "party"
[[nodiscard]] std::string_view matter_actor_word(int role) noexcept;
// "", "heart", "approach", "stronghold", "key place", "record", "seat", "scar"
[[nodiscard]] std::string_view matter_place_word(int role) noexcept;
// "free", "heart", "holds a key", "near", "on its land", "kin"
[[nodiscard]] std::string_view matter_tie_word(int tie) noexcept;

// 17: the block [great_matter] of the world report v22 (empty in a world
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
