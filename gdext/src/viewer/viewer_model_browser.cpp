// ViewerModel: the browser of civilizations and events (spec P4-05 5.2 to
// 5.4). Every text, list, link target and place comes from worldgen
// (BrowserIndex, MarkerIndex, the timeline); this file converts them into
// Godot values and keeps the selection, the filter, follow and the path.

#include <algorithm>
#include <chrono>
#include <span>
#include <exception>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>
#include <variant>

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/core/property_info.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/variant/vector2i.hpp>

#include "viewer/viewer_model.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/layer_catalogue.hpp"

namespace unmapped {

namespace {

godot::String to_godot(std::string_view text) {
    return godot::String::utf8(text.data(), static_cast<int64_t>(text.size()));
}

std::string to_utf8(const godot::String& text) {
    const godot::CharString utf8 = text.utf8();
    return {utf8.get_data(), static_cast<std::size_t>(utf8.length())};
}

int64_t now_nsec() {
    return static_cast<int64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
            .count());
}

// The number of characters (code points) of UTF-8 text in bytes [from, to).
int64_t code_points(const std::string& text, std::size_t from, std::size_t to) {
    int64_t n = 0;
    to = std::min(to, text.size());
    for (std::size_t i = from; i < to; ++i) {
        n += (static_cast<unsigned char>(text[i]) & 0xC0U) != 0x80U ? 1 : 0;
    }
    return n;
}

godot::PackedInt64Array packed(const std::vector<std::int64_t>& values) {
    godot::PackedInt64Array out;
    out.resize(static_cast<int64_t>(values.size()));
    std::copy(values.begin(), values.end(), out.ptrw());
    return out;
}

const char* scope_word(BrowserScope scope) {
    switch (scope) {
        case BrowserScope::entity: return "entity";
        case BrowserScope::place: return "place";
        case BrowserScope::all: break;
    }
    return "all";
}

const char* match_kind_word(std::int64_t type) {
    switch (type) {
        case BROWSER_CIVILIZATION: return "civilization";
        case BROWSER_SETTLEMENT: return "settlement";
        case BROWSER_REGION: return "region";
        case BROWSER_FIGURE: return "figure";
        case BROWSER_GOD: return "god";    // P5-08 11.1
        case BROWSER_CULT: return "cult";
        case BROWSER_ARTIFACT: return "artifact";  // P5-11 11.1
        default: break;
    }
    return "";
}

}  // namespace

namespace {

// P6-04 17: a browser line built from pieces, each plain text or a link
// (target non-empty), in the form linked_dictionary gives (offsets in
// characters).
godot::Dictionary pieces_line(const std::vector<std::pair<std::string, std::string>>& pieces) {
    godot::Dictionary out;
    godot::String text;
    godot::Array links;
    for (const auto& [piece, target] : pieces) {
        const godot::String g = godot::String::utf8(piece.c_str());
        if (!target.empty()) {
            godot::Dictionary l;
            l["start"] = text.length();
            l["length"] = g.length();
            l["target"] = godot::String::utf8(target.c_str());
            l["tagged"] = false;
            links.push_back(l);
        }
        text += g;
    }
    out["text"] = text;
    out["links"] = links;
    return out;
}

}  // namespace

std::string ViewerModel::site_cell_target(int64_t site) const {
    const worldgen::inspect::SiteIndex* index = history_.site_index();
    const worldgen::inspect::SiteRow* row = index != nullptr ? index->row(site) : nullptr;
    if (row == nullptr || index->map_size() <= 0) {
        return {};
    }
    return "cell" + std::to_string(row->y * index->map_size() + row->x);
}

godot::Dictionary ViewerModel::linked_dictionary(const worldgen::history::LinkedText& text) const {
    // 5.2: offsets in characters, so that a RichTextLabel can use them.
    godot::Dictionary out;
    out["text"] = to_godot(text.text);
    godot::Array links;
    std::size_t byte = 0;
    int64_t chars = 0;
    for (const auto& link : text.links) {
        chars += code_points(text.text, byte, link.start);
        byte = link.start;
        const int64_t length = code_points(text.text, link.start, std::size_t{link.start} + link.length);
        godot::Dictionary l;
        l["start"] = chars;
        l["length"] = length;
        l["target"] = to_godot(browser_target(link.type, link.id));
        l["tagged"] = link.tagged;
        links.push_back(l);
    }
    out["links"] = links;
    return out;
}

void ViewerModel::rebuild_mask() {
    const int64_t start = now_nsec();
    const BrowserHighlight& h = browser_.highlight();
    mask_.clear();
    mask_width_ = 0;
    mask_height_ = 0;
    const worldgen::db::LayerGrid* grid = h.dim ? layer_grid("region") : nullptr;
    if (grid != nullptr) {
        // keep[v] = 1 for the regions not dimmed.
        std::int64_t max_region = 0;
        for (const std::int64_t r : h.regions) {
            max_region = std::max(max_region, r);
        }
        std::vector<std::uint8_t> keep(static_cast<std::size_t>(max_region) + 1U, 0);
        for (const std::int64_t r : h.regions) {
            if (r >= 0) {
                keep[static_cast<std::size_t>(r)] = 1;
            }
        }
        mask_width_ = grid->width;
        mask_height_ = grid->height;
        mask_.resize(static_cast<std::size_t>(grid->cell_count()));
        std::visit(
            [&](const auto& cells) {
                for (std::size_t i = 0; i < cells.size() && i < mask_.size(); ++i) {
                    const auto v = cells[i];
                    bool kept = false;
                    if constexpr (std::is_signed_v<std::decay_t<decltype(v)>>) {
                        kept = v >= 0 && static_cast<std::uint64_t>(v) < keep.size() &&
                               keep[static_cast<std::size_t>(v)] != 0;
                    } else {
                        kept = static_cast<std::uint64_t>(v) < keep.size() && keep[static_cast<std::size_t>(v)] != 0;
                    }
                    mask_[i] = kept ? 0 : 1;
                }
            },
            grid->values);
    }
    ++mask_version_;
    const int64_t took = now_nsec() - start;
    ++browser_timings_.mask_rebuilds;
    browser_timings_.last_mask_nsec = took;
    browser_timings_.slowest_mask_nsec = std::max(browser_timings_.slowest_mask_nsec, took);
}

void ViewerModel::refresh_browser(bool list) {
    if (!browser_.available()) {
        return;
    }
    const int64_t start = now_nsec();
    bool list_changed = false;
    bool highlight_changed = false;
    try {
        list_changed = list && browser_.refresh_list(history_.history(), history_.year());
        bool regions_changed = false;
        highlight_changed = browser_.refresh_highlight(history_, regions_changed);
        if (highlight_changed && regions_changed) {
            rebuild_mask();
        }
    } catch (const std::exception& e) {
        godot::UtilityFunctions::push_error(godot::String("ViewerModel: browser: ") + e.what());
        return;
    }
    const int64_t computed = now_nsec();
    year_steps_.browser = computed - start;
    browser_timings_.last_year_nsec = year_steps_.browser;
    if (in_year_change_) {
        browser_timings_.slowest_year_nsec = std::max(browser_timings_.slowest_year_nsec, year_steps_.browser);
    }
    if (list_changed) {
        ++browser_timings_.list_changes;
        emit_signal("event_list_changed");
    }
    if (highlight_changed) {
        ++browser_timings_.highlight_changes;
        emit_signal("highlight_changed");
    }
    year_steps_.browser_signal = now_nsec() - computed;
}

void ViewerModel::selection_changed(bool list) {
    refresh_browser(list);
    // P4-06 5.4: a selection or filter change recomputes the stops of an
    // open session; the span is kept.
    if (playback_.active()) {
        refresh_playback_source();
    }
    if (browser_.available()) {
        emit_signal("browser_selection_changed");
    }
}

