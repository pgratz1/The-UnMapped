#include "viewer/viewer_check_monsters.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <godot_cpp/classes/rich_text_label.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector2.hpp>

#include "viewer/history_state.hpp"
#include "viewer/layer_map_view.hpp"
#include "viewer/viewer_model.hpp"
#include "viewer/viewer_screen.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace unmapped {

namespace {

namespace wh = worldgen::history;
namespace wd = worldgen::db;

godot::String to_godot(const std::string& text) {
    return godot::String::utf8(text.c_str());
}

std::string to_utf8(const godot::String& text) {
    const godot::CharString c = text.utf8();
    return std::string(c.get_data(), static_cast<std::size_t>(c.length()));
}

godot::String num(std::int64_t v) {
    return to_godot(std::to_string(v));
}

std::int64_t role_of(const wh::HistoryView& v, const wh::HistoryView::Event& e, std::string_view role) {
    const wh::KindDef* k = v.catalogue().find_id(e.row.kind);
    const auto* r = k != nullptr ? k->find_role(role) : nullptr;
    if (r == nullptr) {
        return 0;
    }
    for (const wd::EventParticipantRow& p : e.participants) {
        if (p.role == r->seq) {
            return p.entity_id;
        }
    }
    return 0;
}

std::int64_t value_of(const wh::HistoryView& v, const wh::HistoryView::Event& e, std::string_view key) {
    const wh::KindDef* k = v.catalogue().find_id(e.row.kind);
    const std::int64_t seq = k != nullptr ? k->value_seq(key) : 0;
    return seq >= 1 && static_cast<std::size_t>(seq) <= e.values.size() ? e.values[static_cast<std::size_t>(seq - 1)] : 0;
}

const wd::SiteRow* site_of(const wh::HistoryTables& t, std::int64_t id) {
    for (const wd::SiteRow& s : t.sites) {
        if (s.id == id) {
            return &s;
        }
    }
    return nullptr;
}

const wd::MonsterRow* monster_of(const wh::HistoryTables& t, std::int64_t id) {
    for (const wd::MonsterRow& m : t.monsters) {
        if (m.id == id) {
            return &m;
        }
    }
    return nullptr;
}

// The texts of 15, from the tables.
std::string own_former_text(const wd::SiteRow& s, const wd::MonsterRow& m) {
    return s.name + " (former lair of " + m.name + "), left in " + std::to_string(s.ended_year.value_or(-1));
}

std::string own_head(const wh::HistoryView& v, const wh::HistoryTables& t, const wd::MonsterRow& m) {
    const wd::MonsterKindRow* kind = nullptr;
    for (const wd::MonsterKindRow& k : t.monster_kinds) {
        if (k.id == m.kind) {
            kind = &k;
        }
    }
    std::int64_t maimed = 0;
    const wh::KindDef* driven = v.catalogue().find("monster_driven_off");
    for (const wh::HistoryView::Event& e : v.events()) {
        if (driven != nullptr && e.row.kind == driven->id && role_of(v, e, "monster") == m.id &&
            value_of(v, e, "maimed") == 1) {
            ++maimed;
        }
    }
    const char* state = m.status == 1 ? "awake" : m.status == 2 ? "asleep" : m.status == 3 ? "slain" : "died";
    return "m" + std::to_string(m.id) + " " + m.name + ": " + (kind != nullptr ? kind->name : std::string("?")) + ", " +
           (kind != nullptr ? kind->noun : std::string("?")) + "; " + state + ", " + std::to_string(m.born) + "-" +
           (m.died ? std::to_string(*m.died) : std::string("E")) +
           (maimed > 0 ? "; maimed " + std::to_string(maimed) : std::string());
}

std::string own_lair_line(const wd::SiteRow& s, const wd::MonsterRow& m) {
    return "  " + std::to_string(s.origin_year) + "-" + (s.ended_year ? std::to_string(*s.ended_year) : std::string("E")) +
           ": " + (s.ending == 10 && s.ended_year ? own_former_text(s, m) : s.name);
}

// The target of the link over `name` in a line of the model's form; empty none.
std::string link_target(const godot::Dictionary& line, const std::string& name) {
    const godot::String text = line.get("text", godot::String());
    const godot::Array links = line.get("links", godot::Array());
    for (int64_t i = 0; i < links.size(); ++i) {
        const godot::Dictionary l = links[i];
        if (to_utf8(text.substr(int64_t(l["start"]), int64_t(l["length"]))) == name) {
            return to_utf8(l["target"]);
        }
    }
    return {};
}

}  // namespace

