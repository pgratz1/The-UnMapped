// ViewerModel: the great matter and the lesser matters of spec P6-09b 18 (the
// Hooks tab's first block, the tags of the hook lines, the tail line of an
// actor's entry and the map's rings). Every row comes from worldgen's
// MatterIndex through HistoryState; this file only turns them into Godot
// values.

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

#include "viewer/browser_state.hpp"
#include "viewer/viewer_model.hpp"
#include "worldgen/inspect/matter_index.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace unmapped {

namespace {

namespace wi = worldgen::inspect;

using Pieces = std::vector<std::pair<std::string, std::string>>;

// A line of pieces, each plain text or a link (target non-empty), offsets in
// characters (as linked_dictionary).
godot::Dictionary pieces_dictionary(const Pieces& pieces) {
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

godot::Dictionary line_of(const Pieces& pieces, int matter, const char* part) {
    godot::Dictionary line = pieces_dictionary(pieces);
    line["matter"] = static_cast<int64_t>(matter);
    line["part"] = godot::String(part);
    return line;
}

}  // namespace

std::string ViewerModel::hook_matter_tags(int64_t hook) const {
    const wi::MatterIndex* matters = history_.loaded() ? history_.matter_index() : nullptr;
    std::string tags;
    if (matters == nullptr) {
        return tags;
    }
    for (const wi::MatterEntry& m : matters->rows()) {
        const auto it = std::lower_bound(m.hooks.begin(), m.hooks.end(), std::make_pair(hook, 0));
        if (it != m.hooks.end() && it->first == hook) {
            tags += m.id == 1 ? std::string(" [great matter]") : " [lesser " + std::to_string(m.id) + "]";
        }
    }
    return tags;
}

godot::Array ViewerModel::get_matter_lines() const {
    godot::Array out;
    const wi::MatterIndex* matters = history_.loaded() ? history_.matter_index() : nullptr;
    if (matters == nullptr) {
        return out;
    }
    if (matters->rows().empty()) {
        out.push_back(line_of({{"No great matter in this world.", ""}}, 0, "none"));
        return out;
    }
    const wi::SiteIndex* sites = history_.site_index();
    const int64_t n = sites != nullptr ? sites->map_size() : 0;
    const auto cell_of = [n](int64_t x, int64_t y) {
        return n > 0 ? "cell" + std::to_string(y * n + x) : std::string();
    };
    // An actor's link: its entry in the browser; a site of history its
    // place, a derived site its cell; a race none.
    const auto entity_target = [&](int type, int64_t id) -> std::string {
        switch (type) {
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
        case 8:
        case 10:
            return browser_target(type, id);
        case 9: {
            for (const auto& r : history_.history().tables.sites) {
                if (r.id == id) {
                    return browser_target(BROWSER_SITE, id);
                }
            }
            return site_cell_target(id);
        }
        default:
            return {};
        }
    };
    const auto actors_line = [&](const wi::MatterEntry& m, const std::string& indent) {
        Pieces pieces{{indent + "actors: ", ""}};
        for (std::size_t i = 0; i < m.actors.size(); ++i) {
            const wi::MatterActor& a = m.actors[i];
            pieces.emplace_back(i == 0 ? "" : ", ", "");
            pieces.emplace_back(history_.hook_entity_name(a.type, a.ref), entity_target(a.type, a.ref));
            pieces.emplace_back(" (" + std::string(wi::matter_actor_word(a.role)) + ")", "");
        }
        if (m.actors.empty()) {
            pieces.emplace_back("none", "");
        }
        return line_of(pieces, m.id, "actors");
    };
    const auto places_line = [&](const wi::MatterEntry& m, const std::string& indent) {
        Pieces pieces{{indent + "places: ", ""}};
        for (std::size_t i = 0; i < m.places.size(); ++i) {
            const wi::MatterPlace& p = m.places[i];
            pieces.emplace_back(i == 0 ? "" : ", ", "");
            pieces.emplace_back(history_.matter_place_name(p), cell_of(p.x, p.y));
            pieces.emplace_back(" (" + std::string(wi::matter_place_word(p.role)) + ")", "");
        }
        return line_of(pieces, m.id, "places");
    };

    const wi::MatterEntry& great = matters->rows().front();
    {
        godot::Dictionary title = line_of({{"The great matter: " + great.title, ""}}, 1, "title");
        title["bold"] = true;
        out.push_back(title);
    }
    out.push_back(line_of({{history_.matter_kind_label(great.kind) + "; " + std::string(wi::matter_state_word(great.state)), ""}},
                          1, "state"));
    out.push_back(actors_line(great, ""));
    out.push_back(places_line(great, ""));
    {
        Pieces pieces{{"keys: ", ""}};
        for (std::size_t i = 0; i < great.keys.size(); ++i) {
            const wi::MatterKey& k = great.keys[i];
            pieces.emplace_back(i == 0 ? "" : ", ", "");
            const wi::MatterPlace* p = k.place >= 1 && static_cast<std::size_t>(k.place) <= great.places.size()
                                           ? &great.places[static_cast<std::size_t>(k.place - 1)]
                                           : nullptr;
            const std::string cell = p != nullptr ? cell_of(p->x, p->y) : std::string();
            pieces.emplace_back(history_.matter_key_name(k), k.type == 10 ? browser_target(BROWSER_ARTIFACT, k.ref) : cell);
            if (p != nullptr) {
                pieces.emplace_back(" at ", "");
                pieces.emplace_back(history_.matter_place_name(*p), cell);
            }
            if (k.holder_civ != 0) {
                pieces.emplace_back(" (held by ", "");
                pieces.emplace_back(history_.hook_entity_name(3, k.holder_civ),
                                    browser_target(BROWSER_CIVILIZATION, k.holder_civ));
                pieces.emplace_back(")", "");
            }
        }
        if (great.keys.empty()) {
            pieces.emplace_back("none", "");
        }
        out.push_back(line_of(pieces, 1, "keys"));
    }
    {
        Pieces pieces{{"great dungeons: ", ""}};
        bool first = true;
        for (const HistoryState::GreatDungeon& d : history_.great_dungeons()) {
            pieces.emplace_back(first ? "" : ", ", "");
            first = false;
            std::string name = "structure " + std::to_string(d.structure);
            std::string target;
            if (d.owner_type == 9) {
                name = history_.hook_entity_name(9, d.owner_id);
                target = site_cell_target(d.owner_id);
            } else if (d.owner_type == 4) {
                name = history_.hook_entity_name(4, d.owner_id);
                const auto cell = sites != nullptr ? sites->settlement_cell(d.owner_id) : std::nullopt;
                target = cell ? cell_of((*cell)[0], (*cell)[1]) : std::string();
            }
            pieces.emplace_back(name, target);
            const std::string tie(wi::matter_tie_word(d.tie));
            pieces.emplace_back(d.matter == 0   ? std::string(" (free)")
                                : d.matter == 1 ? " (" + tie + ")"
                                                : " (lesser " + std::to_string(d.matter) + ": " + tie + ")",
                                "");
        }
        if (first) {
            pieces.emplace_back("none", "");
        }
        out.push_back(line_of(pieces, 1, "dungeons"));
    }
    for (std::size_t i = 1; i < matters->rows().size(); ++i) {
        const wi::MatterEntry& m = matters->rows()[i];
        const bool expanded = std::binary_search(matter_expanded_.begin(), matter_expanded_.end(), int64_t{m.id});
        godot::Dictionary head = line_of(
            {{"Lesser: " + m.title + " (" + history_.matter_kind_label(m.kind) + ")", "matter" + std::to_string(m.id)}},
            m.id, "lesser");
        head["expanded"] = expanded;
        out.push_back(head);
        if (expanded) {
            out.push_back(line_of({{"  " + std::string(wi::matter_state_word(m.state)), ""}}, m.id, "state"));
            out.push_back(actors_line(m, "  "));
            out.push_back(places_line(m, "  "));
        }
    }
    return out;
}

bool ViewerModel::toggle_matter(int64_t rank) {
    const wi::MatterIndex* matters = history_.loaded() ? history_.matter_index() : nullptr;
    if (matters == nullptr || rank < 2 || static_cast<std::size_t>(rank) > matters->rows().size()) {
        return false;
    }
    const auto it = std::lower_bound(matter_expanded_.begin(), matter_expanded_.end(), rank);
    if (it != matter_expanded_.end() && *it == rank) {
        matter_expanded_.erase(it);
    } else {
        matter_expanded_.insert(it, rank);
    }
    emit_signal("matter_lines_changed");
    return true;
}

godot::Array ViewerModel::get_matter_tail(int64_t type, int64_t id) const {
    godot::Array out;
    const wi::MatterIndex* matters = history_.loaded() ? history_.matter_index() : nullptr;
    if (matters == nullptr || id == 0) {
        return out;
    }
    const std::vector<std::pair<int, int>> rows = matters->of_entity(static_cast<int>(type), id);
    for (const auto& [matter, role] : rows) {
        if (matter < 1 || static_cast<std::size_t>(matter) > matters->rows().size()) {
            continue;
        }
        // The subject row (role 0) is left out when the entity is an actor too.
        const int rank = matter;
        if (role == 0 && std::any_of(rows.begin(), rows.end(),
                                     [rank](const std::pair<int, int>& r) { return r.first == rank && r.second != 0; })) {
            continue;
        }
        const wi::MatterEntry& m = matters->rows()[static_cast<std::size_t>(matter - 1)];
        const std::string word = role == 0 ? std::string("subject") : std::string(wi::matter_actor_word(role));
        out.push_back(line_of({{HistoryState::matter_rank_text(matter) + ": " + word + " in " + m.title, ""}}, matter,
                              "tail"));
    }
    return out;
}

godot::Array ViewerModel::get_matter_rings() const {
    godot::Array out;
    const wi::MatterIndex* matters = history_.loaded() ? history_.matter_index() : nullptr;
    const wi::MatterEntry* great = matters != nullptr ? matters->great() : nullptr;
    if (great == nullptr || !matter_shown_ || !history_.markers_enabled() || !history_.matter_hovers_shown()) {
        return out;
    }
    // The heart last, above the others (as draw_matter_rings).
    for (auto it = great->places.rbegin(); it != great->places.rend(); ++it) {
        godot::Dictionary ring;
        ring["x"] = it->x;
        ring["y"] = it->y;
        ring["radius"] = int64_t{it->role == 1 ? 2 : 1};
        out.push_back(ring);
    }
    return out;
}

}  // namespace unmapped