void ViewerModel::restore_path(const BrowserPathEntry& entry) {
    browser_.selection = entry.selection;
    browser_.filter.scope = entry.scope;
    set_year(entry.year);
    selection_changed(true);
}

bool ViewerModel::get_browser_available() const {
    return history_.markers_available() && browser_.available();
}

godot::String ViewerModel::get_browser_error_code() const {
    return to_godot(browser_.error_code());
}

godot::String ViewerModel::get_browser_error_message() const {
    return to_godot(browser_.error_message());
}

godot::PackedStringArray ViewerModel::get_event_groups() const {
    godot::PackedStringArray out;
    if (!get_browser_available()) {
        return out;
    }
    for (std::uint32_t code = 0; code < 32U; ++code) {
        if ((worldgen::inspect::ALL_GROUPS & (std::uint32_t{1} << code)) != 0U) {
            out.push_back(to_godot(worldgen::inspect::event_group_word(static_cast<worldgen::inspect::EventGroup>(code))));
        }
    }
    return out;
}

godot::Array ViewerModel::get_civilization_list() const {
    godot::Array out;
    if (!get_browser_available()) {
        return out;
    }
    for (const auto& c : browser_.index().civilizations()) {
        godot::Dictionary row;
        row["id"] = c.id;
        row["name"] = to_godot(c.name);
        row["race"] = c.race;
        row["race_name"] = to_godot(c.race_name);
        row["colour"] = history_.colour_of(c.id);
        row["founded_year"] = c.founded_year;
        row["ended_year"] = c.ended_year;
        row["fate"] = c.ended_year >= 0 ? "ended" : "alive";
        row["events"] = c.events;
        out.push_back(row);
    }
    return out;
}

godot::Array ViewerModel::get_civilization_block(int64_t civilization) const {
    godot::Array out;
    if (!get_browser_available() || browser_.civilization(civilization) == nullptr) {
        return out;
    }
    try {
        for (const auto& line : browser_.index().block(history_.history(), civilization, browser_.filter.level)) {
            out.push_back(linked_dictionary(line));
        }
    } catch (const std::exception& e) {
        godot::UtilityFunctions::push_error(godot::String("ViewerModel.get_civilization_block: ") + e.what());
        return {};
    }
    return out;
}

godot::Array ViewerModel::get_figure_list() const {
    godot::Array out;
    if (!get_browser_available()) {
        return out;
    }
    const auto& timeline = history_.history().timeline;
    for (const auto& f : browser_.index().figures()) {
        godot::Dictionary row;
        row["id"] = f.id;
        row["name"] = to_godot(f.display_name);
        row["role"] = to_godot(worldgen::history::figure_role_word(f.role));
        row["civ"] = f.civ;
        const auto* civ = f.civ != 0 ? browser_.civilization(f.civ) : nullptr;
        row["civ_name"] = civ != nullptr ? to_godot(civ->name) : godot::String();
        row["born"] = f.born;
        row["died"] = f.died;
        row["events"] = static_cast<int64_t>(timeline.events_of_figure(f.id).size());
        out.push_back(row);
    }
    return out;
}

godot::Array ViewerModel::get_figure_block(int64_t figure) const {
    godot::Array out;
    if (!get_browser_available() || browser_.figure(figure) == nullptr) {
        return out;
    }
    try {
        for (const auto& line : browser_.index().figure_block(history_.history(), figure, browser_.filter.level)) {
            out.push_back(linked_dictionary(line));
        }
        // P6-04 17: "rests in <site word> (<x>, <y>)" when rest(f) is not 0.
        const worldgen::inspect::SiteIndex* sites = history_.site_index();
        const std::int64_t rest = sites != nullptr ? sites->resting_place(figure) : 0;
        if (rest != 0) {
            out.push_back(pieces_line({{"rests in ", ""}, {history_.site_place_text(rest), site_cell_target(rest)}}));
        }
        // P6-04a 16: "<class> lies in <site word> (<x>, <y>)" for each lesser
        // item (prize kind 3) naming the figure, in prize id order.
        if (sites != nullptr) {
            for (const worldgen::inspect::PrizeRow& p : sites->prizes()) {
                if (p.kind == 3 && p.figure == figure) {
                    out.push_back(pieces_line({{std::string(worldgen::inspect::item_class_word(p.subkind)) + " lies in ", ""},
                                               {history_.site_place_text(p.site), site_cell_target(p.site)}}));
                }
            }
        }
        // P6-06 12: per book of the figure, ascending id, "<title>, <year>:
        // <n> copies" and one line per copy, "  <place word> at <name> (<x>,
        // <y>), <state word>[ from <site name>]", the place a cell link.
        for (const godot::Dictionary& line : book_lines(figure)) {
            out.push_back(line);
        }
    } catch (const std::exception& e) {
        godot::UtilityFunctions::push_error(godot::String("ViewerModel.get_figure_block: ") + e.what());
        return {};
    }
    return out;
}

namespace {

// A row of a table held in ascending id order, or null.
template <class Row>
const Row* row_by_id(std::span<const Row> rows, std::int64_t id) noexcept {
    const auto it = std::lower_bound(rows.begin(), rows.end(), id,
                                     [](const Row& row, std::int64_t key) { return row.id < key; });
    return it != rows.end() && it->id == id ? &*it : nullptr;
}

}  // namespace

godot::Array ViewerModel::get_god_list() const {
    godot::Array out;
    if (!get_browser_available()) {
        return out;
    }
    const worldgen::history::HistoryView& view = history_.history().view;
    for (const auto& g : view.god_rows()) {
        godot::Dictionary row;
        row["target"] = to_godot(browser_target(BROWSER_GOD, g.id));
        row["kind"] = "god";
        row["id"] = g.id;
        row["name"] = to_godot(g.name);
        row["detail"] = to_godot(g.title);
        row["founded_year"] = int64_t{-1};
        row["ended_year"] = int64_t{-1};
        row["status"] = godot::String();
        out.push_back(row);
    }
    for (const auto& k : view.faction_rows()) {
        if (k.kind != 1) {  // FA-03, FA-04: guilds and orders are in the Factions tab
            continue;
        }
        godot::Dictionary row;
        row["target"] = to_godot(browser_target(BROWSER_CULT, k.id));
        row["kind"] = "cult";
        row["id"] = k.id;
        row["name"] = to_godot(k.name);
        const std::string* god = view.name(worldgen::history::EntityType::god, k.god);
        row["detail"] = god != nullptr ? to_godot(*god) : godot::String();
        row["founded_year"] = k.founded_year;
        row["ended_year"] = k.ended_year ? *k.ended_year : int64_t{-1};
        row["status"] = k.status == 3 ? "ended" : k.status == 2 ? "hidden" : "present";
        out.push_back(row);
    }
    return out;
}

