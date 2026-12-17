#pragma once

// P6-06: the lookups the rules of the stage spellbooks and its reader checks
// share (private). Built once from a SpellbooksInput; every lookup is a binary
// search over rows in key order or an id-keyed ordered map; nothing depends
// on pointer values (the relation pointers are kept in table order only).

#include <algorithm>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "worldgen/derive/places.hpp"
#include "worldgen/derive/spellbooks.hpp"
#include "worldgen/history/event_catalogue.hpp"

namespace worldgen::derive::spellbooks_detail {

[[noreturn]] void fail(const std::string& what);
std::string num(std::int64_t v);

template <class Row>
const Row* by_id(std::span<const Row> rows, std::int64_t id) {
    const auto it = std::lower_bound(rows.begin(), rows.end(), id, [](const Row& r, std::int64_t k) { return r.id < k; });
    return it != rows.end() && it->id == id ? &*it : nullptr;
}

class BookFacts {
public:
    explicit BookFacts(const SpellbooksInput& input);
    const SpellbooksInput& in;

    [[nodiscard]] const db::EventRow* event(std::int64_t id) const;
    // The first participant (by seq) of e in role `role` (by key); 0 none.
    [[nodiscard]] std::int64_t role_first(const db::EventRow& e, std::string_view role) const;
    // 2: the last book of a figure (largest id with that author); 0 none.
    [[nodiscard]] std::int64_t last_book(std::int64_t figure) const;
    // 2: the tomb of a caster (input.tombs); 0 none.
    [[nodiscard]] std::int64_t tomb(std::int64_t figure) const;
    // 2: H(g), the smallest open kind-8 site whose origin event names g; 0 none.
    [[nodiscard]] std::int64_t house(std::int64_t guild) const;
    // 2: the sanctums of X, ascending site id.
    [[nodiscard]] std::vector<std::int64_t> sanctums(std::int64_t following) const;
    // 2: b's faith row: the faith_of row (a_type 7, b_type 3, b_id civ) in
    // force at year with the smallest a_id; null none.
    [[nodiscard]] const db::RelationRow* faith_row(std::int64_t civ, std::int64_t year) const;
    // 4 place 3 (b): the first chapter row (a = guild, b = settlement) in force
    // at year, in table order; null none.
    [[nodiscard]] const db::RelationRow* chapter(std::int64_t guild, std::int64_t settlement, std::int64_t year) const;
    // 2: a lore following (faction kind 1 whose god has domain 8).
    [[nodiscard]] bool lore_following(const db::FactionRow& x) const;
    // 2: the guilds of learning, ascending faction id.
    [[nodiscard]] const std::vector<std::int64_t>& learning_guilds() const noexcept { return learning_guilds_; }
    [[nodiscard]] PlaceWorld place_world() const;

private:
    const history::EventCatalogue& catalogue_;
    std::map<std::int64_t, std::int64_t> last_book_;
    std::vector<std::int64_t> learning_guilds_;
    std::map<std::int64_t, std::int64_t> houses_;
    std::map<std::int64_t, std::vector<std::int64_t>> sanctums_;
    std::map<std::int64_t, std::vector<const db::RelationRow*>> faiths_;
    std::map<std::pair<std::int64_t, std::int64_t>, std::vector<const db::RelationRow*>> chapters_;
};

}  // namespace worldgen::derive::spellbooks_detail
