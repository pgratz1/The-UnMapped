// HistoryState: the great matter and the lesser matters of spec P6-09b 18
// (the index, the names the model's lines use and the hovers' texts). No
// Godot types.

#include <algorithm>
#include <cstdint>
#include <exception>
#include <new>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "viewer/history_state.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/db/result.hpp"
#include "worldgen/inspect/matter_index.hpp"
#include "worldgen/inspect/structure_index.hpp"

namespace unmapped {

void HistoryState::load_matters(const worldgen::db::WorldReader& reader) {
    matters_.reset();
    matters_error_code_.clear();
    matters_error_message_.clear();
    great_dungeons_.clear();
    if (!history_) {
        return;
    }
    try {
        auto index = worldgen::inspect::MatterIndex::load(reader, &*history_, sites_ ? &*sites_ : nullptr,
                                                          hooks_ ? &*hooks_ : nullptr);
        if (!index.ok()) {
            matters_error_code_ = worldgen::db::error_code_name(index.error().code);
            matters_error_message_ = index.error().message;
            return;
        }
        if (!index.value().ran()) {
            return;  // a world without the stage: nothing to show, no error
        }
        matters_.emplace(std::move(index).value());
        // The owner of each great structure, for the hovers and the block's
        // "great dungeons:" line. A failure here leaves the owners unknown.
        if (!matters_->dungeons().empty()) {
            auto structures = worldgen::inspect::StructureIndex::load(reader, &*history_);
            for (const worldgen::inspect::MatterDungeon& d : matters_->dungeons()) {
                GreatDungeon g;
                g.structure = d.structure;
                g.matter = d.matter;
                g.tie = d.tie;
                const worldgen::inspect::StructureRow* x = structures.ok() ? structures.value().row(d.structure) : nullptr;
                if (x != nullptr && (x->owner_type == 9 || x->owner_type == 4)) {
                    g.owner_type = x->owner_type;
                    g.owner_id = x->owner_id;
                }
                great_dungeons_.push_back(g);
            }
        }
    } catch (const std::bad_alloc&) {
        matters_.reset();
        great_dungeons_.clear();
        matters_error_code_ = "out_of_memory";
        matters_error_message_ = "out of memory while reading the great matter";
    } catch (const std::exception& e) {
        matters_.reset();
        great_dungeons_.clear();
        matters_error_code_ = "corrupt_layer";
        matters_error_message_ = e.what();
    }
}

bool HistoryState::matter_hovers_shown() const noexcept {
    return matters_.has_value() && loaded() && year_ == end_year();
}

std::string HistoryState::matter_kind_label(int kind) const {
    if (matters_) {
        for (const worldgen::inspect::MatterKindEntry& k : matters_->kinds()) {
            if (k.id == kind) {
                return k.label;
            }
        }
    }
    return "kind " + std::to_string(kind);
}

std::string HistoryState::matter_rank_text(int rank) {
    return rank == 1 ? std::string("great matter") : "lesser matter " + std::to_string(rank);
}

// Lead ruling L-B19: an unnamed ruin reads "the ruin of <settlement>" and a
// grave "the grave of <figure>" where history names its owner; every other
// site as the Hooks tab names it.
std::string HistoryState::matter_site_name(std::int64_t site) const {
    const worldgen::inspect::SiteRow* row = sites_ && loaded() ? sites_->row(site) : nullptr;
    const std::string* name = loaded() ? history_->view.name(worldgen::history::EntityType::site, site) : nullptr;
    if (row != nullptr && (name == nullptr || name->empty())) {
        if (row->kind == 15 && row->settlement != 0) {
            return "the ruin of " + hook_entity_name(4, row->settlement);
        }
        const std::int64_t f = row->kind == 14 ? buried_figure(site) : 0;
        if (f != 0) {
            return "the grave of " + figure_display_name(*history_, f);
        }
    }
    return hook_entity_name(9, site);
}

std::string HistoryState::matter_place_name(const worldgen::inspect::MatterPlace& place) const {
    if (place.site != 0) {
        return matter_site_name(place.site);
    }
    if (place.settlement != 0) {
        return hook_entity_name(4, place.settlement);
    }
    return hook_entity_name(5, place.region);
}

std::string HistoryState::matter_key_name(const worldgen::inspect::MatterKey& key) const {
    switch (key.type) {
    case 10:
    case 12:
        return hook_entity_name(key.type, key.ref);
    case 21: {  // a lesser item: a dungeon_prize row
        const worldgen::inspect::PrizeRow* prize = sites_ ? sites_->prize(key.ref) : nullptr;
        const std::string text = prize != nullptr ? prize_text(*prize) : std::string();
        return text.empty() ? "item " + std::to_string(key.ref) : text;
    }
    case 23: {  // a book copy
        if (spellbooks_) {
            for (const worldgen::inspect::SpellbookRow& r : spellbooks_->rows()) {
                if (r.id == key.ref) {
                    const worldgen::db::BookRow* b = book(r.book);
                    if (b != nullptr && !b->title.empty()) {
                        return "a copy of " + b->title;
                    }
                }
            }
        }
        return "copy " + std::to_string(key.ref);
    }
    default:
        return std::to_string(key.ref);
    }
}

namespace {

// A site of history that may have no glyph of its own at E: a lair (never
// drawn) or a site that has ended (a sealed delving, a fallen tower).
bool without_glyph(const worldgen::inspect::SiteRow& row) {
    return row.kind == 1 || (row.kind <= 10 && row.ended_year.has_value());
}

}  // namespace

void HistoryState::add_matter_parts(std::vector<std::pair<int, int>>& parts,
                                    const std::vector<std::pair<int, int>>& rows) const {
    for (const std::pair<int, int>& r : rows) {
        if (std::find(parts.begin(), parts.end(), r) == parts.end()) {
            parts.push_back(r);
        }
    }
}

std::string HistoryState::matter_parts_text(const std::vector<std::pair<int, int>>& parts,
                                            const std::vector<int>& ties) const {
    std::vector<std::pair<int, int>> sorted = parts;
    std::sort(sorted.begin(), sorted.end());
    std::string text;
    for (const auto& [matter, role] : sorted) {
        text += "; " + matter_rank_text(matter) + ": " + std::string(worldgen::inspect::matter_place_word(role));
    }
    for (const int tie : ties) {
        text += "; great dungeon: " + std::string(worldgen::inspect::matter_tie_word(tie));
    }
    return text;
}

std::string HistoryState::matter_sites_text(const std::vector<std::int64_t>& sites) const {
    if (!matter_hovers_shown()) {
        return {};
    }
    std::vector<std::pair<int, int>> parts;
    std::vector<int> ties;
    for (const std::int64_t s : sites) {
        if (s != 0) {
            add_matter_parts(parts, matters_->at_site(s));
        }
    }
    for (const GreatDungeon& g : great_dungeons_) {
        if (g.owner_type == 9 && g.owner_id != 0 && std::find(sites.begin(), sites.end(), g.owner_id) != sites.end()) {
            ties.push_back(g.tie);
        }
    }
    return matter_parts_text(parts, ties);
}

std::string HistoryState::matter_settlement_text(std::int64_t settlement) const {
    if (!matter_hovers_shown() || settlement == 0) {
        return {};
    }
    std::vector<std::pair<int, int>> parts;
    std::vector<int> ties;
    add_matter_parts(parts, matters_->at_settlement(settlement));
    // The sites the settlement's own glyph stands for: its derived ruin
    // (kind 15), a lair on its ruin (kind 1) and its ended sites (a hold's
    // sealed delvings).
    std::vector<std::int64_t> own;
    if (sites_) {
        for (const worldgen::inspect::SiteRow& s : sites_->rows()) {
            if ((s.kind == 15 || without_glyph(s)) && s.settlement == settlement) {
                own.push_back(s.id);
                add_matter_parts(parts, matters_->at_site(s.id));
            }
        }
    }
    for (const GreatDungeon& g : great_dungeons_) {
        if ((g.owner_type == 4 && g.owner_id == settlement) ||
            (g.owner_type == 9 && std::find(own.begin(), own.end(), g.owner_id) != own.end())) {
            ties.push_back(g.tie);
        }
    }
    return matter_parts_text(parts, ties);
}

std::string HistoryState::matter_cell_text(std::int64_t x, std::int64_t y) const {
    if (!matter_hovers_shown()) {
        return {};
    }
    std::vector<std::pair<int, int>> parts;
    // A ruin's glyph is hidden while the Faded box is off, so a ruin's
    // places are named at the cell too.
    const auto ruined = [this](std::int64_t settlement) {
        for (const worldgen::db::SettlementRow& u : history_->tables.settlements) {
            if (u.id == settlement) {
                return u.status >= 3;
            }
        }
        return false;
    };
    for (const worldgen::inspect::MatterEntry& m : matters_->rows()) {
        for (const worldgen::inspect::MatterPlace& p : m.places) {
            if (p.x != x || p.y != y) {
                continue;
            }
            const worldgen::inspect::SiteRow* row = p.site != 0 && sites_ ? sites_->row(p.site) : nullptr;
            if (p.form == 3 || p.form == 4 || (row != nullptr && (without_glyph(*row) || row->kind == 15)) ||
                (p.site == 0 && ruined(p.settlement))) {
                add_matter_parts(parts, {{m.id, p.role}});
            }
        }
    }
    std::vector<int> ties;
    for (const GreatDungeon& g : great_dungeons_) {
        const worldgen::inspect::SiteRow* row = g.owner_type == 9 && sites_ ? sites_->row(g.owner_id) : nullptr;
        if (row != nullptr && (without_glyph(*row) || row->kind == 15) && row->x == x && row->y == y) {
            ties.push_back(g.tie);
        } else if (g.owner_type == 4 && ruined(g.owner_id)) {
            const auto cell = sites_ ? sites_->settlement_cell(g.owner_id) : std::nullopt;
            if (cell && (*cell)[0] == x && (*cell)[1] == y) {
                ties.push_back(g.tie);
            }
        }
    }
    return matter_parts_text(parts, ties);
}

}  // namespace unmapped