godot::Array ViewerModel::get_followings() const {
    using worldgen::history::EntityType;
    godot::Array out;
    if (!get_browser_available()) {
        return out;
    }
    const worldgen::history::LoadedHistory& h = history_.history();
    const worldgen::history::HistoryView& view = h.view;
    const int64_t year = history_.year();
    const auto name_of = [&view](EntityType type, int64_t id, const char* fallback) {
        const std::string* name = view.name(type, id);
        return name != nullptr && !name->empty() ? to_godot(*name) : godot::String(fallback) + godot::String::num_int64(id);
    };
    const auto* uncovered = view.catalogue().find("cult_uncovered");
    try {
        for (int64_t section = 1; section <= 4; ++section) {
            for (const auto& k : view.faction_rows()) {
                if (h.timeline.following_word_at(k.id, year) != section) {
                    continue;
                }
                godot::Dictionary row;
                row["target"] = to_godot(browser_target(BROWSER_CULT, k.id));
                row["id"] = k.id;
                row["name"] = to_godot(k.name);
                row["god"] = name_of(EntityType::god, k.god, "god ");
                row["section"] = section;
                row["word"] = to_godot(std::string(worldgen::history::following_word(section)));
                row["founded_year"] = k.founded_year;
                row["ended_year"] = k.ended_year ? *k.ended_year : int64_t{-1};
                godot::Array places;
                const auto place = [&places](const std::string& target, const godot::String& name, const char* role) {
                    godot::Dictionary p;
                    p["target"] = to_godot(target);
                    p["name"] = name;
                    p["role"] = role;
                    places.push_back(p);
                };
                for (const auto& c : h.tables.civilizations) {
                    if (h.timeline.worship_at(k.id, c.id, year) == 2) {
                        place(browser_target(BROWSER_CIVILIZATION, c.id), to_godot(c.name), "held by");
                    }
                }
                for (const int64_t u : h.timeline.hidden_places_at(k.id, year)) {
                    place(browser_target(BROWSER_SETTLEMENT, u), name_of(EntityType::settlement, u, "settlement "),
                          "hidden in");
                }
                for (const auto& site : h.tables.sites) {
                    if (site.kind != 7 || uncovered == nullptr || site.origin_year > year ||
                        (site.ended_year && *site.ended_year <= year)) {
                        continue;
                    }
                    const auto* origin = view.event(site.origin_event);
                    if (origin == nullptr || origin->row.kind != uncovered->id) {
                        continue;
                    }
                    bool of_k = false;
                    for (const auto& p : origin->participants) {
                        of_k = of_k || (p.entity_type == static_cast<int64_t>(EntityType::faction) && p.entity_id == k.id);
                    }
                    if (of_k) {
                        place(browser_target(BROWSER_SITE, site.id),
                              site.name.empty() ? godot::String("site ") + godot::String::num_int64(site.id)
                                                : to_godot(site.name),
                              "refuge");
                    }
                }
                row["places"] = places;
                out.push_back(row);
            }
        }
    } catch (const std::exception& e) {
        godot::UtilityFunctions::push_error(godot::String("ViewerModel.get_followings: ") + e.what());
        return {};
    }
    return out;
}

bool ViewerModel::is_guild(int64_t id) const {
    if (!get_browser_available()) {
        return false;
    }
    const auto* row = row_by_id(history_.history().view.faction_rows(), id);
    return row != nullptr && row->kind == 2;
}

godot::Array ViewerModel::get_guilds() const {
    using worldgen::history::EntityType;
    godot::Array out;
    if (!get_browser_available()) {
        return out;
    }
    const worldgen::history::LoadedHistory& h = history_.history();
    const worldgen::history::HistoryView& view = h.view;
    const int64_t year = history_.year();
    const auto name_of = [&view](EntityType type, int64_t id, const char* fallback) {
        const std::string* name = view.name(type, id);
        return name != nullptr && !name->empty() ? to_godot(*name) : godot::String(fallback) + godot::String::num_int64(id);
    };
    const auto& settlements = history_.state().settlements;
    try {
        for (const int64_t g : h.timeline.guilds_at(year)) {
            const auto* f = row_by_id(view.faction_rows(), g);
            if (f == nullptr) {
                continue;
            }
            godot::Dictionary row;
            row["target"] = to_godot(browser_target(BROWSER_CULT, g));
            row["id"] = g;
            row["name"] = to_godot(f->name);
            const auto* kind = row_by_id(h.timeline.guild_kinds(), h.timeline.guild_kind_of(g));
            row["title"] = kind != nullptr ? to_godot(kind->title) : godot::String();
            row["side"] = kind != nullptr ? to_godot(worldgen::history::guild_side_word(kind->side)) : godot::String();
            row["hidden"] = kind != nullptr && kind->hidden != 0;
            row["founder_target"] = f->founder != 0 ? to_godot(browser_target(BROWSER_FIGURE, f->founder)) : godot::String();
            row["founder_name"] = f->founder != 0 ? to_godot(figure_display_name(h, f->founder)) : godot::String();
            row["founded_year"] = f->founded_year;
            const int64_t house = h.timeline.guild_house_at(g, year);
            row["house_target"] = house != 0 ? to_godot(browser_target(BROWSER_SITE, house)) : godot::String();
            row["house_name"] = house != 0 ? name_of(EntityType::site, house, "site ") : godot::String();
            // The chapter towns by their owner at Y.
            const std::vector<int64_t> places = h.timeline.chapter_places_at(g, year);
            row["chapters"] = static_cast<int64_t>(places.size());
            std::vector<std::pair<int64_t, std::vector<int64_t>>> by_owner;  // (owner, towns)
            for (const int64_t u : places) {
                const auto i = static_cast<std::size_t>(u - 1);
                const int64_t owner = u >= 1 && i < settlements.size() ? settlements[i].owner : 0;
                auto it = std::find_if(by_owner.begin(), by_owner.end(), [owner](const auto& e) { return e.first == owner; });
                if (it == by_owner.end()) {
                    by_owner.emplace_back(owner, std::vector<int64_t>{});
                    it = by_owner.end() - 1;
                }
                it->second.push_back(u);
            }
            std::stable_sort(by_owner.begin(), by_owner.end(), [](const auto& a, const auto& b) {
                return a.second.size() != b.second.size() ? a.second.size() > b.second.size() : a.first < b.first;
            });
            godot::Array realms;
            for (const auto& [owner, towns] : by_owner) {
                godot::Dictionary r;
                r["target"] = owner != 0 ? to_godot(browser_target(BROWSER_CIVILIZATION, owner)) : godot::String();
                r["name"] = owner != 0 ? name_of(EntityType::civilization, owner, "civilization ") : godot::String("no realm");
                godot::Array towns_out;
                for (const int64_t u : towns) {
                    godot::Dictionary t;
                    t["target"] = to_godot(browser_target(BROWSER_SETTLEMENT, u));
                    t["name"] = name_of(EntityType::settlement, u, "settlement ");
                    towns_out.push_back(t);
                }
                r["places"] = towns_out;
                realms.push_back(r);
            }
            row["realms"] = realms;
            out.push_back(row);
        }
    } catch (const std::exception& e) {
        godot::UtilityFunctions::push_error(godot::String("ViewerModel.get_guilds: ") + e.what());
        return {};
    }
    return out;
}

bool ViewerModel::is_order(int64_t id) const {
    if (!get_browser_available()) {
        return false;
    }
    const auto* row = row_by_id(history_.history().view.faction_rows(), id);
    return row != nullptr && row->kind == 3;
}

