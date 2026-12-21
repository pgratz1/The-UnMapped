// HistoryState: the quest hooks and placed chronicles of spec P6-07 14 (the
// hovers' texts and the names the model's lines use). No Godot types.

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "viewer/history_state.hpp"
#include "worldgen/history/event_catalogue.hpp"

namespace unmapped {

namespace {

// "; <label>: a, b, c and <k> more" over distinct items in the order given.
std::string limited_list(const char* label, const std::vector<std::string>& items) {
    std::vector<std::string> distinct;
    for (const std::string& item : items) {
        if (std::find(distinct.begin(), distinct.end(), item) == distinct.end()) {
            distinct.push_back(item);
        }
    }
    if (distinct.empty()) {
        return {};
    }
    std::string text = std::string("; ") + label + ": ";
    const std::size_t shown = std::min<std::size_t>(distinct.size(), 3);
    for (std::size_t i = 0; i < shown; ++i) {
        text += (i == 0 ? "" : ", ") + distinct[i];
    }
    if (distinct.size() > shown) {
        text += " and " + std::to_string(distinct.size() - shown) + " more";
    }
    return text;
}

// Adds rows to out (sorted by id, no duplicates).
void merge_rows(std::vector<const worldgen::inspect::HookEntry*>& out,
                const std::vector<const worldgen::inspect::HookEntry*>& rows) {
    for (const auto* r : rows) {
        const auto it = std::lower_bound(out.begin(), out.end(), r,
                                         [](const auto* a, const auto* b) { return a->id < b->id; });
        if (it == out.end() || (*it)->id != r->id) {
            out.insert(it, r);
        }
    }
}

}  // namespace

bool HistoryState::quest_hovers_shown() const noexcept {
    return hooks_.has_value() && loaded() && year_ == end_year();
}

std::string HistoryState::hook_template_title(int templ) const {
    if (hooks_) {
        for (const worldgen::inspect::TemplateEntry& t : hooks_->templates()) {
            if (t.id == templ) {
                return t.title;
            }
        }
    }
    return "template " + std::to_string(templ);
}

std::string HistoryState::hook_entity_name(int type, std::int64_t id) const {
    using worldgen::history::EntityType;
    if (!loaded()) {
        return {};
    }
    const worldgen::history::HistoryView& view = history_->view;
    const auto named = [&view, id](EntityType t, const char* fallback) {
        const std::string* name = view.name(t, id);
        return name != nullptr && !name->empty() ? *name : std::string(fallback) + std::to_string(id);
    };
    switch (type) {
    case 1:
        return named(EntityType::race, "race ");
    case 2:
        return named(EntityType::god, "god ");
    case 3:
        return named(EntityType::civilization, "civilization ");
    case 4:
        return named(EntityType::settlement, "settlement ");
    case 5: {
        const std::string_view name = history_->timeline.region_name(id, end_year());
        return name.empty() ? "region " + std::to_string(id) : std::string(name);
    }
    case 6:
        return figure_display_name(*history_, id);
    case 7:
        return named(EntityType::faction, "faction ");
    case 8:
        return named(EntityType::monster, "monster ");
    case 9: {
        // A site without a name of its own (a derived site): "<site word>
        // of <settlement>" or "<site word> (<x>, <y>)", so that a den or a
        // tomb can be told from the next.
        const std::string* name = view.name(EntityType::site, id);
        const worldgen::inspect::SiteRow* row = sites_ ? sites_->row(id) : nullptr;
        if ((name != nullptr && !name->empty()) || row == nullptr) {
            return copy_site_name(id);
        }
        const std::string word(worldgen::inspect::site_kind_word(row->kind));
        if (row->settlement != 0) {
            return word + " of " + hook_entity_name(4, row->settlement);
        }
        return word + " (" + std::to_string(row->x) + ", " + std::to_string(row->y) + ")";
    }
    case 10:
        return artifact_name(id);
    case 11: {
        const worldgen::inspect::RoadRow* road = roads_ ? roads_->row(id) : nullptr;
        if (road == nullptr) {
            return "road " + std::to_string(id);
        }
        return "the road from " + hook_entity_name(4, road->from_settlement) + " to " +
               hook_entity_name(4, road->to_settlement);
    }
    case 12: {
        if (hooks_) {
            for (const worldgen::inspect::ChronicleEntry& c : hooks_->chronicles().rows()) {
                if (c.id == id) {
                    return chronicle_name(c);
                }
            }
        }
        return "chronicle " + std::to_string(id);
    }
    case 13: {  // P6-08a r2 12a.2: a creature place, by its kind (a noun, or "<count> <plural>")
        const worldgen::inspect::CreaturePlaceRow* p = creatures_ ? creatures_->place(id) : nullptr;
        const worldgen::inspect::CreatureKindRow* k = p != nullptr ? creatures_->kind(p->kind) : nullptr;
        if (k == nullptr) {
            return "creature place " + std::to_string(id);
        }
        return p->count == 1 ? (k->noun.empty() ? k->name : k->noun) : std::to_string(p->count) + " " + k->plural;
    }
    default:
        return std::to_string(id);
    }
}

std::string HistoryState::chronicle_name(const worldgen::inspect::ChronicleEntry& row) const {
    return std::string(worldgen::inspect::chronicle_kind_word(row.kind)) + " of " +
           hook_entity_name(row.subject_type, row.subject);
}

std::string HistoryState::chronicle_place_name(const worldgen::inspect::ChronicleEntry& row) const {
    return row.site != 0 ? copy_site_name(row.site) : hook_entity_name(4, row.settlement);
}

std::optional<std::array<std::int64_t, 2>> HistoryState::chronicle_cell(
    const worldgen::inspect::ChronicleEntry& row) const {
    if (!sites_) {
        return std::nullopt;
    }
    if (row.site != 0) {
        const worldgen::inspect::SiteRow* s = sites_->row(row.site);
        return s != nullptr ? std::optional<std::array<std::int64_t, 2>>(std::array<std::int64_t, 2>{s->x, s->y})
                            : std::nullopt;
    }
    return sites_->settlement_cell(row.settlement);
}

std::string HistoryState::hook_place_name(const worldgen::inspect::HookEntry& row) const {
    if (row.site != 0) {
        return hook_entity_name(9, row.site);
    }
    if (row.settlement != 0) {
        return hook_entity_name(4, row.settlement);
    }
    return hook_entity_name(5, row.region);
}

std::vector<const worldgen::inspect::HookEntry*> HistoryState::hooks_at_settlement(std::int64_t settlement) const {
    std::vector<const worldgen::inspect::HookEntry*> out;
    if (!hooks_ || settlement == 0) {
        return out;
    }
    for (const worldgen::inspect::HookEntry& h : hooks_->rows()) {
        bool hit = (h.site == 0 && h.settlement == settlement) || (h.target_type == 4 && h.target_id == settlement);
        for (const worldgen::inspect::HookParam& p : h.params) {
            hit = hit || (p.type == 4 && p.value == settlement);
        }
        if (hit) {
            out.push_back(&h);
        }
    }
    // The sites drawn as part of the settlement's own glyph: its derived ruin
    // (kind 15) and a lair on its ruin (kind 1).
    if (sites_) {
        for (const worldgen::inspect::SiteRow& s : sites_->rows()) {
            if ((s.kind == 15 || s.kind == 1) && s.settlement == settlement) {
                merge_rows(out, hooks_->at_site(s.id));
            }
        }
    }
    return out;
}

std::string HistoryState::hooks_sites_text(const std::vector<std::int64_t>& sites) const {
    if (!quest_hovers_shown()) {
        return {};
    }
    std::vector<const worldgen::inspect::HookEntry*> rows;
    for (const std::int64_t s : sites) {
        if (s != 0) {
            merge_rows(rows, hooks_->at_site(s));
        }
    }
    std::vector<std::string> titles;
    for (const auto* h : rows) {
        titles.push_back(hook_template_title(h->templ));
    }
    return limited_list("hooks", titles);
}

std::string HistoryState::hooks_settlement_text(std::int64_t settlement) const {
    if (!quest_hovers_shown()) {
        return {};
    }
    std::vector<std::string> titles;
    for (const auto* h : hooks_at_settlement(settlement)) {
        titles.push_back(hook_template_title(h->templ));
    }
    return limited_list("hooks", titles);
}

std::string HistoryState::chronicles_sites_text(const std::vector<std::int64_t>& sites) const {
    if (!quest_hovers_shown()) {
        return {};
    }
    std::vector<std::string> items;
    for (const std::int64_t s : sites) {
        for (const worldgen::inspect::ChronicleEntry* c : hooks_->chronicles().at_site(s)) {
            items.push_back(chronicle_name(*c) + " (" + std::string(worldgen::inspect::chronicle_state_word(c->state)) +
                            ")");
        }
    }
    return limited_list("chronicles", items);
}

std::string HistoryState::chronicles_settlement_text(std::int64_t settlement) const {
    if (!quest_hovers_shown() || settlement == 0) {
        return {};
    }
    std::vector<std::string> items;
    std::vector<const worldgen::inspect::ChronicleEntry*> rows = hooks_->chronicles().at_settlement(settlement);
    // Annals left in a ruin lie at its derived ruin (kind 15), which the
    // ruin's own glyph stands for; so does a lair on the ruin (kind 1).
    if (sites_) {
        for (const worldgen::inspect::SiteRow& s : sites_->rows()) {
            if ((s.kind == 15 || s.kind == 1) && s.settlement == settlement) {
                for (const auto* c : hooks_->chronicles().at_site(s.id)) {
                    rows.push_back(c);
                }
            }
        }
    }
    std::sort(rows.begin(), rows.end(), [](const auto* a, const auto* b) { return a->id < b->id; });
    for (const worldgen::inspect::ChronicleEntry* c : rows) {
        items.push_back(chronicle_name(*c) + " (" + std::string(worldgen::inspect::chronicle_state_word(c->state)) +
                        ")");
    }
    return limited_list("chronicles", items);
}

}  // namespace unmapped
