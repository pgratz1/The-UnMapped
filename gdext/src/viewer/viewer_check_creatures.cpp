#include "viewer/viewer_check_creatures.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/rich_text_label.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>

#include "viewer/history_state.hpp"
#include "viewer/layer_map_view.hpp"
#include "viewer/viewer_model.hpp"
#include "viewer/viewer_screen.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/creature_index.hpp"
#include "worldgen/inspect/land_mark_index.hpp"
#include "worldgen/inspect/land_mood_index.hpp"
#include "worldgen/inspect/markers.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace unmapped {

namespace {

namespace wi = worldgen::inspect;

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

// The check's own read of the moods and creatures.
struct OwnCreatures {
    std::string path;
    std::optional<worldgen::db::WorldReader> reader;
    std::optional<worldgen::history::LoadedHistory> history;
    std::optional<wi::SiteIndex> sites;
    std::optional<wi::LandMarkIndex> marks;
    std::optional<wi::LandMoodIndex> moods;
    std::optional<wi::CreatureIndex> creatures;
    std::string problem;
};

OwnCreatures& own_cache() {
    static OwnCreatures own;
    return own;
}

// A std::string: a godot::String at namespace scope would call into the
// engine from the library's static initialisers, before the extension's
// interface is bound (a crash at dlopen).
std::string g_world;

const OwnCreatures& own_read(const std::string& path) {
    OwnCreatures& w = own_cache();
    if (w.path == path && (w.creatures || !w.problem.empty())) {
        return w;
    }
    w = OwnCreatures{};
    w.path = path;
    try {
        auto reader = worldgen::db::WorldReader::open(path);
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
        auto sites = wi::SiteIndex::load(*w.reader, &*w.history);
        if (!sites.ok()) {
            w.problem = "sites: " + sites.error().message;
            return w;
        }
        w.sites.emplace(std::move(sites).value());
        auto marks = wi::LandMarkIndex::load(*w.reader, &*w.history, &*w.sites);
        if (!marks.ok()) {
            w.problem = "land marks: " + marks.error().message;
            return w;
        }
        w.marks.emplace(std::move(marks).value());
        auto moods = wi::LandMoodIndex::load(*w.reader, &*w.history, &*w.sites, &*w.marks);
        if (!moods.ok()) {
            w.problem = "land moods: " + moods.error().message;
            return w;
        }
        w.moods.emplace(std::move(moods).value());
        auto creatures = wi::CreatureIndex::load(*w.reader, &*w.history, &*w.sites, &*w.moods, nullptr, nullptr, nullptr);
        if (!creatures.ok()) {
            w.problem = "creatures: " + creatures.error().message;
            return w;
        }
        w.creatures.emplace(std::move(creatures).value());
    } catch (const std::exception& e) {
        w.problem = e.what();
    }
    return w;
}

bool holds(const wi::LandMoodRow& m, std::int64_t year) {
    return m.from_year <= year && (!m.to_year || year < *m.to_year);
}

// The mood text of a cell at a year, built from the check's own index (19).
std::string own_mood_text(const wi::LandMoodIndex& moods, std::int32_t x, std::int32_t y, std::int64_t year) {
    const std::vector<std::int64_t> ids = moods.at_cell(x, y, year);
    std::string t;
    for (std::size_t i = 0; i < ids.size(); ++i) {
        if (i == 3) {
            t += "; and " + std::to_string(ids.size() - 3) + " more";
            break;
        }
        const wi::LandMoodRow* m = moods.row(ids[i]);
        t += "; mood: " + std::string(wi::mood_word(m->mood)) + " (" + std::string(wi::mood_source_word(m->source)) +
             ", " + std::to_string(m->from_year) + (m->to_year ? " to " + std::to_string(*m->to_year) : std::string()) +
             ")";
    }
    if (moods.mood_at(x, y, year).core) {
        t += "; blighted waste";
    }
    return t;
}

std::vector<std::uint8_t> bytes_of(const godot::Ref<godot::Image>& image) {
    std::vector<std::uint8_t> out;
    if (image.is_valid() && image->get_format() == godot::Image::FORMAT_RGB8) {
        const godot::PackedByteArray d = image->get_data();
        out.assign(d.ptr(), d.ptr() + d.size());
    }
    return out;
}

bool legend_has(const godot::Ref<ViewerModel>& model, const char* label) {
    const godot::Array legend = model->get_marker_legend();
    for (int64_t i = 0; i < legend.size(); ++i) {
        if (godot::String(godot::Dictionary(legend[i])["label"]) == label) {
            return true;
        }
    }
    return false;
}

// The index in get_markers() of an entry of a type and id; -1 when absent.
int64_t entry_of(const godot::Array& markers, const char* type, int64_t id) {
    for (int64_t i = 0; i < markers.size(); ++i) {
        const godot::Dictionary m = markers[i];
        if (godot::String(m["type"]) == type && int64_t(m["id"]) == id) {
            return i;
        }
    }
    return -1;
}

int64_t count_type(const godot::Array& markers, const char* type) {
    int64_t n = 0;
    for (int64_t i = 0; i < markers.size(); ++i) {
        n += godot::String(godot::Dictionary(markers[i])["type"]) == type ? 1 : 0;
    }
    return n;
}

int64_t rgb(wi::Rgb c) {
    return (int64_t{c.r} << 16) | (int64_t{c.g} << 8) | int64_t{c.b};
}

wi::Rgb temper_colour(int temper) {
    return temper == 3 ? wi::CREATURE_FRIENDLY : temper == 2 ? wi::CREATURE_WARY : wi::CREATURE_HOSTILE;
}

// The year from which a place is shown (14.2), from the check's own read.
std::int64_t own_from_year(const OwnCreatures& w, const wi::CreaturePlaceRow& p) {
    std::int64_t from = 0;
    if (const auto* e = w.history->view.event(p.event); e != nullptr) {
        from = std::max(from, e->row.year);
    }
    if (p.site != 0) {
        if (const wi::SiteRow* s = w.sites->row(p.site); s != nullptr) {
            from = std::max(from, s->origin_year);
        }
    }
    return from;
}

// A creature glyph's hover (P6-08a r2 19): the why text, and for a friendly
// kind "; sought for: <quest word>".
std::string own_hover(const OwnCreatures& w, const wi::CreaturePlaceRow& p) {
    std::string text = wi::creature_why_text(*w.creatures, *w.sites, *w.moods, p);
    const wi::CreatureKindRow* k = w.creatures->kind(p.kind);
    if (k != nullptr && k->temper == 3 && k->quest != 0) {
        text += "; sought for: " + std::string(wi::creature_quest_word(k->quest));
    }
    return text;
}

// The glyph name of a temper (r2 18: glyphs 34, 36 and 37).
const char* temper_glyph(int temper) {
    return temper == 3 ? "friendly creature" : temper == 2 ? "wary creature" : "creature";
}

}  // namespace