godot::Array ViewerModel::get_orders() const {
    using worldgen::history::EntityType;
    godot::Array out;
    if (!get_browser_available()) {
        return out;
    }
    const worldgen::history::LoadedHistory& h = history_.history();
    const worldgen::history::HistoryView& view = h.view;
    const int64_t year = history_.year();
    const auto name_of = [&view](EntityType type, int64_t id, const char* fallback) {
        const std::string* name = view.name(type, id);
        return name != nullptr && !name->empty() ? to_godot(*name) : godot::String(fallback) + godot::String::num_int64(id);
    };
    const auto link = [&](godot::Dictionary& row, const char* key, int64_t type, int64_t id, const char* fallback) {
        const godot::String k(key);
        row[k + godot::String("_target")] = id != 0 ? to_godot(browser_target(type, id)) : godot::String();
        row[k + godot::String("_name")] = id == 0                   ? godot::String()
                           : type == BROWSER_FIGURE ? to_godot(figure_display_name(h, id))
                                                    : name_of(static_cast<EntityType>(type), id, fallback);
    };
    try {
        for (const auto& f : view.faction_rows()) {
            if (f.kind != 3 || f.founded_year > year) {
                continue;
            }
            godot::Dictionary row;
            row["target"] = to_godot(browser_target(BROWSER_CULT, f.id));
            row["id"] = f.id;
            row["name"] = to_godot(f.name);
            row["charge"] = to_godot(worldgen::history::order_charge_word(f.subkind));
            row["state"] = to_godot(history_.order_state_at(f.id));
            link(row, "founder", BROWSER_FIGURE, f.founder, "figure ");
            row["founded_year"] = f.founded_year;
            int64_t oath_type = 0, oath = 0;
            for (const auto& r : h.tables.relations) {
                if (r.a_type == static_cast<int64_t>(EntityType::faction) && r.a_id == f.id && r.kind == "sworn") {
                    oath_type = r.b_type;
                    oath = r.b_id;
                    break;
                }
            }
            link(row, "oath", oath_type, oath, "");
            const int64_t seat = h.timeline.order_seat_at(f.id, year);
            link(row, "seat", BROWSER_SITE, seat, "site ");
            const auto* seat_row = seat != 0 ? row_by_id(std::span<const worldgen::db::SiteRow>(h.tables.sites), seat) : nullptr;
            link(row, "seat_town", BROWSER_SETTLEMENT, seat_row != nullptr ? seat_row->settlement : 0, "settlement ");
            link(row, "serves", BROWSER_CIVILIZATION, h.timeline.order_serves_at(f.id, year), "civilization ");
            link(row, "master", BROWSER_FIGURE, h.timeline.order_master_at(f.id, year), "figure ");
            godot::Array chapters;
            for (const int64_t u : h.timeline.order_chapters_at(f.id, year)) {
                godot::Dictionary t;
                t["target"] = to_godot(browser_target(BROWSER_SETTLEMENT, u));
                t["name"] = name_of(EntityType::settlement, u, "settlement ");
                chapters.push_back(t);
            }
            row["chapters"] = chapters;
            out.push_back(row);
        }
    } catch (const std::exception& e) {
        godot::UtilityFunctions::push_error(godot::String("ViewerModel.get_orders: ") + e.what());
        return {};
    }
    return out;
}

godot::Array ViewerModel::get_god_block(int64_t god) const {
    godot::Array out;
    if (!get_browser_available() || row_by_id(history_.history().view.god_rows(), god) == nullptr) {
        return out;
    }
    try {
        for (const auto& line : browser_.index().god_block(history_.history(), god)) {
            out.push_back(linked_dictionary(line));
        }
    } catch (const std::exception& e) {
        godot::UtilityFunctions::push_error(godot::String("ViewerModel.get_god_block: ") + e.what());
        return {};
    }
    return out;
}

godot::Array ViewerModel::get_cult_block(int64_t cult) const {
    godot::Array out;
    if (!get_browser_available() || row_by_id(history_.history().view.faction_rows(), cult) == nullptr) {
        return out;
    }
    try {
        for (const auto& line : browser_.index().cult_block(history_.history(), cult)) {
            out.push_back(linked_dictionary(line));
        }
    } catch (const std::exception& e) {
        godot::UtilityFunctions::push_error(godot::String("ViewerModel.get_cult_block: ") + e.what());
        return {};
    }
    return out;
}

godot::Array ViewerModel::get_artifact_list() const {
    godot::Array out;
    if (!get_browser_available()) {
        return out;
    }
    const worldgen::history::LoadedHistory& loaded = history_.history();
    const int64_t year = history_.year();
    for (const auto& a : loaded.view.artifact_rows()) {
        godot::Dictionary row;
        row["target"] = to_godot(browser_target(BROWSER_ARTIFACT, a.id));
        row["id"] = a.id;
        row["name"] = to_godot(history_.artifact_name(a.id));
        const std::string* kind = loaded.view.artifact_kind_text(a.id);
        row["kind"] = kind != nullptr ? to_godot(*kind) : godot::String();
        row["made_year"] = a.made_year;
        const auto place = loaded.timeline.artifact_at(a.id, year);
        row["state"] = to_godot(worldgen::inspect::artifact_state_word(place.state));
        row["text"] = to_godot(history_.artifact_text(a.id));
        out.push_back(row);
    }
    return out;
}

godot::Array ViewerModel::get_artifact_block(int64_t artifact) const {
    godot::Array out;
    if (!get_browser_available() || row_by_id(history_.history().view.artifact_rows(), artifact) == nullptr) {
        return out;
    }
    try {
        for (const auto& line : browser_.index().artifact_block(history_.history(), artifact)) {
            out.push_back(linked_dictionary(line));
        }
        // P6-04 17: an artifact buried (open holding in state 5) lies at
        // rest(f) of the figure that holds it: "in the <site word> of <figure>".
        const worldgen::inspect::SiteIndex* sites = history_.site_index();
        for (const worldgen::db::ArtifactHoldingRow& h : history_.history().tables.artifact_holdings) {
            if (sites == nullptr || h.artifact != artifact || h.to_year.has_value() || h.state != 5) {
                continue;
            }
            const std::int64_t rest = sites->resting_place(h.holder);
            const worldgen::inspect::SiteRow* row = rest != 0 ? sites->row(rest) : nullptr;
            if (row != nullptr) {
                out.push_back(pieces_line({{"in the ", ""},
                                           {std::string(worldgen::inspect::site_kind_word(row->kind)), site_cell_target(rest)},
                                           {" of ", ""},
                                           {figure_display_name(history_.history(), h.holder),
                                            browser_target(BROWSER_FIGURE, h.holder)}}));
            }
        }
        // P6-04a 16: a denned artifact "lies in the den at (<x>, <y>)", a
        // carried one is "carried to the lair of <monster> (<x>, <y>)"; the
        // place a link that centres the map.
        const std::int64_t site = sites != nullptr ? sites->dungeon_of_artifact(artifact) : 0;
        const worldgen::inspect::SiteRow* srow = site != 0 ? sites->row(site) : nullptr;
        if (srow != nullptr) {
            const std::string at = "(" + std::to_string(srow->x) + ", " + std::to_string(srow->y) + ")";
            for (const worldgen::inspect::PrizeRow* p : sites->prizes_of(site)) {
                if (p->kind != 1 || p->ref != artifact) {
                    continue;
                }
                if (p->subkind == 3) {
                    out.push_back(pieces_line({{"lies in the ", ""}, {"den at " + at, site_cell_target(site)}}));
                } else if (p->subkind == 2) {
                    out.push_back(pieces_line({{"carried to the ", ""},
                                               {"lair of " + history_.lair_keeper_name(site) + " " + at,
                                                site_cell_target(site)}}));
                }
            }
        }
    } catch (const std::exception& e) {
        godot::UtilityFunctions::push_error(godot::String("ViewerModel.get_artifact_block: ") + e.what());
        return {};
    }
    return out;
}

godot::Array ViewerModel::get_monster_block(int64_t monster) const {
    godot::Array out;
    if (!get_browser_available() || monster < 1 ||
        static_cast<std::uint64_t>(monster) > history_.history().tables.monsters.size()) {
        return out;
    }
    try {
        for (const auto& line : browser_.index().monster_block(history_.history(), monster)) {
            godot::Dictionary d = linked_dictionary(line);
            // A lair's name centres the map on its cell (a wild lair has no
            // glyph and no entry of its own).
            godot::Array links = d["links"];
            std::size_t k = 0;
            for (const auto& link : line.links) {
                if (link.type == BROWSER_SITE && k < static_cast<std::size_t>(links.size())) {
                    const std::string cell = site_cell_target(link.id);
                    if (!cell.empty()) {
                        godot::Dictionary l = links[static_cast<int64_t>(k)];
                        l["target"] = to_godot(cell);
                    }
                }
                ++k;
            }
            out.push_back(d);
        }
    } catch (const std::exception& e) {
        godot::UtilityFunctions::push_error(godot::String("ViewerModel.get_monster_block: ") + e.what());
        return {};
    }
    return out;
}

godot::PackedInt64Array ViewerModel::get_event_ids() const {
    return get_browser_available() ? packed(browser_.ids()) : godot::PackedInt64Array();
}

