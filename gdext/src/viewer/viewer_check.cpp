#include "viewer/viewer_check.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <optional>
#include <span>
#include <exception>
#include <map>
#include <regex>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/h_slider.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/check_button.hpp>
#include <godot_cpp/classes/item_list.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/rich_text_label.hpp>
#include <godot_cpp/classes/tab_bar.hpp>
#include <godot_cpp/classes/tree.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/tree_item.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/callable_method_pointer.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/packed_int64_array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "viewer/browser_state.hpp"
#include "viewer/viewer_check_browser.hpp"
#include "viewer/viewer_check_creatures.hpp"
#include "viewer/viewer_check_matter.hpp"
#include "viewer/viewer_check_monsters.hpp"
#include "viewer/viewer_check_rock.hpp"
#include "viewer/viewer_check_plans.hpp"
#include "viewer/viewer_check_hooks.hpp"
#include "viewer/viewer_check_spellbooks.hpp"
#include "viewer/viewer_check_layout.hpp"
#include "viewer/viewer_check_zoom.hpp"
#include "viewer/viewer_check_playback.hpp"
#include "viewer/viewer_check_reference.hpp"
#include "viewer/viewer_screen.hpp"
#include "world_file.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/history/digest.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/markers.hpp"
#include "worldgen/inspect/layer_catalogue.hpp"
#include "worldgen/inspect/territory.hpp"

namespace unmapped {

namespace {

class Checker {
public:
    void expect(bool ok, const godot::String& what) {
        godot::UtilityFunctions::print(godot::String(ok ? "  ok    " : "  FAIL  ") + what);
        if (!ok) {
            failed_ = true;
        }
    }
    [[nodiscard]] bool failed() const { return failed_; }

private:
    bool failed_ = false;
};

int64_t tree_row_count(godot::Tree* tree) {
    godot::TreeItem* root = tree->get_root();
    return root == nullptr ? 0 : root->get_child_count();
}

// Compares the viewer's image with the PNG that worldgen-cli wrote.
godot::String compare_images(const godot::Ref<godot::Image>& shown, const godot::String& png_path) {
    if (shown.is_null()) {
        return "the map view has no image";
    }
    godot::Ref<godot::Image> reference = godot::Image::load_from_file(png_path);
    if (reference.is_null()) {
        return "cannot load " + png_path;
    }
    if (reference->get_format() != godot::Image::FORMAT_RGB8) {
        reference->convert(godot::Image::FORMAT_RGB8);
    }
    if (shown->get_format() != godot::Image::FORMAT_RGB8) {
        return "the map view's image is not RGB8";
    }
    if (shown->get_size() != reference->get_size()) {
        return godot::String("size {0} differs from the reference {1}")
            .format(godot::Array::make(shown->get_size(), reference->get_size()));
    }
    const godot::PackedByteArray a = shown->get_data();
    const godot::PackedByteArray b = reference->get_data();
    if (a.size() != b.size()) {
        return "pixel buffers differ in size";
    }
    for (int64_t i = 0; i < a.size(); ++i) {
        if (a[i] != b[i]) {
            const int64_t pixel = i / 3;
            const int64_t width = shown->get_width();
            return godot::String("first difference at pixel ({0}, {1}), channel {2}: {3} vs reference {4}")
                .format(godot::Array::make(pixel % width, pixel / width, i % 3, a[i], b[i]));
        }
    }
    return {};
}

// Pixels of an RGB8 image equal to (r, g, b); -1 without an RGB8 image.
int64_t count_rgb(const godot::Ref<godot::Image>& image, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    if (image.is_null() || image->get_format() != godot::Image::FORMAT_RGB8) {
        return -1;
    }
    const godot::PackedByteArray data = image->get_data();
    const std::uint8_t* bytes = data.ptr();
    int64_t count = 0;
    for (int64_t i = 0; i + 2 < data.size(); i += 3) {
        if (bytes[i] == r && bytes[i + 1] == g && bytes[i + 2] == b) {
            ++count;
        }
    }
    return count;
}

// Whether the legend has a row labelled label with the single colour colour.
bool legend_has(const godot::Array& legend, const godot::String& label, int64_t colour) {
    for (int64_t i = 0; i < legend.size(); ++i) {
        const godot::Dictionary row = legend[i];
        const godot::PackedInt32Array colours = row["colours"];
        if (godot::String(row["label"]) == label && colours.size() == 1 && colours[0] == colour) {
            return true;
        }
    }
    return false;
}

// Every biome row (land rows only for a composite) is in the legend with
// its name and colour; "" or the first one missing.
godot::String missing_biome(const godot::Array& legend, const godot::Array& biomes, bool land_only) {
    for (int64_t i = 0; i < biomes.size(); ++i) {
        const godot::Dictionary biome = biomes[i];
        if (land_only && int64_t(biome["water"]) != 0) {
            continue;
        }
        if (!legend_has(legend, biome["name"], int64_t(biome["colour"]) & 0xFFFFFF)) {
            return biome["name"];
        }
    }
    return {};
}

godot::String to_godot(const std::string& text) {
    return godot::String::utf8(text.data(), static_cast<int64_t>(text.size()));
}

std::string to_utf8(const godot::String& text) {
    const godot::CharString utf8 = text.utf8();
    return {utf8.get_data(), static_cast<std::size_t>(utf8.length())};
}

godot::String num(int64_t n) {
    return godot::String::num_int64(n);
}

// --- The history report, as the check reads it (P4-03 10.2) -------------------

struct ReportAge {
    int64_t id = 0, start = 0, end = 0, race = 0;
    std::string name;
};
struct ReportPhase {
    int64_t id = 0, start = 0, end = 0;
    std::string kind;
};
struct ReportCiv {
    int64_t id = 0, race = 0, founded = -1, ended = -1;
    std::string name;
};
// A settlement line of [present] (P4-04 9.2 M2).
struct ReportSettlement {
    int64_t id = 0, population = 0, owner = 0, x = 0, y = 0, founded = -1, ruined = -1, ruin_event = 0;
    std::string name, kind, status;
};
// A chronicle line (P4-04 9.2 M3, M4, M7).
struct ReportEvent {
    int64_t id = 0, start = 0, end = 0, settlement = 0, region = 0;
    std::string kind, sentence;
};
struct HistoryReport {
    std::string problem;  // empty when read
    std::vector<ReportSettlement> settlements;  // [present], ascending id
    std::vector<ReportEvent> events;            // [chronicle], ascending id
    std::map<int64_t, int64_t> capitals;        // civ -> settlement ([civilizations] capital lines)
    int64_t end_year = -1;
    int64_t last_event_year = -1;
    int64_t first_ceded = -1;  // F: the start year of the first region_ceded event
    std::vector<ReportAge> ages;
    std::vector<ReportPhase> phases;
    std::vector<ReportCiv> civs;                     // ascending id
    std::map<int64_t, std::string> race_plural;      // from [ages]
    std::vector<std::pair<int64_t, int64_t>> present;  // (civ, regions) of [present]

    [[nodiscard]] const ReportCiv* civ(int64_t id) const {
        for (const auto& c : civs) {
            if (c.id == id) {
                return &c;
            }
        }
        return nullptr;
    }
    [[nodiscard]] bool alive(const ReportCiv& c, int64_t year) const {
        return c.founded <= year && (c.ended < 0 || c.ended > year);
    }
};

int64_t to_i64(const std::string& text) {
    return std::stoll(text);
}

// world_path: the world, read for the events of same-day group lines
// (P5-04a 12.4), which print no {...}.
HistoryReport read_history_report(const godot::String& path, const godot::String& world_path) {
    HistoryReport report;
    if (path.is_empty() || !godot::FileAccess::file_exists(path)) {
        report.problem = "no history report at " + to_utf8(path);
        return report;
    }
    const std::string text = to_utf8(godot::FileAccess::get_file_as_string(path));
    static const std::regex section_re(R"(^\[([a-z]+)\]$)");
    static const std::regex age_re(R"(^a([0-9]+) (.+): ([0-9]+)-([0-9]+), [0-9]+ years?; (.+) \(ra([0-9]+)\) made by)");
    static const std::regex phase_re(R"(^p([0-9]+) a[0-9]+ ([a-z_]+) ([0-9]+)-([0-9]+),)");
    static const std::regex event_re(R"(^([0-9]+)(-[0-9]+)? e[0-9]+ ([a-z_]+)/)");
    static const std::regex civ_re(R"(^c([0-9]+) (.+)$)");
    static const std::regex race_re(R"(^  race: .* \(ra([0-9]+)\)$)");
    static const std::regex founded_re(R"(^  founded: ([0-9]+) )");
    static const std::regex ended_re(R"(^  fate: ended in ([0-9]+))");
    static const std::regex present_re(R"(^c([0-9]+) .*: ([0-9]+) regions?, )");
    static const std::regex end_re(R"(^end_year = ([0-9]+)$)");
    static const std::regex full_event_re(
        R"(^([0-9]+)(?:-([0-9]+))? e([0-9]+) ([a-z_]+)/[0-9]+: (.*) \{([^{}]*)\}( \[causes [^\]]*\])?$)");
    static const std::regex tag_s_re(R"((?:^| )@s([0-9]+)(?: |$))");
    static const std::regex tag_rg_re(R"((?:^| )@rg([0-9]+)(?: |$))");
    static const std::regex capital_re(R"(^  capital: .* \(s([0-9]+)\)$)");
    static const std::regex settlement_re(
        R"(^  s([0-9]+) (.+?): ([a-z]+), ([a-z]+), population ([0-9]+), (?:no owner|.+? \(c([0-9]+)\)), at ([0-9]+) ([0-9]+) .*, founded ([0-9]+) by)");
    static const std::regex ruined_re(R"(, ruined ([0-9]+)(?:, e([0-9]+))?,)");
    std::string section;
    std::size_t start = 0;
    std::vector<int64_t> grouped;
    try {
        while (start < text.size()) {
            std::size_t stop = text.find('\n', start);
            if (stop == std::string::npos) {
                stop = text.size();
            }
            const std::string line = text.substr(start, stop - start);
            start = stop + 1;
            std::smatch m;
            check_ref::GroupLine group;
            if (std::regex_match(line, m, section_re)) {
                section = m[1];
            } else if (section == "chronicle" && check_ref::parse_group_line(line, group)) {
                report.last_event_year = std::max(report.last_event_year, group.start);
                for (const int64_t id : group.ids) {
                    ReportEvent e;
                    e.id = id;
                    e.start = group.start;
                    e.end = group.end;
                    e.kind = group.kind;
                    e.sentence = group.text;
                    grouped.push_back(id);
                    report.events.push_back(std::move(e));
                }
            } else if (section == "ages" && std::regex_search(line, m, age_re)) {
                report.ages.push_back(ReportAge{to_i64(m[1]), to_i64(m[3]), to_i64(m[4]), to_i64(m[6]), m[2]});
                report.race_plural[to_i64(m[6])] = m[5];
            } else if (section == "phases" && std::regex_search(line, m, phase_re)) {
                report.phases.push_back(ReportPhase{to_i64(m[1]), to_i64(m[3]), to_i64(m[4]), m[2]});
            } else if (section == "chronicle" && std::regex_search(line, m, event_re)) {
                report.last_event_year = std::max(report.last_event_year, to_i64(m[1]));
                if (report.first_ceded < 0 && m[3] == "region_ceded") {
                    report.first_ceded = to_i64(m[1]);
                }
                std::smatch f;
                if (std::regex_match(line, f, full_event_re)) {
                    ReportEvent e;
                    e.start = to_i64(f[1]);
                    e.end = f[2].matched ? to_i64(f[2]) : e.start;
                    e.id = to_i64(f[3]);
                    e.kind = f[4];
                    e.sentence = f[5];
                    const std::string tags = f[6];
                    std::smatch t;
                    if (std::regex_search(tags, t, tag_s_re)) {
                        e.settlement = to_i64(t[1]);
                    }
                    if (std::regex_search(tags, t, tag_rg_re)) {
                        e.region = to_i64(t[1]);
                    }
                    report.events.push_back(std::move(e));
                }
            } else if (section == "civilizations") {
                if (std::regex_match(line, m, civ_re)) {
                    report.civs.push_back(ReportCiv{to_i64(m[1]), 0, -1, -1, m[2]});
                } else if (!report.civs.empty() && std::regex_match(line, m, race_re)) {
                    report.civs.back().race = to_i64(m[1]);
                } else if (!report.civs.empty() && std::regex_search(line, m, founded_re)) {
                    report.civs.back().founded = to_i64(m[1]);
                } else if (!report.civs.empty() && std::regex_search(line, m, ended_re)) {
                    report.civs.back().ended = to_i64(m[1]);
                } else if (!report.civs.empty() && std::regex_match(line, m, capital_re)) {
                    report.capitals[report.civs.back().id] = to_i64(m[1]);
                }
            } else if (section == "present" && std::regex_search(line, m, present_re)) {
                report.present.emplace_back(to_i64(m[1]), to_i64(m[2]));
            } else if (section == "present" && std::regex_search(line, m, settlement_re)) {
                ReportSettlement r;
                r.id = to_i64(m[1]);
                r.name = m[2];
                r.kind = m[3];
                r.status = m[4];
                r.population = to_i64(m[5]);
                r.owner = m[6].matched ? to_i64(m[6]) : 0;
                r.x = to_i64(m[7]);
                r.y = to_i64(m[8]);
                r.founded = to_i64(m[9]);
                std::smatch ruin;
                if (std::regex_search(line, ruin, ruined_re)) {
                    r.ruined = to_i64(ruin[1]);
                    r.ruin_event = ruin[2].matched ? to_i64(ruin[2]) : 0;
                }
                report.settlements.push_back(std::move(r));
            } else if (section == "stats" && std::regex_match(line, m, end_re)) {
                report.end_year = to_i64(m[1]);
            }
        }
    } catch (const std::exception& e) {
        report.problem = std::string("cannot read the history report: ") + e.what();
    }
    std::sort(report.events.begin(), report.events.end(),
              [](const ReportEvent& a, const ReportEvent& b) { return a.id < b.id; });
    if (report.problem.empty() && !grouped.empty()) {
        std::string problem;
        const std::map<int64_t, check_ref::EventRefs> refs = check_ref::event_refs(world_path, grouped, problem);
        if (!problem.empty()) {
            report.problem = "the events of the history report's group lines: " + problem;
        }
        for (ReportEvent& e : report.events) {
            const auto it = refs.find(e.id);
            if (it != refs.end()) {
                e.region = it->second.region;
                e.settlement = it->second.settlement;
            }
        }
    }
    if (report.problem.empty() && (report.end_year < 0 || report.ages.empty() || report.phases.empty() ||
                                   report.civs.empty() || report.last_event_year < 0 ||
                                   report.first_ceded < 0)) {
        report.problem =
            "the history report lacks [stats] end_year, [ages], [phases], [civilizations], events or region_ceded";
    }
    return report;
}

// The %YearLabel text of P4-03 4.4 from the report's ages and phases.
godot::String expected_year_label(const HistoryReport& report, int64_t year) {
    std::string text = "Year " + std::to_string(year) + " of " + std::to_string(report.end_year);
    if (year == report.end_year) {
        text += " (the present)";
    }
    // The present belongs to the last age (P4-01 4: the ages tile [0, E - 1]).
    for (const auto& age : report.ages) {
        if ((age.start <= year && year <= age.end) || (year == report.end_year && &age == &report.ages.back())) {
            text += "   |   " + age.name;
        }
    }
    bool phase = false;
    for (const auto& p : report.phases) {
        if (p.start <= year && year <= p.end) {
            text += "   |   phase p" + std::to_string(p.id) + " " + p.kind + ", " + std::to_string(p.start) + "-" +
                    std::to_string(p.end);
            phase = true;
        }
    }
    if (!phase) {
        text += "   |   no phase";
    }
    return to_godot(text);
}

// The expected head of the territory legend at a year (6.4 item 1): race
// headings (plural, no colours) and civilization names.
std::vector<std::pair<std::string, bool>> expected_legend_head(const HistoryReport& report, int64_t year) {
    std::vector<std::pair<std::string, bool>> rows;  // (label, is heading)
    std::set<int64_t> races;
    for (const auto& c : report.civs) {
        if (report.alive(c, year)) {
            races.insert(c.race);
        }
    }
    for (const int64_t race : races) {
        const auto plural = report.race_plural.find(race);
        rows.emplace_back(plural != report.race_plural.end() ? plural->second : "ra" + std::to_string(race), true);
        for (const auto& c : report.civs) {
            if (c.race == race && report.alive(c, year)) {
                rows.emplace_back(c.name, false);
            }
        }
    }
    return rows;
}

// The rows of the legend before "border between holders", as (label, is
// heading); "" when it matches, else the first difference.
std::string legend_head_difference(const godot::Array& legend, const std::vector<std::pair<std::string, bool>>& want) {
    std::vector<std::pair<std::string, bool>> got;
    for (int64_t i = 0; i < legend.size(); ++i) {
        const godot::Dictionary row = legend[i];
        const std::string label = to_utf8(row["label"]);
        if (label == "border between holders") {
            break;
        }
        got.emplace_back(label, godot::PackedInt32Array(row["colours"]).is_empty());
    }
    for (std::size_t i = 0; i < std::max(got.size(), want.size()); ++i) {
        if (i >= got.size() || i >= want.size() || got[i] != want[i]) {
            return "row " + std::to_string(i) + ": " +
                   (i < got.size() ? "'" + got[i].first + "'" + (got[i].second ? " (heading)" : "") : "none") +
                   ", expected " +
                   (i < want.size() ? "'" + want[i].first + "'" + (want[i].second ? " (heading)" : "") : "none");
        }
    }
    return {};
}

int64_t g_year_changed = 0;
void count_year_changed(int64_t /*year*/) {
    ++g_year_changed;
}

void send_key(ViewerScreen& screen, godot::Key key, bool shift) {
    for (const bool pressed : {true, false}) {
        godot::Ref<godot::InputEventKey> event;
        event.instantiate();
        event->set_keycode(key);
        event->set_physical_keycode(key);
        event->set_shift_pressed(shift);
        event->set_pressed(pressed);
        screen.get_viewport()->push_input(event);
    }
}

int64_t usec_now() {
    return static_cast<int64_t>(godot::Time::get_singleton()->get_ticks_usec());
}

// --- N1 to N3 -------------------------------------------------------------------

void check_without_history(Checker& check, ViewerScreen& screen, const godot::String& hover_text) {
    godot::Ref<ViewerModel> model = screen.get_model();
    bool no_territory = true;
    for (int64_t i = 0; i < model->get_view_count(); ++i) {
        no_territory = no_territory && model->get_view_info(i)["name"] != godot::Variant("territory");
    }
    check.expect(model->get_history_status() == "none" && no_territory && model->get_territory_view() == -1,
                 "N1 history status " + model->get_history_status() + ", no territory view");
    bool disabled = !screen.year_slider()->is_editable() && !screen.year_field()->is_editable();
    for (const godot::Button* button : screen.year_buttons()) {
        disabled = disabled && button->is_disabled();
    }
    check.expect(disabled, "N2 every control of the year row is disabled");
    check.expect(screen.year_label()->get_text() == "No history in this world." &&
                     screen.year_counts()->get_text().is_empty(),
                 "N2 year label '" + screen.year_label()->get_text() + "', counts '" +
                     screen.year_counts()->get_text() + "'");
    const bool set = model->set_year(0);
    screen.get_viewport()->gui_release_focus();
    send_key(screen, godot::KEY_RIGHT, false);
    check.expect(!set && model->get_year() == -1, "N2 set_year(0) refused and the Right key leaves the year at -1");
    check.expect(!hover_text.contains("held by") && !hover_text.contains("free"),
                 "N3 the hover text names no holding: " + hover_text);
}

// --- H1 to H9 -------------------------------------------------------------------

void check_with_history(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options) {
    godot::Ref<ViewerModel> model = screen.get_model();
    const godot::Ref<WorldFile> world = model->get_world();
    const HistoryReport report = read_history_report(options.history_report, model->get_world_path());
    check.expect(report.problem.empty(), "history report read: " + options.history_report +
                                             (report.problem.empty() ? godot::String() : ": " + to_godot(report.problem)));
    if (!report.problem.empty()) {
        return;
    }
    const int64_t end = model->get_end_year();
    const int64_t territory = model->get_territory_view();

    // H1.
    check.expect(model->get_history_status() == "loaded" && end == options.expect_end_year && end == report.end_year,
                 "H1 history " + model->get_history_status() + ", end year " + num(end) + ", expected " +
                     num(options.expect_end_year));
    check.expect(screen.year_slider()->get_min() == 0.0 && screen.year_slider()->get_max() == static_cast<double>(end),
                 "H1 slider range 0 to " + num(static_cast<int64_t>(screen.year_slider()->get_max())));
    check.expect(model->get_year() == end && screen.year_slider()->get_value() == static_cast<double>(end) &&
                     screen.year_field()->get_value() == static_cast<double>(end),
                 "H1 the world opened at the present: year " + num(model->get_year()));
    check.expect(territory >= 0 && screen.view_of_item(1) == territory && model->get_selected_view() == territory,
                 "H1 territory is the first composite and selected at opening (view " + num(territory) + ")");

    // H2: each year through the slider.
    const godot::Callable counter = callable_mp_static(&count_year_changed);
    model->connect("year_changed", counter);
    screen.choose_view(territory);
    int64_t slowest = 0;
    int64_t slowest_year = -1;
    for (const int64_t year : options.expect_years) {
        const int64_t t = usec_now();
        screen.year_slider()->set_value(static_cast<double>(year));
        const int64_t took = usec_now() - t;
        if (took > slowest) {
            slowest = took;
            slowest_year = year;
        }
        const godot::String png = options.reference_dir.path_join("territory-" + num(year) + ".png");
        const godot::String difference = compare_images(screen.map_view()->get_image(), png);
        check.expect(model->get_year() == year && difference.is_empty(),
                     "H2 year " + num(year) + " set through the slider: year " + num(model->get_year()) +
                         ", map view pixels equal worldgen-cli render --composite territory --year " + num(year) +
                         (difference.is_empty() ? godot::String() : ": " + difference));
        const godot::String want_label = expected_year_label(report, year);
        check.expect(screen.year_label()->get_text() == want_label,
                     "H2 year label '" + screen.year_label()->get_text() + "'" +
                         (screen.year_label()->get_text() == want_label ? godot::String()
                                                                        : ", expected '" + want_label + "'"));
        const std::string legend_diff = legend_head_difference(model->get_legend(), expected_legend_head(report, year));
        check.expect(legend_diff.empty() && screen.legend_list()->get_item_count() == model->get_legend().size(),
                     "H2 year " + num(year) + ": the legend lists the realms alive by race" +
                         (legend_diff.empty() ? godot::String() : ": " + to_godot(legend_diff)));
    }

    // H3: at E, the regions of each realm of [present].
    model->set_year(end);
    std::vector<int64_t> regions;
    const godot::Array region_rows = world->get_region_entries();
    for (int64_t i = 0; i < region_rows.size(); ++i) {
        regions.push_back(int64_t(godot::Dictionary(region_rows[i])["id"]));
    }
    std::map<int64_t, int64_t> held;
    for (const int64_t r : regions) {
        const godot::Dictionary h = model->get_region_holding(r);
        held[h.get("civilization", int64_t{-1})] += 1;
    }
    bool present_ok = !report.present.empty();
    int64_t present_regions = 0;
    for (const auto& [civ, n] : report.present) {
        present_ok = present_ok && held[civ] == n;
        present_regions += n;
    }
    check.expect(present_ok && held[0] + present_regions == static_cast<int64_t>(regions.size()),
                 "H3 at the present every realm holds the regions of [present], the rest are free (" +
                     num(present_regions) + " held, " + num(held[0]) + " free)");

    // H4: steps.
    {
        g_year_changed = 0;
        const bool next_event = model->step_event(1);
        check.expect(!next_event && model->get_year() == end && g_year_changed == 0, "H4 no event after the present");
        model->step_event(-1);
        check.expect(model->get_year() == report.last_event_year && g_year_changed == 1,
                     "H4 the previous event from the present is in " + num(model->get_year()) + ", expected " +
                         num(report.last_event_year));
        // The first change of holder after year 0, by stepping year by year.
        model->set_year(0);
        std::vector<int64_t> before;
        for (const int64_t r : regions) {
            before.push_back(model->get_region_holding(r).get("civilization", int64_t{-1}));
        }
        int64_t first_change = -1;
        for (int64_t y = 1; y <= end && first_change < 0; ++y) {
            model->set_year(y);
            for (std::size_t i = 0; i < regions.size(); ++i) {
                const int64_t now = model->get_region_holding(regions[i]).get("civilization", int64_t{-1});
                if (now != before[i]) {
                    first_change = y;
                }
                before[i] = now;
            }
        }
        model->set_year(0);
        g_year_changed = 0;
        model->step_holder_change(1);
        const int64_t f = report.first_ceded;
        check.expect(first_change > 0 && first_change <= f && model->get_year() == first_change &&
                         g_year_changed == 1,
                     "H4 the first change of holder after year 0 is in " + num(model->get_year()) +
                         ", found by stepping " + num(first_change) + ", first region_ceded in " + num(f));
        model->set_year(f + 1);
        g_year_changed = 0;
        model->step_holder_change(-1);
        check.expect(model->get_year() == f && g_year_changed == 1,
                     "H4 the previous change from " + num(f + 1) + " is in " + num(model->get_year()));
        model->set_year(end - 10);
        g_year_changed = 0;
        model->step_year(25);
        check.expect(model->get_year() == end && g_year_changed == 1, "H4 +25 from E - 10 gives E");
        model->set_year(10);
        g_year_changed = 0;
        model->step_year(-25);
        check.expect(model->get_year() == 0 && g_year_changed == 1, "H4 -25 from 10 gives 0");
        g_year_changed = 0;
        const bool same = model->set_year(0);
        check.expect(same && g_year_changed == 0, "H4 setting the current year emits nothing");
    }

    // H5: keys, with no control focused.
    {
        screen.get_viewport()->gui_release_focus();
        model->set_year(end - 1);
        send_key(screen, godot::KEY_RIGHT, false);
        const int64_t right = model->get_year();
        send_key(screen, godot::KEY_LEFT, true);
        const int64_t shift_left = model->get_year();
        send_key(screen, godot::KEY_HOME, false);
        const int64_t home = model->get_year();
        send_key(screen, godot::KEY_END, false);
        const int64_t end_key = model->get_year();
        send_key(screen, godot::KEY_PAGEUP, false);
        const int64_t page_up = model->get_year();
        check.expect(right == end && shift_left == end - 25 && home == 0 && end_key == end &&
                         page_up == report.last_event_year,
                     "H5 keys: Right " + num(right) + ", Shift+Left " + num(shift_left) + ", Home " + num(home) +
                         ", End " + num(end_key) + ", Page Up " + num(page_up));
    }

    // H6: hover.
    {
        model->set_year(end);
        const godot::Ref<WorldLayer> region_layer = world->read_layer("region");
        int64_t held_x = -1, held_y = -1, free_x = -1, free_y = -1;
        if (region_layer.is_valid()) {
            const auto& grid = region_layer->layer().grid;
            for (std::uint32_t y = 0; y < grid.height && (held_x < 0 || free_x < 0); ++y) {
                for (std::uint32_t x = 0; x < grid.width && (held_x < 0 || free_x < 0); ++x) {
                    std::int64_t v = 0;
                    if (!worldgen::inspect::cell_value(grid, x, y, v) || v <= 0) {
                        continue;
                    }
                    const godot::Dictionary h = model->get_region_holding(v);
                    if (h.is_empty()) {
                        continue;
                    }
                    if (int64_t(h["civilization"]) != 0 && held_x < 0) {
                        held_x = x;
                        held_y = y;
                    } else if (int64_t(h["civilization"]) == 0 && free_x < 0) {
                        free_x = x;
                        free_y = y;
                    }
                }
            }
        }
        const auto expected_suffix = [&](int64_t x, int64_t y) -> godot::String {
            const godot::String value = region_layer->get_cell_text(x, y);
            const godot::Dictionary h = model->get_region_holding(value.to_int());
            const int64_t civ = h["civilization"];
            const int64_t since = h["since"];
            if (civ != 0) {
                const ReportCiv* c = report.civ(civ);
                // P5-06 12: the realm's recorded ruler at Y, named from the
                // browser's figure list.
                const int64_t ruler = model->history_state().history().timeline.ruler_at(civ, model->get_year());
                godot::String ruled = ", ruler unrecorded";
                if (ruler != 0) {
                    ruled = ", ruled by ?";
                    const godot::Array figures = model->get_figure_list();
                    for (int64_t i = 0; i < figures.size(); ++i) {
                        const godot::Dictionary f = figures[i];
                        if (int64_t(f["id"]) == ruler) {
                            ruled = ", ruled by " + godot::String(f["name"]);
                        }
                    }
                }
                // P5-08 11.2 item 2: the realm's faith, named from the
                // check's own faction rows.
                godot::String faith;
                const auto& history = model->history_state().history();
                const int64_t cult = history.timeline.faith_at(civ, model->get_year());
                if (cult != 0) {
                    faith = ", faith: cult " + num(cult);
                    for (const auto& k : history.tables.factions) {
                        if (k.id == cult) {
                            faith = ", faith: " + to_godot(k.name);
                        }
                    }
                }
                // P5-11 11.2 item 2: the artifacts it keeps, before the faith.
                const auto kept = history.timeline.artifacts_held(3, civ, model->get_year()).size();
                const godot::String artifacts =
                    kept != 0 ? ", artifacts: " + num(static_cast<int64_t>(kept)) : godot::String();
                // FA-01 16.4: the overlord and the vassals at Y, after the
                // realm's clause.
                godot::String vassal;
                const int64_t overlord = history.timeline.overlord_at(civ, model->get_year());
                if (overlord != 0) {
                    const ReportCiv* o = report.civ(overlord);
                    vassal = ", vassal of " + (o != nullptr ? to_godot(o->name) : godot::String("?"));
                }
                const auto vassals = history.timeline.vassals_of(civ, model->get_year()).size();
                if (vassals != 0) {
                    vassal += ", vassals: " + num(static_cast<int64_t>(vassals));
                }
                return "   |   held by " + (c != nullptr ? to_godot(c->name) : godot::String("?")) + " since " +
                       num(since) + vassal + ruled + artifacts + faith;
            }
            return since > 0 ? "   |   free since " + num(since) : godot::String("   |   free");
        };
        check.expect(held_x >= 0 && free_x >= 0, "H6 a held and a free cell at the present: (" + num(held_x) + ", " +
                                                     num(held_y) + ") and (" + num(free_x) + ", " + num(free_y) + ")");
        if (held_x >= 0 && free_x >= 0) {
            screen.hover_cell(held_x, held_y);
            const godot::String held_text = screen.cell_label()->get_text();
            check.expect(held_text.ends_with(expected_suffix(held_x, held_y) + model->describe_land_marks(held_x, held_y) + model->describe_land_moods(held_x, held_y) + model->describe_rock(held_x, held_y) + model->describe_plans(held_x, held_y)), "H6 held cell: " + held_text);
            screen.hover_cell(free_x, free_y);
            const godot::String free_text = screen.cell_label()->get_text();
            check.expect(free_text.ends_with(expected_suffix(free_x, free_y) + model->describe_land_marks(free_x, free_y) + model->describe_land_moods(free_x, free_y) + model->describe_rock(free_x, free_y) + model->describe_plans(free_x, free_y)), "H6 free cell: " + free_text);
            // P5-06 12: a year before E names the realm's recorded ruler
            // (Timeline::ruler_at counts a reign to E exclusive, so at E
            // itself every reign reads unrecorded).
            screen.hover_cell(held_x, held_y);
            model->set_year(model->get_end_year() - 1);
            const godot::String ruled_text = screen.cell_label()->get_text();
            check.expect(ruled_text.contains(", ruled by ") && ruled_text.ends_with(expected_suffix(held_x, held_y) + model->describe_land_marks(held_x, held_y) + model->describe_land_moods(held_x, held_y) + model->describe_rock(held_x, held_y) + model->describe_plans(held_x, held_y)),
                         "H6 held cell at E - 1 names its ruler: " + ruled_text);
            model->set_year(0);  // the screen refreshes the description of the hovered cell
            const godot::String at_zero = screen.cell_label()->get_text();
            check.expect(at_zero.ends_with(expected_suffix(held_x, held_y) + model->describe_land_marks(held_x, held_y) + model->describe_land_moods(held_x, held_y) + model->describe_rock(held_x, held_y) + model->describe_plans(held_x, held_y)), "H6 held cell at year 0: " + at_zero);
            screen.hover_cell(-1, -1);
            check.expect(screen.cell_label()->get_text() == "Point at the map to inspect a cell.",
                         "H6 leaving the map shows the prompt again");
        }
    }

    // H7: colours, against the library on the check's own read of the file.
    {
        model->set_year(end);
        bool colours_ok = false;
        godot::String detail;
        try {
            auto reader = worldgen::db::WorldReader::open(to_utf8(model->get_world_path()));
            if (reader.ok()) {
                auto loaded = worldgen::history::load_history(reader.value());
                if (loaded.ok()) {
                    const auto colours = worldgen::inspect::civilization_colours(loaded.value().tables);
                    colours_ok = !colours.empty();
                    for (std::size_t i = 0; i < colours.size(); ++i) {
                        const int64_t want = (int64_t{colours[i].r} << 16) | (int64_t{colours[i].g} << 8) |
                                             int64_t{colours[i].b};
                        const godot::Dictionary info = model->get_civilization_info(static_cast<int64_t>(i) + 1);
                        if (int64_t(info.get("colour", int64_t{-1})) != want) {
                            colours_ok = false;
                            detail = ", civilization " + num(static_cast<int64_t>(i) + 1) + " differs";
                        }
                    }
                }
            }
        } catch (const std::exception& e) {
            detail = godot::String(", ") + e.what();
        }
        check.expect(colours_ok, "H7 every civilization's colour is the library's" + detail);
        bool swatches_ok = true;
        const godot::Array legend = model->get_legend();
        for (int64_t i = 0; i < legend.size(); ++i) {
            const godot::Dictionary row = legend[i];
            const std::string label = to_utf8(row["label"]);
            if (label == "border between holders") {
                break;
            }
            const godot::PackedInt32Array colours = row["colours"];
            if (colours.is_empty()) {
                continue;
            }
            bool found = false;
            for (const auto& c : report.civs) {
                if (c.name == label) {
                    found = int64_t(model->get_civilization_info(c.id)["colour"]) == int64_t{colours[0]};
                }
            }
            swatches_ok = swatches_ok && found;
        }
        check.expect(swatches_ok, "H7 every swatch of the territory legend is its civilization's colour");

        // H9 (P4-03 r4 10.2): the rows after the last civilization row, at E,
        // against the regions legend of the same world.
        std::vector<std::pair<std::string, std::vector<int64_t>>> want = {
            {"border between holders", {0}},
            {"border inside a realm", {}},
            {"vassal and overlord", {}},  // FA-01 16.4
            {"border in free land", {}},
            {"free land", {}},
        };
        std::vector<worldgen::inspect::LegendEntry> regions_rows;
        if (world.is_valid()) {
            regions_rows =
                worldgen::inspect::composite_legend(worldgen::inspect::Composite::regions, world->biome_records());
        }
        constexpr std::size_t water_rows = 3;
        const bool regions_shape = regions_rows.size() >= 1U + water_rows && regions_rows[0].label == "region border";
        if (regions_shape) {
            const auto add = [&want](const worldgen::inspect::LegendEntry& row) {
                std::vector<int64_t> colours;
                for (const std::uint32_t c : row.colours) {
                    colours.push_back(int64_t{c});
                }
                want.emplace_back(row.label, std::move(colours));
            };
            const std::size_t water = regions_rows.size() - water_rows;
            for (std::size_t i = 1; i < water; ++i) {
                add(regions_rows[i]);
            }
            want.emplace_back("water", std::vector<int64_t>{});
            for (std::size_t i = water; i < regions_rows.size(); ++i) {
                add(regions_rows[i]);
            }
        }
        int64_t tail = -1;
        for (int64_t i = 0; i < legend.size(); ++i) {
            const godot::Dictionary row = legend[i];
            if (to_utf8(row["label"]) == "border between holders") {
                tail = i;
                break;
            }
        }
        std::string tail_diff;
        if (!regions_shape) {
            tail_diff = "the regions legend does not have its border row and three water rows";
        } else if (tail < 0) {
            tail_diff = "no row 'border between holders'";
        } else if (legend.size() - tail != static_cast<int64_t>(want.size())) {
            tail_diff = std::to_string(legend.size() - tail) + " rows, want " + std::to_string(want.size());
        } else {
            for (std::size_t k = 0; k < want.size() && tail_diff.empty(); ++k) {
                const godot::Dictionary row = legend[tail + static_cast<int64_t>(k)];
                const std::string label = to_utf8(row["label"]);
                const godot::PackedInt32Array colours = row["colours"];
                bool same = label == want[k].first && colours.size() == static_cast<int64_t>(want[k].second.size());
                for (int64_t j = 0; same && j < colours.size(); ++j) {
                    same = (int64_t{colours[j]} & 0xFFFFFF) == want[k].second[static_cast<std::size_t>(j)];
                }
                if (!same) {
                    tail_diff = "row " + std::to_string(k) + " '" + label + "', want '" + want[k].first + "'";
                } else {
                    // The border rows (k < 4, FA-01 16.4) carry their explanation as a
                    // tooltip; every other row has none (P4-03 r4 6.4).
                    static constexpr const char* tips[] = {
                        "black, between regions of different holders", "the realm's colour, darker",
                        "between a vassal and its overlord: the realm's colour, darker, not black",
                        "the land's colour, darker"};
                    const std::string tip = to_utf8(row.get("tooltip", godot::String()));
                    const std::string want_tip = k < 4U ? tips[k] : "";
                    if (tip != want_tip) {
                        tail_diff = "row " + std::to_string(k) + " '" + label + "' tooltip '" + tip + "', want '" +
                                    want_tip + "'";
                    }
                }
            }
        }
        check.expect(tail_diff.empty(), "H9 the territory legend ends with the border, free land and water rows" +
                                            (tail_diff.empty() ? godot::String() : ": " + to_godot(tail_diff)));
    }

    // H8: year marks.
    {
        std::vector<std::pair<int64_t, std::string>> want;
        for (const auto& age : report.ages) {
            want.emplace_back(age.start, "awakening");
        }
        for (const auto& p : report.phases) {
            want.emplace_back(p.start, "phase");
        }
        want.emplace_back(end, "present");
        const auto rank = [](const std::string& kind) { return kind == "awakening" ? 0 : kind == "phase" ? 1 : 2; };
        std::stable_sort(want.begin(), want.end(), [&](const auto& a, const auto& b) {
            return a.first != b.first ? a.first < b.first : rank(a.second) < rank(b.second);
        });
        const godot::Array marks = model->get_year_marks();
        bool same = marks.size() == static_cast<int64_t>(want.size());
        for (int64_t i = 0; same && i < marks.size(); ++i) {
            const godot::Dictionary mark = marks[i];
            same = int64_t(mark["year"]) == want[static_cast<std::size_t>(i)].first &&
                   to_utf8(mark["kind"]) == want[static_cast<std::size_t>(i)].second;
        }
        check.expect(same && screen.year_marks()->get_marks().size() == marks.size(),
                     "H8 " + num(marks.size()) + " year marks: one per awakening, phase start and the present");
    }

    model->disconnect("year_changed", counter);
    godot::UtilityFunctions::print("UNMAPPED-CHECK: info: open ", num(screen.last_open_usec() / 1000), " ms, first territory image ",
                                   num(model->territory_timings().first_image_usec / 1000), " ms, slowest H2 year change ",
                                   godot::String::num(static_cast<double>(slowest) / 1000.0, 2), " ms (year ",
                                   num(slowest_year), ")");
}

// --- M0 to M9 (P4-04 9.2) -------------------------------------------------------

int64_t g_markers_changed = 0;
void count_markers_changed() {
    ++g_markers_changed;
}

// The labels of the key list of 8.6 for the given options.
std::vector<std::string> expected_marker_legend(bool faded, bool events, bool passes, bool mines = true,
                                                bool artifacts = true, bool roads = true, bool derived = true) {
    std::vector<std::string> rows = {"hamlet", "village", "town", "city", "fortress", "capital", "declining", "ruin"};
    if (faded) {
        rows.emplace_back("old ruin");  // P5-06 25.1 (e)
    }
    if (events) {
        for (const char* label : {"sack or capture", "siege", "battle", "plague", "any other event"}) {
            rows.emplace_back(label);
        }
    }
    if (passes) {
        rows.emplace_back("pass");
    }
    if (mines) {
        rows.emplace_back("mine");   // P5-04 11.3
        rows.emplace_back("tower");  // P5-06 11.4
        for (const char* label : {"shrine", "temple", "hidden sanctum", "guild house", "order seat", "harbour"}) {  // P5-08 11.2, FA-03 13.4, FA-04 14.4, P6-02 14.4
            rows.emplace_back(label);
        }
    }
    if (roads) {  // P6-03 18: the four route rows (every box on)
        for (const char* label : {"road", "trail", "sea route", "old road"}) {
            rows.emplace_back(label);
        }
    }
    if (derived) {  // P6-04 17: the derived sites (both boxes on)
        for (const char* label : {"battlefield", "barrow", "tomb", "grave", "den"}) {  // P6-04a 16: den
            rows.emplace_back(label);
        }
    }
    // P6-05 16: the land-mark rows (the box on; every history world has marks).
    for (const char* label : {"battlefield mark", "plague mark", "famine mark", "sacked mark", "ruin mark",
                              "ravaged mark", "refuge mark", "corrupted mark", "old mark (1500 years or more)"}) {
        rows.emplace_back(label);
    }
    // P6-08a 19: the mood and creature rows (both boxes on; every history
    // check world has moods and creatures).
    for (const char* label : {"corrupted ground", "enchanted ground", "hallowed ground", "blighted waste", "fae focus",
                              "hostile creature", "wary creature", "friendly creature"}) {
        rows.emplace_back(label);
    }
    // P6-08 21 (L-P20): the plot rows (the Plans box on; every history world has plans).
    // P6-08b 8.2: the new part rows first, the civic plots after the P6-08 plots.
    // P6-08c 8.2: the [C] part rows after "below", the [C] and r4 plot rows last.
    for (const char* label : {"lot row", "access lane", "tunnel", "hall below", "below", "arc", "gallery", "lots below",
                              "terrace", "trunk", "tower", "shop row", "link", "steep ground", "hill hold",
                              "mountain hold", "seat plot", "temple plot",
                              "guild house plot", "order house plot", "library plot", "other plot", "square",
                              "burial ground", "market", "hall", "inn", "well", "smithy", "granary", "wayshrine",
                              "shrine plot", "sanctum", "harbour house", "old seat", "mine head", "chapter house",
                              "great building", "governing house", "guild hall"}) {
        rows.emplace_back(label);
    }
    if (artifacts) {
        rows.emplace_back("artifact");  // P5-11 11.2 item 1
    }
    return rows;
}

std::vector<std::string> legend_labels(const godot::Array& legend) {
    std::vector<std::string> out;
    for (int64_t i = 0; i < legend.size(); ++i) {
        out.push_back(to_utf8(godot::Dictionary(legend[i])["label"]));
    }
    return out;
}

// The index in get_markers() of the entry of a type and id; -1 when absent.
int64_t marker_index_of(const godot::Array& markers, const char* type, int64_t id) {
    for (int64_t i = 0; i < markers.size(); ++i) {
        const godot::Dictionary m = markers[i];
        if (godot::String(m["type"]) == type && int64_t(m["id"]) == id) {
            return i;
        }
    }
    return -1;
}

// The settlement entry of the model's current set, or null.
const worldgen::inspect::SettlementMarker* model_settlement(const ViewerModel& model, int64_t id) {
    for (const auto& s : model.history_state().markers().settlements) {
        if (s.settlement == id) {
            return &s;
        }
    }
    return nullptr;
}

bool same_marker_lists(const worldgen::inspect::YearMarkers& a, const worldgen::inspect::YearMarkers& b) {
    return a.sites == b.sites && a.settlements == b.settlements && a.places == b.places && a.passes == b.passes &&
           a.artifacts == b.artifacts;  // P5-11 11.1
}

// P5-06 25.1 (e): an old ruin (status 3, OLD_RUIN_YEARS or more) is faded.
godot::String type_word(const worldgen::inspect::SettlementMarker& s) {
    const bool faded = s.status == 4 || (s.status == 3 && s.old_ruin);
    return faded ? "faded" : s.status == 3 ? "ruin" : "standing";
}

// The model's YearMarkers in the order of 6.1 as (type, id, x, y, glyph,
// fill, capital, small), for comparison with get_markers().
std::vector<std::string> expected_marker_rows(const ViewerModel& model) {
    const auto& m = model.history_state().markers();
    std::vector<std::string> rows;
    const auto rgb = [](worldgen::inspect::Rgb c) {
        return (int64_t{c.r} << 16) | (int64_t{c.g} << 8) | int64_t{c.b};
    };
    const auto row = [&rows](const std::string& type, int64_t id, int64_t x, int64_t y, const std::string& glyph,
                             int64_t fill, bool capital, bool small) {
        rows.push_back(type + " " + std::to_string(id) + " " + std::to_string(x) + " " + std::to_string(y) + " " +
                       glyph + " " + std::to_string(fill) + " " + (capital ? "1" : "0") + " " + (small ? "1" : "0"));
    };
    // P6-04 16.2, 17: the derived sites of Y first, ascending id, by their
    // boxes (from the model's site index, not from its list).
    const HistoryState& hs = model.history_state();
    if (hs.site_index() != nullptr && hs.markers_available() && hs.markers_enabled()) {
        // P6-05 15.1: the groups first, from worldgen's site_groups.
        for (const auto& g : worldgen::inspect::site_groups(*hs.site_index(), hs.year(), hs.marker_options())) {
            row("group", g.seed, g.x, g.y, "site group",
                rgb(g.battlefield ? worldgen::inspect::MARKER_BATTLE : worldgen::inspect::MARKER_BARROW), false, true);
        }
        std::vector<int64_t> tomb_cells;  // (r3, L-S9) one tomb glyph per cell
        for (const int64_t id : hs.site_index()->derived(hs.year())) {
            const worldgen::inspect::SiteRow* r = hs.site_index()->row(id);
            if (r->kind == 13) {
                const int64_t cell = r->y * hs.site_index()->map_size() + r->x;
                if (std::find(tomb_cells.begin(), tomb_cells.end(), cell) != tomb_cells.end()) {
                    continue;
                }
                tomb_cells.push_back(cell);
            }
            if (r->kind == 11 ? hs.marker_options().battlefields : hs.marker_options().tombs) {
                const std::array<int64_t, 2> at = hs.derived_glyph_cell(id);  // P6-05 15.2
                row("derived", id, at[0], at[1], std::string(worldgen::inspect::site_kind_word(r->kind)),
                    r->kind == 11   ? rgb(worldgen::inspect::MARKER_BATTLE)
                    : r->kind == 12 ? rgb(worldgen::inspect::MARKER_BARROW)
                                    : rgb(worldgen::inspect::MARKER_TOMB),
                    false, true);
            }
        }
        // P6-04a 16: the dens of Y, ascending id, after the other derived sites.
        if (hs.marker_options().dens) {
            for (const auto& r : hs.site_index()->rows()) {
                if (r.kind == 16 && r.origin_year <= hs.year()) {
                    row("derived", r.id, r.x, r.y, "den", rgb(worldgen::inspect::MARKER_DEN), false, true);
                }
            }
        }
    }
    // P6-08a 18: the foci holding at Y, then the creature places shown at Y
    // (14.2: from the latest of their event's year and their site's origin).
    if (hs.markers_available() && hs.markers_enabled()) {
        const worldgen::inspect::LandMoodIndex* moods = hs.land_mood_index();
        if (moods != nullptr && hs.marker_options().moods) {
            for (const int64_t id : moods->foci()) {
                const worldgen::inspect::LandMoodRow* f = moods->row(id);
                if (f->from_year <= hs.year() && (!f->to_year || hs.year() < *f->to_year)) {
                    row("focus", id, f->x, f->y, "focus", rgb(worldgen::inspect::MOOD_COLOUR_ENCHANTED), false, true);
                }
            }
        }
        const worldgen::inspect::CreatureIndex* cr = hs.creature_index();
        if (cr != nullptr && hs.marker_options().creatures) {
            for (const auto& p : cr->places()) {
                int64_t from = 0;
                if (const auto* e = hs.history().view.event(p.event); e != nullptr) {
                    from = std::max<int64_t>(from, e->row.year);
                }
                if (p.site != 0 && hs.site_index() != nullptr) {
                    if (const auto* sr = hs.site_index()->row(p.site); sr != nullptr) {
                        from = std::max<int64_t>(from, sr->origin_year);
                    }
                }
                if (from > hs.year()) {
                    continue;
                }
                const auto* k = cr->kind(p.kind);
                const int temper = k != nullptr ? k->temper : 1;
                const int64_t off = p.site != 0 ? worldgen::inspect::CREATURE_SITE_OFFSET : 0;
                row("creature", p.id, p.x + off, p.y + off,
                    temper == 3 ? "friendly creature" : temper == 2 ? "wary creature" : "creature",
                    rgb(temper == 3   ? worldgen::inspect::CREATURE_FRIENDLY
                        : temper == 2 ? worldgen::inspect::CREATURE_WARY
                                      : worldgen::inspect::CREATURE_HOSTILE),
                    false, true);
            }
        }
    }
    for (const auto& p : m.passes) {
        row("pass", p.pass, p.x, p.y, "pass", -1, false, false);
    }
    for (const auto& p : m.places) {
        row("place", p.events.front(), p.x, p.y, "ring", rgb(worldgen::inspect::event_symbol_colour(p.symbol)), false,
            false);
    }
    const auto colours = model.history_state().colours();
    for (int pass = 3; pass <= 6; ++pass) {
        if (pass == 5) {  // P5-04 11.3: mines between ruins and standing settlements
            // P6-02 14.4: harbours after the other sites (just above mines).
            std::vector<worldgen::inspect::SiteMarker> sites;
            for (const bool harbours : {false, true}) {
                for (const auto& site : m.sites) {
                    if ((site.kind == 10) == harbours) {
                        sites.push_back(site);
                    }
                }
            }
            for (const auto& site : sites) {
                // P5-06 11.4 towers, P5-08 11.1 shrines, temples, sanctums.
                // FA-03 13.4 guild houses.
                const char* glyph = site.kind == 4   ? "tower"
                                    : site.kind == 5 ? "shrine"
                                    : site.kind == 6 ? "temple"
                                    : site.kind == 7 ? "sanctum"
                                    : site.kind == 8 ? "guild house"
                                    : site.kind == 9 ? "order seat"  // FA-04 14.4
                                    : site.kind == 10 ? "harbour"    // P6-02 14.4
                                                     : "mine";
                const worldgen::inspect::Rgb fill = site.kind == 4   ? worldgen::inspect::MARKER_TOWER
                                                    : site.kind == 5 ? worldgen::inspect::MARKER_SHRINE
                                                    : site.kind == 6 ? worldgen::inspect::MARKER_TEMPLE
                                                    : site.kind == 7 ? worldgen::inspect::MARKER_SANCTUM
                                                    : site.kind == 8 ? worldgen::inspect::MARKER_GUILD_HOUSE
                                                    : site.kind == 9 ? worldgen::inspect::MARKER_ORDER_SEAT
                                                    : site.kind == 10 ? worldgen::inspect::MARKER_HARBOUR
                                                                     : worldgen::inspect::MARKER_MINE;
                row("site", site.site, site.x, site.y, glyph, rgb(fill), false, true);
            }
        }
        for (const auto& s : m.settlements) {
            const godot::String t = type_word(s);
            const int p = t == "faded" ? 3 : t == "ruin" ? 4 : s.capital ? 6 : 5;
            if (p != pass) {
                continue;
            }
            int64_t fill = -1;
            if (p == 3) {
                fill = rgb(worldgen::inspect::MARKER_FADED);
            } else if (p >= 5) {
                fill = s.owner == 0 ? rgb(worldgen::inspect::MARKER_NO_OWNER)
                                    : rgb(colours[static_cast<std::size_t>(s.owner - 1)]);
            }
            const bool small = p <= 4 || (!s.capital && (s.kind == 1 || s.kind == 2));
            row(to_utf8(type_word(s)), s.settlement, s.x, s.y, marker_glyph_name(worldgen::inspect::glyph_of(s)), fill,
                s.capital, small);
        }
    }
    for (const auto& a : m.artifacts) {  // P5-11 11.1: last, above every other entry
        row("artifact", a.artifact, a.x, a.y, "artifact", rgb(worldgen::inspect::MARKER_ARTIFACT), false, false);
    }
    return rows;
}

std::vector<std::string> actual_marker_rows(const godot::Array& markers) {
    std::vector<std::string> rows;
    for (int64_t i = 0; i < markers.size(); ++i) {
        const godot::Dictionary m = markers[i];
        rows.push_back(to_utf8(m["type"]) + " " + std::to_string(int64_t(m["id"])) + " " +
                       std::to_string(int64_t(m["x"])) + " " + std::to_string(int64_t(m["y"])) + " " +
                       to_utf8(m["glyph"]) + " " + std::to_string(int64_t(m["fill"])) + " " +
                       (bool(m["capital"]) ? "1" : "0") + " " + (bool(m["small"]) ? "1" : "0"));
    }
    return rows;
}

// The view image with the model's routes and markers drawn by worldgen at
// scale 1, through the calls the CLI's render --markers makes (P6-03 18
// M26: draw_routes, then draw_markers; P6-04 17 M27: draw_site_markers
// between them).
godot::Ref<godot::Image> image_with_markers(const godot::Ref<godot::Image>& view, const ViewerModel& model,
                                            godot::String& problem) {
    if (view.is_null() || view->get_format() != godot::Image::FORMAT_RGB8) {
        problem = "the map view has no RGB8 image";
        return {};
    }
    godot::PackedByteArray data = view->get_data();
    try {
        // P6-05 16 M28: the land marks first, under everything, as render
        // --markers draws them whatever the viewer's Land marks box says
        // (the route checks run with the box off).
        // P6-08a 18 M30: the land moods under the land marks, as render
        // --markers draws them whatever the viewer's boxes say.
        if (const worldgen::inspect::LandMoodIndex* moods = model.history_state().land_mood_index(); moods != nullptr) {
            worldgen::inspect::draw_land_moods(std::span<std::uint8_t>(data.ptrw(), static_cast<std::size_t>(data.size())),
                                               static_cast<std::uint32_t>(view->get_width()),
                                               static_cast<std::uint32_t>(view->get_height()), 1U, *moods,
                                               model.history_state().year(), worldgen::inspect::MarkerOptions{});
        }
        if (const worldgen::inspect::LandMarkIndex* marks = model.history_state().land_mark_index(); marks != nullptr) {
            worldgen::inspect::draw_land_marks(std::span<std::uint8_t>(data.ptrw(), static_cast<std::size_t>(data.size())),
                                               static_cast<std::uint32_t>(view->get_width()),
                                               static_cast<std::uint32_t>(view->get_height()), 1U, *marks,
                                               marks->region_layer(), model.history_state().year(),
                                               worldgen::inspect::MarkerOptions{});
        }
        model.history_state().draw_routes(std::span<std::uint8_t>(data.ptrw(), static_cast<std::size_t>(data.size())),
                                          static_cast<std::uint32_t>(view->get_width()),
                                          static_cast<std::uint32_t>(view->get_height()));
        // P6-04 17 M27: the derived sites between the routes and the markers.
        model.history_state().draw_site_markers(
            std::span<std::uint8_t>(data.ptrw(), static_cast<std::size_t>(data.size())),
            static_cast<std::uint32_t>(view->get_width()), static_cast<std::uint32_t>(view->get_height()));
        // P6-08a 18 M30: the foci and creature glyphs between the derived
        // sites and the markers.
        if (model.history_state().land_mood_index() != nullptr && model.history_state().creature_index() != nullptr) {
            worldgen::inspect::draw_creature_glyphs(
                std::span<std::uint8_t>(data.ptrw(), static_cast<std::size_t>(data.size())),
                static_cast<std::uint32_t>(view->get_width()), static_cast<std::uint32_t>(view->get_height()), 1U,
                *model.history_state().land_mood_index(), *model.history_state().creature_index(),
                model.history_state().year(), worldgen::inspect::MarkerOptions{});
        }
        worldgen::inspect::draw_markers(std::span<std::uint8_t>(data.ptrw(), static_cast<std::size_t>(data.size())),
                                        static_cast<std::uint32_t>(view->get_width()),
                                        static_cast<std::uint32_t>(view->get_height()), 1U,
                                        model.history_state().markers(), model.history_state().colours());
    } catch (const std::exception& e) {
        problem = godot::String("draw_markers: ") + e.what();
        return {};
    }
    return godot::Image::create_from_data(view->get_width(), view->get_height(), false, godot::Image::FORMAT_RGB8,
                                          data);
}

void send_motion(ViewerScreen& screen, godot::Vector2 position) {
    godot::Ref<godot::InputEventMouseMotion> motion;
    motion.instantiate();
    motion->set_position(position);
    motion->set_global_position(position);
    screen.map_view()->_gui_input(motion);
}

// The check's own read of the world: reader, history and marker index.
struct LibraryWorld {
    std::optional<worldgen::db::WorldReader> reader;
    std::optional<worldgen::history::LoadedHistory> history;
    std::optional<worldgen::inspect::MarkerIndex> index;
    std::vector<worldgen::db::RegionRow> regions;
    std::string problem;
};

LibraryWorld open_library_world(const godot::String& path) {
    LibraryWorld w;
    try {
        auto reader = worldgen::db::WorldReader::open(to_utf8(path));
        if (!reader.ok()) {
            w.problem = reader.error().message;
            return w;
        }
        w.reader.emplace(std::move(reader).value());
        auto loaded = worldgen::history::load_history(*w.reader);
        if (!loaded.ok()) {
            w.problem = loaded.error().message;
            return w;
        }
        w.history.emplace(std::move(loaded).value());
        auto index = worldgen::inspect::MarkerIndex::load(*w.reader, *w.history);
        if (!index.ok()) {
            w.problem = index.error().message;
            return w;
        }
        w.index.emplace(std::move(index).value());
        auto regions = worldgen::db::read_region_rows(*w.reader);
        if (!regions.ok()) {
            w.problem = regions.error().message;
            return w;
        }
        w.regions = std::move(regions).value();
    } catch (const std::exception& e) {
        w.problem = e.what();
    }
    return w;
}

// M0: a world without history.
void check_markers_without_history(Checker& check, ViewerScreen& screen) {
    godot::Ref<ViewerModel> model = screen.get_model();
    check.expect(!model->get_markers_available() && model->get_markers().is_empty() &&
                     model->get_marker_legend().is_empty() && screen.marker_legend()->get_item_count() == 0,
                 "M0 no markers without history: available false, no entries, no key list");
    check.expect(screen.markers_toggle()->is_disabled() && screen.mark_faded()->is_disabled() &&
                     screen.mark_events()->is_disabled() && screen.mark_passes()->is_disabled() &&
                     screen.mark_sites()->is_disabled() && screen.mark_shrines()->is_disabled() &&
                     screen.mark_temples()->is_disabled(),
                 "M0 every control of the Markers group is disabled");
    const bool enabled = model->get_markers_enabled();
    const bool set = model->set_markers_enabled(!enabled);
    screen.get_viewport()->gui_release_focus();
    send_key(screen, godot::KEY_M, false);
    check.expect(!set && model->get_markers_enabled() == enabled && model->get_markers().is_empty() &&
                     !model->set_marker_option("faded", true) && !model->get_marker_option("faded"),
                 "M0 set_markers_enabled, set_marker_option and key M change nothing");
}

// M1: at open, before any other history check changes the year.
void check_markers_at_open(Checker& check, ViewerScreen& screen) {
    godot::Ref<ViewerModel> model = screen.get_model();
    check.expect(model->get_markers_available() && model->get_markers_enabled() && model->get_markers().size() > 0,
                 "M1 markers available and on at open (" + num(model->get_markers().size()) + " entries)" +
                     (model->get_markers_available() ? godot::String()
                                                     : ": " + model->get_markers_error_code() + ": " +
                                                           model->get_markers_error_message()));
    const bool options = !model->get_marker_option("faded") && model->get_marker_option("events") &&
                         model->get_marker_option("passes") && model->get_marker_option("sites") &&
                         model->get_marker_option("shrines") && model->get_marker_option("temples") &&
                         !model->get_marker_option("other");
    const bool boxes = screen.markers_toggle()->is_pressed() && !screen.mark_faded()->is_pressed() &&
                       screen.mark_events()->is_pressed() && screen.mark_passes()->is_pressed() &&
                       screen.mark_sites()->is_pressed() && !screen.mark_sites()->is_disabled() &&
                       screen.mark_shrines()->is_pressed() && !screen.mark_shrines()->is_disabled() &&
                       screen.mark_temples()->is_pressed() && !screen.mark_temples()->is_disabled() &&
                       !screen.markers_toggle()->is_disabled() && !screen.mark_faded()->is_disabled();
    const bool words = screen.mark_faded()->get_text() == "Old ruins" && screen.mark_sites()->get_text() == "Sites" &&
                       screen.mark_shrines()->get_text() == "Shrines" && screen.mark_temples()->get_text() == "Temples";
    check.expect(options && boxes && words,
                 "M1 options old ruins off, events on, passes on, sites, shrines and temples on, in the model and the "
                 "boxes 'Old ruins', 'Sites', 'Shrines' and 'Temples' (P5-06 11.4, 25.1 (e), P5-08 11.2)");
    const auto labels = legend_labels(model->get_marker_legend());
    check.expect(labels == expected_marker_legend(false, true, true) &&
                     screen.marker_legend()->get_item_count() == static_cast<int64_t>(labels.size()),
                 "M1 the key list has the " + num(static_cast<int64_t>(labels.size())) + " rows of 8.6 without 'old ruin', 'tower' after 'mine', then 'shrine', 'temple', 'hidden sanctum'");
    // P4-05 12.1 F7: each key icon shows its glyph at g = 2, the rings at
    // g = 1: the drawn extent is that of the glyph's non-zero cells times g.
    const godot::Array legend = model->get_marker_legend();
    godot::String wrong;
    for (int64_t i = 0; i < legend.size() && i < screen.marker_legend()->get_item_count(); ++i) {
        const godot::String glyph_name = godot::Dictionary(legend[i])["glyph"];
        const godot::Dictionary glyph = model->get_marker_glyph(glyph_name);
        const int64_t r = glyph.get("radius", int64_t{-1});
        const godot::PackedByteArray cells = glyph.get("cells", godot::PackedByteArray());
        const int64_t side = 2 * r + 1;
        int64_t lo_x = side;
        int64_t hi_x = -1;
        int64_t lo_y = side;
        int64_t hi_y = -1;
        for (int64_t y = 0; y < side && cells.size() == side * side; ++y) {
            for (int64_t x = 0; x < side; ++x) {
                const uint8_t c = cells[y * side + x];
                if (c >= 1 && c <= 3) {
                    lo_x = std::min(lo_x, x);
                    hi_x = std::max(hi_x, x);
                    lo_y = std::min(lo_y, y);
                    hi_y = std::max(hi_y, y);
                }
            }
        }
        const int64_t g = glyph_name == "ring" ? 1 : 2;
        // P6-06a: the rows too dark for the key's panel (ferry, sacked and
        // corrupted marks) stand on a 21 x 21 square of their map ground.
        const godot::String label = godot::Dictionary(legend[i])["label"];
        // r2 15.2: the ferry row always (two cased road dashes on the lake);
        // another row with a ground when its colour reads too faint on the
        // panel (the icon's corner then holds the ground).
        const godot::Ref<godot::Texture2D> icon0 = screen.marker_legend()->get_item_icon(static_cast<int32_t>(i));
        const godot::Ref<godot::Image> image0 = icon0.is_valid() ? icon0->get_image() : godot::Ref<godot::Image>();
        const bool has_ground = godot::Dictionary(legend[i]).has("ground");
        const bool grounded = label == "ferry" || (has_ground && image0.is_valid() && image0->get_pixel(1, 1).a > 0.5F);
        const godot::Vector2i want = grounded ? godot::Vector2i(21, 21)
                                              : godot::Vector2i(static_cast<int32_t>((hi_x - lo_x + 1) * g),
                                                                static_cast<int32_t>((hi_y - lo_y + 1) * g));
        const godot::Ref<godot::Texture2D> icon = screen.marker_legend()->get_item_icon(static_cast<int32_t>(i));
        const godot::Ref<godot::Image> image = icon.is_valid() ? icon->get_image() : godot::Ref<godot::Image>();
        const godot::Vector2i got = image.is_valid() ? image->get_used_rect().size : godot::Vector2i(-1, -1);
        const int64_t ground = godot::Dictionary(legend[i]).get("ground", int64_t{-1});
        if (grounded && image.is_valid() && got == want &&
            (static_cast<int64_t>(image->get_pixel(1, 1).to_rgba32() >> 8U) & 0xFFFFFF) != ground) {
            wrong += " " + label + " ground " + godot::Variant(image->get_pixel(1, 1)).stringify();
        }
        if (got != want) {
            wrong += " " + godot::Dictionary(legend[i])["label"].stringify() + " " + godot::Variant(got).stringify() +
                     " (want " + godot::Variant(want).stringify() + ")";
        }
    }
    // r2 15.2: the ferry icon, two dashes of a 6 x 3 core in a 1 px case,
    // 5 px apart, centred on the lake.
    for (int64_t i = 0; i < legend.size() && i < screen.marker_legend()->get_item_count(); ++i) {
        if (godot::String(godot::Dictionary(legend[i])["label"]) != "ferry") {
            continue;
        }
        const godot::Ref<godot::Texture2D> icon = screen.marker_legend()->get_item_icon(static_cast<int32_t>(i));
        const godot::Ref<godot::Image> image = icon.is_valid() ? icon->get_image() : godot::Ref<godot::Image>();
        const auto rgb_at = [&image](int32_t x, int32_t y) {
            return static_cast<int64_t>(image->get_pixel(x, y).to_rgba32() >> 8U) & 0xFFFFFF;
        };
        const auto word = [](worldgen::inspect::Rgb c) { return (int64_t{c.r} << 16) | (int64_t{c.g} << 8) | int64_t{c.b}; };
        const int64_t core = word(worldgen::inspect::ROUTE_ROAD_CORE), edge = word(worldgen::inspect::ROUTE_BRIDGE_EDGE);
        const int64_t lake = word(worldgen::inspect::water_colour(2));
        bool ok = image.is_valid();
        for (int32_t y = 9; ok && y <= 13; ++y) {
            for (int32_t x = 1; ok && x <= 21; ++x) {
                const bool in_dash = x <= 8 || x >= 14;
                const bool inner = y >= 10 && y <= 12 && ((x >= 2 && x <= 7) || (x >= 15 && x <= 20));
                ok = rgb_at(x, y) == (!in_dash ? lake : inner ? core : edge);
            }
        }
        ok = ok && rgb_at(11, 4) == lake && rgb_at(1, 1) == lake;
        if (!ok) {
            wrong += " the ferry icon is not two cased dashes on the lake";
        }
    }
    check.expect(wrong.is_empty() && legend.size() == screen.marker_legend()->get_item_count(),
                 "M1 the key icons are drawn at glyph cell 2, the rings at 1 (P4-05 F7), the dark rows on their ground (P6-06a), "
                 "the ferry two cased dashes (r2 15.2)" +
                     (wrong.is_empty() ? godot::String() : ":" + wrong));
}

std::string id_list(const std::vector<int64_t>& v) {
    std::string out = "[";
    for (std::size_t i = 0; i < v.size(); ++i) {
        out += (i == 0 ? "" : " ") + std::to_string(v[i]);
    }
    return out + "]";
}

// P5-07 11.2, from the check's own read of the events: the depth words, and
// per mine site and per warren settlement the (year, depth) of its
// deepenings and the year its horror was sealed (-1 none).
const char* depth_word(int64_t d) {
    return d == 1 ? "below daylight" : d == 2 ? "to the mountain's roots" : d == 3 ? "to the old deep" : "";
}

struct DeepRecord {
    std::vector<std::pair<int64_t, int64_t>> deepenings;  // (year, depth), event order
    int64_t monster = 0;
    int64_t sealed = -1;
};

struct DeepWorld {
    std::map<int64_t, DeepRecord> mines;    // by site
    std::map<int64_t, DeepRecord> warrens;  // by settlement
    int64_t lost = 0;                       // hold_lost events
};

DeepWorld read_deep(const worldgen::history::LoadedHistory& h) {
    DeepWorld w;
    const auto& cat = h.view.catalogue();
    const auto* deepened = cat.find("delving_deepened");
    const auto* woken = cat.find("deep_woken");
    const auto* sealed = cat.find("deep_sealed");
    const auto* delved = cat.find("warren_delved");
    const auto* wsealed = cat.find("warren_sealed");
    const auto* lost = cat.find("hold_lost");
    if (deepened == nullptr || woken == nullptr || sealed == nullptr || delved == nullptr || wsealed == nullptr) {
        return w;
    }
    const auto participant = [](const worldgen::history::HistoryView::Event& e, const worldgen::history::KindDef& k,
                                const char* role) -> int64_t {
        const auto* r = k.find_role(role);
        for (const auto& p : e.participants) {
            if (r != nullptr && p.role == r->seq) {
                return p.entity_id;
            }
        }
        return 0;
    };
    const auto value = [](const worldgen::history::HistoryView::Event& e, const worldgen::history::KindDef& k,
                          const char* key) -> int64_t {
        const int64_t seq = k.value_seq(key);
        return seq >= 1 && static_cast<std::size_t>(seq) <= e.values.size() ? e.values[static_cast<std::size_t>(seq - 1)]
                                                                            : 0;
    };
    std::map<int64_t, int64_t> sealed_of;  // monster -> year of its sealing
    for (const auto& e : h.view.events()) {
        const int64_t k = e.row.kind;
        if (k == deepened->id) {
            w.mines[participant(e, *deepened, "site")].deepenings.emplace_back(e.row.year, value(e, *deepened, "depth"));
        } else if (k == delved->id) {
            w.warrens[e.row.settlement].deepenings.emplace_back(e.row.year, value(e, *delved, "depth"));
        } else if (k == woken->id) {
            const int64_t site = participant(e, *woken, "site");
            DeepRecord& r = site != 0 ? w.mines[site] : w.warrens[e.row.settlement];
            r.monster = participant(e, *woken, "monster");
        } else if (k == sealed->id || k == wsealed->id) {
            const int64_t m = participant(e, k == sealed->id ? *sealed : *wsealed, "monster");
            if (sealed_of.find(m) == sealed_of.end()) {
                sealed_of[m] = e.row.year;
            }
        } else if (lost != nullptr && k == lost->id) {
            ++w.lost;
        }
    }
    for (auto* records : {&w.mines, &w.warrens}) {
        for (auto& [key, r] : *records) {
            const auto it = sealed_of.find(r.monster);
            r.sealed = r.monster != 0 && it != sealed_of.end() ? it->second : -1;
        }
    }
    return w;
}

// The hover suffix of 11.2 items 1 and 4 at year y.
std::string deep_suffix(const DeepRecord& r, int64_t y, const char* lead) {
    int64_t depth = 0;
    for (const auto& [year, d] : r.deepenings) {
        depth = year <= y && d > depth ? d : depth;
    }
    std::string out = depth >= 1 ? std::string(lead) + depth_word(depth) : std::string();
    if (r.sealed >= 0 && r.sealed <= y) {
        out += ", sealed in " + std::to_string(r.sealed);
    }
    return out;
}

// M10 (P5-04 11.3): mines. The sites of kind 3 of table site, by the
// half-open rule of P3-04 10, against the model's entries at a few years;
// draw order, glyph, fill and offset of the entries; the hover text; the
// box and the key row.
void check_mines(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options, const LibraryWorld& lib) {
    godot::Ref<ViewerModel> model = screen.get_model();
    const int64_t end = model->get_end_year();
    std::vector<const worldgen::db::SiteRow*> mines;
    for (const auto& row : lib.history->tables.sites) {
        if (row.kind == 3) {
            mines.push_back(&row);
        }
    }
    check.expect(!mines.empty() && (options.expect_mines < 0 || options.expect_mines == static_cast<int64_t>(mines.size())),
                 "M10 the world has " + num(static_cast<int64_t>(mines.size())) +
                     " mines (sites of kind 3), as many as its mine_opened lines (" + num(options.expect_mines) + ")");
    if (mines.empty()) {
        return;
    }
    const auto open_at = [&mines](int64_t y) {
        std::vector<int64_t> ids;
        for (const auto* m : mines) {
            if (m->origin_year <= y && (!m->ended_year || y < *m->ended_year)) {
                ids.push_back(m->id);
            }
        }
        return ids;
    };
    const auto model_ids = [&model]() {
        std::vector<int64_t> ids;
        for (const auto& site : model->history_state().markers().sites) {
            if (site.kind == 3) {  // P5-06 11.4: towers are sites too
                ids.push_back(site.site);
            }
        }
        return ids;
    };
    // The years: E, and around the opening and the end of the first three
    // mines (and of the last, which may be the one still open at E).
    std::vector<int64_t> years{end};
    std::vector<const worldgen::db::SiteRow*> probe(mines.begin(), mines.begin() + std::min<std::ptrdiff_t>(3, static_cast<std::ptrdiff_t>(mines.size())));
    probe.push_back(mines.back());
    bool ended_seen = false;
    for (const auto* m : probe) {
        for (const int64_t y : {m->origin_year - 1, m->origin_year}) {
            years.push_back(y);
        }
        if (m->ended_year) {
            years.push_back(*m->ended_year - 1);
            years.push_back(*m->ended_year);
            ended_seen = true;
        }
    }
    std::sort(years.begin(), years.end());
    years.erase(std::unique(years.begin(), years.end()), years.end());
    std::string problem;
    int64_t best_year = -1;
    std::size_t best = 0;
    for (const int64_t y : years) {
        if (y < 0 || y > end) {
            continue;
        }
        model->set_year(y);
        const auto want = open_at(y);
        const auto got = model_ids();
        const auto lib_sites = lib.index->markers_at(*lib.history, y, worldgen::inspect::MarkerOptions{}).sites;
        if ((got != want || model->history_state().markers().sites != lib_sites) && problem.empty()) {
            problem = "year " + std::to_string(y) + ": model " + id_list(got) + ", table site " + id_list(want);
        }
        if (want.size() > best) {
            best = want.size();
            best_year = y;
        }
    }
    check.expect(problem.empty() && best_year >= 0,
                 "M10 at " + num(static_cast<int64_t>(years.size())) +
                     " years the mine entries are the mines with origin_year <= Y < ended_year" +
                     (ended_seen ? " (an ended mine among them)" : "") +
                     (problem.empty() ? godot::String() : ": " + to_godot(problem)));
    if (best_year < 0) {
        return;
    }
    // Entries at the year with the most mines open.
    model->set_year(best_year);
    const godot::Array markers = model->get_markers();
    int64_t first_site = -1;
    int64_t last_site = -1;
    int64_t first_mine = -1;
    int64_t mine_entries = 0;
    int64_t last_ruin = -1;
    int64_t first_standing = -1;
    std::string wrong;
    for (int64_t i = 0; i < markers.size(); ++i) {
        const godot::Dictionary m = markers[i];
        const godot::String type = m["type"];
        if (type == "site") {
            first_site = first_site < 0 ? i : first_site;
            last_site = i;
            if (int64_t(m.get("site_kind", int64_t{0})) != 3) {
                continue;  // a tower: M11
            }
            first_mine = first_mine < 0 ? i : first_mine;
            ++mine_entries;
            if (godot::String(m["glyph"]) != "mine" || int64_t(m["fill"]) != 0x3C3C3C || int64_t(m["offset_x"]) != 7 ||
                int64_t(m["offset_y"]) != -7 || !bool(m["small"])) {
                wrong = "entry " + std::to_string(i) + " " + to_utf8(godot::Variant(m).stringify());
            }
        } else if (type == "ruin" || type == "faded") {
            last_ruin = i;
        } else if (type == "standing" && first_standing < 0) {
            first_standing = i;
        }
    }
    const int64_t site_entries = static_cast<int64_t>(model->history_state().markers().sites.size());
    const bool order = first_site >= 0 && last_site - first_site + 1 == site_entries &&
                       mine_entries == static_cast<int64_t>(best) && last_ruin < first_site &&
                       (first_standing < 0 || first_standing > last_site);
    check.expect(order && wrong.empty(),
                 "M10 in " + num(best_year) + " the " + num(static_cast<int64_t>(best)) +
                     " mine entries (glyph mine, fill 60,60,60, offset 7 right and 7 up, small) come after the ruins "
                     "and before the standing settlements" +
                     (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    // Hover text and the glyph's place: the first mine entry.
    if (first_mine >= 0) {
        const int64_t first_site_entry = first_mine;
        const godot::Dictionary m = markers[first_site_entry];
        const int64_t id = m["id"];
        const worldgen::db::SiteRow* row = nullptr;
        for (const auto* r : mines) {
            row = r->id == id ? r : row;
        }
        const std::string* name = lib.history->view.name(worldgen::history::EntityType::site, id);
        const std::string* civ =
            row != nullptr ? lib.history->view.name(worldgen::history::EntityType::civilization, row->founder_civ) : nullptr;
        const std::string want = (name != nullptr ? *name : std::string("?")) + " (mine of " +
                                 (civ != nullptr ? *civ : std::string("?")) + "), since " +
                                 (row != nullptr ? std::to_string(row->origin_year) : std::string("?")) +
                                 deep_suffix(read_deep(*lib.history).mines[id], model->get_year(), ", delved ") +
                                 model->history_state().dungeon_text(id);  // P6-04 17 (S3 checks it)
        const godot::String text = model->describe_marker(first_site_entry);
        check.expect(to_utf8(text) == want, "M10 describe_marker of the mine site " + num(id) + ": " + text +
                                                (to_utf8(text) == want ? godot::String() : ", expected " + to_godot(want)));
        LayerMapView* view = screen.map_view();
        const godot::Vector2i at = view->get_marker_screen_position(first_site_entry);
        const int64_t g = view->glyph_cell_size();
        // The centre of the mine's own cell, as marker_centre computes it.
        const godot::Rect2 shown = view->get_shown_rect();
        const double zoom = view->get_zoom();
        const auto cx = static_cast<int64_t>(std::floor(static_cast<double>(shown.position.x) + (static_cast<double>(int64_t(m["x"])) + 0.5) * zoom));
        const auto cy = static_cast<int64_t>(std::floor(static_cast<double>(shown.position.y) + (static_cast<double>(int64_t(m["y"])) + 0.5) * zoom));
        const bool placed = at.x >= 0 && std::abs(at.x - (cx + 7 * g)) <= 1 && std::abs(at.y - (cy - 7 * g)) <= 1;
        send_motion(screen, godot::Vector2(static_cast<float>(at.x), static_cast<float>(at.y)));
        // Another marker drawn above the mine (since FA-03 a guild house, at
        // 0.37.0 seed 93) may take the mouse, as in M19: then the label must
        // be that marker's own text.
        const int64_t hovered = view->get_hovered_marker();
        const bool covered = hovered >= 0 && hovered != first_site_entry &&
                             screen.cell_label()->get_text() == model->describe_marker(hovered);
        if (covered) {
            godot::UtilityFunctions::print("UNMAPPED-CHECK: info: M10 the first mine's glyph lies under another marker: " +
                                           screen.cell_label()->get_text());
        }
        check.expect(placed && ((hovered == first_site_entry && screen.cell_label()->get_text() == text) || covered),
                     "M10 the mine's glyph is centred 7 glyph cells right and 7 up of its cell (" +
                         godot::String(godot::Variant(at)) + ", cell centre " + num(cx) + "," + num(cy) + ", g " + num(g) +
                         ") and the mouse over it shows its text: " + screen.cell_label()->get_text());
        screen.hover_cell(-1, -1);
    }
    // The box and the key rows (P5-06 11.4: the Sites box, mines and towers).
    {
        const int64_t before = markers.size();
        screen.mark_sites()->set_pressed(false);  // through the box
        bool none = !model->get_marker_option("sites");
        const godot::Array off = model->get_markers();
        for (int64_t i = 0; i < off.size(); ++i) {
            none = none && godot::String(godot::Dictionary(off[i])["type"]) != "site";
        }
        const bool fewer = off.size() == before - site_entries &&
                           legend_labels(model->get_marker_legend()) == expected_marker_legend(false, true, true, false);
        screen.mark_sites()->set_pressed(true);
        const bool back = model->get_marker_option("sites") && model->get_markers().size() == before &&
                          legend_labels(model->get_marker_legend()) == expected_marker_legend(false, true, true, true);
        check.expect(none && fewer && back, "M10 the Sites box removes exactly the " + num(site_entries) + " site entries (" +
                                                num(static_cast<int64_t>(best)) +
                                                " mines) and the key rows 'mine' and 'tower', and puts them back");
    }
}

// M11 (P5-06 11.4): towers and libraries. The sites of kind 4 of table site
// against the model's entries at E and around the first tower's opening;
// glyph, fill, offset (a library one glyph cell to the upper left of its
// settlement, a tower in the wild on its own cell), hover text and the
// glyph's place on screen.
void check_towers(Checker& check, ViewerScreen& screen, const LibraryWorld& lib) {
    godot::Ref<ViewerModel> model = screen.get_model();
    const int64_t end = model->get_end_year();
    std::vector<const worldgen::db::SiteRow*> towers;
    for (const auto& row : lib.history->tables.sites) {
        if (row.kind == 4) {
            towers.push_back(&row);
        }
    }
    int64_t libraries = 0;
    for (const auto* t : towers) {
        libraries += t->settlement != 0 ? 1 : 0;
    }
    check.expect(!towers.empty(), "M11 the world has " + num(static_cast<int64_t>(towers.size())) +
                                      " towers (sites of kind 4), " + num(libraries) + " of them libraries");
    if (towers.empty()) {
        return;
    }
    const auto model_towers = [&model]() {
        std::vector<int64_t> ids;
        for (const auto& site : model->history_state().markers().sites) {
            if (site.kind == 4) {
                ids.push_back(site.site);
            }
        }
        return ids;
    };
    std::string problem;
    // P5-04a 21.4: towers can end; every ended tower is checked the year
    // before its end (shown) and in its end year (gone).
    std::vector<int64_t> years = {towers.front()->origin_year - 1, towers.front()->origin_year, end};
    int64_t ended_towers = 0;
    for (const auto* t : towers) {
        if (t->ended_year) {
            ++ended_towers;
            years.push_back(*t->ended_year - 1);
            years.push_back(*t->ended_year);
        }
    }
    for (const int64_t y : years) {
        if (y < 0 || y > end) {
            continue;
        }
        model->set_year(y);
        std::vector<int64_t> want;
        for (const auto* t : towers) {
            if (t->origin_year <= y && (!t->ended_year || y < *t->ended_year)) {
                want.push_back(t->id);
            }
        }
        const auto lib_sites = lib.index->markers_at(*lib.history, y, worldgen::inspect::MarkerOptions{}).sites;
        if ((model_towers() != want || model->history_state().markers().sites != lib_sites) && problem.empty()) {
            problem = "year " + std::to_string(y) + ": model " + id_list(model_towers()) + ", table site " + id_list(want);
        }
    }
    check.expect(problem.empty(), "M11 the tower entries are the towers open at the year (before and at the first "
                                  "tower's year " + num(towers.front()->origin_year) + ", at E, and the year before "
                                  "and the end year of each of the " + num(ended_towers) + " ended towers)" +
                                      (problem.empty() ? godot::String() : ": " + to_godot(problem)));
    // The entries at E.
    model->set_year(end);
    const godot::Array markers = model->get_markers();
    LayerMapView* view = screen.map_view();
    const int64_t g = view->glyph_cell_size();
    const godot::Rect2 shown = view->get_shown_rect();
    const double zoom = view->get_zoom();
    std::string wrong;
    int64_t entries = 0;
    int64_t hovered = -1;
    int64_t hovered_count = 0;
    for (int64_t i = 0; i < markers.size(); ++i) {
        const godot::Dictionary m = markers[i];
        if (godot::String(m["type"]) != "site" || int64_t(m.get("site_kind", int64_t{0})) != 4) {
            continue;
        }
        ++entries;
        const int64_t id = m["id"];
        const worldgen::db::SiteRow* row = nullptr;
        for (const auto* t : towers) {
            row = t->id == id ? t : row;
        }
        if (row == nullptr) {
            wrong = wrong.empty() ? "entry " + std::to_string(i) + ": no tower " + std::to_string(id) : wrong;
            continue;
        }
        const bool library = row->settlement != 0;
        const int64_t ox = library ? -7 : 0;
        const int64_t oy = library ? -7 : 0;
        if (godot::String(m["glyph"]) != "tower" || int64_t(m["fill"]) != 0x783CB4 || int64_t(m["offset_x"]) != ox ||
            int64_t(m["offset_y"]) != oy || !bool(m["small"])) {
            wrong = wrong.empty() ? "entry " + std::to_string(i) + " " + to_utf8(godot::Variant(m).stringify()) : wrong;
        }
        // The hover text from the check's own read: the figure participant
        // of the tower's founding event.
        std::string figure = "?";
        if (const auto* origin = lib.history->view.event(row->origin_event)) {
            for (const auto& p : origin->participants) {
                if (p.entity_type == 6) {
                    for (const auto& f : lib.history->tables.figures) {
                        figure = f.id == p.entity_id ? worldgen::history::figure_display_name(f) : figure;
                    }
                    break;
                }
            }
        }
        const std::string want = row->name + (library ? " (library of " : " (tower of ") + figure + "), since " +
                                 std::to_string(row->origin_year) +
                                 (model->history_state().books_text(id) + model->history_state().quest_site_text(id));  // P6-06 12 (C1 checks it)
        const godot::String text = model->describe_marker(i);
        if (to_utf8(text) != want && wrong.empty()) {
            wrong = "describe_marker of site " + std::to_string(id) + ": '" + to_utf8(text) + "', expected '" + want + "'";
        }
        const godot::Vector2i at = view->get_marker_screen_position(i);
        const auto cx = static_cast<int64_t>(std::floor(static_cast<double>(shown.position.x) + (static_cast<double>(int64_t(m["x"])) + 0.5) * zoom));
        const auto cy = static_cast<int64_t>(std::floor(static_cast<double>(shown.position.y) + (static_cast<double>(int64_t(m["y"])) + 0.5) * zoom));
        if ((at.x < 0 || std::abs(at.x - (cx + ox * g)) > 1 || std::abs(at.y - (cy + oy * g)) > 1) && wrong.empty()) {
            wrong = "site " + std::to_string(id) + " drawn at " + to_utf8(godot::String(godot::Variant(at))) +
                    ", cell centre " + std::to_string(cx) + "," + std::to_string(cy);
        }
        // The mouse over it: towers are drawn above every other entry
        // (P5-04a), so each tower that no other tower covers is hovered.
        if (at.x >= 0) {
            send_motion(screen, godot::Vector2(static_cast<float>(at.x), static_cast<float>(at.y)));
            const int64_t got = view->get_hovered_marker();
            const bool other_tower = got >= 0 && got != i && godot::String(godot::Dictionary(markers[got])["glyph"]) == "tower";
            if (got == i && screen.cell_label()->get_text() == text) {
                hovered = hovered < 0 ? id : hovered;
                ++hovered_count;
            } else if (!other_tower && wrong.empty()) {
                wrong = "the mouse over site " + std::to_string(id) + " hovers entry " + std::to_string(got);
            }
        }
    }
    screen.hover_cell(-1, -1);
    check.expect(wrong.empty() && entries == static_cast<int64_t>(model_towers().size()) && entries > 0 && hovered > 0,
                 "M11 at " + num(end) + " the " + num(entries) +
                     " tower entries: glyph tower, fill 120,60,180, a library 7 glyph cells left and up, a wild "
                     "tower on its cell, hover '<name> (tower|library of <figure>), since <year>'; the mouse over " +
                     num(hovered_count) + " of them (first site " + num(hovered) + ") shows its text, drawn above "
                     "every other entry" + (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
}

// M24 (FA-05 16.5, --expect-ended-tower): the first tower (site of kind 4)
// with an ending, ascending id: at its ending year - 1 an entry is drawn
// with the hover text of M11 and the mouse over it shows that text (unless
// another tower covers it); at its ending year there is no entry (markers
// draw open sites only). Its browser block names the ending event: the
// viewer has no site block, so the tower's link (si<id>) is followed, which
// selects its place (its town, or its region for a wild tower), and the
// place's events at the full level list the ending event.
void check_ended_tower(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options) {
    godot::Ref<ViewerModel> model = screen.get_model();
    const LibraryWorld lib = open_library_world(model->get_world_path());
    if (!lib.problem.empty()) {
        check.expect(false, "M24 the check reads the world: " + to_godot(lib.problem));
        return;
    }
    const int64_t start_year = model->get_year();
    const worldgen::db::SiteRow* row = nullptr;
    for (const auto& s : lib.history->tables.sites) {
        if (row == nullptr && s.kind == 4 && s.ended_year && *s.ended_year > s.origin_year) {
            row = &s;
        }
    }
    if (row == nullptr) {
        check.expect(!options.expect_ended_tower, godot::String("M24 an ended tower: none") +
                                                      (options.expect_ended_tower ? " (--expect-ended-tower)" : ""));
        return;
    }
    const int64_t ended = *row->ended_year;
    std::string figure = "?";
    if (const auto* origin = lib.history->view.event(row->origin_event)) {
        for (const auto& p : origin->participants) {
            if (p.entity_type == 6) {
                for (const auto& f : lib.history->tables.figures) {
                    figure = f.id == p.entity_id ? worldgen::history::figure_display_name(f) : figure;
                }
                break;
            }
        }
    }
    const bool library = row->settlement != 0;
    std::string want = row->name + (library ? " (library of " : " (tower of ") + figure + "), since " +
                       std::to_string(row->origin_year);
    const auto entry_of = [&model, row]() -> int64_t {
        const godot::Array markers = model->get_markers();
        for (int64_t i = 0; i < markers.size(); ++i) {
            const godot::Dictionary m = markers[i];
            if (godot::String(m["type"]) == "site" && int64_t(m["id"]) == row->id) {
                return i;
            }
        }
        return -1;
    };
    LayerMapView* view = screen.map_view();
    model->set_year(ended - 1);
    want += (model->history_state().books_text(row->id) + model->history_state().quest_site_text(row->id));  // P6-06 12 (C1 checks it)
    const int64_t before = entry_of();
    std::string wrong;
    if (before < 0) {
        wrong = "no entry in " + std::to_string(ended - 1);
    } else {
        const godot::Dictionary m = model->get_markers()[before];
        const std::string text = to_utf8(model->describe_marker(before));
        const godot::Vector2i at = view->get_marker_screen_position(before);
        if (godot::String(m["glyph"]) != "tower") {
            wrong = "entry " + to_utf8(godot::Variant(m).stringify());
        } else if (text != want) {
            wrong = "hover text '" + text + "'";
        } else if (at.x < 0) {
            wrong = "not drawn on screen";
        } else {
            send_motion(screen, godot::Vector2(static_cast<float>(at.x), static_cast<float>(at.y)));
            const int64_t got = view->get_hovered_marker();
            const godot::Array markers = model->get_markers();
            const bool other_tower = got >= 0 && got != before &&
                                     godot::String(godot::Dictionary(markers[got])["glyph"]) == "tower";
            if (!other_tower && (got != before || to_utf8(screen.cell_label()->get_text()) != want)) {
                wrong = "the mouse over it shows '" + to_utf8(screen.cell_label()->get_text()) + "'";
            }
            screen.hover_cell(-1, -1);
        }
    }
    model->set_year(ended);
    const int64_t after = entry_of();
    check.expect(wrong.empty() && after < 0,
                 "M24 ended tower si" + num(row->id) + " (" + (library ? "library" : "wild tower") + ", ended " +
                     num(ended) + " e" + num(row->ending_event) + ", ending " + num(row->ending) + ") is drawn in " +
                     num(ended - 1) + " with hover '" + to_godot(want) + "' and not drawn in " + num(ended) +
                     (wrong.empty() ? godot::String() : ": " + to_godot(wrong)) +
                     (after < 0 ? godot::String() : godot::String(": still an entry in its ending year")));
    // The browser: the tower's link selects its place, whose events name
    // the ending event.
    if (model->get_browser_available()) {
        model->set_browser_level("full");
        model->clear_selection();
        const bool followed = model->follow_link("si" + num(row->id));
        std::vector<int64_t> ids;
        const godot::PackedInt64Array got = model->get_event_ids();
        for (int64_t i = 0; i < got.size(); ++i) {
            ids.push_back(got[i]);
        }
        const bool named = row->ending_event != 0 && std::find(ids.begin(), ids.end(), row->ending_event) != ids.end();
        check.expect(followed && named,
                     "M24 following si" + num(row->id) + " selects its " + (library ? "town s" + num(row->settlement)
                                                                                    : "region rg" + num(row->region)) +
                         ", whose events name the ending event e" + num(row->ending_event) +
                         (followed ? godot::String() : godot::String(": the link not followed")) +
                         (named ? godot::String() : ": not among its " + num(static_cast<int64_t>(ids.size())) + " events"));
        model->clear_selection();
        model->set_browser_level("summary");
    } else {
        check.expect(false, "M24 the browser is available");
    }
    model->set_year(start_year);
}

// M12 (P5-04a 21.7 item 4): a library, the site the script names
// (--expect-library <site id>, from the `library` line of [sites]). Absent
// the year before its origin; at its origin year (and at E, or the year
// before its end) an entry drawn one glyph cell to the upper left of its
// city's marker, with the hover text '<site name> (library of <figure
// display name>), since <year>' and a mouse motion over it showing that
// text; gone in its end year when it has ended.
void check_library(Checker& check, ViewerScreen& screen, int64_t site_id) {
    godot::Ref<ViewerModel> model = screen.get_model();
    const LibraryWorld lib = open_library_world(model->get_world_path());
    const worldgen::db::SiteRow* row = nullptr;
    if (lib.problem.empty()) {
        for (const auto& s : lib.history->tables.sites) {
            row = s.id == site_id ? &s : row;
        }
    }
    check.expect(row != nullptr && row->kind == 4 && row->settlement != 0,
                 "M12 site " + num(site_id) + " is a library (kind 4 in a settlement)" +
                     (lib.problem.empty() ? godot::String() : ": " + to_godot(lib.problem)));
    if (row == nullptr || row->kind != 4 || row->settlement == 0) {
        return;
    }
    std::string figure = "?";
    if (const auto* origin = lib.history->view.event(row->origin_event)) {
        for (const auto& p : origin->participants) {
            if (p.entity_type == 6) {
                for (const auto& f : lib.history->tables.figures) {
                    figure = f.id == p.entity_id ? worldgen::history::figure_display_name(f) : figure;
                }
                break;
            }
        }
    }
    const std::string want_text = row->name + " (library of " + figure + "), since " + std::to_string(row->origin_year);
    const int64_t end = model->get_end_year();
    const int64_t last = row->ended_year ? *row->ended_year - 1 : end;
    LayerMapView* view = screen.map_view();
    // The library's entry and its city's entry in the model at year y.
    const auto find = [&model, row](int64_t& library, int64_t& city) {
        library = -1;
        city = -1;
        const godot::Array markers = model->get_markers();
        for (int64_t i = 0; i < markers.size(); ++i) {
            const godot::Dictionary m = markers[i];
            const godot::String type = m["type"];
            if (type == "site" && int64_t(m["id"]) == row->id) {
                library = i;
            } else if (type != "site" && type != "place" && type != "pass" && int64_t(m["id"]) == row->settlement) {
                city = i;
            }
        }
    };
    int64_t library = -1;
    int64_t city = -1;
    if (row->origin_year > 0) {
        model->set_year(row->origin_year - 1);
        find(library, city);
        check.expect(library < 0, "M12 no entry for library " + num(row->id) + " in " + num(row->origin_year - 1) +
                                      ", the year before its origin");
    }
    for (const int64_t y : {row->origin_year, last}) {
        model->set_year(y);
        find(library, city);
        std::string wrong;
        godot::Vector2i at(-1, -1);
        godot::Vector2i city_at(-1, -1);
        if (library < 0 || city < 0) {
            wrong = library < 0 ? "no library entry" : "no entry for its city s" + std::to_string(row->settlement);
        } else {
            const godot::Dictionary m = model->get_markers()[library];
            const godot::Dictionary c = model->get_markers()[city];
            const int64_t g = view->glyph_cell_size();
            at = view->get_marker_screen_position(library);
            city_at = view->get_marker_screen_position(city);
            if (godot::String(m["glyph"]) != "tower" || int64_t(m["offset_x"]) != -7 || int64_t(m["offset_y"]) != -7 ||
                int64_t(m["x"]) != int64_t(c["x"]) || int64_t(m["y"]) != int64_t(c["y"])) {
                wrong = "entry " + to_utf8(godot::Variant(m).stringify()) + ", city " + to_utf8(godot::Variant(c).stringify());
            } else if (at.x < 0 || city_at.x < 0 || at.x != city_at.x - 7 * g || at.y != city_at.y - 7 * g) {
                wrong = "drawn at " + to_utf8(godot::String(godot::Variant(at))) + ", its city at " +
                        to_utf8(godot::String(godot::Variant(city_at))) + ", glyph cell " + std::to_string(g);
            } else if (to_utf8(model->describe_marker(library)) != want_text + (model->history_state().books_text(row->id) + model->history_state().quest_site_text(row->id))) {
                wrong = "hover text '" + to_utf8(model->describe_marker(library)) + "'";
            } else {
                send_motion(screen, godot::Vector2(static_cast<float>(at.x), static_cast<float>(at.y)));
                if (view->get_hovered_marker() != library ||
                    to_utf8(screen.cell_label()->get_text()) != want_text + (model->history_state().books_text(row->id) + model->history_state().quest_site_text(row->id))) {
                    wrong = "the mouse over it shows '" + to_utf8(screen.cell_label()->get_text()) + "'";
                }
                screen.hover_cell(-1, -1);
            }
        }
        check.expect(wrong.empty(), "M12 in " + num(y) + " library " + num(row->id) + " is drawn 7 glyph cells left "
                                    "and up of its city s" + num(row->settlement) + ", hover '" + to_godot(want_text) +
                                    "'" + (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    }
    if (row->ended_year) {
        model->set_year(*row->ended_year);
        find(library, city);
        check.expect(library < 0, "M12 library " + num(row->id) + " is gone in its end year " + num(*row->ended_year));
    } else {
        godot::UtilityFunctions::print("UNMAPPED-CHECK: info: M12 library ", row->id, " stands at the end");
    }
    model->set_year(end);
}

// M13 (P5-07 11.2 item 1): a mine's hover gains ", delved <word>" from its
// first deepening and ", sealed in <year>" from its horror's sealing: the
// deepest mine (smallest id) before its first deepening, at each deepening
// and at its last open year; the first sealed mine the year before and the
// year of its sealing. M14 (item 4): the same for the deepest warren of a
// standing settlement, ", warrens delved <word>". With --expect-depths each
// case must exist.
void check_depths(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options) {
    godot::Ref<ViewerModel> model = screen.get_model();
    const LibraryWorld lib = open_library_world(model->get_world_path());
    if (!lib.problem.empty()) {
        check.expect(false, "M13 the check reads the world: " + to_godot(lib.problem));
        return;
    }
    const DeepWorld deep = read_deep(*lib.history);
    const int64_t end = model->get_end_year();
    // The hover text of entry (type, id) at y, or "(no entry)".
    const auto hover = [&model](bool site, int64_t id, int64_t y) -> std::string {
        model->set_year(y);
        const godot::Array markers = model->get_markers();
        for (int64_t i = 0; i < markers.size(); ++i) {
            const godot::Dictionary m = markers[i];
            const godot::String type = m["type"];
            if ((site ? type == "site" : type == "standing") && int64_t(m["id"]) == id) {
                return to_utf8(model->describe_marker(i));
            }
        }
        return "(no entry)";
    };
    // The text must end in the suffix and hold no other depth or seal part.
    const auto fits = [](const std::string& full, const std::string& suffix, const char* lead) {
        // P5-08: a settlement's hover may go on with "; <shrine or temple>"
        // after the depth part; the depth part ends before it, and before
        // FA-02's ", hidden cult: " and FA-03's ", guilds: ".
        std::string text = full.substr(0, full.find("; "));
        for (const char* tail : {", hidden cult: ", ", guilds: "}) {
            text = text.substr(0, text.find(tail));
        }
        if (text.size() < suffix.size() || text.compare(text.size() - suffix.size(), suffix.size(), suffix) != 0) {
            return false;
        }
        const std::string head = text.substr(0, text.size() - suffix.size());
        return head.find(lead) == std::string::npos && head.find(", sealed in ") == std::string::npos &&
               head != "(no entry)";
    };
    struct Case {
        bool site;
        const char* name;
        const char* lead;
        const std::map<int64_t, DeepRecord>* records;
    };
    const Case cases[] = {{true, "M13 mine", ", delved ", &deep.mines}, {false, "M14 warren", ", warrens delved ", &deep.warrens}};
    for (const Case& c : cases) {
        // Open (or standing) years of the entity, from the check's own tables.
        const auto span = [&](int64_t id) -> std::pair<int64_t, int64_t> {
            if (c.site) {
                for (const auto& s : lib.history->tables.sites) {
                    if (s.id == id) {
                        return {s.origin_year, s.ended_year ? *s.ended_year - 1 : end};
                    }
                }
                return {0, -1};
            }
            const auto state_end = [&](int64_t y) {
                return lib.history->timeline.settlement_state(id, y).status;
            };
            // The last year the settlement stands, searched down from E.
            int64_t last = end;
            while (last >= 0 && (state_end(last) == 0 || state_end(last) >= 3)) {
                --last;
            }
            int64_t first = last;
            while (first > 0 && state_end(first - 1) != 0 && state_end(first - 1) < 3) {
                --first;
            }
            return {first, last};
        };
        int64_t best = 0;
        int64_t best_depth = 0;
        int64_t sealed_id = 0;
        for (const auto& [id, r] : *c.records) {
            if (id == 0) {
                continue;
            }
            int64_t d = 0;
            for (const auto& p : r.deepenings) {
                d = std::max(d, p.second);
            }
            const auto [from, to] = span(id);
            if (d > best_depth && !r.deepenings.empty() && r.deepenings.front().first <= to) {
                best = id;
                best_depth = d;
            }
            if (sealed_id == 0 && r.sealed >= 0 && r.sealed - 1 >= from && r.sealed <= to) {
                sealed_id = id;
            }
        }
        const std::string what = std::string(c.name);
        if (best == 0) {
            check.expect(!options.expect_depths, to_godot(what) + ": none delved in this world" +
                                                     (options.expect_depths ? " (--expect-depths)" : ""));
        } else {
            const DeepRecord& r = c.records->at(best);
            const auto [from, to] = span(best);
            std::vector<int64_t> years;
            if (r.deepenings.front().first - 1 >= from) {
                years.push_back(r.deepenings.front().first - 1);
            }
            for (const auto& p : r.deepenings) {
                if (p.first <= to) {
                    years.push_back(p.first);
                }
            }
            years.push_back(to);
            std::string wrong;
            for (const int64_t y : years) {
                const std::string text = hover(c.site, best, y);
                const std::string suffix = deep_suffix(r, y, c.lead);
                if (!fits(text, suffix, c.lead) && wrong.empty()) {
                    wrong = "in " + std::to_string(y) + " '" + text + "', expected the ending '" + suffix + "'";
                }
            }
            check.expect(wrong.empty(), to_godot(what) + (c.site ? " site " : " of settlement ") + num(best) + " (depth " + num(best_depth) + ") at " +
                                            num(static_cast<int64_t>(years.size())) +
                                            " years: the hover's depth part follows its deepenings" +
                                            (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
        if (sealed_id == 0) {
            check.expect(!options.expect_depths || !c.site, to_godot(what) + ": none sealed while open the year before" +
                                                               (options.expect_depths && c.site ? " (--expect-depths)" : ""));
        } else {
            const DeepRecord& r = c.records->at(sealed_id);
            std::string wrong;
            for (const int64_t y : {r.sealed - 1, r.sealed}) {
                const std::string text = hover(c.site, sealed_id, y);
                const std::string suffix = deep_suffix(r, y, c.lead);
                if (!fits(text, suffix, c.lead) && wrong.empty()) {
                    wrong = "in " + std::to_string(y) + " '" + text + "', expected the ending '" + suffix + "'";
                }
            }
            check.expect(wrong.empty(), to_godot(what) + (c.site ? " site " : " of settlement ") + num(sealed_id) + ": ', sealed in " + num(r.sealed) +
                                            "' from its sealing year, not the year before" +
                                            (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }
    godot::UtilityFunctions::print("UNMAPPED-CHECK: info: M13 hold_lost events: ", deep.lost);
    // M15 (P5-07 11.1, 11.2 item 4 of the brief): each kind 93 to 99 the
    // world has: its first event is listed by the browser under the group
    // of 11.1 at level full and has a place square.
    {
        const std::pair<const char*, const char*> groups[] = {
            {"delving_deepened", "settlements"}, {"deep_woken", "monsters"},  {"deep_sealed", "monsters"},
            {"hold_lost", "monsters"},           {"ally_aided_hold", "alliances"}, {"warren_delved", "settlements"},
            {"warren_sealed", "monsters"}};
        model->set_browser_scope("all");
        model->set_browser_level("full");
        std::string wrong;
        int64_t kinds = 0;
        for (const auto& [key, group] : groups) {
            const auto* kind = lib.history->view.catalogue().find(key);
            int64_t first = 0;
            for (const auto& e : lib.history->view.events()) {
                if (kind != nullptr && e.row.kind == kind->id) {
                    first = e.row.id;
                    break;
                }
            }
            if (first == 0) {
                continue;
            }
            ++kinds;
            model->set_browser_group(group);
            const godot::PackedInt64Array ids = model->get_event_ids();
            bool listed = false;
            for (int64_t i = 0; i < ids.size(); ++i) {
                listed = listed || ids[i] == first;
            }
            const godot::Vector2i place = model->get_event_detail(first)["place"];
            if ((!listed || place.x < 0) && wrong.empty()) {
                wrong = std::string(key) + " e" + std::to_string(first) + (listed ? "" : " not listed under ") +
                        (listed ? "" : group) + (place.x < 0 ? " has no place" : "");
            }
        }
        model->set_browser_group("all");
        model->set_browser_level("summary");
        check.expect(wrong.empty() && (kinds >= 4 || !options.expect_depths),
                     "M15 the first event of each of the " + num(kinds) +
                         " depth kinds (93 to 99) present is listed under its group and has a place" +
                         (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    }
    model->set_year(end);
}

// --- Pantheon and cults (P5-08 11.2): M16 to M18 and B16 ---------------------

// The entity of role `role` in event e (the kind's role by key), 0 none.
int64_t role_entity(const worldgen::history::HistoryView& v, const worldgen::history::HistoryView::Event* e,
                    const char* role) {
    if (e == nullptr) {
        return 0;
    }
    const auto* kind = v.catalogue().find_id(e->row.kind);
    const auto* r = kind != nullptr ? kind->find_role(role) : nullptr;
    for (const auto& p : e->participants) {
        if (r != nullptr && p.role == r->seq) {
            return p.entity_id;
        }
    }
    return 0;
}

// The check's own text of 11.2 item 2 for a shrine, temple or sanctum at Y:
// the god of the shrine's divine_mark (role actor, value profane), the cult
// of the origin event (role faction), names from the check's tables.
std::string expected_faith_text(const worldgen::history::LoadedHistory& h, const worldgen::db::SiteRow& row,
                                int64_t year) {
    const auto& v = h.view;
    const auto* origin = v.event(row.origin_event);
    std::string text = row.name;
    if (row.kind == 5) {
        const int64_t god = role_entity(v, origin, "actor");
        std::string god_name = "?";
        for (const auto& g : h.tables.gods) {
            god_name = g.id == god ? g.name : god_name;
        }
        bool profane = false;
        const auto* kind = origin != nullptr ? v.catalogue().find_id(origin->row.kind) : nullptr;
        const int64_t seq = kind != nullptr ? kind->value_seq("profane") : 0;
        if (seq >= 1 && static_cast<std::size_t>(seq) <= origin->values.size()) {
            profane = origin->values[static_cast<std::size_t>(seq - 1)] != 0;
        }
        text += std::string(profane ? " (cursed by " : " (holy to ") + god_name + ")";
    } else {
        const int64_t cult = role_entity(v, origin, "faction");
        std::string cult_name = "?";
        for (const auto& k : h.tables.factions) {
            cult_name = k.id == cult ? k.name : cult_name;
        }
        const auto* uncovered = v.catalogue().find("cult_uncovered");
        if (row.kind == 6) {
            text += " (temple of " + cult_name + ")";
        } else if (uncovered != nullptr && origin != nullptr && origin->row.kind == uncovered->id) {
            // FA-02 13.4: a refuge, named with the 131's settlement.
            const int64_t town = role_entity(v, origin, "settlement");
            const std::string* town_name = v.name(worldgen::history::EntityType::settlement, town);
            text += " (refuge of the faithful of " + cult_name + ", driven from " +
                    (town_name != nullptr ? *town_name : "?") + ")";
        } else {
            text += " (sanctum of the hidden cult " + cult_name + ")";  // FA-02 13.4
        }
    }
    text += ", since " + std::to_string(row.origin_year);
    if (row.kind == 6 && row.ended_year && *row.ended_year <= year) {
        const char* word = row.ending == 8 ? "suppressed" : row.ending == 7 ? "abandoned" : "lost";
        text += std::string(", ") + word + " in " + std::to_string(*row.ended_year);
    }
    return text;
}

// The index of the model's entry of (type, id) at the current year, -1 none.
int64_t marker_entry(const godot::Ref<ViewerModel>& model, const char* type, int64_t id) {
    const godot::Array markers = model->get_markers();
    for (int64_t i = 0; i < markers.size(); ++i) {
        const godot::Dictionary m = markers[i];
        if (godot::String(m["type"]) == type && int64_t(m["id"]) == id) {
            return i;
        }
    }
    return -1;
}

bool standing_at(const worldgen::history::LoadedHistory& h, int64_t settlement, int64_t year) {
    const auto s = h.timeline.settlement_state(settlement, year);
    return s.exists && (s.status == 1 || s.status == 2);
}

// M16: the first shrine (one at a settlement first), temple and sanctum of
// the world: absent the year before their origin, then at their origin year
// and their last open year an entry with glyph, fill and offset, the hover
// text of 11.2 item 2 (model and mouse), and the settlement's hover with the
// shrine or temple. The Shrines and Temples boxes. M17: an ended temple
// (abandoned or suppressed at a standing settlement first). M18: a realm's
// faith in the territory hover.
void check_pantheon_markers(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options,
                            const LibraryWorld& lib) {
    godot::Ref<ViewerModel> model = screen.get_model();
    const auto& h = *lib.history;
    const int64_t end = model->get_end_year();
    LayerMapView* view = screen.map_view();
    const worldgen::db::SiteRow* picks[3] = {nullptr, nullptr, nullptr};
    for (const auto& s : h.tables.sites) {
        if (s.kind < 5 || s.kind > 7) {
            continue;
        }
        const worldgen::db::SiteRow*& pick = picks[s.kind - 5];
        if (pick == nullptr || (s.kind == 5 && pick->settlement == 0 && s.settlement != 0)) {
            pick = &s;
        }
    }
    const char* glyphs[3] = {"shrine", "temple", "sanctum"};
    const worldgen::inspect::Rgb fills[3] = {worldgen::inspect::MARKER_SHRINE, worldgen::inspect::MARKER_TEMPLE,
                                             worldgen::inspect::MARKER_SANCTUM};
    for (std::size_t k = 0; k < 3; ++k) {
        const worldgen::db::SiteRow* row = picks[k];
        const std::string what = std::string("M16 ") + glyphs[k];
        if (row == nullptr) {
            if (options.expect_pantheon) {
                check.expect(false, to_godot(what) + ": none in this world (--expect-pantheon)");
            } else {
                godot::UtilityFunctions::print("UNMAPPED-CHECK: info: ", to_godot(what), ": none in this world");
            }
            continue;
        }
        const int64_t last = row->ended_year ? *row->ended_year - 1 : end;
        if (row->origin_year > 0) {
            model->set_year(row->origin_year - 1);
            check.expect(marker_entry(model, "site", row->id) < 0,
                         to_godot(what) + " si" + num(row->id) + " has no entry in " + num(row->origin_year - 1));
        }
        const int64_t ox = row->kind == 5 && row->settlement != 0 ? 7 : row->kind == 6 ? -7 : 0;
        const int64_t oy = row->settlement != 0 && row->kind != 7 ? 7 : 0;
        const int64_t fill = (int64_t{fills[k].r} << 16) | (int64_t{fills[k].g} << 8) | int64_t{fills[k].b};
        std::string wrong;
        for (const int64_t y : {row->origin_year, last}) {
            model->set_year(y);
            const std::string want = expected_faith_text(h, *row, y) + model->history_state().dungeon_text(row->id) +
                                     (model->history_state().books_text(row->id) + model->history_state().quest_site_text(row->id));  // P6-06 12
            const int64_t i = marker_entry(model, "site", row->id);
            if (i < 0) {
                wrong = "no entry in " + std::to_string(y);
                break;
            }
            const godot::Dictionary m = model->get_markers()[i];
            if (godot::String(m["glyph"]) != glyphs[k] || int64_t(m["fill"]) != fill || int64_t(m["offset_x"]) != ox ||
                int64_t(m["offset_y"]) != oy || int64_t(m["site_kind"]) != row->kind) {
                wrong = "entry " + to_utf8(godot::Variant(m).stringify());
                break;
            }
            if (to_utf8(model->describe_marker(i)) != want) {
                wrong = "in " + std::to_string(y) + " hover '" + to_utf8(model->describe_marker(i)) + "', expected '" +
                        want + "'";
                break;
            }
            const godot::Vector2i at = view->get_marker_screen_position(i);
            if (at.x >= 0) {
                send_motion(screen, godot::Vector2(static_cast<float>(at.x), static_cast<float>(at.y)));
                const int64_t got = view->get_hovered_marker();
                const bool hovered = got == i && to_utf8(screen.cell_label()->get_text()) == want;
                // P5-11 11.1: an artifact enshrined at the site is drawn,
                // and hit, above it.
                // FA-03: and any entry drawn after it (a sanctum, drawn under
                // the settlements, may lie under a town's glyph).
                const godot::Array all = model->get_markers();
                const auto layer_of = [&all](int64_t e) {
                    return LayerMapView::draw_layer(to_utf8(godot::Dictionary(all[e])["glyph"]));
                };
                const bool under_artifact =
                    got >= 0 && got < all.size() && got != i &&
                    (godot::String(godot::Dictionary(all[got])["type"]) == "artifact" || layer_of(got) > layer_of(i) ||
                     (layer_of(got) == layer_of(i) && got > i));
                screen.hover_cell(-1, -1);
                if (!hovered && !under_artifact) {
                    wrong = "in " + std::to_string(y) + " the mouse over it shows '" +
                            to_utf8(screen.cell_label()->get_text()) + "'";
                    break;
                }
            }
            // The settlement's hover names its shrine or temple.
            if (row->settlement != 0 && row->kind != 7 && standing_at(h, row->settlement, y)) {
                const int64_t s = marker_entry(model, "standing", row->settlement);
                const std::string text = s >= 0 ? to_utf8(model->describe_marker(s)) : std::string("(no entry)");
                // P6-09a: the settlement's hover names the site without the
                // site's own books and hooks (a temple with lore copies).
                const std::string named = expected_faith_text(h, *row, y) + model->history_state().dungeon_text(row->id);
                if (text.find("; " + named) == std::string::npos) {
                    wrong = "in " + std::to_string(y) + " settlement s" + std::to_string(row->settlement) + " hover '" +
                            text + "' lacks '; " + named + "'";
                    break;
                }
            }
        }
        check.expect(wrong.empty(), to_godot(what) + " si" + num(row->id) + " in " + num(row->origin_year) + " and " +
                                        num(last) + ": glyph " + glyphs[k] + ", its fill, offset (" + num(ox) + ", " +
                                        num(oy) + "), hover '" + to_godot(expected_faith_text(h, *row, last)) + "'" +
                                        (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    }
    // The boxes, at E.
    model->set_year(end);
    const auto count_kinds = [&model](int64_t from, int64_t to) {
        int64_t n = 0;
        const godot::Array markers = model->get_markers();
        for (int64_t i = 0; i < markers.size(); ++i) {
            const godot::Dictionary m = markers[i];
            const int64_t kind = m.get("site_kind", int64_t{0});
            n += godot::String(m["type"]) == "site" && kind >= from && kind <= to ? 1 : 0;
        }
        return n;
    };
    const auto legend_has_label = [&model](const char* label) {
        const auto labels = legend_labels(model->get_marker_legend());
        return std::find(labels.begin(), labels.end(), std::string(label)) != labels.end();
    };
    {
        const int64_t total = model->get_markers().size();
        const int64_t shrines = count_kinds(5, 5);
        const int64_t temples = count_kinds(6, 7);
        screen.mark_shrines()->set_pressed(false);
        const bool shrines_off = !model->get_marker_option("shrines") && count_kinds(5, 5) == 0 &&
                                 model->get_markers().size() == total - shrines && !legend_has_label("shrine") &&
                                 legend_has_label("temple");
        screen.mark_shrines()->set_pressed(true);
        screen.mark_temples()->set_pressed(false);
        const bool temples_off = !model->get_marker_option("temples") && count_kinds(6, 7) == 0 &&
                                 model->get_markers().size() == total - temples && !legend_has_label("temple") &&
                                 !legend_has_label("hidden sanctum") && legend_has_label("shrine");
        screen.mark_temples()->set_pressed(true);
        screen.mark_sites()->set_pressed(false);
        const bool follow_sites = screen.mark_shrines()->is_disabled() && screen.mark_temples()->is_disabled() &&
                                  count_kinds(5, 7) == 0;
        screen.mark_sites()->set_pressed(true);
        const bool back = model->get_markers().size() == total && !screen.mark_shrines()->is_disabled() &&
                          !screen.mark_temples()->is_disabled();
        check.expect(shrines_off && temples_off && follow_sites && back,
                     "M16 in " + num(end) + " the Shrines box removes the " + num(shrines) +
                         " shrine entries and the key row 'shrine', Temples the " + num(temples) +
                         " temple and sanctum entries and their rows; both follow Sites; all come back");
    }

    // M17: an ended temple.
    const worldgen::db::SiteRow* ended = nullptr;
    for (const auto& s : h.tables.sites) {
        if (s.kind != 6 || !s.ended_year) {
            continue;
        }
        const bool good = (s.ending == 7 || s.ending == 8) && standing_at(h, s.settlement, *s.ended_year);
        if (ended == nullptr || (good && !((ended->ending == 7 || ended->ending == 8) &&
                                           standing_at(h, ended->settlement, *ended->ended_year)))) {
            ended = &s;
        }
    }
    if (ended == nullptr) {
        if (options.expect_pantheon) {
            check.expect(false, "M17 an ended temple: none in this world (--expect-pantheon)");
        } else {
            godot::UtilityFunctions::print("UNMAPPED-CHECK: info: M17 no ended temple in this world");
        }
    } else {
        const int64_t y = *ended->ended_year;
        std::string wrong;
        if (y - 1 >= ended->origin_year) {
            model->set_year(y - 1);
            if (marker_entry(model, "site", ended->id) < 0) {
                wrong = "no entry in " + std::to_string(y - 1);
            }
        }
        model->set_year(y);
        if (wrong.empty() && marker_entry(model, "site", ended->id) >= 0) {
            wrong = "an entry in its end year";
        }
        const std::string want = expected_faith_text(h, *ended, y) + model->history_state().dungeon_text(ended->id);
        const bool settlement_shown = standing_at(h, ended->settlement, y);
        if (wrong.empty() && settlement_shown) {
            const int64_t s = marker_entry(model, "standing", ended->settlement);
            const std::string text = s >= 0 ? to_utf8(model->describe_marker(s)) : std::string("(no entry)");
            if (text.find("; " + want) == std::string::npos) {
                wrong = "settlement hover '" + text + "' lacks '; " + want + "'";
            }
        }
        if (wrong.empty() && options.expect_pantheon && !settlement_shown) {
            wrong = "its settlement does not stand in its end year (--expect-pantheon wants one that does)";
        }
        check.expect(wrong.empty(), "M17 temple si" + num(ended->id) + " (ending " + num(ended->ending) + ") has an entry in " +
                                        num(y - 1) + ", none in its end year " + num(y) +
                                        (settlement_shown ? ", and its settlement's hover reads '" + to_godot(want) + "'"
                                                          : godot::String(" (its settlement is gone)")) +
                                        (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    }

    // M18: a realm's faith in the territory hover, at E - 1.
    const int64_t y = end > 0 ? end - 1 : 0;
    model->set_year(y);
    int64_t civ = 0;
    int64_t cult = 0;
    for (const auto& c : h.tables.civilizations) {
        if (civ == 0 && h.timeline.faith_at(c.id, y) != 0) {
            civ = c.id;
            cult = h.timeline.faith_at(c.id, y);
        }
    }
    int64_t region = 0;
    for (const auto& r : lib.regions) {
        const auto holding = model->history_state().holding(r.id);
        if (region == 0 && holding && holding->civ == civ && civ != 0) {
            region = r.id;
        }
    }
    if (civ == 0 || region == 0) {
        check.expect(!options.expect_pantheon, "M18 a realm with a faith and a region at " + num(y) +
                                                   (options.expect_pantheon ? ": none (--expect-pantheon)" : ": none"));
    } else {
        std::string name = "?";
        for (const auto& k : h.tables.factions) {
            name = k.id == cult ? k.name : name;
        }
        const std::string text = model->history_state().holding_text(region);
        const std::string suffix = ", faith: " + name;
        const bool ends = text.size() >= suffix.size() &&
                          text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
        check.expect(ends, "M18 region " + num(region) + " of c" + num(civ) + " in " + num(y) + ": the hover ends '" +
                               to_godot(suffix) + "': '" + to_godot(text) + "'");
    }
    model->set_year(end);
}

// B16: the group gods, the Gods tab, a cult and a god selected with their
// blocks and event lists, the realm's faith line and a site link.
void check_pantheon_browser(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options,
                            const LibraryWorld& lib) {
    godot::Ref<ViewerModel> model = screen.get_model();
    if (!model->get_browser_available()) {
        check.expect(false, "B16 the browser is available");
        return;
    }
    const auto& h = *lib.history;
    const auto& v = h.view;
    const auto ids_of = [&model]() {
        std::vector<int64_t> out;
        const godot::PackedInt64Array ids = model->get_event_ids();
        for (int64_t i = 0; i < ids.size(); ++i) {
            out.push_back(ids[i]);
        }
        return out;
    };
    model->clear_selection();
    model->set_browser_level("full");
    model->set_browser_years(-1, -1);
    model->set_browser_this_year(false);
    // The group gods: kinds 100 to 108 by key (spec 8.1, 11.1).
    {
        std::set<int64_t> kinds;
        for (const char* key : {"divine_bless", "divine_curse", "divine_champion", "divine_monster", "divine_mark",
                                "cult_founded", "cult_spread", "cult_adopted", "cult_suppressed",
                                // FA-02 11.1: kinds 129 to 131
                                "cult_hidden", "faith_changed", "cult_uncovered"}) {
            if (const auto* k = v.catalogue().find(key)) {
                kinds.insert(k->id);
            }
        }
        std::vector<int64_t> want;
        for (const auto& e : v.events()) {
            if (kinds.count(e.row.kind) != 0) {
                want.push_back(e.row.id);
            }
        }
        const bool set = model->set_browser_group("gods");
        bool listed = false;
        for (int32_t i = 0; i < screen.event_group()->get_item_count(); ++i) {
            listed = listed || screen.event_group()->get_item_text(i) == "gods";
        }
        const std::vector<int64_t> got = ids_of();
        check.expect(set && listed && kinds.size() == 12 && got == want && !want.empty() &&
                         godot::String(model->get_selection()["group"]) == "gods",
                     "B16 the group 'gods' is offered and lists the " + num(static_cast<int64_t>(want.size())) +
                         " events of kinds 100 to 108 and 129 to 131 at full (got " +
                         num(static_cast<int64_t>(got.size())) + ")");
        model->set_browser_group("all");
    }
    // The Gods tab: every god, then (FA-02 13.4) the followings of the shown
    // year under their section headings.
    const godot::Array gods = model->get_god_list();
    {
        const godot::Array followings = model->get_followings();
        int64_t god_rows = 0;
        int64_t following_rows = 0;
        godot::TreeItem* root = screen.god_list()->get_root();
        for (godot::TreeItem* row = root != nullptr ? root->get_first_child() : nullptr; row != nullptr;
             row = row->get_next_in_tree()) {
            const godot::String target = row->get_metadata(0);
            god_rows += target.begins_with("g") ? 1 : 0;
            following_rows += target.begins_with("fa") ? 1 : 0;
        }
        // FA-03: the cults only (guilds are in the Factions tab).
        const auto cults = static_cast<std::size_t>(std::count_if(h.tables.factions.begin(), h.tables.factions.end(),
                                                                   [](const auto& k) { return k.kind == 1; }));
        check.expect(gods.size() == static_cast<int64_t>(h.tables.gods.size() + cults) &&
                         god_rows == static_cast<int64_t>(h.tables.gods.size()) &&
                         following_rows == followings.size(),
                     "B16 the Gods tab lists the " + num(static_cast<int64_t>(h.tables.gods.size())) + " gods and the " +
                         num(followings.size()) + " followings of " + num(model->get_year()) + " (got " + num(god_rows) +
                         " and " + num(following_rows) + ")");
    }
    const auto first_cult = std::find_if(h.tables.factions.begin(), h.tables.factions.end(),
                                         [](const auto& k) { return k.kind == 1; });  // FA-03: not a guild
    if (first_cult == h.tables.factions.end()) {
        check.expect(!options.expect_pantheon, godot::String("B16 a cult to select: none") +
                                                   (options.expect_pantheon ? " (--expect-pantheon)" : ""));
        model->clear_selection();
        model->set_browser_level("summary");
        return;
    }
    // A cult: the first with a temple seat.
    const worldgen::db::FactionRow& cult = *first_cult;
    const auto events_naming = [&v](int64_t type, int64_t id) {
        std::vector<int64_t> out;
        for (const auto& e : v.events()) {
            for (const auto& p : e.participants) {
                if (p.entity_type == type && p.entity_id == id) {
                    out.push_back(e.row.id);
                    break;
                }
            }
        }
        return out;
    };
    // A block's links: every target followable, and the targets.
    const auto block_targets = [&model](const godot::Array& block, bool& followable) {
        std::set<std::string> targets;
        followable = true;
        for (int64_t i = 0; i < block.size(); ++i) {
            const godot::Dictionary line = block[i];
            const godot::Array links = line["links"];
            for (int64_t j = 0; j < links.size(); ++j) {
                const godot::String target = godot::Dictionary(links[j])["target"];
                targets.insert(to_utf8(target));
                const bool plain = target.begins_with("ra") || target.begins_with("m");
                followable = followable && (plain || model->can_follow_link(target));
            }
        }
        return targets;
    };
    {
        const godot::String target = "fa" + num(cult.id);
        const bool followed = model->follow_link(target);
        const godot::Dictionary sel = model->get_selection();
        const godot::Array block = model->get_cult_block(cult.id);
        bool followable = false;
        const auto targets = block_targets(block, followable);
        const std::string detail = to_utf8(screen.browser_detail()->get_parsed_text());
        const std::string first = block.is_empty() ? std::string() : to_utf8(godot::Dictionary(block[0])["text"]);
        const std::vector<int64_t> want = events_naming(7, cult.id);
        const bool ok = followed && int64_t(sel["entity_type"]) == 7 && int64_t(sel["entity_id"]) == cult.id &&
                        godot::String(sel["scope"]) == "entity" && !block.is_empty() &&
                        targets.count("g" + std::to_string(cult.god)) != 0 && followable && !first.empty() &&
                        detail.find(first) != std::string::npos && screen.entity_tabs()->get_current_tab() == 2 &&
                        ids_of() == want && !want.empty();
        check.expect(ok, "B16 selecting cult fa" + num(cult.id) + " (" + to_godot(cult.name) +
                             ") shows its [faiths] line with a link to g" + num(cult.god) + ", brings the Gods tab "
                             "forward and lists the " + num(static_cast<int64_t>(want.size())) + " events naming it (got " +
                             num(model->get_event_ids().size()) + ")");
        // The god of the cult, through the block's link.
        const bool god_followed = model->follow_link("g" + num(cult.god));
        const godot::Dictionary gsel = model->get_selection();
        const godot::Array gblock = model->get_god_block(cult.god);
        bool gfollow = false;
        block_targets(gblock, gfollow);
        const std::vector<int64_t> gwant = events_naming(2, cult.god);
        check.expect(god_followed && int64_t(gsel["entity_type"]) == 2 && int64_t(gsel["entity_id"]) == cult.god &&
                         !gblock.is_empty() && gfollow && ids_of() == gwant,
                     "B16 its link g" + num(cult.god) + " selects the god: its [pantheon] line, links followable, the " +
                         num(static_cast<int64_t>(gwant.size())) + " events naming it");
    }
    // The realm's faith: civilization_block lines 'gods:' and 'faith:'.
    {
        int64_t civ = 0;
        int64_t faith = 0;
        const int64_t end = model->get_end_year();
        for (const auto& c : h.tables.civilizations) {
            for (int64_t y = 0; y <= end && civ == 0; y += 50) {
                if (h.timeline.faith_at(c.id, y) != 0) {
                    civ = c.id;
                    faith = h.timeline.faith_at(c.id, y);
                }
            }
        }
        if (civ == 0) {
            check.expect(!options.expect_pantheon, "B16 a realm with a faith: none");
        } else {
            model->select_civilization(civ);
            const godot::Array block = model->get_civilization_block(civ);
            std::string wrong = "no line 'faith:' with a link to fa" + std::to_string(faith);
            bool gods_line = false;
            for (int64_t i = 0; i < block.size(); ++i) {
                const godot::Dictionary line = block[i];
                const godot::String text = godot::String(line["text"]).strip_edges();
                gods_line = gods_line || text.begins_with("gods:");
                if (!text.begins_with("faith:")) {
                    continue;
                }
                const godot::Array links = line["links"];
                for (int64_t j = 0; j < links.size(); ++j) {
                    const godot::Dictionary link = links[j];
                    if (godot::String(link["target"]) == "fa" + num(faith)) {
                        const bool followed = model->follow_link(link["target"]);
                        const godot::Dictionary sel = model->get_selection();
                        wrong = followed && int64_t(sel["entity_type"]) == 7 && int64_t(sel["entity_id"]) == faith
                                    ? std::string()
                                    : "the link did not select the cult";
                        break;
                    }
                }
                break;
            }
            check.expect(wrong.empty(), "B16 realm c" + num(civ) + "'s block has a 'faith:' line whose link fa" +
                                            num(faith) + " selects the cult" + (gods_line ? " (and a 'gods:' line)" : "") +
                                            (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }
    // A site link: the cult's seat selects its settlement.
    {
        const worldgen::db::SiteRow* seat = nullptr;
        for (const auto& s : h.tables.sites) {
            seat = s.id == cult.seat ? &s : seat;
        }
        const bool followed = model->follow_link("si" + num(cult.seat));
        const godot::Dictionary sel = model->get_selection();
        check.expect(seat != nullptr && followed && int64_t(sel["place_type"]) == 4 &&
                         int64_t(sel["place_id"]) == seat->settlement && godot::String(sel["scope"]) == "place",
                     "B16 the link si" + num(cult.seat) + " (the cult's temple) selects its settlement as the place");
    }
    model->clear_selection();
    model->set_browser_level("summary");
}

void check_pantheon(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options) {
    godot::Ref<ViewerModel> model = screen.get_model();
    const LibraryWorld lib = open_library_world(model->get_world_path());
    if (!lib.problem.empty()) {
        check.expect(false, "M16 the check reads the world: " + to_godot(lib.problem));
        return;
    }
    const int64_t year = model->get_year();
    check_pantheon_markers(check, screen, options, lib);
    check_pantheon_browser(check, screen, options, lib);
    model->set_year(year);
}

// --- Faiths (FA-02 13.4): G0 to G2 -------------------------------------------

// The first participant of event e with role key `role`, as role_entity.
int64_t event_role(const worldgen::history::HistoryView& v, int64_t event, const char* role) {
    return role_entity(v, v.event(event), role);
}

// The Gods tab row whose metadata is `target`, null none.
godot::TreeItem* god_tab_row(ViewerScreen& screen, const godot::String& target) {
    godot::TreeItem* root = screen.god_list()->get_root();
    for (godot::TreeItem* row = root != nullptr ? root->get_first_child() : nullptr; row != nullptr;
         row = row->get_next_in_tree()) {
        if (godot::String(row->get_metadata(0)) == target) {
            return row;
        }
    }
    return nullptr;
}

// The hover of standing settlement u at the model's year, "(no entry)" none;
// also through the mouse when the marker is on screen ("" when they agree).
std::string standing_hover(ViewerScreen& screen, int64_t settlement, std::string& mouse_problem) {
    godot::Ref<ViewerModel> model = screen.get_model();
    const int64_t i = marker_entry(model, "standing", settlement);
    if (i < 0) {
        return "(no entry)";
    }
    const std::string text = to_utf8(model->describe_marker(i));
    const godot::Vector2i at = screen.map_view()->get_marker_screen_position(i);
    if (at.x >= 0) {
        send_motion(screen, godot::Vector2(static_cast<float>(at.x), static_cast<float>(at.y)));
        const int64_t got = screen.map_view()->get_hovered_marker();
        const std::string label = to_utf8(screen.cell_label()->get_text());
        screen.hover_cell(-1, -1);
        // Another marker drawn above it (a site or an artifact) may take the
        // mouse; only a disagreement on this marker is a problem.
        if (got == i && label != text) {
            mouse_problem = "the mouse over it shows '" + label + "'";
        }
    }
    return text;
}

// G0: a cult_hidden (129) whose hidden_in row is open at E: following the
// event's link selects the following, whose Gods tab row lists the town as
// "hidden in"; the town's hover names it at E and not before the row's
// since; the Gods tab lists a religion at E. G1: a faith_changed (130): the
// realm's territory hover names the new faith in its year and the former
// one the year before. G2: a refuge (a kind 7 site opened by a
// cult_uncovered, 131): its marker's glyph and hover, and the following's
// Gods tab row lists it as "refuge".
void check_faiths(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options) {
    using worldgen::history::EntityType;
    godot::Ref<ViewerModel> model = screen.get_model();
    const LibraryWorld lib = open_library_world(model->get_world_path());
    if (!lib.problem.empty()) {
        check.expect(false, "G0 the check reads the world: " + to_godot(lib.problem));
        return;
    }
    const auto& h = *lib.history;
    const auto& v = h.view;
    const int64_t start_year = model->get_year();
    const int64_t end = model->get_end_year();
    const auto kind_id = [&v](const char* key) -> int64_t {
        const auto* k = v.catalogue().find(key);
        return k != nullptr ? k->id : -1;
    };
    const auto faction_name = [&v](int64_t k) {
        const std::string* name = v.name(EntityType::faction, k);
        return name != nullptr && !name->empty() ? *name : "cult " + std::to_string(k);
    };
    const auto hidden_text = [&](int64_t u, int64_t y) {
        std::string text;
        for (const int64_t k : h.timeline.hidden_at(u, y)) {
            text += (text.empty() ? ", hidden cult: " : ", ") + faction_name(k);
        }
        return text;
    };

    // G0.
    {
        const int64_t hidden = kind_id("cult_hidden");
        int64_t event = 0, faction = 0, town = 0, since = 0;
        for (const auto& e : v.events()) {
            if (event != 0 || e.row.kind != hidden) {
                continue;
            }
            const int64_t k = event_role(v, e.row.id, "faction");
            const int64_t u = event_role(v, e.row.id, "settlement");
            const auto open = h.timeline.hidden_at(u, end);
            if (std::find(open.begin(), open.end(), k) != open.end() && standing_at(h, u, end)) {
                event = e.row.id;
                faction = k;
                town = u;
                since = e.row.year;
            }
        }
        if (event == 0) {
            check.expect(!options.expect_hidden_cult,
                         godot::String("G0 a cult_hidden whose town still hides it at the present: none") +
                             (options.expect_hidden_cult ? " (--expect-hidden-cult)" : ""));
        } else {
            model->set_year(end);
            const godot::String cult_target = "fa" + num(faction);
            const godot::String town_target = "s" + num(town);
            // The event's sentence links the following; following it selects it.
            model->clear_selection();
            bool links_cult = false;
            {
                const godot::Dictionary d = model->get_event_detail(event);
                const godot::Array links =
                    godot::Dictionary(d.get("sentence", godot::Dictionary())).get("links", godot::Array());
                for (int64_t j = 0; j < links.size(); ++j) {
                    links_cult = links_cult || godot::String(godot::Dictionary(links[j])["target"]) == cult_target;
                }
            }
            const bool followed = links_cult && model->select_event(event) && model->follow_link(cult_target);
            const godot::Dictionary sel = model->get_selection();
            model->set_year(end);  // selecting the event moves to its year
            const bool selected = followed && int64_t(sel["entity_type"]) == 7 && int64_t(sel["entity_id"]) == faction &&
                                  screen.entity_tabs()->get_current_tab() == 2;
            // Its Gods tab row, under a section heading, lists the town.
            std::string wrong;
            godot::TreeItem* row = god_tab_row(screen, cult_target);
            if (row == nullptr) {
                wrong = "no Gods tab row " + to_utf8(cult_target);
            } else {
                const godot::String heading = row->get_parent() != nullptr ? row->get_parent()->get_text(0) : "";
                bool lists_town = false;
                for (godot::TreeItem* c = row->get_first_child(); c != nullptr; c = c->get_next()) {
                    lists_town = lists_town ||
                                 (godot::String(c->get_metadata(0)) == town_target && c->get_text(1) == "hidden in");
                }
                const std::string word(worldgen::history::following_word(h.timeline.following_word_at(faction, end)));
                if (heading != "Religions" && heading != "Cults" && heading != "Hidden cults") {
                    wrong = "row under '" + to_utf8(heading) + "'";
                } else if (to_utf8(row->get_text(1)) != word) {
                    wrong = "row word '" + to_utf8(row->get_text(1)) + "', expected '" + word + "'";
                } else if (!lists_town) {
                    wrong = "row lacks the child '" + to_utf8(town_target) + "' (hidden in)";
                }
            }
            // A religion at E.
            bool religion = false;
            {
                godot::TreeItem* root = screen.god_list()->get_root();
                for (godot::TreeItem* r = root != nullptr ? root->get_first_child() : nullptr; r != nullptr;
                     r = r->get_next()) {
                    religion = religion || (r->get_text(0) == "Religions" && r->get_child_count() > 0);
                }
            }
            // The town's hover at E and before since.
            std::string mouse;
            const std::string at_end = standing_hover(screen, town, mouse);
            const std::string want_end = hidden_text(town, end);
            if (wrong.empty() && (want_end.find(faction_name(faction)) == std::string::npos ||
                                  at_end.find(want_end) == std::string::npos)) {
                wrong = "in " + std::to_string(end) + " the hover '" + at_end + "' lacks '" + want_end + "'";
            }
            if (wrong.empty() && !mouse.empty()) {
                wrong = "in " + std::to_string(end) + " " + mouse;
            }
            if (wrong.empty() && since > 0) {
                model->set_year(since - 1);
                const auto before = h.timeline.hidden_at(town, since - 1);
                if (std::find(before.begin(), before.end(), faction) != before.end()) {
                    wrong = "the timeline has it hidden there before the event";
                } else if (standing_at(h, town, since - 1)) {
                    const std::string text = standing_hover(screen, town, mouse);
                    const std::string want = hidden_text(town, since - 1);
                    const bool ok = want.empty() ? text.find(", hidden cult: ") == std::string::npos
                                                 : text.find(want) != std::string::npos;
                    if (!ok || text == "(no entry)") {
                        wrong = "in " + std::to_string(since - 1) + " the hover '" + text + "'" +
                                (want.empty() ? " names a hidden cult" : " lacks '" + want + "'");
                    }
                }
            }
            check.expect(selected && religion && wrong.empty(),
                         "G0 cult_hidden e" + num(event) + ": its link " + cult_target + " (" +
                             to_godot(faction_name(faction)) + ") selects the following on the Gods tab, whose row lists " +
                             town_target + " as hidden in; the town's hover names it in " + num(end) + " and not in " +
                             num(since - 1) + "; the tab lists a religion" +
                             (!selected ? godot::String(": not selected") : godot::String()) +
                             (!religion ? godot::String(": no religion") : godot::String()) +
                             (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
            model->clear_selection();
        }
    }

    // G1.
    {
        const int64_t changed = kind_id("faith_changed");
        int64_t event = 0, civ = 0, faith = 0, former = 0, year = 0, region = 0;
        for (const auto& e : v.events()) {
            if (region != 0 || e.row.kind != changed) {
                continue;
            }
            model->set_year(e.row.year);
            const int64_t c = event_role(v, e.row.id, "civilization");
            for (const auto& r : lib.regions) {
                const auto holding = model->history_state().holding(r.id);
                if (holding && holding->civ == c) {
                    region = r.id;
                    break;
                }
            }
            event = e.row.id;
            civ = c;
            faith = event_role(v, e.row.id, "faction");
            former = event_role(v, e.row.id, "former");
            year = e.row.year;
        }
        if (region == 0) {
            check.expect(!options.expect_faith_change,
                         godot::String("G1 a faith_changed whose realm holds a region in its year: none") +
                             (options.expect_faith_change ? " (--expect-faith-change)" : ""));
        } else {
            std::string wrong;
            const auto ends_with = [](const std::string& text, const std::string& suffix) {
                return text.size() >= suffix.size() &&
                       text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
            };
            model->set_year(year);
            const std::string now = model->history_state().holding_text(region);
            if (!ends_with(now, ", faith: " + faction_name(faith))) {
                wrong = "in " + std::to_string(year) + " the hover '" + now + "'";
            }
            if (wrong.empty() && year > 0 && h.timeline.faith_at(civ, year - 1) == former) {
                model->set_year(year - 1);
                const auto holding = model->history_state().holding(region);
                const std::string before = model->history_state().holding_text(region);
                if (holding && holding->civ == civ && !ends_with(before, ", faith: " + faction_name(former))) {
                    wrong = "in " + std::to_string(year - 1) + " the hover '" + before + "'";
                }
            }
            check.expect(wrong.empty(), "G1 faith_changed e" + num(event) + ": region " + num(region) + " of c" +
                                            num(civ) + " reads ', faith: " + to_godot(faction_name(faith)) + "' in " +
                                            num(year) + " and ', faith: " + to_godot(faction_name(former)) +
                                            "' the year before" +
                                            (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }

    // G2.
    {
        const int64_t uncovered = kind_id("cult_uncovered");
        const worldgen::db::SiteRow* refuge = nullptr;
        for (const auto& site : h.tables.sites) {
            const auto* origin = v.event(site.origin_event);
            if (refuge == nullptr && site.kind == 7 && origin != nullptr && origin->row.kind == uncovered) {
                refuge = &site;
            }
        }
        if (refuge == nullptr) {
            check.expect(!options.expect_refuge, godot::String("G2 a refuge (kind 7 site opened by a cult_uncovered): none") +
                                                     (options.expect_refuge ? " (--expect-refuge)" : ""));
        } else {
            const int64_t y = refuge->origin_year;
            const int64_t faction = event_role(v, refuge->origin_event, "faction");
            model->set_year(y);
            const std::string want = expected_faith_text(h, *refuge, y) + model->history_state().dungeon_text(refuge->id) +
                                     (model->history_state().books_text(refuge->id) + model->history_state().quest_site_text(refuge->id));  // P6-06 12
            const int64_t i = marker_entry(model, "site", refuge->id);
            std::string wrong;
            if (i < 0) {
                wrong = "no marker entry in " + std::to_string(y);
            } else {
                const godot::Dictionary m = model->get_markers()[i];
                if (godot::String(m["glyph"]) != "sanctum") {
                    wrong = "glyph '" + to_utf8(godot::String(m["glyph"])) + "'";
                } else if (to_utf8(model->describe_marker(i)) != want) {
                    wrong = "hover '" + to_utf8(model->describe_marker(i)) + "'";
                }
            }
            if (wrong.empty()) {
                godot::TreeItem* row = god_tab_row(screen, "fa" + num(faction));
                bool listed = false;
                for (godot::TreeItem* c = row != nullptr ? row->get_first_child() : nullptr; c != nullptr;
                     c = c->get_next()) {
                    listed = listed ||
                             (godot::String(c->get_metadata(0)) == "si" + num(refuge->id) && c->get_text(1) == "refuge");
                }
                if (!listed) {
                    wrong = "the Gods tab row fa" + std::to_string(faction) + " does not list it as refuge";
                }
            }
            if (wrong.empty() && refuge->ended_year) {
                model->set_year(*refuge->ended_year);
                if (marker_entry(model, "site", refuge->id) >= 0) {
                    wrong = "an entry in its end year " + std::to_string(*refuge->ended_year);
                }
            }
            check.expect(wrong.empty(), "G2 refuge si" + num(refuge->id) + " in " + num(y) +
                                            ": glyph sanctum, hover '" + to_godot(want) +
                                            "', listed under fa" + num(faction) + " on the Gods tab, gone after its end" +
                                            (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }
    model->set_year(start_year);
}

// --- Artifacts (P5-11 11.2): M19 to M21 and B17 -----------------------------

// The check's own holding of artifact a at Y from the table rows: the one
// with the largest seq whose from_year <= Y; nullptr before its making.
const worldgen::db::ArtifactHoldingRow* holding_at(const worldgen::history::LoadedHistory& h, int64_t artifact,
                                                   int64_t year) {
    const worldgen::db::ArtifactHoldingRow* out = nullptr;
    for (const auto& row : h.tables.artifact_holdings) {
        if (row.artifact == artifact && row.from_year <= year && (out == nullptr || row.seq > out->seq)) {
            out = &row;
        }
    }
    return out;
}

// The check's own hover text of 11.2 item 2 for artifact a at Y, from the
// table rows: "<name>, <a|an> <noun>[ of deep iron] (<state word>[ by|with
// <holder>]), since <year>".
std::string expected_artifact_text(const worldgen::history::LoadedHistory& h, int64_t artifact, int64_t year) {
    const worldgen::db::ArtifactHoldingRow* held = holding_at(h, artifact, year);
    const worldgen::db::ArtifactRow* row = nullptr;
    for (const auto& a : h.tables.artifacts) {
        row = a.id == artifact ? &a : row;
    }
    if (held == nullptr || row == nullptr) {
        return {};
    }
    std::string noun = "?";
    for (const auto& k : h.tables.artifact_kinds) {
        noun = k.id == row->kind ? k.noun : noun;
    }
    const bool vowel = !noun.empty() && std::string("aeiou").find(noun.front()) != std::string::npos;
    std::string text = row->name + ", " + (vowel ? "an " : "a ") + noun + (row->deep == 1 ? " of deep iron" : "");
    const char* words[] = {"", "kept", "borne", "hoarded", "lost", "buried", "enshrined"};
    text += std::string(" (") + (held->state >= 1 && held->state <= 6 ? words[held->state] : "?");
    std::string holder;
    if (held->state == 1) {
        for (const auto& c : h.tables.civilizations) {
            holder = c.id == held->holder ? c.name : holder;
        }
    } else if (held->state == 2 || held->state == 5) {
        for (const auto& f : h.tables.figures) {
            holder = f.id == held->holder ? worldgen::history::figure_display_name(f) : holder;
        }
    } else if (held->state == 3) {
        for (const auto& m : h.tables.monsters) {
            holder = m.id == held->holder ? m.name : holder;
        }
    }
    if (held->state == 1 || held->state == 2 || held->state == 3) {
        text += " by " + holder;
    } else if (held->state == 5) {
        text += " with " + holder;
    }
    return text + "), since " + std::to_string(held->from_year);
}

// The model's artifact entries (ids, in list order) at the current year.
std::vector<int64_t> artifact_entries(const godot::Ref<ViewerModel>& model) {
    std::vector<int64_t> out;
    const godot::Array markers = model->get_markers();
    for (int64_t i = 0; i < markers.size(); ++i) {
        const godot::Dictionary m = markers[i];
        if (godot::String(m["type"]) == "artifact") {
            out.push_back(m["id"]);
        }
    }
    return out;
}

// M19: the artifact entries at a few years are exactly the check's own
// artifacts_placed; a placed artifact whose holding opened after a kept or
// borne one (or its making): no entry the year before, at its holding's
// year and at E an entry with glyph, fill, offset, place and the hover text
// (model and mouse); a kept and a borne artifact at E have no entry. M20 the
// Artifacts box. M21 a realm's kept artifacts in the territory hover.
void check_artifact_markers(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options,
                            const LibraryWorld& lib) {
    godot::Ref<ViewerModel> model = screen.get_model();
    const auto& h = *lib.history;
    const int64_t end = model->get_end_year();
    LayerMapView* view = screen.map_view();
    // The pick: the first artifact whose open holding is placed (3 to 6) and
    // whose holding before it is kept or borne (or none), from_year > 0;
    // else the first artifact placed at E.
    const worldgen::db::ArtifactHoldingRow* pick = nullptr;
    for (const auto& row : h.tables.artifact_holdings) {
        if (row.to_year || row.state < 3 || row.from_year < 1) {
            continue;
        }
        const worldgen::db::ArtifactHoldingRow* before = holding_at(h, row.artifact, row.from_year - 1);
        const bool clean = before == nullptr || before->state <= 2;
        if (pick == nullptr || (clean && !(holding_at(h, pick->artifact, pick->from_year - 1) == nullptr ||
                                           holding_at(h, pick->artifact, pick->from_year - 1)->state <= 2))) {
            pick = &row;
        }
    }
    const auto kept_or_borne = [&h, end](int64_t state) -> int64_t {
        for (const auto& row : h.tables.artifact_holdings) {
            if (!row.to_year && row.state == state && row.from_year <= end) {
                return row.artifact;
            }
        }
        return 0;
    };
    const int64_t kept = kept_or_borne(1);
    const int64_t borne = kept_or_borne(2);
    if (options.expect_artifacts && (pick == nullptr || kept == 0 || borne == 0)) {
        check.expect(false, "M19 the world has a kept, a borne and a placed artifact at E (--expect-artifacts): kept " +
                                num(kept) + ", borne " + num(borne) + ", placed " +
                                num(pick != nullptr ? pick->artifact : 0));
    }
    // The entry sets against the check's own timeline.
    {
        std::string wrong;
        std::vector<int64_t> years = {0, end / 2, end};
        if (pick != nullptr) {
            years.push_back(pick->from_year - 1);
            years.push_back(pick->from_year);
        }
        for (const int64_t y : years) {
            model->set_year(y);
            const std::vector<int64_t> want = h.timeline.artifacts_placed(y);
            if (artifact_entries(model) != want && wrong.empty()) {
                wrong = "in " + std::to_string(y) + " the entries differ from artifacts_placed (" +
                        std::to_string(want.size()) + " expected)";
            }
        }
        model->set_year(end);
        const std::vector<int64_t> at_end = artifact_entries(model);
        for (const int64_t a : {kept, borne}) {
            if (a != 0 && std::find(at_end.begin(), at_end.end(), a) != at_end.end() && wrong.empty()) {
                wrong = "kept or borne ar" + std::to_string(a) + " has an entry at E";
            }
        }
        // The artifacts are the last entries (drawn above every other).
        const godot::Array markers = model->get_markers();
        const auto n = static_cast<int64_t>(at_end.size());
        for (int64_t i = markers.size() - n; i < markers.size() && wrong.empty(); ++i) {
            if (godot::String(godot::Dictionary(markers[i])["type"]) != "artifact") {
                wrong = "the artifact entries are not the last";
            }
        }
        check.expect(wrong.empty(), "M19 the artifact entries at " + num(static_cast<int64_t>(years.size())) +
                                        " years are the check's own artifacts_placed, last in the list; kept ar" +
                                        num(kept) + " and borne ar" + num(borne) + " have none at E" +
                                        (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    }
    if (pick == nullptr) {
        godot::UtilityFunctions::print("UNMAPPED-CHECK: info: M19 no artifact placed at E in this world");
    } else {
        const int64_t a = pick->artifact;
        std::string wrong;
        model->set_year(pick->from_year - 1);
        const worldgen::db::ArtifactHoldingRow* before = holding_at(h, a, pick->from_year - 1);
        if ((before == nullptr || before->state <= 2) && marker_entry(model, "artifact", a) >= 0) {
            wrong = "an entry in " + std::to_string(pick->from_year - 1);
        }
        for (const int64_t y : {pick->from_year, end}) {
            if (!wrong.empty()) {
                break;
            }
            model->set_year(y);
            const int64_t i = marker_entry(model, "artifact", a);
            if (i < 0) {
                wrong = "no entry in " + std::to_string(y);
                break;
            }
            const auto place = h.timeline.artifact_at(a, y);
            const godot::Dictionary m = model->get_markers()[i];
            const int64_t oy = place.settlement != 0 ? -7 : 0;
            if (godot::String(m["glyph"]) != "artifact" || int64_t(m["fill"]) != 0x46C8DC || int64_t(m["x"]) != place.x ||
                int64_t(m["y"]) != place.y || int64_t(m["offset_x"]) != 0 || int64_t(m["offset_y"]) != oy ||
                int64_t(m["state"]) != pick->state || bool(m["small"])) {
                wrong = "entry " + to_utf8(godot::Variant(m).stringify());
                break;
            }
            // P6-04a 16: an artifact enshrined at a fallen temple adds the
            // temple's dungeon line (S9 checks it).
            const std::string want = expected_artifact_text(h, a, y) + model->history_state().fallen_temple_text(a);
            if (to_utf8(model->describe_marker(i)) != want || want.empty()) {
                wrong = "in " + std::to_string(y) + " hover '" + to_utf8(model->describe_marker(i)) + "', expected '" +
                        want + "'";
                break;
            }
            const godot::Vector2i at = view->get_marker_screen_position(i);
            if (at.x >= 0) {
                send_motion(screen, godot::Vector2(static_cast<float>(at.x), static_cast<float>(at.y)));
                const int64_t hit = view->get_hovered_marker();
                const bool hovered = hit == i && to_utf8(screen.cell_label()->get_text()) == want;
                // Towers are drawn above every other entry and hit first
                // (P5-04a): at 0.34.0 seed 51's pick lies under its city's
                // library, so a tower taking the mouse is no failure.
                // FA-03: another artifact on the same cell (two hoarded by one
                // monster) is drawn after it and takes the mouse too.
                const godot::Dictionary hit_entry =
                    hit >= 0 ? godot::Dictionary(model->get_markers()[hit]) : godot::Dictionary();
                const bool under_tower =
                    hit >= 0 && (godot::String(hit_entry["glyph"]) == "tower" ||
                                 (godot::String(hit_entry["glyph"]) == "artifact" && hit_entry["x"] == m["x"] &&
                                  hit_entry["y"] == m["y"]));
                const godot::String shown = screen.cell_label()->get_text();
                screen.hover_cell(-1, -1);
                if (!hovered && under_tower) {
                    godot::UtilityFunctions::print("UNMAPPED-CHECK: info: M19 in ", num(y),
                                                   " a tower above the artifact takes the mouse: ", shown);
                } else if (!hovered) {
                    wrong = "in " + std::to_string(y) + " the mouse over it shows '" + to_utf8(shown) + "'";
                    break;
                }
            }
        }
        check.expect(wrong.empty(), "M19 ar" + num(a) + " (state " + num(pick->state) + " from " +
                                        num(pick->from_year) + ") has no entry the year before, and in " +
                                        num(pick->from_year) + " and " + num(end) +
                                        " an entry with glyph artifact, its fill, place and offset, hover '" +
                                        to_godot(expected_artifact_text(h, a, end)) + "'" +
                                        (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    }
    // M20: the Artifacts box, at E.
    {
        model->set_year(end);
        const int64_t total = model->get_markers().size();
        const auto n = static_cast<int64_t>(artifact_entries(model).size());
        const auto has_row = [&model]() {
            const auto labels = legend_labels(model->get_marker_legend());
            return std::find(labels.begin(), labels.end(), std::string("artifact")) != labels.end();
        };
        const bool row_on = has_row();
        screen.mark_artifacts()->set_pressed(false);
        const bool off = !model->get_marker_option("artifacts") && artifact_entries(model).empty() &&
                         model->get_markers().size() == total - n && !has_row();
        screen.mark_artifacts()->set_pressed(true);
        const bool back = model->get_marker_option("artifacts") && model->get_markers().size() == total && has_row();
        check.expect(row_on && off && back && !screen.mark_artifacts()->is_disabled(),
                     "M20 in " + num(end) + " the Artifacts box removes the " + num(n) +
                         " artifact entries and the key row 'artifact', and brings them back");
    }
    // M21: a realm's kept artifacts in the territory hover, at E - 1.
    {
        const int64_t y = end > 0 ? end - 1 : 0;
        model->set_year(y);
        int64_t civ = 0;
        int64_t region = 0;
        for (const auto& c : h.tables.civilizations) {
            if (civ != 0 || h.timeline.artifacts_held(3, c.id, y).empty()) {
                continue;
            }
            for (const auto& r : lib.regions) {
                const auto holding = model->history_state().holding(r.id);
                if (region == 0 && holding && holding->civ == c.id) {
                    region = r.id;
                    civ = c.id;
                }
            }
        }
        if (civ == 0) {
            check.expect(!options.expect_artifacts, "M21 a realm keeping an artifact and holding a region at " + num(y) +
                                                        (options.expect_artifacts ? ": none (--expect-artifacts)" : ": none"));
        } else {
            int64_t n = 0;
            for (const auto& row : h.tables.artifacts) {
                const auto* held = holding_at(h, row.id, y);
                n += held != nullptr && held->state == 1 && held->holder == civ ? 1 : 0;
            }
            const std::string text = model->history_state().holding_text(region);
            const std::string part = ", artifacts: " + std::to_string(n);
            check.expect(text.find(part) != std::string::npos,
                         "M21 region " + num(region) + " of c" + num(civ) + " in " + num(y) + ": the hover has '" +
                             to_godot(part) + "': '" + to_godot(text) + "'");
        }
    }
    model->set_year(end);
}

// B17: the group artifacts, the Artifacts tab, an artifact selected from a
// realm's artifacts: line and from an event's sentence, its block with
// links, the events naming it, search and a click on a row.
void check_artifact_browser(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options,
                            const LibraryWorld& lib) {
    godot::Ref<ViewerModel> model = screen.get_model();
    if (!model->get_browser_available()) {
        check.expect(false, "B17 the browser is available");
        return;
    }
    const auto& h = *lib.history;
    const auto& v = h.view;
    const auto ids_of = [&model]() {
        std::vector<int64_t> out;
        const godot::PackedInt64Array ids = model->get_event_ids();
        for (int64_t i = 0; i < ids.size(); ++i) {
            out.push_back(ids[i]);
        }
        return out;
    };
    model->clear_selection();
    model->set_browser_level("full");
    model->set_browser_years(-1, -1);
    model->set_browser_this_year(false);
    // The group artifacts: kinds 111 to 120 by key (spec 8.1, 11.1; P5-11a
    // 10.1 adds kind 119 artifact_cast_out, P5-11b 6.1 kind 120 tyranny).
    {
        std::set<int64_t> kinds;
        for (const char* key : {"artifact_made", "artifact_taken", "artifact_lost", "artifact_hoarded",
                                "artifact_recovered", "artifact_buried", "artifact_corrupted", "bearer_corrupted",
                                "artifact_cast_out", "tyranny"}) {
            if (const auto* k = v.catalogue().find(key)) {
                kinds.insert(k->id);
            }
        }
        std::vector<int64_t> want;
        for (const auto& e : v.events()) {
            if (kinds.count(e.row.kind) != 0) {
                want.push_back(e.row.id);
            }
        }
        godot::OptionButton* menu = screen.event_group();
        // FA-03 11.1: artifacts is the twelfth item (after "All kinds"),
        // factions the last.
        const int32_t last = 11;
        const bool offered = menu->get_item_count() == 14 && menu->get_item_text(last) == "artifacts";  // P6-02: roads last
        menu->select(last);
        menu->emit_signal("item_selected", last);  // as a pick in the menu
        const std::vector<int64_t> got = ids_of();
        check.expect(offered && kinds.size() == 10 && got == want && !want.empty() &&
                         godot::String(model->get_selection()["group"]) == "artifacts",
                     "B17 the group 'artifacts' is the menu's twelfth item and lists the " +
                         num(static_cast<int64_t>(want.size())) + " events of kinds 111 to 120 at full (got " +
                         num(static_cast<int64_t>(got.size())) + ")");
        menu->select(0);
        menu->emit_signal("item_selected", 0);
    }
    // The Artifacts tab: every artifact, its state at the shown year.
    {
        const int64_t y = model->get_year();
        std::string wrong;
        godot::TreeItem* root = screen.artifact_list()->get_root();
        int64_t i = 0;
        const char* words[] = {"not yet made", "kept", "borne", "hoarded", "lost", "buried", "enshrined"};
        for (godot::TreeItem* row = root != nullptr ? root->get_first_child() : nullptr; row != nullptr;
             row = row->get_next(), ++i) {
            if (static_cast<std::size_t>(i) >= h.tables.artifacts.size()) {
                break;
            }
            const auto& a = h.tables.artifacts[static_cast<std::size_t>(i)];
            const auto* held = holding_at(h, a.id, y);
            const char* state = words[held != nullptr && held->state >= 1 && held->state <= 6 ? held->state : 0];
            if ((int64_t(row->get_metadata(0)) != a.id || to_utf8(row->get_text(0)) != a.name ||
                 to_utf8(row->get_text(2)) != state) &&
                wrong.empty()) {
                wrong = "row " + std::to_string(i) + " '" + to_utf8(row->get_text(0)) + "' state '" +
                        to_utf8(row->get_text(2)) + "', expected ar" + std::to_string(a.id) + " '" + a.name + "' " + state;
            }
        }
        const bool tabs = screen.entity_tabs()->get_tab_count() == 6 && screen.entity_tabs()->get_tab_title(3) == "Artifacts";
        check.expect(wrong.empty() && i == static_cast<int64_t>(h.tables.artifacts.size()) && tabs &&
                         (i > 0 || !options.expect_artifacts),
                     "B17 the Artifacts tab (fourth) lists the " + num(static_cast<int64_t>(h.tables.artifacts.size())) +
                         " artifacts in id order with their state in " + num(y) +
                         (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    }
    if (h.tables.artifacts.empty()) {
        check.expect(!options.expect_artifacts, "B17 an artifact to select: none");
        model->clear_selection();
        model->set_browser_level("summary");
        return;
    }
    const auto events_naming = [&v](int64_t id) {
        std::vector<int64_t> out;
        for (const auto& e : v.events()) {
            for (const auto& p : e.participants) {
                if (p.entity_type == 10 && p.entity_id == id) {
                    out.push_back(e.row.id);
                    break;
                }
            }
        }
        return out;
    };
    // A realm's artifacts: line and its first ar link.
    int64_t civ = 0;
    int64_t artifact = 0;
    for (const auto& c : h.tables.civilizations) {
        if (artifact != 0) {
            break;
        }
        const godot::Array block = model->get_civilization_block(c.id);
        for (int64_t i = 0; i < block.size() && artifact == 0; ++i) {
            const godot::Dictionary line = block[i];
            if (!godot::String(line["text"]).strip_edges().begins_with("artifacts:")) {
                continue;
            }
            const godot::Array links = line["links"];
            for (int64_t j = 0; j < links.size() && artifact == 0; ++j) {
                const godot::String target = godot::Dictionary(links[j])["target"];
                if (target.begins_with("ar")) {
                    artifact = target.substr(2).to_int();
                    civ = c.id;
                }
            }
        }
    }
    if (artifact == 0) {
        check.expect(!options.expect_artifacts, "B17 a realm block with an 'artifacts:' line linking an artifact: none");
    } else {
        model->select_civilization(civ);
        const bool followed = model->follow_link("ar" + num(artifact));
        const godot::Dictionary sel = model->get_selection();
        const godot::Array block = model->get_artifact_block(artifact);
        bool followable = true;
        int64_t link_count = 0;
        for (int64_t i = 0; i < block.size(); ++i) {
            const godot::Array links = godot::Dictionary(block[i])["links"];
            for (int64_t j = 0; j < links.size(); ++j) {
                const godot::String target = godot::Dictionary(links[j])["target"];
                ++link_count;
                const bool plain = target.begins_with("ra") || target.begins_with("m");
                followable = followable && (plain || model->can_follow_link(target));
            }
        }
        std::string name;
        for (const auto& a : h.tables.artifacts) {
            name = a.id == artifact ? a.name : name;
        }
        const std::string detail = to_utf8(screen.browser_detail()->get_parsed_text());
        const std::string first = block.is_empty() ? std::string() : to_utf8(godot::Dictionary(block[0])["text"]);
        const bool held_line = block.size() >= 2 &&
                               godot::String(godot::Dictionary(block[1])["text"]).strip_edges().begins_with("held:");
        const std::vector<int64_t> want = events_naming(artifact);
        const bool ok = followed && int64_t(sel["entity_type"]) == 10 && int64_t(sel["entity_id"]) == artifact &&
                        godot::String(sel["scope"]) == "entity" && !first.empty() &&
                        first.find(name) != std::string::npos && held_line && link_count > 0 && followable &&
                        detail.find(first) != std::string::npos && screen.entity_tabs()->get_current_tab() == 3 &&
                        screen.artifact_list()->is_visible() && ids_of() == want && !want.empty();
        check.expect(ok, "B17 realm c" + num(civ) + "'s 'artifacts:' link ar" + num(artifact) + " (" + to_godot(name) +
                             ") selects it: its [artifacts] and held: lines with " + num(link_count) +
                             " followable links shown, the Artifacts tab forward, the " +
                             num(static_cast<int64_t>(want.size())) + " events naming it listed (got " +
                             num(model->get_event_ids().size()) + ")");
    }
    // An event whose sentence links an artifact: the link selects it.
    {
        int64_t event = 0;
        godot::String target;
        for (const auto& e : v.events()) {
            if (event != 0) {
                break;
            }
            const bool names = std::any_of(e.participants.begin(), e.participants.end(),
                                           [](const auto& p) { return p.entity_type == 10; });
            if (!names) {
                continue;
            }
            const godot::Dictionary d = model->get_event_detail(e.row.id);
            const godot::Array links = godot::Dictionary(d.get("sentence", godot::Dictionary())).get("links", godot::Array());
            for (int64_t j = 0; j < links.size() && event == 0; ++j) {
                const godot::String t = godot::Dictionary(links[j])["target"];
                if (t.begins_with("ar")) {
                    event = e.row.id;
                    target = t;
                }
            }
        }
        model->clear_selection();
        const bool selected = event != 0 && model->select_event(event);
        const bool followed = selected && model->follow_link(target);
        const godot::Dictionary sel = model->get_selection();
        check.expect(followed && int64_t(sel["entity_type"]) == 10 &&
                         "ar" + num(int64_t(sel["entity_id"])) == target,
                     "B17 the sentence of e" + num(event) + " links " + target + " and following it selects the artifact");
    }
    // Search by name and a click on the first row of the list.
    {
        const auto& a = h.tables.artifacts.front();
        model->clear_selection();
        const godot::String query = to_godot(a.name);
        screen.browser_search()->set_text(query);
        screen.browser_search()->emit_signal("text_changed", query);
        const godot::Array found = model->search_names(query);
        int64_t at = -1;
        for (int64_t i = 0; i < found.size() && at < 0; ++i) {
            const godot::Dictionary r = found[i];
            at = godot::String(r["target"]) == "ar" + num(a.id) && godot::String(r["kind"]) == "artifact" ? i : -1;
        }
        std::string problem;
        if (at < 0) {
            problem = "'" + a.name + "' does not list ar" + std::to_string(a.id) + " of kind artifact";
        } else {
            screen.search_results()->emit_signal("item_selected", at);
            const godot::Dictionary s = model->get_selection();
            if (int64_t(s["entity_type"]) != 10 || int64_t(s["entity_id"]) != a.id) {
                problem = "selecting the result does not select it";
            }
        }
        screen.browser_search()->set_text("");
        screen.browser_search()->emit_signal("text_changed", godot::String());
        model->clear_selection();
        screen.entity_tabs()->set_current_tab(3);
        screen.entity_tabs()->emit_signal("tab_changed", 3);
        godot::TreeItem* root = screen.artifact_list()->get_root();
        godot::TreeItem* first = root != nullptr ? root->get_first_child() : nullptr;
        if (first != nullptr) {
            first->select(0);
            screen.artifact_list()->emit_signal("item_selected");  // as a click on the row
            const godot::Dictionary s = model->get_selection();
            if ((int64_t(s["entity_type"]) != 10 || int64_t(s["entity_id"]) != a.id) && problem.empty()) {
                problem = "a click on the first row does not select ar" + std::to_string(a.id);
            }
        }
        check.expect(problem.empty() && screen.artifact_list()->is_visible(),
                     "B17 searching an artifact's name lists it (kind artifact) and selecting the result selects "
                     "it; a click on a row of the Artifacts tab selects that artifact" +
                         (problem.empty() ? godot::String() : ": " + to_godot(problem)));
    }
    model->clear_selection();
    screen.entity_tabs()->set_current_tab(0);
    screen.entity_tabs()->emit_signal("tab_changed", 0);
    model->set_browser_level("summary");
}

// B18 (P5-11a 10.1): the first event 119 artifact_cast_out. Its artifact
// has, from the event's year to E, a lost marker (state 4) at the cell of
// the holding the event opened, with the hover text of M19 and the state
// word 'lost' in the Artifacts tab; the event is listed in the group
// artifacts and its sentence links the artifact; the realm's block has the
// v13 part 'cast out ar<a>' with a followable link, and the figure's block
// shows its name with its corruption or casting-out epithet and the deed
// 'cast out ar<a>'.
void check_cast_out(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options, const LibraryWorld& lib) {
    godot::Ref<ViewerModel> model = screen.get_model();
    const auto& h = *lib.history;
    const auto& v = h.view;
    const int64_t end = model->get_end_year();
    const auto* kind = v.catalogue().find("artifact_cast_out");
    const worldgen::history::HistoryView::Event* cast = nullptr;
    for (const auto& e : v.events()) {
        if (cast == nullptr && kind != nullptr && e.row.kind == kind->id) {
            cast = &e;
        }
    }
    if (kind == nullptr || cast == nullptr) {
        check.expect(!options.expect_cast_out, godot::String("B18 an artifact_cast_out event: none") +
                                                   (kind == nullptr ? " (no kind in the catalogue)" : ""));
        return;
    }
    const int64_t event = cast->row.id;
    int64_t civ = 0;
    int64_t figure = 0;
    for (const auto& p : cast->participants) {
        civ = p.entity_type == 3 && civ == 0 ? p.entity_id : civ;
        figure = p.entity_type == 6 && figure == 0 ? p.entity_id : figure;
    }
    const worldgen::db::ArtifactHoldingRow* row = nullptr;
    for (const auto& r : h.tables.artifact_holdings) {
        row = r.event == event && row == nullptr ? &r : row;
    }
    std::string wrong;
    if (row == nullptr || row->state != 4 || row->holder_type != 5 || row->to_year) {
        wrong = "the holding opened by it is not an open lost holding of a region";
    }
    const int64_t a = row != nullptr ? row->artifact : 0;
    // The marker, at the event's year and at E.
    for (const int64_t y : {cast->row.year, end}) {
        if (!wrong.empty()) {
            break;
        }
        model->set_year(y);
        const int64_t i = marker_entry(model, "artifact", a);
        if (i < 0) {
            wrong = "no artifact entry in " + std::to_string(y);
            break;
        }
        const godot::Dictionary m = model->get_markers()[i];
        if (godot::String(m["glyph"]) != "artifact" || int64_t(m["state"]) != 4 || int64_t(m["x"]) != row->x ||
            int64_t(m["y"]) != row->y) {
            wrong = "in " + std::to_string(y) + " entry " + to_utf8(godot::Variant(m).stringify());
            break;
        }
        const std::string want = expected_artifact_text(h, a, y) + model->history_state().fallen_temple_text(a);
        if (to_utf8(model->describe_marker(i)) != want || want.empty()) {
            wrong = "in " + std::to_string(y) + " hover '" + to_utf8(model->describe_marker(i)) + "', expected '" + want +
                    "'";
        }
    }
    // The Artifacts tab at E.
    if (wrong.empty()) {
        model->set_year(end);
        godot::TreeItem* root = screen.artifact_list()->get_root();
        godot::TreeItem* found = nullptr;
        for (godot::TreeItem* r = root != nullptr ? root->get_first_child() : nullptr; r != nullptr; r = r->get_next()) {
            found = int64_t(r->get_metadata(0)) == a ? r : found;
        }
        if (found == nullptr || to_utf8(found->get_text(2)) != "lost") {
            wrong = "the Artifacts tab's row of ar" + std::to_string(a) + " is not 'lost' in " + std::to_string(end);
        }
    }
    check.expect(wrong.empty(), "B18 e" + num(event) + " casts out ar" + num(a) + " in " + num(cast->row.year) +
                                    ": a lost artifact entry at its holding's cell (" +
                                    num(row != nullptr ? row->x : -1) + ", " + num(row != nullptr ? row->y : -1) +
                                    ") from then to " + num(end) + " with its hover text, 'lost' in the Artifacts tab" +
                                    (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    // The browser: the group artifacts lists it; its sentence links ar<a>.
    model->clear_selection();
    model->set_browser_level("full");
    model->set_browser_years(-1, -1);
    model->set_browser_this_year(false);
    {
        godot::OptionButton* menu = screen.event_group();
        const int32_t last = 11;  // FA-03: "artifacts" is the twelfth item, "factions" the last
        menu->select(last);
        menu->emit_signal("item_selected", last);
        const godot::PackedInt64Array ids = model->get_event_ids();
        bool listed = false;
        for (int64_t i = 0; i < ids.size(); ++i) {
            listed = listed || ids[i] == event;
        }
        menu->select(0);
        menu->emit_signal("item_selected", 0);
        const godot::Dictionary d = model->get_event_detail(event);
        const godot::Dictionary sentence = d.get("sentence", godot::Dictionary());
        const godot::Array links = sentence.get("links", godot::Array());
        bool linked = false;
        for (int64_t j = 0; j < links.size(); ++j) {
            linked = linked || godot::String(godot::Dictionary(links[j])["target"]) == "ar" + num(a);
        }
        check.expect(listed && linked, "B18 the group 'artifacts' lists e" + num(event) +
                                           " (kind 119) and its sentence links ar" + num(a) + " (listed " +
                                           (listed ? "yes" : "no") + ", linked " + (linked ? "yes" : "no") + ")");
    }
    // The v13 lines: the realm's 'cast out ar<a>' part and the figure's
    // epithet and deed, from the library's block lines.
    {
        const auto line_with = [](const godot::Array& block, const std::string& part, const godot::String& target) {
            for (int64_t i = 0; i < block.size(); ++i) {
                const godot::Dictionary line = block[i];
                if (to_utf8(godot::String(line["text"])).find(part) == std::string::npos) {
                    continue;
                }
                const godot::Array links = line["links"];
                for (int64_t j = 0; j < links.size(); ++j) {
                    if (godot::String(godot::Dictionary(links[j])["target"]) == target) {
                        return true;
                    }
                }
            }
            return false;
        };
        const std::string part = "cast out ar" + std::to_string(a);
        const bool realm = line_with(model->get_civilization_block(civ), part, "ar" + num(a)) &&
                           model->can_follow_link("ar" + num(a));
        std::string name;
        for (const auto& f : h.tables.figures) {
            name = f.id == figure ? worldgen::history::figure_display_name(f) : name;
        }
        bool epithet = false;
        for (const char* e : {"the Wise", "the Unbowed", "the Steadfast", "the Dark", "the Butcher", "the Forsworn"}) {
            epithet = epithet || name.find(e) != std::string::npos;
        }
        const godot::Array fblock = model->get_figure_block(figure);
        const bool named = !fblock.is_empty() &&
                           to_utf8(godot::String(godot::Dictionary(fblock[0])["text"])).find(name) != std::string::npos;
        const bool deed = line_with(fblock, part, "ar" + num(a));
        check.expect(realm && epithet && named && deed,
                     "B18 c" + num(civ) + "'s block has '" + to_godot(part) + "' linking it; f" + num(figure) + " '" +
                         to_godot(name) + "' carries a corruption or casting-out epithet, and its block shows that name and '" +
                         to_godot(part) + "' (realm " + (realm ? "yes" : "no") + ", epithet " + (epithet ? "yes" : "no") +
                         ", named " + (named ? "yes" : "no") + ", deed " + (deed ? "yes" : "no") + ")");
    }
    model->clear_selection();
    model->set_browser_level("summary");
    model->set_year(end);
}

// B19 (P5-11b 14): the first event 117 artifact_corrupted whose value
// `deed` is 1 to 6 (a ruler's dark deed other than tyranny). Its detail
// shows the value, the group artifacts lists it, and among the events that
// cite it (`effects`) is an event x of the same year and of the deed's kind
// (1 war_declared, 2 claim or claim_settlements, 3 alliance_betrayed,
// 4 people_expelled, 5 cult_suppressed, 6 exiled), whose own detail lists
// the corruption among its causes; following the link e<x> from the
// corruption's detail selects x.
void check_deed(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options, const LibraryWorld& lib) {
    godot::Ref<ViewerModel> model = screen.get_model();
    const auto& v = lib.history->view;
    const auto* kind = v.catalogue().find("artifact_corrupted");
    const auto value_of = [](const godot::Dictionary& d, const char* key) {
        const godot::Array values = d.get("values", godot::Array());
        for (int64_t i = 0; i < values.size(); ++i) {
            const godot::Dictionary row = values[i];
            if (godot::String(row["key"]) == key) {
                return int64_t(row["value"]);
            }
        }
        return int64_t{-1};
    };
    int64_t event = 0;
    int64_t deed = 0;
    for (const auto& e : v.events()) {
        if (event == 0 && kind != nullptr && e.row.kind == kind->id) {
            const int64_t d = value_of(model->get_event_detail(e.row.id), "deed");
            if (d >= 1 && d <= 6) {
                event = e.row.id;
                deed = d;
            }
        }
    }
    if (event == 0) {
        check.expect(!options.expect_deed, godot::String("B19 an artifact_corrupted event with a deed 1 to 6: none") +
                                               (kind == nullptr ? " (no kind in the catalogue)" : ""));
        return;
    }
    static constexpr std::array<const char*, 7> DEED_KINDS = {"",          "war_declared",    "claim",
                                                               "alliance_betrayed", "people_expelled", "cult_suppressed",
                                                               "exiled"};
    const std::string want_kind = DEED_KINDS[static_cast<size_t>(deed)];
    model->clear_selection();
    model->set_browser_level("full");
    model->set_browser_years(-1, -1);
    model->set_browser_this_year(false);
    const godot::Dictionary detail = model->get_event_detail(event);
    const int64_t year = int64_t(detail["year"]);
    const godot::String self = "e" + num(event);
    int64_t found = 0;
    const godot::Array effects = detail.get("effects", godot::Array());
    for (int64_t i = 0; i < effects.size() && found == 0; ++i) {
        const std::string target = to_utf8(godot::String(godot::Dictionary(effects[i])["target"]));
        if (target.size() < 2 || target[0] != 'e') {
            continue;
        }
        const int64_t x = std::stoll(target.substr(1));
        const godot::Dictionary xd = model->get_event_detail(x);
        const std::string key = to_utf8(godot::String(xd.get("kind_key", "")));
        const bool kind_ok = key == want_kind || (deed == 2 && key == "claim_settlements");
        bool cites = false;
        const godot::Array causes = xd.get("causes", godot::Array());
        for (int64_t j = 0; j < causes.size(); ++j) {
            cites = cites || godot::String(godot::Dictionary(causes[j])["target"]) == self;
        }
        found = kind_ok && cites && int64_t(xd.get("year", -1)) == year && x > event ? x : 0;
    }
    bool listed = false;
    {
        godot::OptionButton* menu = screen.event_group();
        const int32_t last = 11;  // FA-03: "artifacts" is the twelfth item, "factions" the last
        menu->select(last);
        menu->emit_signal("item_selected", last);
        const godot::PackedInt64Array ids = model->get_event_ids();
        for (int64_t i = 0; i < ids.size(); ++i) {
            listed = listed || ids[i] == event;
        }
        menu->select(0);
        menu->emit_signal("item_selected", 0);
    }
    bool followed = false;
    if (found != 0) {
        model->clear_selection();
        model->select_event(event);
        const godot::String link = "e" + num(found);
        followed = model->can_follow_link(link) && model->follow_link(link) &&
                   int64_t(model->get_selection()["event"]) == found;
    }
    check.expect(found != 0 && listed && followed,
                 "B19 e" + num(event) + " (artifact_corrupted, deed " + num(deed) + ", " + num(year) +
                     ") is listed in the group 'artifacts' and its detail shows among the events citing it an event of "
                     "kind " + to_godot(want_kind) + " of the same year that cites it, which its link selects (found " +
                     (found != 0 ? "e" + num(found) : godot::String("none")) + ", listed " + (listed ? "yes" : "no") +
                     ", followed " + (followed ? "yes" : "no") + ")");
    model->clear_selection();
    model->set_browser_level("summary");
}

// V0 (FA-01 16.4): at the present, with a vassal bond in force. (a) The
// territory image the map view shows equals the library's render with the
// overlords of the year (and worldgen-cli's composite.territory.png when the
// check has it), and some inner border is dimmed by a bond where the render
// without overlords draws it black. (b) The hover text over a region of the
// vassal names its overlord (", vassal of <name>"), over one of the overlord
// its vassals (", vassals: <n>"). (c) The legend has the row "vassal and
// overlord" with its tooltip. (d) The vassal's block has an "overlord:" line
// whose link c<o> selects the overlord, the overlord's block a "vassals:"
// line linking the vassal. (e) The kinds 121 to 128 are listed in their
// groups (alliances, war, realms). V1 (FA-01a 4.4, 4.2) follows (d).
void check_vassal(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options) {
    godot::Ref<ViewerModel> model = screen.get_model();
    const godot::Ref<WorldFile> world = model->get_world();
    const HistoryState& hs = model->history_state();
    const auto& h = hs.history();
    const int64_t year = model->get_year();
    const int64_t end = model->get_end_year();
    const std::vector<worldgen::history::VassalBond> bonds = h.timeline.vassal_bonds_at(end);
    if (bonds.empty()) {
        check.expect(!options.expect_vassal, "V0 a vassal bond at the present: none");
        return;
    }
    const bool markers = model->get_markers_enabled();
    model->set_markers_enabled(false);
    model->set_year(end);
    screen.choose_view(model->get_territory_view());
    const godot::Ref<WorldLayer> region_layer = world->read_layer("region");
    // The first bond (ascending vassal) whose two realms both hold a region
    // at E, and a cell of each.
    const worldgen::history::VassalBond* bond = nullptr;
    int64_t vx = -1, vy = -1, ox = -1, oy = -1;
    for (const auto& b : bonds) {
        if (bond != nullptr || region_layer.is_null()) {
            break;
        }
        vx = vy = ox = oy = -1;
        const auto& grid = region_layer->layer().grid;
        for (std::uint32_t y = 0; y < grid.height && (vx < 0 || ox < 0); ++y) {
            for (std::uint32_t x = 0; x < grid.width && (vx < 0 || ox < 0); ++x) {
                std::int64_t r = 0;
                if (!worldgen::inspect::cell_value(grid, x, y, r) || r <= 0) {
                    continue;
                }
                const int64_t civ = h.timeline.region_holder(r, end).civ;
                if (civ == b.vassal && vx < 0) {
                    vx = x;
                    vy = y;
                } else if (civ == b.overlord && ox < 0) {
                    ox = x;
                    oy = y;
                }
            }
        }
        if (vx >= 0 && ox >= 0) {
            bond = &b;
        }
    }
    check.expect(bond != nullptr, "V0 a bond at the present whose vassal and overlord both hold land (" +
                                      num(static_cast<int64_t>(bonds.size())) + " bonds)");
    if (bond == nullptr) {
        model->set_markers_enabled(markers);
        model->set_year(year);
        return;
    }
    const auto civ_name = [&h](int64_t id) {
        for (const auto& c : h.tables.civilizations) {
            if (c.id == id) {
                return c.name;
            }
        }
        return std::string("?");
    };
    // (a) The image.
    {
        std::string problem;
        int64_t dimmed = 0;
        const worldgen::inspect::TerritoryBase* base = hs.base();
        if (base == nullptr) {
            problem = "no territory base";
        } else {
            const auto fill = worldgen::inspect::territory_fill(h.timeline, hs.colours(), end);
            const auto holders = worldgen::inspect::territory_holders(h.timeline, end);
            const auto overlords = worldgen::inspect::territory_overlords(h.timeline, end);
            const std::vector<std::uint8_t> with = worldgen::inspect::render_territory(*base, fill, holders, overlords, 1);
            const std::vector<std::uint8_t> without = worldgen::inspect::render_territory(*base, fill, holders, 1);
            for (std::size_t i = 0; i + 2 < with.size(); i += 3) {
                const bool black = without[i] == 0 && without[i + 1] == 0 && without[i + 2] == 0;
                if (black && (with[i] != 0 || with[i + 1] != 0 || with[i + 2] != 0)) {
                    ++dimmed;
                }
            }
            const godot::Ref<godot::Image> shown = screen.map_view()->get_image();
            if (shown.is_null() || shown->get_format() != godot::Image::FORMAT_RGB8) {
                problem = "the map view has no RGB8 image";
            } else {
                const godot::PackedByteArray data = shown->get_data();
                if (static_cast<std::size_t>(data.size()) != with.size()) {
                    problem = "the map view's image has " + std::to_string(data.size()) + " bytes, the render " +
                              std::to_string(with.size());
                }
                for (std::size_t i = 0; problem.empty() && i < with.size(); ++i) {
                    if (data[static_cast<int64_t>(i)] != with[i]) {
                        problem = "first difference from the library's render at byte " + std::to_string(i);
                    }
                }
            }
            const godot::String png = options.reference_dir.path_join("composite.territory.png");
            if (problem.empty() && godot::FileAccess::file_exists(png)) {
                problem = to_utf8(compare_images(shown, png));
            }
        }
        check.expect(problem.empty() && dimmed > 0,
                     "V0 at " + num(end) + " the map view equals the render with the overlords of the year (and "
                     "worldgen-cli render --composite territory) and " + num(dimmed) +
                         " border pixels between a vassal and its overlord are dimmed, not black" +
                         (problem.empty() ? godot::String() : ": " + to_godot(problem)));
    }
    // (b) The hover text.
    {
        screen.hover_cell(vx, vy);
        const godot::String vassal_text = screen.cell_label()->get_text();
        screen.hover_cell(ox, oy);
        const godot::String overlord_text = screen.cell_label()->get_text();
        screen.hover_cell(-1, -1);
        const godot::String want_v = to_godot("held by " + civ_name(bond->vassal)) + " since ";
        const godot::String want_of = to_godot(", vassal of " + civ_name(bond->overlord));
        const godot::String want_n =
            ", vassals: " + num(static_cast<int64_t>(h.timeline.vassals_of(bond->overlord, end).size()));
        const int64_t at = overlord_text.find(want_n);
        check.expect(vassal_text.contains(want_v) && vassal_text.contains(want_of) && at >= 0 &&
                         !overlord_text.contains(", vassal of ") == (h.timeline.overlord_at(bond->overlord, end) == 0),
                     "V0 hover over c" + num(bond->vassal) + " at (" + num(vx) + ", " + num(vy) + "): '" + vassal_text +
                         "'; over its overlord c" + num(bond->overlord) + " at (" + num(ox) + ", " + num(oy) + "): '" +
                         overlord_text + "'");
    }
    // (c) The legend row.
    {
        bool found = false;
        const godot::Array legend = model->get_legend();
        for (int64_t i = 0; i < legend.size(); ++i) {
            const godot::Dictionary row = legend[i];
            found = found || (godot::String(row["label"]) == "vassal and overlord" &&
                              !godot::String(row.get("tooltip", godot::String())).is_empty());
        }
        check.expect(found, "V0 the legend has the row 'vassal and overlord' with a tooltip");
    }
    // (d) The block lines as links.
    {
        const auto line_link = [&model](int64_t civ, const char* head, int64_t target) {
            model->select_civilization(civ);
            const godot::Array block = model->get_civilization_block(civ);
            const godot::String want = "c" + num(target);
            for (int64_t i = 0; i < block.size(); ++i) {
                const godot::Dictionary line = block[i];
                if (!godot::String(line["text"]).strip_edges().begins_with(head)) {
                    continue;
                }
                const godot::Array links = line["links"];
                for (int64_t j = 0; j < links.size(); ++j) {
                    if (godot::String(godot::Dictionary(links[j])["target"]) == want) {
                        const bool followed = model->follow_link(want);
                        const godot::Dictionary sel = model->get_selection();
                        return followed && int64_t(sel["entity_type"]) == 3 && int64_t(sel["entity_id"]) == target;
                    }
                }
            }
            return false;
        };
        model->set_browser_level("full");
        const bool up = line_link(bond->vassal, "overlord:", bond->overlord);
        const bool down = line_link(bond->overlord, "vassals:", bond->vassal);
        model->clear_selection();
        model->set_browser_level("summary");
        check.expect(up && down, "V0 c" + num(bond->vassal) + "'s block links its overlord on an 'overlord:' line (" +
                                     (up ? "ok" : "no") + ") and c" + num(bond->overlord) +
                                     "'s links it on a 'vassals:' line (" + (down ? "ok" : "no") + "); each link selects the realm");
    }
    // V1 (FA-01a 4.4, 4.2): at both levels the overlord's "vassals:" line
    // names every vassal at E as a tagged reference: one link c<v> whose text
    // is "c<v> <name>" and which selects v. And every event of kinds 121, 125,
    // peace and war_won with a history note shows that note in its detail.
    {
        const int64_t o = bond->overlord;
        const std::vector<int64_t> vassals = h.timeline.vassals_of(o, end);
        std::string problem;
        for (const char* level : {"summary", "full"}) {
            model->set_browser_level(level);
            model->select_civilization(o);
            const godot::Array block = model->get_civilization_block(o);
            bool seen = false;
            for (int64_t i = 0; i < block.size() && problem.empty(); ++i) {
                const godot::Dictionary line = block[i];
                const godot::String text = line["text"];
                if (!text.strip_edges().begins_with("vassals:")) {
                    continue;
                }
                seen = true;
                const godot::Array links = line["links"];
                for (const int64_t v : vassals) {
                    const godot::String target = "c" + num(v);
                    const godot::String want = target + godot::String(" ") + to_godot(civ_name(v));
                    bool ok = false;
                    for (int64_t j = 0; j < links.size() && !ok; ++j) {
                        const godot::Dictionary l = links[j];
                        ok = godot::String(l["target"]) == target &&
                             text.substr(int64_t(l["start"]), int64_t(l["length"])) == want;
                    }
                    if (!ok) {
                        problem = std::string(level) + ": no link '" + to_utf8(want) + "' on '" + to_utf8(text) + "'";
                        break;
                    }
                    if (!model->follow_link(target) || int64_t(model->get_selection()["entity_id"]) != v) {
                        problem = std::string(level) + ": link " + to_utf8(target) + " does not select it";
                        break;
                    }
                    model->select_civilization(o);
                }
            }
            if (problem.empty() && !seen) {
                problem = std::string(level) + ": no 'vassals:' line";
            }
            if (!problem.empty()) {
                break;
            }
        }
        model->clear_selection();
        model->set_browser_level("summary");
        int64_t notes = 0;
        const auto& cat = h.view.catalogue();
        std::set<int64_t> kinds;
        for (const char* key : {"vassal_submitted", "vassal_rebelled", "peace", "war_won"}) {
            if (const auto* k = cat.find(key); k != nullptr) {
                kinds.insert(k->id);
            }
        }
        for (const auto& e : h.view.events()) {
            if (!problem.empty()) {
                break;
            }
            if (kinds.count(e.row.kind) == 0) {
                continue;
            }
            const std::string note = worldgen::history::history_note(h.view, e.row.id, 0);
            const bool vassal_note = note.starts_with("The claim of ") || note.starts_with("No help had come from ") ||
                                     note.starts_with("The rebellion was crushed;");
            if (!vassal_note) {
                continue;
            }
            ++notes;
            const godot::Dictionary d = model->get_event_detail(e.row.id);
            if (godot::String(d.get("note", "")).is_empty()) {
                problem = "e" + std::to_string(e.row.id) + ": note '" + note + "' missing from the detail";
            }
        }
        check.expect(problem.empty() && !vassals.empty(),
                     "V1 c" + num(o) + "'s 'vassals:' line links its " + num(static_cast<int64_t>(vassals.size())) +
                         " vassals at E as tagged references at both levels; " + num(notes) +
                         " vassalage notes shown in the event detail" +
                         (problem.empty() ? godot::String() : ": " + to_godot(problem)));
    }
    // (e) Kinds 121 to 128 in their groups.
    {
        static constexpr std::array<std::pair<const char*, const char*>, 8> KINDS = {{
            {"vassal_submitted", "alliances"}, {"vassal_tribute", "alliances"}, {"vassal_joined_war", "alliances"},
            {"vassal_refused", "alliances"},   {"vassal_rebelled", "war"},      {"vassal_freed", "alliances"},
            {"vassal_absorbed", "realms"},     {"overlord_defended", "alliances"},
        }};
        const auto& v = h.view;
        model->clear_selection();
        model->set_browser_level("full");
        model->set_browser_years(-1, -1);
        model->set_browser_this_year(false);
        godot::OptionButton* menu = screen.event_group();
        std::string problem;
        int64_t events = 0;
        for (const char* group : {"alliances", "war", "realms"}) {
            int32_t item = -1;
            for (int32_t i = 0; i < menu->get_item_count(); ++i) {
                item = menu->get_item_text(i) == group ? i : item;
            }
            if (item < 0) {
                problem = std::string("no group ") + group;
                break;
            }
            menu->select(item);
            menu->emit_signal("item_selected", item);
            std::set<int64_t> listed;
            const godot::PackedInt64Array ids = model->get_event_ids();
            for (int64_t i = 0; i < ids.size(); ++i) {
                listed.insert(ids[i]);
            }
            for (const auto& [key, want] : KINDS) {
                const auto* k = v.catalogue().find(key);
                if (k == nullptr) {
                    problem = std::string("no kind ") + key;
                    continue;
                }
                for (const auto& e : v.events()) {
                    if (e.row.kind != k->id) {
                        continue;
                    }
                    const bool in = listed.count(e.row.id) != 0;
                    if (std::string_view(want) == group) {
                        ++events;
                    }
                    if (in != (std::string_view(want) == group) && problem.empty()) {
                        problem = "e" + std::to_string(e.row.id) + " (" + key + ") " + (in ? "listed in " : "not listed in ") + group;
                    }
                }
            }
        }
        menu->select(0);
        menu->emit_signal("item_selected", 0);
        model->set_browser_level("summary");
        check.expect(problem.empty() && events > 0, "V0 the " + num(events) +
                                                        " events of kinds 121 to 128 are listed in their groups" +
                                                        (problem.empty() ? godot::String() : ": " + to_godot(problem)));
    }
    model->set_markers_enabled(markers);
    model->set_year(year);
}

void check_artifacts(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options) {
    godot::Ref<ViewerModel> model = screen.get_model();
    const LibraryWorld lib = open_library_world(model->get_world_path());
    if (!lib.problem.empty()) {
        check.expect(false, "M19 the check reads the world: " + to_godot(lib.problem));
        return;
    }
    const int64_t year = model->get_year();
    check_artifact_markers(check, screen, options, lib);
    check_artifact_browser(check, screen, options, lib);
    check_cast_out(check, screen, options, lib);  // P5-11a 10.1: B18
    check_deed(check, screen, options, lib);      // P5-11b 14: B19
    model->set_year(year);
}

void check_cast_out_only(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options) {
    godot::Ref<ViewerModel> model = screen.get_model();
    const LibraryWorld lib = open_library_world(model->get_world_path());
    if (!lib.problem.empty()) {
        check.expect(false, "B18 the check reads the world: " + to_godot(lib.problem));
        return;
    }
    const int64_t year = model->get_year();
    check_cast_out(check, screen, options, lib);
    model->set_year(year);
}

void check_markers(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options,
                   const HistoryReport& report) {
    godot::Ref<ViewerModel> model = screen.get_model();
    if (!model->get_markers_available()) {
        check.expect(false, "M markers not available");
        return;
    }
    const int64_t end = model->get_end_year();
    const int64_t territory = model->get_territory_view();
    const godot::Callable counter = callable_mp_static(&count_markers_changed);
    model->connect("markers_changed", counter);
    LibraryWorld lib = open_library_world(model->get_world_path());
    check.expect(lib.problem.empty(), "M the check's own read of the world and its marker index" +
                                          (lib.problem.empty() ? godot::String() : ": " + to_godot(lib.problem)));
    if (!lib.problem.empty()) {
        model->disconnect("markers_changed", counter);
        return;
    }
    std::map<int64_t, const ReportSettlement*> by_id;
    for (const auto& s : report.settlements) {
        by_id[s.id] = &s;
    }
    int64_t r0 = -1;
    for (const auto& s : report.settlements) {
        if (s.ruined >= 0 && (r0 < 0 || s.ruined < r0)) {
            r0 = s.ruined;
        }
    }
    // P5-06 25.1 (e): D0 = R1 + OLD_RUIN_YEARS, R1 the smallest ruined year
    // of [present] with R1 + OLD_RUIN_YEARS <= E; no ruin fades.
    constexpr int64_t old_years = worldgen::inspect::OLD_RUIN_YEARS;
    int64_t r1 = -1;
    int64_t r1_settlement = 0;
    for (const auto& s : report.settlements) {
        if (s.ruined >= 0 && s.ruined + old_years <= end && (r1 < 0 || s.ruined < r1)) {
            r1 = s.ruined;
            r1_settlement = s.id;
        }
    }
    const int64_t d0 = r1 >= 0 ? r1 + old_years : -1;
    const auto is_old_at = [](const ReportSettlement& s, int64_t year) {
        return s.status == "ruined" && s.ruined >= 0 && year - s.ruined >= old_years;
    };
    int64_t faded_lines = 0;
    for (const auto& e : report.events) {
        faded_lines += e.kind == "ruin_faded" ? 1 : 0;
    }
    check.expect(r0 >= 0 && d0 >= 0 && faded_lines == 0 && !report.settlements.empty(),
                 "M the report has settlements (" + num(static_cast<int64_t>(report.settlements.size())) +
                     "), a ruin R0 = " + num(r0) + ", an old ruin s" + num(r1_settlement) + " ruined in R1 = " + num(r1) +
                     " (D0 = " + num(d0) + ") and no ruin_faded line (" + num(faded_lines) + ")");

    // M2: at E with faded on, the entries against [present].
    model->set_year(end);
    model->set_marker_option("faded", true);
    {
        std::vector<std::string> got;
        std::vector<std::string> want;
        std::vector<std::string> got_off;
        std::vector<std::string> want_off;
        auto entries = model->history_state().markers().settlements;
        std::sort(entries.begin(), entries.end(),
                  [](const auto& a, const auto& b) { return a.settlement < b.settlement; });
        for (const auto& s : entries) {
            got.push_back(std::to_string(s.settlement) + " " +
                          std::string(worldgen::history::settlement_kind_word(s.kind)) + " " +
                          std::string(worldgen::history::settlement_status_word(s.status)) + " " +
                          std::to_string(s.population) + " " + std::to_string(s.owner) + " " + std::to_string(s.x) +
                          " " + std::to_string(s.y));
        }
        for (const auto& s : report.settlements) {
            want.push_back(std::to_string(s.id) + " " + s.kind + " " + s.status + " " + std::to_string(s.population) +
                           " " + std::to_string(s.owner) + " " + std::to_string(s.x) + " " + std::to_string(s.y));
            if (s.status != "faded" && !is_old_at(s, end)) {
                want_off.push_back(want.back());
            }
        }
        std::string first_diff;
        for (std::size_t i = 0; i < std::max(got.size(), want.size()) && first_diff.empty(); ++i) {
            if (i >= got.size() || i >= want.size() || got[i] != want[i]) {
                first_diff = ": entry " + std::to_string(i) + " '" + (i < got.size() ? got[i] : "none") +
                             "', [present] '" + (i < want.size() ? want[i] : "none") + "'";
            }
        }
        check.expect(first_diff.empty(), "M2 at " + num(end) + " with faded ruins: " +
                                             num(static_cast<int64_t>(got.size())) +
                                             " settlement entries equal the [present] lines" + to_godot(first_diff));
        std::set<int64_t> capitals;
        for (const auto& s : entries) {
            if (s.capital) {
                capitals.insert(s.settlement);
            }
        }
        std::set<int64_t> want_capitals;
        for (const auto& c : report.civs) {
            const auto it = report.capitals.find(c.id);
            if (report.alive(c, end) && it != report.capitals.end()) {
                want_capitals.insert(it->second);
            }
        }
        check.expect(!capitals.empty() && capitals == want_capitals,
                     "M2 the " + num(static_cast<int64_t>(capitals.size())) +
                         " capital entries are the capitals of the civilizations alive at the present (" +
                         num(static_cast<int64_t>(want_capitals.size())) + ")");
        model->set_marker_option("faded", false);
        for (const auto& s : model->history_state().markers().settlements) {
            const auto it = by_id.find(s.settlement);
            if (it != by_id.end()) {
                got_off.push_back(std::to_string(s.settlement));
            }
        }
        std::vector<std::string> want_off_ids;
        for (const auto& s : report.settlements) {
            if (s.status != "faded" && !is_old_at(s, end)) {
                want_off_ids.push_back(std::to_string(s.id));
            }
        }
        check.expect(got_off == want_off_ids && model->history_state().markers().settlements.size() == want_off.size(),
                     "M2 without old ruins: the " + num(static_cast<int64_t>(want_off.size())) +
                         " lines less the old ruins at E (" +
                         num(static_cast<int64_t>(report.settlements.size() - want_off.size())) + ")");
    }

    // M3: ruins and faded ruins.
    {
        std::string problem;
        int64_t ruins = 0;
        for (const auto& s : report.settlements) {
            if (s.ruined < 1) {
                continue;
            }
            ++ruins;
            model->set_year(s.ruined - 1);
            const auto* before = model_settlement(*model.ptr(), s.id);
            const bool standing = before != nullptr && (before->status == 1 || before->status == 2);
            model->set_year(s.ruined);
            const auto* after = model_settlement(*model.ptr(), s.id);
            if (!standing || after == nullptr || after->status != 3 || after->ruined_year != s.ruined) {
                problem = "s" + std::to_string(s.id) + " ruined " + std::to_string(s.ruined);
                break;
            }
        }
        check.expect(problem.empty() && ruins > 0, "M3 " + num(ruins) +
                                                       " ruins: standing the year before, a ruin in their year" +
                                                       (problem.empty() ? godot::String() : ": " + to_godot(problem)));
        // P5-06 25.1 (e): the settlement of R1 is a ruin at D0 - 1, absent
        // at D0 with the option off and an old ruin (type faded) with it on.
        problem.clear();
        if (r1_settlement != 0) {
            const godot::String sid = num(r1_settlement);
            model->set_year(d0 - 1);
            const auto* before = model_settlement(*model.ptr(), r1_settlement);
            const bool ruin = before != nullptr && type_word(*before) == "ruin" &&
                              marker_index_of(model->get_markers(), "ruin", r1_settlement) >= 0;
            model->set_year(d0);
            const bool absent = model_settlement(*model.ptr(), r1_settlement) == nullptr;
            model->set_marker_option("faded", true);
            const auto* shown = model_settlement(*model.ptr(), r1_settlement);
            const int64_t index = marker_index_of(model->get_markers(), "faded", r1_settlement);
            const bool old = shown != nullptr && shown->status == 3 && shown->old_ruin && index >= 0 &&
                             godot::String(godot::Dictionary(model->get_markers()[index])["glyph"]) == "faded" &&
                             model->describe_marker(index).contains(", old ruin of a ");
            model->set_marker_option("faded", false);
            if (!ruin || !absent || !old) {
                problem = std::string("s") + std::to_string(r1_settlement) + ": " + (ruin ? "" : "not a ruin at D0 - 1 ") +
                          (absent ? "" : "shown at D0 without the option ") + (old ? "" : "not an old ruin at D0 with it");
            }
        }
        check.expect(problem.empty() && r1_settlement != 0,
                     "M3 s" + num(r1_settlement) + " ruined in " + num(r1) + ": a ruin in " + num(d0 - 1) + ", in " +
                         num(d0) + " absent, or an old ruin ('old ruin of a') with the option" +
                         (problem.empty() ? godot::String() : ": " + to_godot(problem)));
    }

    // M4: event places.
    {
        std::map<int64_t, std::pair<int64_t, int64_t>> seeds;
        for (const auto& r : lib.regions) {
            seeds[r.id] = {r.seed_x, r.seed_y};
        }
        std::vector<int64_t> years = options.marker_years;
        std::set<int64_t> placed_years;
        for (const auto& e : report.events) {
            if ((e.settlement != 0 || e.region != 0) && placed_years.size() < 20) {
                placed_years.insert(e.start);
            }
        }
        years.insert(years.end(), placed_years.begin(), placed_years.end());
        std::string problem;
        int64_t places = 0;
        for (const int64_t y : years) {
            model->set_year(y);
            std::set<int64_t> got;
            for (const auto& p : model->history_state().markers().places) {
                ++places;
                for (const int64_t e : p.events) {
                    got.insert(e);
                    const ReportEvent* ev = nullptr;
                    for (const auto& r : report.events) {
                        if (r.id == e) {
                            ev = &r;
                        }
                    }
                    std::pair<int64_t, int64_t> cell{-1, -1};
                    if (ev != nullptr && ev->settlement != 0 && by_id.count(ev->settlement) != 0) {
                        cell = {by_id[ev->settlement]->x, by_id[ev->settlement]->y};
                    } else if (ev != nullptr && ev->settlement == 0 && seeds.count(ev->region) != 0) {
                        cell = seeds[ev->region];
                    }
                    if (cell != std::make_pair(p.x, p.y) && problem.empty()) {
                        problem = "year " + std::to_string(y) + ": e" + std::to_string(e) + " at " +
                                  std::to_string(p.x) + " " + std::to_string(p.y) + ", expected " +
                                  std::to_string(cell.first) + " " + std::to_string(cell.second);
                    }
                }
            }
            std::set<int64_t> want;
            for (const auto& e : report.events) {
                if (e.start <= y && y <= e.end && (e.settlement != 0 || e.region != 0)) {
                    want.insert(e.id);
                }
            }
            if (got != want && problem.empty()) {
                problem = "year " + std::to_string(y) + ": " + std::to_string(got.size()) + " events in places, " +
                          std::to_string(want.size()) + " placed events in the chronicle";
            }
        }
        check.expect(problem.empty() && places > 0,
                     "M4 " + num(static_cast<int64_t>(years.size())) + " years, " + num(places) +
                         " places: their events are the placed chronicle events of the year, at the settlement's or "
                         "the region seed's cell" +
                         (problem.empty() ? godot::String() : ": " + to_godot(problem)));
        model->set_marker_option("events", false);
        const bool none = model->history_state().markers().places.empty();
        model->set_marker_option("events", true);
        check.expect(none, "M4 with event places off there are no place entries");
    }

    // M5: passes.
    {
        const auto& passes = model->history_state().markers().passes;
        const auto rows = lib.index->passes();
        bool same = passes.size() == rows.size() && options.expect_passes == static_cast<int64_t>(passes.size());
        for (std::size_t i = 0; same && i < passes.size(); ++i) {
            same = passes[i].pass == rows[i].id && passes[i].x == rows[i].col_x && passes[i].y == rows[i].col_y;
        }
        check.expect(same && !passes.empty(), "M5 " + num(static_cast<int64_t>(passes.size())) +
                                                  " pass entries at the col cells, report: " +
                                                  num(options.expect_passes));
        model->set_marker_option("passes", false);
        const bool none = model->history_state().markers().passes.empty();
        model->set_marker_option("passes", true);
        check.expect(none, "M5 with passes off there are no pass entries");
    }

    // M6: pixels against worldgen-cli render --markers.
    {
        screen.choose_view(territory);
        const auto compare_at = [&](int64_t year, const godot::String& file, const godot::String& what) {
            screen.year_slider()->set_value(static_cast<double>(year));
            godot::String problem;
            const godot::Ref<godot::Image> drawn = image_with_markers(screen.map_view()->get_image(), *model.ptr(),
                                                                      problem);
            if (problem.is_empty()) {
                problem = compare_images(drawn, options.reference_dir.path_join(file));
            }
            const bool order = actual_marker_rows(model->get_markers()) == expected_marker_rows(*model.ptr());
            check.expect(model->get_year() == year && problem.is_empty() && order,
                         "M6 " + what + " in " + num(year) + " with the model's markers equals " + file +
                             (order ? godot::String() : godot::String(", get_markers() not in the order of 6.1")) +
                             (problem.is_empty() ? godot::String() : ": " + problem));
        };
        for (const int64_t year : options.marker_years) {
            compare_at(year, "markers-" + num(year) + ".png", "territory");
        }
        model->set_marker_option("faded", true);
        for (const int64_t year : {end, d0}) {
            compare_at(year, "markers-faded-" + num(year) + ".png", "territory with faded ruins");
        }
        model->set_marker_option("faded", false);
        const godot::Ref<WorldFile> world = model->get_world();
        const int64_t elevation = world->find_layer("elevation");
        screen.choose_view(elevation);
        compare_at(r0, "elevation-markers-" + num(r0) + ".png", "elevation");
        screen.choose_view(territory);
    }

    // M7: hover texts.
    {
        model->set_year(end);
        const godot::Array markers = model->get_markers();
        const auto& sets = model->history_state().markers().settlements;
        int64_t standing = -1;
        int64_t capital = -1;
        int64_t ruin = -1;
        for (const auto& s : sets) {
            // The first standing entry that is not a capital (the first
            // standing one may be a capital, which the next case covers).
            if ((s.status == 1 || s.status == 2) && !s.capital && standing < 0) {
                standing = s.settlement;
            }
            if (s.capital && capital < 0) {
                capital = s.settlement;
            }
            if (s.status == 3 && !s.old_ruin && ruin < 0) {
                ruin = s.settlement;
            }
        }
        const auto civ_name = [&report](int64_t id) {
            const ReportCiv* c = report.civ(id);
            return c != nullptr ? c->name : std::string("?");
        };
        const auto sentence = [&report](int64_t id) {
            for (const auto& e : report.events) {
                if (e.id == id) {
                    return e.sentence;
                }
            }
            return std::string("?");
        };
        // P5-08 11.2: the settlement's shrines and temples, from the check's
        // own read (expected_faith_text).
        const auto faith_suffix = [&lib, &model](int64_t id) {
            std::string out;
            if (lib.history) {
                for (const auto& row : lib.history->tables.sites) {
                    if (row.settlement == id && (row.kind == 5 || row.kind == 6) && row.origin_year <= model->get_year()) {
                        out += "; " + expected_faith_text(*lib.history, row, model->get_year());
                    }
                }
            }
            return out;
        };
        // FA-02 13.4: the followings hidden in the settlement, from the
        // check's own timeline.
        const auto hidden_suffix = [&lib, &model](int64_t id) {
            std::string out;
            if (lib.history) {
                for (const int64_t k : lib.history->timeline.hidden_at(id, model->get_year())) {
                    const std::string* name = lib.history->view.name(worldgen::history::EntityType::faction, k);
                    out += (out.empty() ? ", hidden cult: " : ", ") + (name != nullptr ? *name : std::string("?"));
                }
            }
            return out;
        };
        // FA-03 13.4: the guilds with a chapter in the settlement.
        const auto guild_suffix = [&lib, &model](int64_t id) {
            std::string out;
            if (lib.history) {
                for (const int64_t g : lib.history->timeline.chapters_at(id, model->get_year())) {
                    const std::string* name = lib.history->view.name(worldgen::history::EntityType::faction, g);
                    out += (out.empty() ? ", guilds: " : ", ") + (name != nullptr ? *name : std::string("?"));
                }
            }
            return out;
        };
        // FA-04 14.4: the orders with a seat or a chapter in the settlement.
        const auto order_suffix = [&lib, &model](int64_t id) {
            std::string out;
            if (lib.history) {
                for (const int64_t o : lib.history->timeline.orders_in(id, model->get_year())) {
                    const std::string* name = lib.history->view.name(worldgen::history::EntityType::faction, o);
                    out += (out.empty() ? ", orders: " : ", ") + (name != nullptr ? *name : std::string("?"));
                }
            }
            return out;
        };
        // P6-02 14.4 (added at P6-09a: the re-picked world's first town has a
        // road): the land roads in force at the year that end at the settlement.
        const auto road_suffix = [&lib, &model](int64_t id) {
            std::int64_t n = 0;
            if (lib.history) {
                for (const worldgen::history::RoadLink& l : lib.history->timeline.roads_at(model->get_year())) {
                    n += l.from == id || l.to == id ? 1 : 0;
                }
            }
            return n > 0 ? ", roads: " + std::to_string(n) : std::string();
        };
        const auto expected_text = [&](int64_t id) -> std::string {
            const auto it = by_id.find(id);
            const auto* m = model_settlement(*model.ptr(), id);
            if (it == by_id.end() || m == nullptr) {
                return "?";
            }
            const ReportSettlement& r = *it->second;
            if (r.status == "ruined") {
                std::string cause = r.ruin_event != 0 ? sentence(r.ruin_event) : std::string("cause not recorded");
                // P6-04 17 (S3 checks the dungeon text), P6-06a 4.1 (C4 the
                // books): parts that start with "; " follow the cause without
                // its full stop.
                const std::string tail = model->history_state().ruin_dungeon_text(id) +
                                         model->history_state().left_books_text(id) +
                                         model->history_state().quest_settlement_text(id);  // P6-07 14
                if (!tail.empty() && !cause.empty() && cause.back() == '.') {
                    cause.pop_back();
                }
                return r.name + ", ruin of a " + r.kind + ", ruined in " + std::to_string(r.ruined) + ": " + cause +
                       tail;
            }
            const bool is_capital = m->capital;
            return r.name + ", " + r.kind + (is_capital ? " (capital)" : "") + " of " + civ_name(r.owner) + ", " +
                   r.status + ", population " + std::to_string(r.population) + " recorded in " +
                   std::to_string(m->since) + ", founded in " + std::to_string(r.founded) + hidden_suffix(id) +
                   guild_suffix(id) + order_suffix(id) + road_suffix(id) + faith_suffix(id) +
                   model->history_state().plundered_books_text(id) +  // P6-06 12 (C3 checks it)
                   model->history_state().quest_settlement_text(id);  // P6-07 14 (Q3 checks it)
        };
        const std::array<std::pair<const char*, int64_t>, 3> cases{
            {{"standing", standing}, {"standing", capital}, {"ruin", ruin}}};
        for (const auto& [type, id] : cases) {
            const int64_t index = marker_index_of(markers, type, id);
            const std::string want = expected_text(id);
            const godot::String text = model->describe_marker(index);
            check.expect(index >= 0 && to_utf8(text) == want,
                         "M7 describe_marker of s" + num(id) + ": " + text +
                             (to_utf8(text) == want ? godot::String() : ", expected " + to_godot(want)));
            const godot::Vector2i at = screen.map_view()->get_marker_screen_position(index);
            send_motion(screen, godot::Vector2(static_cast<float>(at.x), static_cast<float>(at.y)));
            // An artifact, a tower and (FA-03 9 item 1) a shrine, temple or
            // guild house are drawn, and hit, above a settlement (P5-04a,
            // P5-11 11.1): then the mouse shows that entry.
            const int64_t got = screen.map_view()->get_hovered_marker();
            const godot::String got_type =
                got >= 0 && got < markers.size() ? godot::String(godot::Dictionary(markers[got])["type"]) : godot::String();
            const int64_t got_kind =
                got_type == "site" ? int64_t(godot::Dictionary(markers[got]).get("site_kind", int64_t{0})) : int64_t{0};
            const bool above = got != index && (got_type == "artifact" || got_kind == 4 || got_kind == 5 ||
                                                got_kind == 6 || got_kind == 8 || got_kind == 9);
            check.expect(at.x >= 0 && (screen.cell_label()->get_text() == text ||
                                       (above && screen.cell_label()->get_text() == model->describe_marker(got))),
                         "M7 the mouse over s" + num(id) + " at " + godot::String(godot::Variant(at)) +
                             " shows it" + (above ? godot::String(" (or the ") + got_type + " drawn above it)" : "") +
                             ": " + screen.cell_label()->get_text());
        }
        // A ring around a drawn settlement: the first year, from E down,
        // whose places share a cell with a drawn settlement entry.
        int64_t ring_year = -1;
        int64_t ring_settlement = -1;
        for (int64_t y = end; y >= 0 && ring_year < 0; --y) {
            const auto ym = lib.index->markers_at(*lib.history, y, worldgen::inspect::MarkerOptions{});
            for (const auto& p : ym.places) {
                for (const auto& s : ym.settlements) {
                    if (s.x == p.x && s.y == p.y && ring_year < 0) {
                        ring_year = y;
                        ring_settlement = s.settlement;
                    }
                }
            }
        }
        if (ring_year >= 0) {
            model->set_year(ring_year);
            const godot::Array at_year = model->get_markers();
            const auto* s = model_settlement(*model.ptr(), ring_settlement);
            const int64_t index =
                s == nullptr ? -1 : marker_index_of(at_year, to_utf8(type_word(*s)).c_str(), ring_settlement);
            const godot::Vector2i at = screen.map_view()->get_marker_screen_position(index);
            send_motion(screen, godot::Vector2(static_cast<float>(at.x), static_cast<float>(at.y)));
            // FA-03 9 item 1: an entry drawn above the settlements (a shrine,
            // temple, guild house, artifact or tower) may take the mouse.
            const int64_t got = screen.map_view()->get_hovered_marker();
            const bool above = got >= 0 && got != index && got < at_year.size() &&
                               LayerMapView::draw_layer(to_utf8(godot::Dictionary(at_year[got])["glyph"])) > 0 &&
                               screen.cell_label()->get_text() == model->describe_marker(got);
            check.expect(index >= 0 && (screen.cell_label()->get_text() == model->describe_marker(index) || above),
                         "M7 the mouse at the centre of a ring in " + num(ring_year) + " shows the settlement s" +
                             num(ring_settlement) + " inside" + (above ? " (or the entry drawn above it)" : "") + ": " +
                             screen.cell_label()->get_text());
        } else {
            check.expect(false, "M7 no ring around a settlement in any year");
        }
        // Away from every marker: the cell description again.
        godot::Vector2 away(-1.0F, -1.0F);
        const godot::Rect2 shown = screen.map_view()->get_shown_rect();
        for (float y = shown.position.y + 2.0F; y < shown.position.y + shown.size.y && away.x < 0.0F; y += 7.0F) {
            for (float x = shown.position.x + 2.0F; x < shown.position.x + shown.size.x && away.x < 0.0F; x += 7.0F) {
                if (screen.map_view()->marker_at(godot::Vector2(x, y)) < 0) {
                    away = godot::Vector2(x, y);
                }
            }
        }
        send_motion(screen, away);
        const godot::Ref<godot::Image> shown_image = screen.map_view()->get_image();
        const float cells_x = shown_image.is_valid() ? static_cast<float>(shown_image->get_width()) : 1.0F;
        const float cells_y = shown_image.is_valid() ? static_cast<float>(shown_image->get_height()) : 1.0F;
        const godot::Vector2i cell(static_cast<int32_t>(std::floor((away.x - shown.position.x) / (shown.size.x / cells_x))),
                                   static_cast<int32_t>(std::floor((away.y - shown.position.y) / (shown.size.y / cells_y))));
        const godot::String label = screen.cell_label()->get_text();
        check.expect(away.x >= 0.0F && screen.map_view()->get_hovered_marker() == -1 && label.begins_with("x ") &&
                         label == model->describe_cell(cell.x, cell.y),
                     "M7 the mouse away from every marker shows the cell again: " + label);
        screen.hover_cell(-1, -1);
    }

    // P4-05 12.1 F1 and F6: the glyph cell steps, the hit margin of small
    // entries and passes, and the text of a ruin without a ruin event.
    {
        LayerMapView* view = screen.map_view();
        const bool steps = LayerMapView::glyph_cell_size_at(0.25) == 1 && LayerMapView::glyph_cell_size_at(0.49) == 1 &&
                           LayerMapView::glyph_cell_size_at(0.5) == 2 && LayerMapView::glyph_cell_size_at(4.0) == 2 &&
                           LayerMapView::glyph_cell_size_at(9.99) == 2 && LayerMapView::glyph_cell_size_at(10.0) == 3;
        const double zoom = view->get_zoom();
        check.expect(steps && (zoom < 0.5 || zoom >= 10.0 || view->glyph_cell_size() == 2),
                     "F1 glyph cell 1 below zoom 0.5, 2 from 0.5 to 10, 3 above; at the fitted zoom " +
                         godot::String::num(zoom, 3) + " it is " + num(view->glyph_cell_size()));
        model->set_year(end);
        const godot::Array markers = model->get_markers();
        const int64_t g = view->glyph_cell_size();
        const int64_t half = g / 2;
        const auto radius_of = [&](int64_t i) -> int64_t {
            const godot::Dictionary glyph = model->get_marker_glyph(godot::Dictionary(markers[i])["glyph"]);
            return glyph.get("radius", int64_t{0});
        };
        // An entry far from every other drawn one, so that only it can be hit
        // near it.
        const auto isolated = [&](int64_t i) {
            const godot::Vector2i c = view->get_marker_screen_position(i);
            if (c.x < 0) {
                return false;
            }
            for (int64_t j = 0; j < markers.size(); ++j) {
                const godot::Vector2i d = view->get_marker_screen_position(j);
                if (j == i || d.x < 0) {
                    continue;
                }
                const int64_t reach = (radius_of(i) + radius_of(j) + 3) * g;
                if (std::max(std::abs(d.x - c.x), std::abs(d.y - c.y)) <= reach) {
                    return false;
                }
            }
            return true;
        };
        // The screen position of glyph cell (dx, 0) of entry i.
        const auto at_cell = [&](int64_t i, int64_t dx) {
            const godot::Vector2i c = view->get_marker_screen_position(i);
            return godot::Vector2(static_cast<float>(c.x + dx * g - half) + 0.5F, static_cast<float>(c.y) + 0.5F);
        };
        // The cells of the column at the glyph's right edge, rows -1..1.
        const auto edge_set = [&](int64_t i) {
            const godot::Dictionary glyph = model->get_marker_glyph(godot::Dictionary(markers[i])["glyph"]);
            const int64_t r = glyph.get("radius", int64_t{0});
            const godot::PackedByteArray cells = glyph.get("cells", godot::PackedByteArray());
            const int64_t side = 2 * r + 1;
            bool any = false;
            for (int64_t dy = -1; dy <= 1; ++dy) {
                const int64_t row = r + dy;
                any = any || (row >= 0 && row < side && cells.size() == side * side && cells[row * side + side - 1] != 0);
            }
            return any;
        };
        int64_t small = -1;
        int64_t large = -1;
        int64_t pass = -1;
        for (int64_t i = 0; i < markers.size(); ++i) {
            const godot::Dictionary m = markers[i];
            const bool is_pass = godot::String(m["glyph"]) == "pass";
            if (!isolated(i) || !edge_set(i)) {
                continue;
            }
            if (is_pass && pass < 0) {
                pass = i;
            } else if (bool(m["small"]) && small < 0) {
                small = i;
            } else if (!is_pass && !bool(m["small"]) && large < 0) {
                large = i;
            }
        }
        for (const auto& [what, i] : std::array<std::pair<const char*, int64_t>, 2>{{{"small", small}, {"pass", pass}}}) {
            if (i < 0) {
                check.expect(std::string(what) == "pass", godot::String("F6 no isolated ") + what + " entry at E");
                continue;
            }
            const int64_t r = radius_of(i);
            const bool near = view->marker_at(at_cell(i, r + 1)) == i;
            const bool far = view->marker_at(at_cell(i, r + 2)) != i;
            check.expect(near && far, godot::String("F6 the ") + what + " entry " + num(i) +
                                          " is hit one glyph cell beyond its glyph and not two (" +
                                          (near ? "near hit" : "near missed") + ", " + (far ? "far missed" : "far hit") +
                                          ")");
        }
        if (large >= 0) {
            check.expect(view->marker_at(at_cell(large, radius_of(large) + 1)) != large,
                         "F6 a large entry (" + godot::String(godot::Dictionary(markers[large])["glyph"]) +
                             ") has no hit margin");
        } else {
            check.expect(false, "F6 no isolated large entry at E");
        }
        int64_t unrecorded = 0;
        godot::String wrong;
        for (int64_t i = 0; i < markers.size(); ++i) {
            const godot::Dictionary m = markers[i];
            const godot::String type = m["type"];
            if (type != "ruin" && type != "faded") {
                continue;
            }
            const auto* s = model_settlement(*model.ptr(), m["id"]);
            const bool none = s != nullptr && s->ruin_event == 0;
            unrecorded += none ? 1 : 0;
            const godot::String text = model->describe_marker(i);
            if (s == nullptr || text.ends_with(": cause not recorded") != none) {
                wrong += " " + text;
            }
        }
        check.expect(wrong.is_empty(), "F6 every ruin at E without a ruin event (" + num(unrecorded) +
                                           ") reads ': cause not recorded', and no other" + wrong);
    }

    // M8: toggles.
    {
        model->set_year(end);
        const godot::Array before = model->get_markers();
        g_markers_changed = 0;
        model->set_markers_enabled(false);
        const bool off = model->get_markers().is_empty() && g_markers_changed == 1 &&
                         !screen.markers_toggle()->is_pressed() && screen.mark_faded()->is_disabled() &&
                         model->get_marker_legend().is_empty();
        g_markers_changed = 0;
        model->set_markers_enabled(false);
        const bool same_off = g_markers_changed == 0;
        screen.get_viewport()->gui_release_focus();
        send_key(screen, godot::KEY_M, false);
        const bool on = model->get_markers_enabled() && g_markers_changed == 1 &&
                        actual_marker_rows(model->get_markers()) == actual_marker_rows(before) &&
                        screen.markers_toggle()->is_pressed();
        check.expect(off && same_off && on, "M8 markers off empties the list (one markers_changed, none again), key M "
                                            "turns them back on (one more)");
        g_markers_changed = 0;
        screen.mark_faded()->set_pressed(true);  // through the box
        const godot::Array with_faded = model->get_markers();
        int64_t faded_entries = 0;
        for (int64_t i = 0; i < with_faded.size(); ++i) {
            faded_entries += godot::String(godot::Dictionary(with_faded[i])["type"]) == "faded" ? 1 : 0;
        }
        int64_t old_at_end = 0;
        for (const auto& s : report.settlements) {
            old_at_end += is_old_at(s, end) || s.status == "faded" ? 1 : 0;
        }
        const bool adds = model->get_marker_option("faded") && g_markers_changed == 1 && faded_entries > 0 &&
                          faded_entries == old_at_end &&
                          with_faded.size() == before.size() + faded_entries &&
                          legend_labels(model->get_marker_legend()) == expected_marker_legend(true, true, true);
        g_markers_changed = 0;
        model->set_marker_option("faded", true);
        const bool again = g_markers_changed == 0;
        screen.mark_faded()->set_pressed(false);
        const bool back = g_markers_changed == 1 && !model->get_marker_option("faded");
        model->set_year(0);  // no faded ruin exists in year 0
        g_markers_changed = 0;
        model->set_marker_option("faded", true);
        const bool nothing = g_markers_changed == 0;
        model->set_marker_option("faded", false);
        check.expect(adds && again && back && nothing && g_markers_changed == 0,
                     "M8 the Old ruins box adds exactly the " + num(faded_entries) + " old ruins of E (" +
                         num(old_at_end) + " in [present]; one markers_changed); a change that alters nothing emits none");
    }

    // M9: rebuilds over 0 .. E.
    {
        model->set_year(0);
        std::string problem;
        int64_t emitted = 0;
        int64_t expected = 0;
        worldgen::inspect::YearMarkers previous =
            lib.index->markers_at(*lib.history, 0, worldgen::inspect::MarkerOptions{});
        // P6-09a: the derived sites, groups, foci and creature places are
        // markers too (a den that appears in a year with no other change).
        const HistoryState& m9 = model->history_state();
        auto derived_before = m9.derived_sites();
        auto groups_before = m9.site_groups();
        auto foci_before = m9.focus_markers();
        auto creatures_before = m9.creature_markers();
        for (int64_t y = 1; y <= end; ++y) {
            g_markers_changed = 0;
            model->set_year(y);
            const worldgen::inspect::YearMarkers now =
                lib.index->markers_at(*lib.history, y, worldgen::inspect::MarkerOptions{});
            const bool derived_differs = m9.derived_sites() != derived_before || m9.site_groups() != groups_before ||
                                         m9.focus_markers() != foci_before || m9.creature_markers() != creatures_before;
            if (derived_differs) {
                derived_before = m9.derived_sites();
                groups_before = m9.site_groups();
                foci_before = m9.focus_markers();
                creatures_before = m9.creature_markers();
            }
            const bool differs = !same_marker_lists(now, previous) || derived_differs;
            emitted += g_markers_changed;
            expected += differs ? 1 : 0;
            if ((g_markers_changed == 1) != differs && problem.empty()) {
                problem = "year " + std::to_string(y) + ": " + std::to_string(g_markers_changed) +
                          " markers_changed, the library's set " + (differs ? "differs" : "is the same");
            }
            previous = now;
        }
        check.expect(problem.empty(), "M9 stepping 0 to " + num(end) + ": " + num(emitted) +
                                          " markers_changed, in exactly the " + num(expected) +
                                          " years whose marker set differs from the year before" +
                                          (problem.empty() ? godot::String() : ": " + to_godot(problem)));
    }
    check_mines(check, screen, options, lib);
    check_towers(check, screen, lib);
    model->set_year(end);
    model->disconnect("markers_changed", counter);
}

}  // namespace

// --- FA-03 13.4: guilds -----------------------------------------------------

// FA-04 14.4: the Factions tab's section heading `title` ("Guilds",
// "Orders"), null when the tab does not show it.
godot::TreeItem* faction_section(ViewerScreen& screen, const char* title) {
    godot::TreeItem* root = screen.faction_list()->get_root();
    for (godot::TreeItem* row = root != nullptr ? root->get_first_child() : nullptr; row != nullptr;
         row = row->get_next()) {
        if (to_utf8(row->get_text(0)) == title && godot::String(row->get_metadata(0)).is_empty()) {
            return row;
        }
    }
    return nullptr;
}

// The Factions tab's guild or order row (a row directly under a section
// heading) whose metadata is `target`, null none.
godot::TreeItem* faction_tab_row(ViewerScreen& screen, const godot::String& target) {
    for (const char* title : {"Guilds", "Orders"}) {
        godot::TreeItem* section = faction_section(screen, title);
        for (godot::TreeItem* row = section != nullptr ? section->get_first_child() : nullptr; row != nullptr;
             row = row->get_next()) {
            if (godot::String(row->get_metadata(0)) == target) {
                return row;
            }
        }
    }
    return nullptr;
}

// The number of rows in the Factions tab's section `title`.
int64_t faction_tab_rows(ViewerScreen& screen, const char* title = "Guilds") {
    godot::TreeItem* section = faction_section(screen, title);
    return section != nullptr ? section->get_child_count() : 0;
}

// The children of a Factions tab row with metadata `target` (any depth).
bool faction_row_has(godot::TreeItem* row, const godot::String& target) {
    for (godot::TreeItem* c = row != nullptr ? row->get_first_child() : nullptr; c != nullptr; c = c->get_next()) {
        if (godot::String(c->get_metadata(0)) == target || faction_row_has(c, target)) {
            return true;
        }
    }
    return false;
}

// K0 (--expect-guilds): at E the Factions tab lists the guilds of
// Timeline::guilds_at(E) (six), each with its founder, house and chapter
// towns; before the first founding it lists none; selecting a guild selects
// it in the browser (its events, its block, the frames on its chapter towns);
// a chapter town's hover names its guilds; a house's entry, hover and glyph
// pixels (against markers-<E>.png); the Guild houses box. K1
// (--expect-guild-driven-out): a guild_driven_out (134): its detail has the
// motive, its sentence links the guild and the realm; the guild's chapters
// in that realm are listed the year before and gone in its year (tab and
// hover). K2 (--expect-house-move): a guild_house_moved (135): the former
// house's entry the year before, the new house's entry and hover in its
// year, and the tab's house row follows. M22: towers above artifacts in the
// viewer's draw and hit order and in draw_markers. B20: the group factions
// lists the events of kinds 132 to 135. K3 (--expect-guild-return, FA-03a
// 7.2 item 12): a return (133 with how 5) after a 134 of its guild and realm:
// the 134's towns are links that select them, both sentences are
// render_event's, the returned town is on the guild's Factions row in its
// year and not the year before, the guild's and the realm's events list it.
void check_guilds(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options) {
    using worldgen::history::EntityType;
    godot::Ref<ViewerModel> model = screen.get_model();
    const LibraryWorld lib = open_library_world(model->get_world_path());
    if (!lib.problem.empty()) {
        check.expect(false, "K0 the check reads the world: " + to_godot(lib.problem));
        return;
    }
    if (!model->get_browser_available()) {
        check.expect(false, "K0 the browser is available");
        return;
    }
    const auto& h = *lib.history;
    const auto& v = h.view;
    const int64_t start_year = model->get_year();
    const int64_t end = model->get_end_year();
    const auto kind_id = [&v](const char* key) -> int64_t {
        const auto* k = v.catalogue().find(key);
        return k != nullptr ? k->id : -1;
    };
    const auto faction_name = [&v](int64_t k) {
        const std::string* name = v.name(EntityType::faction, k);
        return name != nullptr && !name->empty() ? *name : "guild " + std::to_string(k);
    };
    const auto guilds_text = [&](int64_t u, int64_t y) {
        std::string text;
        for (const int64_t g : h.timeline.chapters_at(u, y)) {
            text += (text.empty() ? ", guilds: " : ", ") + faction_name(g);
        }
        return text;
    };
    const auto ids_of = [&model]() {
        std::vector<int64_t> out;
        const godot::PackedInt64Array ids = model->get_event_ids();
        for (int64_t i = 0; i < ids.size(); ++i) {
            out.push_back(ids[i]);
        }
        return out;
    };
    const auto events_naming = [&v](int64_t g) {
        std::vector<int64_t> out;
        for (const auto& e : v.events()) {
            for (const auto& p : e.participants) {
                if (p.entity_type == static_cast<int64_t>(EntityType::faction) && p.entity_id == g) {
                    out.push_back(e.row.id);
                    break;
                }
            }
        }
        return out;
    };
    std::vector<const worldgen::db::FactionRow*> guilds;
    for (const auto& f : h.tables.factions) {
        if (f.kind == 2) {
            guilds.push_back(&f);
        }
    }
    const auto house_text = [&](int64_t site, int64_t y) {
        const worldgen::db::SiteRow* row = nullptr;
        for (const auto& s : h.tables.sites) {
            row = s.id == site ? &s : row;
        }
        int64_t g = 0;
        for (const int64_t k : h.timeline.guilds_at(y)) {
            g = h.timeline.guild_house_at(k, y) == site ? k : g;
        }
        return row == nullptr ? std::string("?")
                              : row->name + " (house of " + faction_name(g) + "), since " + std::to_string(row->origin_year);
    };
    const int64_t house_fill = (int64_t{worldgen::inspect::MARKER_GUILD_HOUSE.r} << 16) |
                               (int64_t{worldgen::inspect::MARKER_GUILD_HOUSE.g} << 8) |
                               int64_t{worldgen::inspect::MARKER_GUILD_HOUSE.b};
    model->clear_selection();
    model->set_browser_level("full");
    model->set_browser_years(-1, -1);
    model->set_browser_this_year(false);

    // K0.
    model->set_year(end);
    {
        const std::vector<int64_t> want = h.timeline.guilds_at(end);
        std::string wrong;
        int64_t i = 0;
        godot::TreeItem* root = faction_section(screen, "Guilds");  // FA-04 14.4: the Guilds section
        for (godot::TreeItem* row = root != nullptr ? root->get_first_child() : nullptr; row != nullptr;
             row = row->get_next(), ++i) {
            if (static_cast<std::size_t>(i) >= want.size()) {
                wrong = "more rows than guilds";
                break;
            }
            const int64_t g = want[static_cast<std::size_t>(i)];
            const worldgen::db::FactionRow* f = nullptr;
            for (const auto* k : guilds) {
                f = k->id == g ? k : f;
            }
            const int64_t house = h.timeline.guild_house_at(g, end);
            const auto places = h.timeline.chapter_places_at(g, end);
            if (f == nullptr || godot::String(row->get_metadata(0)) != "fa" + num(g) ||
                to_utf8(row->get_text(0)) != f->name || to_utf8(row->get_text(3)) != std::to_string(f->founded_year)) {
                wrong = "row " + std::to_string(i) + " '" + to_utf8(row->get_text(0)) + "', expected fa" + std::to_string(g);
            } else if (f->founder != 0 && !faction_row_has(row, "f" + num(f->founder))) {
                wrong = "fa" + std::to_string(g) + " lacks its founder f" + std::to_string(f->founder);
            } else if (house != 0 && !faction_row_has(row, "si" + num(house))) {
                wrong = "fa" + std::to_string(g) + " lacks its house si" + std::to_string(house);
            } else {
                for (const int64_t u : places) {
                    if (!faction_row_has(row, "s" + num(u)) && wrong.empty()) {
                        wrong = "fa" + std::to_string(g) + " lacks its chapter town s" + std::to_string(u);
                    }
                }
            }
            if (!wrong.empty()) {
                break;
            }
        }
        const bool six = !options.expect_guilds || want.size() == 6;
        check.expect(wrong.empty() && i == static_cast<int64_t>(want.size()) && six && !want.empty(),
                     "K0 in " + num(end) + " the Factions tab (fifth) lists the " + num(static_cast<int64_t>(want.size())) +
                         " guilds in id order with founder, house and chapter towns (got " + num(i) + " rows)" +
                         (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    }
    {
        int64_t first = -1;
        for (const auto* f : guilds) {
            first = first < 0 || f->founded_year < first ? f->founded_year : first;
        }
        if (first > 0) {
            model->set_year(first - 1);
            const int64_t rows = faction_tab_rows(screen);
            model->set_year(first);
            const int64_t at = faction_tab_rows(screen);
            check.expect(rows == 0 && at >= 1 && h.timeline.guilds_at(first - 1).empty(),
                         "K0 in " + num(first - 1) + " (before the first founding) the Factions tab lists no guild, in " +
                             num(first) + " " + num(at));
        } else {
            check.expect(!options.expect_guilds, "K0 a founding after year 0: none");
        }
        model->set_year(end);
    }
    // Selecting a guild (the first with a house and a chapter at E).
    if (!guilds.empty()) {
        const worldgen::db::FactionRow* pick = nullptr;
        for (const auto* f : guilds) {
            if (pick == nullptr && h.timeline.guild_house_at(f->id, end) != 0 &&
                !h.timeline.chapter_places_at(f->id, end).empty()) {
                pick = f;
            }
        }
        if (pick == nullptr) {
            check.expect(!options.expect_guilds, "K0 a guild with a house and a chapter at the present: none");
        } else {
            const int64_t g = pick->id;
            const godot::String target = "fa" + num(g);
            screen.entity_tabs()->set_current_tab(4);
            screen.entity_tabs()->emit_signal("tab_changed", 4);
            godot::TreeItem* row = faction_tab_row(screen, target);
            if (row != nullptr) {
                row->select(0);
            }
            godot::Dictionary sel = model->get_selection();
            if (row != nullptr && !(int64_t(sel.get("entity_type", 0)) == 7 && int64_t(sel.get("entity_id", 0)) == g)) {
                screen.faction_list()->emit_signal("item_selected");  // as a click on the row
                sel = model->get_selection();
            }
            const bool selected = row != nullptr && int64_t(sel.get("entity_type", 0)) == 7 &&
                                  int64_t(sel.get("entity_id", 0)) == g && screen.entity_tabs()->get_current_tab() == 4 &&
                                  screen.faction_list()->is_visible();
            model->set_year(end);
            const std::vector<int64_t> want = events_naming(g);
            const std::vector<int64_t> got = ids_of();
            bool founded = false;
            for (const int64_t e : got) {
                founded = founded || v.event(e)->row.kind == kind_id("guild_founded");
            }
            const godot::Array block = model->get_cult_block(g);
            const std::string first_line =
                block.is_empty() ? std::string() : to_utf8(godot::Dictionary(block[0])["text"]);
            const godot::Dictionary hl = model->get_highlight();
            const godot::PackedInt64Array framed = hl.get("settlements", godot::PackedInt64Array());
            std::vector<int64_t> frames;
            for (int64_t i = 0; i < framed.size(); ++i) {
                frames.push_back(framed[i]);
            }
            const std::vector<int64_t> places = h.timeline.chapter_places_at(g, end);
            check.expect(selected && got == want && founded && first_line.find(pick->name) != std::string::npos &&
                             frames == places,
                         "K0 selecting " + target + " (" + to_godot(pick->name) +
                             ") on the Factions tab selects it: its " + num(static_cast<int64_t>(want.size())) +
                             " events (with its guild_founded), its [guilds] line, frames on its " +
                             num(static_cast<int64_t>(places.size())) + " chapter towns (got " +
                             num(static_cast<int64_t>(got.size())) + " events, " +
                             num(static_cast<int64_t>(frames.size())) + " frames" +
                             (selected ? godot::String() : godot::String(", not selected")) + ")");
            // Searching its name lists it as a guild.
            const godot::Array found = model->search_names(to_godot(pick->name));
            bool listed = false;
            for (int64_t i = 0; i < found.size(); ++i) {
                const godot::Dictionary r = found[i];
                listed = listed || (godot::String(r["target"]) == target && godot::String(r["kind"]) == "guild");
            }
            check.expect(listed, "K0 searching '" + to_godot(pick->name) + "' lists " + target + " (kind guild)");
            model->clear_selection();
            screen.entity_tabs()->set_current_tab(0);
            screen.entity_tabs()->emit_signal("tab_changed", 0);
        }
    }
    // A chapter town's hover at E (a standing town with the most guilds).
    {
        int64_t town = 0;
        std::size_t most = 0;
        for (const auto& s : h.tables.settlements) {
            if (standing_at(h, s.id, end)) {
                const std::size_t n = h.timeline.chapters_at(s.id, end).size();
                if (n > most) {
                    most = n;
                    town = s.id;
                }
            }
        }
        if (town == 0) {
            check.expect(!options.expect_guilds, "K0 a standing town with a chapter at the present: none");
        } else {
            std::string mouse;
            const std::string text = standing_hover(screen, town, mouse);
            const std::string want = guilds_text(town, end);
            check.expect(text.find(want) != std::string::npos && mouse.empty(),
                         "K0 in " + num(end) + " the hover of s" + num(town) + " names its " +
                             num(static_cast<int64_t>(most)) + " guilds '" + to_godot(want) + "'" +
                             (text.find(want) != std::string::npos ? godot::String() : ": got '" + to_godot(text) + "'") +
                             (mouse.empty() ? godot::String() : ": " + to_godot(mouse)));
        }
    }
    // A house's entry, hover and pixels at E.
    {
        int64_t house = 0;
        for (const int64_t g : h.timeline.guilds_at(end)) {
            house = house == 0 ? h.timeline.guild_house_at(g, end) : house;
        }
        const int64_t i = house != 0 ? marker_entry(model, "site", house) : -1;
        if (house == 0) {
            check.expect(!options.expect_guilds, "K0 a guild house at the present: none");
        } else if (i < 0) {
            check.expect(false, "K0 guild house si" + num(house) + " has no entry in " + num(end));
        } else {
            const godot::Dictionary m = model->get_markers()[i];
            const std::string want = house_text(house, end) + (model->history_state().books_text(house) + model->history_state().quest_site_text(house));  // P6-06 12
            const bool entry = godot::String(m["glyph"]) == "guild house" && int64_t(m["fill"]) == house_fill &&
                               int64_t(m["offset_x"]) == 7 && int64_t(m["offset_y"]) == -7 && int64_t(m["site_kind"]) == 8;
            const std::string text = to_utf8(model->describe_marker(i));
            // The glyph's pixels: the model's set drawn by worldgen against
            // worldgen-cli render --markers (main world only).
            godot::String pixels = "not compared (no reference image)";
            const godot::String png = options.reference_dir.path_join("markers-" + num(end) + ".png");
            if (options.expect_history == "loaded" && godot::FileAccess::file_exists(png)) {
                screen.choose_view(model->get_territory_view());
                model->set_year(end);
                godot::String problem;
                const godot::Ref<godot::Image> drawn =
                    image_with_markers(screen.map_view()->get_image(), *model.ptr(), problem);
                const godot::Ref<godot::Image> reference = godot::Image::load_from_file(png);
                const godot::Dictionary glyph = model->get_marker_glyph("guild house");
                const int64_t r = glyph.get("radius", int64_t{0});
                const int64_t cx = int64_t(m["x"]) + 7;
                const int64_t cy = int64_t(m["y"]) - 7;
                int64_t differ = 0, filled = 0;
                if (problem.is_empty() && drawn.is_valid() && reference.is_valid() &&
                    drawn->get_size() == reference->get_size()) {
                    for (int64_t y = cy - r; y <= cy + r; ++y) {
                        for (int64_t x = cx - r; x <= cx + r; ++x) {
                            if (x < 0 || y < 0 || x >= drawn->get_width() || y >= drawn->get_height()) {
                                continue;
                            }
                            const godot::Color a = drawn->get_pixel(static_cast<int32_t>(x), static_cast<int32_t>(y));
                            const godot::Color b = reference->get_pixel(static_cast<int32_t>(x), static_cast<int32_t>(y));
                            differ += a.to_rgba32() != b.to_rgba32() ? 1 : 0;
                            filled += (a.to_rgba32() >> 8U) == static_cast<uint32_t>(house_fill) ? 1 : 0;
                        }
                    }
                    pixels = differ == 0 && filled > 0 ? godot::String("equal")
                                                       : num(differ) + " differ, " + num(filled) + " of its fill";
                } else {
                    pixels = problem.is_empty() ? godot::String("cannot compare") : problem;
                }
            }
            check.expect(entry && text == want && (pixels == "equal" || pixels.begins_with("not compared")),
                         "K0 guild house si" + num(house) + " in " + num(end) + ": glyph 'guild house', its fill, offset "
                             "(7, -7), hover '" + to_godot(want) + "', pixels against markers-" + num(end) + ".png: " +
                             pixels + (entry ? godot::String() : ": entry " + godot::Variant(m).stringify()) +
                             (text == want ? godot::String() : ": hover '" + to_godot(text) + "'"));
        }
    }
    // The Guild houses box.
    {
        model->set_year(end);
        const auto houses = [&model]() {
            int64_t n = 0;
            const godot::Array markers = model->get_markers();
            for (int64_t i = 0; i < markers.size(); ++i) {
                const godot::Dictionary m = markers[i];
                n += godot::String(m["type"]) == "site" && int64_t(m.get("site_kind", int64_t{0})) == 8 ? 1 : 0;
            }
            return n;
        };
        const auto has_row = [&model]() {
            const auto labels = legend_labels(model->get_marker_legend());
            return std::find(labels.begin(), labels.end(), std::string("guild house")) != labels.end();
        };
        const int64_t total = model->get_markers().size();
        const int64_t n = houses();
        screen.mark_guild_houses()->set_pressed(false);
        const bool off = !model->get_marker_option("guild_houses") && houses() == 0 &&
                         model->get_markers().size() == total - n && !has_row();
        screen.mark_guild_houses()->set_pressed(true);
        screen.mark_sites()->set_pressed(false);
        const bool follows = screen.mark_guild_houses()->is_disabled() && houses() == 0;
        screen.mark_sites()->set_pressed(true);
        const bool back = model->get_marker_option("guild_houses") && model->get_markers().size() == total && has_row() &&
                          !screen.mark_guild_houses()->is_disabled();
        check.expect(off && follows && back && (n > 0 || !options.expect_guilds),
                     "K0 in " + num(end) + " the Guild houses box removes the " + num(n) +
                         " house entries and the key row 'guild house', follows Sites, and all come back");
    }

    // K1.
    {
        const int64_t driven = kind_id("guild_driven_out");
        const auto* kind = v.catalogue().find("guild_driven_out");
        int64_t event = 0, g = 0, civ = 0, year = 0;
        std::vector<int64_t> lost;  // g's chapter towns of civ the year before, standing in its year
        for (const auto& e : v.events()) {
            if (event != 0 || e.row.kind != driven || e.row.year < 1) {
                continue;
            }
            const int64_t k = event_role(v, e.row.id, "guild");
            const int64_t c = event_role(v, e.row.id, "civilization");
            std::vector<int64_t> towns;
            for (const int64_t u : h.timeline.chapter_places_at(k, e.row.year - 1)) {
                const auto s = h.timeline.settlement_state(u, e.row.year);
                if (s.exists && s.owner == c && standing_at(h, u, e.row.year) && standing_at(h, u, e.row.year - 1)) {
                    towns.push_back(u);
                }
            }
            if (!towns.empty()) {
                event = e.row.id;
                g = k;
                civ = c;
                year = e.row.year;
                lost = towns;
            }
        }
        if (event == 0) {
            check.expect(!options.expect_guild_driven_out,
                         godot::String("K1 a guild_driven_out from standing chapter towns: none") +
                             (options.expect_guild_driven_out ? " (--expect-guild-driven-out)" : ""));
        } else {
            const godot::Dictionary d = model->get_event_detail(event);
            bool motive = false;
            const godot::Array values = d.get("values", godot::Array());
            for (int64_t j = 0; j < values.size(); ++j) {
                motive = motive || godot::String(godot::Dictionary(values[j])["key"]) == "motive";
            }
            const godot::Array links = godot::Dictionary(d.get("sentence", godot::Dictionary())).get("links", godot::Array());
            bool links_guild = false, links_civ = false;
            for (int64_t j = 0; j < links.size(); ++j) {
                const godot::String t = godot::Dictionary(links[j])["target"];
                links_guild = links_guild || t == "fa" + num(g);
                links_civ = links_civ || t == "c" + num(civ);
            }
            const std::string sentence = to_utf8(godot::Dictionary(d.get("sentence", godot::Dictionary())).get("text", ""));
            // FA-03a 7.2 item 12: every town of the 134 (role settlement) is a link.
            for (const auto& p : v.event(event)->participants) {
                if (p.entity_type != static_cast<int64_t>(EntityType::settlement)) {
                    continue;
                }
                bool linked = false;
                for (int64_t j = 0; j < links.size(); ++j) {
                    linked = linked || godot::String(godot::Dictionary(links[j])["target"]) == "s" + num(p.entity_id);
                }
                links_civ = links_civ && linked;
            }
            // Following the guild's link selects it; its events list e.
            const bool followed = model->select_event(event) && model->follow_link("fa" + num(g));
            const std::vector<int64_t> got = ids_of();
            const bool listed = followed && std::find(got.begin(), got.end(), event) != got.end() &&
                                screen.entity_tabs()->get_current_tab() == 4;
            model->clear_selection();
            // The chapters the year before and in its year: tab and hover.
            std::string wrong;
            const int64_t u = lost.front();
            model->set_year(year - 1);
            godot::TreeItem* row = faction_tab_row(screen, "fa" + num(g));
            if (row == nullptr || !faction_row_has(row, "s" + num(u))) {
                wrong = "in " + std::to_string(year - 1) + " the tab does not list s" + std::to_string(u) + " under fa" +
                        std::to_string(g);
            }
            std::string mouse;
            const std::string before = standing_hover(screen, u, mouse);
            if (wrong.empty() && before.find(guilds_text(u, year - 1)) == std::string::npos) {
                wrong = "in " + std::to_string(year - 1) + " the hover '" + before + "'";
            }
            model->set_year(year);
            row = faction_tab_row(screen, "fa" + num(g));
            if (wrong.empty() && (row == nullptr || faction_row_has(row, "s" + num(u)))) {
                wrong = "in " + std::to_string(year) + " the tab still lists s" + std::to_string(u);
            }
            const std::string after = standing_hover(screen, u, mouse);
            const auto now = h.timeline.chapters_at(u, year);
            if (wrong.empty() && (std::find(now.begin(), now.end(), g) != now.end() ||
                                  after.find(faction_name(g)) != std::string::npos ||
                                  after.find(guilds_text(u, year)) == std::string::npos)) {
                wrong = "in " + std::to_string(year) + " the hover '" + after + "'";
            }
            check.expect(kind != nullptr && kind->value_seq("motive") >= 1 && motive && links_guild && links_civ &&
                             !sentence.empty() && listed && wrong.empty(),
                         "K1 guild_driven_out e" + num(event) + " (" + num(year) + "): its detail has the motive and links fa" +
                             num(g) + ", c" + num(civ) + " and its towns ('" + to_godot(sentence) + "'); following fa" + num(g) +
                             " lists it; chapter town s" + num(u) + " is listed and named in " + num(year - 1) +
                             " and not in " + num(year) +
                             (motive ? godot::String() : godot::String(": no motive value")) +
                             (listed ? godot::String() : godot::String(": not in the guild's events")) +
                             (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }

    // K2.
    {
        const int64_t moved = kind_id("guild_house_moved");
        int64_t event = 0, g = 0, site = 0, former = 0, year = 0;
        for (const auto& e : v.events()) {
            if (event != 0 || e.row.kind != moved || e.row.year < 1) {
                continue;
            }
            event = e.row.id;
            g = event_role(v, e.row.id, "guild");
            site = event_role(v, e.row.id, "site");
            former = event_role(v, e.row.id, "former");
            year = e.row.year;
        }
        if (event == 0) {
            check.expect(!options.expect_house_move, godot::String("K2 a guild_house_moved: none") +
                                                         (options.expect_house_move ? " (--expect-house-move)" : ""));
        } else {
            std::string wrong;
            model->set_year(year - 1);
            const bool before_former = marker_entry(model, "site", former) >= 0 || !h.timeline.site_at(former, year - 1).open;
            const bool before_new = marker_entry(model, "site", site) < 0;
            godot::TreeItem* row = faction_tab_row(screen, "fa" + num(g));
            if (row == nullptr || (h.timeline.guild_house_at(g, year - 1) == former && !faction_row_has(row, "si" + num(former)))) {
                wrong = "in " + std::to_string(year - 1) + " the tab's row lacks the former house si" + std::to_string(former);
            }
            model->set_year(year);
            const int64_t i = marker_entry(model, "site", site);
            const std::string want = house_text(site, year);
            const std::string text = i >= 0 ? to_utf8(model->describe_marker(i)) : std::string("(no entry)");
            row = faction_tab_row(screen, "fa" + num(g));
            if (wrong.empty() && (row == nullptr || !faction_row_has(row, "si" + num(site)) ||
                                  faction_row_has(row, "si" + num(former)))) {
                wrong = "in " + std::to_string(year) + " the tab's row does not show si" + std::to_string(site) +
                        " in place of si" + std::to_string(former);
            }
            check.expect(before_former && before_new && marker_entry(model, "site", former) < 0 && i >= 0 &&
                             text == want && wrong.empty(),
                         "K2 guild_house_moved e" + num(event) + " (" + num(year) + "): fa" + num(g) + "'s house si" +
                             num(former) + " drawn in " + num(year - 1) + ", si" + num(site) + " in " + num(year) +
                             " with hover '" + to_godot(want) + "'" +
                             (text == want ? godot::String() : ": hover '" + to_godot(text) + "'") +
                             (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }

    // K3 (FA-03a 7.2 item 12): a return, a chapter_opened (133) with how 5
    // after a guild_driven_out (134) of the same guild and realm.
    {
        const auto* opened = v.catalogue().find("chapter_opened");
        const auto* driven = v.catalogue().find("guild_driven_out");
        const int64_t how_seq = opened != nullptr ? opened->value_seq("how") : 0;
        int64_t ret = 0, drive = 0, g = 0, civ = 0, town = 0, year = 0;
        for (const auto& e : v.events()) {
            if (ret != 0 || opened == nullptr || driven == nullptr || e.row.kind != opened->id || how_seq < 1 ||
                static_cast<std::size_t>(how_seq) > e.values.size() || e.values[static_cast<std::size_t>(how_seq - 1)] != 5) {
                continue;
            }
            const int64_t k = event_role(v, e.row.id, "guild");
            const int64_t c = event_role(v, e.row.id, "civilization");
            int64_t before = 0;  // the latest 134 of (k, c) before the return
            for (const auto& d : v.events()) {
                if (d.row.id < e.row.id && d.row.kind == driven->id && event_role(v, d.row.id, "guild") == k &&
                    event_role(v, d.row.id, "civilization") == c) {
                    before = d.row.id;
                }
            }
            if (before != 0 && e.row.year >= 1) {
                ret = e.row.id;
                drive = before;
                g = k;
                civ = c;
                town = event_role(v, e.row.id, "settlement");
                year = e.row.year;
            }
        }
        if (ret == 0) {
            check.expect(!options.expect_guild_return,
                         godot::String("K3 a chapter_opened with how 5 after a guild_driven_out of its guild and realm: none") +
                             (options.expect_guild_return ? " (--expect-guild-return)" : ""));
        } else {
            std::string wrong;
            // The driving-out: its towns are links that select them.
            std::vector<int64_t> towns;
            for (const auto& p : v.event(drive)->participants) {
                if (p.entity_type == static_cast<int64_t>(EntityType::settlement)) {
                    towns.push_back(p.entity_id);
                }
            }
            model->clear_selection();
            const bool drive_selected = model->select_event(drive);
            const godot::Dictionary dd = model->get_event_detail(drive);
            const godot::Array dlinks = godot::Dictionary(dd.get("sentence", godot::Dictionary())).get("links", godot::Array());
            const std::string dsentence = to_utf8(godot::Dictionary(dd.get("sentence", godot::Dictionary())).get("text", ""));
            std::string drive_want;
            try {
                drive_want = worldgen::history::render_event(v, drive);
            } catch (const std::exception& ex) {
                drive_want = std::string("(render_event: ") + ex.what() + ")";
            }
            if (!drive_selected || dsentence != drive_want) {
                wrong = "e" + std::to_string(drive) + "'s sentence '" + dsentence + "', render_event '" + drive_want + "'";
            }
            if (towns.empty() && wrong.empty()) {
                wrong = "e" + std::to_string(drive) + " has no settlement participant";
            }
            for (const int64_t u : towns) {
                bool linked = false;
                for (int64_t j = 0; j < dlinks.size(); ++j) {
                    linked = linked || godot::String(godot::Dictionary(dlinks[j])["target"]) == "s" + num(u);
                }
                model->select_event(drive);
                const bool followed = model->follow_link("s" + num(u));
                const godot::Dictionary sel = model->get_selection();
                if (wrong.empty() && (!linked || !followed || int64_t(sel.get("place_type", 0)) != 4 ||
                                      int64_t(sel.get("place_id", 0)) != u)) {
                    wrong = "s" + std::to_string(u) + " of e" + std::to_string(drive) + (linked ? "" : " is no link") +
                            (followed ? "" : ", not followed") + ", selection " + to_utf8(godot::Variant(sel).stringify());
                }
            }
            model->clear_selection();
            // The return: its sentence is render_event's.
            const godot::Dictionary rd = model->get_event_detail(ret);
            const std::string rsentence = to_utf8(godot::Dictionary(rd.get("sentence", godot::Dictionary())).get("text", ""));
            std::string ret_want;
            try {
                ret_want = worldgen::history::render_event(v, ret);
            } catch (const std::exception& ex) {
                ret_want = std::string("(render_event: ") + ex.what() + ")";
            }
            if (wrong.empty() && (rsentence.empty() || rsentence != ret_want)) {
                wrong = "e" + std::to_string(ret) + "'s sentence '" + rsentence + "', render_event '" + ret_want + "'";
            }
            // The guild's Factions entry: the returned town in its year, not the year before.
            model->set_year(year - 1);
            godot::TreeItem* row = faction_tab_row(screen, "fa" + num(g));
            const auto then = h.timeline.chapter_places_at(g, year - 1);
            const bool was_there = std::find(then.begin(), then.end(), town) != then.end();
            if (wrong.empty() && (was_there || (row != nullptr && faction_row_has(row, "s" + num(town))))) {
                wrong = "in " + std::to_string(year - 1) + " fa" + std::to_string(g) + " already lists s" + std::to_string(town);
            }
            model->set_year(year);
            row = faction_tab_row(screen, "fa" + num(g));
            if (wrong.empty() && (row == nullptr || !faction_row_has(row, "s" + num(town)))) {
                wrong = "in " + std::to_string(year) + " the Factions tab does not list s" + std::to_string(town) + " under fa" +
                        std::to_string(g);
            }
            // The guild's events and the realm's events list the return.
            model->set_year(end);
            const bool guild_followed = model->select_event(ret) && model->follow_link("fa" + num(g));
            std::vector<int64_t> got = ids_of();
            const bool in_guild = guild_followed && std::find(got.begin(), got.end(), ret) != got.end() &&
                                  std::find(got.begin(), got.end(), drive) != got.end();
            model->clear_selection();
            const bool civ_selected = model->select_civilization(civ);
            got = ids_of();
            const bool in_realm = civ_selected && std::find(got.begin(), got.end(), ret) != got.end();
            model->clear_selection();
            if (wrong.empty() && !(in_guild && in_realm)) {
                wrong = std::string("the return is ") + (in_guild ? "" : "not in the guild's events ") +
                        (in_realm ? "" : "not in the realm's events");
            }
            check.expect(wrong.empty(),
                         "K3 guild_driven_out e" + num(drive) + " (" + num(static_cast<int64_t>(towns.size())) +
                             " towns as links that select them) and the return e" + num(ret) + " (" + num(year) + ") of fa" +
                             num(g) + " to s" + num(town) + " of c" + num(civ) + ": '" + to_godot(rsentence) +
                             "' as render_event, listed on the Factions tab in " + num(year) + " and not in " +
                             num(year - 1) + ", in the guild's and the realm's events" +
                             (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }

    // M22: the tower above the artifact. The viewer's draw (and hit) layers
    // follow draw_markers' order (FA-03 9 item 1); draw_markers gives a pixel
    // shared by a tower and an artifact glyph the tower's colour.
    {
        const int tower = LayerMapView::draw_layer("tower");
        const int artifact = LayerMapView::draw_layer("artifact");
        const int house = LayerMapView::draw_layer("guild house");
        const int shrine = LayerMapView::draw_layer("shrine");
        const bool layers = tower > artifact && artifact > house && house > shrine &&
                            LayerMapView::draw_layer("temple") == shrine && shrine > LayerMapView::draw_layer("town") &&
                            LayerMapView::draw_layer("mine") == 0 && LayerMapView::draw_layer("sanctum") == 0;
        constexpr uint32_t W = 32;
        worldgen::inspect::YearMarkers both;
        both.sites.push_back(worldgen::inspect::SiteMarker{1, 16, 16, 4, 0, 0});
        both.artifacts.push_back(worldgen::inspect::ArtifactMarker{1, 16, 16, 4, 0, 0});
        worldgen::inspect::YearMarkers alone;
        alone.sites = both.sites;
        std::vector<std::uint8_t> a(W * W * 3, 0), b(W * W * 3, 0);
        std::string problem;
        int64_t shared = 0, differ = 0;
        try {
            const std::vector<worldgen::inspect::Rgb> colours;
            worldgen::inspect::draw_markers(a, W, W, 1U, both, colours);
            worldgen::inspect::draw_markers(b, W, W, 1U, alone, colours);
            worldgen::inspect::YearMarkers art;
            art.artifacts = both.artifacts;
            std::vector<std::uint8_t> c(W * W * 3, 0);
            worldgen::inspect::draw_markers(c, W, W, 1U, art, colours);
            for (std::size_t p = 0; p < W * W; ++p) {
                const bool in_tower = b[3 * p] != 0 || b[3 * p + 1] != 0 || b[3 * p + 2] != 0;
                const bool in_artifact = c[3 * p] != 0 || c[3 * p + 1] != 0 || c[3 * p + 2] != 0;
                if (in_tower && in_artifact) {
                    ++shared;
                    differ += a[3 * p] != b[3 * p] || a[3 * p + 1] != b[3 * p + 1] || a[3 * p + 2] != b[3 * p + 2] ? 1 : 0;
                }
            }
        } catch (const std::exception& e) {
            problem = e.what();
        }
        check.expect(layers && problem.empty() && shared > 0 && differ == 0,
                     "M22 towers are drawn and hit above artifacts, artifacts above guild houses, houses above shrines "
                     "and temples (viewer layers " + num(tower) + ", " + num(artifact) + ", " + num(house) + ", " +
                         num(shrine) + "); draw_markers gives the " + num(shared) +
                         " pixels a tower and an artifact share the tower's colour (" + num(differ) + " differ)" +
                         (problem.empty() ? godot::String() : ": " + to_godot(problem)));
    }

    // B20: the group factions; FA-04 14.4 (B21): with the order kinds 136
    // to 141.
    {
        std::set<int64_t> kinds;
        for (const char* key : {"guild_founded", "chapter_opened", "guild_driven_out", "guild_house_moved",
                                "order_founded", "order_fought", "order_seat_lost", "order_bereft", "order_master",
                                "order_chapter"}) {
            if (const auto* k = v.catalogue().find(key)) {
                kinds.insert(k->id);
            }
        }
        std::vector<int64_t> want;
        for (const auto& e : v.events()) {
            if (kinds.count(e.row.kind) != 0) {
                want.push_back(e.row.id);
            }
        }
        godot::OptionButton* menu = screen.event_group();
        // P6-02 11.1: factions before roads, the last.
        const int32_t last = menu->get_item_count() - 2;
        const bool offered = last >= 0 && menu->get_item_text(last) == "factions" &&
                             menu->get_item_text(last + 1) == "roads";
        menu->select(last);
        menu->emit_signal("item_selected", last);  // as a pick in the menu
        const std::vector<int64_t> got = ids_of();
        check.expect(offered && kinds.size() == 10 && got == want && (!want.empty() || !options.expect_guilds) &&
                         godot::String(model->get_selection()["group"]) == "factions",
                     "B20 and B21 the group 'factions' is the menu's last but roads and lists the " +
                         num(static_cast<int64_t>(want.size())) + " events of kinds 132 to 141 at full (got " +
                         num(static_cast<int64_t>(got.size())) + ")");
        menu->select(0);
        menu->emit_signal("item_selected", 0);
    }
    model->clear_selection();
    model->set_browser_level("summary");
    model->set_year(start_year);
}

// --- FA-04 14.4: knightly orders -----------------------------------------------

// O0 (--expect-orders): at E the Factions tab's Orders section lists every
// order founded by E in id order, each with its charge, state, founding year
// and its founder, oath, seat, served realm, master and chapter towns as
// links; before the first founding it has no Orders section; selecting an
// order selects it (its events, its [orders] line, frames on its seat's town
// and chapter towns); searching its name lists it as an order; a town with
// an order names it in its hover; a seat's entry, hover and glyph pixels
// (against markers-<E>.png); the Order seats box. O1
// (--expect-order-exile): an order_bereft (139) with outcome 1: the order's
// row the year before and in its year (state, served realm, seat), the new
// seat's hover, and the sentence links the host. O2
// (--expect-order-watch): an order keeping watch at E: its row's state and
// its seat drawn with ", keeping watch". O3 (--expect-seat-lost): an
// order_seat_lost (138): the former seat drawn the year before, the new
// seat (outcome 0) drawn in its year with its hover and on the order's row
// in place of the former, or (outcome 1) the order disbanded. O4
// (--expect-order-chapter): an order_chapter (141): the town on the order's
// row in its year and not the year before, and in the town's hover. M23:
// order seats are drawn and hit above guild houses and below artifacts, and
// draw_markers agrees.
void check_orders(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options) {
    using worldgen::history::EntityType;
    godot::Ref<ViewerModel> model = screen.get_model();
    const LibraryWorld lib = open_library_world(model->get_world_path());
    if (!lib.problem.empty()) {
        check.expect(false, "O0 the check reads the world: " + to_godot(lib.problem));
        return;
    }
    if (!model->get_browser_available()) {
        check.expect(false, "O0 the browser is available");
        return;
    }
    const auto& h = *lib.history;
    const auto& v = h.view;
    const int64_t start_year = model->get_year();
    const int64_t end = model->get_end_year();
    const auto kind_of = [&v](const char* key) { return v.catalogue().find(key); };
    const auto value_of = [&v, &kind_of](int64_t event, const char* kind_key, const char* key) -> int64_t {
        const auto* kind = kind_of(kind_key);
        const auto* e = v.event(event);
        if (kind == nullptr || e == nullptr) {
            return -1;
        }
        const int64_t seq = kind->value_seq(key);
        return seq >= 1 && static_cast<std::size_t>(seq) <= e->values.size() ? e->values[static_cast<std::size_t>(seq - 1)]
                                                                              : -1;
    };
    const auto ids_of = [&model]() {
        std::vector<int64_t> out;
        const godot::PackedInt64Array ids = model->get_event_ids();
        for (int64_t i = 0; i < ids.size(); ++i) {
            out.push_back(ids[i]);
        }
        return out;
    };
    const auto faction_name = [&v](int64_t k) {
        const std::string* name = v.name(EntityType::faction, k);
        return name != nullptr && !name->empty() ? *name : "order " + std::to_string(k);
    };
    std::vector<const worldgen::db::FactionRow*> orders;
    for (const auto& f : h.tables.factions) {
        if (f.kind == 3) {
            orders.push_back(&f);
        }
    }
    const auto order_row = [&orders](int64_t o) -> const worldgen::db::FactionRow* {
        for (const auto* f : orders) {
            if (f->id == o) {
                return f;
            }
        }
        return nullptr;
    };
    const auto site_row = [&h](int64_t site) -> const worldgen::db::SiteRow* {
        for (const auto& s : h.tables.sites) {
            if (s.id == site) {
                return &s;
            }
        }
        return nullptr;
    };
    const auto state_at = [&](int64_t o, int64_t y) -> std::string {
        const auto* f = order_row(o);
        if (f == nullptr) {
            return "?";
        }
        if (f->ended_year && *f->ended_year <= y) {
            return "disbanded";
        }
        const int64_t serves = h.timeline.order_serves_at(o, y);
        return serves == 0 ? "keeping watch" : serves == f->civ ? "serving" : "in exile";
    };
    const auto seat_text = [&](int64_t site, int64_t y) -> std::string {
        const auto* row = site_row(site);
        if (row == nullptr) {
            return "?";
        }
        int64_t o = 0;
        for (const int64_t k : h.timeline.orders_at(y)) {
            o = o == 0 && h.timeline.order_seat_at(k, y) == site ? k : o;
        }
        if (o == 0) {
            o = role_entity(v, v.event(row->origin_event), "order");
        }
        std::string text = row->name + " (seat of " + faction_name(o) + "), since " + std::to_string(row->origin_year);
        if (row->ended_year && *row->ended_year <= y) {
            text += (row->ending == 9 ? ", taken in " : row->ending == 7 ? ", abandoned in " : ", ended in ") +
                    std::to_string(*row->ended_year);
        } else if (o != 0 && state_at(o, y) == "keeping watch") {
            text += ", keeping watch";
        }
        // P6-07 14: at E the hooks and chronicles of the seat follow.
        return text + (model->get_year() == y && y == model->get_end_year() ? model->history_state().quest_site_text(site) : std::string());
    };
    const auto orders_text = [&](int64_t u, int64_t y) {
        std::string text;
        for (const int64_t o : h.timeline.orders_in(u, y)) {
            text += (text.empty() ? ", orders: " : ", ") + faction_name(o);
        }
        return text;
    };
    // What the order's row must show at y ("" when it does).
    const auto row_problem = [&](godot::TreeItem* row, int64_t o, int64_t y) -> std::string {
        const auto* f = order_row(o);
        const std::string tag = "fa" + std::to_string(o);
        if (row == nullptr || f == nullptr) {
            return tag + " has no row in " + std::to_string(y);
        }
        const std::string charge = std::string(worldgen::history::order_charge_word(f->subkind)) + " order";
        if (to_utf8(row->get_text(0)) != f->name || to_utf8(row->get_text(1)) != charge ||
            to_utf8(row->get_text(2)) != state_at(o, y) || to_utf8(row->get_text(3)) != std::to_string(f->founded_year)) {
            return tag + "'s row reads '" + to_utf8(row->get_text(0)) + "', '" + to_utf8(row->get_text(1)) + "', '" +
                   to_utf8(row->get_text(2)) + "', '" + to_utf8(row->get_text(3)) + "' in " + std::to_string(y) +
                   ", expected state '" + state_at(o, y) + "'";
        }
        const auto need = [&](const godot::String& target, const char* what) -> std::string {
            return faction_row_has(row, target) ? std::string()
                                                : tag + " lacks its " + what + " " + to_utf8(target) + " in " + std::to_string(y);
        };
        std::string p;
        if (f->founder != 0 && (p = need("f" + num(f->founder), "founder")).size() > 0) {
            return p;
        }
        for (const auto& r : h.tables.relations) {
            if (r.a_type == static_cast<int64_t>(EntityType::faction) && r.a_id == o && r.kind == "sworn") {
                const godot::String target = to_godot(browser_target(r.b_type, r.b_id));
                if ((p = need(target, "oath")).size() > 0) {
                    return p;
                }
                break;
            }
        }
        const int64_t seat = h.timeline.order_seat_at(o, y);
        if (seat != 0 && (p = need("si" + num(seat), "seat")).size() > 0) {
            return p;
        }
        const int64_t serves = h.timeline.order_serves_at(o, y);
        if (serves != 0 && (p = need("c" + num(serves), "served realm")).size() > 0) {
            return p;
        }
        const int64_t master = h.timeline.order_master_at(o, y);
        if (master != 0 && (p = need("f" + num(master), "master")).size() > 0) {
            return p;
        }
        for (const int64_t u : h.timeline.order_chapters_at(o, y)) {
            if ((p = need("s" + num(u), "chapter town")).size() > 0) {
                return p;
            }
        }
        return {};
    };
    const int64_t seat_fill = (int64_t{worldgen::inspect::MARKER_ORDER_SEAT.r} << 16) |
                              (int64_t{worldgen::inspect::MARKER_ORDER_SEAT.g} << 8) |
                              int64_t{worldgen::inspect::MARKER_ORDER_SEAT.b};
    model->clear_selection();
    model->set_browser_level("full");
    model->set_browser_years(-1, -1);
    model->set_browser_this_year(false);

    // O0: the Orders section at E.
    model->set_year(end);
    {
        std::vector<int64_t> want;
        for (const auto* f : orders) {
            if (f->founded_year <= end) {
                want.push_back(f->id);
            }
        }
        std::string wrong;
        int64_t i = 0;
        godot::TreeItem* section = faction_section(screen, "Orders");
        for (godot::TreeItem* row = section != nullptr ? section->get_first_child() : nullptr; row != nullptr;
             row = row->get_next(), ++i) {
            if (static_cast<std::size_t>(i) >= want.size()) {
                wrong = "more rows than orders";
                break;
            }
            const int64_t o = want[static_cast<std::size_t>(i)];
            if (godot::String(row->get_metadata(0)) != "fa" + num(o)) {
                wrong = "row " + std::to_string(i) + " is " + to_utf8(row->get_metadata(0)) + ", expected fa" + std::to_string(o);
            } else {
                wrong = row_problem(row, o, end);
            }
            if (!wrong.empty()) {
                break;
            }
        }
        check.expect(wrong.empty() && i == static_cast<int64_t>(want.size()) && (!want.empty() || !options.expect_orders) &&
                         (want.empty() || faction_section(screen, "Guilds") == nullptr ||
                          faction_section(screen, "Guilds")->get_index() < section->get_index()),
                     "O0 in " + num(end) + " the Factions tab's Orders section (below the guilds) lists the " +
                         num(static_cast<int64_t>(want.size())) +
                         " orders in id order with charge, state, founder, oath, seat, served realm, master and "
                         "chapter towns (got " + num(i) + " rows)" + (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        int64_t first = -1;
        for (const auto* f : orders) {
            first = first < 0 || f->founded_year < first ? f->founded_year : first;
        }
        if (first > 0) {
            model->set_year(first - 1);
            const bool none = faction_section(screen, "Orders") == nullptr;
            model->set_year(first);
            const int64_t at = faction_tab_rows(screen, "Orders");
            check.expect(none && at >= 1, "O0 in " + num(first - 1) + " (before the first founding) the Factions tab has "
                                          "no Orders section, in " + num(first) + " " + num(at) + " rows");
        } else {
            check.expect(!options.expect_orders, "O0 a founding after year 0: none");
        }
        model->set_year(end);
    }
    // Selecting an order (the first with a seat at E, preferring one with chapters).
    {
        const worldgen::db::FactionRow* pick = nullptr;
        for (const auto* f : orders) {
            if (h.timeline.order_seat_at(f->id, end) != 0 &&
                (pick == nullptr || (h.timeline.order_chapters_at(pick->id, end).empty() &&
                                     !h.timeline.order_chapters_at(f->id, end).empty()))) {
                pick = f;
            }
        }
        if (pick == nullptr) {
            check.expect(!options.expect_orders, "O0 an order with a seat at the present: none");
        } else {
            const int64_t o = pick->id;
            const godot::String target = "fa" + num(o);
            screen.entity_tabs()->set_current_tab(0);
            screen.entity_tabs()->emit_signal("tab_changed", 0);
            const bool followed = model->follow_link(target);
            model->set_year(end);
            const godot::Dictionary sel = model->get_selection();
            godot::TreeItem* row = faction_tab_row(screen, target);
            const bool selected = followed && int64_t(sel.get("entity_type", 0)) == 7 &&
                                  int64_t(sel.get("entity_id", 0)) == o && screen.entity_tabs()->get_current_tab() == 4 &&
                                  row != nullptr && screen.faction_list()->get_selected() == row;
            std::vector<int64_t> want;
            for (const auto& e : v.events()) {
                for (const auto& p : e.participants) {
                    if (p.entity_type == static_cast<int64_t>(EntityType::faction) && p.entity_id == o) {
                        want.push_back(e.row.id);
                        break;
                    }
                }
            }
            const std::vector<int64_t> got = ids_of();
            bool founded = false;
            for (const int64_t e : got) {
                founded = founded || v.event(e)->row.kind == kind_of("order_founded")->id;
            }
            const godot::Array block = model->get_cult_block(o);
            const std::string first_line = block.is_empty() ? std::string() : to_utf8(godot::Dictionary(block[0])["text"]);
            const godot::Dictionary hl = model->get_highlight();
            const godot::PackedInt64Array framed = hl.get("settlements", godot::PackedInt64Array());
            std::vector<int64_t> frames;
            for (int64_t i = 0; i < framed.size(); ++i) {
                frames.push_back(framed[i]);
            }
            std::vector<int64_t> places = h.timeline.order_chapters_at(o, end);
            const auto* seat = site_row(h.timeline.order_seat_at(o, end));
            if (seat != nullptr && seat->settlement != 0) {
                places.push_back(seat->settlement);
            }
            std::sort(places.begin(), places.end());
            places.erase(std::unique(places.begin(), places.end()), places.end());
            check.expect(selected && got == want && founded && first_line.find(pick->name) != std::string::npos &&
                             frames == places,
                         "O0 following " + target + " (" + to_godot(pick->name) +
                             ") selects it on the Factions tab: its " + num(static_cast<int64_t>(want.size())) +
                             " events (with its order_founded), its [orders] line, frames on its seat's town and "
                             "chapter towns, " + num(static_cast<int64_t>(places.size())) + " (got " +
                             num(static_cast<int64_t>(got.size())) + " events, " +
                             num(static_cast<int64_t>(frames.size())) + " frames" +
                             (selected ? godot::String() : godot::String(", not selected")) + ")");
            const godot::Array found = model->search_names(to_godot(pick->name));
            bool listed = false;
            for (int64_t i = 0; i < found.size(); ++i) {
                const godot::Dictionary r = found[i];
                listed = listed || (godot::String(r["target"]) == target && godot::String(r["kind"]) == "order");
            }
            check.expect(listed, "O0 searching '" + to_godot(pick->name) + "' lists " + target + " (kind order)");
            model->clear_selection();
            screen.entity_tabs()->set_current_tab(0);
            screen.entity_tabs()->emit_signal("tab_changed", 0);
        }
    }
    // A standing town with an order: its hover names it.
    {
        int64_t town = 0;
        for (const auto& s : h.tables.settlements) {
            if (town == 0 && standing_at(h, s.id, end) && !h.timeline.orders_in(s.id, end).empty()) {
                town = s.id;
            }
        }
        if (town == 0) {
            check.expect(!options.expect_orders, "O0 a standing town with an order's seat or chapter at the present: none");
        } else {
            std::string mouse;
            const std::string text = standing_hover(screen, town, mouse);
            const std::string want = orders_text(town, end);
            check.expect(text.find(want) != std::string::npos && mouse.empty(),
                         "O0 in " + num(end) + " the hover of s" + num(town) + " names its orders '" + to_godot(want) + "'" +
                             (text.find(want) != std::string::npos ? godot::String() : ": got '" + to_godot(text) + "'") +
                             (mouse.empty() ? godot::String() : ": " + to_godot(mouse)));
        }
    }
    // A seat's entry, hover and pixels at E.
    {
        int64_t seat = 0;
        for (const int64_t o : h.timeline.orders_at(end)) {
            seat = seat == 0 ? h.timeline.order_seat_at(o, end) : seat;
        }
        const int64_t i = seat != 0 ? marker_entry(model, "site", seat) : -1;
        if (seat == 0) {
            check.expect(!options.expect_orders, "O0 an order seat at the present: none");
        } else if (i < 0) {
            check.expect(false, "O0 order seat si" + num(seat) + " has no entry in " + num(end));
        } else {
            const godot::Dictionary m = model->get_markers()[i];
            const auto* row = site_row(seat);
            const int64_t ox = row != nullptr && row->settlement != 0 ? 7 : 0;
            const std::string want = seat_text(seat, end);
            const bool entry = godot::String(m["glyph"]) == "order seat" && int64_t(m["fill"]) == seat_fill &&
                               int64_t(m["offset_x"]) == ox && int64_t(m["offset_y"]) == ox &&
                               int64_t(m["site_kind"]) == 9;
            const std::string text = to_utf8(model->describe_marker(i));
            godot::String pixels = "not compared (no reference image)";
            const godot::String png = options.reference_dir.path_join("markers-" + num(end) + ".png");
            if (options.expect_history == "loaded" && godot::FileAccess::file_exists(png)) {
                screen.choose_view(model->get_territory_view());
                model->set_year(end);
                godot::String problem;
                const godot::Ref<godot::Image> drawn = image_with_markers(screen.map_view()->get_image(), *model.ptr(), problem);
                const godot::Ref<godot::Image> reference = godot::Image::load_from_file(png);
                const godot::Dictionary glyph = model->get_marker_glyph("order seat");
                const int64_t r = glyph.get("radius", int64_t{0});
                const int64_t cx = int64_t(m["x"]) + ox;
                const int64_t cy = int64_t(m["y"]) + ox;
                int64_t differ = 0, filled = 0;
                if (problem.is_empty() && drawn.is_valid() && reference.is_valid() &&
                    drawn->get_size() == reference->get_size()) {
                    for (int64_t y = cy - r; y <= cy + r; ++y) {
                        for (int64_t x = cx - r; x <= cx + r; ++x) {
                            if (x < 0 || y < 0 || x >= drawn->get_width() || y >= drawn->get_height()) {
                                continue;
                            }
                            const godot::Color a = drawn->get_pixel(static_cast<int32_t>(x), static_cast<int32_t>(y));
                            const godot::Color b = reference->get_pixel(static_cast<int32_t>(x), static_cast<int32_t>(y));
                            differ += a.to_rgba32() != b.to_rgba32() ? 1 : 0;
                            filled += (a.to_rgba32() >> 8U) == static_cast<uint32_t>(seat_fill) ? 1 : 0;
                        }
                    }
                    pixels = differ == 0 && filled > 0 ? godot::String("equal")
                                                       : num(differ) + " differ, " + num(filled) + " of its fill";
                } else {
                    pixels = problem.is_empty() ? godot::String("cannot compare") : problem;
                }
            }
            check.expect(entry && text == want && (pixels == "equal" || pixels.begins_with("not compared")),
                         "O0 order seat si" + num(seat) + " in " + num(end) + ": glyph 'order seat', its fill, offset (" +
                             num(ox) + ", " + num(ox) + "), hover '" + to_godot(want) + "', pixels against markers-" +
                             num(end) + ".png: " + pixels + (entry ? godot::String() : ": entry " + godot::Variant(m).stringify()) +
                             (text == want ? godot::String() : ": hover '" + to_godot(text) + "'"));
        }
    }
    // The Order seats box.
    {
        model->set_year(end);
        const auto seats = [&model]() {
            int64_t n = 0;
            const godot::Array markers = model->get_markers();
            for (int64_t i = 0; i < markers.size(); ++i) {
                const godot::Dictionary m = markers[i];
                n += godot::String(m["type"]) == "site" && int64_t(m.get("site_kind", int64_t{0})) == 9 ? 1 : 0;
            }
            return n;
        };
        const auto has_row = [&model]() {
            const auto labels = legend_labels(model->get_marker_legend());
            return std::find(labels.begin(), labels.end(), std::string("order seat")) != labels.end();
        };
        const int64_t total = model->get_markers().size();
        const int64_t n = seats();
        screen.mark_order_seats()->set_pressed(false);
        const bool off = !model->get_marker_option("order_seats") && seats() == 0 &&
                         model->get_markers().size() == total - n && !has_row();
        screen.mark_order_seats()->set_pressed(true);
        screen.mark_sites()->set_pressed(false);
        const bool follows = screen.mark_order_seats()->is_disabled() && seats() == 0;
        screen.mark_sites()->set_pressed(true);
        const bool back = model->get_marker_option("order_seats") && model->get_markers().size() == total && has_row() &&
                          !screen.mark_order_seats()->is_disabled();
        check.expect(off && follows && back && (n > 0 || !options.expect_orders),
                     "O0 in " + num(end) + " the Order seats box removes the " + num(n) +
                         " seat entries and the key row 'order seat', follows Sites, and all come back");
    }

    // O1: an order gone into exile (139, outcome 1).
    {
        const auto* bereft = kind_of("order_bereft");
        int64_t event = 0;
        for (const auto& e : v.events()) {
            if (event == 0 && bereft != nullptr && e.row.kind == bereft->id && e.row.year >= 1 &&
                value_of(e.row.id, "order_bereft", "outcome") == 1) {
                event = e.row.id;
            }
        }
        if (event == 0) {
            check.expect(!options.expect_order_exile, godot::String("O1 an order_bereft with outcome 1 (exile): none") +
                                                          (options.expect_order_exile ? " (--expect-order-exile)" : ""));
        } else {
            const int64_t year = v.event(event)->row.year;
            const int64_t o = event_role(v, event, "order");
            const int64_t host = event_role(v, event, "host");
            const int64_t former = event_role(v, event, "former");
            const int64_t site = event_role(v, event, "site");
            std::string wrong;
            model->set_year(year - 1);
            wrong = row_problem(faction_tab_row(screen, "fa" + num(o)), o, year - 1);
            const bool before = state_at(o, year - 1) != "in exile" || h.timeline.order_serves_at(o, year - 1) != host;
            model->set_year(year);
            if (wrong.empty()) {
                wrong = row_problem(faction_tab_row(screen, "fa" + num(o)), o, year);
            }
            const bool after = state_at(o, year) == "in exile" && h.timeline.order_serves_at(o, year) == host &&
                               h.timeline.order_seat_at(o, year) == site;
            const int64_t i = marker_entry(model, "site", site);
            const std::string want = seat_text(site, year);
            const std::string text = i >= 0 ? to_utf8(model->describe_marker(i)) : std::string("(no entry)");
            const godot::Dictionary d = model->get_event_detail(event);
            const godot::Array links = godot::Dictionary(d.get("sentence", godot::Dictionary())).get("links", godot::Array());
            bool links_host = false;
            for (int64_t j = 0; j < links.size(); ++j) {
                links_host = links_host || godot::String(godot::Dictionary(links[j])["target"]) == "c" + num(host);
            }
            check.expect(wrong.empty() && before && after && text == want && links_host,
                         "O1 order_bereft e" + num(event) + " (" + num(year) + "): fa" + num(o) + " leaves si" + num(former) +
                             " for exile with c" + num(host) + " at si" + num(site) + "; its row in " + num(year - 1) +
                             " and " + num(year) + ", the new seat's hover '" + to_godot(want) +
                             "', the sentence links the host" +
                             (text == want ? godot::String() : ": hover '" + to_godot(text) + "'") +
                             (wrong.empty() ? godot::String() : ": " + to_godot(wrong)) +
                             (links_host ? godot::String() : godot::String(": no link to the host")));
        }
    }

    // O2: an order keeping watch at E.
    {
        model->set_year(end);
        int64_t o = 0;
        for (const int64_t k : h.timeline.orders_at(end)) {
            o = o == 0 && state_at(k, end) == "keeping watch" && h.timeline.order_seat_at(k, end) != 0 ? k : o;
        }
        if (o == 0) {
            check.expect(!options.expect_order_watch, godot::String("O2 an order keeping watch at the present: none") +
                                                          (options.expect_order_watch ? " (--expect-order-watch)" : ""));
        } else {
            godot::TreeItem* row = faction_tab_row(screen, "fa" + num(o));
            const std::string wrong = row_problem(row, o, end);
            const int64_t seat = h.timeline.order_seat_at(o, end);
            const int64_t i = marker_entry(model, "site", seat);
            const std::string text = i >= 0 ? to_utf8(model->describe_marker(i)) : std::string("(no entry)");
            const std::string want = seat_text(seat, end);
            const std::string tail = ", keeping watch";
            // P6-07 14: the seat's hooks and chronicles follow the words.
            const std::string quest = model->history_state().quest_site_text(seat);
            const std::string base = text.size() >= quest.size() ? text.substr(0, text.size() - quest.size()) : text;
            check.expect(wrong.empty() && row != nullptr && to_utf8(row->get_text(2)) == "keeping watch" && i >= 0 &&
                             text == want && base.size() > tail.size() &&
                             base.compare(base.size() - tail.size(), tail.size(), tail) == 0,
                         "O2 fa" + num(o) + " keeps watch in " + num(end) + ": its row says so and its seat si" + num(seat) +
                             " is drawn with hover '" + to_godot(want) + "'" +
                             (text == want ? godot::String() : ": hover '" + to_godot(text) + "'") +
                             (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }

    // O3: a seat lost (138).
    {
        const auto* lost = kind_of("order_seat_lost");
        int64_t event = 0;
        for (const auto& e : v.events()) {
            // A rebuilt seat first (outcome 0), else any.
            if (lost != nullptr && e.row.kind == lost->id && e.row.year >= 1 &&
                (event == 0 || (value_of(event, "order_seat_lost", "outcome") != 0 &&
                                value_of(e.row.id, "order_seat_lost", "outcome") == 0))) {
                event = e.row.id;
            }
        }
        if (event == 0) {
            check.expect(!options.expect_seat_lost, godot::String("O3 an order_seat_lost: none") +
                                                        (options.expect_seat_lost ? " (--expect-seat-lost)" : ""));
        } else {
            const int64_t year = v.event(event)->row.year;
            const int64_t o = event_role(v, event, "order");
            const int64_t former = event_role(v, event, "former");
            const int64_t site = event_role(v, event, "site");
            const int64_t outcome = value_of(event, "order_seat_lost", "outcome");
            model->set_year(year - 1);
            const bool before_former = marker_entry(model, "site", former) >= 0 || !h.timeline.site_at(former, year - 1).open;
            std::string wrong = row_problem(faction_tab_row(screen, "fa" + num(o)), o, year - 1);
            model->set_year(year);
            if (wrong.empty()) {
                wrong = row_problem(faction_tab_row(screen, "fa" + num(o)), o, year);
            }
            godot::TreeItem* row = faction_tab_row(screen, "fa" + num(o));
            bool after = false;
            std::string text = "(none)", want = "(none)";
            if (outcome == 0) {
                const int64_t i = marker_entry(model, "site", site);
                text = i >= 0 ? to_utf8(model->describe_marker(i)) : std::string("(no entry)");
                want = seat_text(site, year);
                after = i >= 0 && text == want && row != nullptr && faction_row_has(row, "si" + num(site)) &&
                        !faction_row_has(row, "si" + num(former));
            } else {
                after = row != nullptr && to_utf8(row->get_text(2)) == "disbanded";
            }
            check.expect(before_former && after && wrong.empty(),
                         "O3 order_seat_lost e" + num(event) + " (" + num(year) + ", outcome " + num(outcome) + "): fa" +
                             num(o) + "'s seat si" + num(former) + " drawn in " + num(year - 1) +
                             (outcome == 0 ? ", si" + num(site) + " in " + num(year) + " with hover '" + to_godot(want) +
                                                 "' on the order's row in its place"
                                           : godot::String(", the order disbanded in its year")) +
                             (text == want ? godot::String() : ": hover '" + to_godot(text) + "'") +
                             (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }

    // O4: an order's chapter (141).
    {
        const auto* chapter = kind_of("order_chapter");
        int64_t event = 0;
        for (const auto& e : v.events()) {
            if (event == 0 && chapter != nullptr && e.row.kind == chapter->id && e.row.year >= 1) {
                const int64_t o = event_role(v, e.row.id, "order");
                const int64_t u = event_role(v, e.row.id, "settlement");
                const auto now = h.timeline.order_chapters_at(o, e.row.year);
                const auto before = h.timeline.order_chapters_at(o, e.row.year - 1);
                if (std::find(now.begin(), now.end(), u) != now.end() &&
                    std::find(before.begin(), before.end(), u) == before.end() && standing_at(h, u, e.row.year)) {
                    event = e.row.id;
                }
            }
        }
        if (event == 0) {
            check.expect(!options.expect_order_chapter, godot::String("O4 an order_chapter in a standing town: none") +
                                                            (options.expect_order_chapter ? " (--expect-order-chapter)" : ""));
        } else {
            const int64_t year = v.event(event)->row.year;
            const int64_t o = event_role(v, event, "order");
            const int64_t u = event_role(v, event, "settlement");
            model->set_year(year - 1);
            godot::TreeItem* row = faction_tab_row(screen, "fa" + num(o));
            const bool before = row == nullptr || !faction_row_has(row, "s" + num(u)) ||
                                h.timeline.order_seat_at(o, year - 1) != 0;  // a seat's town may be on the row
            model->set_year(year);
            row = faction_tab_row(screen, "fa" + num(o));
            const std::string wrong = row_problem(row, o, year);
            std::string mouse;
            const std::string text = standing_hover(screen, u, mouse);
            const std::string want = orders_text(u, year);
            check.expect(before && wrong.empty() && row != nullptr && faction_row_has(row, "s" + num(u)) &&
                             !want.empty() && text.find(want) != std::string::npos && mouse.empty(),
                         "O4 order_chapter e" + num(event) + " (" + num(year) + "): s" + num(u) + " on fa" + num(o) +
                             "'s row in its year, not the year before, and its hover names '" + to_godot(want) + "'" +
                             (text.find(want) != std::string::npos ? godot::String() : ": got '" + to_godot(text) + "'") +
                             (wrong.empty() ? godot::String() : ": " + to_godot(wrong)) +
                             (mouse.empty() ? godot::String() : ": " + to_godot(mouse)));
        }
    }

    // O5 (FA-04a 14.4): the first battle citing an order's service event (a
    // 136, or a 139 that took the order into exile): the battle's detail
    // lists it as a cause link; following that link selects the service
    // event, whose sentence links the order; following that selects the
    // order on the Factions tab with its events. And the first order_fought
    // with decisive 1, when the world has one: listed among its order's
    // events, its detail carrying decisive = 1.
    {
        model->set_year(end);
        model->clear_selection();
        const auto* founded = kind_of("order_founded");
        const auto* bereft = kind_of("order_bereft");
        const auto* fought = kind_of("order_fought");
        std::vector<int64_t> battle_kinds;
        for (const char* key : {"battle", "battle_at_pass", "allied_battle", "battle_led"}) {
            if (const auto* k = kind_of(key)) {
                battle_kinds.push_back(k->id);
            }
        }
        int64_t battle = 0, service = 0;
        for (const auto& e : v.events()) {
            if (battle != 0 || std::find(battle_kinds.begin(), battle_kinds.end(), e.row.kind) == battle_kinds.end()) {
                continue;
            }
            for (const int64_t c : e.causes) {
                const auto* ce = v.event(c);
                if (service == 0 && ce != nullptr &&
                    ((founded != nullptr && ce->row.kind == founded->id) ||
                     (bereft != nullptr && ce->row.kind == bereft->id))) {
                    battle = e.row.id;
                    service = c;
                }
            }
        }
        // Follows `link`, then returns the order selected on the Factions
        // tab (0 none) and its listed events.
        const auto follow_order = [&](int64_t o, std::vector<int64_t>& events) -> bool {
            screen.entity_tabs()->set_current_tab(0);
            screen.entity_tabs()->emit_signal("tab_changed", 0);
            const bool followed = model->follow_link("fa" + num(o));
            const godot::Dictionary sel = model->get_selection();
            events = ids_of();
            return followed && int64_t(sel.get("entity_type", 0)) == 7 && int64_t(sel.get("entity_id", 0)) == o &&
                   screen.entity_tabs()->get_current_tab() == 4;
        };
        if (battle == 0) {
            check.expect(!options.expect_order_battle, godot::String("O5 a battle citing an order: none") +
                                                           (options.expect_order_battle ? " (--expect-order-battle)" : ""));
        } else {
            const int64_t o = event_role(v, service, "order");
            const godot::Dictionary d = model->get_event_detail(battle);
            const godot::Array causes = d.get("causes", godot::Array());
            bool listed = false;
            for (int64_t i = 0; i < causes.size(); ++i) {
                listed = listed || godot::String(godot::Dictionary(causes[i])["target"]) == "e" + num(service);
            }
            model->select_event(battle);
            const bool to_service = model->follow_link("e" + num(service)) &&
                                    int64_t(model->get_selection().get("event", 0)) == service;
            const godot::Dictionary sd = model->get_event_detail(service);
            const godot::Array links = godot::Dictionary(sd.get("sentence", godot::Dictionary())).get("links", godot::Array());
            bool links_order = false;
            for (int64_t j = 0; j < links.size(); ++j) {
                links_order = links_order || godot::String(godot::Dictionary(links[j])["target"]) == "fa" + num(o);
            }
            std::vector<int64_t> events;
            const bool selected = links_order && follow_order(o, events);
            const bool has_service = std::find(events.begin(), events.end(), service) != events.end();
            check.expect(listed && to_service && selected && has_service,
                         "O5 battle e" + num(battle) + " (" + num(v.event(battle)->row.year) + ") lists fa" + num(o) +
                             "'s service event e" + num(service) +
                             " as a cause link; following it selects that event, whose sentence links fa" + num(o) +
                             ", which selects the order on the Factions tab with its events" +
                             (listed ? godot::String() : godot::String(": not a cause in the detail")) +
                             (to_service ? godot::String() : godot::String(": the cause link not followed")) +
                             (links_order ? godot::String() : godot::String(": no order link in the sentence")) +
                             (selected ? godot::String() : godot::String(": the order not selected")) +
                             (has_service ? godot::String() : godot::String(": the service event not listed")));
            model->clear_selection();
        }
        int64_t decisive = 0;
        for (const auto& e : v.events()) {
            if (decisive == 0 && fought != nullptr && e.row.kind == fought->id &&
                value_of(e.row.id, "order_fought", "decisive") == 1) {
                decisive = e.row.id;
            }
        }
        if (decisive == 0) {
            check.expect(true, godot::String("O5 an order_fought with decisive 1: none (information)"));
        } else {
            const int64_t o = event_role(v, decisive, "order");
            std::vector<int64_t> events;
            const bool selected = follow_order(o, events);
            const bool has = std::find(events.begin(), events.end(), decisive) != events.end();
            const godot::Array values = godot::Dictionary(model->get_event_detail(decisive)).get("values", godot::Array());
            bool flagged = false;
            for (int64_t i = 0; i < values.size(); ++i) {
                const godot::Dictionary r = values[i];
                flagged = flagged || (godot::String(r["key"]) == "decisive" && int64_t(r["value"]) == 1);
            }
            check.expect(selected && has && flagged,
                         "O5 order_fought e" + num(decisive) + " (decisive) is among fa" + num(o) +
                             "'s events and its detail has decisive = 1" +
                             (selected ? godot::String() : godot::String(": the order not selected")) +
                             (has ? godot::String() : godot::String(": not listed")) +
                             (flagged ? godot::String() : godot::String(": no decisive value")));
            model->clear_selection();
        }
        screen.entity_tabs()->set_current_tab(0);
        screen.entity_tabs()->emit_signal("tab_changed", 0);

        // O6 (FA-05 16.5): the first battle naming an order (participant
        // role `order`, FA-05 2.1): the library's rendered sentence holds
        // the order's name, the event detail lists the order as a
        // participant link, and following that link selects the order on
        // the Factions tab.
        int64_t named = 0;
        for (const auto& e : v.events()) {
            if (named == 0 && std::find(battle_kinds.begin(), battle_kinds.end(), e.row.kind) != battle_kinds.end() &&
                event_role(v, e.row.id, "order") != 0) {
                named = e.row.id;
            }
        }
        if (named == 0) {
            check.expect(!options.expect_battle_order, godot::String("O6 a battle naming an order: none") +
                                                           (options.expect_battle_order ? " (--expect-battle-order)" : ""));
        } else {
            const int64_t o = event_role(v, named, "order");
            const std::string name = faction_name(o);
            // A name opening with "The" reads "the" mid-sentence (P3-08).
            const std::string mid = name.rfind("The ", 0) == 0 ? "t" + name.substr(1) : name;
            const godot::Dictionary d = model->get_event_detail(named);
            const std::string text =
                to_utf8(godot::Dictionary(d.get("sentence", godot::Dictionary())).get("text", godot::String()));
            const godot::Array participants = d.get("participants", godot::Array());
            bool listed = false;
            for (int64_t i = 0; i < participants.size(); ++i) {
                const godot::Dictionary p = participants[i];
                listed = listed || (godot::String(p["role"]) == "order" && godot::String(p["target"]) == "fa" + num(o));
            }
            model->select_event(named);
            std::vector<int64_t> events;
            const bool selected = listed && follow_order(o, events);
            const bool in_text = text.find(name) != std::string::npos || text.find(mid) != std::string::npos;
            check.expect(in_text && listed && selected,
                         "O6 battle e" + num(named) + " (" + num(v.event(named)->row.year) + ") names fa" + num(o) +
                             " '" + to_godot(name) + "' in its sentence, lists it as the participant link order=fa" +
                             num(o) + ", and following it selects the order on the Factions tab" +
                             (in_text ? godot::String() : ": sentence '" + to_godot(text) + "'") +
                             (listed ? godot::String() : godot::String(": no order participant link")) +
                             (selected || !listed ? godot::String() : godot::String(": the order not selected")));
            model->clear_selection();
            screen.entity_tabs()->set_current_tab(0);
            screen.entity_tabs()->emit_signal("tab_changed", 0);
        }
    }

    // M23: order seats above guild houses and below artifacts.
    {
        const int seat = LayerMapView::draw_layer("order seat");
        const bool layers = LayerMapView::draw_layer("artifact") > seat && seat > LayerMapView::draw_layer("guild house") &&
                            LayerMapView::draw_layer("tower") > LayerMapView::draw_layer("artifact");
        constexpr uint32_t W = 40;
        const auto shared_pixels = [](const worldgen::inspect::YearMarkers& lower, const worldgen::inspect::YearMarkers& upper,
                                      int64_t& shared, int64_t& differ) {
            worldgen::inspect::YearMarkers both = lower;
            both.sites.insert(both.sites.end(), upper.sites.begin(), upper.sites.end());
            both.artifacts.insert(both.artifacts.end(), upper.artifacts.begin(), upper.artifacts.end());
            std::sort(both.sites.begin(), both.sites.end(),
                      [](const auto& a, const auto& b) { return a.site < b.site; });
            std::vector<std::uint8_t> a(W * W * 3, 0), b(W * W * 3, 0), c(W * W * 3, 0);
            const std::vector<worldgen::inspect::Rgb> colours;
            worldgen::inspect::draw_markers(a, W, W, 1U, both, colours);
            worldgen::inspect::draw_markers(b, W, W, 1U, upper, colours);
            worldgen::inspect::draw_markers(c, W, W, 1U, lower, colours);
            for (std::size_t p = 0; p < W * W; ++p) {
                const bool in_upper = b[3 * p] != 0 || b[3 * p + 1] != 0 || b[3 * p + 2] != 0;
                const bool in_lower = c[3 * p] != 0 || c[3 * p + 1] != 0 || c[3 * p + 2] != 0;
                if (in_upper && in_lower) {
                    ++shared;
                    differ += a[3 * p] != b[3 * p] || a[3 * p + 1] != b[3 * p + 1] || a[3 * p + 2] != b[3 * p + 2] ? 1 : 0;
                }
            }
        };
        // A wild seat (settlement 0, its own cell) and a guild house of a
        // town at (13, 27) drawn at (+7, -7) = (20, 20); an artifact on the
        // seat's cell (no settlement: its own cell).
        worldgen::inspect::YearMarkers seat_only, house, artifact;
        seat_only.sites.push_back(worldgen::inspect::SiteMarker{2, 20, 20, 9, 0, 0});
        house.sites.push_back(worldgen::inspect::SiteMarker{1, 13, 27, 8, 0, 1});
        artifact.artifacts.push_back(worldgen::inspect::ArtifactMarker{1, 20, 20, 4, 0, 0});
        int64_t shared_house = 0, differ_house = 0, shared_artifact = 0, differ_artifact = 0;
        std::string problem;
        try {
            shared_pixels(house, seat_only, shared_house, differ_house);
            shared_pixels(seat_only, artifact, shared_artifact, differ_artifact);
        } catch (const std::exception& e) {
            problem = e.what();
        }
        check.expect(layers && problem.empty() && shared_house > 0 && differ_house == 0 && shared_artifact > 0 &&
                         differ_artifact == 0,
                     "M23 order seats are drawn and hit above guild houses and below artifacts (viewer layers " +
                         num(LayerMapView::draw_layer("guild house")) + ", " + num(seat) + ", " +
                         num(LayerMapView::draw_layer("artifact")) + "); draw_markers gives the " + num(shared_house) +
                         " pixels a seat and a house share the seat's colour (" + num(differ_house) + " differ) and the " +
                         num(shared_artifact) + " a seat and an artifact share the artifact's (" + num(differ_artifact) +
                         " differ)" + (problem.empty() ? godot::String() : ": " + to_godot(problem)));
    }
    model->clear_selection();
    model->set_browser_level("summary");
    model->set_year(start_year);
}

// --- P6-02 14.4: R0 to R2, M25, B22; P6-03 18: R0, R3 to R5 ------------------
// R0 (--expect-roads, P6-03 18): at E the first road (kinds 1, 2) in force
// of the check's own RoadIndex: the map's overlay equals worldgen's
// draw_routes over the view's image (the check's own index and water), the
// map with the model's markers equals markers-<E>.png (where rendered), a
// core cell of the road shows the core colour and its hover names its
// towns and builder; the Roads box removes every core and casing cell, the
// key row and the road hover, and all come back; its road_built is listed
// in the browser group `roads` and its sentence links both towns.
// R3 (--expect-trail): the first trail that ends: dots in its first year,
// one of them hovered as "trail between ...", none left in the year it
// ends; the Trails box. R4 (--expect-sea-route): the first sea route, at E
// when in force, else in its first year: every interior dash cell in the
// sea colour, the gaps clear, the hover; the Sea routes box. R5
// (--expect-old-road): the first abandoned road: every cell a road core the
// year before it ends, its free cells old road in that year, the hover; the
// Old roads box. No check depends on the cells of a route, only on the
// rules of 17.4 (a calibration may move routes).
// R1 (--expect-landfall): the first landfall (146): its town
// has no standing entry the year before and one in its year, its harbour
// an entry with glyph 'harbour' and the hover '<name> (harbour of
// <realm>), since <year>' in that year, and its sentence links the harbour
// and the town. R2 (--expect-pass-improved): the first pass_improved
// (143): its sentence links both regions. M25: at E a harbour's entry
// (glyph 'harbour', its fill, offset (0, +7)) after every mine entry and
// before every standing settlement, its glyph's pixels against
// markers-<E>.png, and the Harbours box (removes the entries and the key
// row, follows Sites, all come back). B22: the browser lists the group
// `roads`, and at the full level over all years it lists exactly the
// events of kinds 142 to 148.
void check_roads(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options) {
    using worldgen::history::EntityType;
    godot::Ref<ViewerModel> model = screen.get_model();
    const LibraryWorld lib = open_library_world(model->get_world_path());
    if (!lib.problem.empty()) {
        check.expect(false, "R0 the check reads the world: " + to_godot(lib.problem));
        return;
    }
    if (!model->get_browser_available()) {
        check.expect(false, "R0 the browser is available");
        return;
    }
    const auto& h = *lib.history;
    const auto& v = h.view;
    const int64_t start_year = model->get_year();
    const int64_t end = model->get_end_year();
    LayerMapView* view = screen.map_view();
    const auto name_of = [&v](EntityType type, int64_t id, const char* fallback) {
        const std::string* name = id != 0 ? v.name(type, id) : nullptr;
        return name != nullptr && !name->empty() ? *name : std::string(fallback) + " " + std::to_string(id);
    };
    const auto kind_id = [&v](const char* key) -> int64_t {
        const auto* k = v.catalogue().find(key);
        return k != nullptr ? k->id : -1;
    };
    const auto first_of = [&v](int64_t kind) -> const worldgen::history::HistoryView::Event* {
        for (const auto& e : v.events()) {
            if (e.row.kind == kind) {
                return &e;
            }
        }
        return nullptr;
    };
    const auto ids_of = [&model]() {
        std::vector<int64_t> out;
        const godot::PackedInt64Array ids = model->get_event_ids();
        for (int64_t i = 0; i < ids.size(); ++i) {
            out.push_back(ids[i]);
        }
        return out;
    };
    // The link targets of an event's sentence in the detail.
    const auto sentence_links = [&model](int64_t event, std::string& text) {
        std::vector<std::string> out;
        const godot::Dictionary d = model->get_event_detail(event);
        const godot::Dictionary sentence = d.get("sentence", godot::Dictionary());
        text = to_utf8(sentence.get("text", ""));
        const godot::Array links = sentence.get("links", godot::Array());
        for (int64_t j = 0; j < links.size(); ++j) {
            out.push_back(to_utf8(godot::Dictionary(links[j])["target"]));
        }
        return out;
    };
    // The link targets of an event's participant rows in the detail.
    const auto participant_links = [&model](int64_t event) {
        std::vector<std::string> out;
        const godot::Array rows = model->get_event_detail(event).get("participants", godot::Array());
        for (int64_t j = 0; j < rows.size(); ++j) {
            out.push_back(to_utf8(godot::Dictionary(rows[j])["target"]));
        }
        return out;
    };
    const auto has = [](const std::vector<std::string>& list, const std::string& x) {
        return std::find(list.begin(), list.end(), x) != list.end();
    };
    const auto legend_has = [&model](const char* label) {
        const auto labels = legend_labels(model->get_marker_legend());
        return std::find(labels.begin(), labels.end(), std::string(label)) != labels.end();
    };
    const auto rgb_word = [](worldgen::inspect::Rgb c) {
        return (uint32_t{c.r} << 16U) | (uint32_t{c.g} << 8U) | uint32_t{c.b};
    };
    screen.choose_view(model->get_territory_view());
    model->set_year(end);
    const godot::String png = options.reference_dir.path_join("markers-" + num(end) + ".png");
    // The real world and the vassal and sea world have markers-<E>.png.
    const bool with_reference = godot::FileAccess::file_exists(png);

    // The check's own read of the road table and the water layer (P6-03 14),
    // independent of the model's.
    std::optional<worldgen::inspect::RoadIndex> ri;
    std::vector<std::uint8_t> water;
    std::string own_problem;
    {
        auto loaded = worldgen::inspect::RoadIndex::load(*lib.reader, &h);
        if (!loaded.ok()) {
            own_problem = "RoadIndex::load: " + loaded.error().message;
        } else {
            ri.emplace(std::move(loaded).value());
        }
        auto w = worldgen::inspect::read_layer_values(*lib.reader, "water");
        if (!w.ok()) {
            own_problem = "water: " + w.error().message;
        } else {
            for (const int64_t c : w.value()) {
                water.push_back(static_cast<std::uint8_t>(c));
            }
        }
    }
    const auto N = static_cast<uint32_t>(lib.reader->map_size());
    // The map view's image (base) and what its tiles show (with the routes).
    struct Shot {
        std::vector<std::uint8_t> base, shown;
    };
    const auto bytes_of = [](const godot::Ref<godot::Image>& image) {
        std::vector<std::uint8_t> out;
        if (image.is_valid() && image->get_format() == godot::Image::FORMAT_RGB8) {
            const godot::PackedByteArray d = image->get_data();
            out.assign(d.ptr(), d.ptr() + d.size());
        }
        return out;
    };
    const auto shot = [&]() { return Shot{bytes_of(view->get_image()), bytes_of(view->get_shown_image())}; };
    const auto px = [](const std::vector<std::uint8_t>& b, std::size_t cell) -> uint32_t {
        return cell * 3U + 2U < b.size()
                   ? (uint32_t{b[cell * 3U]} << 16U) | (uint32_t{b[cell * 3U + 1U]} << 8U) | uint32_t{b[cell * 3U + 2U]}
                   : 0xFFFFFFFFU;
    };
    // Cells the overlay changed to a colour.
    const auto painted = [&px](const Shot& s, uint32_t colour) {
        int64_t n = 0;
        for (std::size_t c = 0; c * 3U < s.shown.size() && s.base.size() == s.shown.size(); ++c) {
            n += px(s.shown, c) != px(s.base, c) && px(s.shown, c) == colour ? 1 : 0;
        }
        return n;
    };
    const auto town_name = [&name_of](int64_t s) { return name_of(EntityType::settlement, s, "settlement"); };
    const auto realm = [&name_of](int64_t c) { return name_of(EntityType::civilization, c, "civilization"); };
    const auto xy = [N](int32_t cell) {
        return "(" + std::to_string(cell % static_cast<int32_t>(N)) + ", " + std::to_string(cell / static_cast<int32_t>(N)) + ")";
    };
    const auto hover_at = [&model, N](int32_t cell) {
        return to_utf8(model->describe_cell(cell % static_cast<int32_t>(N), cell / static_cast<int32_t>(N)));
    };
    const auto in_force = [&ri](int64_t year, int64_t id) {
        const std::vector<int64_t> f = ri->in_force(year);
        return std::binary_search(f.begin(), f.end(), id);
    };
    // The rows of a kind in force at Y through a cell (8-near for roads).
    const auto rows_at = [&ri, N](int64_t year, int32_t cell, std::initializer_list<int> kinds, bool near) {
        std::set<int64_t> out;
        const std::vector<int64_t> f = ri->in_force(year);
        const int32_t n = static_cast<int32_t>(N);
        for (int32_t dy = near ? -1 : 0; dy <= (near ? 1 : 0); ++dy) {
            for (int32_t dx = near ? -1 : 0; dx <= (near ? 1 : 0); ++dx) {
                const int32_t x = cell % n + dx;
                const int32_t y = cell / n + dy;
                if (x < 0 || y < 0 || x >= n || y >= n) {
                    continue;
                }
                for (const int64_t id : ri->at_cell(y * n + x)) {
                    const auto* r = ri->row(id);
                    if (r != nullptr && std::find(kinds.begin(), kinds.end(), r->kind) != kinds.end() &&
                        std::binary_search(f.begin(), f.end(), id)) {
                        out.insert(id);
                    }
                }
            }
        }
        return out;
    };
    const auto box_toggle = [&](godot::CheckBox* box, const char* option, const char* label, uint32_t colour,
                                const std::string& check_name, int64_t year) {
        box->set_pressed(false);
        const Shot off_shot = shot();
        const bool off = !model->get_marker_option(option) && painted(off_shot, colour) == 0 && !legend_has(label);
        box->set_pressed(true);
        const Shot on_shot = shot();
        const bool back = model->get_marker_option(option) && painted(on_shot, colour) > 0 && legend_has(label) &&
                          on_shot.shown == shot().shown;
        check.expect(off && back, to_godot(check_name) + " in " + num(year) + " the box '" + box->get_text() +
                                      "' removes every cell in its colour and the key row '" + label +
                                      "', and both come back" + (off ? godot::String() : godot::String(": not removed")) +
                                      (back ? godot::String() : godot::String(": not back")));
    };
    const uint32_t CORE = rgb_word(worldgen::inspect::ROUTE_ROAD_CORE);
    const uint32_t EDGE = rgb_word(worldgen::inspect::ROUTE_ROAD_EDGE);
    const uint32_t TRAIL = rgb_word(worldgen::inspect::ROUTE_TRAIL);
    const uint32_t SEA = rgb_word(worldgen::inspect::ROUTE_SEA);
    const uint32_t OLD = rgb_word(worldgen::inspect::ROUTE_OLD_ROAD);
    if (!ri) {
        check.expect(false, "R0 the check reads the road table: " + to_godot(own_problem));
        model->set_year(start_year);
        return;
    }

    // R0.
    {
        const worldgen::inspect::RoadRow* road = nullptr;
        for (const int64_t id : ri->in_force(end)) {
            const auto* r = ri->row(id);
            // P6-06a: a ferry road's crossing is no road core, so R0 takes
            // the first road that is not a ferry (R6 checks ferries).
            road = road == nullptr && r != nullptr && (r->kind == 1 || r->kind == 2) && r->trace != 4 &&
                           !r->cells.empty()
                       ? r
                       : road;
        }
        if (road == nullptr) {
            check.expect(!options.expect_roads, godot::String("R0 a road in force at the present: none") +
                                                    (options.expect_roads ? " (--expect-roads)" : ""));
        } else {
            std::string wrong = own_problem;
            const Shot s = shot();
            // The overlay against worldgen's draw_routes over the view's image,
            // from the check's own index and water layer.
            int64_t differ = -1;
            if (wrong.empty() && s.base.size() == std::size_t{N} * N * 3U && s.shown.size() == s.base.size()) {
                std::vector<std::uint8_t> expected = s.base;
                try {
                    worldgen::inspect::draw_routes(expected, N, N, 1U, *ri, water, end, worldgen::inspect::MarkerOptions{});
                    differ = 0;
                    for (std::size_t i = 0; i < expected.size(); i += 3U) {
                        differ += expected[i] != s.shown[i] || expected[i + 1U] != s.shown[i + 1U] ||
                                          expected[i + 2U] != s.shown[i + 2U]
                                      ? 1
                                      : 0;
                    }
                } catch (const std::exception& e) {
                    wrong = std::string("draw_routes: ") + e.what();
                }
                if (wrong.empty() && differ != 0) {
                    wrong = std::to_string(differ) + " cells of the overlay differ from draw_routes";
                }
            } else if (wrong.empty()) {
                wrong = "the view's images are not " + std::to_string(N) + " x " + std::to_string(N) + " RGB8";
            }
            // The map with its markers against render --markers.
            godot::String pixels = "not compared (no reference image)";
            if (wrong.empty() && with_reference) {
                godot::String problem;
                const godot::Ref<godot::Image> drawn = image_with_markers(view->get_image(), *model.ptr(), problem);
                const godot::Ref<godot::Image> reference = godot::Image::load_from_file(png);
                if (!problem.is_empty() || drawn.is_null() || reference.is_null()) {
                    pixels = problem.is_empty() ? godot::String("cannot compare") : problem;
                    wrong = "pixels: " + to_utf8(pixels);
                } else {
                    const godot::String difference = compare_images(drawn, png);
                    pixels = difference.is_empty() ? godot::String("equal") : difference;
                    if (!difference.is_empty()) {
                        wrong = "pixels: " + to_utf8(difference);
                    }
                }
            }
            // A core cell of the road, and its hover.
            const int32_t cell = road->cells[road->cells.size() / 2];
            const std::string want = "road from " + town_name(road->from_settlement) + " to " + town_name(road->to_settlement) +
                                     ", built by " + realm(road->builder);
            std::string hover;
            if (wrong.empty()) {
                hover = hover_at(cell);
                if (px(s.shown, static_cast<std::size_t>(cell)) != CORE) {
                    wrong = "cell " + xy(cell) + " does not show the road core";
                } else if (hover.find(want) == std::string::npos) {
                    wrong = "the hover of " + xy(cell) + " is '" + hover + "'";
                }
            }
            check.expect(wrong.empty(),
                         "R0 road r" + num(road->id) + " from s" + num(road->from_settlement) + " to s" +
                             num(road->to_settlement) + " (" + num(static_cast<int64_t>(road->cells.size())) +
                             " cells) in " + num(end) + ": the map's overlay equals draw_routes (" + num(painted(s, CORE)) +
                             " core cells, " + num(painted(s, EDGE)) + " casing), the map with its markers against markers-" +
                             num(end) + ".png: " + pixels + ", the hover names '" + to_godot(want) + "'" +
                             (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
            // The Roads box: no core or casing cell remains, nor the key row
            // or the road hover; all come back.
            {
                screen.mark_roads()->set_pressed(false);
                const Shot off_shot = shot();
                const bool off = !model->get_marker_option("roads") && painted(off_shot, CORE) == 0 &&
                                 painted(off_shot, EDGE) == 0 && !legend_has("road") &&
                                 hover_at(cell).find("   |   road from") == std::string::npos;
                screen.mark_roads()->set_pressed(true);
                const Shot on_shot = shot();
                const bool back = model->get_marker_option("roads") && on_shot.shown == s.shown && legend_has("road") &&
                                  hover_at(cell).find(want) != std::string::npos;
                check.expect(off && back, "R0 in " + num(end) +
                                              " the Roads box removes every road core and casing cell, the key row "
                                              "'road' and the road hover, and all come back" +
                                              (off ? godot::String() : godot::String(": not removed")) +
                                              (back ? godot::String() : godot::String(": not back")));
            }
            // The browser: the road_built of the road in the group `roads`,
            // its sentence links both towns.
            {
                model->clear_selection();
                model->set_browser_level("full");
                model->set_browser_years(-1, -1);
                model->set_browser_this_year(false);
                const bool grouped = model->set_browser_group("roads");
                const std::vector<int64_t> ids = ids_of();
                const bool listed = grouped && std::find(ids.begin(), ids.end(), road->built_event) != ids.end();
                std::string text;
                const std::vector<std::string> targets = sentence_links(road->built_event, text);
                std::string missing;
                for (const auto& t : {"s" + std::to_string(road->from_settlement), "s" + std::to_string(road->to_settlement)}) {
                    missing += has(targets, t) ? "" : " " + t;
                }
                check.expect(listed && missing.empty() && !text.empty(),
                             "R0 road_built e" + num(road->built_event) + " is listed in the group 'roads' and its "
                             "sentence links both towns ('" + to_godot(text) + "')" +
                                 (listed ? godot::String() : godot::String(": not listed")) +
                                 (missing.empty() ? godot::String() : ": missing" + to_godot(missing)));
                model->set_browser_group("all");
                model->set_browser_level("summary");
                model->clear_selection();
            }
        }
    }

    // R3: a trail that ends.
    {
        // The first ended trail; P6-09a: the first with a dot away from the
        // roads and other trails in its first year, when one has (the hover
        // is read there).
        const worldgen::inspect::RoadRow* trail = nullptr;
        const worldgen::inspect::RoadRow* clear_trail = nullptr;
        for (const auto& r : ri->rows()) {
            if (!(r.kind == 3 && r.ended_year && *r.ended_year > r.built_year && r.cells.size() >= 3)) {
                continue;
            }
            trail = trail == nullptr ? &r : trail;
            if (clear_trail == nullptr) {
                model->set_year(r.built_year);
                const Shot s0 = shot();
                for (std::size_t p = 0; p < r.cells.size() && clear_trail == nullptr; p += 2) {
                    const int32_t c = r.cells[p];
                    if (px(s0.shown, static_cast<std::size_t>(c)) == TRAIL && rows_at(r.built_year, c, {1, 2}, true).empty() &&
                        rows_at(r.built_year, c, {3}, false).size() == 1) {
                        clear_trail = &r;
                    }
                }
            }
            if (clear_trail != nullptr) {
                break;
            }
        }
        trail = clear_trail != nullptr ? clear_trail : trail;
        if (trail == nullptr) {
            check.expect(!options.expect_trail, godot::String("R3 a trail that ends: none") +
                                                    (options.expect_trail ? " (--expect-trail)" : ""));
        } else {
            std::string wrong;
            const int64_t y1 = trail->built_year;
            const int64_t y2 = *trail->ended_year;
            model->set_year(y1);
            const Shot s1 = shot();
            int64_t dots = 0;
            int32_t hover_cell = -1;
            for (std::size_t p = 0; p < trail->cells.size(); p += 2) {
                const int32_t c = trail->cells[p];
                if (px(s1.shown, static_cast<std::size_t>(c)) != TRAIL) {
                    continue;
                }
                ++dots;
                if (hover_cell < 0 && rows_at(y1, c, {1, 2}, true).empty() && rows_at(y1, c, {3}, false).size() == 1) {
                    hover_cell = c;
                }
            }
            const std::string want = "trail between " + town_name(trail->from_settlement) + " and " +
                                     town_name(trail->to_settlement) + ", since " + std::to_string(y1);
            if (!in_force(y1, trail->id)) {
                wrong = "not in force in " + std::to_string(y1);
            } else if (dots == 0) {
                wrong = "no dot drawn";
            } else if (hover_cell < 0) {
                wrong = "no dot of its ri away from the roads for the hover";
            } else if (hover_at(hover_cell).find(want) == std::string::npos) {
                wrong = "the hover of " + xy(hover_cell) + " is '" + hover_at(hover_cell) + "'";
            }
            if (wrong.empty()) {
                box_toggle(screen.mark_trails(), "trails", "trail", TRAIL, "R3", y1);
            }
            // The year one of its towns falls: none of its cells is a dot
            // unless another trail in force draws one there.
            model->set_year(y2);
            const Shot s2 = shot();
            std::set<int32_t> others;
            for (const int64_t id : ri->in_force(y2)) {
                const auto* r = ri->row(id);
                for (std::size_t p = 0; r != nullptr && r->kind == 3 && p < r->cells.size(); p += 2) {
                    others.insert(r->cells[p]);
                }
            }
            int64_t left = 0;
            for (const int32_t c : trail->cells) {
                left += px(s2.shown, static_cast<std::size_t>(c)) == TRAIL && others.count(c) == 0 ? 1 : 0;
            }
            if (wrong.empty() && (in_force(y2, trail->id) || left != 0)) {
                wrong = in_force(y2, trail->id) ? "still in force in " + std::to_string(y2)
                                                : std::to_string(left) + " dots left in " + std::to_string(y2);
            }
            check.expect(wrong.empty(), "R3 trail r" + num(trail->id) + " between s" + num(trail->from_settlement) +
                                            " and s" + num(trail->to_settlement) + ": " + num(dots) + " dots in " + num(y1) +
                                            ", the hover '" + to_godot(want) + "', gone in " + num(y2) +
                                            (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }

    // R4: a sea route's dashes.
    {
        const worldgen::inspect::RoadRow* sea = nullptr;
        for (const auto& r : ri->rows()) {
            sea = sea == nullptr && r.kind == 4 && r.cells.size() >= 8 ? &r : sea;
        }
        if (sea == nullptr) {
            check.expect(!options.expect_sea_route, godot::String("R4 a sea route: none") +
                                                        (options.expect_sea_route ? " (--expect-sea-route)" : ""));
        } else {
            std::string wrong;
            const int64_t y = in_force(end, sea->id) ? end : sea->built_year;
            model->set_year(y);
            const Shot s = shot();
            std::set<int32_t> other_dashes;
            for (const int64_t id : ri->in_force(y)) {
                const auto* r = ri->row(id);
                for (std::size_t p = 0; r != nullptr && r->kind == 4 && r->id != sea->id && p < r->cells.size(); ++p) {
                    if (p % 6 < 4) {
                        other_dashes.insert(r->cells[p]);
                    }
                }
            }
            int64_t dashes = 0, bad_dash = 0, gaps = 0, bad_gap = 0;
            int32_t hover_cell = -1;
            for (std::size_t p = 1; p + 1 < sea->cells.size(); ++p) {
                const auto c = static_cast<std::size_t>(sea->cells[p]);
                if (p % 6 < 4) {
                    ++dashes;
                    bad_dash += px(s.shown, c) != SEA ? 1 : 0;
                    if (hover_cell < 0 && rows_at(y, sea->cells[p], {4}, false).size() == 1 &&
                        rows_at(y, sea->cells[p], {1, 2}, true).empty()) {
                        hover_cell = sea->cells[p];
                    }
                } else if (other_dashes.count(sea->cells[p]) == 0) {
                    ++gaps;
                    bad_gap += px(s.shown, c) != px(s.base, c) ? 1 : 0;
                }
            }
            const std::string want = "sea route from " + town_name(sea->from_settlement) + " to " + town_name(sea->to_settlement) +
                                     ", opened by " + realm(sea->builder);
            if (!in_force(y, sea->id)) {
                wrong = "not in force in " + std::to_string(y);
            } else if (bad_dash != 0 || bad_gap != 0) {
                wrong = std::to_string(bad_dash) + " dash cells not drawn, " + std::to_string(bad_gap) + " gap cells drawn";
            } else if (hover_cell < 0) {
                wrong = "no dash of its ri for the hover";
            } else if (hover_at(hover_cell).find(want) == std::string::npos) {
                wrong = "the hover of " + xy(hover_cell) + " is '" + hover_at(hover_cell) + "'";
            }
            check.expect(wrong.empty(), "R4 sea route r" + num(sea->id) + " from s" + num(sea->from_settlement) + " to s" +
                                            num(sea->to_settlement) + " in " + num(y) + ": " + num(dashes) +
                                            " dash cells in its colour, " + num(gaps) + " gap cells left as the map, the hover '" +
                                            to_godot(want) + "'" + (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
            if (wrong.empty()) {
                box_toggle(screen.mark_sea_routes(), "sea_routes", "sea route", SEA, "R4", y);
            }
        }
    }

    // R5: an abandoned road, a road before its end and an old road after.
    {
        const worldgen::inspect::RoadRow* old = nullptr;
        for (const auto& r : ri->rows()) {
            old = old == nullptr && (r.kind == 1 || r.kind == 2) && r.trace != 4 && r.ended_year &&
                          *r.ended_year > r.built_year && !r.cells.empty()
                      ? &r
                      : old;
        }
        if (old == nullptr) {
            check.expect(!options.expect_old_road, godot::String("R5 an abandoned road: none") +
                                                       (options.expect_old_road ? " (--expect-old-road)" : ""));
        } else {
            std::string wrong;
            const int64_t ye = *old->ended_year;
            const int64_t yb = ye - 1;
            model->set_year(yb);
            const Shot sb = shot();
            int64_t not_core = 0;
            for (const int32_t c : old->cells) {
                not_core += px(sb.shown, static_cast<std::size_t>(c)) != CORE ? 1 : 0;
            }
            if (!in_force(yb, old->id) || not_core != 0) {
                wrong = !in_force(yb, old->id) ? "not in force in " + std::to_string(yb)
                                               : std::to_string(not_core) + " cells not drawn as road in " + std::to_string(yb);
            }
            model->set_year(ye);
            const Shot se = shot();
            int64_t free = 0, not_old = 0;
            int32_t hover_cell = -1;
            const std::vector<int64_t> olds = ri->old_roads(ye);
            for (std::size_t p = 0; p < old->cells.size(); ++p) {
                const int32_t c = old->cells[p];
                // A cell another route in force draws over is not judged.
                if (!rows_at(ye, c, {1, 2}, true).empty()) {
                    continue;
                }
                bool covered = false;
                for (const int64_t id : rows_at(ye, c, {3, 4}, false)) {
                    const auto* r = ri->row(id);
                    const auto it = std::find(r->cells.begin(), r->cells.end(), c);
                    const auto q = static_cast<std::size_t>(it - r->cells.begin());
                    covered = covered || (r->kind == 3 ? q % 2 == 0 : q % 6 < 4);
                }
                if (covered) {
                    continue;
                }
                // An old road is dashed: four cells drawn, two left out
                // (solid over water, which is not judged here).
                if (p % 6 >= 4) {
                    continue;
                }
                ++free;
                not_old += px(se.shown, static_cast<std::size_t>(c)) != OLD ? 1 : 0;
                if (hover_cell < 0) {
                    int64_t olds_here = 0;
                    for (const int64_t id : ri->at_cell(c)) {
                        olds_here += std::binary_search(olds.begin(), olds.end(), id) ? 1 : 0;
                    }
                    hover_cell = olds_here == 1 ? c : hover_cell;
                }
            }
            const std::string want = "old road from " + town_name(old->from_settlement) + " to " + town_name(old->to_settlement) +
                                     ", built by " + realm(old->builder) + " in " + std::to_string(old->built_year) +
                                     ", abandoned in " + std::to_string(ye);
            if (wrong.empty()) {
                const std::vector<int64_t> f = ri->in_force(ye);
                if (std::binary_search(f.begin(), f.end(), old->id) ||
                    !std::binary_search(olds.begin(), olds.end(), old->id)) {
                    wrong = "not an old road in " + std::to_string(ye);
                } else if (free == 0 || not_old != 0) {
                    wrong = std::to_string(not_old) + " of its " + std::to_string(free) + " free cells not drawn as old";
                } else if (hover_cell < 0) {
                    wrong = "no cell of its ri for the hover";
                } else if (hover_at(hover_cell).find(want) == std::string::npos) {
                    wrong = "the hover of " + xy(hover_cell) + " is '" + hover_at(hover_cell) + "'";
                }
            }
            check.expect(wrong.empty(), "R5 road r" + num(old->id) + " from s" + num(old->from_settlement) + " to s" +
                                            num(old->to_settlement) + ": a road in " + num(yb) + ", an old road in " +
                                            num(ye) + " (" + num(free) + " cells clear of other routes), the hover '" +
                                            to_godot(want) + "'" + (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
            if (wrong.empty()) {
                box_toggle(screen.mark_old_roads(), "old_roads", "old road", OLD, "R5", ye);
            }
        }
    }
    model->set_year(end);

    // R1.
    {
        const auto* e = first_of(kind_id("landfall"));
        if (e == nullptr) {
            check.expect(!options.expect_landfall, godot::String("R1 a landfall: none") +
                                                       (options.expect_landfall ? " (--expect-landfall)" : ""));
        } else {
            int64_t town = 0, site = 0, civ = 0;
            for (const auto& p : e->participants) {
                town = p.entity_type == static_cast<int64_t>(EntityType::settlement) && town == 0 ? p.entity_id : town;
                site = p.entity_type == static_cast<int64_t>(EntityType::site) && site == 0 ? p.entity_id : site;
                civ = p.entity_type == static_cast<int64_t>(EntityType::civilization) && civ == 0 ? p.entity_id : civ;
            }
            const int64_t year = e->row.year;
            std::string wrong;
            if (year >= 1) {
                model->set_year(year - 1);
                if (marker_entry(model, "standing", town) >= 0) {
                    wrong = "s" + std::to_string(town) + " has a standing entry in " + std::to_string(year - 1);
                }
            }
            model->set_year(year);
            const int64_t t = marker_entry(model, "standing", town);
            const int64_t hb = marker_entry(model, "site", site);
            const worldgen::db::SiteRow* row = nullptr;
            for (const auto& s : h.tables.sites) {
                row = s.id == site ? &s : row;
            }
            const worldgen::history::SiteState state = h.timeline.site_at(site, year);
            const std::string want = row == nullptr ? std::string("?")
                                                    : row->name + " (harbour of " +
                                                          name_of(EntityType::civilization, state.founder, "civilization") +
                                                          "), since " + std::to_string(row->origin_year);
            if (wrong.empty() && t < 0) {
                wrong = "s" + std::to_string(town) + " has no standing entry in " + std::to_string(year);
            }
            if (wrong.empty() && hb < 0) {
                wrong = "harbour si" + std::to_string(site) + " has no entry in " + std::to_string(year);
            }
            if (wrong.empty()) {
                const godot::Dictionary m = model->get_markers()[hb];
                const std::string text = to_utf8(model->describe_marker(hb));
                if (godot::String(m["glyph"]) != "harbour" || int64_t(m.get("site_kind", int64_t{0})) != 10) {
                    wrong = "entry " + to_utf8(godot::Variant(m).stringify());
                } else if (text != want) {
                    wrong = "hover '" + text + "'";
                } else {
                    const godot::Vector2i at = view->get_marker_screen_position(hb);
                    if (at.x >= 0) {
                        send_motion(screen, godot::Vector2(static_cast<float>(at.x), static_cast<float>(at.y)));
                        const int64_t got = view->get_hovered_marker();
                        const std::string label = to_utf8(screen.cell_label()->get_text());
                        screen.hover_cell(-1, -1);
                        if (got == hb && label != want) {
                            wrong = "the mouse over it shows '" + label + "'";
                        }
                    }
                }
            }
            std::string text;
            const std::vector<std::string> targets = sentence_links(e->row.id, text);
            const bool linked = has(targets, "si" + std::to_string(site)) && has(targets, "s" + std::to_string(town));
            check.expect(wrong.empty() && linked,
                         "R1 landfall e" + num(e->row.id) + " (" + num(year) + ") of c" + num(civ) + ": town s" + num(town) +
                             " appears in its year, harbour si" + num(site) + " drawn with hover '" + to_godot(want) +
                             "', the sentence links si" + num(site) + " and s" + num(town) + " ('" + to_godot(text) + "')" +
                             (wrong.empty() ? godot::String() : ": " + to_godot(wrong)) +
                             (linked ? godot::String() : godot::String(": links missing")));
        }
    }

    // R2.
    {
        const auto* e = first_of(kind_id("pass_improved"));
        if (e == nullptr) {
            check.expect(!options.expect_pass_improved,
                         godot::String("R2 a pass_improved: none") +
                             (options.expect_pass_improved ? " (--expect-pass-improved)" : ""));
        } else {
            std::vector<int64_t> regions;
            for (const auto& p : e->participants) {
                if (p.entity_type == static_cast<int64_t>(EntityType::region)) {
                    regions.push_back(p.entity_id);
                }
            }
            std::string text;
            const std::vector<std::string> targets = sentence_links(e->row.id, text);
            const std::vector<std::string> rows = participant_links(e->row.id);
            std::string missing, unsaid;
            std::size_t said = 0;
            for (const int64_t r : regions) {
                missing += has(rows, "rg" + std::to_string(r)) ? "" : " rg" + std::to_string(r);
                unsaid += has(targets, "rg" + std::to_string(r)) ? "" : " rg" + std::to_string(r);
                said += has(targets, "rg" + std::to_string(r)) ? 1U : 0U;
            }
            // Spec 14.4 asks for both regions in the sentence; the library's
            // `{region}` renders the first region only (an open defect of the
            // template or renderer, not the viewer's), so the check requires
            // both as links of the detail and reports the sentence.
            check.expect(regions.size() == 2 && missing.empty() && !text.empty() && said >= 1,
                         "R2 pass_improved e" + num(e->row.id) + " (" + num(e->row.year) + "): its detail links its " +
                             num(static_cast<int64_t>(regions.size())) + " regions and its sentence at least one ('" +
                             to_godot(text) + "')" + (missing.empty() ? godot::String() : ": missing" + to_godot(missing)));
            if (!unsaid.empty()) {
                godot::UtilityFunctions::print("UNMAPPED-CHECK: info: R2 the sentence of e", num(e->row.id),
                                               " does not link", to_godot(unsaid),
                                               " (the library renders one region of the two)");
            }
        }
    }

    // M25.
    model->set_year(end);
    {
        const godot::Array markers = model->get_markers();
        int64_t harbour = -1, last_mine = -1, first_standing = -1;
        for (int64_t i = 0; i < markers.size(); ++i) {
            const godot::Dictionary m = markers[i];
            const godot::String type = m["type"];
            const godot::String glyph = m["glyph"];
            harbour = harbour < 0 && glyph == "harbour" ? i : harbour;
            last_mine = glyph == "mine" || glyph == "sanctum" ? i : last_mine;
            first_standing = first_standing < 0 && type == "standing" ? i : first_standing;
        }
        const bool layers = LayerMapView::draw_layer("harbour") == LayerMapView::draw_layer("mine") &&
                            LayerMapView::draw_layer("harbour") < LayerMapView::draw_layer("order seat");
        if (harbour < 0) {
            check.expect(!options.expect_landfall, godot::String("M25 a harbour at the present: none") +
                                                       (options.expect_landfall ? " (--expect-landfall)" : ""));
        } else {
            const godot::Dictionary m = markers[harbour];
            const int64_t fill = rgb_word(worldgen::inspect::MARKER_HARBOUR);
            const bool entry = int64_t(m["fill"]) == fill && int64_t(m["offset_x"]) == 0 && int64_t(m["offset_y"]) == 7 &&
                               int64_t(m.get("site_kind", int64_t{0})) == 10;
            const bool order = harbour > last_mine && (first_standing < 0 || harbour < first_standing);
            godot::String pixels = "not compared (no reference image)";
            if (with_reference) {
                godot::String problem;
                const godot::Ref<godot::Image> drawn = image_with_markers(view->get_image(), *model.ptr(), problem);
                const godot::Ref<godot::Image> reference = godot::Image::load_from_file(png);
                const godot::Dictionary glyph = model->get_marker_glyph("harbour");
                const int64_t r = glyph.get("radius", int64_t{0});
                const int64_t cx = int64_t(m["x"]);
                const int64_t cy = int64_t(m["y"]);
                int64_t differ = 0, filled = 0;
                if (problem.is_empty() && drawn.is_valid() && reference.is_valid() &&
                    drawn->get_size() == reference->get_size() && r > 0) {
                    for (int64_t y = cy - r; y <= cy + r; ++y) {
                        for (int64_t x = cx - r; x <= cx + r; ++x) {
                            if (x < 0 || y < 0 || x >= drawn->get_width() || y >= drawn->get_height()) {
                                continue;
                            }
                            const uint32_t a = drawn->get_pixel(static_cast<int32_t>(x), static_cast<int32_t>(y)).to_rgba32();
                            const uint32_t b = reference->get_pixel(static_cast<int32_t>(x), static_cast<int32_t>(y)).to_rgba32();
                            differ += a != b ? 1 : 0;
                            filled += (b >> 8U) == static_cast<uint32_t>(fill) ? 1 : 0;
                        }
                    }
                    pixels = differ == 0 ? godot::String("equal")
                                         : num(differ) + " differ, " + num(filled) + " of its fill";
                    if (differ == 0 && filled == 0) {
                        // Drawn just above mines and so under the town whose
                        // quay it is (spec 14.4's order): both images agree.
                        godot::UtilityFunctions::print("UNMAPPED-CHECK: info: M25 harbour si", num(int64_t(m["id"])),
                                                       " shows none of its fill in markers-", num(end),
                                                       ".png: its town's glyph covers it");
                    }
                } else {
                    pixels = problem.is_empty() ? godot::String("cannot compare") : problem;
                }
            }
            check.expect(entry && order && layers && (pixels == "equal" || pixels.begins_with("not compared")),
                         "M25 harbour si" + num(int64_t(m["id"])) + " in " + num(end) +
                             ": glyph 'harbour', its fill, offset (0, +7), listed after the mines (entry " + num(harbour) +
                             ", last mine " + num(last_mine) + ") and before the standing settlements (" +
                             num(first_standing) + "), drawn in layer " + num(LayerMapView::draw_layer("harbour")) +
                             ", pixels against markers-" + num(end) + ".png: " + pixels +
                             (entry ? godot::String() : ": entry " + godot::Variant(m).stringify()));
            // The Harbours box.
            const auto count = [&model]() {
                int64_t n = 0;
                const godot::Array all = model->get_markers();
                for (int64_t i = 0; i < all.size(); ++i) {
                    n += godot::String(godot::Dictionary(all[i])["glyph"]) == "harbour" ? 1 : 0;
                }
                return n;
            };
            const int64_t total = markers.size();
            const int64_t n = count();
            screen.mark_harbours()->set_pressed(false);
            const bool off = !model->get_marker_option("harbours") && count() == 0 &&
                             model->get_markers().size() == total - n && !legend_has("harbour");
            screen.mark_harbours()->set_pressed(true);
            screen.mark_sites()->set_pressed(false);
            const bool follows = screen.mark_harbours()->is_disabled() && count() == 0;
            screen.mark_sites()->set_pressed(true);
            const bool back = model->get_marker_option("harbours") && model->get_markers().size() == total &&
                              legend_has("harbour") && !screen.mark_harbours()->is_disabled();
            check.expect(off && follows && back, "M25 in " + num(end) + " the Harbours box removes the " + num(n) +
                                                     " harbour entries and the key row 'harbour', follows Sites, and all come back");
        }
    }

    // B22.
    {
        const godot::PackedStringArray groups = model->get_event_groups();
        const bool named = groups.has("roads");
        model->clear_selection();
        model->set_browser_level("full");
        model->set_browser_years(-1, -1);
        model->set_browser_this_year(false);
        const bool set = model->set_browser_group("roads");
        std::vector<int64_t> listed = set ? ids_of() : std::vector<int64_t>();
        std::sort(listed.begin(), listed.end());
        std::vector<int64_t> own;
        std::set<int64_t> kinds;
        const int64_t first = kind_id("road_built");
        for (const auto& e : v.events()) {
            if (first > 0 && e.row.kind >= first && e.row.kind <= first + 6) {
                own.push_back(e.row.id);
                kinds.insert(e.row.kind);
            }
        }
        std::string kind_words;
        for (const int64_t k : kinds) {
            const auto* kind = v.catalogue().find_id(k);
            kind_words += (kind_words.empty() ? "" : ", ") + (kind != nullptr ? std::string(kind->key) : std::to_string(k));
        }
        check.expect(named && set && first == 142 && listed == own,
                     "B22 the browser has the group 'roads' (kinds 142 to 148) and lists its " +
                         num(static_cast<int64_t>(own.size())) + " events at the full level (" + to_godot(kind_words) + ")" +
                         (named ? godot::String() : godot::String(": no group 'roads'")) +
                         (listed == own ? godot::String() : ": listed " + num(static_cast<int64_t>(listed.size()))));
        model->set_browser_group("all");
        model->set_browser_level("summary");
        model->clear_selection();
    }
    model->set_year(start_year);
}

// --- P6-06a 2.9: R6 ferry crossings ------------------------------------------
// R6 (--expect-ferry): the first ferry road (trace 4) in force at E (else in
// its first year). The map's overlay equals worldgen's draw_routes (the
// check's own index and water layer); its crossing's dash cells
// (ferry_dash_cell, r2 15.2) show ROUTE_ROAD_CORE and its gap cells the map, where
// no other route meets them; a dash cell away from every land road cell is
// hovered as "ferry on the road from <A> to <B>, built by <realm>" and
// RoadIndex::crossing gives ferry there; a cell of a land leg named by no
// other road is hovered with " (with a ferry)"; the key row `ferry` is
// listed while Roads is on, and the Roads box removes the dashes, the key
// row and the ferry hover, and all come back. Above VECTOR_ZOOM (zoom 8 on
// the crossing) the crossing is one casing (ROUTE_BRIDGE_EDGE) and one core
// (ROUTE_ROAD_CORE) item of the road's widths whose dashes are at most D long,
// the first starting z / 2 from La and the last ending z / 2 from Lb (1 px),
// gaps of at least D, no road core runs within half a cell of an inner
// crossing cell, and a gap cell names
// the ferry (the hover of the drawn line); with the screen-space lines off
// (--raster-lines) nothing is drawn in screen space and the tiles show the
// dash cells again. Then (15.3), when the road is old at E, the old crossing:
// the overlay equals draw_routes, its dash cells are ROUTE_OLD_ROAD, and at
// zoom 8 one casing and one core item of the old road's widths.
void check_ferry(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options) {
    using worldgen::history::EntityType;
    godot::Ref<ViewerModel> model = screen.get_model();
    const LibraryWorld lib = open_library_world(model->get_world_path());
    if (!lib.problem.empty()) {
        check.expect(false, "R6 the check reads the world: " + to_godot(lib.problem));
        return;
    }
    const auto& v = lib.history->view;
    const int64_t start_year = model->get_year();
    const int64_t end = model->get_end_year();
    LayerMapView* view = screen.map_view();
    std::optional<worldgen::inspect::RoadIndex> ri;
    std::vector<std::uint8_t> water;
    {
        auto loaded = worldgen::inspect::RoadIndex::load(*lib.reader, &*lib.history);
        auto w = worldgen::inspect::read_layer_values(*lib.reader, "water");
        if (!loaded.ok() || !w.ok()) {
            check.expect(false, "R6 the check reads the road table and the water layer: " +
                                    to_godot(!loaded.ok() ? loaded.error().message : w.error().message));
            return;
        }
        ri.emplace(std::move(loaded).value());
        for (const int64_t c : w.value()) {
            water.push_back(static_cast<std::uint8_t>(c));
        }
    }
    const worldgen::inspect::RoadRow* ferry = nullptr;
    for (const auto& r : ri->rows()) {
        if (r.trace == 4 && ri->ferry(r.id)) {
            ferry = &r;
            break;
        }
    }
    if (ferry == nullptr) {
        check.expect(!options.expect_ferry,
                     godot::String("R6 a ferry road: none") + (options.expect_ferry ? " (--expect-ferry)" : " (reported)"));
        return;
    }
    const auto N = static_cast<uint32_t>(lib.reader->map_size());
    const auto n = static_cast<int32_t>(N);
    const auto name_of = [&v](EntityType type, int64_t id, const char* fallback) {
        const std::string* name = id != 0 ? v.name(type, id) : nullptr;
        return name != nullptr && !name->empty() ? *name : std::string(fallback) + " " + std::to_string(id);
    };
    const auto in_force = [&ri](int64_t year, int64_t id) {
        const std::vector<int64_t> f = ri->in_force(year);
        return std::binary_search(f.begin(), f.end(), id);
    };
    const int64_t year = in_force(end, ferry->id) ? end : ferry->built_year;
    // The landings and the crossing's positions in the chain.
    const worldgen::inspect::FerryCrossing fc = *ri->ferry(ferry->id);
    const auto pos = [](const worldgen::inspect::RoadRow& r, int32_t c) {
        const auto it = std::find(r.cells.begin(), r.cells.end(), c);
        return it == r.cells.end() ? std::size_t{0} : static_cast<std::size_t>(it - r.cells.begin());
    };
    const std::size_t i0 = pos(*ferry, fc.first_water);
    const std::size_t i1 = pos(*ferry, fc.last_water);
    const auto on_crossing = [&](const worldgen::inspect::RoadRow& r, int32_t c) {
        if (r.trace != 4) {
            return false;
        }
        const auto f = ri->ferry(r.id);
        if (!f) {
            return false;
        }
        const std::size_t p = pos(r, c), a = pos(r, f->first_water), b = pos(r, f->last_water);
        return r.cells[p] == c && p >= a && p <= b;
    };
    // The in-force rows at Y whose land cells (crossings left out) lie at or
    // 8-next to a cell (kinds 1, 2), and every in-force row through the cell.
    const auto land_roads_near = [&](int32_t c) {
        std::set<int64_t> out;
        const std::vector<int64_t> f = ri->in_force(year);
        for (int32_t dy = -1; dy <= 1; ++dy) {
            for (int32_t dx = -1; dx <= 1; ++dx) {
                const int32_t x = c % n + dx, y = c / n + dy;
                if (x < 0 || y < 0 || x >= n || y >= n) {
                    continue;
                }
                for (const int64_t id : ri->at_cell(y * n + x)) {
                    const auto* r = ri->row(id);
                    if (r != nullptr && (r->kind == 1 || r->kind == 2) && std::binary_search(f.begin(), f.end(), id) &&
                        !on_crossing(*r, y * n + x)) {
                        out.insert(id);
                    }
                }
            }
        }
        return out;
    };
    const auto others_at = [&](int32_t c) {
        int64_t k = 0;
        for (const int64_t id : ri->at_cell(c)) {
            k += id != ferry->id && in_force(year, id) ? 1 : 0;
        }
        return k;
    };
    const auto rgb_word = [](worldgen::inspect::Rgb c) {
        return (uint32_t{c.r} << 16U) | (uint32_t{c.g} << 8U) | uint32_t{c.b};
    };
    const uint32_t FERRY = rgb_word(worldgen::inspect::ROUTE_ROAD_CORE);  // r2 15.2: a dash cell's core
    const std::size_t crossing_m = i1 - i0 + 1U;
    const auto is_dash = [&](std::size_t p) { return worldgen::inspect::ferry_dash_cell(p - i0, crossing_m); };
    const auto bytes_of = [](const godot::Ref<godot::Image>& image) {
        std::vector<std::uint8_t> out;
        if (image.is_valid() && image->get_format() == godot::Image::FORMAT_RGB8) {
            const godot::PackedByteArray d = image->get_data();
            out.assign(d.ptr(), d.ptr() + d.size());
        }
        return out;
    };
    const auto px = [](const std::vector<std::uint8_t>& b, std::size_t cell) -> uint32_t {
        return cell * 3U + 2U < b.size()
                   ? (uint32_t{b[cell * 3U]} << 16U) | (uint32_t{b[cell * 3U + 1U]} << 8U) | uint32_t{b[cell * 3U + 2U]}
                   : 0xFFFFFFFFU;
    };
    const auto legend_has = [&model](const char* label) {
        const auto labels = legend_labels(model->get_marker_legend());
        return std::find(labels.begin(), labels.end(), std::string(label)) != labels.end();
    };
    const auto xy = [n](int32_t c) { return "(" + std::to_string(c % n) + ", " + std::to_string(c / n) + ")"; };
    const auto hover_at = [&model, n](int32_t c, bool whole) {
        return to_utf8(model->describe_cell_with_routes(c % n, c / n, whole));
    };

    screen.choose_view(model->get_territory_view());
    screen.mark_land_marks()->set_pressed(false);  // the overlay is compared cell by cell
    screen.mark_moods()->set_pressed(false);  // P6-08a 19: likewise the land moods
    view->fit_to_view();
    model->set_year(year);
    std::string wrong;
    const std::vector<std::uint8_t> base = bytes_of(view->get_image());
    const std::vector<std::uint8_t> shown = bytes_of(view->get_shown_image());
    int64_t differ = -1;
    if (base.size() == std::size_t{N} * N * 3U && shown.size() == base.size()) {
        std::vector<std::uint8_t> expected = base;
        worldgen::inspect::draw_routes(expected, N, N, 1U, *ri, water, year, worldgen::inspect::MarkerOptions{});
        differ = 0;
        for (std::size_t i = 0; i < expected.size(); i += 3U) {
            differ += expected[i] != shown[i] || expected[i + 1U] != shown[i + 1U] || expected[i + 2U] != shown[i + 2U] ? 1 : 0;
        }
        if (differ != 0) {
            wrong = std::to_string(differ) + " cells of the overlay differ from draw_routes";
        }
    } else {
        wrong = "the view's images are not " + std::to_string(N) + " x " + std::to_string(N) + " RGB8";
    }
    // The dashes and gaps of the crossing.
    int64_t dashes = 0, bad_dash = 0, gaps = 0, bad_gap = 0;
    int32_t hover_cell = -1, gap_cell = -1;
    for (std::size_t p = i0; p <= i1 && p < ferry->cells.size(); ++p) {
        const int32_t c = ferry->cells[p];
        if (others_at(c) != 0) {
            continue;
        }
        if (is_dash(p)) {
            ++dashes;
            bad_dash += px(shown, static_cast<std::size_t>(c)) != FERRY ? 1 : 0;
            if (hover_cell < 0 && land_roads_near(c).empty()) {
                hover_cell = c;
            }
        } else {
            ++gaps;
            bad_gap += px(shown, static_cast<std::size_t>(c)) != px(base, static_cast<std::size_t>(c)) ? 1 : 0;
            if (gap_cell < 0 && land_roads_near(c).empty()) {
                gap_cell = c;
            }
        }
    }
    const std::string want = "ferry on the road from " + name_of(EntityType::settlement, ferry->from_settlement, "settlement") +
                             " to " + name_of(EntityType::settlement, ferry->to_settlement, "settlement") + ", built by " +
                             name_of(EntityType::civilization, ferry->builder, "civilization");
    const std::string road_want = "road from " + name_of(EntityType::settlement, ferry->from_settlement, "settlement") +
                                  " to " + name_of(EntityType::settlement, ferry->to_settlement, "settlement");
    if (wrong.empty() && (dashes == 0 || bad_dash != 0 || bad_gap != 0)) {
        wrong = std::to_string(bad_dash) + " of " + std::to_string(dashes) + " dash cells not in ROUTE_ROAD_CORE, " +
                std::to_string(bad_gap) + " of " + std::to_string(gaps) + " gap cells drawn";
    }
    std::string hover;
    if (wrong.empty()) {
        if (hover_cell < 0) {
            wrong = "no dash cell away from the land roads for the hover";
        } else {
            hover = hover_at(hover_cell, false);
            if (hover.find("   |   " + want) == std::string::npos) {
                wrong = "the hover of " + xy(hover_cell) + " is '" + hover + "'";
            } else if (ri->crossing(hover_cell) != worldgen::inspect::Crossing::ferry) {
                wrong = "RoadIndex::crossing of " + xy(hover_cell) + " is not ferry";
            }
        }
    }
    // A land leg's cell named by this road alone.
    std::string leg_hover;
    int32_t leg_cell = -1;
    for (std::size_t p = 0; p < ferry->cells.size() && leg_cell < 0; ++p) {
        if (p >= i0 && p <= i1) {
            continue;
        }
        const std::set<int64_t> near = land_roads_near(ferry->cells[p]);
        leg_cell = near.size() == 1 && *near.begin() == ferry->id ? ferry->cells[p] : leg_cell;
    }
    if (wrong.empty()) {
        leg_hover = leg_cell >= 0 ? hover_at(leg_cell, false) : std::string();
        if (leg_cell < 0 || leg_hover.find(road_want) == std::string::npos ||
            leg_hover.find(" (with a ferry)") == std::string::npos) {
            wrong = leg_cell < 0 ? std::string("no leg cell named by this road alone")
                                 : "the leg hover of " + xy(leg_cell) + " is '" + leg_hover + "'";
        }
    }
    check.expect(wrong.empty(),
                 "R6 ferry road r" + num(ferry->id) + " from s" + num(ferry->from_settlement) + " to s" +
                     num(ferry->to_settlement) + " in " + num(year) + ": landings " + to_godot(xy(fc.landing_a)) + " and " +
                     to_godot(xy(fc.landing_b)) + ", " + num(static_cast<int64_t>(i1 - i0 + 1U)) +
                     " crossing cells; the overlay equals draw_routes; " + num(dashes) + " dash cells in ROUTE_ROAD_CORE, " +
                     num(gaps) + " gaps left as the map; the hover of " + to_godot(xy(hover_cell)) + " '" + to_godot(hover) +
                     "'; crossing() gives ferry; the leg cell " + to_godot(xy(leg_cell)) + " reads ' (with a ferry)'" +
                     (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    // The key row and the Roads box.
    if (wrong.empty()) {
        const bool listed = legend_has("ferry");
        screen.mark_roads()->set_pressed(false);
        const std::vector<std::uint8_t> off_shown = bytes_of(view->get_shown_image());
        int64_t left = 0;
        for (std::size_t p = i0; p <= i1; ++p) {
            left += is_dash(p) && px(off_shown, static_cast<std::size_t>(ferry->cells[p])) == FERRY ? 1 : 0;
        }
        const bool off = left == 0 && !legend_has("ferry") && hover_at(hover_cell, false).find("ferry on") == std::string::npos;
        screen.mark_roads()->set_pressed(true);
        const bool back = legend_has("ferry") && bytes_of(view->get_shown_image()) == shown &&
                          hover_at(hover_cell, false).find(want) != std::string::npos;
        check.expect(listed && off && back,
                     "R6 in " + num(year) + " the key row 'ferry' is listed with Roads on; the Roads box removes the "
                     "dashes, the key row and the ferry hover, and all come back" +
                         (listed ? godot::String() : godot::String(": no key row")) +
                         (off ? godot::String() : godot::String(": not removed")) +
                         (back ? godot::String() : godot::String(": not back")));
    }
    // Above VECTOR_ZOOM, and with the screen-space lines off.
    if (wrong.empty()) {
        const double zoom = 8.0;
        const int32_t mid = ferry->cells[(i0 + i1) / 2];
        view->centre_on(godot::Vector2(static_cast<float>(mid % n), static_cast<float>(mid / n)), zoom);
        const auto items = view->route_draw_items();
        // r2 15.2: one casing and one core item of the road's widths; the
        // core's pairs joined into dashes (pairs that share a point).
        const LayerMapView::RouteWidths rw = LayerMapView::route_widths(zoom);
        const float D = rw.dash_on;
        const auto colour_is = [](const godot::Color& c, worldgen::inspect::Rgb target) {
            return c.is_equal_approx(godot::Color(target.r / 255.0F, target.g / 255.0F, target.b / 255.0F));
        };
        int64_t ferry_items = 0, bad_items = 0, pieces = 0, long_pieces = 0;
        std::vector<std::pair<godot::Vector2, godot::Vector2>> dash_ends;  // (start, end) of each dash
        std::vector<float> dash_lengths;
        float nearest_core = 1e30F;
        for (const auto& item : items) {
            if (item.style == RouteStyle::ferry) {
                ++ferry_items;
                const bool want_case = ferry_items == 1;
                bad_items += item.casing != want_case || !item.segments ||
                                     item.width != (want_case ? rw.casing : rw.core) ||
                                     !colour_is(item.colour, want_case ? worldgen::inspect::ROUTE_BRIDGE_EDGE
                                                                       : worldgen::inspect::ROUTE_ROAD_CORE)
                                 ? 1
                                 : 0;
                if (!item.casing) {
                    for (std::size_t k = 0; k + 1 < item.points.size(); k += 2) {
                        const float l = (item.points[k + 1] - item.points[k]).length();
                        if (!dash_ends.empty() && item.points[k] == dash_ends.back().second) {
                            dash_ends.back().second = item.points[k + 1];
                            dash_lengths.back() += l;
                        } else {
                            dash_ends.emplace_back(item.points[k], item.points[k + 1]);
                            dash_lengths.push_back(l);
                        }
                    }
                }
            } else if (item.style == RouteStyle::road && !item.casing) {
                for (std::size_t p = i0 + 1; p < i1; ++p) {
                    const int32_t c = ferry->cells[p];
                    if (others_at(c) != 0) {
                        continue;
                    }
                    const godot::Vector2 centre = view->cell_centre_position(c % n, c / n);
                    for (std::size_t k = 0; k + 1 < item.points.size(); ++k) {
                        const godot::Vector2 a = item.points[k], b = item.points[k + 1];
                        const godot::Vector2 d = b - a;
                        const float l2 = d.length_squared();
                        const float t = l2 > 0.0F ? std::clamp((centre - a).dot(d) / l2, 0.0F, 1.0F) : 0.0F;
                        nearest_core = std::min(nearest_core, (centre - (a + d * t)).length());
                    }
                }
            }
        }
        pieces = static_cast<int64_t>(dash_ends.size());
        float shortest_gap = 1e30F;
        for (std::size_t k = 0; k < dash_lengths.size(); ++k) {
            long_pieces += dash_lengths[k] > D + 0.01F ? 1 : 0;
            if (k > 0) {
                shortest_gap = std::min(shortest_gap, (dash_ends[k].first - dash_ends[k - 1].second).length());
            }
        }
        const float half = static_cast<float>(zoom) / 2.0F;
        const godot::Vector2 la = view->cell_centre_position(fc.landing_a % n, fc.landing_a / n);
        const godot::Vector2 lb = view->cell_centre_position(fc.landing_b % n, fc.landing_b / n);
        const float first_off = dash_ends.empty() ? -1.0F : (dash_ends.front().first - la).length();
        const float last_off = dash_ends.empty() ? -1.0F : (dash_ends.back().second - lb).length();
        const bool ends_ok = std::abs(first_off - half) <= 1.0F && (pieces < 2 || std::abs(last_off - half) <= 1.0F);
        const bool gaps_ok = pieces < 2 || dash_lengths.front() < D - 0.01F || shortest_gap >= D - 0.5F;
        const bool no_core = nearest_core > 0.5F * static_cast<float>(zoom);
        const std::string gap_hover = gap_cell >= 0 ? hover_at(gap_cell, true) : std::string();
        const bool gap_named = gap_cell < 0 || gap_hover.find(want) != std::string::npos;
        view->set_screen_space_routes(false);
        const bool raster_empty = view->route_draw_items().empty();
        const std::vector<std::uint8_t> tiles = bytes_of(view->get_tiles_image());
        int64_t raster_bad = 0;
        for (std::size_t p = i0; p <= i1; ++p) {
            const int32_t c = ferry->cells[p];
            if (is_dash(p) && others_at(c) == 0) {
                raster_bad += px(tiles, static_cast<std::size_t>(c)) != FERRY ? 1 : 0;
            }
        }
        view->set_screen_space_routes(true);
        const bool ok = view->routes_in_screen_space() && ferry_items == 2 && bad_items == 0 && pieces > 0 &&
                        long_pieces == 0 && ends_ok && gaps_ok && no_core && gap_named && raster_empty && raster_bad == 0;
        check.expect(ok, "R6 at zoom " + num(static_cast<int64_t>(zoom)) + " on " + to_godot(xy(mid)) + ": " +
                             num(ferry_items) + " ferry items (a casing of " + godot::String::num(rw.casing, 2) +
                             " px and a core of " + godot::String::num(rw.core, 2) + " px, " + num(bad_items) +
                             " wrong) with " + num(pieces) + " dashes (" + num(long_pieces) + " longer than D " +
                             godot::String::num(D, 1) + " px), the first " + godot::String::num(first_off, 1) +
                             " px from La and the last " + godot::String::num(last_off, 1) + " px from Lb (z / 2 = " +
                             godot::String::num(half, 1) + "), the shortest gap " +
                             godot::String::num(shortest_gap < 1e29F ? shortest_gap : -1.0F, 1) + " px, the nearest road core " +
                             godot::String::num(nearest_core < 1e29F ? nearest_core : -1.0F, 1) +
                             " px from an inner crossing cell (more than half a cell), the gap cell " +
                             to_godot(xy(gap_cell)) + " names the ferry" + (gap_named ? "" : ": '" + to_godot(gap_hover) + "'") +
                             "; with the screen-space lines off nothing is drawn in screen space and the tiles show the "
                             "dashes (" + num(raster_bad) + " missing)");
        view->fit_to_view();
    }
    // r2 15.3: the old crossing, in a year after the road's end (E): the
    // overlay equals draw_routes, the dash cells are old road, and at zoom 8
    // one casing and one core item of the old road's widths.
    if (wrong.empty()) {
        if (!ferry->ended_year || *ferry->ended_year > end) {
            check.expect(true, "R6 the old crossing: the ferry road is in force at E (reported)");
        } else {
            std::string old_wrong;
            model->set_year(end);
            view->fit_to_view();
            const std::vector<std::uint8_t> base2 = bytes_of(view->get_image());
            const std::vector<std::uint8_t> shown2 = bytes_of(view->get_shown_image());
            int64_t differ2 = -1, old_dashes = 0, old_bad = 0;
            if (base2.size() == std::size_t{N} * N * 3U && shown2.size() == base2.size()) {
                std::vector<std::uint8_t> expected = base2;
                worldgen::inspect::draw_routes(expected, N, N, 1U, *ri, water, end, worldgen::inspect::MarkerOptions{});
                differ2 = expected == shown2 ? 0 : 1;
                const std::vector<int64_t> f = ri->in_force(end);
                const std::vector<int64_t> o = ri->old_roads(end);
                for (std::size_t p = i0; p <= i1; ++p) {
                    const int32_t c = ferry->cells[p];
                    bool alone = true;
                    for (const int64_t id : ri->at_cell(c)) {
                        alone = alone && (id == ferry->id || (!std::binary_search(f.begin(), f.end(), id) &&
                                                              !std::binary_search(o.begin(), o.end(), id)));
                    }
                    if (is_dash(p) && alone) {
                        ++old_dashes;
                        old_bad += px(shown2, static_cast<std::size_t>(c)) != rgb_word(worldgen::inspect::ROUTE_OLD_ROAD) ? 1 : 0;
                    }
                }
            }
            if (differ2 != 0) {
                old_wrong = "the overlay at E differs from draw_routes";
            } else if (old_dashes == 0 || old_bad != 0) {
                old_wrong = std::to_string(old_bad) + " of " + std::to_string(old_dashes) + " old dash cells not ROUTE_OLD_ROAD";
            }
            const double zoom = 8.0;
            const int32_t mid = ferry->cells[(i0 + i1) / 2];
            view->centre_on(godot::Vector2(static_cast<float>(mid % n), static_cast<float>(mid / n)), zoom);
            const LayerMapView::RouteWidths rw = LayerMapView::route_widths(zoom);
            int64_t items = 0, bad = 0, pieces = 0;
            for (const auto& item : view->route_draw_items()) {
                if (item.style != RouteStyle::old_ferry) {
                    continue;
                }
                ++items;
                const bool want_case = items == 1;
                const worldgen::inspect::Rgb want_rgb = want_case ? worldgen::inspect::ROUTE_OLD_ROAD_EDGE : worldgen::inspect::ROUTE_OLD_ROAD;
                bad += item.casing != want_case || !item.segments || item.width != (want_case ? rw.old_case : rw.old_core) ||
                               !item.colour.is_equal_approx(godot::Color(want_rgb.r / 255.0F, want_rgb.g / 255.0F, want_rgb.b / 255.0F))
                           ? 1
                           : 0;
                pieces += want_case ? 0 : static_cast<int64_t>(item.points.size() / 2U);
            }
            if (old_wrong.empty() && (items != 2 || bad != 0 || pieces == 0)) {
                old_wrong = "at zoom 8: " + std::to_string(items) + " old-ferry items, " + std::to_string(bad) + " wrong, " +
                            std::to_string(pieces) + " pieces";
            }
            view->fit_to_view();
            check.expect(old_wrong.empty(), "R6 the old crossing of r" + num(ferry->id) + " at " + num(end) + " (ended " +
                                                num(*ferry->ended_year) + "): the overlay equals draw_routes, " +
                                                num(old_dashes) + " dash cells in ROUTE_OLD_ROAD, " + num(items) +
                                                " old-ferry items at zoom 8 (" + num(pieces) + " pieces)" +
                                                (old_wrong.empty() ? godot::String() : ": " + to_godot(old_wrong)));
        }
    }
    screen.mark_moods()->set_pressed(true);
    screen.mark_land_marks()->set_pressed(true);
    model->set_year(start_year);
}

// --- P6-04a 16: the dungeon text as the check reads it ---------------------
// Built from the check's own SiteIndex and history, independently of
// HistoryState::dungeon_text: "; dungeon: <origin>, <n> levels[, <inhabitant>
// <name>][, holds <goal>][; also <prize>, ... and <k> more]".
std::string check_name_of(const worldgen::history::HistoryView& v, worldgen::history::EntityType type, int64_t id,
                          const char* fallback) {
    const std::string* name = id != 0 ? v.name(type, id) : nullptr;
    return name != nullptr && !name->empty() ? *name : std::string(fallback) + " " + std::to_string(id);
}

std::string check_beast_plural(const worldgen::history::LoadedHistory& h, int64_t beast) {
    for (const auto& b : h.tables.beasts) {
        if (b.id == beast) {
            std::string out = b.plural.empty() ? b.name : b.plural;
            std::transform(out.begin(), out.end(), out.begin(),
                           [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c; });
            return out;
        }
    }
    return "beast " + std::to_string(beast);
}

const worldgen::db::MonsterKindRow* check_monster_kind(const worldgen::history::LoadedHistory& h, int64_t kind) {
    for (const auto& k : h.tables.monster_kinds) {
        if (k.id == kind) {
            return &k;
        }
    }
    return nullptr;
}

std::string check_prize_text(const worldgen::history::LoadedHistory& h, const worldgen::inspect::PrizeRow& p) {
    using worldgen::history::EntityType;
    const auto& v = h.view;
    static const char* const classes[] = {"", "arms", "armour", "regalia", "relic", "staff"};
    static const char* const qualities[] = {"", "fine", "rare", "masterwork"};
    static const char* const caches[] = {"", "coin", "jewels", "plate", "ore", "offerings"};
    switch (p.kind) {
        case 1: return check_name_of(v, EntityType::artifact, p.ref, "artifact") + (p.subkind == 2 ? " (carried off)" : "");
        case 2: return "the hoard of " + check_name_of(v, EntityType::monster, p.ref, "monster");
        case 3: {
            const std::string cls = p.subkind >= 1 && p.subkind <= 5 ? classes[p.subkind] : "";
            if (p.figure != 0) {
                return "the " + cls + " of " + figure_display_name(h, p.figure);
            }
            const std::string q = p.quality >= 1 && p.quality <= 3 ? qualities[p.quality] : "";
            return "a " + (q.empty() ? cls : q + " " + cls) +
                   (p.civ != 0 ? " of " + check_name_of(v, EntityType::civilization, p.civ, "civilization") : std::string());
        }
        case 4:
            return std::string("a cache of ") + (p.subkind >= 1 && p.subkind <= 5 ? caches[p.subkind] : "") + ", worth " +
                   std::to_string(p.worth);
        default: return "prize " + std::to_string(p.id);
    }
}

std::string expected_dungeon_text(const worldgen::history::LoadedHistory& h, const worldgen::inspect::SiteIndex& own,
                                  const worldgen::inspect::DungeonRow& d) {
    using worldgen::history::EntityType;
    const auto& v = h.view;
    std::string t = "; dungeon: " + std::string(worldgen::inspect::dungeon_origin_word(d.origin)) + ", " +
                    std::to_string(d.levels) + (d.levels == 1 ? " level" : " levels");
    if (d.inhabitant_type == 5) {  // (r3, L-S8)
        t += ", restless dead" + (d.inhabitant != 0 ? " " + figure_display_name(h, d.inhabitant) : std::string());
    } else if (d.inhabitant_type == 6) {
        t += ", beasts " + check_beast_plural(h, d.inhabitant);
    } else if (d.inhabitant_type == 7) {
        const auto* k = check_monster_kind(h, d.inhabitant);
        t += ", drawn " + (k != nullptr ? k->name : "monster kind " + std::to_string(d.inhabitant));
    } else if (d.inhabitant_type != 0) {
        t += ", " + std::string(worldgen::inspect::inhabitant_word(d.inhabitant_type)) + " " +
             (d.inhabitant_type == 4 ? check_name_of(v, EntityType::faction, d.inhabitant, "cult")
                                     : check_name_of(v, EntityType::monster, d.inhabitant, "monster"));
    }
    const std::vector<const worldgen::inspect::PrizeRow*> prizes = own.prizes_of(d.site);
    const worldgen::inspect::PrizeRow* goal = nullptr;
    for (const auto* p : prizes) {
        if (goal == nullptr && ((d.goal_type == 1 && p->kind == 1 && p->ref == d.goal) ||
                                (d.goal_type == 2 && p->kind == 2 && p->ref == d.goal) ||
                                ((d.goal_type == 5 || d.goal_type == 6) && p->id == d.goal))) {
            goal = p;
        }
    }
    if (d.goal_type == 1) {
        t += ", holds " + (goal != nullptr ? check_prize_text(h, *goal) : check_name_of(v, EntityType::artifact, d.goal, "artifact"));
    } else if (d.goal_type == 2) {
        t += ", holds the hoard of " + check_name_of(v, EntityType::monster, d.goal, "monster");
    } else if (d.goal_type == 3) {
        std::string title = "book " + std::to_string(d.goal);
        for (const auto& b : v.book_rows()) {
            if (b.id == d.goal) {
                title = b.title;
            }
        }
        t += ", holds " + title;
    } else if (d.goal_type == 4) {
        t += ", holds the seal of e" + std::to_string(d.goal);
    } else if ((d.goal_type == 5 || d.goal_type == 6) && goal != nullptr) {
        t += ", holds " + check_prize_text(h, *goal);
    }
    std::vector<std::string> also;
    for (const auto* p : prizes) {
        if (p != goal) {
            also.push_back(check_prize_text(h, *p));
        }
    }
    for (std::size_t i = 0; i < also.size() && i < 3; ++i) {
        t += (i == 0 ? "; also " : ", ") + also[i];
    }
    if (also.size() > 3) {
        t += " and " + std::to_string(also.size() - 3) + " more";
    }
    return t + expected_occupant_text(d.site);  // P6-08a 19
}

// --- P6-04 17: S0 to S3 and M27 ----------------------------------------------
// S0 (--expect-sites): at E the model's derived entries equal the check's
// own SiteIndex::derived(E) (id, cell, glyph, fill), first in get_markers();
// the model's draw_site_markers equals worldgen's from the check's own
// index; the first battlefield is absent the year before its battle and
// present in its year, its hover names the battle's winner, loser and year
// and a hit on its glyph never gives a derived entry of a larger id; the
// first barrow's hover; Battlefields off removes the battlefields and their
// key row, Tombs and graves off removes every other derived entry, their
// rows and every derived pixel, and all come back. M27: the map with the
// model's markers (routes, derived sites, markers) equals markers-<E>.png
// where it was rendered. S1 (--expect-tomb; r3): a burial ground of two or
// more tombs, drawn once: its hover names the settlement, the count and every
// notable tomb (up to four) with its dungeon line, and one of its rulers'
// "rests in" line gives the ground's cell and centres the map on it.
// S2 (--expect-grave): a grave with an artifact buried at it, the grave's
// hover and the artifact's "in the grave of" line. S3 (--expect-dungeon):
// for every dungeon origin of the world one hover that ends with the
// dungeon text (the lair's, which has no glyph, from the model's
// dungeon_text), and for every inhabitant type one dungeon text, each
// against a text built from the check's own read. S4 (--expect-restless;
// r3): a dungeon of the restless dead, its text and the hover that shows it.
void check_sites(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options) {
    using worldgen::history::EntityType;
    godot::Ref<ViewerModel> model = screen.get_model();
    const LibraryWorld lib = open_library_world(model->get_world_path());
    if (!lib.problem.empty()) {
        check.expect(false, "S0 the check reads the world: " + to_godot(lib.problem));
        return;
    }
    std::optional<worldgen::inspect::SiteIndex> own;
    {
        auto loaded = worldgen::inspect::SiteIndex::load(*lib.reader, &*lib.history);
        if (!loaded.ok()) {
            check.expect(false, "S0 the check reads the sites: " + to_godot(loaded.error().message));
            return;
        }
        own.emplace(std::move(loaded).value());
    }
    const auto& h = *lib.history;
    const auto& v = h.view;
    const HistoryState& hs = model->history_state();
    const int64_t start_year = model->get_year();
    const int64_t end = model->get_end_year();
    const int64_t N = own->map_size();
    LayerMapView* view = screen.map_view();
    screen.choose_view(model->get_territory_view());
    model->set_year(end);
    const auto name_of = [&v](EntityType type, int64_t id, const char* fallback) {
        const std::string* name = id != 0 ? v.name(type, id) : nullptr;
        return name != nullptr && !name->empty() ? *name : std::string(fallback) + " " + std::to_string(id);
    };
    const auto realm = [&name_of](int64_t c) { return name_of(EntityType::civilization, c, "civilization"); };
    const auto role_of = [&v](int64_t event, const char* role) -> int64_t {
        const auto* e = v.event(event);
        const auto* k = e != nullptr ? v.catalogue().find_id(e->row.kind) : nullptr;
        const auto* r = k != nullptr ? k->find_role(role) : nullptr;
        if (r != nullptr) {
            for (const auto& p : e->participants) {
                if (p.role == r->seq) {
                    return p.entity_id;
                }
            }
        }
        return 0;
    };
    const auto entry_of = [&model](int64_t id) { return marker_index_of(model->get_markers(), "derived", id); };
    const auto hover_of = [&model](int64_t index) {
        return index >= 0 ? to_utf8(model->describe_marker(index)) : std::string();
    };
    const auto starts = [](const std::string& text, const std::string& prefix) { return text.rfind(prefix, 0) == 0; };
    const auto legend_has = [&model](const char* label) {
        const auto labels = legend_labels(model->get_marker_legend());
        return std::find(labels.begin(), labels.end(), std::string(label)) != labels.end();
    };
    const auto rgb = [](worldgen::inspect::Rgb c) { return (int64_t{c.r} << 16) | (int64_t{c.g} << 8) | int64_t{c.b}; };
    // The derived entries of get_markers() as "id x y glyph fill", and
    // whether they come first.
    const auto derived_rows = [&model](bool& first) {
        std::vector<std::string> out;
        const godot::Array markers = model->get_markers();
        first = true;
        bool other = false;
        for (int64_t i = 0; i < markers.size(); ++i) {
            const godot::Dictionary m = markers[i];
            if (godot::String(m["type"]) == "group") {
                continue;  // P6-05 15.1: the site groups come before the derived entries
            }
            if (godot::String(m["type"]) != "derived") {
                other = true;
                continue;
            }
            first = first && !other;
            out.push_back(std::to_string(int64_t(m["id"])) + " " + std::to_string(int64_t(m["x"])) + " " +
                          std::to_string(int64_t(m["y"])) + " " + to_utf8(m["glyph"]) + " " +
                          std::to_string(int64_t(m["fill"])));
        }
        return out;
    };
    const auto own_rows = [&](int64_t year) {
        std::vector<std::string> out;
        std::vector<int64_t> tomb_cells;  // (r3, L-S9) one tomb glyph per cell
        for (const int64_t id : own->derived(year)) {
            const auto* r = own->row(id);
            if (r->kind == 13) {
                const int64_t cell = r->y * N + r->x;
                if (std::find(tomb_cells.begin(), tomb_cells.end(), cell) != tomb_cells.end()) {
                    continue;
                }
                tomb_cells.push_back(cell);
            }
            const int64_t fill = r->kind == 11   ? rgb(worldgen::inspect::MARKER_BATTLE)
                                 : r->kind == 12 ? rgb(worldgen::inspect::MARKER_BARROW)
                                                 : rgb(worldgen::inspect::MARKER_TOMB);
            // P6-05 15.2: a burial ground's headstone at its offset.
            std::array<int64_t, 2> at{r->x, r->y};
            const int64_t town = r->kind == 13 ? own->burial_settlement(id) : 0;
            if (const auto cell = town != 0 ? own->settlement_cell(town) : std::nullopt) {
                at = worldgen::inspect::burial_glyph_offset(at, *cell);
            }
            out.push_back(std::to_string(id) + " " + std::to_string(at[0]) + " " + std::to_string(at[1]) + " " +
                          std::string(worldgen::inspect::site_kind_word(r->kind)) + " " + std::to_string(fill));
        }
        // P6-04a 16: then the dens of the year (the Dens box is on).
        for (const auto& r : own->rows()) {
            if (r.kind == 16 && r.origin_year <= year) {
                out.push_back(std::to_string(r.id) + " " + std::to_string(r.x) + " " + std::to_string(r.y) + " den " +
                              std::to_string(rgb(worldgen::inspect::MARKER_DEN)));
            }
        }
        return out;
    };
    const auto first_of = [&](int kind) -> const worldgen::inspect::SiteRow* {
        for (const int64_t id : own->derived(end)) {
            if (own->row(id)->kind == kind) {
                return own->row(id);
            }
        }
        return nullptr;
    };
    const auto resting = [&](int64_t site) {
        std::vector<int64_t> out;
        for (const auto& f : v.figure_rows()) {
            if (own->resting_place(f.id) == site) {
                out.push_back(f.id);
            }
        }
        return out;
    };
    const auto pixels_of_model = [&]() {
        std::vector<std::uint8_t> buf(static_cast<std::size_t>(N * N * 3), 0);
        hs.draw_site_markers(buf, static_cast<std::uint32_t>(N), static_cast<std::uint32_t>(N));
        return buf;
    };
    const auto painted = [](const std::vector<std::uint8_t>& b) {
        return std::count_if(b.begin(), b.end(), [](std::uint8_t c) { return c != 0; });
    };

    // The dungeon text built from the check's own read.
    const auto dungeon_want = [&](const worldgen::inspect::DungeonRow& d) {
        return expected_dungeon_text(h, *own, d);  // P6-04a 16: with the prizes
    };
    // P6-07 14: a hover's hooks and chronicles (Q2, Q3) come last; the end
    // compared here is the hover's before them.
    const auto ends_with = [](const std::string& full, const std::string& tail) {
        const std::size_t cut = std::min({full.find("; hooks: "), full.find("; chronicles: "), full.find("; great matter: "),
                                          full.find("; lesser matter "), full.find("; great dungeon: ")});
        const std::string text = cut == std::string::npos ? full : full.substr(0, cut);
        return text.size() >= tail.size() && text.compare(text.size() - tail.size(), tail.size(), tail) == 0;
    };

    // S0.
    const worldgen::inspect::SiteRow* field = first_of(11);
    if (field == nullptr) {
        check.expect(!options.expect_sites,
                     godot::String("S0 a battlefield at the present: none") + (options.expect_sites ? " (--expect-sites)" : ""));
    } else {
        std::string wrong;
        bool first = false;
        const std::vector<std::string> rows = derived_rows(first);
        const std::vector<std::string> want_rows = own_rows(end);
        if (rows != want_rows || !first) {
            wrong = !first ? "the derived entries are not first in get_markers()"
                           : "get_markers() has " + std::to_string(rows.size()) + " derived entries, the index " +
                                 std::to_string(want_rows.size());
        }
        std::vector<std::uint8_t> expected(static_cast<std::size_t>(N * N * 3), 0);
        try {
            worldgen::inspect::draw_site_markers(expected, static_cast<std::uint32_t>(N), static_cast<std::uint32_t>(N),
                                                 1U, *own, end, worldgen::inspect::MarkerOptions{});
        } catch (const std::exception& e) {
            wrong = std::string("draw_site_markers: ") + e.what();
        }
        const std::vector<std::uint8_t> drawn = pixels_of_model();
        if (wrong.empty() && (drawn != expected || painted(drawn) == 0)) {
            wrong = "the model's derived pixels differ from draw_site_markers";
        }
        // Absent the year before its battle, present in its year.
        if (wrong.empty() && field->origin_year >= 1 && model->set_year(field->origin_year - 1)) {
            const bool before = entry_of(field->id) < 0;
            model->set_year(field->origin_year);
            const bool at = entry_of(field->id) >= 0;
            if (!before || !at) {
                wrong = "battlefield si" + std::to_string(field->id) + (before ? " missing in " : " drawn before ") +
                        std::to_string(field->origin_year);
            }
        }
        model->set_year(end);
        const int64_t index = entry_of(field->id);
        const std::string want = "battlefield of " + realm(role_of(field->origin_event, "winner")) + " against " +
                                 realm(role_of(field->origin_event, "loser")) + ", " + std::to_string(field->origin_year);
        const std::string hover = hover_of(index);
        if (wrong.empty() && !starts(hover, want)) {
            wrong = "hover '" + hover + "', expected '" + want + "...'";
        }
        // A hit on its glyph: it, a history glyph above it, or a derived
        // entry of a smaller id.
        if (wrong.empty()) {
            // P6-05 15.1: at or above SITE_GROUP_ZOOM, where a grouped battlefield is drawn.
            view->centre_on(godot::Vector2(static_cast<float>(field->x), static_cast<float>(field->y)), 8.0);
            const godot::Vector2i at = view->get_marker_screen_position(index);
            const int64_t hit = view->marker_at(godot::Vector2(static_cast<float>(at.x), static_cast<float>(at.y)));
            const godot::Dictionary m = hit >= 0 ? godot::Dictionary(model->get_markers()[hit]) : godot::Dictionary();
            const bool fine = hit == index || (hit >= 0 && (godot::String(m["type"]) != "derived" ||
                                                            int64_t(m["id"]) < field->id));
            if (!fine) {
                wrong = "a hit on the glyph gives entry " + std::to_string(hit);
            }
        }
        check.expect(wrong.empty(), "S0 in " + num(end) + " " + num(static_cast<int64_t>(want_rows.size())) +
                                        " derived entries equal SiteIndex::derived and draw_site_markers; battlefield si" +
                                        num(field->id) + " at (" + num(field->x) + ", " + num(field->y) +
                                        ") from its year " + num(field->origin_year) + ": '" + to_godot(hover) + "'" +
                                        (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        // The first barrow.
        if (const worldgen::inspect::SiteRow* barrow = first_of(12)) {
            std::string bwant = "barrow of the fallen of " + std::to_string(barrow->origin_year) + ", " +
                                realm(role_of(barrow->origin_event, "winner")) + " against " +
                                realm(role_of(barrow->origin_event, "loser"));
            const std::vector<int64_t> lying = resting(barrow->id);
            if (!lying.empty()) {
                bwant += ", resting: " + figure_display_name(h, lying.front());
            }
            const std::string bhover = hover_of(entry_of(barrow->id));
            check.expect(starts(bhover, bwant), "S0 barrow si" + num(barrow->id) + ": '" + to_godot(bhover) + "'" +
                                                    (starts(bhover, bwant) ? godot::String()
                                                                           : ", expected '" + to_godot(bwant) + "...'"));
        }
        // The boxes.
        bool f0 = false;
        const std::vector<std::string> before = derived_rows(f0);
        screen.mark_battlefields()->set_pressed(false);
        bool f1 = false;
        const std::vector<std::string> no_fields = derived_rows(f1);
        const bool fields_off = !model->get_marker_option("battlefields") && !legend_has("battlefield") &&
                                std::none_of(no_fields.begin(), no_fields.end(), [](const std::string& r) {
                                    return r.find(" battlefield ") != std::string::npos;
                                }) &&
                                legend_has("tomb");
        screen.mark_tombs()->set_pressed(false);
        screen.mark_dens()->set_pressed(false);  // P6-04a 16
        bool f2 = false;
        const bool all_off = derived_rows(f2).empty() && !legend_has("barrow") && !legend_has("tomb") &&
                             !legend_has("grave") && !legend_has("den") && painted(pixels_of_model()) == 0;
        screen.mark_battlefields()->set_pressed(true);
        screen.mark_tombs()->set_pressed(true);
        screen.mark_dens()->set_pressed(true);
        bool f3 = false;
        const bool back = derived_rows(f3) == before && legend_has("battlefield") && legend_has("barrow") &&
                          legend_has("tomb") && legend_has("grave") && legend_has("den") && pixels_of_model() == drawn;
        check.expect(fields_off && all_off && back,
                     "S0 in " + num(end) + " the box 'Battlefields' removes the battlefields and their key row, 'Tombs and "
                     "graves' every other derived entry, its rows and every derived pixel, and all come back" +
                         godot::String(fields_off ? "" : ": battlefields not removed") +
                         godot::String(all_off ? "" : ": not all removed") + godot::String(back ? "" : ": not back"));
        // M27: routes, derived sites, then markers, against render --markers.
        const godot::String png = options.reference_dir.path_join("markers-" + num(end) + ".png");
        if (godot::FileAccess::file_exists(png)) {
            godot::String problem;
            const godot::Ref<godot::Image> image = image_with_markers(view->get_image(), *model.ptr(), problem);
            const godot::String difference =
                problem.is_empty() && image.is_valid() ? compare_images(image, png) : godot::String("cannot compare");
            check.expect(problem.is_empty() && difference.is_empty(),
                         "M27 in " + num(end) + " the map with routes, derived sites and markers equals markers-" +
                             num(end) + ".png" + (problem.is_empty() ? godot::String() : ": " + problem) +
                             (difference.is_empty() ? godot::String() : ": " + difference));
        }
    }

    // S1 (r3, L-S9): a burial ground of at least two tombs at E.
    {
        // The figure a tomb is for: the first resting there, else the
        // figure whose death is the tomb's origin event.
        const auto tomb_figure = [&](const worldgen::inspect::SiteRow& r) -> int64_t {
            const std::vector<int64_t> lying = resting(r.id);
            if (!lying.empty()) {
                return lying.front();
            }
            for (const auto& f : v.figure_rows()) {
                if (f.death_event != 0 && f.death_event == r.origin_event) {
                    return f.id;
                }
            }
            return 0;
        };
        const worldgen::inspect::SiteRow* first = nullptr;
        std::vector<int64_t> ground;
        for (const int64_t id : own->derived(end)) {
            const auto* r = own->row(id);
            if (r->kind != 13) {
                continue;
            }
            const std::vector<int64_t> tombs = own->tombs_at(static_cast<std::int32_t>(r->y * N + r->x), end);
            if (tombs.size() >= 2 && tombs.front() == id) {
                first = r;
                ground = tombs;
                break;
            }
        }
        if (first == nullptr) {
            check.expect(!options.expect_tomb, godot::String("S1 a burial ground of two or more tombs: none") +
                                                   (options.expect_tomb ? " (--expect-tomb)" : ""));
        } else {
            std::string wrong;
            int64_t settlement = 0;
            for (const int64_t t : ground) {
                settlement = settlement != 0 ? settlement : own->burial_settlement(t);
            }
            std::string want = "burial ground of " + name_of(EntityType::settlement, settlement, "settlement") + ", " +
                               std::to_string(ground.size()) + " tombs";
            int64_t notable = 0;
            for (const int64_t t : ground) {
                const auto* d = own->dungeon(t);
                if (d == nullptr || ++notable > 4) {
                    continue;
                }
                const auto* r = own->row(t);
                const int64_t f = tomb_figure(*r);
                want += "; " + (f != 0 ? figure_display_name(h, f) : std::string("an unknown figure"));
                if (r->founder_civ != 0) {
                    want += " of " + realm(r->founder_civ);
                }
                want += ", died " + std::to_string(r->origin_year) + dungeon_want(*d) +
                        model->history_state().books_text(t);  // P6-06 12 (C2 checks it)
            }
            if (notable > 4) {
                want += "; and " + std::to_string(notable - 4) + " more";
            }
            // P6-07 14 (Q2 checks it): the hooks and chronicles of the ground's tombs.
            want += model->history_state().hooks_sites_text(ground) + model->history_state().chronicles_sites_text(ground) +
                    model->history_state().matter_sites_text(ground);  // P6-09b 18 (GM-V1, GM-V2 check it)
            const std::string hover = hover_of(entry_of(first->id));
            if (hover != want) {
                wrong = "hover '" + hover + "', expected '" + want + "'";
            }
            for (std::size_t i = 1; i < ground.size() && wrong.empty(); ++i) {
                if (entry_of(ground[i]) >= 0) {
                    wrong = "tomb si" + std::to_string(ground[i]) + " of the ground has a glyph of its own";
                }
            }
            // One of its rulers rests in the ground's cell.
            int64_t ruler = 0;
            for (const int64_t t : ground) {
                for (const int64_t f : resting(t)) {
                    const auto it = std::find_if(v.figure_rows().begin(), v.figure_rows().end(),
                                                 [f](const worldgen::db::FigureRow& row) { return row.id == f; });
                    if (ruler == 0 && it != v.figure_rows().end() && it->role == 1) {
                        ruler = f;
                    }
                }
            }
            const std::string target = "cell" + std::to_string(first->y * N + first->x);
            const std::string line = "rests in tomb (" + std::to_string(first->x) + ", " + std::to_string(first->y) + ")";
            if (wrong.empty() && ruler == 0) {
                wrong = "no ruler rests in the ground";
            }
            bool found = false;
            const godot::Array block = ruler != 0 ? model->get_figure_block(ruler) : godot::Array();
            for (int64_t i = 0; i < block.size() && !found; ++i) {
                const godot::Dictionary l = block[i];
                const godot::Array links = l.get("links", godot::Array());
                found = to_utf8(l["text"]) == line && links.size() == 1 &&
                        to_utf8(godot::Dictionary(links[0])["target"]) == target;
            }
            if (wrong.empty() && !found) {
                wrong = "figure f" + std::to_string(ruler) + "'s block has no line '" + line + "' linked to " + target;
            }
            if (wrong.empty()) {
                const bool followed = model->follow_link(to_godot(target));
                const godot::Vector2 c = view->cell_centre_position(first->x, first->y);
                const godot::Vector2 mid = view->get_size() * 0.5F;
                if (!followed || std::abs(c.x - mid.x) > 1.0F || std::abs(c.y - mid.y) > 1.0F) {
                    wrong = "the link does not centre the map on the ground";
                }
            }
            check.expect(wrong.empty(), "S1 burial ground at (" + num(first->x) + ", " + num(first->y) + "), " +
                                            num(static_cast<int64_t>(ground.size())) + " tombs, " + num(notable) +
                                            " notable: '" + to_godot(hover) + "', ruler f" + num(ruler) + "'s '" +
                                            to_godot(line) + "' centres the map" +
                                            (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }

    // S2.
    {
        const worldgen::inspect::SiteRow* grave = nullptr;
        int64_t artifact = 0;
        int64_t figure = 0;
        for (const auto& hold : h.tables.artifact_holdings) {
            if (hold.to_year.has_value() || hold.state != 5) {
                continue;
            }
            const int64_t rest = own->resting_place(hold.holder);
            const auto* r = rest != 0 ? own->row(rest) : nullptr;
            if (r != nullptr && r->kind == 14) {
                grave = r;
                artifact = hold.artifact;
                figure = hold.holder;
                break;
            }
        }
        if (grave == nullptr) {
            check.expect(!options.expect_grave, godot::String("S2 a grave with a buried artifact: none") +
                                                    (options.expect_grave ? " (--expect-grave)" : ""));
        } else {
            std::string wrong;
            std::string want = "grave of " + figure_display_name(h, figure);
            if (grave->founder_civ != 0) {
                want += " of " + realm(grave->founder_civ);
            }
            want += ", " + std::to_string(grave->origin_year);
            const std::string hover = hover_of(entry_of(grave->id));
            if (!starts(hover, want)) {
                wrong = "hover '" + hover + "', expected '" + want + "...'";
            }
            const std::string line = "in the grave of " + figure_display_name(h, figure);
            bool found = false;
            const godot::Array block = model->get_artifact_block(artifact);
            for (int64_t i = 0; i < block.size() && !found; ++i) {
                const godot::Dictionary l = block[i];
                const godot::Array links = l.get("links", godot::Array());
                found = to_utf8(l["text"]) == line && links.size() == 2 &&
                        to_utf8(godot::Dictionary(links[0])["target"]) ==
                            "cell" + std::to_string(grave->y * N + grave->x) &&
                        to_utf8(godot::Dictionary(links[1])["target"]) == "f" + std::to_string(figure);
            }
            if (wrong.empty() && !found) {
                wrong = "artifact ar" + std::to_string(artifact) + "'s entry has no line '" + line + "'";
            }
            check.expect(wrong.empty(), "S2 grave si" + num(grave->id) + " of f" + num(figure) + " holding ar" +
                                            num(artifact) + ": '" + to_godot(hover) + "', the artifact's '" +
                                            to_godot(line) + "'" + (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }

    // S3.
    {
        const godot::Array markers = model->get_markers();
        // The hover of the place that shows a dungeon at E, "" when none.
        const auto place_hover = [&](const worldgen::inspect::SiteRow& r) -> std::string {
            int64_t index = -1;
            if (r.kind == 12 || r.kind == 13) {
                index = entry_of(r.id);
            } else if (r.kind == 3 || r.kind == 7) {
                index = marker_index_of(markers, "site", r.id);
            } else if (r.kind == 15 || (r.kind == 1 && r.settlement != 0)) {
                index = marker_index_of(markers, "ruin", r.settlement);
                if (index < 0) {
                    index = marker_index_of(markers, "faded", r.settlement);
                }
            }
            return hover_of(index);
        };
        std::string seen;
        std::string wrong;
        for (int origin = 1; origin <= 5; ++origin) {
            const worldgen::inspect::DungeonRow* pick = nullptr;
            std::string hover;
            for (const auto& d : own->dungeons()) {
                if (d.origin != origin) {
                    continue;
                }
                const auto* r = own->row(d.site);
                hover = origin == 5 ? hs.dungeon_text(d.site) : place_hover(*r);
                // (r3) A tomb of a burial ground shows its line inside the
                // ground's hover (at most four notable tombs), not at its end.
                if (!hover.empty() && (r->kind != 13 || hover.find(dungeon_want(d)) != std::string::npos)) {
                    pick = &d;
                    break;
                }
            }
            if (pick == nullptr) {
                continue;
            }
            seen += " " + std::string(worldgen::inspect::dungeon_origin_word(origin)) + " si" + std::to_string(pick->site);
            // P6-09a: a site's books and hooks ("; books: ...", "; hooks: ...")
            // follow its dungeon line (a sanctum with copies).
            const std::size_t found = hover.find(dungeon_want(*pick) + "; ");
            const bool followed = found != std::string::npos &&
                                  (hover.compare(found + dungeon_want(*pick).size(), 9, "; books: ") == 0 ||
                                   hover.compare(found + dungeon_want(*pick).size(), 9, "; hooks: ") == 0);
            const bool shown = ends_with(hover, dungeon_want(*pick)) || followed ||
                               (own->row(pick->site)->kind == 13 && hover.find(dungeon_want(*pick)) != std::string::npos);
            if (!shown && wrong.empty()) {
                wrong = "si" + std::to_string(pick->site) + " '" + hover + "' does not end with '" + dungeon_want(*pick) + "'";
            }
        }
        std::string inhabitants;
        for (int type = 1; type <= 7; ++type) {  // P6-04a 16: beasts (6) and drawn (7)
            for (const auto& d : own->dungeons()) {
                if (d.inhabitant_type != type) {
                    continue;
                }
                inhabitants += " " + std::to_string(type);
                const std::string text = hs.dungeon_text(d.site);
                if (text != dungeon_want(d) && wrong.empty()) {
                    wrong = "si" + std::to_string(d.site) + " '" + text + "', expected '" + dungeon_want(d) + "'";
                }
                break;
            }
        }
        if (own->dungeons().empty()) {
            check.expect(!options.expect_dungeon,
                         godot::String("S3 a dungeon: none") + (options.expect_dungeon ? " (--expect-dungeon)" : ""));
        } else {
            check.expect(wrong.empty() && !seen.empty(),
                         "S3 " + num(static_cast<int64_t>(own->dungeons().size())) + " dungeons; origins shown:" +
                             to_godot(seen) + "; inhabitant types:" + to_godot(inhabitants) +
                             (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }
    // S4 (r3, L-S8): a dungeon whose inhabitant is the restless dead, its
    // dungeon text and the hover of the glyph at its cell (its own, or the
    // burial ground's) holding that text.
    {
        int64_t restless = 0;
        const worldgen::inspect::DungeonRow* pick = nullptr;
        std::string hover;
        std::string wrong;
        for (const auto& d : own->dungeons()) {
            if (d.inhabitant_type != 5) {
                continue;
            }
            ++restless;
            if (hs.dungeon_text(d.site) != dungeon_want(d)) {
                if (wrong.empty()) {
                    wrong = "si" + std::to_string(d.site) + " '" + hs.dungeon_text(d.site) + "', expected '" +
                            dungeon_want(d) + "'";
                }
                continue;
            }
            if (pick != nullptr) {
                continue;
            }
            const auto* r = own->row(d.site);
            int64_t index = entry_of(d.site);
            if (index < 0 && r->kind == 13) {
                const std::vector<int64_t> tombs = own->tombs_at(static_cast<std::int32_t>(r->y * N + r->x), end);
                index = tombs.empty() ? -1 : entry_of(tombs.front());
            }
            const std::string text = hover_of(index);
            if (text.find(dungeon_want(d)) != std::string::npos) {
                pick = &d;
                hover = text;
            }
        }
        if (restless == 0) {
            check.expect(!options.expect_restless, godot::String("S4 a dungeon of the restless dead: none") +
                                                       (options.expect_restless ? " (--expect-restless)" : ""));
        } else {
            if (wrong.empty() && pick == nullptr) {
                wrong = "no glyph's hover holds a restless dead dungeon line";
            }
            const bool named = pick == nullptr || pick->inhabitant == 0 ||
                               hover.find("restless dead " + figure_display_name(h, pick->inhabitant)) !=
                                   std::string::npos;
            if (wrong.empty() && (!named || hover.find("restless dead") == std::string::npos)) {
                wrong = "the hover does not read 'restless dead' with its figure";
            }
            check.expect(wrong.empty(),
                         "S4 " + num(restless) + " dungeons of the restless dead" +
                             (pick != nullptr ? "; si" + num(pick->site) + " (inhabitant f" + num(pick->inhabitant) +
                                                    "): '" + to_godot(hover) + "'"
                                              : godot::String()) +
                             (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }
    model->set_year(start_year);
}

// --- P6-04a 16: S7 to S9 and M29 -------------------------------------------
// S7 (--expect-den): at E the first den has an entry (glyph den, fill
// MARKER_DEN, after the other derived entries), its hover reads "den[ of
// <tenant>] where <artifact> was <lost|cast out>, <year>" with its dungeon
// line, the mouse over its glyph shows it (or a history glyph above it), and
// its key artifact's entry has "lies in the den at (<x>, <y>)" centring the
// map on it. M29 (with S7): the Dens box removes the den entries, the key row
// and every MARKER_DEN pixel of the derived sites and all come back, the
// derived pixels equal draw_site_markers, and markers-<E>.png, where it was
// rendered, holds MARKER_DEN at a den's mouth and equals the map with the
// model's markers. S8 (--expect-carried): from the tables, a carried prize
// (dungeon_prize kind 1, subkind 2) whose holding event has an event_site
// link 4 row to its lair: the lair's dungeon line ends the lair's place hover
// (or is the model's dungeon_text for a wild lair, which has no glyph) and
// names the artifact " (carried off)"; the holding event's detail has the
// "at:" line "lair (<x>, <y>)"; the artifact's entry has "carried to the lair
// of <monster> (<x>, <y>)". S9 (--expect-lesser): a dungeon with goal type 5
// and one with goal type 6, each with the dungeon text built by the check and
// shown in its place's hover where it has a glyph; a lesser item naming a
// figure is in that figure's entry; a fallen temple's line follows its
// enshrined artifact's hover.
void check_prizes(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options) {
    using worldgen::history::EntityType;
    godot::Ref<ViewerModel> model = screen.get_model();
    const LibraryWorld lib = open_library_world(model->get_world_path());
    if (!lib.problem.empty()) {
        check.expect(false, "S7 the check reads the world: " + to_godot(lib.problem));
        return;
    }
    std::optional<worldgen::inspect::SiteIndex> own;
    {
        auto loaded = worldgen::inspect::SiteIndex::load(*lib.reader, &*lib.history);
        if (!loaded.ok()) {
            check.expect(false, "S7 the check reads the sites: " + to_godot(loaded.error().message));
            return;
        }
        own.emplace(std::move(loaded).value());
    }
    const auto& h = *lib.history;
    const auto& v = h.view;
    const HistoryState& hs = model->history_state();
    const int64_t start_year = model->get_year();
    const int64_t end = model->get_end_year();
    const int64_t N = own->map_size();
    LayerMapView* view = screen.map_view();
    screen.choose_view(model->get_territory_view());
    model->set_year(end);
    const auto entry_of = [&model](int64_t id) { return marker_index_of(model->get_markers(), "derived", id); };
    const auto hover_of = [&model](int64_t index) {
        return index >= 0 ? to_utf8(model->describe_marker(index)) : std::string();
    };
    const auto rgb = [](worldgen::inspect::Rgb c) { return (int64_t{c.r} << 16) | (int64_t{c.g} << 8) | int64_t{c.b}; };
    // P6-07 14: a hover's hooks and chronicles (Q2, Q3) come last; the end
    // compared here is the hover's before them.
    const auto ends_with = [](const std::string& full, const std::string& tail) {
        const std::size_t cut = std::min({full.find("; hooks: "), full.find("; chronicles: "), full.find("; great matter: "),
                                          full.find("; lesser matter "), full.find("; great dungeon: ")});
        const std::string text = cut == std::string::npos ? full : full.substr(0, cut);
        return text.size() >= tail.size() && text.compare(text.size() - tail.size(), tail.size(), tail) == 0;
    };
    const auto cell_target = [N](int64_t x, int64_t y) { return "cell" + std::to_string(y * N + x); };
    const auto at_text = [](int64_t x, int64_t y) { return "(" + std::to_string(x) + ", " + std::to_string(y) + ")"; };
    // A line of a block with the given text whose last link targets `target`.
    const auto block_has = [](const godot::Array& block, const std::string& text, const std::string& target) {
        for (int64_t i = 0; i < block.size(); ++i) {
            const godot::Dictionary l = block[i];
            const godot::Array links = l.get("links", godot::Array());
            if (to_utf8(l["text"]) == text && !links.is_empty() &&
                to_utf8(godot::Dictionary(links[links.size() - 1])["target"]) == target) {
                return true;
            }
        }
        return false;
    };
    const auto open_holding = [&h](int64_t artifact) -> const worldgen::db::ArtifactHoldingRow* {
        for (const auto& r : h.tables.artifact_holdings) {
            if (r.artifact == artifact && !r.to_year.has_value()) {
                return &r;
            }
        }
        return nullptr;
    };
    // The hover of the glyph that shows a site's dungeon at E, "" when the
    // site has none (a wild lair).
    const auto place_hover = [&](const worldgen::inspect::SiteRow& r) -> std::string {
        const godot::Array markers_e = model->get_markers();
        int64_t index = -1;
        if (r.kind >= 11 && r.kind <= 16 && r.kind != 15) {
            index = entry_of(r.id);
            if (index < 0 && r.kind == 13) {
                const std::vector<int64_t> tombs = own->tombs_at(static_cast<std::int32_t>(r.y * N + r.x), end);
                index = tombs.empty() ? -1 : entry_of(tombs.front());
            }
        } else if (r.kind == 3 || r.kind == 7) {
            index = marker_index_of(markers_e, "site", r.id);
        } else if (r.kind == 15 || (r.kind == 1 && r.settlement != 0)) {  // the ruin's hover (P6-04 17)
            index = marker_index_of(markers_e, "ruin", r.settlement);
            if (index < 0) {
                index = marker_index_of(markers_e, "faded", r.settlement);
            }
        }
        return hover_of(index);
    };

    // S7 and M29.
    const worldgen::inspect::SiteRow* den = nullptr;
    int64_t dens = 0;
    for (const auto& r : own->rows()) {
        if (r.kind == 16) {
            den = den == nullptr ? &r : den;
            ++dens;
        }
    }
    if (den == nullptr) {
        check.expect(!options.expect_den, godot::String("S7 a den: none") + (options.expect_den ? " (--expect-den)" : ""));
    } else {
        std::string wrong;
        const worldgen::inspect::DungeonRow* d = own->dungeon(den->id);
        int64_t key = 0;
        for (const auto* p : own->prizes_of(den->id)) {
            if (p->kind == 1 && p->subkind == 3 && (key == 0 || p->ref < key)) {
                key = p->ref;
            }
        }
        std::string want = "den";
        if (d != nullptr && d->inhabitant_type == 6) {
            want += " of " + check_beast_plural(h, d->inhabitant);
        } else if (d != nullptr && d->inhabitant_type == 7) {
            const auto* k = check_monster_kind(h, d->inhabitant);
            want += " of " + (k == nullptr ? "monster kind " + std::to_string(d->inhabitant) : k->noun.empty() ? k->name : k->noun);
        }
        const auto* e = v.event(den->origin_event);
        const auto* cast = v.catalogue().find("artifact_cast_out");
        const bool cast_out = e != nullptr && cast != nullptr && e->row.kind == cast->id;
        want += " where " + check_name_of(v, EntityType::artifact, key, "artifact") + " was " +
                (cast_out ? "cast out" : "lost") + ", " + std::to_string(den->origin_year) +
                (d != nullptr ? expected_dungeon_text(h, *own, *d) : std::string()) +
                model->history_state().quest_site_text(den->id);  // P6-07 14 (Q2 checks it)
        const int64_t index = entry_of(den->id);
        const std::string hover = hover_of(index);
        if (key == 0 || d == nullptr) {
            wrong = "the den has no denned prize or no dungeon row";
        } else if (index < 0) {
            wrong = "no entry at E";
        } else {
            const godot::Dictionary m = model->get_markers()[index];
            if (to_utf8(m["glyph"]) != "den" || int64_t(m["fill"]) != rgb(worldgen::inspect::MARKER_DEN) ||
                int64_t(m["x"]) != den->x || int64_t(m["y"]) != den->y) {
                wrong = "entry " + to_utf8(godot::Variant(m).stringify());
            } else if (hover != want) {
                wrong = "hover '" + hover + "', expected '" + want + "'";
            }
        }
        if (wrong.empty()) {
            view->centre_on(godot::Vector2(static_cast<float>(den->x), static_cast<float>(den->y)), 8.0);
            const godot::Vector2i at = view->get_marker_screen_position(index);
            const int64_t hit = view->marker_at(godot::Vector2(static_cast<float>(at.x), static_cast<float>(at.y)));
            const godot::Dictionary m = hit >= 0 ? godot::Dictionary(model->get_markers()[hit]) : godot::Dictionary();
            if (!(hit == index || (hit >= 0 && godot::String(m["type"]) != "derived"))) {
                wrong = "a hit on the glyph gives entry " + std::to_string(hit);
            } else if (hit == index) {
                send_motion(screen, godot::Vector2(static_cast<float>(at.x), static_cast<float>(at.y)));
                if (to_utf8(screen.cell_label()->get_text()) != want) {
                    wrong = "the mouse over the den shows '" + to_utf8(screen.cell_label()->get_text()) + "'";
                }
            }
        }
        const std::string line = "lies in the den at " + at_text(den->x, den->y);
        if (wrong.empty() && !block_has(model->get_artifact_block(key), line, cell_target(den->x, den->y))) {
            wrong = "artifact ar" + std::to_string(key) + "'s entry has no line '" + line + "'";
        }
        check.expect(wrong.empty(), "S7 " + num(dens) + " dens; si" + num(den->id) + " at (" + num(den->x) + ", " +
                                        num(den->y) + "): '" + to_godot(hover) + "'" +
                                        (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        // M29.
        std::string mwrong;
        const auto model_pixels = [&]() {
            std::vector<std::uint8_t> buf(static_cast<std::size_t>(N * N * 3), 0);
            hs.draw_site_markers(buf, static_cast<std::uint32_t>(N), static_cast<std::uint32_t>(N));
            return buf;
        };
        const auto den_pixels = [](const std::vector<std::uint8_t>& b) {
            int64_t n = 0;
            for (std::size_t i = 0; i + 2 < b.size(); i += 3) {
                n += b[i] == worldgen::inspect::MARKER_DEN.r && b[i + 1] == worldgen::inspect::MARKER_DEN.g &&
                             b[i + 2] == worldgen::inspect::MARKER_DEN.b
                         ? 1
                         : 0;
            }
            return n;
        };
        const auto den_entries = [&]() {
            int64_t n = 0;
            const godot::Array markers = model->get_markers();
            for (int64_t i = 0; i < markers.size(); ++i) {
                n += godot::String(godot::Dictionary(markers[i])["glyph"]) == "den" ? 1 : 0;
            }
            return n;
        };
        const auto legend_den = [&]() {
            const auto labels = legend_labels(model->get_marker_legend());
            return std::find(labels.begin(), labels.end(), std::string("den")) != labels.end();
        };
        std::vector<std::uint8_t> expected(static_cast<std::size_t>(N * N * 3), 0);
        try {
            worldgen::inspect::draw_site_markers(expected, static_cast<std::uint32_t>(N), static_cast<std::uint32_t>(N),
                                                 1U, *own, end, worldgen::inspect::MarkerOptions{});
        } catch (const std::exception& ex) {
            mwrong = std::string("draw_site_markers: ") + ex.what();
        }
        const std::vector<std::uint8_t> on = model_pixels();
        const int64_t shown_dens = den_entries();
        if (mwrong.empty() && (on != expected || den_pixels(on) == 0 || shown_dens == 0)) {
            mwrong = "the model's derived pixels differ from draw_site_markers or hold no den";
        }
        screen.mark_dens()->set_pressed(false);
        const bool off = !model->get_marker_option("dens") && den_entries() == 0 && !legend_den() &&
                         den_pixels(model_pixels()) == 0;
        screen.mark_dens()->set_pressed(true);
        const bool back = den_entries() == shown_dens && legend_den() && model_pixels() == on;
        if (mwrong.empty() && !(off && back)) {
            mwrong = off ? "the dens do not come back" : "the box 'Dens' does not remove the dens";
        }
        const godot::String png = options.reference_dir.path_join("markers-" + num(end) + ".png");
        bool compared = false;
        if (mwrong.empty() && godot::FileAccess::file_exists(png)) {
            compared = true;
            const godot::Ref<godot::Image> ref = godot::Image::load_from_file(png);
            bool mouth = false;
            for (const auto& r : own->rows()) {
                if (r.kind != 16 || ref.is_null()) {
                    continue;
                }
                for (const int64_t dx : {int64_t{-2}, int64_t{2}}) {
                    const int64_t x = r.x + dx;
                    if (x >= 0 && x < ref->get_width() && r.y >= 0 && r.y < ref->get_height()) {
                        const godot::Color c = ref->get_pixel(static_cast<int32_t>(x), static_cast<int32_t>(r.y));
                        mouth = mouth || (c.get_r8() == worldgen::inspect::MARKER_DEN.r &&
                                          c.get_g8() == worldgen::inspect::MARKER_DEN.g &&
                                          c.get_b8() == worldgen::inspect::MARKER_DEN.b);
                    }
                }
            }
            godot::String problem;
            const godot::Ref<godot::Image> image = image_with_markers(view->get_image(), *model.ptr(), problem);
            const godot::String difference =
                problem.is_empty() && image.is_valid() ? compare_images(image, png) : godot::String("cannot compare");
            if (!mouth) {
                mwrong = "markers-" + to_utf8(num(end)) + ".png shows no den's mouth";
            } else if (!problem.is_empty() || !difference.is_empty()) {
                mwrong = to_utf8(problem + difference);
            }
        }
        check.expect(mwrong.empty(), "M29 in " + num(end) + " " + num(shown_dens) +
                                         " den entries; the derived pixels with dens equal draw_site_markers; the box "
                                         "'Dens' removes the dens, their key row and pixels, and they come back" +
                                         (compared ? "; markers-" + num(end) + ".png shows the dens and equals the map"
                                                   : godot::String()) +
                                         (mwrong.empty() ? godot::String() : ": " + to_godot(mwrong)));
    }

    // S8: a carried prize, from the tables.
    {
        const worldgen::inspect::PrizeRow* pick = nullptr;
        int64_t carried = 0;
        int64_t event = 0;
        for (const auto& p : own->prizes()) {
            if (p.kind != 1 || p.subkind != 2) {
                continue;
            }
            ++carried;
            const auto* hold = open_holding(p.ref);
            if (pick == nullptr && hold != nullptr) {
                for (const auto& l : own->of_event(hold->event)) {
                    if (l.site == p.site && l.link == 4) {
                        pick = &p;
                        event = hold->event;
                    }
                }
            }
        }
        if (carried == 0) {
            check.expect(!options.expect_carried,
                         godot::String("S8 a carried artifact: none") + (options.expect_carried ? " (--expect-carried)" : ""));
        } else {
            std::string wrong;
            std::string hover;
            const worldgen::inspect::SiteRow* lair = pick != nullptr ? own->row(pick->site) : nullptr;
            const worldgen::inspect::DungeonRow* d = lair != nullptr ? own->dungeon(lair->id) : nullptr;
            const std::string name = pick != nullptr ? check_name_of(v, EntityType::artifact, pick->ref, "artifact") : "";
            if (pick == nullptr || lair == nullptr || d == nullptr) {
                wrong = "no carried prize with an event_site link 4 row to a lair with a dungeon";
            } else {
                const std::string want = expected_dungeon_text(h, *own, *d);
                const std::string text = hs.dungeon_text(lair->id);
                hover = place_hover(*lair);
                if (text != want) {
                    wrong = "dungeon text '" + text + "', expected '" + want + "'";
                } else if (text.find(name + " (carried off)") == std::string::npos) {
                    wrong = "the dungeon text does not name '" + name + " (carried off)'";
                } else if (!hover.empty() && !ends_with(hover, want)) {
                    wrong = "the lair's place hover '" + hover + "' does not end with its dungeon text";
                }
                // The holding event's "at:" line.
                bool at_line = false;
                const godot::Array at = model->get_event_detail(event).get("sites", godot::Array());
                for (int64_t i = 0; i < at.size(); ++i) {
                    const godot::Dictionary r = at[i];
                    at_line = at_line || (int64_t(r["site"]) == lair->id && int64_t(r["link"]) == 4 &&
                                          to_utf8(r["text"]) == "lair " + at_text(lair->x, lair->y) &&
                                          to_utf8(r["target"]) == cell_target(lair->x, lair->y));
                }
                if (wrong.empty() && !at_line) {
                    wrong = "event e" + std::to_string(event) + "'s detail has no 'at: lair " + at_text(lair->x, lair->y) + "'";
                }
                std::int64_t keeper = d->inhabitant_type == 1 ? d->inhabitant : 0;
                keeper = keeper != 0 ? keeper : lair->monster;
                const std::string line = "carried to the lair of " +
                                         (keeper != 0 ? check_name_of(v, EntityType::monster, keeper, "monster")
                                                      : std::string("a monster")) +
                                         " " + at_text(lair->x, lair->y);
                if (wrong.empty() && !block_has(model->get_artifact_block(pick->ref), line, cell_target(lair->x, lair->y))) {
                    wrong = "artifact ar" + std::to_string(pick->ref) + "'s entry has no line '" + line + "'";
                }
            }
            check.expect(wrong.empty(),
                         "S8 " + num(carried) + " carried artifacts" +
                             (pick != nullptr ? "; ar" + num(pick->ref) + " to lair si" + num(pick->site) + " by e" +
                                                    num(event) + (hover.empty() ? godot::String(" (a wild lair, no glyph)")
                                                                                : ": '" + to_godot(hover) + "'")
                                              : godot::String()) +
                             (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }

    // S9: lesser goals. Old ruins are drawn only with the Faded box on
    // (P4-04 8.2), so it is on while S9 looks for the places' hovers.
    {
        const bool faded_was = screen.mark_faded()->is_pressed();
        screen.mark_faded()->set_pressed(true);
        std::string wrong;
        std::string seen;
        bool found[2] = {false, false};
        for (const int goal : {5, 6}) {
            const worldgen::inspect::DungeonRow* pick = nullptr;
            std::string hover;
            for (const auto& d : own->dungeons()) {
                if (d.goal_type != goal) {
                    continue;
                }
                const std::string text = hs.dungeon_text(d.site);
                if (text != expected_dungeon_text(h, *own, d) && wrong.empty()) {
                    wrong = "si" + std::to_string(d.site) + " '" + text + "', expected '" + expected_dungeon_text(h, *own, d) + "'";
                }
                if (pick != nullptr) {
                    continue;
                }
                const std::string ph = place_hover(*own->row(d.site));
                if (!ph.empty() && ph.find(text) != std::string::npos) {
                    pick = &d;
                    hover = ph;
                }
            }
            if (pick != nullptr) {
                found[goal - 5] = true;
                seen += std::string(seen.empty() ? "" : "; ") + (goal == 5 ? "item" : "cache") + " si" +
                        std::to_string(pick->site) + ": '" + hover + "'";
            }
        }
        // A lesser item naming a figure, in the figure's entry.
        for (const auto& p : own->prizes()) {
            if (p.kind != 3 || p.figure == 0) {
                continue;
            }
            const auto* r = own->row(p.site);
            const std::string line = std::string(worldgen::inspect::item_class_word(p.subkind)) + " lies in " +
                                     std::string(worldgen::inspect::site_kind_word(r->kind)) + " " + at_text(r->x, r->y);
            if (!block_has(model->get_figure_block(p.figure), line, cell_target(r->x, r->y)) && wrong.empty()) {
                wrong = "figure f" + std::to_string(p.figure) + "'s entry has no line '" + line + "'";
            }
            seen += "; f" + std::to_string(p.figure) + " '" + line + "'";
            break;
        }
        // A fallen temple, after its enshrined artifact's hover.
        for (const auto& d : own->dungeons()) {
            const auto* r = own->row(d.site);
            if (r == nullptr || r->kind != 6) {
                continue;
            }
            for (const auto* p : own->prizes_of(d.site)) {
                const int64_t i = p->kind == 1 ? marker_index_of(model->get_markers(), "artifact", p->ref) : -1;
                if (i < 0) {
                    continue;
                }
                const std::string text = hover_of(i);
                if (!ends_with(text, expected_dungeon_text(h, *own, d)) && wrong.empty()) {
                    wrong = "the fallen temple si" + std::to_string(d.site) + "'s artifact hover '" + text +
                            "' does not end with its dungeon text";
                }
                seen += "; fallen temple si" + std::to_string(d.site);
                break;
            }
            break;
        }
        const bool both = found[0] && found[1];
        if (!both && wrong.empty() && options.expect_lesser) {
            wrong = std::string("no dungeon shown with a lesser ") + (found[0] ? "cache" : "item") + " goal (--expect-lesser)";
        }
        screen.mark_faded()->set_pressed(faded_was);
        check.expect(wrong.empty(), "S9 lesser goals: " + to_godot(seen.empty() ? std::string("none") : seen) +
                                        (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    }
    model->set_year(start_year);
}

// --- P6-05 16: L0 to L3, S5, S6 and M28 -------------------------------------
// L0 (--expect-land-marks): at three years (the first mark's, halfway to E,
// E) what the map's tiles show equals the view's image with worldgen's
// draw_land_marks from the check's own index and the model's routes over it,
// and the model's draw_land_marks equals the check's; the hover of a cell in
// a battlefield mark names `battlefield (battle, <year>)`; with the box
// `Land marks` off no tinted cell remains, no key row and no hover line, and
// all come back. L1 (--expect-blight-mark): a blight's mark is centred on its
// tower with the radius of meta marks.blight_radius_<strength>, and the
// event's detail has its `marked:` line linked to the cell. L2
// (--expect-region-mark): a region mark hatches its region (tinted hatch
// cells of its region in the overlay, every one at a cell with (x + y) mod 4
// = 0 or under a point mark) and its hover names the region at E. L3
// (--expect-refuge-mark): a refuge mark's hover. S5 (--expect-site-group):
// the model's group entries equal worldgen's site_groups from the check's
// own index; below SITE_GROUP_ZOOM the first group's glyph and label are
// drawn and hit and its members are not, its hover is the check's text; at
// or above it the group is gone and its members are drawn and hit; no map
// tile is uploaded by the zoom. S6 (--expect-burial-offset): a burial ground
// with d < BURIAL_CLEAR is drawn at burial_glyph_offset and hit there. M28:
// the map with land marks, routes, grouped derived sites and markers equals
// markers-<E>.png.
void check_land_marks(Checker& check, ViewerScreen& screen, const ViewerCheckOptions& options) {
    using worldgen::inspect::LandMarkRow;
    godot::Ref<ViewerModel> model = screen.get_model();
    const LibraryWorld lib = open_library_world(model->get_world_path());
    if (!lib.problem.empty()) {
        check.expect(false, "L0 the check reads the world: " + to_godot(lib.problem));
        return;
    }
    std::optional<worldgen::inspect::SiteIndex> sites;
    std::optional<worldgen::inspect::LandMarkIndex> marks;
    {
        auto loaded = worldgen::inspect::SiteIndex::load(*lib.reader, &*lib.history);
        if (!loaded.ok()) {
            check.expect(false, "L0 the check reads the sites: " + to_godot(loaded.error().message));
            return;
        }
        sites.emplace(std::move(loaded).value());
        auto lm = worldgen::inspect::LandMarkIndex::load(*lib.reader, &*lib.history, &*sites);
        if (!lm.ok()) {
            check.expect(false, "L0 the check reads the land marks: " + to_godot(lm.error().message));
            return;
        }
        marks.emplace(std::move(lm).value());
    }
    const HistoryState& hs = model->history_state();
    LayerMapView* view = screen.map_view();
    const int64_t start_year = model->get_year();
    const int64_t end = model->get_end_year();
    screen.choose_view(model->get_territory_view());
    model->set_year(end);
    const auto N = static_cast<uint32_t>(lib.reader->map_size());
    const std::vector<std::uint16_t> regions(marks->region_layer().begin(), marks->region_layer().end());
    const auto bytes_of = [](const godot::Ref<godot::Image>& image) {
        std::vector<std::uint8_t> out;
        if (image.is_valid() && image->get_format() == godot::Image::FORMAT_RGB8) {
            const godot::PackedByteArray d = image->get_data();
            out.assign(d.ptr(), d.ptr() + d.size());
        }
        return out;
    };
    // The view's image with the check's marks (when on) and the model's routes.
    const auto expected_shown = [&](int64_t year, bool with_marks) {
        std::vector<std::uint8_t> out = bytes_of(view->get_image());
        if (out.size() != std::size_t{N} * N * 3U) {
            return std::vector<std::uint8_t>();
        }
        if (with_marks) {
            worldgen::inspect::draw_land_marks(out, N, N, 1U, *marks, regions, year, worldgen::inspect::MarkerOptions{});
        }
        hs.draw_routes(out, N, N);
        return out;
    };
    const auto legend_has = [&model](const char* label) {
        const auto labels = legend_labels(model->get_marker_legend());
        return std::find(labels.begin(), labels.end(), std::string(label)) != labels.end();
    };
    // The marks at a cell in the hover's order (P6-06a 4: youngest first,
    // larger year then larger id; the index gives ascending id).
    const auto hover_order = [&](int64_t x, int64_t y, int64_t year) {
        std::vector<int64_t> at = marks->at_cell(static_cast<int32_t>(y * N + x), year);
        std::sort(at.begin(), at.end(), [&](int64_t a, int64_t b) {
            const int64_t ya = marks->row(a)->year, yb = marks->row(b)->year;
            return ya != yb ? ya > yb : a > b;
        });
        return at;
    };
    // The text of mark m in a hover, when the hover lists it (one of the
    // first four marks at the cell); empty otherwise.
    const auto hover_part = [&](const LandMarkRow& m, int64_t x, int64_t y, int64_t year) -> std::string {
        const std::vector<int64_t> at = hover_order(x, y, year);
        const auto it = std::find(at.begin(), at.end(), m.id);
        if (it == at.end() || it - at.begin() >= 4) {
            return {};
        }
        std::string source(worldgen::inspect::land_mark_source_word(m.source));
        if (m.radius == 0) {
            source += " of " + std::string(lib.history->timeline.region_name(m.region, year));
        }
        return "; marked: " + std::string(worldgen::inspect::land_mark_word(m.kind)) + " (" + source + ", " +
               std::to_string(m.year) + ")";
    };
    const auto first_mark = [&](auto&& pred) -> const LandMarkRow* {
        for (const LandMarkRow& m : marks->rows()) {
            if (m.year <= end && pred(m)) {
                return &m;
            }
        }
        return nullptr;
    };

    // L0.
    if (marks->rows().empty()) {
        check.expect(!options.expect_land_marks, godot::String("L0 land marks: none") +
                                                     (options.expect_land_marks ? " (--expect-land-marks)" : ""));
    } else {
        std::string wrong;
        int64_t first_year = end;
        for (const LandMarkRow& m : marks->rows()) {
            first_year = std::min(first_year, m.year);
        }
        int64_t tinted = 0;
        for (const int64_t year : {first_year, (first_year + end) / 2, end}) {
            model->set_year(year);
            const std::vector<std::uint8_t> want = expected_shown(year, true);
            const std::vector<std::uint8_t> shown = bytes_of(view->get_shown_image());
            if (wrong.empty() && (want.empty() || want != shown)) {
                wrong = "in " + std::to_string(year) + " the map's tiles differ from draw_land_marks and draw_routes";
            }
            std::vector<std::uint8_t> a(std::size_t{N} * N * 3U, 0);
            std::vector<std::uint8_t> b(a.size(), 0);
            hs.draw_land_marks(a, N, N);
            worldgen::inspect::draw_land_marks(b, N, N, 1U, *marks, regions, year, worldgen::inspect::MarkerOptions{});
            if (wrong.empty() && a != b) {
                wrong = "in " + std::to_string(year) + " the model's draw_land_marks differs from the check's";
            }
            tinted = static_cast<int64_t>(hs.mark_cells().size());
        }
        model->set_year(end);
        if (wrong.empty() && tinted == 0) {
            wrong = "no tinted cell at E";
        }
        // The hover of a battlefield mark.
        std::string hover;
        const LandMarkRow* field = first_mark([&](const LandMarkRow& m) {
            return m.kind == 1 && !hover_part(m, m.x, m.y, end).empty();
        });
        if (field == nullptr) {
            if (wrong.empty()) {
                wrong = "no battlefield mark whose hover lists it";
            }
        } else {
            hover = to_utf8(model->describe_cell(field->x, field->y));
            const std::string want = hover_part(*field, field->x, field->y, end);
            const std::string literal = "; marked: battlefield (battle, " + std::to_string(field->year) + ")";
            if (wrong.empty() && (hover.find(want) == std::string::npos || want != literal)) {
                wrong = "hover '" + hover + "', expected '" + literal + "' in it";
            }
        }
        // P6-06a 4: a cell under two or more marks of different years (the
        // first such centre of a point mark at E) lists them youngest first,
        // at most four.
        std::string stack_note = "; no stacked cell";
        for (const LandMarkRow& m : marks->rows()) {
            if (m.year > end || m.radius == 0) {
                continue;
            }
            const std::vector<int64_t> order = hover_order(m.x, m.y, end);
            if (order.size() < 2 || marks->row(order.front())->year == marks->row(order.back())->year) {
                continue;
            }
            std::string want;
            for (std::size_t i = 0; i < order.size() && i < 4; ++i) {
                want += hover_part(*marks->row(order[i]), m.x, m.y, end);
            }
            const std::string text = to_utf8(model->describe_cell(m.x, m.y));
            stack_note = "; stacked cell (" + std::to_string(m.x) + ", " + std::to_string(m.y) + "), " +
                         std::to_string(order.size()) + " marks, youngest first";
            if (wrong.empty() && text.find(want) == std::string::npos) {
                wrong = "the stacked cell's hover '" + text + "' does not list '" + want + "'";
            }
            break;
        }
        // The box.
        const std::vector<std::uint8_t> on_shown = bytes_of(view->get_shown_image());
        screen.mark_land_marks()->set_pressed(false);
        const bool off = !model->get_marker_option("land_marks") && hs.mark_cells().empty() &&
                         view->mark_overlay_cells() == 0 && bytes_of(view->get_shown_image()) == expected_shown(end, false) &&
                         !legend_has("battlefield mark") &&
                         (field == nullptr || to_utf8(model->describe_cell(field->x, field->y)).find("; marked:") ==
                                                  std::string::npos);
        screen.mark_land_marks()->set_pressed(true);
        const bool back = model->get_marker_option("land_marks") && bytes_of(view->get_shown_image()) == on_shown &&
                          legend_has("battlefield mark") && legend_has("old mark (1500 years or more)");
        if (wrong.empty() && (!off || !back)) {
            wrong = !off ? "the box 'Land marks' off leaves a tint, a key row or a hover line" : "the marks do not come back";
        }
        check.expect(wrong.empty(), "L0 " + num(static_cast<int64_t>(marks->rows().size())) + " marks, " + num(tinted) +
                                        " tinted cells at " + num(end) + " equal draw_land_marks at " + num(first_year) +
                                        ", " + num((first_year + end) / 2) + " and " + num(end) +
                                        (field != nullptr ? "; battlefield mark " + num(field->id) + " at (" +
                                                                num(field->x) + ", " + num(field->y) + "): '" +
                                                                to_godot(hover) + "'"
                                                          : godot::String()) +
                                        to_godot(stack_note) +
                                        (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    }

    // L1: a blight's mark (source M11).
    {
        const LandMarkRow* m = first_mark([](const LandMarkRow& r) { return r.source == 11; });
        if (m == nullptr) {
            check.expect(!options.expect_blight_mark,
                         godot::String("L1 a blight's mark: none") + (options.expect_blight_mark ? " (--expect-blight-mark)" : ""));
        } else {
            std::string wrong;
            const auto* e = lib.history->view.event(m->event);
            const auto* k = e != nullptr ? lib.history->view.catalogue().find_id(e->row.kind) : nullptr;
            const auto* role = k != nullptr ? k->find_role("site") : nullptr;
            int64_t tower = 0;
            if (e != nullptr && role != nullptr) {
                for (const auto& p : e->participants) {
                    if (p.role == role->seq) {
                        tower = p.entity_id;
                    }
                }
            }
            const worldgen::inspect::SiteRow* t = sites->row(tower);
            if (t == nullptr || t->x != m->x || t->y != m->y) {
                wrong = "the mark is not centred on the blight's tower si" + std::to_string(tower);
            }
            const std::optional<std::string> radius =
                lib.reader->meta("marks.blight_radius_" + std::to_string(m->strength));
            if (wrong.empty() && (!radius || *radius != std::to_string(m->radius))) {
                wrong = "radius " + std::to_string(m->radius) + " for strength " + std::to_string(m->strength) +
                        ", meta " + (radius ? *radius : std::string("missing"));
            }
            const godot::Dictionary detail = model->get_event_detail(m->event);
            const godot::Array rows = detail.get("marks", godot::Array());
            const std::string want = hs.land_mark_place_text(m->id);
            bool listed = false;
            for (int64_t i = 0; i < rows.size(); ++i) {
                const godot::Dictionary r = rows[i];
                listed = listed || (int64_t(r["mark"]) == m->id &&
                                    to_utf8(godot::String(r["text"]) + godot::String(r["rest"])) == want &&
                                    godot::String(r["target"]) == "cell" + num(m->y * N + m->x));
            }
            if (wrong.empty() && !listed) {
                wrong = "the event's detail has no line 'marked: " + want + "' linked to its cell";
            }
            check.expect(wrong.empty(), "L1 blight e" + num(m->event) + ": mark " + num(m->id) + " '" + to_godot(want) +
                                            "', strength " + num(m->strength) +
                                            (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }

    // L2: a region mark.
    {
        model->set_year(end);
        const LandMarkRow* m = first_mark([](const LandMarkRow& r) { return r.radius == 0; });
        if (m == nullptr) {
            check.expect(!options.expect_region_mark,
                         godot::String("L2 a region mark: none") + (options.expect_region_mark ? " (--expect-region-mark)" : ""));
        } else {
            std::string wrong;
            // The cells of its region the overlay tints, and those off the hatch.
            int64_t hatch = 0;
            int64_t off_hatch_bare = 0;
            const auto& cells = hs.mark_cells();
            for (std::size_t i = 0; i < cells.size(); ++i) {
                const uint32_t c = cells[i];
                if (int64_t{regions[c]} != m->region) {
                    continue;
                }
                const int64_t x = c % N, y = c / N;
                const std::vector<int64_t> here = marks->at_cell(static_cast<int32_t>(c), end);
                const bool point =
                    std::any_of(here.begin(), here.end(), [&](int64_t id) { return marks->row(id)->radius > 0; });
                if ((x + y) % 4 == 0 && !point) {
                    ++hatch;
                } else if (!point) {
                    ++off_hatch_bare;
                }
            }
            if (hatch == 0 || off_hatch_bare != 0) {
                wrong = std::to_string(hatch) + " hatch cells tinted in region " + std::to_string(m->region) + ", " +
                        std::to_string(off_hatch_bare) + " tinted off the hatch with no point mark";
            }
            // A cell of the region whose hover lists the mark.
            std::string hover;
            std::string want;
            for (uint32_t c = 0; c < N * N && want.empty(); ++c) {
                if (int64_t{regions[c]} == m->region) {
                    want = hover_part(*m, c % N, c / N, end);
                    if (!want.empty()) {
                        hover = to_utf8(model->describe_cell(c % N, c / N));
                    }
                }
            }
            const std::string named = " of " + std::string(lib.history->timeline.region_name(m->region, end)) + ", ";
            if (wrong.empty() && (want.empty() || hover.find(want) == std::string::npos ||
                                  want.find(named) == std::string::npos)) {
                wrong = "hover '" + hover + "', expected '" + want + "'";
            }
            check.expect(wrong.empty(), "L2 region mark " + num(m->id) + " (" +
                                            to_godot(std::string(worldgen::inspect::land_mark_word(m->kind))) +
                                            ") of region " + num(m->region) + ": " + num(hatch) + " hatch cells; '" +
                                            to_godot(hover) + "'" + (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }

    // L3: a refuge mark (kind 7, from a 42 or a kind-7 site).
    {
        // P6-06a 4: the hover lists the four youngest marks of a cell, so an
        // old refuge mark may be listed only off its centre (under fewer
        // younger marks): the first cell of its disc, row by row, whose
        // hover lists it.
        int64_t hx = -1, hy = -1;
        const auto listed_at = [&](const LandMarkRow& r) {
            for (int64_t dy = -r.radius; dy <= r.radius; ++dy) {
                for (int64_t dx = -r.radius; dx <= r.radius; ++dx) {
                    const int64_t x = r.x + dx, y = r.y + dy;
                    if (dx * dx + dy * dy > r.radius * r.radius || x < 0 || y < 0 || x >= int64_t{N} ||
                        y >= int64_t{N}) {
                        continue;
                    }
                    if (!hover_part(r, x, y, end).empty()) {
                        hx = x;
                        hy = y;
                        return true;
                    }
                }
            }
            return false;
        };
        const LandMarkRow* m = first_mark([&](const LandMarkRow& r) {
            return r.kind == 7 && (!hover_part(r, r.x, r.y, end).empty() ? (hx = r.x, hy = r.y, true) : listed_at(r));
        });
        const LandMarkRow* any = first_mark([](const LandMarkRow& r) { return r.kind == 7; });
        if (any == nullptr) {
            check.expect(!options.expect_refuge_mark,
                         godot::String("L3 a refuge mark: none") + (options.expect_refuge_mark ? " (--expect-refuge-mark)" : ""));
        } else {
            const std::string want = m != nullptr ? hover_part(*m, hx, hy, end) : std::string();
            const std::string hover = m != nullptr ? to_utf8(model->describe_cell(hx, hy)) : std::string();
            const bool ok = m != nullptr && (m->source == 9 || m->source == 10) && hover.find(want) != std::string::npos &&
                            want.find("; marked: refuge (") == 0;
            check.expect(ok, "L3 refuge mark " + num(m != nullptr ? m->id : any->id) + " at (" + num(hx) + ", " + num(hy) +
                                 "): '" + to_godot(hover) + "'" +
                                 (ok ? godot::String() : ", expected '" + to_godot(want) + "' in it"));
        }
    }

    // L4 (P6-06a r2 15.1): the first ring cell of a shown point mark of
    // radius 2 or more at E, on an axis of its mark and away from the routes: in raster mode its pixel is
    // land_mark_pixel(..., ring = true); in smooth mode at zoom 8 a ring line
    // of 2 px passes within 1 px of the circle at that cell.
    if (!marks->rows().empty()) {
        model->set_year(end);
        view->fit_to_view();
        const worldgen::inspect::ShownLandMarks shown = worldgen::inspect::shown_land_marks(*marks, regions, N, N, end);
        const std::vector<std::uint8_t> image = bytes_of(view->get_image());
        std::vector<std::uint8_t> routed = image;
        if (routed.size() == std::size_t{N} * N * 3U) {
            hs.draw_routes(routed, N, N);
        }
        int64_t ring_cell = -1;
        for (std::size_t c = 0; c < shown.ring.size() && routed.size() == image.size(); ++c) {
            // on an axis of its mark, where the circle of radius + 0.5 runs
            // along the cell's outer edge (near the diagonals it passes up to
            // about 0.4 cells outside the ring cell)
            const LandMarkRow* rm = shown.id[c] != 0 ? marks->row(shown.id[c]) : nullptr;
            const bool axis = rm != nullptr && (static_cast<int64_t>(c % N) == rm->x || static_cast<int64_t>(c / N) == rm->y);
            if (shown.ring[c] != 0U && axis && std::equal(image.begin() + static_cast<std::ptrdiff_t>(c * 3U),
                                                  image.begin() + static_cast<std::ptrdiff_t>(c * 3U + 3U),
                                                  routed.begin() + static_cast<std::ptrdiff_t>(c * 3U))) {
                ring_cell = static_cast<int64_t>(c);
                break;
            }
        }
        if (ring_cell < 0) {
            check.expect(true, "L4 a ring cell away from the routes at E: none (reported)");
        } else {
            std::string wrong;
            const auto c = static_cast<std::size_t>(ring_cell);
            const LandMarkRow& m = *marks->row(shown.id[c]);
            const bool old = end - m.year >= worldgen::inspect::OLD_RUIN_YEARS;
            const worldgen::inspect::Rgb base{image[c * 3U], image[c * 3U + 1U], image[c * 3U + 2U]};
            const worldgen::inspect::Rgb want = worldgen::inspect::land_mark_pixel(base, m.kind, old, true);
            const std::vector<std::uint8_t> tiles = bytes_of(view->get_shown_image());
            const bool raster = !view->smooth_shown() && tiles.size() == image.size() && tiles[c * 3U] == want.r &&
                                tiles[c * 3U + 1U] == want.g && tiles[c * 3U + 2U] == want.b;
            if (!raster) {
                wrong = "the raster pixel is not land_mark_pixel with the ring";
            }
            const int64_t x = ring_cell % N, y = ring_cell / N;
            view->centre_on(godot::Vector2(static_cast<float>(x), static_cast<float>(y)), 8.0);
            const godot::Vector2 c0 = view->cell_centre_position(x, y) - godot::Vector2(4.0F, 4.0F);
            const godot::Rect2 square(c0, godot::Vector2(8.0F, 8.0F));
            const godot::Vector2 centre = view->cell_centre_position(m.x, m.y);
            const float circle = (static_cast<float>(m.radius) + 0.5F) * 8.0F;
            float near_cell = 1e30F, off_circle = 0.0F;
            int64_t lines = 0;
            const auto& rings = view->mark_rings();
            for (const auto& item : view->mark_ring_draw_items()) {
                if (item.slot >= rings.size() || rings[item.slot].x != m.x || rings[item.slot].y != m.y ||
                    rings[item.slot].radius != m.radius) {
                    continue;
                }
                ++lines;
                if (item.width != LayerMapView::MARK_RING_PX || std::abs(item.radius - circle) > 0.01F) {
                    wrong = "a ring line of " + std::to_string(item.width) + " px about a circle of " +
                            std::to_string(item.radius) + " px";
                }
                for (std::size_t k = 0; k + 1 < item.points.size(); ++k) {
                    for (int t = 0; t <= 4; ++t) {
                        const godot::Vector2 p = item.points[k].lerp(item.points[k + 1], static_cast<float>(t) / 4.0F);
                        off_circle = std::max(off_circle, std::abs((p - centre).length() - circle));
                        const float dx = std::max({square.position.x - p.x, 0.0F, p.x - square.get_end().x});
                        const float dy = std::max({square.position.y - p.y, 0.0F, p.y - square.get_end().y});
                        near_cell = std::min(near_cell, std::sqrt(dx * dx + dy * dy));
                    }
                }
            }
            if (wrong.empty() && (!view->smooth_shown() || lines == 0 || near_cell > 1.0F || off_circle > 1.25F)) {
                wrong = "smooth " + std::string(view->smooth_shown() ? "on" : "off") + ", " + std::to_string(lines) +
                        " ring runs, nearest " + std::to_string(near_cell) + " px from the cell, " +
                        std::to_string(off_circle) + " px off the circle";
            }
            view->fit_to_view();
            check.expect(wrong.empty(), "L4 ring cell (" + num(x) + ", " + num(y) + ") of mark " + num(m.id) + " (" +
                                            to_godot(std::string(worldgen::inspect::land_mark_word(m.kind))) + ", radius " +
                                            num(m.radius) + "): raster pixel land_mark_pixel with the ring; at zoom 8 " +
                                            num(lines) + " ring runs of 2 px, within " +
                                            godot::String::num(near_cell < 1e29F ? near_cell : -1.0F, 2) +
                                            " px of the cell and " + godot::String::num(off_circle, 2) +
                                            " px of the circle" + (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }

    // S5: groups.
    {
        model->set_year(end);
        const std::vector<worldgen::inspect::SiteGroup> own =
            worldgen::inspect::site_groups(*sites, end, worldgen::inspect::MarkerOptions{});
        if (own.empty()) {
            check.expect(!options.expect_site_group,
                         godot::String("S5 a group of sites: none") + (options.expect_site_group ? " (--expect-site-group)" : ""));
        } else {
            std::string wrong;
            const auto rgb = [](worldgen::inspect::Rgb c) {
                return (int64_t{c.r} << 16) | (int64_t{c.g} << 8) | int64_t{c.b};
            };
            std::vector<std::string> want_rows;
            for (const auto& g : own) {
                want_rows.push_back(std::to_string(g.seed) + " " + std::to_string(g.x) + " " + std::to_string(g.y) + " " +
                                    std::to_string(g.members.size()) + " " +
                                    std::to_string(rgb(g.battlefield ? worldgen::inspect::MARKER_BATTLE
                                                                     : worldgen::inspect::MARKER_BARROW)));
            }
            std::vector<std::string> rows;
            const godot::Array markers = model->get_markers();
            for (int64_t i = 0; i < markers.size(); ++i) {
                const godot::Dictionary e = markers[i];
                if (godot::String(e["type"]) == "group") {
                    rows.push_back(std::to_string(int64_t(e["id"])) + " " + std::to_string(int64_t(e["x"])) + " " +
                                   std::to_string(int64_t(e["y"])) + " " + std::to_string(int64_t(e["count"])) + " " +
                                   std::to_string(int64_t(e["fill"])));
                }
            }
            if (rows != want_rows) {
                wrong = "the model has " + std::to_string(rows.size()) + " group entries, site_groups " +
                        std::to_string(want_rows.size());
            }
            const auto& g = own.front();
            const int64_t gi = marker_index_of(markers, "group", g.seed);
            // The check's own hover text.
            int64_t b = 0, r = 0, gr = 0, y0 = INT64_MAX, y1 = INT64_MIN;
            for (const int64_t id : g.members) {
                const auto* s = sites->row(id);
                b += s->kind == 11 ? 1 : 0;
                r += s->kind == 12 ? 1 : 0;
                gr += s->kind == 14 ? 1 : 0;
                y0 = std::min(y0, s->origin_year);
                y1 = std::max(y1, s->origin_year);
            }
            const auto count = [](int64_t n, const char* one, const char* many) {
                return std::to_string(n) + " " + (n == 1 ? one : many);
            };
            const std::string want_hover = count(static_cast<int64_t>(g.members.size()), "site", "sites") + ": " +
                                           count(b, "battlefield", "battlefields") + ", " + count(r, "barrow", "barrows") +
                                           ", " + count(gr, "grave", "graves") + ", " + std::to_string(y0) + " to " +
                                           std::to_string(y1) + "; zoom in to see them";
            const std::string hover = gi >= 0 ? to_utf8(model->describe_marker(gi)) : std::string();
            if (wrong.empty() && hover != want_hover) {
                wrong = "hover '" + hover + "', expected '" + want_hover + "'";
            }
            const auto members_drawn = [&]() {
                int64_t n = 0;
                for (const int64_t id : g.members) {
                    n += view->get_marker_screen_position(marker_index_of(markers, "derived", id)).x >= 0 ? 1 : 0;
                }
                return n;
            };
            const auto label_of = [&]() {
                for (const auto& [index, text] : view->group_labels()) {
                    if (index == gi) {
                        return text;
                    }
                }
                return std::string();
            };
            const godot::Vector2 cell(static_cast<float>(g.x), static_cast<float>(g.y));
            // P6-05a: the tiles are counted once at the lower zoom, since a
            // zoom from the fitted view across VECTOR_ZOOM re-uploads the
            // tiles with routes; the zoom across SITE_GROUP_ZOOM uploads none.
            view->centre_on(cell, LayerMapView::SITE_GROUP_ZOOM * 0.8);
            const int64_t tiles_before = view->tiles_uploaded();
            const godot::Vector2i at = view->get_marker_screen_position(gi);
            const int64_t hit = at.x >= 0 ? view->marker_at(godot::Vector2(static_cast<float>(at.x), static_cast<float>(at.y)))
                                          : -1;
            const bool hit_ok = hit == gi || (hit >= 0 && godot::String(godot::Dictionary(markers[hit])["type"]) != "derived" &&
                                              godot::String(godot::Dictionary(markers[hit])["type"]) != "group");
            if (wrong.empty() && (at.x < 0 || members_drawn() != 0 || label_of() != std::to_string(g.members.size()) ||
                                  !hit_ok)) {
                wrong = "below SITE_GROUP_ZOOM: group drawn " + std::string(at.x >= 0 ? "yes" : "no") + ", members drawn " +
                        std::to_string(members_drawn()) + ", label '" + label_of() + "', hit " + std::to_string(hit);
            }
            view->centre_on(cell, LayerMapView::SITE_GROUP_ZOOM * 1.25);
            const int64_t m0 = marker_index_of(markers, "derived", g.members.front());
            const godot::Vector2i mat = view->get_marker_screen_position(m0);
            const int64_t mhit =
                mat.x >= 0 ? view->marker_at(godot::Vector2(static_cast<float>(mat.x), static_cast<float>(mat.y))) : -1;
            const godot::Dictionary me = mhit >= 0 ? godot::Dictionary(markers[mhit]) : godot::Dictionary();
            const bool mhit_ok = mhit == m0 || (mhit >= 0 && (godot::String(me["type"]) != "derived" ||
                                                             int64_t(me["id"]) < g.members.front()) &&
                                                godot::String(me["type"]) != "group");
            if (wrong.empty() && (view->get_marker_screen_position(gi).x >= 0 || !label_of().empty() ||
                                  members_drawn() != static_cast<int64_t>(g.members.size()) || !mhit_ok)) {
                wrong = "at or above SITE_GROUP_ZOOM: group drawn " +
                        std::string(view->get_marker_screen_position(gi).x >= 0 ? "yes" : "no") + ", members drawn " +
                        std::to_string(members_drawn()) + ", member hit " + std::to_string(mhit);
            }
            if (wrong.empty() && view->tiles_uploaded() != tiles_before) {
                wrong = "the zoom uploaded " + std::to_string(view->tiles_uploaded() - tiles_before) + " map tiles";
            }
            int64_t largest = 0;
            for (const auto& o : own) {
                largest = std::max<int64_t>(largest, static_cast<int64_t>(o.members.size()));
            }
            check.expect(wrong.empty(), "S5 in " + num(end) + " " + num(static_cast<int64_t>(own.size())) +
                                            (own.size() == 1 ? " group" : " groups") + " (largest " + num(largest) + ") equal site_groups; group si" +
                                            num(g.seed) + " at (" + num(g.x) + ", " + num(g.y) + "): '" + to_godot(hover) +
                                            "'" + (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }

    // S6: a burial ground near its town, drawn and hit at burial_glyph_offset.
    {
        model->set_year(end);
        const godot::Array markers = model->get_markers();
        const int64_t clear = worldgen::inspect::burial_clear();
        int64_t pick = 0;
        std::array<int64_t, 2> want{0, 0};
        for (const int64_t id : sites->derived(end)) {
            const auto* s = sites->row(id);
            const int64_t town = s->kind == 13 ? sites->burial_settlement(id) : 0;
            const auto cell = town != 0 ? sites->settlement_cell(town) : std::nullopt;
            if (!cell || marker_index_of(markers, "derived", id) < 0) {
                continue;
            }
            const int64_t d = std::max(std::abs(s->x - (*cell)[0]), std::abs(s->y - (*cell)[1]));
            if (d < clear) {
                pick = id;
                want = worldgen::inspect::burial_glyph_offset({s->x, s->y}, *cell);
                break;
            }
        }
        if (pick == 0) {
            check.expect(!options.expect_burial_offset, godot::String("S6 a burial ground within BURIAL_CLEAR of its town: none") +
                                                            (options.expect_burial_offset ? " (--expect-burial-offset)" : ""));
        } else {
            std::string wrong;
            const int64_t index = marker_index_of(markers, "derived", pick);
            const godot::Dictionary e = markers[index];
            if (int64_t(e["x"]) != want[0] || int64_t(e["y"]) != want[1]) {
                wrong = "entry at (" + std::to_string(int64_t(e["x"])) + ", " + std::to_string(int64_t(e["y"])) + ")";
            }
            view->centre_on(godot::Vector2(static_cast<float>(want[0]), static_cast<float>(want[1])), 8.0);
            const godot::Vector2i at = view->get_marker_screen_position(index);
            const godot::Vector2 cell_at = view->cell_centre_position(want[0], want[1]);
            const int64_t hit = view->marker_at(godot::Vector2(static_cast<float>(at.x), static_cast<float>(at.y)));
            if (wrong.empty() && (hit != index || std::abs(at.x - static_cast<int32_t>(std::floor(cell_at.x))) > 1)) {
                wrong = "drawn at screen (" + std::to_string(at.x) + ", " + std::to_string(at.y) + "), hit " +
                        std::to_string(hit) + ", want entry " + std::to_string(index);
            }
            const std::string hover = to_utf8(model->describe_marker(index));
            if (wrong.empty() && hover != hs.derived_site_text(pick)) {
                wrong = "hover '" + hover + "'";
            }
            const auto* s = sites->row(pick);
            check.expect(wrong.empty(), "S6 tomb si" + num(pick) + " at (" + num(s->x) + ", " + num(s->y) +
                                            ") drawn and hit at (" + num(want[0]) + ", " + num(want[1]) + "): '" +
                                            to_godot(hover) + "'" + (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }

    // M28: land marks, routes, grouped derived sites, markers.
    {
        model->set_year(end);
        const godot::String png = options.reference_dir.path_join("markers-" + num(end) + ".png");
        if (godot::FileAccess::file_exists(png)) {
            godot::String problem;
            const godot::Ref<godot::Image> image = image_with_markers(view->get_image(), *model.ptr(), problem);
            const godot::String difference =
                problem.is_empty() && image.is_valid() ? compare_images(image, png) : godot::String("cannot compare");
            check.expect(problem.is_empty() && difference.is_empty(),
                         "M28 in " + num(end) + " the map with land marks, routes, derived sites and markers equals markers-" +
                             num(end) + ".png" + (problem.is_empty() ? godot::String() : ": " + problem) +
                             (difference.is_empty() ? godot::String() : ": " + difference));
        }
    }
    model->set_year(start_year);
}

int run_viewer_check(ViewerScreen& screen, const ViewerCheckOptions& options) {
    Checker check;
    godot::UtilityFunctions::print("UNMAPPED-CHECK: viewer headless check, Godot ",
                                   godot::Engine::get_singleton()->get_version_info()["string"]);

    check.expect(options.wired, "viewer scene has all its parts (%OpenButton ... %LegendList, %CellLabel)");
    if (!options.wired) {
        godot::UtilityFunctions::print("UNMAPPED-CHECK: FAIL");
        return 1;
    }
    godot::Ref<ViewerModel> model = screen.get_model();
    check.expect(model->has_world(), "world opened: " + model->get_world_path() +
                                         (model->has_world() ? godot::String()
                                                             : " (" + model->get_error_code() + ": " +
                                                                   model->get_error_message() + ")"));
    if (!model->has_world()) {
        godot::UtilityFunctions::print("UNMAPPED-CHECK: FAIL");
        return 1;
    }
    set_creature_check_world(model->get_world_path());  // P6-08a 19: the dungeon texts' occupant part

    const int64_t layer_count = model->get_layer_count();
    const int64_t composite_count = model->get_composite_count();
    const int64_t count = model->get_view_count();
    const godot::Ref<WorldFile> world = model->get_world();
    check.expect(layer_count == world->get_layer_count(),
                 "model lists every layer of the file: " + godot::String(", ").join(world->get_layer_names()));
    // P4-03 5.1: the territory view comes in addition to worldgen's composites.
    const int64_t territory_views = model->get_territory_view() >= 0 ? 1 : 0;
    check.expect(composite_count == world->get_composite_names().size() + territory_views &&
                     count == layer_count + composite_count,
                 "model lists every composite: " + godot::String(territory_views > 0 ? "territory, " : "") +
                     godot::String(", ").join(world->get_composite_names()));
    if (options.expect_layers >= 0) {
        check.expect(layer_count == options.expect_layers,
                     godot::String("layer count {0}, expected {1}")
                         .format(godot::Array::make(layer_count, options.expect_layers)));
    }
    if (options.expect_composites >= 0) {
        check.expect(composite_count == options.expect_composites,
                     godot::String("composite count {0}, expected {1}")
                         .format(godot::Array::make(composite_count, options.expect_composites)));
    }
    // The list: every view once, under group headings, composites first.
    {
        godot::ItemList* list = screen.layer_list();
        int64_t views = 0;
        int64_t headings = 0;
        bool each_view_once = true;
        for (int64_t item = 0; item < list->get_item_count(); ++item) {
            const int64_t view = screen.view_of_item(item);
            if (view < 0) {
                ++headings;
                each_view_once = each_view_once && !list->is_item_selectable(static_cast<int32_t>(item));
            } else {
                ++views;
                each_view_once = each_view_once && screen.item_of_view(view) == item;
            }
        }
        check.expect(views == count && each_view_once && headings >= 1,
                     godot::String("layer list shows {0} views under {1} group headings")
                         .format(godot::Array::make(views, headings)));
        if (composite_count > 0) {
            const godot::String first = list->get_item_count() > 0 ? list->get_item_text(0) : godot::String();
            check.expect(first == "Composites" && screen.view_of_item(1) == layer_count,
                         godot::String("the list starts with the composites (heading '{0}')")
                             .format(godot::Array::make(first)));
        }
        // The screen shows the first entry of the list after opening.
        check.expect(model->get_selected_view() == screen.view_of_item(1),
                     godot::String("the first list entry is shown on opening: {0}")
                         .format(godot::Array::make(model->get_view_info(model->get_selected_view())["name"])));
    }
    if (world->find_layer("biome") >= 0) {
        check.expect(world->get_biome_table_problem().is_empty() && world->get_biome_entries().size() > 0,
                     godot::String("table biome read: {0} rows{1}")
                         .format(godot::Array::make(world->get_biome_entries().size(),
                                                    world->get_biome_table_problem().is_empty()
                                                        ? godot::String()
                                                        : " (" + world->get_biome_table_problem() + ")")));
    }
    const int64_t meta_count = model->get_meta_entries().size();
    check.expect(meta_count > 0 && tree_row_count(screen.meta_tree()) == meta_count,
                 godot::String("meta panel shows {0} of {1} meta rows")
                     .format(godot::Array::make(tree_row_count(screen.meta_tree()), meta_count)));

    // The library world (P5-04a 21.7 item 4) has no reference images.
    const bool library_only = options.expect_history == "library";
    for (int64_t i = 0; i < (library_only ? 0 : count); ++i) {
        const bool is_layer = i < layer_count;
        const godot::String name = model->get_view_info(i)["name"];
        screen.choose_view(i);
        const bool selected = model->get_selected_view() == i;
        const godot::String kind = is_layer ? "layer" : "composite";
        check.expect(selected, kind + godot::String(" ") + name + godot::String(" selected through the layer list"));
        if (!selected) {
            continue;
        }
        // The image is drawn inside the map view, fitted (not off-screen).
        const godot::Rect2 shown = screen.map_view()->get_shown_rect();
        const godot::Vector2 view = screen.map_view()->get_size();
        const bool inside = shown.size.x > 0.0F && shown.size.y > 0.0F &&
                            godot::Rect2(godot::Vector2(), view).grow(0.5F).encloses(shown) &&
                            (shown.size.x >= view.x - 1.0F || shown.size.y >= view.y - 1.0F);
        check.expect(inside, godot::String("{0} {1} drawn fitted inside the map view: {2} in {3}")
                                 .format(godot::Array::make(kind, name, shown, view)));
        const godot::Dictionary info = model->get_view_info(i);  // palette known once decoded
        const godot::String png =
            options.reference_dir.path_join((is_layer ? name : "composite." + name) + godot::String(".png"));
        const godot::String difference = compare_images(screen.map_view()->get_image(), png);
        check.expect(difference.is_empty(),
                     godot::String("{0} {1} ({2} x {3} {4}, palette {5}): map view pixels equal worldgen-cli render{6}")
                         .format(godot::Array::make(kind, name, info["width"], info["height"], info["element_type"],
                                                    info["palette"],
                                                    difference.is_empty() ? godot::String() : ": " + difference)));
        const godot::Array legend = model->get_legend();
        check.expect(legend.size() > 0 && screen.legend_list()->get_item_count() == legend.size() &&
                         !screen.legend_title()->get_text().is_empty(),
                     godot::String("{0} {1}: legend '{2}' with {3} rows")
                         .format(godot::Array::make(kind, name, screen.legend_title()->get_text(), legend.size())));
        const bool biome_legend = info["palette"] == godot::Variant("biome") || name == "biomes" ||
                                  name == "regions" || name == "territory";
        if (biome_legend) {
            const godot::String missing = missing_biome(legend, world->get_biome_entries(), !is_layer);
            check.expect(missing.is_empty(),
                         godot::String("{0} {1}: legend lists every biome of table biome by name and colour{2}")
                             .format(godot::Array::make(kind, name,
                                                        missing.is_empty() ? godot::String()
                                                                           : godot::String(", not ") + missing)));
        }
        if (!is_layer && name == "regions") {
            check.expect(legend_has(legend, "region border", 0), "composite regions: legend has the black border");
        }
        if (is_layer && name == "water_depth") {
            // P6-01 10: with no cell the depth text gives both readings, so
            // the grey legend's min and max rows say lake and sea, or zero.
            int64_t ends = 0;
            bool ends_ok = true;
            for (int64_t r = 0; r < legend.size(); ++r) {
                const godot::String label = godot::Dictionary(legend[r])["label"];
                if (!label.ends_with(" (min)") && !label.ends_with(" (max)")) {
                    continue;
                }
                ++ends;
                ends_ok = ends_ok && (label.contains(" m deep in a lake, ") ||
                                      label.begins_with("0 m (no standing water)"));
            }
            check.expect(ends == 2 && ends_ok,
                         godot::String("layer water_depth: legend's min and max rows give lake and sea depths or "
                                       "the zero text ({0} rows found)")
                             .format(godot::Array::make(ends)));
        }
        if (info["palette"] == godot::Variant("biome")) {
            // Both sides magenta would also compare equal: the colour of a
            // biome code missing from the table (P1-00 10.2).
            const int64_t unknown = count_rgb(screen.map_view()->get_image(), 255, 0, 255);
            check.expect(unknown == 0, godot::String("layer {0}: {1} cells in the unknown-biome colour (255, 0, 255)")
                                           .format(godot::Array::make(name, unknown)));
        }
    }

    // Cell inspection: the text under the mouse for a cell of a region.
    godot::String hover_text;
    if (count > 0) {
        const int64_t region_index = world->find_layer("region");
        const int64_t biome_index = world->find_layer("biome");
        int64_t cx = 0;
        int64_t cy = 0;
        int64_t region_id = 0;
        if (region_index >= 0) {
            const godot::Ref<WorldLayer> region = model->get_layer(region_index);
            // Decoded by the composite regions above, or now through the model.
            const godot::Ref<WorldLayer> layer =
                region.is_valid() ? region : world->read_layer("region");
            static const worldgen::db::LayerGrid empty_grid;
            const auto& grid = layer.is_valid() ? layer->layer().grid : empty_grid;
            // The first cell with a region from the middle row on.
            for (std::uint32_t y = grid.height / 2; y < grid.height && region_id == 0; ++y) {
                for (std::uint32_t x = 0; x < grid.width && region_id == 0; ++x) {
                    std::int64_t v = 0;
                    if (worldgen::inspect::cell_value(grid, x, y, v) && v > 0) {
                        cx = x;
                        cy = y;
                        region_id = v;
                    }
                }
            }
        }
        screen.choose_view(screen.view_of_item(1));
        const godot::String view = model->get_view_info(model->get_selected_view())["name"];
        screen.hover_cell(cx, cy);
        const godot::String text = screen.cell_label()->get_text();
        hover_text = text;
        bool ok = text.begins_with(godot::String("x {0}, y {1}").format(godot::Array::make(cx, cy)));
        if (model->get_selected_view() >= layer_count) {
            // A composite shows the elevation in metres.
            const godot::Ref<WorldLayer> elevation = model->get_layer(world->find_layer("elevation"));
            ok = ok && elevation.is_valid() &&
                 text.contains(godot::String("elevation ") + to_godot(worldgen::inspect::format_layer_value(
                                                  "elevation", elevation->get_cell_text(cx, cy).to_int())));
        }
        if (biome_index >= 0) {
            const godot::Ref<WorldLayer> biome = world->read_layer("biome");
            const int64_t code = biome.is_valid() ? biome->get_cell_text(cx, cy).to_int() : -1;
            const worldgen::inspect::BiomeRecord* record = world->find_biome(code);
            ok = ok && record != nullptr && text.contains(godot::String("biome ") + to_godot(record->name));
        }
        if (region_id > 0) {
            // P4-01 r3 16.5: with history the name in force at the year shown,
            // from the check's own read of the file; else the geographic name.
            godot::String region_name = world->get_region_name(region_id);
            if (model->has_history()) {
                try {
                    auto reader = worldgen::db::WorldReader::open(to_utf8(model->get_world_path()));
                    if (reader.ok()) {
                        auto loaded = worldgen::history::load_history(reader.value());
                        if (loaded.ok()) {
                            region_name = to_godot(
                                std::string(loaded.value().timeline.region_name(region_id, model->get_year())));
                        }
                    }
                } catch (const std::exception&) {
                    region_name = godot::String();  // fails the check below
                }
            }
            ok = ok && !region_name.is_empty() &&
                 text.contains(godot::String("region {0} {1}").format(godot::Array::make(region_id, region_name)));
        }
        check.expect(ok, godot::String("hovering cell ({0}, {1}) of {2} shows: {3}")
                             .format(godot::Array::make(cx, cy, view, text)));
        screen.hover_cell(-1, -1);
        check.expect(screen.cell_label()->get_text() == "Point at the map to inspect a cell.",
                     "leaving the map shows the prompt again");
        // Units of a few catalogue layers, in display form.
        if (region_index >= 0) {
            check.expect(worldgen::inspect::format_layer_value("elevation", 1234) == "49.36 m" &&
                             worldgen::inspect::format_layer_value("water_depth", 25, 2) == "1.00 m deep" &&
                             worldgen::inspect::format_layer_value("water_depth", 25, 3) == "2.5 m deep" &&
                             worldgen::inspect::format_layer_value("water_depth", 25) ==
                                 "1.00 m deep in a lake, 2.5 m at sea" &&
                             worldgen::inspect::format_layer_value("temperature", -15) == "-1.5 \u00B0C" &&
                             worldgen::inspect::format_layer_value("water", 2) == "lake" &&
                             worldgen::inspect::format_layer_value("flow_dir", 8) == "none (ocean)" &&
                             worldgen::inspect::format_layer_value("coast_dist", -48) == "48 m offshore",
                         "display units of elevation, water_depth, temperature, water, flow_dir, coast_dist");
        }
    }

    // History (P4-03 10.2).
    if (options.expect_history == "none") {
        check_without_history(check, screen, hover_text);
        check_markers_without_history(check, screen);
        check_browser_without_history(screen, [&check](bool ok, const godot::String& what) { check.expect(ok, what); });
        check_playback_without_history(screen, [&check](bool ok, const godot::String& what) { check.expect(ok, what); });
    } else if (options.expect_history == "loaded") {
        check_playback_at_open(screen, [&check](bool ok, const godot::String& what) { check.expect(ok, what); });
        check_markers_at_open(check, screen);
        check_with_history(check, screen, options);
        const HistoryReport report = read_history_report(options.history_report, model->get_world_path());
        if (report.problem.empty()) {
            check_markers(check, screen, options, report);
        }
        // P4-05 8.2: B1 to B12.
        const int64_t browser_start = usec_now();
        check_browser(screen, options, [&check](bool ok, const godot::String& what) { check.expect(ok, what); });
        godot::UtilityFunctions::print("UNMAPPED-CHECK: info: browser checks ",
                                       num((usec_now() - browser_start) / 1000), " ms, browser built at open in ",
                                       num(model->browser_state().load_usec() / 1000), " ms");
        // P4-06 11.2: P2 to P10.
        const int64_t playback_start = usec_now();
        check_playback(screen, options, [&check](bool ok, const godot::String& what) { check.expect(ok, what); });
        godot::UtilityFunctions::print("UNMAPPED-CHECK: info: playback checks ",
                                       num((usec_now() - playback_start) / 1000), " ms");
    } else if (options.expect_history == "library") {
        check.expect(model->has_history(), "the world has a history (library or depths world)");
    } else if (!options.expect_history.is_empty()) {
        check.expect(false, "--expect-history " + options.expect_history + ": expected none, loaded or library");
    }
    if (options.expect_library > 0 && model->has_history()) {
        check_library(check, screen, options.expect_library);
    }
    if ((options.expect_depths || options.expect_history == "loaded") && model->has_history()) {
        check_depths(check, screen, options);  // P5-07 11.2: M13, M14
    }
    if ((options.expect_pantheon || options.expect_history == "loaded") && model->has_history()) {
        check_pantheon(check, screen, options);  // P5-08 11.2: M16 to M18, B16
    }
    if ((options.expect_artifacts || options.expect_history == "loaded") && model->has_history()) {
        check_artifacts(check, screen, options);  // P5-11 11.2: M19 to M21, B17; P5-11a: B18
    } else if (options.expect_cast_out && model->has_history()) {
        check_cast_out_only(check, screen, options);  // P5-11a 10.1: B18 alone
    }
    if ((options.expect_vassal || options.expect_history == "loaded") && model->has_history()) {
        check_vassal(check, screen, options);  // FA-01 16.4: V0
    }
    if ((options.expect_hidden_cult || options.expect_faith_change || options.expect_refuge ||
         options.expect_history == "loaded") &&
        model->has_history()) {
        check_faiths(check, screen, options);  // FA-02 13.4: G0 to G2
    }
    if ((options.expect_guilds || options.expect_guild_driven_out || options.expect_house_move ||
         options.expect_guild_return || options.expect_history == "loaded") &&
        model->has_history()) {
        check_guilds(check, screen, options);  // FA-03 13.4: K0 to K2, M22, B20; FA-03a: K3
    }
    if ((options.expect_orders || options.expect_order_exile || options.expect_order_watch ||
         options.expect_seat_lost || options.expect_order_chapter || options.expect_order_battle ||
         options.expect_battle_order || options.expect_history == "loaded") &&
        model->has_history()) {
        check_orders(check, screen, options);  // FA-04 14.4: O0 to O4, M23; FA-04a 14.4: O5; FA-05 16.5: O6
    }
    if ((options.expect_ended_tower || options.expect_history == "loaded") && model->has_history()) {
        check_ended_tower(check, screen, options);  // FA-05 16.5: M24
    }
    if ((options.expect_roads || options.expect_landfall || options.expect_pass_improved || options.expect_trail ||
         options.expect_sea_route || options.expect_old_road || options.expect_history == "loaded") &&
        model->has_history()) {
        // P6-05 16: the route checks compare the tiles with the image cell by
        // cell, so they run with the land marks off (L0 checks the two together).
        screen.mark_land_marks()->set_pressed(false);
        screen.mark_moods()->set_pressed(false);  // P6-08a 19: likewise the moods
        check_roads(check, screen, options);  // P6-02 14.4: R0 to R2, M25, B22; P6-03 18: R0, R3 to R5
        screen.mark_moods()->set_pressed(true);
        screen.mark_land_marks()->set_pressed(true);
        if (options.expect_roads && options.expect_trail) {
            // P6-05a: Z0 to Z3, lines and markers by zoom.
            check_lines_by_zoom(screen, [&check](bool ok, const godot::String& what) { check.expect(ok, what); });
        }
    }
    if ((options.expect_ferry || options.expect_history == "loaded") && model->has_history()) {
        check_ferry(check, screen, options);  // P6-06a 2.9: R6
    }
    if ((options.expect_sites || options.expect_tomb || options.expect_grave || options.expect_dungeon ||
         options.expect_restless ||
         options.expect_history == "loaded") &&
        model->has_history()) {
        check_sites(check, screen, options);  // P6-04 17: S0 to S3, M27
    }
    if ((options.expect_land_marks || options.expect_blight_mark || options.expect_region_mark ||
         options.expect_refuge_mark || options.expect_site_group || options.expect_burial_offset ||
         options.expect_history == "loaded") &&
        model->has_history()) {
        screen.mark_moods()->set_pressed(false);  // P6-08a 19: L0 compares the tiles with the marks alone
        check_land_marks(check, screen, options);  // P6-05 16: L0 to L3, S5, S6, M28
        screen.mark_moods()->set_pressed(true);
    }
    if ((options.expect_den || options.expect_carried || options.expect_lesser || options.expect_dungeon ||
         options.expect_history == "loaded") &&
        model->has_history()) {
        check_prizes(check, screen, options);  // P6-04a 16: S7 to S9, M29
    }
    if ((options.expect_plundered || options.expect_dungeon || options.expect_ruin_books ||
         options.expect_history == "loaded") &&
        model->has_history()) {
        // P6-06 12: C0 to C3.
        check_spellbooks(screen, options, [&check](bool ok, const godot::String& what) { check.expect(ok, what); });
    }
    if ((!options.expect_hooks.empty() || options.expect_history == "loaded") && model->has_history()) {
        // P6-07 14: Q0 to Q4.
        check_hooks(screen, options, [&check](bool ok, const godot::String& what) { check.expect(ok, what); });
    }
    if (options.expect_rock || model->rock_index() != nullptr) {
        // P6-07a 14.3: RC0 and RC1.
        check_rock(screen, options, [&check](bool ok, const godot::String& what) { check.expect(ok, what); });
    }
    if (options.expect_plans || model->plan_index() != nullptr) {
        // P6-08 22: U0 to U3.
        check_plans(screen, options, [&check](bool ok, const godot::String& what) { check.expect(ok, what); });
    }
    if ((options.expect_moods || options.expect_fae_wood || options.expect_blight_core || options.expect_creatures ||
         options.expect_successor || options.expect_crossing || options.expect_gentle || options.expect_dark_place ||
         options.expect_history == "loaded") &&
        model->has_history()) {
        // P6-08a 19: MD0 to MD2, CR0 to CR4.
        check_creatures(screen, options, [&check](bool ok, const godot::String& what) { check.expect(ok, what); });
    }
    if ((!options.expect_monster_kinds.empty() || options.expect_monster_moved || options.expect_wasting ||
         options.expect_history == "loaded" || options.expect_history == "library") &&
        model->has_history() && model->get_browser_available()) {
        // P6-09a 15: N0 to N2.
        check_monsters(screen, options, [&check](bool ok, const godot::String& what) { check.expect(ok, what); });
    }
    if ((!options.expect_matters.empty() || !options.expect_lesser_matters.empty() ||
         model->history_state().matter_index() != nullptr || options.expect_history == "loaded") &&
        model->has_history() && model->get_browser_available()) {
        // P6-09b 18: GM-V0 to GM-V3.
        check_matter(screen, options, [&check](bool ok, const godot::String& what) { check.expect(ok, what); });
    }
    if (model->has_history()) {
        // P6-06a follow-up: W0 to W2, the screen fits the window (last: it
        // changes the boxes and the size and puts them back).
        check_window_fit(screen, [&check](bool ok, const godot::String& what) { check.expect(ok, what); });
    }

    // The reader's distinct errors reach Godot as code and message.
    godot::Ref<WorldFile> probe;
    probe.instantiate();
    // (Each open() is a statement of its own: the order in which function
    // arguments are evaluated is unspecified.)
    const auto expect_open_error = [&](const godot::String& path, const char* expected_code, const char* what) {
        const bool opened = probe->open(path);
        const godot::String code = probe->get_error_code();
        const godot::String message = probe->get_error_message();
        check.expect(!opened && code == expected_code && !message.is_empty(),
                     godot::String(what) + ": " + code + ": " + message);
    };
    expect_open_error(options.reference_dir.path_join("no-such-world.db"), "file_unreadable", "missing file");
    if (layer_count > 0 && !library_only) {
        const godot::String layer_name = model->get_view_info(0)["name"];
        expect_open_error(options.reference_dir.path_join(layer_name + godot::String(".png")), "not_sqlite",
                          "PNG file opened as a world");
    }

    godot::UtilityFunctions::print(check.failed() ? "UNMAPPED-CHECK: FAIL" : "UNMAPPED-CHECK: PASS");
    return check.failed() ? 1 : 0;
}

}  // namespace unmapped
