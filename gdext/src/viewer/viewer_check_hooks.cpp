#include "viewer/viewer_check_hooks.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <exception>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/rich_text_label.hpp>
#include <godot_cpp/classes/tab_bar.hpp>
#include <godot_cpp/classes/tab_container.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include "viewer/browser_state.hpp"
#include "viewer/layer_map_view.hpp"
#include "viewer/viewer_check_creatures.hpp"
#include "viewer/history_state.hpp"
#include "viewer/viewer_model.hpp"
#include "viewer/viewer_screen.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/hook_index.hpp"
#include "worldgen/inspect/route_index.hpp"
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
    std::optional<worldgen::history::LoadedHistory> history;
    std::optional<worldgen::inspect::SiteIndex> sites;
    std::optional<worldgen::inspect::RoadIndex> roads;
    std::optional<worldgen::inspect::SpellbookIndex> copies;
    std::optional<worldgen::inspect::HookIndex> hooks;
    std::string problem;
};

OwnWorld open_own(const godot::String& path) {
    OwnWorld w;
    const auto fail = [&w](const std::string& what, const std::string& message) {
        w.problem = what + ": " + message;
    };
    try {
        auto reader = worldgen::db::WorldReader::open(to_utf8(path));
        if (!reader.ok()) {
            fail("reader", reader.error().message);
            return w;
        }
        w.reader.emplace(std::move(reader).value());
        auto history = worldgen::history::load_history(*w.reader);
        if (!history.ok()) {
            fail("history", history.error().message);
            return w;
        }
        w.history.emplace(std::move(history).value());
        auto sites = worldgen::inspect::SiteIndex::load(*w.reader, &*w.history);
        if (!sites.ok()) {
            fail("sites", sites.error().message);
            return w;
        }
        w.sites.emplace(std::move(sites).value());
        auto roads = worldgen::inspect::RoadIndex::load(*w.reader, &*w.history);
        if (!roads.ok()) {
            fail("roads", roads.error().message);
            return w;
        }
        w.roads.emplace(std::move(roads).value());
        auto copies = worldgen::inspect::SpellbookIndex::load(*w.reader, &*w.history, &*w.sites);
        if (!copies.ok()) {
            fail("spellbooks", copies.error().message);
            return w;
        }
        w.copies.emplace(std::move(copies).value());
        auto hooks = worldgen::inspect::HookIndex::load(*w.reader, &*w.history, &*w.sites, &*w.roads, &*w.copies);
        if (!hooks.ok()) {
            fail("hooks", hooks.error().message);
            return w;
        }
        w.hooks.emplace(std::move(hooks).value());
    } catch (const std::exception& e) {
        w.problem = e.what();
    }
    return w;
}

}  // namespace