godot::PackedStringArray ViewerModel::get_event_rows() const {
    godot::PackedStringArray out;
    if (!get_browser_available()) {
        return out;
    }
    out.resize(static_cast<int64_t>(browser_.ids().size()));
    int64_t i = 0;
    for (const std::int64_t id : browser_.ids()) {
        out.set(i++, to_godot(browser_.row(id)));
    }
    return out;
}

std::vector<godot::Dictionary> ViewerModel::book_lines(int64_t figure) const {
    std::vector<godot::Dictionary> out;
    const worldgen::inspect::SpellbookIndex* copies = history_.spellbook_index();
    const worldgen::inspect::SiteIndex* sites = history_.site_index();
    if (copies == nullptr || !history_.loaded()) {
        return out;
    }
    const worldgen::history::HistoryView& view = history_.history().view;
    for (const worldgen::db::BookRow& b : history_.history().tables.books) {
        if (b.author != figure) {
            continue;
        }
        const std::vector<const worldgen::inspect::SpellbookRow*> rows = copies->of_book(b.id);
        out.push_back(pieces_line({{b.title + ", " + std::to_string(b.year) + ": " + std::to_string(rows.size()) +
                                        (rows.size() == 1 ? " copy" : " copies"),
                                    ""}}));
        for (const worldgen::inspect::SpellbookRow* r : rows) {
            std::string place;
            std::string target;
            std::string from;
            if (r->site != 0) {
                const worldgen::inspect::SiteRow* row = sites != nullptr ? sites->row(r->site) : nullptr;
                place = history_.copy_site_name(r->site) +
                        (row != nullptr ? " (" + std::to_string(row->x) + ", " + std::to_string(row->y) + ")" : "");
                target = site_cell_target(r->site);
            } else {
                const std::string* name = view.name(worldgen::history::EntityType::settlement, r->settlement);
                place = name != nullptr && !name->empty() ? *name : "settlement " + std::to_string(r->settlement);
                const auto cell = sites != nullptr ? sites->settlement_cell(r->settlement) : std::nullopt;
                if (cell) {
                    place += " (" + std::to_string((*cell)[0]) + ", " + std::to_string((*cell)[1]) + ")";
                    target = "cell" + std::to_string((*cell)[1] * sites->map_size() + (*cell)[0]);
                }
            }
            if (r->state == 3) {
                from = " from " + history_.copy_site_name(r->from_site);
            }
            out.push_back(pieces_line({{"  " + std::string(worldgen::inspect::copy_place_word(r->place)) + " at ", ""},
                                       {place, target},
                                       {", " + std::string(worldgen::inspect::copy_state_word(r->state)) + from, ""}}));
        }
    }
    return out;
}

godot::Dictionary ViewerModel::get_event_detail(int64_t event) const {
    godot::Dictionary out;
    if (!get_browser_available() || browser_.event(event) == nullptr) {
        return out;
    }
    try {
        const worldgen::history::LoadedHistory& history = history_.history();
        const worldgen::inspect::EventDetail d = browser_.index().event_detail(history, event);
        out["id"] = d.entry.id;
        out["year"] = d.entry.year;
        out["end_year"] = d.entry.end_year;
        out["row"] = to_godot(browser_.row(event));
        out["kind_key"] = to_godot(d.kind_key);
        out["group"] = to_godot(worldgen::inspect::event_group_word(d.entry.group));
        out["salience"] = d.entry.salience;
        out["summary"] = d.entry.summary;
        out["sentence"] = linked_dictionary(d.sentence);
        out["note"] = to_godot(d.note);
        godot::Array participants;
        for (const auto& p : d.participants) {
            godot::Dictionary row;
            row["role"] = to_godot(p.role);
            row["target"] = to_godot(browser_target(p.type, p.id));
            row["name"] = to_godot(p.name);
            participants.push_back(row);
        }
        out["participants"] = participants;
        godot::Array values;
        for (const auto& [key, value] : d.values) {
            godot::Dictionary row;
            row["key"] = to_godot(key);
            row["value"] = value;
            values.push_back(row);
        }
        out["values"] = values;
        const auto events = [this](const std::vector<std::int64_t>& ids) {
            godot::Array rows;
            for (const std::int64_t id : ids) {
                godot::Dictionary row;
                row["target"] = to_godot(browser_target(0, id));
                row["row"] = to_godot(browser_.row(id));
                rows.push_back(row);
            }
            return rows;
        };
        out["causes"] = events(d.causes);
        out["effects"] = events(d.effects);
        const worldgen::inspect::MarkerIndex* markers = history_.marker_index();
        const auto place = markers != nullptr ? markers->event_place(history, event) : std::nullopt;
        out["place"] = place ? godot::Vector2i(static_cast<int32_t>((*place)[0]), static_cast<int32_t>((*place)[1]))
                             : godot::Vector2i(-1, -1);
        out["settlement"] = d.entry.settlement;
        out["region"] = d.entry.region;
        // The heading's links (3): the event's settlement and region, by the
        // names the sentence uses (the region's at the event's year).
        const std::string* settlement =
            d.entry.settlement != 0 ? history.view.name(worldgen::history::EntityType::settlement, d.entry.settlement)
                                    : nullptr;
        out["settlement_target"] = d.entry.settlement != 0 ? to_godot(browser_target(BROWSER_SETTLEMENT, d.entry.settlement))
                                                           : godot::String();
        out["settlement_name"] = settlement != nullptr ? to_godot(*settlement) : godot::String();
        out["region_target"] =
            d.entry.region != 0 ? to_godot(browser_target(BROWSER_REGION, d.entry.region)) : godot::String();
        out["region_name"] = d.entry.region != 0 ? to_godot(history.timeline.region_name(d.entry.region, d.entry.year))
                                                 : godot::String();
        // P6-04 17: one line "at: <site word> (<x>, <y>)" for each event_site
        // row of the event, a link that centres the map on the cell.
        godot::Array at;
        if (const worldgen::inspect::SiteIndex* sites = history_.site_index()) {
            for (const worldgen::inspect::EventSiteRow& r : sites->of_event(event)) {
                godot::Dictionary row;
                row["site"] = r.site;
                row["link"] = r.link;
                row["text"] = to_godot(history_.site_place_text(r.site));
                row["target"] = to_godot(site_cell_target(r.site));
                at.push_back(row);
            }
        }
        out["sites"] = at;
        // P6-05 16: one line "marked: <kind word> at (<x>, <y>), <radius>
        // cells" (or ", the whole region") for each mark of the event, the
        // place a link that centres the map on the mark's cell.
        godot::Array marked;
        if (const worldgen::inspect::LandMarkIndex* marks = history_.land_mark_index()) {
            for (const std::int64_t id : marks->of_event(event)) {
                const worldgen::inspect::LandMarkRow* m = marks->row(id);
                const std::string text = history_.land_mark_place_text(id);
                const std::size_t comma = text.rfind(", ");
                godot::Dictionary row;
                row["mark"] = id;
                row["text"] = to_godot(text.substr(0, comma));
                row["rest"] = to_godot(comma == std::string::npos ? std::string() : text.substr(comma));
                row["target"] = to_godot("cell" + std::to_string(m->y * marks->map_size() + m->x));
                marked.push_back(row);
            }
        }
        out["marks"] = marked;
        // P6-08a 19: one line "creatures: <creature_why_text>" for each
        // creature place whose event is this event or whose site is one of
        // the event's sites (the "at:" lines above), ascending place id, every
        // year; the text a link that centres the map on the place's cell.
        godot::Array creature_rows;
        if (const worldgen::inspect::CreatureIndex* creatures = history_.creature_index();
            creatures != nullptr && history_.site_index() != nullptr) {
            const worldgen::inspect::SiteIndex* sites = history_.site_index();
            std::vector<std::int64_t> event_sites;
            for (const worldgen::inspect::EventSiteRow& r : sites->of_event(event)) {
                event_sites.push_back(r.site);
            }
            for (const worldgen::inspect::CreaturePlaceRow& p : creatures->places()) {
                const bool by_site = p.site != 0 && std::find(event_sites.begin(), event_sites.end(), p.site) !=
                                                        event_sites.end();
                if (p.event != event && !by_site) {
                    continue;
                }
                godot::Dictionary row;
                row["place"] = p.id;
                row["text"] = to_godot(history_.creature_text(p.id));
                row["target"] = to_godot("cell" + std::to_string(std::int64_t{p.y} * sites->map_size() + p.x));
                creature_rows.push_back(row);
            }
        }
        out["creatures"] = creature_rows;
        // P6-06 12: "copies: <n>" in the detail of a book_written.
        if (const worldgen::inspect::SpellbookIndex* copies = history_.spellbook_index();
            copies != nullptr && d.kind_key == "book_written") {
            for (const worldgen::db::BookRow& b : history.tables.books) {
                if (b.event == event) {
                    out["copies"] = static_cast<int64_t>(copies->of_book(b.id).size());
                    break;
                }
            }
        }
    } catch (const std::exception& e) {
        godot::UtilityFunctions::push_error(godot::String("ViewerModel.get_event_detail: ") + e.what());
        return {};
    }
    return out;
}

