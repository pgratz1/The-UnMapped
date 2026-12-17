// P6-06 11: the section [spellbooks] of the world report v8.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <string>
#include <string_view>
#include <vector>

#include "worldgen/db/schema.hpp"
#include "worldgen/derive/spellbooks.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/site_index.hpp"
#include "worldgen/inspect/spellbook_index.hpp"

namespace worldgen::inspect {

db::Result<std::string> spellbooks_section(const db::WorldReader& world) {
    try {
        db::Result<history::LoadedHistory> loaded = history::load_history(world);
        if (!loaded.ok()) {
            return loaded.error();
        }
        const history::LoadedHistory& h = loaded.value();
        db::Result<SiteIndex> sites = SiteIndex::load(world, &h);
        if (!sites.ok()) {
            return sites.error();
        }
        db::Result<SpellbookIndex> index = SpellbookIndex::load(world, &h, &sites.value());
        if (!index.ok()) {
            return index.error();
        }
        const SpellbookIndex& ix = index.value();
        std::array<std::int64_t, 7> by_place{};
        std::array<std::int64_t, 5> by_state{};
        for (const SpellbookRow& r : ix.rows()) {
            if (r.place >= 1 && r.place <= 6) ++by_place[static_cast<std::size_t>(r.place)];
            if (r.state >= 1 && r.state <= 4) ++by_state[static_cast<std::size_t>(r.state)];
        }
        // Copies per book (every book row, 0 for a book with none).
        std::vector<std::int64_t> per_book;
        std::int64_t one_copy = 0;
        for (const db::BookRow& b : h.tables.books) {
            const auto n = static_cast<std::int64_t>(ix.of_book(b.id).size());
            per_book.push_back(n);
            one_copy += n == 1 ? 1 : 0;
        }
        std::stable_sort(per_book.begin(), per_book.end());
        const std::int64_t p50 =
            per_book.empty()
                ? 0
                : per_book[static_cast<std::size_t>((static_cast<std::int64_t>(per_book.size()) - 1) * 50 / 100)];
        const std::int64_t max = per_book.empty() ? 0 : per_book.back();
        // most_at_one_site: rows with the same site (site != 0).
        std::vector<std::int64_t> at;
        for (const SpellbookRow& r : ix.rows()) {
            if (r.site != 0) {
                at.push_back(r.site);
            }
        }
        std::stable_sort(at.begin(), at.end());
        std::int64_t most = 0;
        for (std::size_t i = 0; i < at.size();) {
            std::size_t j = i;
            while (j < at.size() && at[j] == at[i]) {
                ++j;
            }
            most = std::max(most, static_cast<std::int64_t>(j - i));
            i = j;
        }
        const derive::SpellbooksMeta meta =
            derive::spellbooks_meta_from([&world](const std::string& key) { return world.meta(key); });
        const auto num = [](std::int64_t v) { return db::format_i64(v); };
        std::string out = "[spellbooks]\n";
        const auto line = [&out](std::string_view key, const std::string& value) {
            out += std::string(key) + " = " + value + "\n";
        };
        line("books", num(static_cast<std::int64_t>(h.tables.books.size())));
        line("copies", num(static_cast<std::int64_t>(ix.rows().size())));
        line("copies_by_place", num(by_place[1]) + "/" + num(by_place[2]) + "/" + num(by_place[3]) + "/" +
                                    num(by_place[4]) + "/" + num(by_place[5]) + "/" + num(by_place[6]));
        line("copies_by_state",
             num(by_state[1]) + "/" + num(by_state[2]) + "/" + num(by_state[3]) + "/" + num(by_state[4]));
        line("copies_per_book", num(p50) + "/" + num(max));
        line("books_with_one_copy", num(one_copy));
        line("lost", num(meta.lost));
        line("most_at_one_site", num(most));
        return out;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while building the section [spellbooks]"};
    }
}

}  // namespace worldgen::inspect