void set_creature_check_world(const godot::String& path) {
    g_world = to_utf8(path);
}

std::string expected_occupant_text(std::int64_t site) {
    if (g_world.empty()) {
        return {};
    }
    const OwnCreatures& w = own_read(g_world);
    if (!w.creatures || !w.moods || !w.sites) {
        return {};
    }
    const wi::Occupant o = w.creatures->occupant_of(site);
    const wi::CreaturePlaceRow* p = o.type == 8 ? w.creatures->place(o.id) : nullptr;
    return p != nullptr ? "; creatures: " + wi::creature_why_text(*w.creatures, *w.sites, *w.moods, *p) : std::string();
}

bool expected_creature_place(std::int64_t id, OwnCreaturePlace& out) {
    if (g_world.empty()) {
        return false;
    }
    const OwnCreatures& w = own_read(g_world);
    const wi::CreaturePlaceRow* p = w.creatures ? w.creatures->place(id) : nullptr;
    const wi::CreatureKindRow* k = p != nullptr ? w.creatures->kind(p->kind) : nullptr;
    if (k == nullptr) {
        return false;
    }
    out.x = p->x;
    out.y = p->y;
    out.temper = k->temper;
    out.name = p->count == 1 ? (k->noun.empty() ? k->name : k->noun) : std::to_string(p->count) + " " + k->plural;
    return true;
}