bool ViewerModel::set_browser_scope(const godot::String& scope) {
    if (!get_browser_available()) {
        return false;
    }
    BrowserScope s = BrowserScope::all;
    if (scope == "all") {
        s = BrowserScope::all;
    } else if (scope == "entity") {
        s = BrowserScope::entity;
    } else if (scope == "place") {
        s = BrowserScope::place;
    } else {
        return false;
    }
    browser_.filter.scope = s;
    selection_changed(true);
    return true;
}

bool ViewerModel::set_browser_group(const godot::String& group) {
    if (!get_browser_available()) {
        return false;
    }
    int code = -2;
    if (group == "all") {
        code = -1;
    }
    for (std::uint32_t c = 0; c < 32U && code == -2; ++c) {
        if ((worldgen::inspect::ALL_GROUPS & (std::uint32_t{1} << c)) != 0U &&
            to_godot(worldgen::inspect::event_group_word(static_cast<worldgen::inspect::EventGroup>(c))) == group) {
            code = static_cast<int>(c);
        }
    }
    if (code == -2) {
        return false;
    }
    browser_.filter.group = code;
    selection_changed(true);
    return true;
}

bool ViewerModel::set_browser_level(const godot::String& level) {
    if (!get_browser_available()) {
        return false;
    }
    const auto parsed = worldgen::inspect::parse_history_level(to_utf8(level));
    if (!parsed) {
        return false;
    }
    browser_.filter.level = *parsed;
    selection_changed(true);
    return true;
}

bool ViewerModel::set_browser_years(int64_t from, int64_t to) {
    const int64_t end = history_.end_year();
    if (!get_browser_available() || from < -1 || to < -1 || from > end || to > end) {
        return false;
    }
    browser_.filter.from = from;
    browser_.filter.to = to;
    selection_changed(true);
    return true;
}

bool ViewerModel::set_browser_this_year(bool on) {
    if (!get_browser_available()) {
        return false;
    }
    browser_.filter.this_year = on;
    selection_changed(true);
    return true;
}

bool ViewerModel::select_civilization(int64_t civilization) {
    if (!get_browser_available() || (civilization != 0 && browser_.civilization(civilization) == nullptr)) {
        return false;
    }
    browser_.push_path(history_.year());
    BrowserSelection& s = browser_.selection;
    s = {};
    if (civilization != 0) {
        s.entity_type = BROWSER_CIVILIZATION;
        s.entity_id = civilization;
    }
    browser_.filter.scope = civilization != 0 ? BrowserScope::entity : BrowserScope::all;
    browser_.follow = civilization != 0;
    selection_changed(true);
    return true;
}

bool ViewerModel::select_figure(int64_t figure) {
    if (!get_browser_available() || (figure != 0 && browser_.figure(figure) == nullptr)) {
        return false;
    }
    browser_.push_path(history_.year());
    BrowserSelection& s = browser_.selection;
    s = {};
    if (figure != 0) {
        s.entity_type = BROWSER_FIGURE;
        s.entity_id = figure;
    }
    browser_.filter.scope = figure != 0 ? BrowserScope::entity : BrowserScope::all;
    browser_.follow = figure != 0;
    selection_changed(true);
    return true;
}

bool ViewerModel::select_entity(int64_t type, int64_t id) {
    browser_.push_path(history_.year());
    BrowserSelection& s = browser_.selection;
    s = {};
    if (id != 0) {
        s.entity_type = type;
        s.entity_id = id;
    }
    browser_.filter.scope = id != 0 ? BrowserScope::entity : BrowserScope::all;
    browser_.follow = id != 0;
    selection_changed(true);
    return true;
}

bool ViewerModel::select_god(int64_t god) {
    if (!get_browser_available() || (god != 0 && row_by_id(history_.history().view.god_rows(), god) == nullptr)) {
        return false;
    }
    return select_entity(BROWSER_GOD, god);
}

bool ViewerModel::select_cult(int64_t cult) {
    if (!get_browser_available() ||
        (cult != 0 && row_by_id(history_.history().view.faction_rows(), cult) == nullptr)) {
        return false;
    }
    return select_entity(BROWSER_CULT, cult);
}

bool ViewerModel::select_artifact(int64_t artifact) {
    if (!get_browser_available() ||
        (artifact != 0 && row_by_id(history_.history().view.artifact_rows(), artifact) == nullptr)) {
        return false;
    }
    return select_entity(BROWSER_ARTIFACT, artifact);
}

bool ViewerModel::select_monster(int64_t monster) {
    if (!get_browser_available() ||
        (monster != 0 &&
         (monster < 1 || static_cast<std::uint64_t>(monster) > history_.history().tables.monsters.size()))) {
        return false;
    }
    return select_entity(BROWSER_MONSTER, monster);
}

bool ViewerModel::select_event(int64_t event) {
    const worldgen::inspect::EventEntry* e = get_browser_available() ? browser_.event(event) : nullptr;
    if (e == nullptr) {
        return false;
    }
    browser_.push_path(history_.year());
    browser_.selection.event = event;
    set_year(e->year);
    selection_changed(false);
    return true;
}

bool ViewerModel::select_place(int64_t type, int64_t id) {
    if (!get_browser_available()) {
        return false;
    }
    const auto& timeline = history_.history().timeline;
    const bool valid = (type == BROWSER_SETTLEMENT && id >= 1 && static_cast<std::uint64_t>(id) <= timeline.settlement_count()) ||
                       (type == BROWSER_REGION && id >= 1 && history_.holding(id).has_value());
    if (!valid) {
        return false;
    }
    browser_.push_path(history_.year());
    browser_.selection.place_type = type;
    browser_.selection.place_id = id;
    browser_.selection.event = 0;
    browser_.filter.scope = BrowserScope::place;
    selection_changed(true);
    return true;
}

bool ViewerModel::clear_selection() {
    if (!get_browser_available()) {
        return false;
    }
    browser_.push_path(history_.year());
    browser_.selection = {};
    browser_.filter.scope = BrowserScope::all;
    browser_.follow = false;
    selection_changed(true);
    return true;
}

