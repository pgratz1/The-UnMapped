#pragma once

// P6-06 9: SpellbookIndex, the one library reader of the copies of the books
// of a world (table spellbook). Every consumer (world report, the viewer,
// P6-07) loads it through SpellbookIndex::load, so every consumer gives the
// same first error (the checks SP0 to SP8 of 10). Sorted vectors only; no
// unordered container.

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "worldgen/db/reader.hpp"
#include "worldgen/db/result.hpp"

namespace worldgen::history {
struct LoadedHistory;
}

namespace worldgen::inspect {

class SiteIndex;

struct SpellbookRow {
    std::int64_t id = 0, book = 0;
    int place = 0, state = 0;
    std::int64_t site = 0, settlement = 0, from_site = 0, event = 0;
    friend bool operator==(const SpellbookRow&, const SpellbookRow&) = default;
};

class SpellbookIndex {
public:
    // Reads spellbook, the meta keys of 8.3 (meta_value_invalid, "meta: <key>
    // is missing or not valid", for a missing or invalid key in a world that
    // ran spellbooks), and through history and sites the inputs of 3 (P6-04's
    // tombs from SiteIndex::resting_place); runs SP0 to SP8 of 10 and returns
    // the first error (corrupt_layer). history and sites may be null only when
    // spellbook is empty.
    [[nodiscard]] static db::Result<SpellbookIndex> load(const db::WorldReader& world,
                                                         const history::LoadedHistory* history,
                                                         const SiteIndex* sites);
    // A test seam: rows already checked, in id order; ran() is true.
    [[nodiscard]] static SpellbookIndex from_rows(std::vector<SpellbookRow> rows);

    // Ascending id.
    [[nodiscard]] const std::vector<SpellbookRow>& rows() const noexcept { return rows_; }
    // The copies of a book, ascending id.
    [[nodiscard]] std::vector<const SpellbookRow*> of_book(std::int64_t book) const;
    // The copies at a site (site != 0), ascending id.
    [[nodiscard]] std::vector<const SpellbookRow*> at_site(std::int64_t site) const;
    // The copies with site 0 (plundered) in a settlement, ascending id.
    [[nodiscard]] std::vector<const SpellbookRow*> at_settlement(std::int64_t settlement) const;
    // The stage spellbooks ran.
    [[nodiscard]] bool ran() const noexcept { return ran_; }

private:
    using Key = std::tuple<std::int64_t, std::int64_t, std::size_t>;  // (key, id, row index), ascending
    std::vector<SpellbookRow> rows_;
    std::vector<Key> by_book_, by_site_, by_settlement_;  // by_settlement_: rows with site 0
    bool ran_ = false;

    void build();
    [[nodiscard]] std::vector<const SpellbookRow*> range(const std::vector<Key>& keys, std::int64_t k) const;
};

// 9: the words of the codes; "" otherwise.
[[nodiscard]] std::string_view copy_place_word(int place) noexcept;  // written, tomb, guild, lore temple, sanctum, remnant
[[nodiscard]] std::string_view copy_state_word(int state) noexcept;  // kept, left, plundered, entombed

// P6-06 11: the section [spellbooks] of the world report v8.
[[nodiscard]] db::Result<std::string> spellbooks_section(const db::WorldReader& world);

}  // namespace worldgen::inspect
