#include "viewer/viewer_check_spellbooks.hpp"

#include <algorithm>
#include <cstdint>
#include <exception>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include "viewer/history_state.hpp"
#include "viewer/viewer_model.hpp"
#include "viewer/viewer_screen.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/site_index.hpp"
#include "worldgen/inspect/spellbook_index.hpp"

namespace unmapped {

namespace {

godot::String to_godot(const std::string& text) {
    return godot::String::utf8(text.c_str());
}

std::string to_utf8(const godot::String& text) {
    const godot::CharString c = text.utf8();
    return std::string(c.get_data(), static_cast<std::size_t>(c.length()));
}

// P6-07 14: a hover's hooks and chronicles (Q2, Q3) come last; the end
// compared here is the hover's before them.
bool ends_with(const std::string& full, const std::string& tail) {
    const std::size_t cut = std::min({full.find("; hooks: "), full.find("; chronicles: "), full.find("; great matter: "),
                                      full.find("; lesser matter "), full.find("; great dungeon: ")});
    const std::string text = cut == std::string::npos ? full : full.substr(0, cut);
    return text.size() >= tail.size() && text.compare(text.size() - tail.size(), tail.size(), tail) == 0;
}

// The index in get_markers() of the entry of a type and id; -1 when absent.
int64_t marker_index(const godot::Array& markers, const char* type, int64_t id) {
    for (int64_t i = 0; i < markers.size(); ++i) {
        const godot::Dictionary m = markers[i];
        if (godot::String(m["type"]) == type && int64_t(m["id"]) == id) {
            return i;
        }
    }
    return -1;
}

// The world as the check reads it, apart from the viewer.
struct OwnWorld {
    std::optional<worldgen::db::WorldReader> reader;
    std::optional<worldgen::history::LoadedHistory> history;
    std::optional<worldgen::inspect::SiteIndex> sites;
    std::optional<worldgen::inspect::SpellbookIndex> copies;
    std::string problem;
};

OwnWorld open_own(const godot::String& path) {
    OwnWorld w;
    try {
        auto reader = worldgen::db::WorldReader::open(to_utf8(path));
        if (!reader.ok()) {
            w.problem = reader.error().message;
            return w;
        }
        w.reader.emplace(std::move(reader).value());
        auto history = worldgen::history::load_history(*w.reader);
        if (!history.ok()) {
            w.problem = history.error().message;
            return w;
        }
        w.history.emplace(std::move(history).value());
        auto sites = worldgen::inspect::SiteIndex::load(*w.reader, &*w.history);
        if (!sites.ok()) {
            w.problem = sites.error().message;
            return w;
        }
        w.sites.emplace(std::move(sites).value());
        auto copies = worldgen::inspect::SpellbookIndex::load(*w.reader, &*w.history, &*w.sites);
        if (!copies.ok()) {
            w.problem = copies.error().message;
            return w;
        }
        w.copies.emplace(std::move(copies).value());
    } catch (const std::exception& e) {
        w.problem = e.what();
    }
    return w;
}

}  // namespace

void check_spellbooks(ViewerScreen& screen, const ViewerCheckOptions& options, const CheckExpect& expect) {
    using worldgen::history::EntityType;
    godot::Ref<ViewerModel> model = screen.get_model();
    const OwnWorld w = open_own(model->get_world_path());
    if (!w.problem.empty()) {
        expect(false, "C0 the check reads the spellbooks: " + to_godot(w.problem));
        return;
    }
    const worldgen::history::LoadedHistory& h = *w.history;
    const worldgen::history::HistoryView& v = h.view;
    const worldgen::inspect::SiteIndex& sites = *w.sites;
    const worldgen::inspect::SpellbookIndex& copies = *w.copies;
    const HistoryState& hs = model->history_state();
    const int64_t start_year = model->get_year();
    const int64_t end = model->get_end_year();
    const int64_t N = sites.map_size();
    screen.choose_view(model->get_territory_view());
    model->set_year(end);

    if (hs.spellbook_index() == nullptr) {
        expect(false, "C0 the viewer reads the spellbooks: " + to_godot(hs.spellbooks_error_code()) + ": " +
                          to_godot(hs.spellbooks_error_message()));
        return;
    }
    const auto book_of = [&h](int64_t id) -> const worldgen::db::BookRow* {
        for (const auto& b : h.tables.books) {
            if (b.id == id) {
                return &b;
            }
        }
        return nullptr;
    };
    const auto settlement_name = [&v](int64_t id) {
        const std::string* name = v.name(EntityType::settlement, id);
        return name != nullptr && !name->empty() ? *name : "settlement " + std::to_string(id);
    };
    const auto site_name = [&](int64_t id) {
        const std::string* name = v.name(EntityType::site, id);
        if (name != nullptr && !name->empty()) {
            return *name;
        }
        const worldgen::inspect::SiteRow* r = sites.row(id);
        if (r != nullptr && r->settlement != 0) {
            return settlement_name(r->settlement);
        }
        return r != nullptr ? std::string(worldgen::inspect::site_kind_word(r->kind)) : "site " + std::to_string(id);
    };
    const auto at = [](int64_t x, int64_t y) { return " (" + std::to_string(x) + ", " + std::to_string(y) + ")"; };
    const auto list = [](const std::vector<std::string>& items) {
        std::string text;
        if (items.empty()) {
            return text;
        }
        text = "; books: ";
        for (std::size_t i = 0; i < items.size() && i < 3; ++i) {
            text += (i == 0 ? "" : ", ") + items[i];
        }
        if (items.size() > 3) {
            text += " and " + std::to_string(items.size() - 3) + " more";
        }
        return text;
    };
    // The year of an event, 0 when the world lacks it.
    const auto event_year = [&v](int64_t e) -> int64_t {
        const auto* ev = v.event(e);
        return ev != nullptr ? ev->row.year : 0;
    };
    // The books line of a site at Y: the copies whose book and event lie
    // at or before Y (every copy at E).
    const auto site_books = [&](int64_t site, int64_t y) {
        std::vector<std::string> items;
        for (const auto* r : copies.at_site(site)) {
            if (book_of(r->book)->year > y || event_year(r->event) > y) {
                continue;
            }
            items.push_back(book_of(r->book)->title + " (" + std::string(worldgen::inspect::copy_state_word(r->state)) +
                            ")");
        }
        return list(items);
    };

    // C0: the browser lines of every author and the copies of each book_written.
    {
        std::vector<int64_t> authors;
        for (const auto& b : h.tables.books) {
            authors.push_back(b.author);
        }
        std::sort(authors.begin(), authors.end());
        authors.erase(std::unique(authors.begin(), authors.end()), authors.end());
        std::string wrong;
        int64_t lines = 0;
        int64_t details = 0;
        for (const int64_t f : authors) {
            // (text, link target of the place; "" for a book line)
            std::vector<std::pair<std::string, std::string>> want;
            for (const auto& b : h.tables.books) {
                if (b.author != f) {
                    continue;
                }
                const auto rows = copies.of_book(b.id);
                want.emplace_back(b.title + ", " + std::to_string(b.year) + ": " + std::to_string(rows.size()) +
                                      (rows.size() == 1 ? " copy" : " copies"),
                                  "");
                for (const auto* r : rows) {
                    std::string place;
                    std::string target;
                    if (r->site != 0) {
                        const worldgen::inspect::SiteRow* s = sites.row(r->site);
                        place = site_name(r->site) + (s != nullptr ? at(s->x, s->y) : std::string());
                        target = s != nullptr ? "cell" + std::to_string(s->y * N + s->x) : "";
                    } else {
                        const auto cell = sites.settlement_cell(r->settlement);
                        place = settlement_name(r->settlement) + (cell ? at((*cell)[0], (*cell)[1]) : std::string());
                        target = cell ? "cell" + std::to_string((*cell)[1] * N + (*cell)[0]) : "";
                    }
                    want.emplace_back("  " + std::string(worldgen::inspect::copy_place_word(r->place)) + " at " + place +
                                          ", " + std::string(worldgen::inspect::copy_state_word(r->state)) +
                                          (r->state == 3 ? " from " + site_name(r->from_site) : std::string()),
                                      target);
                }
                const godot::Dictionary d = model->get_event_detail(b.event);
                ++details;
                if (wrong.empty() && (!d.has("copies") || int64_t(d["copies"]) != static_cast<int64_t>(rows.size()))) {
                    wrong = "e" + std::to_string(b.event) + " copies " +
                            (d.has("copies") ? std::to_string(int64_t(d["copies"])) : std::string("absent")) +
                            ", expected " + std::to_string(rows.size());
                }
            }
            const godot::Array block = model->get_figure_block(f);
            if (block.size() < static_cast<int64_t>(want.size())) {
                wrong = wrong.empty() ? "f" + std::to_string(f) + " entry has " + std::to_string(block.size()) +
                                            " lines, fewer than its " + std::to_string(want.size()) + " book lines"
                                      : wrong;
                continue;
            }
            const int64_t first = block.size() - static_cast<int64_t>(want.size());
            for (std::size_t i = 0; i < want.size(); ++i) {
                const godot::Dictionary l = block[first + static_cast<int64_t>(i)];
                const std::string text = to_utf8(l["text"]);
                const godot::Array links = l.get("links", godot::Array());
                const std::string target =
                    links.is_empty() ? std::string() : to_utf8(godot::Dictionary(links[0])["target"]);
                ++lines;
                if (wrong.empty() && (text != want[i].first || target != want[i].second)) {
                    wrong = "f" + std::to_string(f) + " line '" + text + "' -> '" + target + "', expected '" +
                            want[i].first + "' -> '" + want[i].second + "'";
                }
            }
        }
        expect(wrong.empty() && copies.ran(),
               "C0 browser book lines of " + godot::String::num_int64(static_cast<int64_t>(authors.size())) +
                   " authors (" + godot::String::num_int64(lines) + " lines), copies in " +
                   godot::String::num_int64(details) + " book_written details" +
                   (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    }

    const godot::Array markers = model->get_markers();
    const auto hover = [&model](int64_t index) {
        return index >= 0 ? to_utf8(model->describe_marker(index)) : std::string();
    };

    // C1: the first written copy whose tower or library has a glyph at E;
    // when none has, the first written copy in the last year its tower or
    // library stands (its glyph is gone at E).
    {
        const worldgen::inspect::SpellbookRow* pick = nullptr;
        int64_t index = -1;
        int64_t skipped = 0;
        int64_t year = end;
        for (const auto& r : copies.rows()) {
            if (r.place != 1) {
                continue;
            }
            index = marker_index(markers, "site", r.site);
            if (index >= 0) {
                pick = &r;
                break;
            }
            ++skipped;
        }
        if (pick == nullptr) {
            for (const auto& r : copies.rows()) {
                const worldgen::inspect::SiteRow* s = sites.row(r.site);
                if (r.place != 1 || s == nullptr || !s->ended_year.has_value() ||
                    book_of(r.book)->year > *s->ended_year - 1 || event_year(r.event) > *s->ended_year - 1) {
                    continue;
                }
                year = *s->ended_year - 1;
                model->set_year(year);
                index = marker_index(model->get_markers(), "site", r.site);
                if (index >= 0) {
                    pick = &r;
                    break;
                }
            }
        }
        if (pick == nullptr) {
            expect(h.tables.books.empty(), godot::String("C1 a written copy at a tower or library with a glyph: none") +
                                               (h.tables.books.empty() ? " (no book)" : ""));
        } else {
            const std::string text = hover(index);
            const std::string want = site_books(pick->site, year);
            const std::string item = book_of(pick->book)->title + " (" +
                                     std::string(worldgen::inspect::copy_state_word(pick->state)) + ")";
            expect(!want.empty() && ends_with(text, want) && text.find(item) != std::string::npos,
                   "C1 si" + godot::String::num_int64(pick->site) + " in " + godot::String::num_int64(year) + " (" +
                       godot::String::num_int64(skipped) + " earlier written copies without a glyph at E): '" + to_godot(text) + "'" +
                       (ends_with(text, want) ? godot::String() : ", expected to end '" + to_godot(want) + "'"));
        }
    }

    model->set_year(end);
    // C2: a tomb whose dungeon's goal is a book.
    {
        const worldgen::inspect::DungeonRow* pick = nullptr;
        for (const auto& d : sites.dungeons()) {
            if (d.goal_type == 3) {
                pick = &d;
                break;
            }
        }
        if (pick == nullptr) {
            expect(true, "C2 a tomb with a book goal: none (reported)");
        } else {
            const worldgen::inspect::SiteRow* r = sites.row(pick->site);
            int64_t index = marker_index(markers, "derived", pick->site);
            if (index < 0 && r != nullptr) {
                for (const int64_t t : sites.tombs_at(static_cast<std::int32_t>(r->y * N + r->x), end)) {
                    index = index >= 0 ? index : marker_index(markers, "derived", t);
                }
            }
            const std::string text = index >= 0 ? hover(index) : hs.derived_site_text(pick->site);
            const worldgen::db::BookRow* b = book_of(pick->goal);
            const std::string title = b != nullptr ? b->title : "?";
            const std::size_t holds = text.find("holds " + title);
            const std::size_t books = text.find("; books: ");
            const std::size_t item = text.find(title + " (entombed)", books == std::string::npos ? 0 : books);
            expect(b != nullptr && holds != std::string::npos && books != std::string::npos && item != std::string::npos &&
                       holds < books,
                   "C2 tomb si" + godot::String::num_int64(pick->site) + (index >= 0 ? "" : " (no entry: its text)") +
                       ": '" + to_godot(text) + "'");
        }
    }

    // C3: a plundered copy in its capital's hover.
    {
        const worldgen::inspect::SpellbookRow* pick = nullptr;
        for (const auto& r : copies.rows()) {
            if (r.state == 3) {
                pick = &r;
                break;
            }
        }
        if (pick == nullptr) {
            expect(!options.expect_plundered,
                   godot::String("C3 a plundered copy: none") +
                       (options.expect_plundered ? " (--expect-plundered)" : " (reported)"));
        } else {
            std::vector<std::string> items;
            for (const auto* r : copies.at_settlement(pick->settlement)) {
                items.push_back(book_of(r->book)->title + " (plundered from " + site_name(r->from_site) + ")");
            }
            const std::string want = list(items);
            const int64_t index = marker_index(markers, "standing", pick->settlement);
            const std::string text = hover(index);
            expect(index >= 0 && ends_with(text, want),
                   "C3 s" + godot::String::num_int64(pick->settlement) + " holds a copy of b" +
                       godot::String::num_int64(pick->book) + " plundered from si" +
                       godot::String::num_int64(pick->from_site) + ": '" + to_godot(text) + "'" +
                       (ends_with(text, want) ? godot::String() : ", expected to end '" + to_godot(want) + "'"));
        }
    }
    // C4 (P6-06a 4.1): the first copy left (state 2) at a site of a
    // settlement that is a ruin drawn at E: the ruin's hover ends with the
    // books left at its sites (every copy shows at E); reported, not
    // failed, when the world has none.
    {
        model->set_year(end);
        const godot::Array now = model->get_markers();
        const worldgen::inspect::SpellbookRow* pick = nullptr;
        int64_t index = -1;
        for (const auto& r : copies.rows()) {
            const worldgen::inspect::SiteRow* site = r.state == 2 && r.site != 0 ? sites.row(r.site) : nullptr;
            if (site == nullptr || site->settlement == 0) {
                continue;
            }
            index = marker_index(now, "ruin", site->settlement);
            index = index >= 0 ? index : marker_index(now, "faded", site->settlement);
            if (index >= 0) {
                pick = &r;
                break;
            }
        }
        if (pick == nullptr) {
            expect(!options.expect_ruin_books, godot::String("C4 a copy left in a ruin: none") +
                                                   (options.expect_ruin_books ? " (--expect-ruin-books)" : " (reported)"));
        } else {
            const int64_t town = sites.row(pick->site)->settlement;
            std::vector<std::string> items;
            for (const auto& r : copies.rows()) {
                const worldgen::inspect::SiteRow* site = r.state == 2 && r.site != 0 ? sites.row(r.site) : nullptr;
                if (site != nullptr && site->settlement == town) {
                    items.push_back(book_of(r.book)->title + " (left at " + site_name(r.site) + ")");
                }
            }
            const std::string want = list(items);
            const std::string text = hover(index);
            expect(ends_with(text, want),
                   "C4 ruin s" + godot::String::num_int64(town) + " holds a copy of b" +
                       godot::String::num_int64(pick->book) + " left at si" + godot::String::num_int64(pick->site) +
                       ": '" + to_godot(text) + "'" +
                       (ends_with(text, want) ? godot::String() : ", expected to end '" + to_godot(want) + "'"));
        }
    }
    model->set_year(start_year);
}

}  // namespace unmapped