bool ViewerModel::follow_link(const godot::String& target) {
    std::string prefix;
    std::int64_t id = 0;
    if (!get_browser_available() || !parse_browser_target(to_utf8(target), prefix, id)) {
        return false;
    }
    // 5.2: c, s, rg, e, (P5-06 11.3) f, (P5-08 11.1) g, fa and si (a
    // site's place), (P5-11 11.1) ar and (P6-09a 15) m; ra is not followed.
    if (prefix == "c") {
        return id != 0 && select_civilization(id);
    }
    if (prefix == "f") {
        return id != 0 && select_figure(id);
    }
    if (prefix == "g") {  // P5-08 11.1: gods and cults
        return id != 0 && select_god(id);
    }
    if (prefix == "fa") {
        return id != 0 && select_cult(id);
    }
    if (prefix == "ar") {  // P5-11 11.1
        return id != 0 && select_artifact(id);
    }
    if (prefix == "m") {  // P6-09a 15
        return id != 0 && select_monster(id);
    }
    if (prefix == "si") {
        // A site selects its place: its settlement, else its region.
        const auto& sites = history_.history().tables.sites;
        const worldgen::db::SiteRow* site =
            row_by_id(std::span<const worldgen::db::SiteRow>(sites.data(), sites.size()), id);
        if (site == nullptr) {
            return false;
        }
        return site->settlement != 0 ? select_place(BROWSER_SETTLEMENT, site->settlement)
                                     : select_place(BROWSER_REGION, site->region);
    }
    if (prefix == "s") {
        return select_place(BROWSER_SETTLEMENT, id);
    }
    if (prefix == "rg") {
        return select_place(BROWSER_REGION, id);
    }
    if (prefix == "e") {
        return select_event(id);
    }
    if (prefix == "matter") {  // P6-09b 18: a lesser matter's block shown or folded
        return toggle_matter(id);
    }
    if (prefix == "cell") {  // P6-04 17: centre the map on a cell (the screen does)
        const worldgen::inspect::SiteIndex* sites = history_.site_index();
        const worldgen::inspect::LandMarkIndex* marks = history_.land_mark_index();
        const std::int64_t n = sites != nullptr && sites->map_size() > 0 ? sites->map_size()
                               : marks != nullptr                       ? marks->map_size()
                                                                        : 0;  // P6-05 16
        if (n <= 0 || id >= n * n) {
            return false;
        }
        emit_signal("centre_requested", id % n, id / n);
        return true;
    }
    return false;
}

bool ViewerModel::can_follow_link(const godot::String& target) const {
    std::string prefix;
    std::int64_t id = 0;
    if (!get_browser_available() || !parse_browser_target(to_utf8(target), prefix, id)) {
        return false;
    }
    if (prefix == "matter") {  // P6-09b 18: a lesser matter of the world
        const worldgen::inspect::MatterIndex* matters = history_.matter_index();
        return matters != nullptr && id >= 2 && static_cast<std::size_t>(id) <= matters->rows().size();
    }
    return (prefix == "c" || prefix == "s" || prefix == "rg" || prefix == "e" || prefix == "f" || prefix == "g" ||
            prefix == "fa" || prefix == "si" || prefix == "ar" || prefix == "m" || prefix == "cell");
}

bool ViewerModel::browser_back() {
    if (!get_browser_available()) {
        return false;
    }
    const auto entry = browser_.back(history_.year());
    if (!entry) {
        return false;
    }
    restore_path(*entry);
    return true;
}

bool ViewerModel::browser_forward() {
    if (!get_browser_available()) {
        return false;
    }
    const auto entry = browser_.forward(history_.year());
    if (!entry) {
        return false;
    }
    restore_path(*entry);
    return true;
}

bool ViewerModel::can_browser_back() const {
    return get_browser_available() && browser_.can_back();
}

bool ViewerModel::can_browser_forward() const {
    return get_browser_available() && browser_.can_forward();
}

bool ViewerModel::set_follow(bool on) {
    if (!get_browser_available()) {
        return false;
    }
    if (browser_.follow != on) {
        browser_.follow = on;
        emit_signal("browser_selection_changed");
    }
    return true;
}

bool ViewerModel::get_follow() const {
    return get_browser_available() && browser_.follow;
}

bool ViewerModel::follow_first() {
    if (!get_browser_available() || browser_.ids().empty()) {
        return false;
    }
    return select_event(browser_.ids().front());
}

godot::Array ViewerModel::search_names(const godot::String& query) const {
    godot::Array out;
    if (!get_browser_available()) {
        return out;
    }
    try {
        for (const auto& m : browser_.index().search(history_.history(), to_utf8(query), 50)) {
            godot::Dictionary row;
            row["target"] = to_godot(browser_target(m.type, m.id));
            row["name"] = to_godot(m.name);
            row["kind"] = m.type == BROWSER_CULT && is_guild(m.id)   ? "guild"   // FA-03 13.3
                          : m.type == BROWSER_CULT && is_order(m.id) ? "order"   // FA-04 14.3
                                                                     : match_kind_word(m.type);
            out.push_back(row);
        }
    } catch (const std::exception& e) {
        godot::UtilityFunctions::push_error(godot::String("ViewerModel.search_names: ") + e.what());
        return {};
    }
    return out;
}

godot::Dictionary ViewerModel::get_selection() const {
    godot::Dictionary out;
    if (!get_browser_available()) {
        return out;
    }
    const BrowserSelection& s = browser_.selection;
    const BrowserFilter& f = browser_.filter;
    out["entity_type"] = s.entity_type;
    out["entity_id"] = s.entity_id;
    out["event"] = s.event;
    out["place_type"] = s.place_type;
    out["place_id"] = s.place_id;
    out["scope"] = scope_word(f.scope);
    out["group"] = f.group < 0 ? godot::String("all")
                               : to_godot(worldgen::inspect::event_group_word(
                                     static_cast<worldgen::inspect::EventGroup>(f.group)));
    out["level"] = f.level == worldgen::inspect::HistoryLevel::full ? "full" : "summary";
    out["from"] = f.from;
    out["to"] = f.to;
    out["this_year"] = f.this_year;
    out["follow"] = browser_.follow;
    return out;
}

godot::Dictionary ViewerModel::get_highlight() const {
    godot::Dictionary out;
    if (!get_browser_available()) {
        return out;
    }
    const BrowserHighlight& h = browser_.highlight();
    out["civilization"] = h.civilization;
    out["regions"] = packed(h.regions);
    out["settlements"] = packed(h.settlements);
    out["place"] = godot::Vector2i(static_cast<int32_t>(h.place[0]), static_cast<int32_t>(h.place[1]));
    out["place_event"] = h.place_event;
    out["place_settlement"] = h.place_settlement;
    out["dim"] = h.dim;
    return out;
}

godot::String ViewerModel::get_place_text() const {
    if (!get_browser_available()) {
        return {};
    }
    const BrowserSelection& s = browser_.selection;
    if (s.place_type == BROWSER_SETTLEMENT && s.place_id != 0) {
        // The P4-04 hover text of the settlement's entry at Y.
        for (std::size_t i = 0; i < marker_order_.size(); ++i) {
            const MarkerRef& ref = marker_order_[i];
            if ((ref.type == worldgen::inspect::MarkerType::standing || ref.type == worldgen::inspect::MarkerType::ruin ||
                 ref.type == worldgen::inspect::MarkerType::faded) &&
                history_.markers().settlements[ref.index].settlement == s.place_id) {
                return describe_marker(static_cast<int64_t>(i));
            }
        }
        const std::string* name =
            history_.history().view.name(worldgen::history::EntityType::settlement, s.place_id);
        return to_godot((name != nullptr ? *name : "settlement " + std::to_string(s.place_id)) +
                        ": not on the map in " + std::to_string(history_.year()));
    }
    if (s.place_type == BROWSER_REGION && s.place_id != 0) {
        const auto name = history_.region_name(s.place_id);
        return to_godot((name ? *name : "region " + std::to_string(s.place_id)) + history_.holding_text(s.place_id));
    }
    return {};
}

int64_t ViewerModel::get_event_row_at_year(int64_t year) const {
    if (!get_browser_available()) {
        return -1;
    }
    return static_cast<int64_t>(browser_.first_row_at_or_after(year));
}

