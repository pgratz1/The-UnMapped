#include "viewer/viewer_check_matter.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <array>
#include <exception>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/rich_text_label.hpp>
#include <godot_cpp/classes/tab_bar.hpp>
#include <godot_cpp/classes/tab_container.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector2.hpp>

#include "viewer/browser_state.hpp"
#include "viewer/history_state.hpp"
#include "viewer/layer_map_view.hpp"
#include "viewer/viewer_model.hpp"
#include "viewer/viewer_screen.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/derive/matter.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/matter_index.hpp"
#include "worldgen/inspect/site_index.hpp"
#include "worldgen/inspect/structure_index.hpp"

namespace unmapped {

namespace {

namespace wi = worldgen::inspect;
namespace wh = worldgen::history;

godot::String to_godot(const std::string& text) {
    return godot::String::utf8(text.c_str());
}

std::string to_utf8(const godot::String& text) {
    const godot::CharString c = text.utf8();
    return std::string(c.get_data(), static_cast<std::size_t>(c.length()));
}

godot::String num(int64_t v) {
    return godot::String::num_int64(v);
}

bool ends_with(const std::string& text, const std::string& tail) {
    return text.size() >= tail.size() && text.compare(text.size() - tail.size(), tail.size(), tail) == 0;
}

int64_t marker_index(const godot::Array& markers, const char* type, int64_t id) {
    for (int64_t i = 0; i < markers.size(); ++i) {
        const godot::Dictionary m = markers[i];
        if (godot::String(m["type"]) == type && int64_t(m["id"]) == id) {
            return i;
        }
    }
    return -1;
}

void press_key(ViewerScreen& screen, godot::Key key) {
    for (const bool pressed : {true, false}) {
        godot::Ref<godot::InputEventKey> event;
        event.instantiate();
        event->set_keycode(key);
        event->set_physical_keycode(key);
        event->set_pressed(pressed);
        screen.get_viewport()->push_input(event);
    }
}

struct OwnWorld {
    std::optional<worldgen::db::WorldReader> reader;
    std::optional<wh::LoadedHistory> history;
    std::optional<wi::SiteIndex> sites;
    std::optional<wi::StructureIndex> structures;
    std::optional<wi::MatterIndex> matters;
    bool ran = true;
    std::string problem;
};

OwnWorld open_own(const godot::String& path) {
    OwnWorld own;
    try {
        auto reader = worldgen::db::WorldReader::open(to_utf8(path));
        if (!reader.ok()) {
            own.problem = "reader: " + reader.error().message;
            return own;
        }
        own.reader.emplace(std::move(reader).value());
        const std::vector<std::string> stages = own.reader->stages();
        if (std::find(stages.begin(), stages.end(), "matter") == stages.end()) {
            own.ran = false;
            return own;
        }
        auto history = wh::load_history(*own.reader);
        if (!history.ok()) {
            own.problem = "history: " + history.error().message;
            return own;
        }
        own.history.emplace(std::move(history).value());
        auto sites = wi::SiteIndex::load(*own.reader, &*own.history);
        if (!sites.ok()) {
            own.problem = "sites: " + sites.error().message;
            return own;
        }
        own.sites.emplace(std::move(sites).value());
        auto structures = wi::StructureIndex::load(*own.reader, &*own.history);
        if (!structures.ok()) {
            own.problem = "structures: " + structures.error().message;
            return own;
        }
        own.structures.emplace(std::move(structures).value());
        auto matters = wi::load_matter_index(*own.reader);
        if (!matters.ok()) {
            own.problem = "matters: " + matters.error().message;
            return own;
        }
        own.matters.emplace(std::move(matters).value());
    } catch (const std::exception& e) {
        own.problem = e.what();
    }
    return own;
}

std::string line_text(const godot::Dictionary& line) {
    return to_utf8(line.get("text", godot::String()));
}

std::string line_part(const godot::Dictionary& line) {
    return to_utf8(line.get("part", godot::String()));
}

std::vector<std::string> line_targets(const godot::Dictionary& line) {
    std::vector<std::string> out;
    const godot::Array links = line.get("links", godot::Array());
    for (int64_t i = 0; i < links.size(); ++i) {
        out.push_back(to_utf8(godot::Dictionary(links[i])["target"]));
    }
    return out;
}

std::string joined(const std::vector<std::string>& items) {
    std::string out;
    for (const std::string& s : items) {
        out += (out.empty() ? "" : " ") + s;
    }
    return out;
}

}  // namespace

void check_matter(ViewerScreen& screen, const ViewerCheckOptions& options, const CheckExpect& expect) {
    using wh::EntityType;
    godot::Ref<ViewerModel> model = screen.get_model();
    const bool asked = !options.expect_matters.empty() || !options.expect_lesser_matters.empty() ||
                       !options.expect_sides.empty() || options.expect_two_sided || options.expect_dark_side ||
                       options.expect_merged_side || options.expect_borrowed_voice || options.expect_advocate;
    const OwnWorld own = open_own(model->get_world_path());
    if (!own.problem.empty()) {
        expect(false, "GM-V0 the check reads the matters: " + to_godot(own.problem));
        return;
    }
    if (!own.ran) {
        expect(!asked, godot::String("GM-V0 the world did not run the matter stage") +
                           (asked ? " (--expect-matter)" : " (reported)"));
        return;
    }
    const HistoryState& hs = model->history_state();
    if (hs.matter_index() == nullptr) {
        expect(false, "GM-V0 the viewer reads the matters: " + to_godot(hs.matters_error_code()) + ": " +
                          to_godot(hs.matters_error_message()));
        return;
    }
    const wh::LoadedHistory& h = *own.history;
    const wh::HistoryView& v = h.view;
    const wi::SiteIndex& sites = *own.sites;
    const wi::MatterIndex& matters = *own.matters;
    const int64_t N = sites.map_size();
    const int64_t end = model->get_end_year();
    const auto cell_target = [N](int64_t x, int64_t y) { return "cell" + std::to_string(y * N + x); };
    const auto kind_key = [&matters](int kind) {
        for (const wi::MatterKindEntry& k : matters.kinds()) {
            if (k.id == kind) {
                return k.key;
            }
        }
        return std::string();
    };
    const auto kind_label = [&matters](int kind) {
        for (const wi::MatterKindEntry& k : matters.kinds()) {
            if (k.id == kind) {
                return k.label;
            }
        }
        return std::string();
    };

    // GM-V3 first: it needs nothing of the screen.
    {
        const wi::MatterEntry* great = matters.great();
        const std::string have = great != nullptr ? kind_key(great->kind) : std::string("none");
        std::string lesser;
        for (std::size_t i = 1; i < matters.rows().size(); ++i) {
            lesser += (lesser.empty() ? "" : ",") + kind_key(matters.rows()[i].kind);
        }
        for (const godot::String& key : options.expect_matters) {
            expect(to_utf8(key) == have, "GM-V3 --expect-matter " + key + ": the great matter is of kind '" + to_godot(have) + "'");
        }
        for (const godot::String& key : options.expect_lesser_matters) {
            bool found = false;
            for (std::size_t i = 1; i < matters.rows().size(); ++i) {
                found = found || kind_key(matters.rows()[i].kind) == to_utf8(key);
            }
            expect(found, "GM-V3 --expect-lesser-matter " + key + ": the lesser matters are '" + to_godot(lesser) + "'");
        }
        if (!asked) {
            expect(true, "GM-V3 (reported) the great matter is of kind '" + to_godot(have) + "', the lesser '" +
                             to_godot(lesser) + "'");
        }
    }
    const wi::MatterEntry* great = matters.great();
    if (great == nullptr) {
        const godot::Array lines = model->get_matter_lines();
        expect(lines.size() == 1 && line_part(lines[0]) == "none",
               "GM-V0 a world whose stage chose no matter: the block is one line 'No great matter in this world.'");
        return;
    }

    screen.choose_view(model->get_territory_view());
    model->set_year(end);
    model->clear_selection();

    // The owner of each great structure, from the check's own tables.
    struct Owner {
        int type = 0;
        int64_t id = 0, x = -1, y = -1;
    };
    const auto owner_of = [&](int64_t structure) {
        Owner o;
        const wi::StructureRow* x = own.structures->row(structure);
        if (x == nullptr) {
            return o;
        }
        o.type = x->owner_type;
        o.id = x->owner_id;
        if (o.type == 9) {
            if (const wi::SiteRow* s = sites.row(o.id)) {
                o.x = s->x;
                o.y = s->y;
            }
        } else if (o.type == 4) {
            if (const auto c = sites.settlement_cell(o.id)) {
                o.x = (*c)[0];
                o.y = (*c)[1];
            }
        }
        return o;
    };
    const auto history_site = [&h](int64_t id) {
        return std::any_of(h.tables.sites.begin(), h.tables.sites.end(), [id](const auto& r) { return r.id == id; });
    };
    const auto actor_target = [&](int type, int64_t id) -> std::string {
        switch (type) {
        case 1:
            return {};
        case 9: {
            if (history_site(id)) {
                return browser_target(BROWSER_SITE, id);
            }
            const wi::SiteRow* s = sites.row(id);
            return s != nullptr ? cell_target(s->x, s->y) : std::string();
        }
        default:
            return browser_target(type, id);
        }
    };
    // The name of the record for the types whose name is a column (2, 3, 7, 8).
    const auto record_name = [&](int type, int64_t id) -> std::string {
        if (type != 2 && type != 3 && type != 7 && type != 8) {
            return {};
        }
        const std::string* name = v.name(static_cast<EntityType>(type), id);
        return name != nullptr ? *name : std::string();
    };
    // An entity's expected link: its entry; a site of history its place, a
    // derived site its cell; a great structure its owner's cell; none for a
    // race, a lesser item, a copy, a chronicle or an event.
    const auto target_of = [&](int type, int64_t id) -> std::string {
        if (type == 9 || (type >= 2 && type <= 8) || type == 10) {
            return actor_target(type, id);
        }
        if (type == 24) {
            const Owner o = owner_of(id);
            return o.x >= 0 ? cell_target(o.x, o.y) : std::string();
        }
        return {};
    };
    struct Want {
        std::string part, text;
        std::vector<std::string> targets;
    };
    const auto add_name = [&](Want& want, int type, int64_t id) {
        want.text += hs.matter_entity_name(type, id);
        const std::string target = target_of(type, id);
        if (!target.empty()) {
            want.targets.push_back(target);
        }
    };
    const std::function<std::string(int, std::int64_t)> namer = [&hs](int type, std::int64_t id) {
        return hs.matter_entity_name(type, id);
    };
    const auto asleep = [&h](const wi::MatterEntry& m) {
        if (m.subject_type != 8) {
            return false;
        }
        return std::any_of(h.tables.monsters.begin(), h.tables.monsters.end(),
                           [&m](const auto& mo) { return mo.id == m.subject && mo.status == 2; });
    };
    // 10.3 over the stored rows: an actor of no side that favours an ending no side leads.
    const auto advocate = [](const wi::MatterEntry& m, const wi::MatterActor& a) {
        return a.side == 0 && a.ending >= 1 && static_cast<std::size_t>(a.ending) <= m.endings.size() &&
               m.endings[static_cast<std::size_t>(a.ending - 1)].side == 0;
    };
    // The side of a place: its court's, else that of the actor it is a place of.
    const auto place_side = [](const wi::MatterEntry& m, const wi::MatterPlace& p) {
        for (const wi::MatterSide& s : m.sides) {
            if (s.place == p.seq) {
                return s.seq;
            }
        }
        for (const wi::MatterActor& a : m.actors) {
            if (p.ref_type != 0 && a.type == p.ref_type && a.ref == p.ref_id && a.side != 0) {
                return a.side;
            }
        }
        return 0;
    };
    const auto leads_text = [&](const wi::MatterEntry& m, const wi::MatterSide& s) {
        const wi::MatterActor& lead = m.actors[static_cast<std::size_t>(s.lead - 1)];
        std::string text = hs.matter_entity_name(lead.type, lead.ref);
        for (std::size_t i = 0; i < s.co_leads.size(); ++i) {
            const wi::MatterActor& co = m.actors[static_cast<std::size_t>(s.co_leads[i] - 1)];
            text += (i == 0 ? " with " : ", ") + hs.matter_entity_name(co.type, co.ref);
        }
        return text;
    };
    const auto rumour_of = [](const wi::MatterRumour& r) {
        return r.side == 0 ? std::string("of the matter") : "side " + std::to_string(r.side);
    };
    // The tail of an actor's stance (", opposed in this matter" by L-E9, through the viewer's own test of 9.4).
    const auto stance_text = [&](const wi::MatterEntry& m, const wi::MatterActor& a) {
        return std::string(wi::matter_stance_word(a.stance)) + " " + hs.matter_entity_name(a.toward_type, a.toward) +
               (HistoryState::matter_opposed_ally(m, a) ? ", opposed in this matter" : "");
    };
    std::string record_wrong;
    // The expected lines of a matter's block after its title or head line.
    const auto block_of = [&](const wi::MatterEntry& m, const std::string& in, std::vector<Want>& out) {
        const bool top = m.id == 1;
        out.push_back({"state", top ? kind_label(m.kind) + "; " + std::string(wi::matter_state_text(m, asleep(m)))
                                    : in + std::string(wi::matter_state_text(m, asleep(m))),
                       {}});
        {
            Want w{"actors", in + "actors: ", {}};
            for (std::size_t i = 0; i < m.actors.size(); ++i) {
                const wi::MatterActor& a = m.actors[i];
                const std::string record = record_name(a.type, a.ref);
                if (record_wrong.empty() && !record.empty() && hs.matter_entity_name(a.type, a.ref) != record) {
                    record_wrong = "actor " + std::to_string(a.seq) + " of matter " + std::to_string(m.id) + " is named '" +
                                   hs.matter_entity_name(a.type, a.ref) + "', the record says '" + record + "'";
                }
                w.text += i == 0 ? "" : ", ";
                add_name(w, a.type, a.ref);
                w.text += " (" + std::string(wi::matter_actor_word(a.role));
                if (a.stance != 0) {
                    w.text += ", " + std::string(wi::matter_stance_word(a.stance)) + " ";
                    add_name(w, a.toward_type, a.toward);
                    w.text += HistoryState::matter_opposed_ally(m, a) ? ", opposed in this matter" : "";
                }
                w.text += (a.side != 0 ? "; side " + std::to_string(a.side) : std::string()) + ")";
            }
            w.text += m.actors.empty() ? "none" : "";
            out.push_back(w);
        }
        {
            Want w{"uncommitted", in + "uncommitted: ", {}};
            bool first = true;
            for (const wi::MatterActor& a : m.actors) {
                if (a.side != 0 || (!advocate(m, a) && a.type != 3 && a.type != 7)) {
                    continue;
                }
                w.text += first ? "" : ", ";
                first = false;
                add_name(w, a.type, a.ref);
                if (a.want != 0) {
                    w.text += " (" + (advocate(m, a) ? "advocate of ending " + std::to_string(a.ending) + ", " : std::string()) +
                              "wants to " + wi::matter_object_phrase(m, a.want, a.want_type, a.want_ref, a.type, a.ref, namer) +
                              ")";
                }
            }
            w.text += first ? "none" : "";
            out.push_back(w);
        }
        out.push_back({"sides_head", in + "sides:" + (m.sides.empty() ? " none" : wi::two_sided(m) ? " (two-sided)" : ""), {}});
        for (const wi::MatterSide& s : m.sides) {
            const wi::MatterActor& lead = m.actors[static_cast<std::size_t>(s.lead - 1)];
            Want w{"side", in + "  " + std::to_string(s.seq) + ". ", {}};
            add_name(w, lead.type, lead.ref);
            for (std::size_t i = 0; i < s.co_leads.size(); ++i) {
                const wi::MatterActor& co = m.actors[static_cast<std::size_t>(s.co_leads[i] - 1)];
                w.text += i == 0 ? " with " : ", ";
                add_name(w, co.type, co.ref);
            }
            w.text += " \xE2\x80\x94 wants to " +
                      wi::matter_object_phrase(m, s.want, s.want_type, s.want_ref, lead.type, lead.ref, namer) + "; voice: ";
            if (s.voice != 0) {
                add_name(w, 6, m.actors[static_cast<std::size_t>(s.voice - 1)].ref);
            } else {
                w.text += "none";
            }
            if (s.open_type == 0) {
                w.text += "; cannot be joined";
            } else {
                w.text += s.open_type == 6 ? "; opens by winning over " : "; opens by standing with ";
                add_name(w, s.open_type, s.open_ref);
                w.text += " (" + std::string(wi::matter_service_word(s.service)) +
                          (s.service_ref != 0    ? ": " + hs.matter_entity_name(s.service_type, s.service_ref)
                           : s.service_hook != 0 ? ": " + hs.matter_hook_title(s.service_hook)
                                                 : std::string()) +
                          ")";
            }
            w.text += "; court: ";
            if (s.place != 0) {
                const wi::MatterPlace& c = m.places[static_cast<std::size_t>(s.place - 1)];
                w.text += hs.matter_place_name(c);
                w.targets.push_back(cell_target(c.x, c.y));
            } else {
                w.text += "none";
            }
            w.text += wi::dark_side(m) == &s ? "; the dark party" : "";
            out.push_back(w);
        }
        out.push_back({"heard_head", in + "heard in:" + (m.rumours.empty() ? " none" : ""), {}});
        for (const wi::MatterRumour& r : m.rumours) {
            Want w{"heard", in + "  ", {}};
            add_name(w, 4, r.settlement);
            w.text += " \xE2\x80\x94 " + rumour_of(r) + ", " + std::string(wi::matter_rumour_word(r.source)) + "; points at ";
            const std::pair<int, std::int64_t> shown = wi::matter_object_entity(m, r.point_type, r.point_ref);
            add_name(w, shown.first, shown.second);
            out.push_back(w);
        }
        out.push_back({"endings_head", in + "endings:" + (m.endings.empty() ? " none" : ""), {}});
        for (const wi::MatterEnding& e : m.endings) {
            Want w{"ending", in + "  " + std::to_string(e.seq) + ". " +
                                 wi::matter_object_phrase(m, e.outcome, e.object_type, e.object, e.gainer_type, e.gainer, namer,
                                                          true),
                   {}};
            if (e.gainer != 0) {
                w.text += "; to ";
                add_name(w, e.gainer_type, e.gainer);
            }
            if (e.loser != 0) {
                w.text += "; ";
                add_name(w, e.loser_type, e.loser);
                w.text += " loses";
            }
            w.text += std::string(wi::matter_seal_text(e.seal, e.object_type)) + "; favoured by ";
            bool first = true;
            for (const wi::MatterActor& a : m.actors) {
                if (a.ending == e.seq) {
                    w.text += first ? "" : ", ";
                    first = false;
                    add_name(w, a.type, a.ref);
                    w.text += advocate(m, a) ? " (advocate)" : "";
                }
            }
            w.text += first ? "no one" : "";
            out.push_back(w);
        }
        {
            Want w{"places", in + "places: ", {}};
            for (std::size_t i = 0; i < m.places.size(); ++i) {
                const wi::MatterPlace& p = m.places[i];
                const int side = place_side(m, p);
                w.text += (i == 0 ? "" : ", ") + hs.matter_place_name(p) + " (" + std::string(wi::matter_place_word(p.role)) +
                          (side != 0 ? ", side " + std::to_string(side) : std::string()) + ")";
                w.targets.push_back(cell_target(p.x, p.y));
            }
            out.push_back(w);
        }
        if (top) {
            Want w{"keys", "keys: ", {}};
            for (std::size_t i = 0; i < m.keys.size(); ++i) {
                const wi::MatterKey& k = m.keys[i];
                if (k.place < 1 || static_cast<std::size_t>(k.place) > m.places.size()) {
                    record_wrong = record_wrong.empty() ? "key " + std::to_string(k.seq) + " has no place" : record_wrong;
                    continue;
                }
                const wi::MatterPlace& p = m.places[static_cast<std::size_t>(k.place - 1)];
                const std::string name = hs.matter_key_name(k);
                if (k.type == 10) {
                    const std::string* record = v.name(EntityType::artifact, k.ref);
                    if (record_wrong.empty() && record != nullptr && name != *record) {
                        record_wrong = "key " + std::to_string(k.seq) + " is named '" + name + "', the record says '" + *record + "'";
                    }
                }
                w.text += (i == 0 ? "" : ", ") + name + " at " + hs.matter_place_name(p);
                w.targets.push_back(k.type == 10 ? browser_target(BROWSER_ARTIFACT, k.ref) : cell_target(p.x, p.y));
                w.targets.push_back(cell_target(p.x, p.y));
                // W4: the reason after the holder; "held by" of the same holder is not repeated.
                const bool held = k.reason == worldgen::derive::MATTER_REASON_HELD_BY && k.holder_civ != 0;
                const bool reason = k.reason != 0 && !(held && k.reason_type == 3 && k.reason_ref == k.holder_civ);
                if (k.holder_civ != 0 || reason) {
                    w.text += " (";
                    if (k.holder_civ != 0) {
                        const std::string* realm = v.name(EntityType::civilization, k.holder_civ);
                        w.text += "held by " + (realm != nullptr ? *realm : std::string("?"));
                        w.targets.push_back(browser_target(BROWSER_CIVILIZATION, k.holder_civ));
                    }
                    if (reason) {
                        w.text += std::string(k.holder_civ != 0 ? "; " : "") +
                                  (held ? std::string("in the keeping of") : std::string(wi::matter_reason_word(k.reason)));
                        if (k.reason_ref != 0) {
                            w.text += " ";
                            add_name(w, k.reason_type, k.reason_ref);
                        }
                    }
                    w.text += ")";
                }
            }
            w.text += m.keys.empty() ? "none" : "";
            out.push_back(w);
            Want d{"dungeons", "great dungeons: ", {}};
            bool first = true;
            for (const wi::MatterDungeon& g : matters.dungeons()) {
                const Owner o = owner_of(g.structure);
                if (o.x < 0 || (o.type != 9 && o.type != 4)) {
                    record_wrong = record_wrong.empty()
                                       ? "great structure x" + std::to_string(g.structure) + " has no owner site or settlement"
                                       : record_wrong;
                    continue;
                }
                const std::string tie(wi::matter_tie_word(g.tie));
                d.text += (first ? "" : ", ") + (o.type == 9 ? hs.matter_site_name(o.id) : hs.hook_entity_name(o.type, o.id)) +
                          (g.matter == 0   ? std::string(" (free)")
                           : g.matter == 1 ? " (" + tie + ")"
                                           : " (lesser " + std::to_string(g.matter) + ": " + tie + ")");
                first = false;
                d.targets.push_back(cell_target(o.x, o.y));
            }
            d.text += first ? "none" : "";
            out.push_back(d);
        }
        const std::vector<wi::MatterLink> links = matters.links_of(m.id);
        out.push_back({"crosses_head", in + "crosses:" + (links.empty() ? " none" : ""), {}});
        for (std::size_t i = 0; i < links.size();) {
            const int other = links[i].a == m.id ? links[i].b : links[i].a;
            Want w{"cross", in + "  ", {}};
            if (other >= 2) {
                w.text += matters.rows()[static_cast<std::size_t>(other - 1)].title;
                w.targets.push_back("matter" + std::to_string(other));
            } else {
                w.text += "the great matter";
            }
            w.text += ": ";
            int tie = 0;
            for (bool first = true; i < links.size() && (links[i].a == m.id ? links[i].b : links[i].a) == other; ++i) {
                const wi::MatterLink& k = links[i];
                w.text += first ? "" : k.tie == tie ? ", " : "; ";
                w.text += k.tie != tie ? std::string(wi::matter_link_word(k.tie)) + " " : std::string();
                if (k.tie == worldgen::derive::MATTER_LINK_HOOK) {
                    w.text += hs.matter_hook_title(k.ref);
                } else {
                    add_name(w, k.type, k.ref);
                }
                tie = k.tie;
                first = false;
            }
            out.push_back(w);
        }
    };
    // The whole expected block; every lesser matter expanded or folded.
    const auto block_want = [&](bool expanded) {
        std::vector<Want> out;
        out.push_back({"title", "The great matter: " + great->title, {}});
        block_of(*great, "", out);
        for (std::size_t i = 1; i < matters.rows().size(); ++i) {
            const wi::MatterEntry& m = matters.rows()[i];
            out.push_back({"lesser", "Lesser: " + m.title + " (" + kind_label(m.kind) + ")", {"matter" + std::to_string(m.id)}});
            if (expanded) {
                block_of(m, "  ", out);
            }
        }
        return out;
    };
    // The check a part's line belongs to: 0 GM-V0, 4 GM-V4, 5 GM-V5, 7 GM-V7, 8 GM-V8.
    const auto group_of = [](const std::string& part) {
        return part == "side" || part == "sides_head"         ? 4
               : part == "ending" || part == "endings_head"   ? 5
               : part == "heard" || part == "heard_head"      ? 7
               : part == "cross" || part == "crosses_head"    ? 8
                                                              : 0;
    };
    std::array<std::string, 9> block_wrong;  // by group
    int64_t links_checked = 0;
    // Compares the model's block with the expected one, line by line.
    const auto compare_block = [&](const godot::Array& lines, const std::vector<Want>& want) {
        if (lines.size() != static_cast<int64_t>(want.size())) {
            if (block_wrong[0].empty()) {
                block_wrong[0] = "the block has " + std::to_string(lines.size()) + " lines, expected " + std::to_string(want.size());
                for (std::size_t i = 0; i < want.size() && static_cast<int64_t>(i) < lines.size(); ++i) {
                    if (line_text(lines[static_cast<int64_t>(i)]) != want[i].text) {
                        block_wrong[0] += "; line " + std::to_string(i) + " reads '" + line_text(lines[static_cast<int64_t>(i)]) +
                                          "', expected '" + want[i].text + "'";
                        break;
                    }
                }
            }
            return;
        }
        for (std::size_t i = 0; i < want.size(); ++i) {
            const godot::Dictionary line = lines[static_cast<int64_t>(i)];
            std::string& wrong = block_wrong[static_cast<std::size_t>(group_of(want[i].part))];
            links_checked += static_cast<int64_t>(want[i].targets.size());
            if (!wrong.empty()) {
                continue;
            }
            if (line_part(line) != want[i].part) {
                wrong = "a line of part '" + line_part(line) + "' where '" + want[i].part + "' was expected";
            } else if (line_text(line) != want[i].text) {
                wrong = want[i].part + " line '" + line_text(line) + "', expected '" + want[i].text + "'";
            } else if (line_targets(line) != want[i].targets) {
                wrong = want[i].part + " links '" + joined(line_targets(line)) + "', expected '" + joined(want[i].targets) + "'";
            } else {
                for (const std::string& t : want[i].targets) {
                    if (wrong.empty() && !model->can_follow_link(to_godot(t))) {
                        wrong = want[i].part + " link '" + t + "' cannot be followed";
                    }
                }
            }
        }
    };

    // GM-V0, GM-V4, GM-V5: the block.
    {
        screen.entity_tabs()->set_current_tab(0);
        press_key(screen, godot::KEY_H);
        const bool tab_ok = screen.right_pane()->get_current_tab() == 0 && screen.entity_tabs()->get_current_tab() == 5 &&
                            screen.hook_list()->is_visible();
        const std::size_t lesser = matters.rows().size() - 1;
        const std::vector<Want> folded = block_want(false);
        const godot::Array lines = model->get_matter_lines();
        compare_block(lines, folded);
        std::string& wrong = block_wrong[0];
        if (wrong.empty()) {
            wrong = record_wrong;
        }
        {
            // The heart's name from the record: its site's, else its settlement's.
            const wi::MatterPlace& heart = great->places.front();
            const wi::SiteRow* s = heart.site != 0 ? sites.row(heart.site) : nullptr;
            const std::string* u = heart.site == 0 && heart.settlement != 0 ? v.name(EntityType::settlement, heart.settlement) : nullptr;
            const std::string record = s != nullptr ? s->name : u != nullptr ? *u : std::string();
            std::string places;
            for (const Want& w : folded) {
                places = places.empty() && w.part == "places" ? w.text : places;
            }
            if (wrong.empty() && !record.empty() && places.rfind("places: " + record + " (heart", 0) != 0) {
                wrong = "the heart is not named '" + record + "' first in '" + places + "'";
            }
        }
        int64_t free_dungeons = 0;
        for (const wi::MatterDungeon& d : matters.dungeons()) {
            free_dungeons += d.matter == 0 ? 1 : 0;
        }
        // %HookList shows the lines in order, above the hooks.
        const auto shown_problem = [&](const godot::Array& block) -> std::string {
            const std::string parsed = to_utf8(screen.hook_list()->get_parsed_text());
            const std::size_t hooks_at = parsed.find(" at the end of history (");
            std::size_t at = 0;
            for (int64_t i = 0; i < block.size(); ++i) {
                const std::string text = line_text(block[i]);
                const std::size_t found = parsed.find(text, at);
                if (found == std::string::npos || (hooks_at != std::string::npos && found > hooks_at)) {
                    return "%HookList lacks '" + text + "' above the hooks";
                }
                at = found + text.size();
            }
            return {};
        };
        if (wrong.empty()) {
            wrong = shown_problem(lines);
        }
        // Every lesser matter: its link shows its block (state, actors, sides,
        // rumours, endings, places, crosses) and folds it again.
        if (wrong.empty() && lesser > 0) {
            for (std::size_t i = 1; i < matters.rows().size(); ++i) {
                screen.hook_list()->emit_signal("meta_clicked", to_godot("matter" + std::to_string(matters.rows()[i].id)));
            }
            const godot::Array open = model->get_matter_lines();
            compare_block(open, block_want(true));
            if (wrong.empty()) {
                wrong = shown_problem(open);
            }
            for (std::size_t i = 1; i < matters.rows().size(); ++i) {
                screen.hook_list()->emit_signal("meta_clicked", to_godot("matter" + std::to_string(matters.rows()[i].id)));
            }
            if (wrong.empty() && model->get_matter_lines().size() != static_cast<int64_t>(folded.size())) {
                wrong = "following the lesser matters' links again does not fold their blocks";
            }
            if (wrong.empty() && screen.entity_tabs()->get_current_tab() != 5) {
                wrong = "a lesser matter's link leaves the Hooks tab";
            }
        }
        // The hook lines' tags.
        int64_t tagged = 0;
        {
            const godot::Array hook_lines = model->get_hook_lines();
            for (int64_t i = 0; i < hook_lines.size() && wrong.empty(); ++i) {
                const godot::Dictionary line = hook_lines[i];
                if (!line.has("hook")) {
                    continue;
                }
                const int64_t hook = line["hook"];
                std::string tags;
                for (const wi::MatterEntry& m : matters.rows()) {
                    for (const auto& [id, tie] : m.hooks) {
                        if (id == hook) {
                            tags += m.id == 1 ? std::string(" [great matter]") : " [lesser " + std::to_string(m.id) + "]";
                        }
                    }
                }
                const std::string text = line_text(line);
                const std::size_t first_tag = std::min(text.find(" [great matter]"), text.find(" [lesser "));
                const std::string got = first_tag == std::string::npos ? std::string() : text.substr(first_tag);
                tagged += tags.empty() ? 0 : 1;
                if (got != tags || !ends_with(text, tags)) {
                    wrong = "hook " + std::to_string(hook) + " reads '" + text + "', expected the tags '" + tags + "'";
                }
            }
        }
        expect(tab_ok && wrong.empty(),
               "GM-V0 the Hooks tab starts with '" + to_godot(great->title) + "' (" + to_godot(kind_label(great->kind)) + "; " +
                   to_godot(std::string(wi::matter_state_text(*great, asleep(*great)))) + "): " +
                   num(static_cast<int64_t>(great->actors.size())) + " actors, " +
                   num(static_cast<int64_t>(great->places.size())) + " places, " +
                   num(static_cast<int64_t>(great->keys.size())) + " keys, " +
                   num(static_cast<int64_t>(matters.dungeons().size())) + " great dungeons (" + num(free_dungeons) +
                   " free), " + num(static_cast<int64_t>(lesser)) + " lesser matters each shown and folded, " +
                   num(links_checked) + " links checked, " + num(tagged) + " hook lines tagged" +
                   (tab_ok ? godot::String() : ": the tab is not in front") +
                   (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        // GM-V4: the sides (the lines were compared above, with those of the lesser matters).
        {
            std::string w4 = block_wrong[4];
            int64_t side_lines = 0, voices = 0, joinable = 0, all_sides = 0;
            for (int64_t i = 0; i < lines.size(); ++i) {
                side_lines += line_part(lines[i]) == "side" ? 1 : 0;
            }
            std::string words;
            for (const wi::MatterSide& s : great->sides) {
                voices += s.voice != 0 ? 1 : 0;
                joinable += s.open_type != 0 ? 1 : 0;
                words += (words.empty() ? "" : ", ") + wi::matter_want_text(*great, s.want);
                const wi::MatterActor& lead = great->actors[static_cast<std::size_t>(s.lead - 1)];
                const std::string record = record_name(lead.type, lead.ref);
                if (w4.empty() && !record.empty() && leads_text(*great, s).rfind(record, 0) != 0) {
                    w4 = "side " + std::to_string(s.seq) + " is led by '" + leads_text(*great, s) + "', the record says '" + record + "'";
                }
                if (w4.empty() && s.voice != 0 &&
                    !model->can_follow_link(to_godot(browser_target(6, great->actors[static_cast<std::size_t>(s.voice - 1)].ref)))) {
                    w4 = "the voice of side " + std::to_string(s.seq) + " has no entry";
                }
            }
            for (const wi::MatterEntry& m : matters.rows()) {
                all_sides += static_cast<int64_t>(m.sides.size());
            }
            if (w4.empty() && side_lines != static_cast<int64_t>(great->sides.size())) {
                w4 = std::to_string(side_lines) + " side lines for " + std::to_string(great->sides.size()) + " stored sides";
            }
            expect(w4.empty(), "GM-V4 the block lists the " + num(static_cast<int64_t>(great->sides.size())) +
                                   " stored sides of the great matter (wants: " + to_godot(words) + "; " + num(voices) +
                                   " voices, " + num(joinable) + " that can be joined), " + num(all_sides) +
                                   " sides over all matters" + (w4.empty() ? godot::String() : ": " + to_godot(w4)));
        }
        // GM-V5: the endings with every favouring actor.
        {
            std::string w5 = block_wrong[5];
            int64_t ending_lines = 0, favoured = 0, unfavoured = 0, advocates = 0;
            for (int64_t i = 0; i < lines.size(); ++i) {
                ending_lines += line_part(lines[i]) == "ending" ? 1 : 0;
            }
            for (const wi::MatterEnding& e : great->endings) {
                int64_t count = 0;
                for (const wi::MatterActor& a : great->actors) {
                    count += a.ending == e.seq ? 1 : 0;
                    advocates += a.ending == e.seq && advocate(*great, a) ? 1 : 0;
                }
                favoured += count;
                unfavoured += count == 0 ? 1 : 0;
            }
            if (w5.empty() && ending_lines != static_cast<int64_t>(great->endings.size())) {
                w5 = std::to_string(ending_lines) + " ending lines for " + std::to_string(great->endings.size()) + " stored endings";
            }
            expect(w5.empty(), "GM-V5 the block lists the " + num(static_cast<int64_t>(great->endings.size())) +
                                   " stored endings of the great matter with " + num(favoured) + " favouring actors (" +
                                   num(advocates) + " advocates, " + num(unfavoured) + " endings favoured by no one)" +
                                   (w5.empty() ? godot::String() : ": " + to_godot(w5)));
        }
        model->clear_selection();
        screen.entity_tabs()->set_current_tab(0);
    }

    // The hovers that can stand for a site or a settlement at the year shown:
    // its own glyph, its tomb ground's, its settlement's, then its cell's.
    const auto site_hovers = [&](int64_t site) {
        std::vector<std::string> out;
        const godot::Array markers = model->get_markers();
        const wi::SiteRow* r = sites.row(site);
        for (const char* type : {"site", "derived"}) {
            const int64_t index = marker_index(markers, type, site);
            if (index >= 0) {
                out.push_back(to_utf8(model->describe_marker(index)));
            }
        }
        if (r != nullptr && r->kind == 13) {
            for (const int64_t t : sites.tombs_at(static_cast<std::int32_t>(r->y * N + r->x), model->get_year())) {
                const int64_t index = marker_index(markers, "derived", t);
                if (index >= 0) {
                    out.push_back(to_utf8(model->describe_marker(index)));
                }
            }
        }
        if (r != nullptr && r->settlement != 0) {
            for (const char* type : {"standing", "ruin", "faded"}) {
                const int64_t index = marker_index(markers, type, r->settlement);
                if (index >= 0) {
                    out.push_back(to_utf8(model->describe_marker(index)));
                }
            }
        }
        if (r != nullptr) {
            out.push_back(to_utf8(model->describe_cell(r->x, r->y)));
        }
        return out;
    };
    const auto settlement_hovers = [&](int64_t settlement) {
        std::vector<std::string> out;
        const godot::Array markers = model->get_markers();
        for (const char* type : {"standing", "ruin", "faded"}) {
            const int64_t index = marker_index(markers, type, settlement);
            if (index >= 0) {
                out.push_back(to_utf8(model->describe_marker(index)));
            }
        }
        if (const auto c = sites.settlement_cell(settlement)) {  // a ruin whose glyph the Faded box hides
            out.push_back(to_utf8(model->describe_cell((*c)[0], (*c)[1])));
        }
        return out;
    };
    const auto holding = [](const std::vector<std::string>& texts, const std::string& needle) -> std::string {
        for (const std::string& t : texts) {
            if (t.find(needle) != std::string::npos) {
                return t;
            }
        }
        return {};
    };

    // GM-V1: the heart's hover and the map's rings.
    {
        const wi::MatterPlace& heart = great->places.front();
        const auto heart_hovers = [&]() {
            return heart.site != 0         ? site_hovers(heart.site)
                   : heart.settlement != 0 ? settlement_hovers(heart.settlement)
                                           : std::vector<std::string>{to_utf8(model->describe_cell(heart.x, heart.y))};
        };
        const std::string needle = "; great matter: heart";
        model->set_year(end);
        const std::vector<std::string> at_end = heart_hovers();
        const std::string text = holding(at_end, needle);
        model->set_year(end - 1);
        const std::string earlier = holding(heart_hovers(), needle);
        model->set_year(end);
        std::string wrong;
        if (text.empty()) {
            wrong = "no hover of the heart holds '" + needle + "' (" + std::to_string(at_end.size()) + " hovers" +
                    (at_end.empty() ? std::string() : ", the first '" + at_end.front() + "'") + ")";
        } else if (!earlier.empty()) {
            wrong = "in " + std::to_string(end - 1) + " a hover names the matter: '" + earlier + "'";
        }
        LayerMapView* view = screen.map_view();
        const bool off_first = !screen.mark_matter()->is_pressed() && view->matter_ring_draw_items().empty();
        if (wrong.empty() && !off_first) {
            wrong = "the Great matter box is on at the start";
        }
        press_key(screen, godot::KEY_G);
        const std::vector<LayerMapView::MatterRingDrawItem> rings = view->matter_ring_draw_items();
        if (wrong.empty() && (!screen.mark_matter()->is_pressed() || rings.size() != great->places.size())) {
            wrong = "after key G the box is " + std::string(screen.mark_matter()->is_pressed() ? "on" : "off") + " with " +
                    std::to_string(rings.size()) + " rings for " + std::to_string(great->places.size()) + " places";
        }
        if (wrong.empty()) {
            const LayerMapView::MatterRingDrawItem& ring = rings.back();
            const godot::Vector2 c = view->cell_centre_position(heart.x, heart.y);
            const godot::Vector2 mid = ring.rect.position + ring.rect.size * 0.5F;
            if (ring.x != heart.x || ring.y != heart.y || ring.radius != 2 || std::abs(mid.x - c.x) > 1.0F ||
                std::abs(mid.y - c.y) > 1.0F || ring.rect.size.x < 4.0F * LayerMapView::MATTER_RING_MIN_PX - 0.01F ||
                ring.width < 2.0F) {
                wrong = "the heart's ring is at (" + std::to_string(ring.x) + ", " + std::to_string(ring.y) + ") radius " +
                        std::to_string(ring.radius) + ", drawn round (" + std::to_string(mid.x) + ", " +
                        std::to_string(mid.y) + ") for the cell's (" + std::to_string(c.x) + ", " + std::to_string(c.y) + ")";
            }
            for (std::size_t i = 0; i + 1 < rings.size() && wrong.empty(); ++i) {
                if (rings[i].radius != 1) {
                    wrong = "ring " + std::to_string(i) + " has radius " + std::to_string(rings[i].radius);
                }
            }
        }
        model->set_year(end - 1);
        if (wrong.empty() && !view->matter_ring_draw_items().empty()) {
            wrong = "rings are drawn in " + std::to_string(end - 1);
        }
        model->set_year(end);
        if (wrong.empty() && view->matter_ring_draw_items().size() != great->places.size()) {
            wrong = "the rings do not come back at E";
        }
        press_key(screen, godot::KEY_G);
        if (wrong.empty() && (screen.mark_matter()->is_pressed() || !view->matter_ring_draw_items().empty())) {
            wrong = "key G does not turn the box off again";
        }
        if (screen.mark_matter()->is_pressed()) {
            screen.mark_matter()->set_pressed(false);
        }
        expect(wrong.empty(), "GM-V1 the heart (form " + num(heart.form) + ", si" + num(heart.site) + ", s" +
                                  num(heart.settlement) + ") at (" + num(heart.x) + ", " + num(heart.y) + "): '" +
                                  to_godot(text) + "'; key G draws " + num(static_cast<int64_t>(rings.size())) +
                                  " rings, the heart's of radius 2, none in " + num(end - 1) +
                                  (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    }

    // GM-V2: every great dungeon's hover.
    {
        model->set_year(end);
        std::string wrong;
        std::string seen;
        for (const wi::MatterDungeon& d : matters.dungeons()) {
            const Owner o = owner_of(d.structure);
            const std::string needle = "; great dungeon: " + std::string(wi::matter_tie_word(d.tie));
            const std::vector<std::string> hovers = o.type == 9   ? site_hovers(o.id)
                                                    : o.type == 4 ? settlement_hovers(o.id)
                                                                  : std::vector<std::string>();
            seen += " x" + std::to_string(d.structure) + ":" + std::string(wi::matter_tie_word(d.tie));
            if (wrong.empty() && holding(hovers, needle).empty()) {
                wrong = "x" + std::to_string(d.structure) + " (owner type " + std::to_string(o.type) + ", id " +
                        std::to_string(o.id) + "): no hover holds '" + needle + "' (" + std::to_string(hovers.size()) +
                        " hovers" + (hovers.empty() ? std::string() : ", the first '" + hovers.front() + "'") + ")";
            }
        }
        expect(wrong.empty(), "GM-V2 " + num(static_cast<int64_t>(matters.dungeons().size())) +
                                  " great dungeons, each hover with its tie word:" + to_godot(seen) +
                                  (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    }

    // GM-V6: what the world was picked for.
    {
        const wi::MatterSide* dark = wi::dark_side(*great);
        bool merged = false, borrowed = false, has_advocate = false;
        for (const wi::MatterSide& s : great->sides) {
            merged = merged || !s.co_leads.empty();
            // 11.1.1: a side led by an order or a cult whose voice is the ruler of a realm at E.
            if (s.open_type == 7 && s.voice != 0) {
                const int64_t figure = great->actors[static_cast<std::size_t>(s.voice - 1)].ref;
                for (const auto& c : h.tables.civilizations) {
                    try {
                        borrowed = borrowed || h.timeline.ruler_at(c.id, end) == figure;
                    } catch (const std::exception&) {
                    }
                }
            }
        }
        for (const wi::MatterActor& a : great->actors) {
            has_advocate = has_advocate || advocate(*great, a);
        }
        const int64_t count = static_cast<int64_t>(great->sides.size());
        for (const int64_t n : options.expect_sides) {
            expect(n <= count, "GM-V6 --expect-sides " + num(n) + ": the great matter has " + num(count) + " sides");
        }
        const auto flag = [&](bool asked_for, bool have, const char* option, const char* what) {
            if (asked_for) {
                expect(have, godot::String("GM-V6 ") + option + (have ? ": the great matter has " : ": the great matter lacks ") + what);
            }
        };
        flag(options.expect_two_sided, wi::two_sided(*great), "--expect-two-sided", "two opposed sides that can be joined");
        flag(options.expect_dark_side, dark != nullptr, "--expect-dark-side", "a dark party");
        flag(options.expect_merged_side, merged, "--expect-merged-side", "a side with co-leads");
        flag(options.expect_borrowed_voice, borrowed, "--expect-borrowed-voice", "a side of an order or cult voiced by a ruler");
        flag(options.expect_advocate, has_advocate, "--expect-advocate", "an advocate");
        expect(true, "GM-V6 (reported) the great matter: " + num(count) + " sides" +
                         (wi::two_sided(*great) ? ", two-sided" : ", not two-sided") + (dark != nullptr ? ", a dark party" : "") +
                         (merged ? ", a merged side" : "") + (borrowed ? ", a borrowed voice" : "") +
                         (has_advocate ? ", an advocate" : ""));
    }

    // GM-V7: where the matters are heard of: the lines, the settlements'
    // entries and hovers, and the map's circles.
    {
        model->set_year(end);
        std::string wrong = block_wrong[7];
        int64_t rows = 0, towns = 0;
        std::vector<int64_t> seen;
        for (const wi::MatterEntry& m : matters.rows()) {
            for (const wi::MatterRumour& r : m.rumours) {
                rows += m.id == 1 ? 1 : 0;
                if (std::find(seen.begin(), seen.end(), r.settlement) != seen.end()) {
                    continue;
                }
                seen.push_back(r.settlement);
                towns += 1;
                const godot::Array markers = model->get_markers();
                const int64_t marker = marker_index(markers, "standing", r.settlement);
                if (wrong.empty() && marker < 0) {
                    wrong = "s" + std::to_string(r.settlement) + " of a rumour does not stand at E";
                    continue;
                }
                const std::string hover = marker >= 0 ? to_utf8(model->describe_marker(marker)) : std::string();
                const bool followed = model->follow_link(to_godot(browser_target(BROWSER_SETTLEMENT, r.settlement)));
                const std::string pane = to_utf8(screen.browser_detail()->get_parsed_text());
                for (const wi::MatterRumour& q : matters.heard_in(r.settlement)) {
                    const wi::MatterEntry& qm = matters.rows()[static_cast<std::size_t>(q.matter - 1)];
                    const std::string entry =
                        "heard here: " + qm.title + " (" + rumour_of(q) +
                        (q.side != 0 ? ": " + leads_text(qm, qm.sides[static_cast<std::size_t>(q.side - 1)]) : std::string()) + ")";
                    const std::string part = "; " + HistoryState::matter_rank_text(q.matter) + ": heard here (" + rumour_of(q) +
                                             ", " + std::string(wi::matter_rumour_word(q.source)) + ")";
                    if (wrong.empty() && (!followed || pane.find(entry) == std::string::npos)) {
                        wrong = "the entry of s" + std::to_string(r.settlement) + " lacks '" + entry + "'";
                    }
                    if (wrong.empty() && hover.find(part) == std::string::npos) {
                        wrong = "the hover of s" + std::to_string(r.settlement) + " lacks '" + part + "': '" + hover + "'";
                    }
                }
                model->clear_selection();
            }
        }
        // The circles of the great matter's rumour settlements, with the box on.
        std::vector<int64_t> great_towns;
        for (const wi::MatterRumour& r : great->rumours) {
            if (std::find(great_towns.begin(), great_towns.end(), r.settlement) == great_towns.end()) {
                great_towns.push_back(r.settlement);
            }
        }
        LayerMapView* view = screen.map_view();
        if (wrong.empty() && !view->matter_rumour_draw_items().empty()) {
            wrong = "circles are drawn with the Great matter box off";
        }
        press_key(screen, godot::KEY_G);
        const std::vector<LayerMapView::MatterRumourDrawItem> circles = view->matter_rumour_draw_items();
        if (wrong.empty() && circles.size() != great_towns.size()) {
            wrong = std::to_string(circles.size()) + " circles for " + std::to_string(great_towns.size()) + " rumour settlements";
        }
        for (std::size_t i = 0; i < circles.size() && wrong.empty(); ++i) {
            const auto cell = sites.settlement_cell(great_towns[i]);
            const godot::Vector2 c = cell ? view->cell_centre_position((*cell)[0], (*cell)[1]) : godot::Vector2(-1.0F, -1.0F);
            if (!cell || circles[i].x != (*cell)[0] || circles[i].y != (*cell)[1] || std::abs(circles[i].centre.x - c.x) > 1.0F ||
                std::abs(circles[i].centre.y - c.y) > 1.0F || circles[i].radius < LayerMapView::MATTER_RUMOUR_MIN_PX - 0.01F) {
                wrong = "the circle of s" + std::to_string(great_towns[i]) + " is not round its cell";
            }
        }
        model->set_year(end - 1);
        if (wrong.empty() && !view->matter_rumour_draw_items().empty()) {
            wrong = "circles are drawn in " + std::to_string(end - 1);
        }
        model->set_year(end);
        press_key(screen, godot::KEY_G);
        if (screen.mark_matter()->is_pressed()) {
            screen.mark_matter()->set_pressed(false);
        }
        // The side in a place's hover.
        int64_t sided = 0;
        for (const wi::MatterPlace& p : great->places) {
            const int side = place_side(*great, p);
            if (side == 0) {
                continue;
            }
            sided += 1;
            const std::string needle = "; great matter: " + std::string(wi::matter_place_word(p.role)) + ", side " +
                                       std::to_string(side) + " (" +
                                       leads_text(*great, great->sides[static_cast<std::size_t>(side - 1)]) + ")";
            const std::vector<std::string> hovers =
                p.site != 0         ? site_hovers(p.site)
                : p.settlement != 0 ? settlement_hovers(p.settlement)
                                    : std::vector<std::string>{to_utf8(model->describe_cell(p.x, p.y))};
            if (wrong.empty() && holding(hovers, needle).empty()) {
                wrong = "place " + std::to_string(p.seq) + ": no hover holds '" + needle + "' (" + std::to_string(hovers.size()) +
                        " hovers" + (hovers.empty() ? std::string() : ", the first '" + hovers.front() + "'") + ")";
            }
        }
        expect(wrong.empty(), "GM-V7 heard in: " + num(rows) + " rumour rows of the great matter, " + num(towns) +
                                  " settlements over all matters each standing with its 'heard here:' lines and hover, " +
                                  num(static_cast<int64_t>(circles.size())) + " circles with the box on, " + num(sided) +
                                  " places whose hover names their side" +
                                  (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    }

    // GM-V8: the links between matters, the reason of each key and the
    // entries of the actors.
    {
        std::string wrong = block_wrong[8];
        int64_t reasons = 0, tails = 0;
        std::string reason_words;
        for (const wi::MatterKey& k : great->keys) {
            reasons += k.reason != 0 ? 1 : 0;
            reason_words += (reason_words.empty() ? "" : ", ") + std::string(wi::matter_reason_word(k.reason));
            if (wrong.empty() && k.reason == 0) {
                wrong = "key " + std::to_string(k.seq) + " has no reason";
            }
        }
        for (const wi::MatterEntry& m : matters.rows()) {
            for (const wi::MatterActor& a : m.actors) {
                if (!wrong.empty() || (a.type != 2 && a.type != 3 && a.type != 6 && a.type != 7 && a.type != 8)) {
                    continue;
                }
                bool leads = false;
                for (const wi::MatterSide& s : m.sides) {
                    leads = leads || (s.seq == a.side && (s.lead == a.seq || std::find(s.co_leads.begin(), s.co_leads.end(),
                                                                                       a.seq) != s.co_leads.end()));
                }
                const std::string want =
                    HistoryState::matter_rank_text(m.id) + ": " + std::string(wi::matter_actor_word(a.role)) + " in " + m.title +
                    (a.stance != 0 ? "; " + stance_text(m, a) : std::string()) +
                    (a.side != 0                     ? (leads ? "; leads side " : "; side ") + std::to_string(a.side)
                     : a.type == 3 || a.type == 7 ? std::string("; uncommitted")
                                                  : std::string()) +
                    (a.want != 0 ? "; wants to " + wi::matter_object_phrase(m, a.want, a.want_type, a.want_ref, a.type, a.ref, namer)
                                 : std::string()) +
                    (advocate(m, a) ? "; advocate of ending " + std::to_string(a.ending) : std::string());
                const godot::String target = to_godot(browser_target(a.type, a.ref));
                const bool followed = model->follow_link(target);
                const std::string pane = to_utf8(screen.browser_detail()->get_parsed_text());
                // An entity that is an actor twice in one matter shows the line of each role.
                if (!followed || pane.find(want) == std::string::npos) {
                    wrong = "the entry of " + to_utf8(target) + " lacks '" + want + "'";
                }
                tails += 1;
                model->clear_selection();
            }
        }
        expect(wrong.empty(), "GM-V8 " + num(static_cast<int64_t>(matters.links().size())) +
                                  " links between matters shown in the crosses lines; " + num(reasons) + " of " +
                                  num(static_cast<int64_t>(great->keys.size())) + " keys with a reason (" +
                                  to_godot(reason_words) + "); " + num(tails) +
                                  " actors' entries carry their role, stance, side and want" +
                                  (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    }
    model->clear_selection();
}

}  // namespace unmapped