void check_creatures(ViewerScreen& screen, const ViewerCheckOptions& options, const CheckExpect& expect) {
    godot::Ref<ViewerModel> model = screen.get_model();
    const std::string path = to_utf8(model->get_world_path());
    const OwnCreatures& w = own_read(path);
    if (!w.problem.empty() || !w.moods || !w.creatures) {
        expect(false, "MD0 the check reads the land moods and creatures: " + to_godot(w.problem));
        return;
    }
    const wi::LandMoodIndex& moods = *w.moods;
    const wi::CreatureIndex& creatures = *w.creatures;
    const HistoryState& hs = model->history_state();
    LayerMapView* view = screen.map_view();
    const int64_t start_year = model->get_year();
    const int64_t end = model->get_end_year();
    expect(hs.land_mood_index() != nullptr && hs.creature_index() != nullptr,
           "MD0 the viewer reads the land moods and creatures" +
               (hs.moods_error_code().empty() ? godot::String()
                                              : ": " + to_godot(hs.moods_error_code() + ": " + hs.moods_error_message())) +
               (hs.creatures_error_code().empty()
                    ? godot::String()
                    : ": " + to_godot(hs.creatures_error_code() + ": " + hs.creatures_error_message())));
    if (hs.land_mood_index() == nullptr || hs.creature_index() == nullptr) {
        return;
    }
    screen.choose_view(model->get_territory_view());
    view->fit_to_view();
    const auto N = static_cast<std::uint32_t>(moods.map_size());
    const std::size_t bytes = std::size_t{N} * N * 3U;
    // The Land marks box off: MD0 compares the tiles with the moods and routes alone.
    const bool marks_were = screen.mark_land_marks()->is_pressed();
    screen.mark_land_marks()->set_pressed(false);
    const auto expected_shown = [&](std::int64_t year, bool with_moods) {
        std::vector<std::uint8_t> out = bytes_of(view->get_image());
        if (out.size() != bytes) {
            return std::vector<std::uint8_t>();
        }
        if (with_moods) {
            wi::draw_land_moods(out, N, N, 1U, moods, year, wi::MarkerOptions{});
        }
        hs.draw_routes(out, N, N);
        return out;
    };

    // MD0.
    if (moods.rows().empty()) {
        expect(!options.expect_moods,
               godot::String("MD0 land moods: none") + (options.expect_moods ? " (--expect-moods)" : ""));
    } else {
        std::string wrong;
        std::int64_t first = end;
        for (const wi::LandMoodRow& m : moods.rows()) {
            first = std::min(first, m.from_year);
        }
        first = std::max<std::int64_t>(first, 0);
        std::int64_t cells_at_end = 0;
        for (const std::int64_t year : {first, (first + end) / 2, end}) {
            model->set_year(year);
            std::vector<std::uint8_t> a(bytes, 0U), b(bytes, 0U);
            hs.draw_land_moods(a, N, N);
            wi::draw_land_moods(b, N, N, 1U, moods, year, wi::MarkerOptions{});
            if (wrong.empty() && a != b) {
                wrong = "in " + std::to_string(year) + " the model's draw_land_moods differs from the check's";
            }
            const std::vector<std::uint8_t> want = expected_shown(year, true);
            if (wrong.empty() && (want.empty() || want != bytes_of(view->get_shown_image()))) {
                wrong = "in " + std::to_string(year) + " the map's tiles differ from draw_land_moods and draw_routes";
            }
            cells_at_end = static_cast<std::int64_t>(view->mood_overlay_cells());
        }
        model->set_year(end);
        if (wrong.empty() && cells_at_end == 0) {
            wrong = "no mood cell at E";
        }
        // One cell of each mood holding at E: a point row's centre (a
        // region row's first covered cell), its text from the check's read.
        std::string hovers;
        int kinds = 0;
        for (int mood = 1; mood <= 3; ++mood) {
            std::int32_t hx = -1, hy = -1;
            for (const wi::LandMoodRow& m : moods.rows()) {
                if (m.mood != mood || !holds(m, end)) {
                    continue;
                }
                if (m.radius > 0 && moods.region_layer()[static_cast<std::size_t>(m.y) * N + static_cast<std::size_t>(m.x)] != 0U) {
                    hx = m.x;
                    hy = m.y;
                    break;
                }
            }
            if (hx < 0) {
                for (std::size_t c = 0; c < std::size_t{N} * N && hx < 0; ++c) {
                    const auto cx = static_cast<std::int32_t>(c % N), cy = static_cast<std::int32_t>(c / N);
                    const wi::MoodAt at = moods.mood_at(cx, cy, end);
                    if ((mood == 1 && at.corrupted) || (mood == 2 && at.enchanted) || (mood == 3 && at.hallowed)) {
                        hx = cx;
                        hy = cy;
                    }
                }
            }
            if (hx < 0) {
                continue;
            }
            ++kinds;
            const std::string want = own_mood_text(moods, hx, hy, end);
            const std::string part = to_utf8(model->describe_land_moods(hx, hy));
            const std::string cell = to_utf8(model->describe_cell(hx, hy));
            hovers += "; " + std::string(wi::mood_word(mood)) + " (" + std::to_string(hx) + ", " + std::to_string(hy) +
                      "): '" + part + "'";
            if (wrong.empty() && (part != want || want.empty() || cell.find(want) == std::string::npos)) {
                wrong = "the hover of (" + std::to_string(hx) + ", " + std::to_string(hy) + ") is '" + cell +
                        "', expected '" + want + "' in it";
            }
        }
        // The box.
        const std::vector<std::uint8_t> on_shown = bytes_of(view->get_shown_image());
        screen.mark_moods()->set_pressed(false);
        bool off = !model->get_marker_option("moods") && hs.mood_cells().empty() && view->mood_overlay_cells() == 0 &&
                   bytes_of(view->get_shown_image()) == expected_shown(end, false) &&
                   !legend_has(model, "corrupted ground") && !legend_has(model, "fae focus") &&
                   count_type(model->get_markers(), "focus") == 0;
        for (const wi::LandMoodRow& m : moods.rows()) {
            if (m.radius > 0 && holds(m, end)) {
                off = off && to_utf8(model->describe_cell(m.x, m.y)).find("; mood:") == std::string::npos;
                break;
            }
        }
        screen.mark_moods()->set_pressed(true);
        const bool back = model->get_marker_option("moods") && bytes_of(view->get_shown_image()) == on_shown &&
                          legend_has(model, "corrupted ground") && legend_has(model, "blighted waste");
        if (wrong.empty() && (!off || !back)) {
            wrong = !off ? "the box 'Land moods' off leaves a tint, a key row, a focus or a hover line"
                         : "the moods do not come back";
        }
        expect(wrong.empty(), "MD0 " + num(static_cast<std::int64_t>(moods.rows().size())) + " moods, " +
                                  num(cells_at_end) + " tinted cells at " + num(end) + " equal draw_land_moods at " +
                                  num(first) + ", " + num((first + end) / 2) + " and " + num(end) + "; " + num(kinds) +
                                  " moods hovered" + to_godot(hovers) + (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    }

    // MD1: a fae wood hatched on its woodland only, and a focus glyph.
    {
        const wi::LandMoodRow* wood = nullptr;
        for (const wi::LandMoodRow& m : moods.rows()) {
            if (m.source == 8 && holds(m, end)) {
                wood = &m;
                break;
            }
        }
        if (wood == nullptr) {
            expect(!options.expect_fae_wood, godot::String("MD1 no fae wood at E") +
                                                 (options.expect_fae_wood ? " (--expect-fae-wood)" : " (note)"));
        } else {
            model->set_year(end);
            std::vector<std::uint8_t> code_at(std::size_t{N} * N, 0U);
            for (std::size_t i = 0; i < hs.mood_cells().size(); ++i) {
                code_at[hs.mood_cells()[i]] = hs.mood_codes()[i];
            }
            std::int64_t on_wood = 0, off_wood = 0;
            for (std::size_t c = 0; c < code_at.size(); ++c) {
                if (moods.region_layer()[c] != static_cast<std::uint16_t>(wood->region) || code_at[c] == 0U) {
                    continue;
                }
                const auto cx = static_cast<std::int32_t>(c % N), cy = static_cast<std::int32_t>(c / N);
                // A cell only the wood could tint: no other holding row covers it.
                const std::vector<std::int64_t> at = moods.at_cell(cx, cy, end);
                const bool alone = at.size() == 0 || (at.size() == 1 && at[0] == wood->id);
                if (!alone) {
                    continue;
                }
                // Woodland: the cell's biome is a woodland biome (woodland is
                // indexed by biome code).
                const std::uint8_t biome = c < moods.biome_layer().size() ? moods.biome_layer()[c] : 0U;
                if (biome < moods.woodland().size() && moods.woodland()[biome] != 0U) {
                    ++on_wood;
                } else {
                    ++off_wood;
                }
            }
            std::string focus_note = "; no focus";
            bool focus_ok = true;
            const godot::Array markers = model->get_markers();
            for (const std::int64_t id : moods.foci()) {
                const wi::LandMoodRow* f = moods.row(id);
                if (!holds(*f, end)) {
                    continue;
                }
                const int64_t i = entry_of(markers, "focus", id);
                const std::string word(wi::mood_source_word(f->source));
                const std::string want = "fae " + word + " of the fae wood of " +
                                         std::string(w.history->timeline.region_name(f->cause, end)) + ", since " +
                                         std::to_string(f->from_year);
                const std::string text = i >= 0 ? to_utf8(model->describe_marker(i)) : std::string();
                focus_ok = i >= 0 && text == want &&
                           int64_t(godot::Dictionary(markers[i])["fill"]) == rgb(wi::MOOD_COLOUR_ENCHANTED) &&
                           (word == "ring" || word == "grove" || word == "spring");
                focus_note = "; focus " + std::to_string(id) + ": '" + text + "'" +
                             (focus_ok ? std::string() : ", expected '" + want + "'");
                break;
            }
            const bool ok = on_wood > 0 && off_wood == 0 && focus_ok;
            expect(ok || !options.expect_fae_wood,
                   godot::String(ok ? "" : (options.expect_fae_wood ? "" : "(note) ")) + "MD1 fae wood " +
                       num(wood->id) + " in region " + num(wood->region) + ": " + num(on_wood) +
                       " tinted woodland cells, " + num(off_wood) + " tinted cells off its woodland" +
                       to_godot(focus_note));
        }
    }

    // MD2: a blight's core.
    {
        const wi::LandMoodRow* blight = nullptr;
        for (const wi::LandMoodRow& m : moods.rows()) {
            if (m.source == 1 && m.core > 0 && holds(m, end)) {
                blight = &m;
                break;
            }
        }
        if (blight == nullptr) {
            expect(!options.expect_blight_core, godot::String("MD2 no blight core at E") +
                                                    (options.expect_blight_core ? " (--expect-blight-core)" : " (note)"));
        } else {
            model->set_year(end);
            const std::string text = to_utf8(model->describe_cell(blight->x, blight->y));
            // The even cells of the core carry bit 0x10 in the overlay.
            std::int64_t core_cells = 0, core_tinted = 0;
            for (std::size_t i = 0; i < hs.mood_cells().size(); ++i) {
                const std::uint32_t c = hs.mood_cells()[i];
                const auto cx = static_cast<std::int32_t>(c % N), cy = static_cast<std::int32_t>(c / N);
                if ((hs.mood_codes()[i] & 0x10U) != 0U) {
                    ++core_tinted;
                    core_cells += wi::mood_core_covers(*blight, cx, cy) ? 1 : 0;
                }
            }
            const bool ok = text.find("; blighted waste") != std::string::npos && core_cells > 0;
            expect(ok, "MD2 blight " + num(blight->id) + " at (" + num(blight->x) + ", " + num(blight->y) +
                           "), core " + num(blight->core) + ": " + num(core_cells) + " of " + num(core_tinted) +
                           " core-tinted cells in its core; hover '" + to_godot(text) + "'");
        }
    }
    screen.mark_land_marks()->set_pressed(marks_were);

    // CR0: the creature entries, pixels, box and a wild place's hover.
    model->set_year(end);
    if (creatures.places().empty()) {
        expect(!options.expect_creatures,
               godot::String("CR0 creatures: none") + (options.expect_creatures ? " (--expect-creatures)" : ""));
    } else {
        std::string wrong;
        const godot::Array markers = model->get_markers();
        std::int64_t shown = 0;
        for (const wi::CreaturePlaceRow& p : creatures.places()) {
            if (own_from_year(w, p) > end) {
                continue;
            }
            ++shown;
            const int64_t i = entry_of(markers, "creature", p.id);
            const wi::CreatureKindRow* k = creatures.kind(p.kind);
            const std::int64_t off = p.site != 0 ? wi::CREATURE_SITE_OFFSET : 0;
            if (i < 0) {
                if (wrong.empty()) {
                    wrong = "place " + std::to_string(p.id) + " has no entry";
                }
                continue;
            }
            const godot::Dictionary m = markers[i];
            if (wrong.empty() && (int64_t(m["x"]) != p.x + off || int64_t(m["y"]) != p.y + off ||
                                  godot::String(m["glyph"]) != temper_glyph(k != nullptr ? k->temper : 1) ||
                                  int64_t(m["fill"]) != rgb(temper_colour(k != nullptr ? k->temper : 1)))) {
                wrong = "place " + std::to_string(p.id) + "'s entry is not at its cell + offset in its temper's colour";
            }
        }
        if (wrong.empty() && count_type(markers, "creature") != shown) {
            wrong = "the model has " + std::to_string(count_type(markers, "creature")) + " creature entries, expected " +
                    std::to_string(shown);
        }
        std::vector<std::uint8_t> a(bytes, 0U), b(bytes, 0U);
        hs.draw_creature_glyphs(a, N, N);
        wi::draw_creature_glyphs(b, N, N, 1U, moods, creatures, end, wi::MarkerOptions{});
        if (wrong.empty() && a != b) {
            wrong = "the model's draw_creature_glyphs differs from the check's";
        }
        // The box.
        screen.mark_creatures()->set_pressed(false);
        const bool off = !model->get_marker_option("creatures") && count_type(model->get_markers(), "creature") == 0 &&
                         !legend_has(model, "hostile creature") && !legend_has(model, "friendly creature");
        screen.mark_creatures()->set_pressed(true);
        const bool back = model->get_marker_option("creatures") &&
                          count_type(model->get_markers(), "creature") == shown && legend_has(model, "hostile creature");
        if (wrong.empty() && (!off || !back)) {
            wrong = !off ? "the box 'Creatures' off leaves an entry or a key row" : "the creatures do not come back";
        }
        // A wild place hovered by a mouse motion over its glyph at zoom 8.
        std::string hover_note = "; no wild place";
        for (const wi::CreaturePlaceRow& p : creatures.places()) {
            if (p.role != 4 || own_from_year(w, p) > end) {
                continue;
            }
            const std::string want = own_hover(w, p);
            view->centre_on(godot::Vector2(static_cast<float>(p.x) + 0.5F, static_cast<float>(p.y) + 0.5F), 8.0);
            const godot::Rect2 rect = view->get_shown_rect();
            const double zoom = view->get_zoom();
            godot::Ref<godot::InputEventMouseMotion> motion;
            motion.instantiate();
            motion->set_position(godot::Vector2(static_cast<float>(static_cast<double>(rect.position.x) + (static_cast<double>(p.x) + 0.5) * zoom),
                                                static_cast<float>(static_cast<double>(rect.position.y) + (static_cast<double>(p.y) + 0.5) * zoom)));
            motion->set_global_position(motion->get_position());
            view->_gui_input(motion);
            const int64_t hit = view->get_hovered_marker();
            const godot::Array now = model->get_markers();
            const bool is_it = hit >= 0 && hit < now.size() &&
                               godot::String(godot::Dictionary(now[hit])["type"]) == "creature" &&
                               int64_t(godot::Dictionary(now[hit])["id"]) == p.id;
            const std::string label = to_utf8(screen.cell_label()->get_text());
            const std::string text = is_it ? to_utf8(model->describe_marker(hit)) : std::string();
            hover_note = "; wild place " + std::to_string(p.id) + " at (" + std::to_string(p.x) + ", " +
                         std::to_string(p.y) + "): '" + text + "'";
            // r2: a glyph drawn above (an artifact, a tower) takes the
            // mouse; try the next wild place.
            const bool other = hit >= 0 && hit < now.size() &&
                               godot::String(godot::Dictionary(now[hit])["type"]) != "creature";
            if (other) {
                hover_note = "; wild places hidden under other glyphs";
                continue;
            }
            if (wrong.empty() && (!is_it || text != want || label.find(want) == std::string::npos)) {
                wrong = "the mouse over wild place " + std::to_string(p.id) + " gives marker " + std::to_string(hit) +
                        " and '" + label + "', expected '" + want + "'";
            }
            break;
        }
        view->fit_to_view();
        screen.hover_cell(-1, -1);
        expect(wrong.empty(), "CR0 " + num(shown) + " creature entries at " + num(end) +
                                  " equal the check's places and draw_creature_glyphs" + to_godot(hover_note) +
                                  (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    }

    // CR1: a successor's dungeon text.
    {
        const wi::CreaturePlaceRow* succ = nullptr;
        for (const wi::CreaturePlaceRow& p : creatures.places()) {
            if (p.role == 2 && p.site != 0) {
                succ = &p;
                break;
            }
        }
        if (succ == nullptr) {
            expect(!options.expect_successor, godot::String("CR1 no successor") +
                                                  (options.expect_successor ? " (--expect-successor)" : " (note)"));
        } else {
            const std::string why = wi::creature_why_text(creatures, *w.sites, moods, *succ);
            const std::string want = "; creatures: " + why;
            const std::string text = hs.dungeon_text(succ->site);
            const bool ok = !text.empty() && text.size() >= want.size() &&
                            text.compare(text.size() - want.size(), want.size(), want) == 0 &&
                            why.find(", after ") != std::string::npos;
            expect(ok, "CR1 successor " + num(succ->id) + " at si" + num(succ->site) + ": dungeon text '" +
                           to_godot(text) + "'" + (ok ? godot::String() : ", expected it to end '" + to_godot(want) + "'"));
        }
    }

    // CR2 and CR3: a crossing place and a gentle creature.
    for (const bool crossing : {true, false}) {
        const wi::CreaturePlaceRow* place = nullptr;
        for (const wi::CreaturePlaceRow& p : creatures.places()) {
            const wi::CreatureKindRow* k = creatures.kind(p.kind);
            if (own_from_year(w, p) <= end &&
                (crossing ? p.role == 5 : (k != nullptr && (k->temper == 2 || k->temper == 3)))) {
                place = &p;
                break;
            }
        }
        const char* tag = crossing ? "CR2" : "CR3";
        const bool required = crossing ? options.expect_crossing : options.expect_gentle;
        if (place == nullptr) {
            expect(!required, godot::String(tag) + (crossing ? " no crossing place" : " no wary or friendly creature") +
                                  (required ? (crossing ? " (--expect-crossing)" : " (--expect-gentle)") : " (note)"));
            continue;
        }
        const godot::Array markers = model->get_markers();
        const int64_t i = entry_of(markers, "creature", place->id);
        const wi::CreatureKindRow* k = creatures.kind(place->kind);
        const std::string want = own_hover(w, *place);
        const std::string text = i >= 0 ? to_utf8(model->describe_marker(i)) : std::string();
        const std::int64_t off = place->site != 0 ? wi::CREATURE_SITE_OFFSET : 0;
        bool ok = i >= 0 && text == want;
        if (ok) {
            const godot::Dictionary m = markers[i];
            ok = int64_t(m["x"]) == place->x + off && int64_t(m["y"]) == place->y + off &&
                 int64_t(m["fill"]) == rgb(temper_colour(k->temper)) &&
                 godot::String(m["glyph"]) == temper_glyph(k->temper);
        }
        if (crossing) {
            // r2 14.3: "at the broken bridge on the road from <A> to <B>", or
            // "at a broken bridge in <region>".
            ok = ok && off == 0 &&
                 (want.find("at the broken bridge on the road from ") != std::string::npos ||
                  want.find("at a broken bridge in ") != std::string::npos);
        } else {
            ok = ok && legend_has(model, k->temper == 3 ? "friendly creature" : "wary creature");
        }
        expect(ok, godot::String(tag) + " place " + num(place->id) + " (" +
                       to_godot(std::string(wi::creature_temper_word(k->temper))) + "): '" + to_godot(text) + "'" +
                       (ok ? godot::String() : ", expected '" + to_godot(want) + "' at its cell"));
    }

    // CR5 (r2 6.5a, 18, 19): every friendly place shows glyph 37 in its fill
    // at its cell (+ the site offset), and its hover names the kind and why
    // it is sought.
    {
        std::string wrong;
        std::string note;
        std::int64_t count = 0;
        const godot::Array markers = model->get_markers();
        for (const std::int64_t id : creatures.friendly()) {
            const wi::CreaturePlaceRow* p = creatures.place(id);
            const wi::CreatureKindRow* k = p != nullptr ? creatures.kind(p->kind) : nullptr;
            if (p == nullptr || k == nullptr || own_from_year(w, *p) > end) {
                continue;
            }
            ++count;
            const int64_t i = entry_of(markers, "creature", p->id);
            const std::int64_t off = p->site != 0 ? wi::CREATURE_SITE_OFFSET : 0;
            const std::string text = i >= 0 ? to_utf8(model->describe_marker(i)) : std::string();
            const std::string sought = "; sought for: " + std::string(wi::creature_quest_word(k->quest));
            const std::string kind_word = p->count == 1 ? (k->noun.empty() ? k->name : k->noun) : k->plural;
            // The line's first letter is upper-cased (14.3): compare from the second.
            const bool names_kind = kind_word.size() > 1 && text.find(kind_word.substr(1)) != std::string::npos;
            if (note.empty()) {
                note = "; first p" + std::to_string(p->id) + " '" + text + "'";
            }
            if (!wrong.empty()) {
                continue;
            }
            if (i < 0) {
                wrong = "friendly place " + std::to_string(p->id) + " has no entry";
                continue;
            }
            const godot::Dictionary m = markers[i];
            if (godot::String(m["glyph"]) != "friendly creature" || int64_t(m["fill"]) != rgb(wi::CREATURE_FRIENDLY) ||
                int64_t(m["x"]) != p->x + off || int64_t(m["y"]) != p->y + off) {
                wrong = "friendly place " + std::to_string(p->id) + "'s entry is not glyph 37 at its cell";
            } else if (model->get_marker_glyph("friendly creature").is_empty()) {
                wrong = "the model has no glyph 'friendly creature'";
            } else if (text != own_hover(w, *p) || !names_kind || text.find(sought) == std::string::npos ||
                       k->quest == 0) {
                wrong = "friendly place " + std::to_string(p->id) + "'s hover '" + text + "' does not name '" + kind_word +
                        "' and '" + sought + "'";
            }
        }
        if (wrong.empty() && (count < 1 || count > 2)) {
            wrong = std::to_string(count) + " friendly places shown at " + std::to_string(end) + ", expected 1 or 2";
        }
        if (wrong.empty() && !legend_has(model, "friendly creature")) {
            wrong = "no key row 'friendly creature'";
        }
        const bool required = options.expect_creatures;
        expect(wrong.empty() || (!required && count == 0),
               "CR5 " + num(count) + " friendly places (glyph 37)" + to_godot(note) +
                   (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
    }

    // CR6 (r2 4.1, 14.3): a creature place on corrupted ground cites the
    // mood's source in its why text (the glyph's hover).
    {
        const wi::CreaturePlaceRow* place = nullptr;
        const wi::LandMoodRow* row = nullptr;
        for (const wi::CreaturePlaceRow& p : creatures.places()) {
            const wi::LandMoodRow* m = p.mood != 0 ? moods.row(p.mood) : nullptr;
            if (m != nullptr && wi::mood_word(m->mood) == "corrupted" && own_from_year(w, p) <= end &&
                entry_of(model->get_markers(), "creature", p.id) >= 0) {
                place = &p;
                row = m;
                break;
            }
        }
        if (place == nullptr) {
            expect(!options.expect_dark_place, godot::String("CR6 no creature place on corrupted ground") +
                                                   (options.expect_dark_place ? " (--expect-dark-place)" : " (note)"));
        } else {
            const int64_t i = entry_of(model->get_markers(), "creature", place->id);
            const std::string text = to_utf8(model->describe_marker(i));
            const std::string source(wi::mood_source_word(row->source));
            // 14.3: "on corrupted ground (<source>)", a heart's "on corrupted
            // ground of the <source>", or a blight's "heart of a blight".
            const bool cites = text.find("on corrupted ground (" + source + ")") != std::string::npos ||
                               text.find("on corrupted ground of the " + source) != std::string::npos ||
                               (source == "blight" && text.find("heart of a blight") != std::string::npos);
            const bool ok = text == own_hover(w, *place) && cites && !source.empty();
            expect(ok || !options.expect_dark_place, godot::String(ok || options.expect_dark_place ? "" : "(note) ") + "CR6 place " + num(place->id) + " (" + to_godot(std::string(wi::creature_role_word(place->role))) +
                           ") on corrupted ground of mood row " + num(row->id) + " (" + to_godot(source) + "): '" +
                           to_godot(text) + "'" + (ok ? godot::String() : ", expected it to cite '" + to_godot(source) + "'"));
        }
    }

    // CR4: an event's detail lists "creatures: <why text>" for each place of
    // the event or of one of its sites, and the link centres the map.
    {
        const std::int64_t n = w.sites->map_size();
        std::int64_t event = 0;
        for (const wi::CreaturePlaceRow& p : creatures.places()) {
            if (p.event != 0 && !model->get_event_detail(p.event).is_empty()) {
                event = p.event;
                break;
            }
        }
        if (event == 0) {
            expect(!options.expect_creatures,
                   godot::String("CR4 no creature place with an event in the browser") +
                       (options.expect_creatures ? " (--expect-creatures)" : " (note)"));
        } else {
            std::vector<std::int64_t> event_sites;
            for (const wi::EventSiteRow& r : w.sites->of_event(event)) {
                event_sites.push_back(r.site);
            }
            std::vector<std::pair<std::string, std::string>> want;  // text, target
            std::vector<const wi::CreaturePlaceRow*> places;
            for (const wi::CreaturePlaceRow& p : creatures.places()) {
                const bool by_site = p.site != 0 && std::find(event_sites.begin(), event_sites.end(), p.site) !=
                                                        event_sites.end();
                if (p.event == event || by_site) {
                    want.emplace_back(wi::creature_why_text(creatures, *w.sites, moods, p),
                                      "cell" + std::to_string(std::int64_t{p.y} * n + p.x));
                    places.push_back(&p);
                }
            }
            std::string wrong;
            const godot::Dictionary detail = model->get_event_detail(event);
            const godot::Array rows = detail.get("creatures", godot::Array());
            if (rows.size() != static_cast<int64_t>(want.size())) {
                wrong = "the detail has " + std::to_string(rows.size()) + " creature lines, expected " +
                        std::to_string(want.size());
            }
            for (int64_t i = 0; i < rows.size() && wrong.empty(); ++i) {
                const godot::Dictionary r = rows[i];
                const auto& [text, target] = want[static_cast<std::size_t>(i)];
                if (to_utf8(r["text"]) != text || to_utf8(r["target"]) != target ||
                    int64_t(r["place"]) != places[static_cast<std::size_t>(i)]->id) {
                    wrong = "line " + std::to_string(i) + " is '" + to_utf8(r["text"]) + "' -> " +
                            to_utf8(r["target"]) + ", expected '" + text + "' -> " + target;
                }
            }
            // The pane shows the line once the event is selected.
            if (wrong.empty() && !model->select_event(event)) {
                wrong = "select_event refused e" + std::to_string(event);
            }
            const std::string shown = to_utf8(screen.browser_detail()->get_parsed_text());
            if (wrong.empty() && shown.find("creatures: " + want.front().first) == std::string::npos) {
                wrong = "the browser pane lacks 'creatures: " + want.front().first + "'";
            }
            // A click on the link centres the map on the place's cell.
            if (wrong.empty()) {
                const wi::CreaturePlaceRow& p = *places.front();
                view->centre_on(godot::Vector2(1.0F, 1.0F), 4.0);
                screen.browser_detail()->emit_signal("meta_clicked", to_godot(want.front().second));
                const godot::Vector2 c = view->cell_centre_position(p.x, p.y);
                const godot::Vector2 mid = view->get_size() * 0.5F;
                if (std::abs(c.x - mid.x) > 1.0F || std::abs(c.y - mid.y) > 1.0F) {
                    wrong = "the link leaves the cell's centre at (" + std::to_string(c.x) + ", " +
                            std::to_string(c.y) + "), view centre (" + std::to_string(mid.x) + ", " +
                            std::to_string(mid.y) + ")";
                }
            }
            view->fit_to_view();
            expect(wrong.empty(), "CR4 event e" + num(event) + ": " + num(static_cast<int64_t>(want.size())) +
                                      " creature lines, first 'creatures: " +
                                      to_godot(want.empty() ? std::string() : want.front().first) +
                                      "' centres the map" + (wrong.empty() ? godot::String() : ": " + to_godot(wrong)));
        }
    }
    model->set_year(start_year);
}

}  // namespace unmapped
