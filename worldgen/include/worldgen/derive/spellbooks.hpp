#pragma once

// P6-06 spellbooks (spec docs/specs/p6-06-spellbooks.md): the pure rules of
// the derivation stage `spellbooks`. From the frozen history and the derived
// sites it derives where the copies of each book history wrote lie at the end
// of history (table spellbook): the tower or library where it was written,
// its author's tomb, the house of a college or coven, the temple of a lore
// following, the sanctums of its realm's following, a sacker's capital, or a
// remnant at its tower. Nothing here changes a row of any other table.
//
// Determinism (15): no draw and no stream; integer ids only; books, guilds
// and sanctums by ascending id; one faith row by smallest a_id; one house by
// smallest site id; the tomb by P6-04's rest(f) (derive::resting_places, the
// one function P6-04 uses); sorted vectors and id-keyed maps only.

#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/data/content.hpp"
#include "worldgen/db/writer.hpp"

namespace worldgen::derive {

// 8.2: spellbook.place and spellbook.state.
inline constexpr std::int64_t PLACE_WRITTEN = 1;
inline constexpr std::int64_t PLACE_TOMB = 2;
inline constexpr std::int64_t PLACE_GUILD = 3;
inline constexpr std::int64_t PLACE_LORE_TEMPLE = 4;
inline constexpr std::int64_t PLACE_SANCTUM = 5;
inline constexpr std::int64_t PLACE_REMNANT = 6;
inline constexpr std::int64_t COPY_KEPT = 1;
inline constexpr std::int64_t COPY_LEFT = 2;
inline constexpr std::int64_t COPY_PLUNDERED = 3;
inline constexpr std::int64_t COPY_ENTOMBED = 4;

// 7: tuning derive.spellbooks; the defaults equal the shipped file.
struct SpellbooksTuning {
    std::int64_t tomb_copy = 1;
    std::int64_t guild_copy = 1;
    std::int64_t lore_temple_copy = 1;
    std::int64_t sanctum_copy = 1;
    std::int64_t plunder = 1;
    std::int64_t remnant = 1;
    friend bool operator==(const SpellbooksTuning&, const SpellbooksTuning&) = default;
};
// One field of SpellbooksTuning: its name, its range (7) and its member.
struct SpellbooksField {
    std::string_view name;
    std::int64_t min = 0, max = 1;
    std::int64_t SpellbooksTuning::*member = nullptr;
};
// The six fields in the table's order.
[[nodiscard]] std::span<const SpellbooksField> spellbooks_fields() noexcept;
// The definition derive.spellbooks of the content; FatalError when absent.
[[nodiscard]] SpellbooksTuning spellbooks_tuning_from(const data::ContentSet& content);

// 8.3: the meta keys, "spellbooks.<field>" for each field and the two counts.
inline constexpr std::string_view META_SPELLBOOKS_PREFIX = "spellbooks.";
inline constexpr std::string_view META_SPELLBOOKS_LOST = "spellbooks.lost";
inline constexpr std::string_view META_SPELLBOOKS_REMNANTS = "spellbooks.remnants";
// The eight keys in key (byte) order, as the stage writes them.
[[nodiscard]] std::vector<std::string> spellbooks_meta_keys();

// 8.3 and 10 SP1: the tuning and the two counts echoed in meta (meta(key)
// gives the text of a key, nullopt when absent). bad_key names the first key
// (in the order of spellbooks_meta_keys) that is missing, not canonical or out
// of range.
struct SpellbooksMeta {
    SpellbooksTuning tuning;
    std::int64_t lost = 0, remnants = 0;
    std::optional<std::string> bad_key;
};
template <class MetaFn>
[[nodiscard]] SpellbooksMeta spellbooks_meta_from(const MetaFn& meta);

// Everything the rules read (3), rows in key order. tombs: (figure, tomb)
// for every caster figure whose rest(f) (P6-04 7.1) is a derived_site row of
// kind 13, ascending figure (caster_tombs builds it).
struct SpellbooksInput {
    std::span<const db::BookRow> books;
    std::span<const db::FigureRow> figures;
    std::span<const db::SiteRow> sites;
    std::span<const db::DerivedSiteRow> derived_sites;
    std::span<const db::SettlementRow> settlements;
    std::span<const db::CivilizationRow> civilizations;
    std::span<const db::EventRow> events;
    std::span<const db::EventParticipantRow> event_participants;
    std::span<const db::RelationRow> relations;
    std::span<const db::FactionRow> factions;
    std::span<const db::GodRow> gods;
    std::span<const db::GuildKindRow> guild_kinds;
    std::span<const std::pair<std::int64_t, std::int64_t>> tombs;
};

// 2: the tombs of the casters from P6-04's resting places: resting is the
// (figure, rest(f)) list of derive::resting_places (ascending figure); the
// pairs whose site is a kind-13 derived row and whose figure is a caster
// (role 5), ascending figure.
[[nodiscard]] std::vector<std::pair<std::int64_t, std::int64_t>> caster_tombs(
    std::span<const std::pair<std::int64_t, std::int64_t>> resting, std::span<const db::FigureRow> figures,
    std::span<const db::DerivedSiteRow> derived_sites);

// 4 to 6: the rows (ids 1, 2, ... in the order of 6), the copies lost by F2
// and the remnants. FatalError "spellbooks: ..." for a book whose tower does
// not exist.
struct SpellbooksResult {
    std::vector<db::SpellbookTableRow> rows;
    std::int64_t lost = 0;
    std::int64_t remnants = 0;
};
[[nodiscard]] SpellbooksResult derive_spellbooks(const SpellbooksInput& input, const SpellbooksTuning& t);

// 10: the reader checks SP2 to SP8 (SP0 and SP1 are the loader's, before
// this), the first failure returned. dungeons: table dungeon, ascending site.
// input may be null only when the world has no history (then SP5 to SP8 are
// skipped and every reference check of SP3 fails).
struct SpellbookCheckWorld {
    bool ran = false;       // meta.stages holds spellbooks
    SpellbooksMeta meta;    // from meta, when ran
};
[[nodiscard]] std::optional<std::string> spellbook_tables_problem(std::span<const db::SpellbookTableRow> rows,
                                                                  const SpellbookCheckWorld& world,
                                                                  const SpellbooksInput* input,
                                                                  std::span<const db::DungeonTableRow> dungeons);

// --- template definition ---------------------------------------------------------------

namespace spellbooks_detail {
[[nodiscard]] std::optional<std::int64_t> parse_meta_value(const std::optional<std::string>& text, std::int64_t min,
                                                           std::int64_t max);
}

template <class MetaFn>
SpellbooksMeta spellbooks_meta_from(const MetaFn& meta) {
    SpellbooksMeta r;
    for (const std::string& key : spellbooks_meta_keys()) {
        std::int64_t* target = nullptr;
        std::int64_t max = 1;
        if (key == META_SPELLBOOKS_LOST) {
            target = &r.lost;
            max = std::numeric_limits<std::int64_t>::max();
        } else if (key == META_SPELLBOOKS_REMNANTS) {
            target = &r.remnants;
            max = std::numeric_limits<std::int64_t>::max();
        } else {
            for (const SpellbooksField& f : spellbooks_fields()) {
                if (key.substr(META_SPELLBOOKS_PREFIX.size()) == f.name) {
                    target = &(r.tuning.*(f.member));
                    max = f.max;
                }
            }
        }
        const std::optional<std::int64_t> v = spellbooks_detail::parse_meta_value(meta(key), 0, max);
        if (!v || target == nullptr) {
            r.bad_key = key;
            return r;
        }
        *target = *v;
    }
    return r;
}

}  // namespace worldgen::derive