int64_t ViewerModel::get_region_at(int64_t x, int64_t y) {
    const godot::String saved_code = error_code_;
    const godot::String saved_message = error_message_;
    const worldgen::db::LayerGrid* grid = has_world() ? layer_grid("region") : nullptr;
    error_code_ = saved_code;
    error_message_ = saved_message;
    if (grid == nullptr) {
        return -1;
    }
    if (x < 0 || y < 0 || x >= int64_t{grid->width} || y >= int64_t{grid->height}) {
        return 0;
    }
    std::int64_t value = 0;
    return worldgen::inspect::cell_value(*grid, static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y), value)
               ? value
               : 0;
}

void ViewerModel::bind_browser_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::MethodInfo;
    ClassDB::bind_method(D_METHOD("get_browser_available"), &ViewerModel::get_browser_available);
    ClassDB::bind_method(D_METHOD("get_browser_error_code"), &ViewerModel::get_browser_error_code);
    ClassDB::bind_method(D_METHOD("get_browser_error_message"), &ViewerModel::get_browser_error_message);
    ClassDB::bind_method(D_METHOD("get_event_groups"), &ViewerModel::get_event_groups);
    ClassDB::bind_method(D_METHOD("get_civilization_list"), &ViewerModel::get_civilization_list);
    ClassDB::bind_method(D_METHOD("get_civilization_block", "civilization"), &ViewerModel::get_civilization_block);
    ClassDB::bind_method(D_METHOD("get_hook_lines"), &ViewerModel::get_hook_lines);  // P6-07 14
    ClassDB::bind_method(D_METHOD("get_hook_line", "hook"), &ViewerModel::get_hook_line);
    ClassDB::bind_method(D_METHOD("get_civilization_tail", "civilization"), &ViewerModel::get_civilization_tail);
    ClassDB::bind_method(D_METHOD("get_faction_tail", "faction"), &ViewerModel::get_faction_tail);
    ClassDB::bind_method(D_METHOD("get_matter_lines"), &ViewerModel::get_matter_lines);  // P6-09b 18
    ClassDB::bind_method(D_METHOD("toggle_matter", "rank"), &ViewerModel::toggle_matter);
    ClassDB::bind_method(D_METHOD("get_matter_tail", "type", "id"), &ViewerModel::get_matter_tail);
    ClassDB::bind_method(D_METHOD("get_matter_rings"), &ViewerModel::get_matter_rings);
    ClassDB::bind_method(D_METHOD("get_matter_rumours"), &ViewerModel::get_matter_rumours);  // P6-09e 19
    ClassDB::bind_method(D_METHOD("get_event_ids"), &ViewerModel::get_event_ids);
    ClassDB::bind_method(D_METHOD("get_event_rows"), &ViewerModel::get_event_rows);
    ClassDB::bind_method(D_METHOD("get_event_detail", "event"), &ViewerModel::get_event_detail);
    ClassDB::bind_method(D_METHOD("set_browser_scope", "scope"), &ViewerModel::set_browser_scope);
    ClassDB::bind_method(D_METHOD("set_browser_group", "group"), &ViewerModel::set_browser_group);
    ClassDB::bind_method(D_METHOD("set_browser_level", "level"), &ViewerModel::set_browser_level);
    ClassDB::bind_method(D_METHOD("set_browser_years", "from", "to"), &ViewerModel::set_browser_years);
    ClassDB::bind_method(D_METHOD("set_browser_this_year", "on"), &ViewerModel::set_browser_this_year);
    ClassDB::bind_method(D_METHOD("select_civilization", "civilization"), &ViewerModel::select_civilization);
    ClassDB::bind_method(D_METHOD("select_figure", "figure"), &ViewerModel::select_figure);
    ClassDB::bind_method(D_METHOD("get_figure_list"), &ViewerModel::get_figure_list);
    ClassDB::bind_method(D_METHOD("get_figure_block", "figure"), &ViewerModel::get_figure_block);
    ClassDB::bind_method(D_METHOD("select_god", "god"), &ViewerModel::select_god);
    ClassDB::bind_method(D_METHOD("select_cult", "cult"), &ViewerModel::select_cult);
    ClassDB::bind_method(D_METHOD("get_god_list"), &ViewerModel::get_god_list);
    ClassDB::bind_method(D_METHOD("get_followings"), &ViewerModel::get_followings);
    ClassDB::bind_method(D_METHOD("get_guilds"), &ViewerModel::get_guilds);
    ClassDB::bind_method(D_METHOD("is_guild", "id"), &ViewerModel::is_guild);
    ClassDB::bind_method(D_METHOD("get_orders"), &ViewerModel::get_orders);
    ClassDB::bind_method(D_METHOD("is_order", "id"), &ViewerModel::is_order);
    ClassDB::bind_method(D_METHOD("get_god_block", "god"), &ViewerModel::get_god_block);
    ClassDB::bind_method(D_METHOD("get_cult_block", "cult"), &ViewerModel::get_cult_block);
    ClassDB::bind_method(D_METHOD("select_artifact", "artifact"), &ViewerModel::select_artifact);
    ClassDB::bind_method(D_METHOD("get_artifact_list"), &ViewerModel::get_artifact_list);
    ClassDB::bind_method(D_METHOD("get_artifact_block", "artifact"), &ViewerModel::get_artifact_block);
    ClassDB::bind_method(D_METHOD("select_monster", "monster"), &ViewerModel::select_monster);
    ClassDB::bind_method(D_METHOD("get_monster_block", "monster"), &ViewerModel::get_monster_block);
    ClassDB::bind_method(D_METHOD("select_event", "event"), &ViewerModel::select_event);
    ClassDB::bind_method(D_METHOD("select_place", "type", "id"), &ViewerModel::select_place);
    ClassDB::bind_method(D_METHOD("clear_selection"), &ViewerModel::clear_selection);
    ClassDB::bind_method(D_METHOD("follow_link", "target"), &ViewerModel::follow_link);
    ClassDB::bind_method(D_METHOD("can_follow_link", "target"), &ViewerModel::can_follow_link);
    ClassDB::bind_method(D_METHOD("browser_back"), &ViewerModel::browser_back);
    ClassDB::bind_method(D_METHOD("browser_forward"), &ViewerModel::browser_forward);
    ClassDB::bind_method(D_METHOD("can_browser_back"), &ViewerModel::can_browser_back);
    ClassDB::bind_method(D_METHOD("can_browser_forward"), &ViewerModel::can_browser_forward);
    ClassDB::bind_method(D_METHOD("set_follow", "on"), &ViewerModel::set_follow);
    ClassDB::bind_method(D_METHOD("get_follow"), &ViewerModel::get_follow);
    ClassDB::bind_method(D_METHOD("follow_first"), &ViewerModel::follow_first);
    ClassDB::bind_method(D_METHOD("search_names", "query"), &ViewerModel::search_names);
    ClassDB::bind_method(D_METHOD("get_selection"), &ViewerModel::get_selection);
    ClassDB::bind_method(D_METHOD("get_highlight"), &ViewerModel::get_highlight);
    ClassDB::bind_method(D_METHOD("get_place_text"), &ViewerModel::get_place_text);
    ClassDB::bind_method(D_METHOD("get_event_row_at_year", "year"), &ViewerModel::get_event_row_at_year);
    ClassDB::bind_method(D_METHOD("get_region_at", "x", "y"), &ViewerModel::get_region_at);
    ADD_SIGNAL(MethodInfo("browser_selection_changed"));
    ADD_SIGNAL(MethodInfo("centre_requested", godot::PropertyInfo(godot::Variant::INT, "x"),
                          godot::PropertyInfo(godot::Variant::INT, "y")));
    ADD_SIGNAL(MethodInfo("event_list_changed"));
    ADD_SIGNAL(MethodInfo("highlight_changed"));
}

}  // namespace unmapped
