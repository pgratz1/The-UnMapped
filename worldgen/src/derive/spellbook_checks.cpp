// P6-06 10: the reader checks of table spellbook (spellbook_tables_problem),
// SP2 to SP8 in that order (SP0 and SP1 are the loader's), the first failure
// returned.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <vector>

#include "derive/spellbooks_internal.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/derive/places.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/derive/spellbooks.hpp"

namespace worldgen::derive {

namespace {

using spellbooks_detail::BookFacts;
using spellbooks_detail::by_id;
using spellbooks_detail::num;

std::string cid(const db::SpellbookTableRow& r) {
    return "spellbook: c" + num(r.id);
}

std::optional<std::string> problem(std::span<const db::SpellbookTableRow> rows, const SpellbookCheckWorld& w,
                                   const SpellbooksInput* input, std::span<const db::DungeonTableRow> dungeons) {
    if (!w.ran) {  // SP0
        if (!rows.empty()) {
            return std::string("spellbook: rows in a world without spellbooks");
        }
        return std::nullopt;
    }
    // SP2
    std::set<std::tuple<std::int64_t, std::int64_t, std::int64_t>> seen;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const db::SpellbookTableRow& r = rows[i];
        bool ok = r.id == static_cast<std::int64_t>(i) + 1;
        if (ok && i > 0) {
            const db::SpellbookTableRow& q = rows[i - 1];
            ok = std::make_tuple(q.book, q.place, q.site, q.settlement) <
                 std::make_tuple(r.book, r.place, r.site, r.settlement);
        }
        ok = ok && seen.insert(std::make_tuple(r.book, r.site, r.settlement)).second;
        if (!ok) {
            return cid(r) + " is out of place";
        }
    }
    static const SpellbooksInput NONE{};
    const SpellbooksInput& in = input != nullptr ? *input : NONE;
    if (input != nullptr) {  // P6-07 10.1 (audit A5): the key order before the first lookup
        check_place_world(PlaceWorld{in.settlements, in.civilizations, in.events, in.event_participants, in.sites,
                                     in.derived_sites});
    }
    const auto site_exists = [&in](std::int64_t s) {
        return by_id(in.sites, s) != nullptr || by_id(in.derived_sites, s) != nullptr;
    };
    // SP3
    for (const db::SpellbookTableRow& r : rows) {
        const char* missing = nullptr;
        if (by_id(in.books, r.book) == nullptr) {
            missing = "book";
        } else if (r.place < PLACE_WRITTEN || r.place > PLACE_REMNANT) {
            missing = "place";
        } else if (r.state < COPY_KEPT || r.state > COPY_ENTOMBED) {
            missing = "state";
        } else if (r.site == 0 ? r.state != COPY_PLUNDERED : !site_exists(r.site)) {
            missing = "site";
        } else if (r.settlement != 0 && by_id(in.settlements, r.settlement) == nullptr) {
            missing = "settlement";
        } else if (r.from_site != 0 && !site_exists(r.from_site)) {
            missing = "from_site";
        } else if (by_id(in.events, r.event) == nullptr) {
            missing = "event";
        }
        if (missing != nullptr) {
            return cid(r) + " names a missing " + missing;
        }
    }
    // SP4
    for (const db::SpellbookTableRow& r : rows) {
        const db::BookRow* b = by_id(in.books, r.book);
        const bool plundered = r.state == COPY_PLUNDERED;
        bool ok = plundered == (r.site == 0 && r.from_site != 0);
        ok = ok && (r.place == PLACE_TOMB) == (r.state == COPY_ENTOMBED);
        ok = ok && (r.place != PLACE_REMNANT || (r.state == COPY_LEFT && b != nullptr && r.site == b->site));
        if (!ok) {
            return cid(r) + " has state " + num(r.state) + " at place " + num(r.place);
        }
    }
    if (input == nullptr) {
        return std::nullopt;
    }
    const BookFacts facts(in);
    // SP5
    for (const db::SpellbookTableRow& r : rows) {
        if (r.place != PLACE_TOMB) {
            continue;
        }
        const db::BookRow* b = by_id(in.books, r.book);
        const std::int64_t f = b != nullptr ? b->author : 0;
        if (f == 0 || r.site != facts.tomb(f) || facts.last_book(f) != r.book) {
            return cid(r) + " is not its author's tomb";
        }
    }
    // SP6 (lead ruling L-B1: only when spellbooks.tomb_copy is 1)
    for (const db::DungeonTableRow& d : dungeons) {
        if (w.meta.tuning.tomb_copy != 1 || d.goal_type != GOAL_BOOK) {
            continue;
        }
        const bool held = std::any_of(rows.begin(), rows.end(), [&d](const db::SpellbookTableRow& r) {
            return r.place == PLACE_TOMB && r.book == d.goal && r.site == d.site;
        });
        if (!held) {
            return "spellbook: the tomb s" + num(d.site) + " holds book b" + num(d.goal) + " and no copy";
        }
    }
    // SP7
    const SpellbooksResult want = derive_spellbooks(in, w.meta.tuning);
    std::set<std::int64_t> books;
    for (const db::SpellbookTableRow& r : want.rows) books.insert(r.book);
    for (const db::SpellbookTableRow& r : rows) books.insert(r.book);
    const auto of_book = [](std::span<const db::SpellbookTableRow> rs, std::int64_t book) {
        std::vector<db::SpellbookTableRow> out;
        for (const db::SpellbookTableRow& r : rs) {
            if (r.book == book) {
                out.push_back(r);
            }
        }
        return out;
    };
    for (const std::int64_t book : books) {  // ascending
        if (of_book(want.rows, book) != of_book(rows, book)) {
            return "spellbook: rows disagree at b" + num(book);
        }
    }
    // SP8
    if (w.meta.lost != want.lost) {
        return "meta: spellbooks.lost is " + num(w.meta.lost) + " and does not fit the copies";
    }
    if (w.meta.remnants != want.remnants) {
        return "meta: spellbooks.remnants is " + num(w.meta.remnants) + " and does not fit the copies";
    }
    return std::nullopt;
}

}  // namespace

std::optional<std::string> spellbook_tables_problem(std::span<const db::SpellbookTableRow> rows,
                                                    const SpellbookCheckWorld& world, const SpellbooksInput* input,
                                                    std::span<const db::DungeonTableRow> dungeons) {
    try {
        return problem(rows, world, input, dungeons);
    } catch (const FatalError& e) {
        const std::string what = e.what();
        return what.starts_with("spellbook") ? what : std::string("spellbook: ") + what;
    }
}

}  // namespace worldgen::derive
