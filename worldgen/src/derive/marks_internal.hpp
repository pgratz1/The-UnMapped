#pragma once

// P6-05: the lookups the rules of the stage marks and its reader checks share
// (private). Every lookup is a binary search over rows in key order; nothing
// depends on pointer values.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "worldgen/derive/marks.hpp"
#include "worldgen/history/event_catalogue.hpp"

namespace worldgen::derive::marks_detail {

[[noreturn]] void fail(const std::string& what);
std::string num(std::int64_t v);

template <class Row>
const Row* by_id(std::span<const Row> rows, std::int64_t id) {
    const auto it = std::lower_bound(rows.begin(), rows.end(), id, [](const Row& r, std::int64_t k) { return r.id < k; });
    return it != rows.end() && it->id == id ? &*it : nullptr;
}

template <class Row>
std::pair<std::size_t, std::size_t> event_range(std::span<const Row> rows, std::int64_t event) {
    const auto lo = std::lower_bound(rows.begin(), rows.end(), event,
                                     [](const Row& r, std::int64_t id) { return r.event < id; });
    const auto hi = std::upper_bound(lo, rows.end(), event,
                                     [](std::int64_t id, const Row& r) { return id < r.event; });
    return {static_cast<std::size_t>(lo - rows.begin()), static_cast<std::size_t>(hi - rows.begin())};
}

// The event kinds the sources read, by catalogue key.
struct MarkKinds {
    std::int64_t battle = 0, battle_at_pass = 0, allied_battle = 0, battle_led = 0;
    std::int64_t plague = 0, plague_spread = 0, plague_outbreak = 0, famine = 0, sacked = 0;
    std::int64_t refuge_hidden = 0, region_renamed = 0, monster_raid = 0, settlement_overrun = 0;
    std::int64_t blight = 0, hold_lost = 0, cult_suppressed = 0, cult_uncovered = 0;
    [[nodiscard]] bool is_battle(std::int64_t k) const noexcept {
        return k == battle || k == battle_at_pass || k == allied_battle || k == battle_led;
    }
    [[nodiscard]] bool is_plague(std::int64_t k) const noexcept {
        return k == plague || k == plague_spread || k == plague_outbreak;
    }
};
[[nodiscard]] const MarkKinds& mark_kinds();

class MarkFacts {
public:
    explicit MarkFacts(const MarksInput& input);
    const MarksInput& in;

    [[nodiscard]] const db::EventRow* event(std::int64_t id) const { return by_id(in.events, id); }
    [[nodiscard]] std::int64_t role_first(const db::EventRow& e, std::string_view role) const;
    [[nodiscard]] std::int64_t value(const db::EventRow& e, std::string_view key) const;
    // The first participant (by seq) of entity type monster of event e; 0 none.
    [[nodiscard]] std::int64_t first_monster(std::int64_t event) const;
    // 4.2: the monster of the monster cause of e (causes ascending); 0 none.
    [[nodiscard]] std::int64_t monster_cause(std::int64_t event) const;
    // 2: the might of monster m; 0 when m or its kind does not exist.
    [[nodiscard]] std::int64_t might(std::int64_t monster) const;
    // The settlement of an event: its settlement column, else its role
    // `settlement`; 0 none.
    [[nodiscard]] std::int64_t settlement_of(const db::EventRow& e) const;
    // 2: a settlement's peak.
    [[nodiscard]] std::int64_t peak(const db::SettlementRow& s) const;
    // The god's camp (0 when the god does not exist).
    [[nodiscard]] std::int64_t camp(std::int64_t god) const;
    // An artifact is evil (2).
    [[nodiscard]] bool evil(const db::ArtifactRow& a) const { return a.god != 0 && camp(a.god) == 2; }
    // The region layer at (x, y), -1 outside the map.
    [[nodiscard]] std::int64_t region_at(std::int64_t x, std::int64_t y) const;
    [[nodiscard]] bool inside(std::int64_t x, std::int64_t y) const noexcept {
        return x >= 0 && y >= 0 && x < in.n && y < in.n;
    }

private:
    const history::EventCatalogue& catalogue_;
};

}  // namespace worldgen::derive::marks_detail