void check_hooks(ViewerScreen& screen, const ViewerCheckOptions& options, const CheckExpect& expect) {
    using worldgen::history::EntityType;
    godot::Ref<ViewerModel> model = screen.get_model();
    const OwnWorld w = open_own(model->get_world_path());
    if (!w.problem.empty()) {
        expect(false, "Q0 the check reads the hooks: " + to_godot(w.problem));
        return;
    }
    const HistoryState& hs = model->history_state();
    if (hs.hook_index() == nullptr) {
        expect(false, "Q0 the viewer reads the hooks: " + to_godot(hs.hooks_error_code()) + ": " +
                          to_godot(hs.hooks_error_message()));
        return;
    }
    const worldgen::history::LoadedHistory& h = *w.history;
    const worldgen::history::HistoryView& v = h.view;
    const worldgen::inspect::HookIndex& hooks = *w.hooks;
    const worldgen::inspect::SiteIndex& sites = *w.sites;
    const int64_t N = sites.map_size();
    const int64_t end = model->get_end_year();
    const auto cell_target = [N](int64_t x, int64_t y) { return "cell" + std::to_string(y * N + x); };
    const auto history_site = [&h](int64_t id) {
        return std::any_of(h.tables.sites.begin(), h.tables.sites.end(), [id](const auto& r) { return r.id == id; });
    };
    // The giver's name from the record (types 3, 4, 6, 7, P6-07 5.2).
    const auto giver_name = [&](int type, int64_t id) -> std::string {
        if (type == 6) {
            return figure_display_name(h, id);
        }
        const std::string* name = v.name(static_cast<EntityType>(type), id);
        return name != nullptr ? *name : std::string();
    };
    // The link a name must carry: the browser's entry, else the hook's cell.
    const auto want_target = [&](int type, int64_t id, const worldgen::inspect::HookEntry& row) -> std::string {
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
            if (history_site(id)) {
                return browser_target(BROWSER_SITE, id);
            }
            const worldgen::inspect::SiteRow* s = sites.row(id);
            return s != nullptr ? cell_target(s->x, s->y) : cell_target(row.x, row.y);
        }
        default:
            return cell_target(row.x, row.y);
        }
    };
    screen.choose_view(model->get_territory_view());
    model->set_year(end);
    model->clear_selection();

    // Q0: the Hooks tab.
    {
        screen.entity_tabs()->set_current_tab(0);
        press_key(screen, godot::KEY_H);
        const bool tab_ok = screen.right_pane()->get_current_tab() == 0 && screen.entity_tabs()->get_current_tab() == 5 &&
                            screen.hook_list()->is_visible();
        const godot::Array lines = model->get_hook_lines();
        std::string wrong;
        int64_t at = 0;
        int64_t headings = 0;
        int64_t followed = 0;
        int64_t links_checked = 0;
        const std::string parsed = to_utf8(screen.hook_list()->get_parsed_text());
        std::size_t parsed_at = 0;
        const auto next = [&]() -> godot::Dictionary {
            return at < lines.size() ? godot::Dictionary(lines[at++]) : godot::Dictionary();
        };
        for (const worldgen::inspect::TemplateEntry& t : hooks.templates()) {
            const std::vector<const worldgen::inspect::HookEntry*> rows = hooks.of_template(t.id);
            if (rows.empty()) {
                continue;
            }
            ++headings;
            const godot::Dictionary head = next();
            if (wrong.empty() && (to_utf8(head.get("heading", godot::String())) != t.title ||
                                  int64_t(head.get("count", 0)) != static_cast<int64_t>(rows.size()))) {
                wrong = "heading of template " + std::to_string(t.id) + ": '" +
                        to_utf8(head.get("heading", godot::String())) + "'";
            }
            const std::string head_text = t.title + " (" + std::to_string(rows.size()) + ")";
            const std::size_t found_head = parsed.find(head_text, parsed_at);
            if (wrong.empty() && found_head == std::string::npos) {
                wrong = "%HookList lacks '" + head_text + "'";
            }
            parsed_at = found_head == std::string::npos ? parsed_at : found_head + head_text.size();
            bool first = true;
            for (const worldgen::inspect::HookEntry* r : rows) {
                const godot::Dictionary line = next();
                const std::string text = to_utf8(line.get("text", godot::String()));
                const godot::Array links = line.get("links", godot::Array());
                // P6-09b 18: the line ends with its matter tags (GM-V0 checks them).
                const std::string year = " (" + std::to_string(r->year) + ")";
                const std::string tags = hs.loaded() ? model->hook_matter_tags(r->id) : std::string();
                const std::string untagged = ends_with(text, tags) ? text.substr(0, text.size() - tags.size()) : text;
                const std::string giver = giver_name(r->giver_type, r->giver_id);
                const bool form = int64_t(line.get("hook", 0)) == r->id && !giver.empty() &&
                                  text.rfind(giver + " -> ", 0) == 0 &&
                                  ((r->target_type == 9 && r->target_id == r->site) || text.find(" at ") != std::string::npos) &&
                                  (r->floor ? ends_with(untagged, year + " [floor]") : ends_with(untagged, year));
                if (wrong.empty() && !form) {
                    wrong = "hook " + std::to_string(r->id) + ": '" + text + "' (giver '" + giver + "')";
                }
                const std::string want[3] = {want_target(r->giver_type, r->giver_id, *r),
                                             want_target(r->target_type, r->target_id, *r), cell_target(r->x, r->y)};
                const int64_t want_links = r->target_type == 9 && r->target_id == r->site ? 2 : 3;
                if (wrong.empty() && links.size() != want_links) {
                    wrong = "hook " + std::to_string(r->id) + ": " + std::to_string(links.size()) + " links";
                }
                for (int64_t k = 0; k < links.size() && k < 3 && wrong.empty(); ++k) {
                    const godot::String target = godot::Dictionary(links[k])["target"];
                    ++links_checked;
                    if (to_utf8(target) != want[k] || !model->can_follow_link(target)) {
                        wrong = "hook " + std::to_string(r->id) + " link " + std::to_string(k) + ": '" +
                                to_utf8(target) + "', want '" + want[k] + "'";
                    }
                }
                const std::size_t found = parsed.find(text, parsed_at);
                if (wrong.empty() && found == std::string::npos) {
                    wrong = "%HookList lacks '" + text + "' after its heading";
                }
                parsed_at = found == std::string::npos ? parsed_at : found + text.size();
                // The first hook of a template: follow its giver and target.
                if (first && wrong.empty()) {
                    first = false;
                    for (int k = 0; k < 2 && wrong.empty(); ++k) {
                        const int type = k == 0 ? r->giver_type : r->target_type;
                        const int64_t id = k == 0 ? r->giver_id : r->target_id;
                        const std::string target = to_utf8(godot::Dictionary(links[k])["target"]);
                        if (target.rfind("cell", 0) == 0) {
                            continue;  // a cell centres the map; no selection
                        }
                        const bool ok_follow = model->follow_link(to_godot(target));
                        const godot::Dictionary sel = model->get_selection();
                        int64_t got_type = sel["entity_type"];
                        int64_t got_id = sel["entity_id"];
                        int want_type = type;
                        int64_t want_id = id;
                        if (type == 4 || type == 5) {
                            got_type = sel["place_type"];
                            got_id = sel["place_id"];
                        } else if (type == 9) {
                            for (const auto& s : h.tables.sites) {
                                if (s.id == id) {
                                    want_type = s.settlement != 0 ? 4 : 5;
                                    want_id = s.settlement != 0 ? s.settlement : s.region;
                                }
                            }
                            got_type = sel["place_type"];
                            got_id = sel["place_id"];
                        }
                        ++followed;
                        if (!ok_follow || got_type != want_type || got_id != want_id ||
                            screen.entity_tabs()->get_current_tab() != 5) {
                            wrong = "hook " + std::to_string(r->id) + ": following '" + target + "' selected " +
                                    std::to_string(got_type) + "/" + std::to_string(got_id) + ", tab " +
                                    std::to_string(screen.entity_tabs()->get_current_tab());
                        }
                    }
                }
            }
        }
        if (wrong.empty() && at != lines.size()) {
            wrong = std::to_string(lines.size() - at) + " lines beyond the index's rows";
        }
        const int64_t ms = screen.hook_list_nsec() / 1000000;
        expect(tab_ok && wrong.empty() && ms < 250,
               "Q0 key H opens the Hooks tab with " + num(static_cast<int64_t>(hooks.rows().size())) + " hooks under " +
                   num(headings) + " headings (" + num(links_checked) + " links checked, " + num(followed) +
                   " followed), filled in " + num(ms) + " ms" + (tab_ok ? godot::String() : ": the tab is not in front") +
                   (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        model->clear_selection();
        screen.entity_tabs()->set_current_tab(0);
    }

    // Q1: the first faction with a hook.
    {
        int64_t faction = 0;
        for (const auto& f : v.faction_rows()) {
            if (!hooks.of_entity(7, f.id).empty()) {
                faction = f.id;
                break;
            }
        }
        if (faction == 0) {
            expect(true, "Q1 a faction with a hook: none (reported)");
        } else {
            const std::vector<const worldgen::inspect::HookEntry*> rows = hooks.of_entity(7, faction);
            model->follow_link("fa" + num(faction));
            const godot::Array tail = model->get_faction_tail(faction);
            const std::string detail = to_utf8(screen.browser_detail()->get_parsed_text());
            std::string wrong;
            int64_t start = -1;
            for (int64_t i = 0; i < tail.size(); ++i) {
                if (to_utf8(godot::Dictionary(tail[i])["text"]) == "hooks:") {
                    start = i;
                }
            }
            if (start < 0 || tail.size() - start - 1 != static_cast<int64_t>(rows.size())) {
                wrong = "the tail has no 'hooks:' line followed by " + std::to_string(rows.size()) + " lines";
            }
            std::size_t pos = start >= 0 ? detail.find("hooks:") : std::string::npos;
            for (std::size_t k = 0; k < rows.size() && wrong.empty(); ++k) {
                const godot::Dictionary line = tail[start + 1 + static_cast<int64_t>(k)];
                const std::string want = "  " + to_utf8(model->get_hook_line(rows[k]->id)["text"]);
                const std::string got = to_utf8(line["text"]);
                if (got != want || int64_t(line["hook"]) != rows[k]->id) {
                    wrong = "line " + std::to_string(k) + ": '" + got + "', want '" + want + "'";
                    break;
                }
                const std::size_t found = pos == std::string::npos ? pos : detail.find(got.substr(2), pos);
                if (found == std::string::npos) {
                    wrong = "the entry does not show '" + got + "' after 'hooks:'";
                    break;
                }
                pos = found + got.size() - 2;
            }
            // Nothing but the events sentence after the last hook line.
            if (wrong.empty()) {
                const std::string rest = pos == std::string::npos ? std::string() : detail.substr(pos);
                if (rest.find(" events in the list above.") == std::string::npos || rest.find(" -> ") != std::string::npos) {
                    wrong = "the entry does not end with its hooks: '" + rest + "'";
                }
            }
            const std::string* name = v.name(EntityType::faction, faction);
            expect(wrong.empty(), "Q1 fa" + num(faction) + " (" + to_godot(name != nullptr ? *name : "") + ") entry ends with " +
                                      num(static_cast<int64_t>(rows.size())) + " hooks lines" +
                                      (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
            model->clear_selection();
        }
    }

    // Q2: the first hook place that is a site with a glyph at E.
    model->set_year(end);
    const godot::Array markers = model->get_markers();
    const auto glyph_of = [&](int64_t site) -> int64_t {
        int64_t index = marker_index(markers, "site", site);
        if (index < 0) {
            index = marker_index(markers, "derived", site);
        }
        const worldgen::inspect::SiteRow* r = sites.row(site);
        if (index < 0 && r != nullptr && r->kind == 13) {
            for (const int64_t t : sites.tombs_at(static_cast<std::int32_t>(r->y * N + r->x), end)) {
                index = index >= 0 ? index : marker_index(markers, "derived", t);
            }
        }
        return index;
    };
    {
        const worldgen::inspect::HookEntry* pick = nullptr;
        int64_t index = -1;
        for (const worldgen::inspect::HookEntry& r : hooks.rows()) {
            if (r.site != 0 && (index = glyph_of(r.site)) >= 0) {
                pick = &r;
                break;
            }
        }
        if (pick == nullptr) {
            expect(true, "Q2 a hook place that is a site with a glyph at E: none (reported)");
        } else {
            const std::string text = to_utf8(model->describe_marker(index));
            const std::vector<const worldgen::inspect::HookEntry*> at = hooks.at_site(pick->site);
            const std::string title = at.empty() ? std::string("?") : hs.hook_template_title(at.front()->templ);
            const bool has = text.find("; hooks: " + title) != std::string::npos;
            // A year before E the same glyph names no hook.
            model->set_year(end - 1);
            const godot::Array before = model->get_markers();
            int64_t before_index = marker_index(before, "site", pick->site);
            if (before_index < 0) {
                before_index = marker_index(before, "derived", pick->site);
            }
            const std::string earlier = before_index >= 0 ? to_utf8(model->describe_marker(before_index)) : std::string();
            model->set_year(end);
            const bool gated = earlier.find("; hooks: ") == std::string::npos;
            expect(has && gated, "Q2 si" + num(pick->site) + " (hook " + num(pick->id) + "): '" + to_godot(text) + "'" +
                                     (has ? godot::String() : ", expected '; hooks: " + to_godot(title) + "'") +
                                     (gated ? godot::String() : ", and a hook in " + num(end - 1) + ": '" + to_godot(earlier) + "'"));
        }
    }

    // Q3: chronicles.
    {
        const worldgen::inspect::ChronicleIndex& chronicles = hooks.chronicles();
        const worldgen::inspect::ChronicleEntry* left = nullptr;
        int64_t index = -1;
        for (const auto& c : chronicles.rows()) {
            if (c.state == 2 && c.site != 0 && (index = glyph_of(c.site)) >= 0) {
                left = &c;
                break;
            }
        }
        // None at a site with a glyph (an order's seat is drawn only while it
        // is open): the first left at a ruin drawn at E (annals left in the
        // ruin of the last capital lie at its derived ruin, kind 15, which has
        // no glyph of its own), named in the ruin's hover.
        bool at_ruin = false;
        if (left == nullptr) {
            for (const auto& c : chronicles.rows()) {
                const worldgen::inspect::SiteRow* s = c.site != 0 ? sites.row(c.site) : nullptr;
                const int64_t town = s != nullptr && (s->kind == 15 || s->kind == 1) ? s->settlement
                                     : c.site == 0                                   ? c.settlement
                                                                                     : 0;
                if (c.state == 2 && town != 0 &&
                    ((index = marker_index(markers, "ruin", town)) >= 0 ||
                     (index = marker_index(markers, "faded", town)) >= 0)) {
                    left = &c;
                    at_ruin = true;
                    break;
                }
            }
        }
        if (left == nullptr) {
            expect(true, "Q3 a chronicle left at a site or ruin with a glyph at E: none (reported)");
        } else {
            const std::string text = to_utf8(model->describe_marker(index));
            const std::string want = hs.chronicle_name(*left) + " (left)";
            expect(text.find("; chronicles: ") != std::string::npos && text.find(want) != std::string::npos,
                   "Q3 chronicle " + num(left->id) + " left at " +
                       (at_ruin ? "the ruin of si" + num(left->site) + "/s" + num(left->settlement) : "si" + num(left->site)) + ": '" + to_godot(text) + "'" +
                       (text.find(want) != std::string::npos ? godot::String() : ", expected '" + to_godot(want) + "'"));
        }
        const worldgen::inspect::ChronicleEntry* kept = nullptr;
        for (const auto& c : chronicles.rows()) {
            if (c.kind == 1 && c.state == 1) {
                kept = &c;
                break;
            }
        }
        if (kept == nullptr) {
            expect(chronicles.rows().empty(), "Q3 annals kept: none");
        } else {
            const int64_t town = marker_index(markers, "standing", kept->settlement);
            const std::string text = town >= 0 ? to_utf8(model->describe_marker(town)) : std::string();
            const std::string want = hs.chronicle_name(*kept) + " (kept)";
            const godot::Array tail = model->get_civilization_tail(kept->subject);
            const auto cell = sites.settlement_cell(kept->settlement);
            std::string line_wrong;
            if (tail.size() != 1 || !cell) {
                line_wrong = std::to_string(tail.size()) + " annals lines";
            } else {
                const godot::Dictionary line = tail[0];
                const std::string got = to_utf8(line["text"]);
                const godot::Array links = line["links"];
                const std::string want_line = "annals: " + hs.chronicle_place_name(*kept) + " (" +
                                              std::to_string((*cell)[0]) + ", " + std::to_string((*cell)[1]) + "), kept";
                const std::string link = links.size() == 1 ? to_utf8(godot::Dictionary(links[0])["target"]) : std::string();
                if (got != want_line || link != cell_target((*cell)[0], (*cell)[1])) {
                    line_wrong = "'" + got + "' -> '" + link + "', want '" + want_line + "'";
                } else {
                    model->follow_link("c" + num(kept->subject));
                    const std::string detail = to_utf8(screen.browser_detail()->get_parsed_text());
                    if (!ends_with(detail, got + "\n") && !ends_with(detail, got)) {
                        line_wrong = "the entry does not end with '" + got + "'";
                    }
                    model->clear_selection();
                }
            }
            expect(text.find(want) != std::string::npos && line_wrong.empty(),
                   "Q3 annals of c" + num(kept->subject) + " kept at s" + num(kept->settlement) + ": hover '" +
                       to_godot(text) + "'" +
                       (text.find(want) != std::string::npos ? godot::String() : ", expected '" + to_godot(want) + "'") +
                       (line_wrong.empty() ? godot::String() : ", entry: " + to_godot(line_wrong)));
        }
        const worldgen::inspect::ChronicleEntry* roll = nullptr;
        for (const auto& c : chronicles.rows()) {
            if (c.kind == 2) {
                roll = &c;
                break;
            }
        }
        if (roll == nullptr) {
            expect(true, "Q3 a roll of battles: none (reported)");
        } else {
            const godot::Array tail = model->get_faction_tail(roll->subject);
            const std::string got = tail.is_empty() ? std::string() : to_utf8(godot::Dictionary(tail[0])["text"]);
            const std::string want = "roll of battles: " + std::to_string(roll->events) +
                                     (roll->events == 1 ? " battle, " : " battles, ") + hs.chronicle_place_name(*roll) +
                                     ", " + std::string(worldgen::inspect::chronicle_state_word(roll->state));
            expect(got == want, "Q3 roll of fa" + num(roll->subject) + ": '" + to_godot(got) + "'" +
                                    (got == want ? godot::String() : ", want '" + to_godot(want) + "'"));
        }
    }

    // Q4: the expected templates.
    for (const godot::String& key : options.expect_hooks) {
        int64_t count = -1;
        for (const worldgen::inspect::TemplateEntry& t : hooks.templates()) {
            if (to_godot(t.key) == key) {
                count = static_cast<int64_t>(hooks.of_template(t.id).size());
            }
        }
        expect(count > 0, "Q4 template " + key + ": " + (count < 0 ? godot::String("no such template") : num(count) + " hooks"));
    }

    // Q5 (P6-08a r2 12a, 19; with --expect-hook creature_sought): the first
    // T26 row is listed under its data title in the Hooks tab; its giver is a
    // standing town linked to its browser entry; its target names the
    // creature and links to the place's own cell (the check's CreatureIndex),
    // a friendly kind's; following the target centres the map on that cell.
    if (std::find(options.expect_hooks.begin(), options.expect_hooks.end(), godot::String("creature_sought")) !=
        options.expect_hooks.end()) {
        const worldgen::inspect::TemplateEntry* t26 = nullptr;
        for (const worldgen::inspect::TemplateEntry& t : hooks.templates()) {
            t26 = t.key == "creature_sought" ? &t : t26;
        }
        const std::vector<const worldgen::inspect::HookEntry*> rows =
            t26 != nullptr ? hooks.of_template(t26->id) : std::vector<const worldgen::inspect::HookEntry*>{};
        std::string wrong;
        std::string text;
        if (rows.empty()) {
            wrong = "no creature_sought hook";
        } else {
            const worldgen::inspect::HookEntry& r = *rows.front();
            const godot::Dictionary line = model->get_hook_line(r.id);
            text = to_utf8(line.get("text", godot::String()));
            const godot::Array links = line.get("links", godot::Array());
            OwnCreaturePlace place;
            const std::string giver = giver_name(r.giver_type, r.giver_id);
            const std::string parsed = to_utf8(screen.hook_list()->get_parsed_text());
            if (r.target_type != 13 || !expected_creature_place(r.target_id, place)) {
                wrong = "target " + std::to_string(r.target_type) + "/" + std::to_string(r.target_id) +
                        " is not a creature place the check knows";
            } else if (place.temper != 3) {
                wrong = "the target's kind is not friendly";
            } else if (r.giver_type != 4 || giver.empty() || text.rfind(giver + " -> " + place.name, 0) != 0) {
                wrong = "the line does not read '<town> -> " + place.name + "' (giver type " +
                        std::to_string(r.giver_type) + ")";
            } else if (links.size() < 2 ||
                       to_utf8(godot::Dictionary(links[0])["target"]) != browser_target(4, r.giver_id) ||
                       to_utf8(godot::Dictionary(links[1])["target"]) != cell_target(place.x, place.y)) {
                wrong = "the giver or target link is not the town's entry and the place's cell " +
                        cell_target(place.x, place.y);
            } else if (parsed.find(t26->title + " (" + std::to_string(rows.size()) + ")") == std::string::npos ||
                       parsed.find(text) == std::string::npos) {
                wrong = "%HookList lacks the heading '" + t26->title + "' or the line";
            } else {
                LayerMapView* view = screen.map_view();
                view->centre_on(godot::Vector2(1.0F, 1.0F), 4.0);
                screen.hook_list()->emit_signal("meta_clicked", godot::Dictionary(links[1])["target"]);
                const godot::Vector2 c = view->cell_centre_position(place.x, place.y);
                const godot::Vector2 mid = view->get_size() * 0.5F;
                if (std::abs(c.x - mid.x) > 1.0F || std::abs(c.y - mid.y) > 1.0F) {
                    wrong = "following the target leaves the place's cell at (" + std::to_string(c.x) + ", " +
                            std::to_string(c.y) + "), view centre (" + std::to_string(mid.x) + ", " +
                            std::to_string(mid.y) + ")";
                }
                view->fit_to_view();
            }
        }
        expect(wrong.empty(), "Q5 " + num(static_cast<int64_t>(rows.size())) + " creature_sought hooks, first '" +
                                  to_godot(text) + "'" + (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        model->clear_selection();
    }
    model->set_year(end);
}

}  // namespace unmapped
