#include "viewer/viewer_check_matter.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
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
    OwnWorld w;
    try {
        auto reader = worldgen::db::WorldReader::open(to_utf8(path));
        if (!reader.ok()) {
            w.problem = "reader: " + reader.error().message;
            return w;
        }
        w.reader.emplace(std::move(reader).value());
        const std::vector<std::string> stages = w.reader->stages();
        if (std::find(stages.begin(), stages.end(), "matter") == stages.end()) {
            w.ran = false;
            return w;
        }
        auto history = wh::load_history(*w.reader);
        if (!history.ok()) {
            w.problem = "history: " + history.error().message;
            return w;
        }
        w.history.emplace(std::move(history).value());
        auto sites = wi::SiteIndex::load(*w.reader, &*w.history);
        if (!sites.ok()) {
            w.problem = "sites: " + sites.error().message;
            return w;
        }
        w.sites.emplace(std::move(sites).value());
        auto structures = wi::StructureIndex::load(*w.reader, &*w.history);
        if (!structures.ok()) {
            w.problem = "structures: " + structures.error().message;
            return w;
        }
        w.structures.emplace(std::move(structures).value());
        auto matters = wi::load_matter_index(*w.reader);
        if (!matters.ok()) {
            w.problem = "matters: " + matters.error().message;
            return w;
        }
        w.matters.emplace(std::move(matters).value());
    } catch (const std::exception& e) {
        w.problem = e.what();
    }
    return w;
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
    const bool asked = !options.expect_matters.empty() || !options.expect_lesser_matters.empty();
    const OwnWorld w = open_own(model->get_world_path());
    if (!w.problem.empty()) {
        expect(false, "GM-V0 the check reads the matters: " + to_godot(w.problem));
        return;
    }
    if (!w.ran) {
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
    const wh::LoadedHistory& h = *w.history;
    const wh::HistoryView& v = h.view;
    const wi::SiteIndex& sites = *w.sites;
    const wi::MatterIndex& matters = *w.matters;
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
        const wi::StructureRow* x = w.structures->row(structure);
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
    // The expected "actors:" and "places:" lines of a matter and their links.
    const auto actors_want = [&](const wi::MatterEntry& m, const std::string& indent, std::vector<std::string>& targets,
                                 std::string& wrong) {
        std::string text = indent + "actors: ";
        for (std::size_t i = 0; i < m.actors.size(); ++i) {
            const wi::MatterActor& a = m.actors[i];
            const std::string name = hs.hook_entity_name(a.type, a.ref);
            const std::string record = record_name(a.type, a.ref);
            if (wrong.empty() && !record.empty() && name != record) {
                wrong = "actor " + std::to_string(a.seq) + " is named '" + name + "', the record says '" + record + "'";
            }
            text += (i == 0 ? "" : ", ") + name + " (" + std::string(wi::matter_actor_word(a.role)) + ")";
            const std::string target = actor_target(a.type, a.ref);
            if (!target.empty()) {
                targets.push_back(target);
            }
        }
        return m.actors.empty() ? text + "none" : text;
    };
    const auto places_want = [&](const wi::MatterEntry& m, const std::string& indent, std::vector<std::string>& targets) {
        std::string text = indent + "places: ";
        for (std::size_t i = 0; i < m.places.size(); ++i) {
            const wi::MatterPlace& p = m.places[i];
            text += (i == 0 ? "" : ", ") + hs.matter_place_name(p) + " (" + std::string(wi::matter_place_word(p.role)) + ")";
            targets.push_back(cell_target(p.x, p.y));
        }
        return text;
    };
    // A line against its expected text and link targets (each followable).
    const auto line_problem = [&](const godot::Dictionary& line, const char* part, const std::string& want,
                                  const std::vector<std::string>& targets) -> std::string {
        if (line_part(line) != part) {
            return std::string("a line of part '") + line_part(line) + "' where '" + part + "' was expected";
        }
        if (line_text(line) != want) {
            return std::string(part) + " line '" + line_text(line) + "', expected '" + want + "'";
        }
        const std::vector<std::string> got = line_targets(line);
        if (got != targets) {
            return std::string(part) + " links '" + joined(got) + "', expected '" + joined(targets) + "'";
        }
        for (const std::string& t : got) {
            if (!model->can_follow_link(to_godot(t))) {
                return std::string(part) + " link '" + t + "' cannot be followed";
            }
        }
        return {};
    };

    // GM-V0: the block.
    {
        screen.entity_tabs()->set_current_tab(0);
        press_key(screen, godot::KEY_H);
        const bool tab_ok = screen.right_pane()->get_current_tab() == 0 && screen.entity_tabs()->get_current_tab() == 5 &&
                            screen.hook_list()->is_visible();
        godot::Array lines = model->get_matter_lines();
        std::string wrong;
        int64_t links_checked = 0;
        const std::size_t lesser = matters.rows().size() - 1;
        if (lines.size() != static_cast<int64_t>(6 + lesser)) {
            wrong = "the block has " + std::to_string(lines.size()) + " lines, expected " + std::to_string(6 + lesser);
        }
        const auto check_line = [&](int64_t at, const char* part, const std::string& want,
                                    const std::vector<std::string>& targets) {
            if (wrong.empty() && at < lines.size()) {
                wrong = line_problem(lines[at], part, want, targets);
                links_checked += static_cast<int64_t>(targets.size());
            }
        };
        check_line(0, "title", "The great matter: " + great->title, {});
        check_line(1, "state", kind_label(great->kind) + "; " + std::string(wi::matter_state_word(great->state)), {});
        {
            std::vector<std::string> targets;
            const std::string want = actors_want(*great, "", targets, wrong);
            check_line(2, "actors", want, targets);
        }
        {
            std::vector<std::string> targets;
            const std::string want = places_want(*great, "", targets);
            check_line(3, "places", want, targets);
            // The heart's name from the record: its site's, else its settlement's.
            const wi::MatterPlace& heart = great->places.front();
            const wi::SiteRow* s = heart.site != 0 ? sites.row(heart.site) : nullptr;
            const std::string* u = heart.site == 0 && heart.settlement != 0 ? v.name(EntityType::settlement, heart.settlement) : nullptr;
            const std::string record = s != nullptr ? s->name : u != nullptr ? *u : std::string();
            if (wrong.empty() && !record.empty() && want.rfind("places: " + record + " (heart)", 0) != 0) {
                wrong = "the heart is not named '" + record + "' first in '" + want + "'";
            }
        }
        {
            std::string want = "keys: ";
            std::vector<std::string> targets;
            for (std::size_t i = 0; i < great->keys.size(); ++i) {
                const wi::MatterKey& k = great->keys[i];
                const bool placed = k.place >= 1 && static_cast<std::size_t>(k.place) <= great->places.size();
                if (!placed) {
                    wrong = wrong.empty() ? "key " + std::to_string(k.seq) + " has no place" : wrong;
                    continue;
                }
                const wi::MatterPlace& p = great->places[static_cast<std::size_t>(k.place - 1)];
                const std::string name = hs.matter_key_name(k);
                if (k.type == 10) {
                    const std::string* record = v.name(EntityType::artifact, k.ref);
                    if (wrong.empty() && record != nullptr && name != *record) {
                        wrong = "key " + std::to_string(k.seq) + " is named '" + name + "', the record says '" + *record + "'";
                    }
                }
                want += (i == 0 ? "" : ", ") + name + " at " + hs.matter_place_name(p);
                targets.push_back(k.type == 10 ? browser_target(BROWSER_ARTIFACT, k.ref) : cell_target(p.x, p.y));
                targets.push_back(cell_target(p.x, p.y));
                if (k.holder_civ != 0) {
                    const std::string* realm = v.name(EntityType::civilization, k.holder_civ);
                    want += " (held by " + (realm != nullptr ? *realm : std::string("?")) + ")";
                    targets.push_back(browser_target(BROWSER_CIVILIZATION, k.holder_civ));
                }
            }
            check_line(4, "keys", great->keys.empty() ? want + "none" : want, targets);
        }
        int64_t free_dungeons = 0;
        {
            std::string want = "great dungeons: ";
            std::vector<std::string> targets;
            bool first = true;
            for (const wi::MatterDungeon& d : matters.dungeons()) {
                const Owner o = owner_of(d.structure);
                if (o.x < 0 || (o.type != 9 && o.type != 4)) {
                    wrong = wrong.empty() ? "great structure x" + std::to_string(d.structure) + " has no owner site or settlement"
                                          : wrong;
                    continue;
                }
                const std::string tie(wi::matter_tie_word(d.tie));
                free_dungeons += d.matter == 0 ? 1 : 0;
                want += (first ? "" : ", ") + (o.type == 9 ? hs.matter_site_name(o.id) : hs.hook_entity_name(o.type, o.id)) +
                        (d.matter == 0 ? std::string(" (free)")
                         : d.matter == 1 ? " (" + tie + ")"
                                         : " (lesser " + std::to_string(d.matter) + ": " + tie + ")");
                first = false;
                targets.push_back(cell_target(o.x, o.y));
            }
            check_line(5, "dungeons", first ? want + "none" : want, targets);
        }
        for (std::size_t i = 1; i < matters.rows().size(); ++i) {
            const wi::MatterEntry& m = matters.rows()[i];
            check_line(static_cast<int64_t>(5 + i), "lesser", "Lesser: " + m.title + " (" + kind_label(m.kind) + ")",
                       {"matter" + std::to_string(m.id)});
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
        // The first lesser matter: its link shows its block and folds it again.
        if (wrong.empty() && lesser > 0) {
            const wi::MatterEntry& m = matters.rows()[1];
            const godot::String target = to_godot("matter" + std::to_string(m.id));
            screen.hook_list()->emit_signal("meta_clicked", target);
            const godot::Array open = model->get_matter_lines();
            if (open.size() != lines.size() + 3 || !bool(godot::Dictionary(open[6]).get("expanded", false))) {
                wrong = "following '" + to_utf8(target) + "' gives " + std::to_string(open.size()) + " lines";
            } else {
                std::vector<std::string> a_targets, p_targets;
                const std::string a_want = actors_want(m, "  ", a_targets, wrong);
                const std::string p_want = places_want(m, "  ", p_targets);
                const int64_t before = links_checked;
                lines = open;
                check_line(7, "state", "  " + std::string(wi::matter_state_word(m.state)), {});
                check_line(8, "actors", a_want, a_targets);
                check_line(9, "places", p_want, p_targets);
                links_checked = before + static_cast<int64_t>(a_targets.size() + p_targets.size());
                if (wrong.empty()) {
                    wrong = shown_problem(open);
                }
            }
            screen.hook_list()->emit_signal("meta_clicked", target);
            if (wrong.empty() && model->get_matter_lines().size() != static_cast<int64_t>(6 + lesser)) {
                wrong = "following '" + to_utf8(target) + "' again does not fold the block";
            }
            if (wrong.empty() && screen.entity_tabs()->get_current_tab() != 5) {
                wrong = "the lesser matter's link leaves the Hooks tab";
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
        // The first actor of matter 1 with an entry of its own.
        godot::String tail_note = "no actor with an entry";
        for (const wi::MatterActor& a : great->actors) {
            if (!wrong.empty() || (a.type != 3 && a.type != 6 && a.type != 7 && a.type != 8)) {
                continue;
            }
            const std::string want =
                "great matter: " + std::string(wi::matter_actor_word(a.role)) + " in " + great->title;
            const godot::String target = to_godot(browser_target(a.type, a.ref));
            const bool followed = model->follow_link(target);
            const std::string pane = to_utf8(screen.browser_detail()->get_parsed_text());
            if (!followed || pane.find(want) == std::string::npos) {
                wrong = "the entry of " + to_utf8(target) + " lacks '" + want + "'";
            }
            tail_note = to_godot(to_utf8(target) + " ends with '" + want + "'");
            model->clear_selection();
            break;
        }
        expect(tab_ok && wrong.empty(),
               "GM-V0 the Hooks tab starts with '" + to_godot(great->title) + "' (" + to_godot(kind_label(great->kind)) + "; " +
                   to_godot(std::string(wi::matter_state_word(great->state))) + "): " +
                   num(static_cast<int64_t>(great->actors.size())) + " actors, " +
                   num(static_cast<int64_t>(great->places.size())) + " places, " +
                   num(static_cast<int64_t>(great->keys.size())) + " keys, " +
                   num(static_cast<int64_t>(matters.dungeons().size())) + " great dungeons (" + num(free_dungeons) +
                   " free), " + num(static_cast<int64_t>(lesser)) + " lesser matters, " + num(links_checked) +
                   " links checked, " + num(tagged) + " hook lines tagged; " + tail_note +
                   (tab_ok ? godot::String() : ": the tab is not in front") +
                   (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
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
    model->clear_selection();
}

}  // namespace unmapped
