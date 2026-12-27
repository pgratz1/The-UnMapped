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
#include "worldgen/derive/matter.hpp"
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
    // An entity's link: its entry in the browser; a site of history its
    // place, a derived site its cell; a great structure its owner's cell; a
    // race, a lesser item, a copy, a chronicle or an event none.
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
        case 24: {
            for (const HistoryState::GreatDungeon& d : history_.great_dungeons()) {
                if (d.structure == id && d.owner_type == 9) {
                    return site_cell_target(d.owner_id);
                }
                if (d.structure == id && d.owner_type == 4) {
                    const auto cell = sites != nullptr ? sites->settlement_cell(d.owner_id) : std::nullopt;
                    return cell ? cell_of((*cell)[0], (*cell)[1]) : std::string();
                }
            }
            return {};
        }
        default:
            return {};
        }
    };
    const auto named = [&](Pieces& pieces, int type, int64_t id) {
        pieces.emplace_back(history_.matter_entity_name(type, id), entity_target(type, id));
    };
    const auto actor_at = [](const wi::MatterEntry& m, int seq) -> const wi::MatterActor* {
        return seq >= 1 && static_cast<std::size_t>(seq) <= m.actors.size() ? &m.actors[static_cast<std::size_t>(seq - 1)]
                                                                            : nullptr;
    };
    const auto place_at = [](const wi::MatterEntry& m, int seq) -> const wi::MatterPlace* {
        return seq >= 1 && static_cast<std::size_t>(seq) <= m.places.size() ? &m.places[static_cast<std::size_t>(seq - 1)]
                                                                            : nullptr;
    };
    const auto actors_line = [&](const wi::MatterEntry& m, const std::string& indent) {
        Pieces pieces{{indent + "actors: ", ""}};
        for (std::size_t i = 0; i < m.actors.size(); ++i) {
            const wi::MatterActor& a = m.actors[i];
            pieces.emplace_back(i == 0 ? "" : ", ", "");
            named(pieces, a.type, a.ref);
            pieces.emplace_back(" (" + std::string(wi::matter_actor_word(a.role)), "");
            if (a.stance != 0) {  // P6-09e 19
                pieces.emplace_back(", " + std::string(wi::matter_stance_word(a.stance)) + " ", "");
                named(pieces, a.toward_type, a.toward);
                if (HistoryState::matter_opposed_ally(m, a)) {
                    pieces.emplace_back(", opposed in this matter", "");
                }
            }
            pieces.emplace_back((a.side != 0 ? "; side " + std::to_string(a.side) : std::string()) + ")", "");
        }
        if (m.actors.empty()) {
            pieces.emplace_back("none", "");
        }
        return line_of(pieces, m.id, "actors");
    };
    // The realms and factions of no side, and every advocate (10.3).
    const auto uncommitted_line = [&](const wi::MatterEntry& m, const std::string& indent) {
        Pieces pieces{{indent + "uncommitted: ", ""}};
        bool first = true;
        for (const wi::MatterActor& a : m.actors) {
            const bool advocate = HistoryState::matter_advocate(m, a);
            if (a.side != 0 || (!advocate && a.type != 3 && a.type != 7)) {
                continue;
            }
            pieces.emplace_back(first ? "" : ", ", "");
            first = false;
            named(pieces, a.type, a.ref);
            if (a.want != 0) {
                pieces.emplace_back(" (" + std::string(advocate ? "advocate of ending " + std::to_string(a.ending) + ", " : "") +
                                        "wants to " + history_.matter_phrase(m, a.want, a.want_type, a.want_ref, a.type, a.ref) +
                                        ")",
                                    "");
            }
        }
        if (first) {
            pieces.emplace_back("none", "");
        }
        return line_of(pieces, m.id, "uncommitted");
    };
    const auto places_line = [&](const wi::MatterEntry& m, const std::string& indent) {
        Pieces pieces{{indent + "places: ", ""}};
        for (std::size_t i = 0; i < m.places.size(); ++i) {
            const wi::MatterPlace& p = m.places[i];
            const int side = HistoryState::matter_place_side(m, p);
            pieces.emplace_back(i == 0 ? "" : ", ", "");
            pieces.emplace_back(history_.matter_place_name(p), cell_of(p.x, p.y));
            pieces.emplace_back(" (" + std::string(wi::matter_place_word(p.role)) +
                                    (side != 0 ? ", side " + std::to_string(side) : std::string()) + ")",
                                "");
        }
        return line_of(pieces, m.id, "places");
    };
    // P6-09e 19: the sides, where each is heard of, and the endings.
    const auto sides_lines = [&](const wi::MatterEntry& m, const std::string& indent) {
        out.push_back(line_of({{indent + "sides:" + (m.sides.empty() ? " none" : wi::two_sided(m) ? " (two-sided)" : ""), ""}},
                              m.id, "sides_head"));
        for (const wi::MatterSide& s : m.sides) {
            const wi::MatterActor* lead = actor_at(m, s.lead);
            Pieces pieces{{indent + "  " + std::to_string(s.seq) + ". ", ""}};
            if (lead != nullptr) {
                named(pieces, lead->type, lead->ref);
            }
            for (std::size_t i = 0; i < s.co_leads.size(); ++i) {  // W7
                const wi::MatterActor* co = actor_at(m, s.co_leads[i]);
                pieces.emplace_back(i == 0 ? " with " : ", ", "");
                if (co != nullptr) {
                    named(pieces, co->type, co->ref);
                }
            }
            pieces.emplace_back(" \xE2\x80\x94 wants to " +
                                    history_.matter_phrase(m, s.want, s.want_type, s.want_ref, lead != nullptr ? lead->type : 0,
                                                           lead != nullptr ? lead->ref : 0) +
                                    "; voice: ",
                                "");
            const wi::MatterActor* voice = actor_at(m, s.voice);
            if (voice != nullptr) {
                named(pieces, 6, voice->ref);
            } else {
                pieces.emplace_back("none", "");
            }
            if (s.open_type == 0) {
                pieces.emplace_back("; cannot be joined", "");
            } else {
                pieces.emplace_back(s.open_type == 6 ? "; opens by winning over " : "; opens by standing with ", "");
                named(pieces, s.open_type, s.open_ref);
                std::string service(wi::matter_service_word(s.service));
                if (s.service_ref != 0) {
                    service += ": " + history_.matter_entity_name(s.service_type, s.service_ref);
                } else if (s.service_hook != 0) {
                    service += ": " + history_.matter_hook_title(s.service_hook);
                }
                pieces.emplace_back(" (" + service + ")", "");
            }
            pieces.emplace_back("; court: ", "");
            const wi::MatterPlace* court = place_at(m, s.place);
            if (court != nullptr) {
                pieces.emplace_back(history_.matter_place_name(*court), cell_of(court->x, court->y));
            } else {
                pieces.emplace_back("none", "");
            }
            if (s.rule == worldgen::derive::MATTER_SIDE_RULE_DARK) {
                pieces.emplace_back("; the dark party", "");
            }
            godot::Dictionary line = line_of(pieces, m.id, "side");
            line["seq"] = static_cast<int64_t>(s.seq);
            out.push_back(line);
        }
        out.push_back(line_of({{indent + "heard in:" + (m.rumours.empty() ? " none" : ""), ""}}, m.id, "heard_head"));
        for (const wi::MatterRumour& r : m.rumours) {
            Pieces pieces{{indent + "  ", ""}};
            named(pieces, 4, r.settlement);
            pieces.emplace_back(" \xE2\x80\x94 " + HistoryState::matter_rumour_of(r) + ", " +
                                    std::string(wi::matter_rumour_word(r.source)) + "; points at ",
                                "");
            const std::pair<int, std::int64_t> shown = wi::matter_object_entity(m, r.point_type, r.point_ref);  // W2
            named(pieces, shown.first, shown.second);
            godot::Dictionary line = line_of(pieces, m.id, "heard");
            line["seq"] = static_cast<int64_t>(r.seq);
            out.push_back(line);
        }
        out.push_back(line_of({{indent + "endings:" + (m.endings.empty() ? " none" : ""), ""}}, m.id, "endings_head"));
        for (const wi::MatterEnding& e : m.endings) {
            Pieces pieces{{indent + "  " + std::to_string(e.seq) + ". " +
                               history_.matter_phrase(m, e.outcome, e.object_type, e.object, e.gainer_type, e.gainer, true),
                           ""}};
            if (e.gainer != 0) {
                pieces.emplace_back("; to ", "");
                named(pieces, e.gainer_type, e.gainer);
            }
            if (e.loser != 0) {
                pieces.emplace_back("; ", "");
                named(pieces, e.loser_type, e.loser);
                pieces.emplace_back(" loses", "");
            }
            pieces.emplace_back(std::string(wi::matter_seal_text(e.seal, e.object_type)) + "; favoured by ", "");  // W3
            bool first = true;
            for (const wi::MatterActor& a : m.actors) {
                if (a.ending != e.seq) {
                    continue;
                }
                pieces.emplace_back(first ? "" : ", ", "");
                first = false;
                named(pieces, a.type, a.ref);
                if (HistoryState::matter_advocate(m, a)) {
                    pieces.emplace_back(" (advocate)", "");
                }
            }
            if (first) {
                pieces.emplace_back("no one", "");
            }
            godot::Dictionary line = line_of(pieces, m.id, "ending");
            line["seq"] = static_cast<int64_t>(e.seq);
            out.push_back(line);
        }
    };
    // 12.4: the matters this one crosses, one line per other matter.
    const auto crosses_lines = [&](const wi::MatterEntry& m, const std::string& indent) {
        const std::vector<wi::MatterLink> links = matters->links_of(m.id);
        out.push_back(line_of({{indent + "crosses:" + (links.empty() ? " none" : ""), ""}}, m.id, "crosses_head"));
        for (std::size_t i = 0; i < links.size();) {
            const int other = links[i].a == m.id ? links[i].b : links[i].a;
            Pieces pieces{{indent + "  ", ""}};
            if (other >= 2 && static_cast<std::size_t>(other) <= matters->rows().size()) {
                pieces.emplace_back(matters->rows()[static_cast<std::size_t>(other - 1)].title, "matter" + std::to_string(other));
            } else {
                pieces.emplace_back("the great matter", "");
            }
            pieces.emplace_back(": ", "");
            int tie = 0;
            for (bool first = true; i < links.size() && (links[i].a == m.id ? links[i].b : links[i].a) == other; ++i) {
                const wi::MatterLink& k = links[i];
                pieces.emplace_back(first ? std::string() : k.tie == tie ? std::string(", ") : std::string("; "), "");
                if (k.tie != tie) {
                    pieces.emplace_back(std::string(wi::matter_link_word(k.tie)) + " ", "");
                }
                if (k.tie == worldgen::derive::MATTER_LINK_HOOK) {
                    pieces.emplace_back(history_.matter_hook_title(k.ref), "");
                } else {
                    named(pieces, k.type, k.ref);
                }
                tie = k.tie;
                first = false;
            }
            godot::Dictionary line = line_of(pieces, m.id, "cross");
            line["other"] = static_cast<int64_t>(other);
            out.push_back(line);
        }
    };

    const wi::MatterEntry& great = matters->rows().front();
    {
        godot::Dictionary title = line_of({{"The great matter: " + great.title, ""}}, 1, "title");
        title["bold"] = true;
        out.push_back(title);
    }
    out.push_back(line_of({{history_.matter_kind_label(great.kind) + "; " +
                                std::string(wi::matter_state_text(great, history_.matter_subject_asleep(great))),
                            ""}},
                          1, "state"));
    out.push_back(actors_line(great, ""));
    out.push_back(uncommitted_line(great, ""));
    sides_lines(great, "");
    out.push_back(places_line(great, ""));
    {
        Pieces pieces{{"keys: ", ""}};
        for (std::size_t i = 0; i < great.keys.size(); ++i) {
            const wi::MatterKey& k = great.keys[i];
            pieces.emplace_back(i == 0 ? "" : ", ", "");
            const wi::MatterPlace* p = place_at(great, k.place);
            const std::string cell = p != nullptr ? cell_of(p->x, p->y) : std::string();
            pieces.emplace_back(history_.matter_key_name(k), k.type == 10 ? browser_target(BROWSER_ARTIFACT, k.ref) : cell);
            if (p != nullptr) {
                pieces.emplace_back(" at ", "");
                pieces.emplace_back(history_.matter_place_name(*p), cell);
            }
            // P6-09e 12.2: the reason of the key, after its holder (W4).
            const bool held_reason = k.reason == worldgen::derive::MATTER_REASON_HELD_BY && k.holder_civ != 0;
            const bool same_holder = held_reason && k.reason_type == 3 && k.reason_ref == k.holder_civ;
            const bool reason = k.reason != 0 && !same_holder;
            if (k.holder_civ != 0 || reason) {
                pieces.emplace_back(" (", "");
                if (k.holder_civ != 0) {
                    pieces.emplace_back("held by ", "");
                    named(pieces, 3, k.holder_civ);
                }
                if (reason) {
                    pieces.emplace_back(std::string(k.holder_civ != 0 ? "; " : "") +
                                            (held_reason ? std::string("in the keeping of")
                                                         : std::string(wi::matter_reason_word(k.reason))),
                                        "");
                    if (k.reason_ref != 0) {
                        pieces.emplace_back(" ", "");
                        named(pieces, k.reason_type, k.reason_ref);
                    }
                }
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
                name = history_.matter_site_name(d.owner_id);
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
    crosses_lines(great, "");
    for (std::size_t i = 1; i < matters->rows().size(); ++i) {
        const wi::MatterEntry& m = matters->rows()[i];
        const bool expanded = std::binary_search(matter_expanded_.begin(), matter_expanded_.end(), int64_t{m.id});
        godot::Dictionary head = line_of(
            {{"Lesser: " + m.title + " (" + history_.matter_kind_label(m.kind) + ")", "matter" + std::to_string(m.id)}},
            m.id, "lesser");
        head["expanded"] = expanded;
        out.push_back(head);
        if (expanded) {
            out.push_back(line_of({{"  " + std::string(wi::matter_state_text(m, history_.matter_subject_asleep(m))), ""}}, m.id,
                                  "state"));
            out.push_back(actors_line(m, "  "));
            out.push_back(uncommitted_line(m, "  "));
            sides_lines(m, "  ");
            out.push_back(places_line(m, "  "));
            crosses_lines(m, "  ");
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
        std::string text = HistoryState::matter_rank_text(matter) + ": " + word + " in " + m.title;
        // P6-09e 19: the actor's stance, side and want.
        for (const wi::MatterActor& a : m.actors) {
            if (role == 0 || a.type != type || a.ref != id || a.role != role) {
                continue;
            }
            if (a.stance != 0) {
                text += "; " + std::string(wi::matter_stance_word(a.stance)) + " " +
                        history_.matter_entity_name(a.toward_type, a.toward) +
                        (HistoryState::matter_opposed_ally(m, a) ? ", opposed in this matter" : "");
            }
            if (a.side != 0) {
                bool leads = false;
                for (const wi::MatterSide& s : m.sides) {
                    leads = leads || (s.seq == a.side && (s.lead == a.seq || std::find(s.co_leads.begin(), s.co_leads.end(),
                                                                                       a.seq) != s.co_leads.end()));
                }
                text += std::string(leads ? "; leads side " : "; side ") + std::to_string(a.side);
            } else if (a.type == 3 || a.type == 7) {
                text += "; uncommitted";
            }
            if (a.want != 0) {
                text += "; wants to " + history_.matter_phrase(m, a.want, a.want_type, a.want_ref, a.type, a.ref);
            }
            if (HistoryState::matter_advocate(m, a)) {
                text += "; advocate of ending " + std::to_string(a.ending);
            }
            break;
        }
        out.push_back(line_of({{text, ""}}, matter, "tail"));
    }
    // A settlement where a matter is heard of (MatterIndex::heard_in).
    if (type == BROWSER_SETTLEMENT) {
        for (const wi::MatterRumour& r : matters->heard_in(id)) {
            if (r.matter < 1 || static_cast<std::size_t>(r.matter) > matters->rows().size()) {
                continue;
            }
            const wi::MatterEntry& m = matters->rows()[static_cast<std::size_t>(r.matter - 1)];
            std::string of = HistoryState::matter_rumour_of(r);
            if (r.side >= 1 && static_cast<std::size_t>(r.side) <= m.sides.size()) {
                of += ": " + history_.matter_side_leads(m, m.sides[static_cast<std::size_t>(r.side - 1)]);
            }
            godot::Dictionary line = line_of({{"heard here: " + m.title + " (" + of + ")", ""}}, r.matter, "heard");
            line["seq"] = static_cast<int64_t>(r.seq);
            out.push_back(line);
        }
    }
    return out;
}

godot::Array ViewerModel::get_matter_rumours() const {
    godot::Array out;
    const wi::MatterIndex* matters = history_.loaded() ? history_.matter_index() : nullptr;
    const wi::MatterEntry* great = matters != nullptr ? matters->great() : nullptr;
    const wi::SiteIndex* sites = history_.site_index();
    if (great == nullptr || sites == nullptr || !matter_shown_ || !history_.markers_enabled() ||
        !history_.matter_hovers_shown()) {
        return out;
    }
    std::vector<int64_t> seen;
    for (const wi::MatterRumour& r : great->rumours) {
        if (std::find(seen.begin(), seen.end(), r.settlement) != seen.end()) {
            continue;
        }
        seen.push_back(r.settlement);
        const auto cell = sites->settlement_cell(r.settlement);
        if (!cell) {
            continue;
        }
        godot::Dictionary mark;
        mark["x"] = (*cell)[0];
        mark["y"] = (*cell)[1];
        mark["settlement"] = r.settlement;
        out.push_back(mark);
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
