// P6-05 11: the reader checks of table land_mark (land_mark_tables_problem),
// L0 to L5 in that order, the first failure returned.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <vector>

#include "derive/marks_internal.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/derive/marks.hpp"

namespace worldgen::derive {

namespace {

using marks_detail::by_id;
using marks_detail::num;

// The identity of a mark for L5: (event, kind, key) and how its subject is
// named (0 event, 1 battle, 2 settlement, 3 site, 4 artifact).
struct Identity {
    std::int64_t event = 0, kind = 0, key = 0;
    int subject = 0;
    [[nodiscard]] auto tie() const { return std::make_tuple(event, kind, key); }
    friend bool operator<(const Identity& a, const Identity& b) { return a.tie() < b.tie(); }
    friend bool operator==(const Identity& a, const Identity& b) { return a.tie() == b.tie(); }
};

int subject_of_source(int source) {
    switch (source) {
        case SOURCE_M1: return 1;
        case SOURCE_M5: return 2;
        case SOURCE_M10:
        case SOURCE_M13: return 3;
        case SOURCE_M15: return 4;
        default: return 0;
    }
}

std::string subject_text(const Identity& id) {
    switch (id.subject) {
        case 1: return "battle e" + num(id.event);
        case 2: return "settlement t" + num(id.key);
        case 3: return "site s" + num(id.key);
        case 4: return "artifact a" + num(id.key);
        default: return "event e" + num(id.event);
    }
}

// The key of a stored row (5): the settlement, site or artifact it names,
// found by its event (and its cell, among several); 0 otherwise. `nth` counts
// the earlier stored rows with this row's (event, kind, x, y).
// P6-09a (L-A28, P6-05 audit A2): a relic mark names an artifact that M15
// marks (evil, lost, open, inside the map), and the nth row on one cell names
// the nth such artifact: one event may leave a whole hoard lost on one cell.
Identity identify(const db::LandMarkTableRow& r, const MarksInput& in, const marks_detail::MarkFacts& facts,
                  std::size_t nth) {
    const marks_detail::MarkKinds& k = marks_detail::mark_kinds();
    Identity id{r.event, r.kind, 0, 0};
    const db::EventRow* e = by_id(in.events, r.event);
    if (r.kind == MARK_BATTLEFIELD && e != nullptr && k.is_battle(e->kind)) {
        id.subject = 1;
        return id;
    }
    const auto pick = [&r](auto rows, auto matches) -> std::int64_t {
        std::int64_t first = 0;
        for (const auto& row : rows) {
            if (!matches(row)) {
                continue;
            }
            if (row.x == r.x && row.y == r.y) {
                return row.id;
            }
            first = first == 0 ? row.id : first;
        }
        return first;
    };
    if (r.kind == MARK_RUIN) {
        id.key = pick(in.settlements, [&r](const db::SettlementRow& s) { return s.ruined_year && s.ruin_event == r.event; });
        id.subject = id.key != 0 ? 2 : 0;
        return id;
    }
    if (r.kind == MARK_REFUGE || r.kind == MARK_CORRUPTED) {
        id.key = pick(in.sites, [&r](const db::SiteRow& s) { return s.kind == 7 && s.origin_event == r.event; });
        if (id.key != 0) {
            id.subject = 3;
            return id;
        }
    }
    if (r.kind == MARK_CORRUPTED) {
        std::int64_t first = 0, here = 0;
        std::size_t seen = 0;
        for (const db::ArtifactHoldingRow& h : in.artifact_holdings) {  // ascending (artifact, seq), as M15
            if (h.to_year || h.state != 4 || h.event != r.event || !facts.inside(h.x, h.y)) {
                continue;
            }
            const db::ArtifactRow* a = by_id(in.artifacts, h.artifact);
            if (a == nullptr || !facts.evil(*a)) {
                continue;
            }
            first = first == 0 ? h.artifact : first;
            if (h.x == r.x && h.y == r.y) {
                here = h.artifact;
                if (seen == nth) {
                    break;
                }
                ++seen;
            }
        }
        const std::int64_t key = here != 0 ? here : first;
        if (key != 0) {
            id.key = key;
            id.subject = 4;
        }
    }
    return id;
}

bool allowed_event(const db::LandMarkTableRow& r, const db::EventRow& e, const MarksInput& in) {
    const marks_detail::MarkKinds& k = marks_detail::mark_kinds();
    switch (r.kind) {
        case 1: return k.is_battle(e.kind);
        case 2: return k.is_plague(e.kind);
        case 3: return e.kind == k.famine;
        case 4: return e.kind == k.sacked;
        case 5:
            return std::any_of(in.settlements.begin(), in.settlements.end(),
                               [&e](const db::SettlementRow& s) { return s.ruined_year && s.ruin_event == e.id; });
        case 6: return e.kind == k.region_renamed || e.kind == k.monster_raid || e.kind == k.settlement_overrun;
        case 7: return e.kind == k.refuge_hidden || e.kind == k.cult_suppressed || e.kind == k.cult_uncovered;
        case 8:
            if (e.kind == k.region_renamed || e.kind == k.blight || e.kind == k.hold_lost ||
                e.kind == k.cult_suppressed || e.kind == k.cult_uncovered) {
                return true;
            }
            return std::any_of(in.artifact_holdings.begin(), in.artifact_holdings.end(),
                               [&e](const db::ArtifactHoldingRow& h) { return h.state == 4 && h.event == e.id; });
        default: return false;
    }
}

std::optional<std::string> problem(std::span<const db::LandMarkTableRow> rows, const MarkCheckWorld& world,
                                   const MarksInput* input) {
    const std::string p = "land_mark: ";
    // L0
    if (!world.marks_ran && !rows.empty()) {
        return p + "rows in a world without marks";
    }
    if (!rows.empty() && input == nullptr) {
        return p + "the table has rows but the world has no history";
    }
    if (rows.empty() && (input == nullptr || !world.marks_ran)) {
        return std::nullopt;
    }
    const MarksInput& in = *input;
    // L1
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].id != static_cast<std::int64_t>(i) + 1) {
            return p + "m" + num(rows[i].id) + " is out of place";
        }
    }
    // L2
    for (const db::LandMarkTableRow& r : rows) {
        const bool inside = r.x >= 0 && r.y >= 0 && r.x < world.n && r.y < world.n;
        if (r.kind < 1 || r.kind > 8 || r.radius < 0 || r.radius > MARK_RADIUS_MAX || r.strength < 0 || !inside ||
            by_id(in.regions, r.region) == nullptr) {
            return p + "m" + num(r.id) + " has a bad value";
        }
    }
    // L3
    for (const db::LandMarkTableRow& r : rows) {
        const db::EventRow* e = by_id(in.events, r.event);
        if (e == nullptr || !allowed_event(r, *e, in) || r.year != e->year) {
            return p + "m" + num(r.id) + " does not fit e" + num(r.event);
        }
    }
    // L4
    for (const db::LandMarkTableRow& r : rows) {
        bool ok = false;
        if (r.radius >= 1) {
            const std::size_t at =
                static_cast<std::size_t>(r.y) * static_cast<std::size_t>(world.n) + static_cast<std::size_t>(r.x);
            ok = at < in.region_layer.size() && in.region_layer[at] == r.region;
        } else {
            const db::RegionRow* g = by_id(in.regions, r.region);
            ok = g != nullptr && g->seed_x == r.x && g->seed_y == r.y;
        }
        if (!ok) {
            return p + "m" + num(r.id) + " has a bad place";
        }
    }
    // L5
    const std::vector<MarkIntent> expected = derive_marks(in, world.tuning);
    std::vector<Identity> want, have;
    for (const MarkIntent& m : expected) {
        want.push_back(Identity{m.row.event, m.row.kind, m.key, subject_of_source(m.source)});
    }
    const marks_detail::MarkFacts facts(in);
    for (std::size_t i = 0; i < rows.size(); ++i) {
        // rows are in (event, kind, key) order, so the rows of one event and kind are adjacent
        std::size_t nth = 0;
        for (std::size_t j = i; j > 0 && rows[j - 1].event == rows[i].event && rows[j - 1].kind == rows[i].kind; --j) {
            nth += rows[j - 1].x == rows[i].x && rows[j - 1].y == rows[i].y ? 1U : 0U;
        }
        have.push_back(identify(rows[i], in, facts, nth));
    }
    std::vector<Identity> want_sorted = want, have_sorted = have;
    std::stable_sort(want_sorted.begin(), want_sorted.end());
    std::stable_sort(have_sorted.begin(), have_sorted.end());
    std::size_t a = 0, b = 0;
    while (a < want_sorted.size() || b < have_sorted.size()) {
        Identity cur;
        if (b >= have_sorted.size() || (a < want_sorted.size() && want_sorted[a] < have_sorted[b])) {
            cur = want_sorted[a];
        } else {
            cur = have_sorted[b];
        }
        std::int64_t nw = 0, nh = 0;
        Identity named = cur;
        while (a < want_sorted.size() && want_sorted[a] == cur) {
            named = want_sorted[a];
            ++nw;
            ++a;
        }
        while (b < have_sorted.size() && have_sorted[b] == cur) {
            ++nh;
            ++b;
        }
        if (nw != nh) {
            return p + subject_text(named) + " has " + num(nh) + " marks of kind " + num(cur.kind);
        }
    }
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (!(have[i] == want[i])) {
            return p + "rows out of order at m" + num(rows[i].id);
        }
    }
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i] != expected[i].row) {
            return p + "m" + num(rows[i].id) + " has bad values";
        }
    }
    return std::nullopt;
}

}  // namespace

std::optional<std::string> land_mark_tables_problem(std::span<const db::LandMarkTableRow> rows,
                                                    const MarkCheckWorld& world, const MarksInput* input) {
    try {
        return problem(rows, world, input);
    } catch (const FatalError& e) {
        return std::string("land_mark: ") + e.what();
    }
}

}  // namespace worldgen::derive