void check_monsters(ViewerScreen& screen, const ViewerCheckOptions& options, const CheckExpect& expect) {
    godot::Ref<ViewerModel> model = screen.get_model();
    std::optional<wd::WorldReader> reader;
    std::optional<wh::LoadedHistory> own;
    std::string problem;
    try {
        auto r = wd::WorldReader::open(to_utf8(model->get_world_path()));
        if (!r.ok()) {
            problem = r.error().message;
        } else {
            reader.emplace(std::move(r).value());
            auto loaded = wh::load_history(*reader);
            if (!loaded.ok()) {
                problem = loaded.error().message;
            } else {
                own.emplace(std::move(loaded).value());
            }
        }
    } catch (const std::exception& e) {
        problem = e.what();
    }
    const HistoryState& hs = model->history_state();
    const worldgen::inspect::SiteIndex* site_index = hs.site_index();
    const std::int64_t n = site_index != nullptr ? site_index->map_size() : 0;
    if (!own || n <= 0) {
        expect(false, "N0 the check reads the history and the viewer its sites: " + to_godot(problem));
        return;
    }
    const wh::HistoryView& v = own->view;
    const wh::HistoryTables& t = own->tables;
    LayerMapView* view = screen.map_view();
    const int64_t start_year = model->get_year();
    const auto cell_target = [n](const wd::SiteRow& s) { return "cell" + std::to_string(s.y * n + s.x); };
    const auto hover = [&model](const wd::SiteRow& s) { return to_utf8(model->describe_cell(s.x, s.y)); };
    // The model's entry against the tables: the head, the count, every lair
    // line and each lair's link. Empty when right.
    const auto block_problem = [&](const wd::MonsterRow& m) -> std::string {
        const godot::Array block = model->get_monster_block(m.id);
        std::vector<const wd::SiteRow*> lairs;
        for (const wd::SiteRow& s : t.sites) {
            if (s.kind == 1 && s.monster == m.id) {
                lairs.push_back(&s);
            }
        }
        if (block.size() != static_cast<int64_t>(lairs.size()) + 2) {
            return "the entry has " + std::to_string(block.size()) + " lines, expected " + std::to_string(lairs.size() + 2);
        }
        const auto text = [&block](int64_t i) { return to_utf8(godot::Dictionary(block[i]).get("text", godot::String())); };
        if (text(0) != own_head(v, t, m)) {
            return "its first line is '" + text(0) + "', expected '" + own_head(v, t, m) + "'";
        }
        if (text(1) != "lairs: " + std::to_string(lairs.size())) {
            return "its second line is '" + text(1) + "'";
        }
        for (std::size_t i = 0; i < lairs.size(); ++i) {
            const auto k = static_cast<int64_t>(i) + 2;
            if (text(k) != own_lair_line(*lairs[i], m)) {
                return "lair line " + std::to_string(i) + " is '" + text(k) + "', expected '" + own_lair_line(*lairs[i], m) + "'";
            }
            const std::string target = link_target(block[k], lairs[i]->name);
            if (target != cell_target(*lairs[i]) || !model->can_follow_link(to_godot(target))) {
                return "the link of lair si" + std::to_string(lairs[i]->id) + " is '" + target + "', expected " +
                       cell_target(*lairs[i]);
            }
        }
        return {};
    };

    // N0: a monster of each kind asked for.
    for (const godot::String& key : options.expect_monster_kinds) {
        const std::string k = to_utf8(key);
        const wd::MonsterKindRow* kind = nullptr;
        for (const wd::MonsterKindRow& row : t.monster_kinds) {
            if (row.key == k) {
                kind = &row;
            }
        }
        const wd::MonsterRow* m = nullptr;
        for (const wd::MonsterRow& row : t.monsters) {
            if (kind != nullptr && row.kind == kind->id && m == nullptr) {
                m = &row;
            }
        }
        const wd::SiteRow* lair = m != nullptr ? site_of(t, m->lair_site) : nullptr;
        if (m == nullptr || lair == nullptr) {
            expect(false, "N0 no monster of kind '" + key + "' (--expect-monster-kind)");
            continue;
        }
        std::string wrong = block_problem(*m);
        const bool noun = to_utf8(godot::Dictionary(model->get_monster_block(m->id)[0]).get("text", godot::String()))
                              .find(", " + kind->noun + "; ") != std::string::npos;
        if (wrong.empty() && !noun) {
            wrong = "the entry lacks the kind noun '" + kind->noun + "'";
        }
        // The lair on the map: its hover at a year it is held, and its link.
        const bool held = !lair->ended_year || *lair->ended_year > lair->origin_year;
        std::string text;
        if (wrong.empty() && held) {
            model->set_year(lair->origin_year);
            text = hover(*lair);
            if (text.find("   |   " + lair->name + " (lair of " + m->name + ")") == std::string::npos &&
                text.find("; " + lair->name + " (lair of " + m->name + ")") == std::string::npos) {
                wrong = "the hover at its lair in " + std::to_string(lair->origin_year) + " is '" + text + "'";
            }
        }
        if (wrong.empty()) {
            if (!model->follow_link(to_godot("m" + std::to_string(m->id)))) {
                wrong = "the link m" + std::to_string(m->id) + " is not followed";
            } else {
                view->centre_on(godot::Vector2(1.0F, 1.0F), 4.0);
                screen.browser_detail()->emit_signal("meta_clicked", to_godot(cell_target(*lair)));
                const godot::Vector2 c = view->cell_centre_position(lair->x, lair->y);
                const godot::Vector2 mid = view->get_size() * 0.5F;
                if (std::abs(c.x - mid.x) > 1.0F || std::abs(c.y - mid.y) > 1.0F) {
                    wrong = "the lair's link leaves its cell at (" + std::to_string(c.x) + ", " + std::to_string(c.y) + ")";
                }
                view->fit_to_view();
            }
        }
        expect(wrong.empty(), "N0 kind '" + key + "': m" + num(m->id) + " '" + to_godot(own_head(v, t, *m)) +
                                  "', its lair si" + num(lair->id) + " at (" + num(lair->x) + ", " + num(lair->y) +
                                  ") a link that centres the map" + (held ? ", hover '" + to_godot(text) + "'" : godot::String()) +
                                  (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    }

    // N1: the first monster_moved.
    {
        const wh::KindDef* moved = v.catalogue().find("monster_moved");
        const wh::HistoryView::Event* e = nullptr;
        for (const wh::HistoryView::Event& x : v.events()) {
            if (moved != nullptr && x.row.kind == moved->id && e == nullptr) {
                e = &x;
            }
        }
        const wd::MonsterRow* m = e != nullptr ? monster_of(t, role_of(v, *e, "monster")) : nullptr;
        const wd::SiteRow* lair = e != nullptr ? site_of(t, role_of(v, *e, "lair")) : nullptr;
        const wd::SiteRow* former = e != nullptr ? site_of(t, role_of(v, *e, "former")) : nullptr;
        if (e == nullptr) {
            expect(!options.expect_monster_moved, godot::String("N1 no monster_moved") +
                                                      (options.expect_monster_moved ? " (--expect-monster-moved)" : " (note)"));
        } else if (m == nullptr || lair == nullptr || former == nullptr) {
            expect(false, "N1 e" + num(e->row.id) + ": a participant is missing from the tables");
        } else {
            std::string wrong;
            const std::int64_t year = e->row.year;
            const godot::Dictionary detail = model->get_event_detail(e->row.id);
            const godot::Array parts = detail.get("participants", godot::Array());
            const auto part = [&parts](const char* role) {
                for (int64_t i = 0; i < parts.size(); ++i) {
                    const godot::Dictionary p = parts[i];
                    if (to_utf8(p["role"]) == role) {
                        return to_utf8(p["target"]);
                    }
                }
                return std::string();
            };
            for (const auto& [role, want] : {std::pair<const char*, std::string>{"monster", "m" + std::to_string(m->id)},
                                             std::pair<const char*, std::string>{"lair", "si" + std::to_string(lair->id)},
                                             std::pair<const char*, std::string>{"former", "si" + std::to_string(former->id)}}) {
                if (wrong.empty() && (part(role) != want || !model->can_follow_link(to_godot(want)))) {
                    wrong = std::string("the participant '") + role + "' is '" + part(role) + "', expected the link " + want;
                }
            }
            if (wrong.empty() && (former->ending != 10 || former->ended_year.value_or(-1) != year)) {
                wrong = "the former lair si" + std::to_string(former->id) + " has ending " + std::to_string(former->ending);
            }
            const std::string former_line = wrong.empty() ? own_lair_line(*former, *m) : std::string();
            if (wrong.empty() && former_line.find("left in " + std::to_string(year)) == std::string::npos) {
                wrong = "the expected line '" + former_line + "' lacks the event's year";
            }
            if (wrong.empty()) {
                wrong = block_problem(*m);
            }
            // The m link selects the monster and the pane shows its entry.
            if (wrong.empty() && !(model->follow_link(to_godot("m" + std::to_string(m->id))) &&
                                   int64_t(model->get_selection()["entity_type"]) == 8 &&
                                   int64_t(model->get_selection()["entity_id"]) == m->id)) {
                wrong = "the link m" + std::to_string(m->id) + " does not select the monster";
            }
            if (wrong.empty()) {
                const std::string shown = to_utf8(screen.browser_detail()->get_parsed_text());
                if (shown.find(former_line) == std::string::npos || shown.find(own_lair_line(*lair, *m)) == std::string::npos) {
                    wrong = "the pane lacks '" + former_line + "' or the new lair's line";
                }
            }
            // The hovers at the event's year and the year before.
            if (wrong.empty()) {
                model->set_year(year);
                const std::string at_former = hover(*former);
                const std::string at_lair = hover(*lair);
                const bool lair_held = !lair->ended_year || *lair->ended_year > year;
                if (at_former.find(own_former_text(*former, *m)) == std::string::npos) {
                    wrong = "the former lair's hover in " + std::to_string(year) + " is '" + at_former + "'";
                } else if (lair_held && at_lair.find(lair->name + " (lair of " + m->name + ")") == std::string::npos) {
                    wrong = "the new lair's hover in " + std::to_string(year) + " is '" + at_lair + "'";
                }
                if (wrong.empty() && year > 0 && former->origin_year < year) {
                    model->set_year(year - 1);
                    const std::string before = hover(*former);
                    if (before.find(former->name + " (lair of " + m->name + ")") == std::string::npos ||
                        before.find("former lair") != std::string::npos) {
                        wrong = "the former lair's hover in " + std::to_string(year - 1) + " is '" + before + "'";
                    }
                }
            }
            // The timeline gives the lair open at the year.
            if (wrong.empty()) {
                try {
                    const std::int64_t now = own->timeline.monster_at(m->id, year).lair_site;
                    const std::int64_t before =
                        year > 0 && former->origin_year < year ? own->timeline.monster_at(m->id, year - 1).lair_site : former->id;
                    if (now != lair->id || before != former->id) {
                        wrong = "monster_at gives si" + std::to_string(now) + " in " + std::to_string(year) + " and si" +
                                std::to_string(before) + " the year before";
                    }
                } catch (const std::exception& x) {
                    wrong = x.what();
                }
            }
            expect(wrong.empty(), "N1 e" + num(e->row.id) + " (" + num(year) + "): m" + num(m->id) + " " + to_godot(m->name) +
                                      " moved from si" + num(former->id) + " to si" + num(lair->id) +
                                      "; the three participants are links, the entry reads '" + to_godot(former_line) +
                                      "', the hovers and the timeline follow the year" +
                                      (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }

    // N2: the first raid that laid a wasting.
    {
        const wh::KindDef* raid = v.catalogue().find("monster_raid");
        const wh::HistoryView::Event* e = nullptr;
        for (const wh::HistoryView::Event& x : v.events()) {
            if (raid != nullptr && x.row.kind == raid->id && e == nullptr && value_of(v, x, "curse") > 0) {
                e = &x;
            }
        }
        if (e == nullptr) {
            expect(!options.expect_wasting,
                   godot::String("N2 no raid with a wasting") + (options.expect_wasting ? " (--expect-wasting)" : " (note)"));
        } else {
            std::string wrong;
            const std::int64_t curse = value_of(v, *e, "curse");
            // The clause stands before the literal "; " since the critic round
            // (impl notes 10.6), in a clause of its own, so the report writer
            // spells a count of 2 to 9 (P3-04 r19 22.1).
            static const char* const small[] = {"two", "three", "four", "five", "six", "seven", "eight", "nine"};
            const std::string count = curse >= 2 && curse <= 9 ? std::string(small[curse - 2]) : std::to_string(curse);
            std::string clause = curse == 1 ? ", and a wasting lay on the land for a year; "
                                            : ", and a wasting lay on the land for " + count + " years; ";
            const godot::Dictionary detail = model->get_event_detail(e->row.id);
            const std::string sentence = to_utf8(godot::Dictionary(detail.get("sentence", godot::Dictionary())).get("text", godot::String()));
            const std::string digits = ", and a wasting lay on the land for " + std::to_string(curse) + " years; ";
            if (curse > 1 && sentence.find(clause) == std::string::npos && sentence.find(digits) != std::string::npos) {
                clause = digits;  // a sentence whose writer does not spell
            }
            if (sentence.find(clause) == std::string::npos || sentence.back() != '.') {
                wrong = "the sentence '" + sentence + "' does not hold '" + clause + "' or does not end with a full stop";
            }
            bool value = false;
            const godot::Array values = detail.get("values", godot::Array());
            for (int64_t i = 0; i < values.size(); ++i) {
                const godot::Dictionary r = values[i];
                value = value || (to_utf8(r["key"]) == "curse" && int64_t(r["value"]) == curse);
            }
            if (wrong.empty() && !value) {
                wrong = "the detail's values lack curse = " + std::to_string(curse);
            }
            if (wrong.empty() && !model->select_event(e->row.id)) {
                wrong = "select_event refused the event";
            }
            if (wrong.empty()) {
                const std::string shown = to_utf8(screen.browser_detail()->get_parsed_text());
                if (shown.find(clause) == std::string::npos || shown.find("curse = " + std::to_string(curse)) == std::string::npos) {
                    wrong = "the pane lacks the clause or 'curse = " + std::to_string(curse) + "'";
                }
            }
            expect(wrong.empty(), "N2 e" + num(e->row.id) + ": '" + to_godot(sentence) + "', curse = " + num(curse) +
                                      " in the detail and the pane" + (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }
    model->clear_selection();
    model->set_year(start_year);
}

}  // namespace unmapped
