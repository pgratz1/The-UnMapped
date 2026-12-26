// ViewerModel: the quest hooks and placed chronicles of spec P6-07 14 (the
// Hooks tab, the annals line of a civilization's entry, the roll and hooks
// lines of a faction's entry). Every row comes from worldgen's HookIndex
// through HistoryState; this file only turns them into Godot values.

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

#include "viewer/browser_state.hpp"
#include "viewer/viewer_model.hpp"
#include "worldgen/derive/hooks.hpp"
#include "worldgen/inspect/hook_index.hpp"

namespace unmapped {

namespace {

// A line of pieces, each plain text or a link (target non-empty), offsets in
// characters (as linked_dictionary).
godot::Dictionary pieces_dictionary(const std::vector<std::pair<std::string, std::string>>& pieces) {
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

std::vector<std::pair<std::string, std::string>> ViewerModel::hook_pieces(const worldgen::inspect::HookEntry& h) const {
    const worldgen::inspect::SiteIndex* sites = history_.site_index();
    const int64_t n = sites != nullptr ? sites->map_size() : 0;
    const std::string cell = n > 0 ? "cell" + std::to_string(h.y * n + h.x) : std::string();
    // The browser's entry of an entity, else the hook's cell (14: "a quest
    // giver or target name selects its entity").
    const auto target_of = [&](int type, int64_t id) -> std::string {
        switch (type) {
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
        case 10:
            return browser_target(type, id);
        case 9: {
            // A site of history selects its place; a derived site has no
            // entry of its own: its cell.
            const auto& rows = history_.history().tables.sites;
            for (const auto& r : rows) {
                if (r.id == id) {
                    return browser_target(BROWSER_SITE, id);
                }
            }
            const std::string own = site_cell_target(id);
            return own.empty() ? cell : own;
        }
        default:
            return cell;  // 1 race, 8 monster, 11 road, 12 chronicle
        }
    };
    std::vector<std::pair<std::string, std::string>> pieces;
    pieces.emplace_back(history_.hook_entity_name(h.giver_type, h.giver_id), target_of(h.giver_type, h.giver_id));
    pieces.emplace_back(" -> ", "");
    pieces.emplace_back(history_.hook_entity_name(h.target_type, h.target_id), target_of(h.target_type, h.target_id));
    // A target that is the place itself (a site, P6-07 5.3) is not named twice.
    if (!(h.target_type == 9 && h.target_id == h.site)) {
        pieces.emplace_back(" at ", "");
        pieces.emplace_back(history_.hook_place_name(h), cell);
    }
    // P6-09b 18: the matters the hook is linked to.
    pieces.emplace_back(" (" + std::to_string(h.year) + ")" + (h.floor ? " [floor]" : "") + hook_matter_tags(h.id), "");
    return pieces;
}

godot::Dictionary ViewerModel::get_hook_line(int64_t hook) const {
    const worldgen::inspect::HookIndex* index = history_.loaded() ? history_.hook_index() : nullptr;
    if (index == nullptr || hook < 1 || static_cast<std::size_t>(hook) > index->rows().size()) {
        return {};
    }
    const worldgen::inspect::HookEntry& h = index->rows()[static_cast<std::size_t>(hook - 1)];
    if (h.id != hook) {
        return {};
    }
    godot::Dictionary line = pieces_dictionary(hook_pieces(h));
    line["hook"] = h.id;
    line["templ"] = static_cast<int64_t>(h.templ);
    return line;
}

godot::Array ViewerModel::get_hook_lines() const {
    godot::Array out;
    const worldgen::inspect::HookIndex* index = history_.loaded() ? history_.hook_index() : nullptr;
    if (index == nullptr) {
        return out;
    }
    for (const worldgen::inspect::TemplateEntry& t : index->templates()) {
        const std::vector<const worldgen::inspect::HookEntry*> rows = index->of_template(t.id);
        if (rows.empty()) {
            continue;
        }
        godot::Dictionary heading;
        heading["heading"] = godot::String::utf8(t.title.c_str());
        heading["templ"] = static_cast<int64_t>(t.id);
        heading["count"] = static_cast<int64_t>(rows.size());
        out.push_back(heading);
        for (const worldgen::inspect::HookEntry* h : rows) {
            godot::Dictionary line = pieces_dictionary(hook_pieces(*h));
            line["hook"] = h->id;
            line["templ"] = static_cast<int64_t>(h->templ);
            out.push_back(line);
        }
    }
    return out;
}

godot::Array ViewerModel::get_civilization_tail(int64_t civilization) const {
    godot::Array out;
    const worldgen::inspect::HookIndex* index = history_.loaded() ? history_.hook_index() : nullptr;
    if (index == nullptr) {
        return out;
    }
    const worldgen::inspect::ChronicleEntry* annals =
        index->chronicles().of_subject(static_cast<int>(worldgen::derive::CHRONICLE_ANNALS), civilization);
    if (annals == nullptr) {
        return out;
    }
    const worldgen::inspect::SiteIndex* sites = history_.site_index();
    const auto cell = history_.chronicle_cell(*annals);
    std::string place = history_.chronicle_place_name(*annals);
    std::string target;
    if (cell && sites != nullptr && sites->map_size() > 0) {
        place += " (" + std::to_string((*cell)[0]) + ", " + std::to_string((*cell)[1]) + ")";
        target = "cell" + std::to_string((*cell)[1] * sites->map_size() + (*cell)[0]);
    }
    out.push_back(pieces_dictionary(
        {{"annals: ", ""},
         {place, target},
         {", " + std::string(worldgen::inspect::chronicle_state_word(annals->state)), ""}}));
    return out;
}

godot::Array ViewerModel::get_faction_tail(int64_t faction) const {
    godot::Array out;
    const worldgen::inspect::HookIndex* index = history_.loaded() ? history_.hook_index() : nullptr;
    if (index == nullptr) {
        return out;
    }
    if (const worldgen::inspect::ChronicleEntry* roll =
            index->chronicles().of_subject(static_cast<int>(worldgen::derive::CHRONICLE_ROLL), faction)) {
        const worldgen::inspect::SiteIndex* sites = history_.site_index();
        const auto cell = history_.chronicle_cell(*roll);
        const std::string target = cell && sites != nullptr && sites->map_size() > 0
                                       ? "cell" + std::to_string((*cell)[1] * sites->map_size() + (*cell)[0])
                                       : std::string();
        out.push_back(pieces_dictionary(
            {{"roll of battles: " + std::to_string(roll->events) + (roll->events == 1 ? " battle, " : " battles, "), ""},
             {history_.chronicle_place_name(*roll), target},
             {", " + std::string(worldgen::inspect::chronicle_state_word(roll->state)), ""}}));
    }
    const std::vector<const worldgen::inspect::HookEntry*> hooks = index->of_entity(7, faction);
    if (!hooks.empty()) {
        out.push_back(pieces_dictionary({{"hooks:", ""}}));
        for (const worldgen::inspect::HookEntry* h : hooks) {
            std::vector<std::pair<std::string, std::string>> pieces = hook_pieces(*h);
            pieces.insert(pieces.begin(), {"  ", ""});
            godot::Dictionary line = pieces_dictionary(pieces);
            line["hook"] = h->id;
            out.push_back(line);
        }
    }
    return out;
}

}  // namespace unmapped
