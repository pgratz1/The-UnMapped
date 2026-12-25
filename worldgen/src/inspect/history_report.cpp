// The history report, format "# worldgen history v10" (spec P3-07 section 6
// with amendments 21 to 26; P5-02 12, generator 0.23.0; P5-03 17; P5-03a 9,
// generator 0.25.0; P5-04 10, generator 0.26.0; P5-06 10, generator 0.27.0;
// P5-04a 12 and 21.5, generator 0.28.0; P5-07 10, generator 0.29.0; P5-08 10,
// generator 0.30.0; P5-11 10, generator 0.31.0: format v12; P5-11a 8,
// generator 0.32.0: format v13).

#include "worldgen/inspect/history_report.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <new>
#include <optional>
#include <map>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/history/digest.hpp"
#include "worldgen/history/event_catalogue.hpp"
#include "worldgen/history/timeline.hpp"

namespace worldgen::inspect {

namespace {

using history::EntityType;
using history::HistoryView;
using Id = std::int64_t;

std::string num(std::int64_t v) {
    return db::format_i64(v);
}

// pl(n, w) of 6.1.
std::string pl(std::int64_t n, std::string_view word) {
    std::string out = num(n) + " " + std::string(word);
    if (n != 1) {
        out += "s";
    }
    return out;
}

std::string span_of(std::int64_t from, std::int64_t to) {
    return num(from) + "-" + num(to);
}

// An event's span: "<year>" or "<year>-<end_year>".
std::string event_span(const db::EventRow& e) {
    return e.end_year == e.year ? num(e.year) : span_of(e.year, e.end_year);
}

constexpr std::array<std::string_view, 10> PREFIX = {"ra", "g", "c", "s", "rg", "f", "fa", "m", "si", "ar"};  // P5-11: ar
constexpr std::array<std::string_view, 3> CAMP = {"good", "neutral", "evil"};

template <std::size_t N>
std::string_view word(const std::array<std::string_view, N>& words, std::int64_t code, std::int64_t first) {
    const std::int64_t k = code - first;
    return (k >= 0 && static_cast<std::size_t>(k) < N) ? words[static_cast<std::size_t>(k)] : std::string_view("?");
}

// The phase kind word of the report: history::phase_kind_word, "?" for a
// kind it does not know (as the other code tables here).
std::string_view phase_word(std::int64_t kind) noexcept {
    const std::string_view w = history::phase_kind_word(kind);
    return w.empty() ? std::string_view("?") : w;
}

// The settlement words of the report: history::settlement_kind_word and
// settlement_status_word, "?" for a code they do not know.
std::string_view kind_word(std::int64_t kind) noexcept {
    const std::string_view w = history::settlement_kind_word(kind);
    return w.empty() ? std::string_view("?") : w;
}
std::string_view status_word(std::int64_t status) noexcept {
    const std::string_view w = history::settlement_status_word(status);
    return w.empty() ? std::string_view("?") : w;
}

bool standing(std::int64_t status) noexcept {
    return status == 1 || status == 2;
}



// The upland rule of P3-00 7, 4 * walk_cells < cells, without the product:
// cells and walk_cells are only bounded below by 5.3 (0 <= walk_cells <=
// cells, cells >= 1), so 4 * walk_cells could overflow on a damaged file.
bool upland(const history::RegionInfo& r) noexcept {
    return r.walk_cells < r.cells / 4 + (r.cells % 4 != 0 ? 1 : 0);
}

// --- Block lines (P4-05 4.2) ----------------------------------------------

Segment lit(std::string text) {
    return Segment{SegmentKind::literal, std::move(text), 0, 0};
}
Segment txt(std::string text) {
    return Segment{SegmentKind::text, std::move(text), 0, 0};
}
Segment event_ref(Id event) {
    return Segment{SegmentKind::event, std::string(), 0, event};
}
Segment sentence_of(Id event) {
    return Segment{SegmentKind::sentence, std::string(), 0, event};
}
// P5-07 12 item 4: "<tag> <name>", a link over the whole text in the viewer.
Segment tagged_ref(Id type, Id id, std::string name) {
    return Segment{SegmentKind::tagged, std::move(name), type, id};
}

const db::RaceRow* find_race(const history::HistoryTables& t, Id id) {
    for (const db::RaceRow& r : t.races) {
        if (r.id == id) {
            return &r;
        }
    }
    return nullptr;
}
const db::CivilizationRow* find_civilization(const history::HistoryTables& t, Id id) {
    const auto it = std::lower_bound(t.civilizations.begin(), t.civilizations.end(), id,
                                     [](const db::CivilizationRow& c, Id x) { return c.id < x; });
    return it != t.civilizations.end() && it->id == id ? &*it : nullptr;
}

// P5-04 10.2: the basis word of an alliance_formed (its value basis).
std::string_view alliance_basis_word(const HistoryView& v, Id formed) {
    static constexpr std::array<std::string_view, 5> BASIS = {"by origin", "against a common enemy", "in fear",
                                                              "in friendship", "after trade"};
    if (formed < 1 || static_cast<std::size_t>(formed) > v.events().size()) {
        return "?";
    }
    const HistoryView::Event& e = v.events()[static_cast<std::size_t>(formed - 1)];
    if (e.values.empty() || e.values[0] < 0 || e.values[0] > 4) {
        return "?";
    }
    return BASIS[static_cast<std::size_t>(e.values[0])];
}

const db::AgeRow* find_age(const history::HistoryTables& t, std::int64_t year) {
    for (const db::AgeRow& a : t.ages) {
        if (a.start_year <= year && year <= a.end_year) {
            return &a;
        }
    }
    return nullptr;
}
const history::RegionInfo* find_region(const history::HistoryTables& t, Id id) {
    const auto it = std::lower_bound(t.regions.begin(), t.regions.end(), id,
                                     [](const history::RegionInfo& r, Id x) { return r.id < x; });
    return it != t.regions.end() && it->id == id ? &*it : nullptr;
}
const std::string* find_biome_key(const history::HistoryTables& t, Id id) {
    for (const auto& [b, key] : t.biome_keys) {
        if (b == id) {
            return &key;
        }
    }
    return nullptr;
}

// As the report's ref(): a region by its name at E; no name: the tag alone.
Segment entity_segment(const HistoryView& v, const history::HistoryTables& t, Id type, Id id) {
    const std::optional<EntityType> et = history::entity_type_from_code(type);
    const std::string* name = !et ? nullptr
                              : *et == EntityType::region ? v.region_name_at_year(id, t.end_year)
                                                          : v.name(*et, id);
    return Segment{SegmentKind::entity, name != nullptr ? *name : std::string(), type, id};
}

// P5-11 10 items 8, 9 (integration E2): "ar<id> <name>" as a tagged link.
Segment artifact_ref(const HistoryView& v, const history::HistoryTables& t, Id a) {
    Segment s = entity_segment(v, t, 10, a);
    return tagged_ref(10, a, std::move(s.text));
}

// Defined below (FA-04: figure_line reads an order's founding).
Id event_role(const HistoryView& v, const HistoryView::Event& e, std::string_view role);
std::int64_t event_value(const HistoryView& v, const HistoryView::Event& e, std::string_view key, std::int64_t none);
Segment named(const HistoryView& v, Id type, Id id);
Id kind_id_of(const HistoryView& v, std::string_view key);

// P5-06 10.2, 10.3: the figure row of id f, or nullptr (ids 1, 2, ..., 9.4 F1).
const db::FigureRow* find_figure(const history::HistoryTables& t, Id f) {
    return f >= 1 && static_cast<std::uint64_t>(f) <= t.figures.size() ? &t.figures[static_cast<std::size_t>(f - 1)]
                                                                        : nullptr;
}

// The ruled relation row of figure f (relation rows in primary-key order,
// a_type first), or nullptr.
const db::RelationRow* ruled_row(const history::HistoryTables& t, Id f) {
    constexpr Id FIGURE = static_cast<Id>(EntityType::figure);
    auto it = std::lower_bound(t.relations.begin(), t.relations.end(), f, [](const db::RelationRow& r, Id x) {
        return r.a_type != FIGURE ? r.a_type < FIGURE : r.a_id < x;
    });
    for (; it != t.relations.end() && it->a_type == FIGURE && it->a_id == f; ++it) {
        if (it->kind == "ruled") {
            return &*it;
        }
    }
    return nullptr;
}

// "<year>" of a reign's end (its ruled row's until), else "E".
std::string reign_end(const history::HistoryTables& t, Id f) {
    const db::RelationRow* r = ruled_row(t, f);
    return r != nullptr && r->until ? num(*r->until) : std::string("E");
}

// The recorded rulers of civilization c (role 1), ascending reign_no.
std::vector<const db::FigureRow*> rulers_of(const history::HistoryTables& t, Id c) {
    std::vector<const db::FigureRow*> out;
    for (const db::FigureRow& f : t.figures) {
        if (f.role == 1 && f.civ == c) {
            out.push_back(&f);
        }
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const db::FigureRow* a, const db::FigureRow* b) { return a->reign_no < b->reign_no; });
    return out;
}

// P5-11 r2 10 item 8: an event 117 (artifact_corrupted), or (r3 10 item 9)
// an event 118 (bearer_corrupted, figure not 0, temper 0), read by the
// catalogue's roles and values.
struct Corruption {
    Id event = 0, year = 0, artifact = 0, civ = 0, temper = 0, figure = 0;
    Id deed = 0;  // P5-11b 6.1: the 117's deed (0 none)
};

// Every event 117 and 118, ascending id.
std::vector<Corruption> corruptions(const HistoryView& v) {
    std::vector<Corruption> out;
    const history::KindDef* k = v.catalogue().find("artifact_corrupted");
    const history::KindDef* kb = v.catalogue().find("bearer_corrupted");
    const auto seq_of = [](const history::KindDef* kind, std::string_view role) -> std::int64_t {
        const history::RoleDef* r = kind != nullptr ? kind->find_role(role) : nullptr;
        return r != nullptr ? r->seq : -1;
    };
    const std::int64_t ts = k != nullptr ? k->value_seq("temper") : 0;
    for (const HistoryView::Event& e : v.events()) {
        const bool ruler = k != nullptr && e.row.kind == k->id;
        const bool bearer = kb != nullptr && e.row.kind == kb->id;
        if (!ruler && !bearer) {
            continue;
        }
        const history::KindDef* kind = ruler ? k : kb;
        const std::int64_t sa = seq_of(kind, "artifact");
        const std::int64_t sc = seq_of(kind, "civilization");
        const std::int64_t sf = bearer ? seq_of(kind, "figure") : -1;
        Corruption c;
        c.event = e.row.id;
        c.year = e.row.year;
        for (const db::EventParticipantRow& p : e.participants) {
            c.artifact = p.role == sa ? p.entity_id : c.artifact;
            c.civ = p.role == sc ? p.entity_id : c.civ;
            c.figure = p.role == sf ? p.entity_id : c.figure;
        }
        if (ruler && ts >= 1 && static_cast<std::size_t>(ts) <= e.values.size()) {
            c.temper = e.values[static_cast<std::size_t>(ts - 1)];
        }
        const std::int64_t ds = ruler ? k->value_seq("deed") : 0;
        if (ds >= 1 && static_cast<std::size_t>(ds) <= e.values.size()) {
            c.deed = e.values[static_cast<std::size_t>(ds - 1)];
        }
        out.push_back(c);
    }
    return out;
}

// P5-11a 8: an event 119 (artifact_cast_out), read by the catalogue's roles
// and values.
struct CastOut {
    Id event = 0, year = 0, artifact = 0, civ = 0, figure = 0, role = 0, region = 0;
};

// Every event 119, ascending id.
std::vector<CastOut> cast_outs(const HistoryView& v) {
    std::vector<CastOut> out;
    const history::KindDef* k = v.catalogue().find("artifact_cast_out");
    if (k == nullptr) {
        return out;
    }
    const history::RoleDef* ra = k->find_role("artifact");
    const history::RoleDef* rc = k->find_role("civilization");
    const history::RoleDef* rf = k->find_role("figure");
    const std::int64_t vs = k->value_seq("role");
    for (const HistoryView::Event& e : v.events()) {
        if (e.row.kind != k->id) {
            continue;
        }
        CastOut c;
        c.event = e.row.id;
        c.year = e.row.year;
        c.region = e.row.region;
        for (const db::EventParticipantRow& p : e.participants) {
            c.artifact = ra != nullptr && p.role == ra->seq ? p.entity_id : c.artifact;
            c.civ = rc != nullptr && p.role == rc->seq ? p.entity_id : c.civ;
            c.figure = rf != nullptr && p.role == rf->seq ? p.entity_id : c.figure;
        }
        if (vs >= 1 && static_cast<std::size_t>(vs) <= e.values.size()) {
            c.role = e.values[static_cast<std::size_t>(vs - 1)];
        }
        out.push_back(c);
    }
    return out;
}

// 6.11: an artifact is evil when its god is of camp 2.
bool evil_artifact(const history::HistoryTables& t, const db::ArtifactRow& a) {
    if (a.god == 0) {
        return false;
    }
    const auto g = std::lower_bound(t.gods.begin(), t.gods.end(), a.god,
                                    [](const db::GodRow& r, Id x) { return r.id < x; });
    return g != t.gods.end() && g->id == a.god && g->camp == 2;
}

// P5-06 10.2: a figure's line of [figures], without its two leading spaces.
// P5-04a 21.5 item 4 (L-3): `reign_number` false (the summary's [figures])
// leaves out "reign <n>".
BlockLine figure_line(const HistoryView& v, const history::HistoryTables& t, const history::HistoryDigest& d,
                      const db::FigureRow& f, bool reign_number = true) {
    static const history::FigureDigest NO_DEEDS;
    const history::FigureDigest& g =
        f.id >= 1 && static_cast<std::uint64_t>(f.id) <= d.figures.size() ? d.figures[static_cast<std::size_t>(f.id - 1)]
                                                                           : NO_DEEDS;
    const std::string* adjective = v.race_adjective(f.race);
    BlockLine l{lit("f" + num(f.id) + " "), entity_segment(v, t, 6, f.id), lit(": " + std::string(history::figure_role_word(f.role)) + " of "),
                entity_segment(v, t, 3, f.civ), lit(", ")};
    // The name as text, not as a tagged reference (as "c<id> <name>").
    l[1] = txt(l[1].text);
    // P5-11b 5.4: a figure who cast out one relic and fell to another: its
    // resisting epithet before the corruption that replaced it.
    if (const Id earned = v.epithet_event(f.id); earned != 0) {
        const HistoryView::Event* ee = v.event(earned);
        const history::KindDef* ek = ee != nullptr ? v.catalogue().find_id(ee->row.kind) : nullptr;
        const bool by_corruption = ek != nullptr && (ek->key == "artifact_corrupted" || ek->key == "bearer_corrupted");
        if (by_corruption) {
            for (const CastOut& x : cast_outs(v)) {
                if (x.figure == f.id && x.event < earned) {
                    const std::string_view word = x.role == 1   ? "the Wise"
                                                  : x.role == 3 ? "the Unbowed"
                                                  : x.role == 4 ? "the Steadfast"
                                                                : "";
                    if (!word.empty()) {
                        const BlockLine note{lit(" (" + std::string(word) + " before "), event_ref(earned), lit(")")};
                        l.insert(l.begin() + 2, note.begin(), note.end());
                    }
                    break;
                }
            }
        }
    }
    l.push_back(adjective != nullptr ? txt(*adjective) : lit("?"));
    l.push_back(lit(", " + num(f.born) + "-" + (f.died ? num(*f.died) : std::string("E"))));
    const std::vector<Corruption> turned = corruptions(v);
    // P5-11a 8.6: the events 117 of its reign (it is the recorded ruler of
    // the ruled row open at the event), ascending.
    std::vector<const Corruption*> reign_turns;
    if (f.role == 1) {
        for (const Corruption& x : turned) {
            if (x.figure == 0 && x.civ == f.civ && v.ruler_at_event(x.civ, x.event) == f.id) {
                reign_turns.push_back(&x);
            }
        }
        std::string tag = " (" + (reign_number ? "reign " + num(f.reign_no) + ", " : std::string()) +
                          std::string(history::figure_temper_word(f.temper));
        // FA-01 10 F5 (b): a turn's temper word only when it differs from
        // the temper in force before it, else "dark".
        std::int64_t before = f.temper;
        for (const Corruption* x : reign_turns) {
            tag += ", " + (x->temper != before ? std::string(history::figure_temper_word(x->temper)) : std::string("dark")) +
                   " from " + num(x->year);
            before = x->temper;
        }
        l.push_back(lit(", reigned " + num(f.office_from) + "-" + reign_end(t, f.id) + tag + ")"));
    }
    bool first = true;
    const auto deed = [&]() {
        l.push_back(lit(first ? "; " : ", "));
        first = false;
    };
    if (g.wars_declared != 0) {
        deed();
        l.push_back(lit(pl(g.wars_declared, "war") + " declared"));
    }
    if (g.wars_won != 0) {
        deed();
        l.push_back(lit(num(g.wars_won) + " won"));
    }
    if (g.realms_conquered != 0) {
        deed();
        l.push_back(lit(pl(g.realms_conquered, "realm") + " conquered"));
    }
    if (g.battles_led != 0) {
        deed();
        l.push_back(lit(pl(g.battles_led, "battle") + " led, " + num(g.battles_won) + " won"));
    }
    for (const Id m : g.slew) {
        deed();
        l.push_back(lit("slew "));
        l.push_back(entity_segment(v, t, 8, m));
    }
    if (g.books != 0) {
        deed();
        l.push_back(lit(pl(g.books, "book")));
    }
    if (g.blight) {
        deed();
        l.push_back(lit("a blight"));
    }
    // r2 10 item 8: the corruptions of its reign (it is the recorded ruler of
    // the ruled row open at the event).
    // P5-11a 8.6: "corrupted by", the temper being in the reign tag.
    for (const Corruption* x : reign_turns) {
        deed();
        l.push_back(lit("corrupted by "));
        l.push_back(artifact_ref(v, t, x->artifact));  // integration E2: ar<id> <name>
        // P5-11b 10.3: the deed of that 117.
        if (x->deed != 0) {
            if (const Id de = history::deed_event_of(v, x->event); de != 0) {
                l.push_back(lit(", then " + std::string(history::dark_deed_word(x->deed)) + " "));
                l.push_back(event_ref(de));
            }
        }
    }
    // r3 10 item 9: a general's or hero's corruption.
    if (f.role == 3 || f.role == 4) {
        for (const Corruption& x : turned) {
            if (x.figure == f.id) {
                deed();
                l.push_back(lit("corrupted by "));
                l.push_back(artifact_ref(v, t, x.artifact));  // integration E2: ar<id> <name>
            }
        }
    }
    // FA-04 14.1 item 5: a ruler recorded by the deed order (its founding of an order, fit 0).
    if (f.role == 1) {
        const Id founded_kind = kind_id_of(v, "order_founded");
        for (const HistoryView::Event& e : v.events()) {
            if (e.row.kind == founded_kind && event_role(v, e, "founder") == f.id && event_value(v, e, "fit", -1) == 0) {
                deed();
                l.push_back(lit("founded "));
                l.push_back(named(v, 7, event_role(v, e, "order")));
            }
        }
    }
    // P5-11a 8.6: every role, an event 119 naming the figure.
    for (const CastOut& x : cast_outs(v)) {
        if (x.figure == f.id) {
            deed();
            l.push_back(lit("cast out "));
            l.push_back(artifact_ref(v, t, x.artifact));
        }
    }
    // P5-11 10 item 4 (full): every artifact it bore, and a smith's making.
    if (reign_number) {
        std::vector<Id> bore;
        for (const db::ArtifactHoldingRow& h : t.artifact_holdings) {  // (artifact, seq) order
            if (h.state == 2 && h.holder == f.id && (bore.empty() || bore.back() != h.artifact)) {
                bore.push_back(h.artifact);
            }
        }
        for (std::size_t k = 0; k < bore.size(); ++k) {
            l.push_back(lit(k == 0 ? "; bore " : ", "));
            l.push_back(Segment{SegmentKind::entity, std::string(), 10, bore[k]});
        }
        if (f.role == 8) {
            for (const db::ArtifactRow& a : t.artifacts) {
                if (a.maker == f.id && (a.maker_kind == 1 || a.maker_kind == 2)) {
                    l.push_back(lit("; made "));
                    l.push_back(Segment{SegmentKind::entity, std::string(), 10, a.id});
                }
            }
        }
    }
    const std::string when = f.died ? num(*f.died) + " " : std::string();
    switch (f.status) {
        case 1: l.push_back(lit("; alive")); break;
        case 2:
            if (g.host != 0) {
                l.push_back(lit("; in exile with "));
                l.push_back(entity_segment(v, t, 3, g.host));
            } else {
                l.push_back(lit("; in the wilds"));
            }
            break;
        case 3:
            l.push_back(lit("; died " + when));
            l.push_back(event_ref(f.death_event));
            break;
        case 4:
            l.push_back(lit("; fell in battle " + when));
            l.push_back(event_ref(f.death_event));
            l.push_back(lit(" in "));
            l.push_back(entity_segment(v, t, 5, f.death_region));
            break;
        case 5:
            l.push_back(lit("; slain by "));
            l.push_back(entity_segment(v, t, 8, g.slain_by));
            l.push_back(lit(" " + when));
            l.push_back(event_ref(f.death_event));
            break;
        case 6:
            l.push_back(lit("; fell with the realm " + when));
            l.push_back(event_ref(f.death_event));
            break;
        default: l.push_back(lit("; ?")); break;
    }
    return l;
}

// P5-06 10.3: "  rulers: <n> reigns, <k> recorded; first <ref>[; at the end
// <ref>]", then at full one line per recorded ruler.
std::vector<BlockLine> rulers_lines(const HistoryView& v, const history::HistoryTables& t, const db::CivilizationRow& c,
                                    HistoryLevel level) {
    const std::vector<const db::FigureRow*> rulers = rulers_of(t, c.id);
    std::int64_t reigns = 0;
    for (const db::FigureRow* f : rulers) {
        reigns = std::max(reigns, f->reign_no);
    }
    BlockLine head{lit("  rulers: " + pl(reigns, "reign") + ", " + num(static_cast<std::int64_t>(rulers.size())) +
                       " recorded")};
    if (!rulers.empty()) {
        head.push_back(lit("; first "));
        head.push_back(entity_segment(v, t, 6, rulers.front()->id));
        const db::FigureRow* last = nullptr;  // the ruler whose reign is open at E
        if (!c.ended_year) {
            for (const db::FigureRow* f : rulers) {
                const db::RelationRow* r = ruled_row(t, f->id);
                if (r != nullptr && !r->until) {
                    last = f;
                }
            }
        }
        if (last != nullptr) {
            head.push_back(lit("; at the end "));
            head.push_back(entity_segment(v, t, 6, last->id));
        }
    }
    std::vector<BlockLine> out;
    out.push_back(std::move(head));
    if (level != HistoryLevel::full) {
        return out;
    }
    for (const db::FigureRow* f : rulers) {
        out.push_back(BlockLine{lit("    "), entity_segment(v, t, 6, f->id),
                                lit(": " + num(f->office_from) + "-" + reign_end(t, f->id) + ", reign " +
                                    num(f->reign_no) + ", " + std::string(history::figure_temper_word(f->temper)))});
    }
    return out;
}

// --- P5-08 10: gods, cults and the deep as block lines --------------------------

// The first participant of `role` (by key) of e, or 0.
Id event_role(const HistoryView& v, const HistoryView::Event& e, std::string_view role) {
    const history::KindDef* k = v.catalogue().find_id(e.row.kind);
    const history::RoleDef* r = k != nullptr ? k->find_role(role) : nullptr;
    if (r == nullptr) {
        return 0;
    }
    for (const db::EventParticipantRow& p : e.participants) {  // seq order
        if (p.role == r->seq) {
            return p.entity_id;
        }
    }
    return 0;
}

// The value of key `key` of e, or `none`.
std::int64_t event_value(const HistoryView& v, const HistoryView::Event& e, std::string_view key, std::int64_t none) {
    const history::KindDef* k = v.catalogue().find_id(e.row.kind);
    const std::int64_t seq = k != nullptr ? k->value_seq(key) : 0;
    return seq >= 1 && static_cast<std::size_t>(seq) <= e.values.size() ? e.values[static_cast<std::size_t>(seq - 1)]
                                                                        : none;
}

// "<tag> <name>" with the view's name (empty when it has none).
Segment named(const HistoryView& v, Id type, Id id) {
    const std::optional<EntityType> et = history::entity_type_from_code(type);
    const std::string* n = et ? v.name(*et, id) : nullptr;
    return tagged_ref(type, id, n != nullptr ? *n : std::string());
}

Id kind_id_of(const HistoryView& v, std::string_view key) {
    const history::KindDef* k = v.catalogue().find(key);
    return k != nullptr ? k->id : -1;
}

// FA-01 16.1: how a vassal bond (a `vassal` row) ended: the event that
// ended it (its vassal_freed or vassal_absorbed; for a row closed by the
// overlord's ending event, the vassal_freed of the pair citing it when
// there is one; else the closing event) and its ending word.
struct BondEnd {
    Id event = 0;
    std::string_view word;
};
BondEnd vassal_bond_end(const HistoryView& v, const db::RelationRow& r) {
    static constexpr std::array<std::string_view, 7> HOW = {"won",     "truce",    "overlord fell", "overlord bowed",
                                                            "outgrew", "released", "let go"};
    if (!r.until) {
        return BondEnd{0, "standing"};
    }
    const Id freed = kind_id_of(v, "vassal_freed");
    const Id absorbed = kind_id_of(v, "vassal_absorbed");
    const auto freed_word = [&](const HistoryView::Event& e) -> std::string_view {
        const std::int64_t how = event_value(v, e, "how", -1);
        return how >= 0 && how <= 6 ? HOW[static_cast<std::size_t>(how)] : std::string_view("ended");
    };
    const HistoryView::Event* u = v.event(r.until_event);
    if (u == nullptr) {
        return BondEnd{r.until_event, "ended"};
    }
    if (u->row.kind == absorbed) {
        return BondEnd{u->row.id, "absorbed"};
    }
    if (u->row.kind == freed) {
        return BondEnd{u->row.id, freed_word(*u)};
    }
    const std::span<const HistoryView::Event> all = v.events();
    for (std::size_t i = static_cast<std::size_t>(r.until_event); i < all.size(); ++i) {
        const HistoryView::Event& e = all[i];
        if (e.row.kind != freed || event_role(v, e, "vassal") != r.a_id || event_role(v, e, "overlord") != r.b_id) {
            continue;
        }
        if (std::find(e.causes.begin(), e.causes.end(), r.until_event) != e.causes.end()) {
            return BondEnd{e.row.id, freed_word(e)};
        }
    }
    return BondEnd{r.until_event, "ended"};
}

std::string_view vassal_ending_word(const HistoryView& v, const db::RelationRow& r) {
    return vassal_bond_end(v, r).word;
}

constexpr std::array<std::string_view, 9> DOMAIN_WORDS = {"creation", "war",   "death", "harvest", "craft",
                                                    "wild",     "oaths", "lore",  "ruin"};
constexpr std::array<std::string_view, 5> ACT_KEYS = {"divine_bless", "divine_curse", "divine_champion",
                                                      "divine_monster", "divine_mark"};
constexpr std::array<std::string_view, 5> ACT_WORDS = {"bless", "curse", "champion", "monster", "mark"};

// Per god id (index id): its acts by kind in the order of 8.1.
std::vector<std::array<std::int64_t, 5>> acts_by_god(const HistoryView& v) {
    std::array<Id, 5> kinds{};
    for (std::size_t i = 0; i < kinds.size(); ++i) {
        kinds[i] = kind_id_of(v, ACT_KEYS[i]);
    }
    Id max_god = 0;
    for (const db::GodRow& g : v.god_rows()) {
        max_god = std::max(max_god, g.id);
    }
    std::vector<std::array<std::int64_t, 5>> out(static_cast<std::size_t>(max_god) + 1, std::array<std::int64_t, 5>{});
    for (const HistoryView::Event& e : v.events()) {
        for (std::size_t i = 0; i < kinds.size(); ++i) {
            if (e.row.kind != kinds[i]) {
                continue;
            }
            const Id g = event_role(v, e, "actor");
            if (g >= 1 && g <= max_god) {
                ++out[static_cast<std::size_t>(g)][i];
            }
        }
    }
    return out;
}

std::int64_t total_of(const std::array<std::int64_t, 5>& a) {
    std::int64_t n = 0;
    for (const std::int64_t x : a) {
        n += x;
    }
    return n;
}

// The cult of god g with the largest id, or nullptr.
const db::FactionRow* cult_of_god(const history::HistoryTables& t, Id g) {
    const db::FactionRow* out = nullptr;
    for (const db::FactionRow& f : t.factions) {
        out = f.god == g && f.kind == 1 ? &f : out;  // FA-04 19.3: a cult (kind 1), never a holy order's god
    }
    return out;
}

// 10 item 2: "g<id> <name> <title> (<camp>, <domain>): acts <n>[ (<kind>
// <k>, ...)][; cult fa<id> <name>]".
BlockLine god_line(const history::HistoryTables& t, const db::GodRow& g,
                   const std::array<std::int64_t, 5>& acts) {
    BlockLine l{tagged_ref(2, g.id, g.name), lit(" "), txt(g.title),
                lit(" (" + std::string(word(CAMP, g.camp, 0)) + ", " + std::string(word(DOMAIN_WORDS, g.domain, 1)) +
                    "): acts " + num(total_of(acts)))};
    std::string kinds;
    for (std::size_t i = 0; i < acts.size(); ++i) {
        if (acts[i] > 0) {
            kinds += (kinds.empty() ? " (" : ", ") + std::string(ACT_WORDS[i]) + " " + num(acts[i]);
        }
    }
    if (!kinds.empty()) {
        l.push_back(lit(kinds + ")"));
    }
    if (const db::FactionRow* f = cult_of_god(t, g.id)) {
        l.push_back(lit("; cult "));
        l.push_back(tagged_ref(7, f->id, f->name));
    }
    return l;
}

// The relation rows of `kind` with faction f as a, open at E or closed by
// the cult's ending event, by (since, b).
std::vector<const db::RelationRow*> cult_rows(const history::HistoryTables& t, const db::FactionRow& f,
                                              std::string_view kind) {
    std::vector<const db::RelationRow*> rows;
    for (const db::RelationRow& r : t.relations) {
        if (r.kind == kind && r.a_type == 7 && r.a_id == f.id &&
            (!r.until || (f.ending_event != 0 && r.until_event == f.ending_event))) {
            rows.push_back(&r);
        }
    }
    std::stable_sort(rows.begin(), rows.end(), [](const db::RelationRow* a, const db::RelationRow* b) {
        return a->since != b->since ? a->since < b->since : a->b_id < b->b_id;
    });
    return rows;
}

// FA-02 1: the following word of f at E, 0 religion, 1 cult, 2 hidden
// cult, 3 ended (the order of the summary).
std::int64_t following_rank(const history::HistoryTables& t, const db::FactionRow& f) {
    if (f.status == 3) {
        return 3;
    }
    if (f.status == 2) {
        return 2;
    }
    for (const db::RelationRow& r : t.relations) {
        if (r.kind == "faith_of" && r.a_type == 7 && r.a_id == f.id && !r.until) {
            return 0;
        }
    }
    return 1;
}

constexpr std::array<std::string_view, 4> FOLLOWING_WORDS = {"religion", "cult", "hidden cult", "ended"};

// FA-02 13.1 item 2: "fa<id> <name>, of g<id> <name>: <word>; founded <year>
// e<id> by f<id> <name> at si<id> <temple> in s<id> <name>[; religion of
// <realms with since>][; cult in <realms>][; hidden in <settlements with
// since>][; spread <m>[: <realm> <year>, ...[ and <j> more]]]; <end part>".
BlockLine cult_line(const HistoryView& v, const history::HistoryTables& t, const db::FactionRow& f,
                    HistoryLevel level) {
    BlockLine l{tagged_ref(7, f.id, f.name), lit(", of "), named(v, 2, f.god),
                lit(": " + std::string(FOLLOWING_WORDS[static_cast<std::size_t>(following_rank(t, f))]) +
                    "; founded " + num(f.founded_year) + " "),
                event_ref(f.founding_event), lit(" by "), named(v, 6, f.founder), lit(" at "), named(v, 9, f.seat)};
    const Id seat_settlement = f.seat >= 1 && static_cast<std::uint64_t>(f.seat) <= t.sites.size()
                                   ? t.sites[static_cast<std::size_t>(f.seat - 1)].settlement
                                   : 0;
    if (seat_settlement != 0) {
        l.push_back(lit(" in "));
        l.push_back(named(v, 4, seat_settlement));
    }
    const std::vector<const db::RelationRow*> faith = cult_rows(t, f, "faith_of");
    for (std::size_t k = 0; k < faith.size(); ++k) {
        l.push_back(lit(k == 0 ? "; religion of " : ", "));
        l.push_back(named(v, 3, faith[k]->b_id));
        l.push_back(lit(" since " + num(faith[k]->since)));
    }
    bool first = true;
    for (const db::RelationRow* r : cult_rows(t, f, "cult_in")) {
        const bool religion = std::any_of(faith.begin(), faith.end(),
                                          [r](const db::RelationRow* x) { return x->b_id == r->b_id; });
        if (religion) {
            continue;
        }
        l.push_back(lit(first ? "; cult in " : ", "));
        l.push_back(named(v, 3, r->b_id));
        first = false;
    }
    std::vector<const db::RelationRow*> hidden = cult_rows(t, f, "hidden_in");
    std::stable_sort(hidden.begin(), hidden.end(),
                     [](const db::RelationRow* a, const db::RelationRow* b) { return a->b_id < b->b_id; });
    for (std::size_t k = 0; k < hidden.size(); ++k) {
        l.push_back(lit(k == 0 ? "; hidden in " : ", "));
        l.push_back(named(v, 4, hidden[k]->b_id));
        l.push_back(lit(" since " + num(hidden[k]->since)));
    }
    // r2: the refuges (kind 7 opened by a 131) open at E, or for an ended
    // following those its ending event closed; ascending site.
    const Id uncovered = kind_id_of(v, "cult_uncovered");
    bool first_refuge = true;
    for (const db::SiteRow& s : t.sites) {
        const HistoryView::Event* o = s.kind == 7 ? v.event(s.origin_event) : nullptr;
        if (o == nullptr || o->row.kind != uncovered || event_role(v, *o, "faction") != f.id ||
            (s.ended_year && !(f.ending_event != 0 && s.ending_event == f.ending_event))) {
            continue;
        }
        l.push_back(lit(first_refuge ? "; refuge at " : ", "));
        l.push_back(named(v, 9, s.id));
        l.push_back(lit(" since " + num(s.origin_year)));
        first_refuge = false;
    }
    const Id spread = kind_id_of(v, "cult_spread");
    std::vector<const HistoryView::Event*> spreads;
    for (const HistoryView::Event& e : v.events()) {
        if (e.row.kind == spread && event_role(v, e, "faction") == f.id) {
            spreads.push_back(&e);
        }
    }
    if (!spreads.empty()) {
        l.push_back(lit("; spread " + num(static_cast<std::int64_t>(spreads.size())) + ": "));
        const std::size_t shown = level == HistoryLevel::full ? spreads.size() : std::min<std::size_t>(spreads.size(), 4);
        for (std::size_t k = 0; k < shown; ++k) {
            if (k > 0) {
                l.push_back(lit(", "));
            }
            l.push_back(named(v, 3, event_role(v, *spreads[k], "civilization")));
            l.push_back(lit(" " + num(spreads[k]->row.year)));
        }
        if (shown < spreads.size()) {
            l.push_back(lit(" and " + num(static_cast<std::int64_t>(spreads.size() - shown)) + " more"));
        }
    }
    if (f.status == 1) {
        l.push_back(lit("; present"));
    } else if (f.status == 2) {
        // The cult_suppressed naming it with hidden 1 (9: exactly one).
        const Id suppressed = kind_id_of(v, "cult_suppressed");
        for (const HistoryView::Event& e : v.events()) {
            if (e.row.kind == suppressed && event_role(v, e, "faction") == f.id &&
                event_value(v, e, "hidden", 0) == 1) {
                l.push_back(lit("; hidden at "));
                l.push_back(named(v, 9, event_role(v, e, "sanctum")));
                l.push_back(lit(" since " + num(e.row.year) + " "));
                l.push_back(event_ref(e.row.id));
                break;
            }
        }
    } else {
        l.push_back(lit("; ended " + num(f.ended_year.value_or(0)) + " "));
        l.push_back(event_ref(f.ending_event));
        l.push_back(lit(f.ending == 1 ? " suppressed" : " its realms fell"));
    }
    return l;
}

// A part "<head><entry>[, <entry>...][ and <n> more]" of at most
// REALM_PART_MAX entries, each "<segment> e<id>" (10 item 4, 12.1 item 2).
constexpr std::size_t REALM_PART_MAX = 4;
struct PartEntry {
    BlockLine what;
    Id event = 0;
};
void append_part(BlockLine& l, bool& first, std::string_view head, const std::vector<PartEntry>& entries) {
    if (entries.empty()) {
        return;
    }
    l.push_back(lit(std::string(first ? "" : "; ") + std::string(head)));
    first = false;
    for (std::size_t k = 0; k < entries.size() && k < REALM_PART_MAX; ++k) {
        if (k > 0) {
            l.push_back(lit(", "));
        }
        l.insert(l.end(), entries[k].what.begin(), entries[k].what.end());
        l.push_back(lit(" "));
        l.push_back(event_ref(entries[k].event));
    }
    if (entries.size() > REALM_PART_MAX) {
        l.push_back(lit(" and " + num(static_cast<std::int64_t>(entries.size() - REALM_PART_MAX)) + " more"));
    }
}

// --- FA-03 13.1: the guilds ---------------------------------------------------------------------------

// The owner of settlement u at year y from its census rows (the latest row
// at or before y; the settlement row's owner when it has none).
Id owner_at(const history::HistoryTables& t, Id u, std::int64_t y) {
    Id owner = -1;
    const auto lo = std::lower_bound(t.census.begin(), t.census.end(), u,
                                     [](const db::SettlementCensusRow& r, Id s) { return r.settlement < s; });
    for (auto it = lo; it != t.census.end() && it->settlement == u && it->year <= y; ++it) {
        owner = it->owner_civ;
    }
    if (owner < 0) {
        for (const db::SettlementRow& s : t.settlements) {
            owner = s.id == u ? s.founder_civ : owner;
        }
    }
    return owner;
}

const db::GuildKindRow* guild_kind_row(const history::HistoryTables& t, Id kind) {
    for (const db::GuildKindRow& g : t.guild_kinds) {
        if (g.id == kind) {
            return &g;
        }
    }
    return nullptr;
}

// FA-04: faction f is a guild (kind 2); the chapter rows of orders are not a guild's.
bool is_guild_faction(const history::HistoryTables& t, Id f) {
    for (const db::FactionRow& r : t.factions) {
        if (r.id == f) {
            return r.kind == 2;
        }
    }
    return false;
}

// The open chapter rows of guild g at E, ascending settlement.
std::vector<const db::RelationRow*> open_chapters(const history::HistoryTables& t, Id g) {
    std::vector<const db::RelationRow*> out;
    for (const db::RelationRow& r : t.relations) {
        if (r.kind == "chapter" && r.a_id == g && !r.until) {
            out.push_back(&r);
        }
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const db::RelationRow* a, const db::RelationRow* b) { return a->b_id < b->b_id; });
    return out;
}

Id settlement_owner(const history::HistoryTables& t, Id u) {
    for (const db::SettlementRow& s : t.settlements) {
        if (s.id == u) {
            return s.owner_civ;
        }
    }
    return 0;
}

constexpr std::array<std::string_view, 9> FIT_WORDS = {
    "a general",   "a hero",          "a caster of a tower", "a claimant in exile",     "an exile",
    "a forsworn hero", "a butcher", "an exile of a dark deed", "a founder of record"};

// 13.1 item 2: "fa<id> <name>, <title>[, hidden][, renegade]: founded <year>
// e<id> by f<id> <name> (<fit word>) in s<id> <name> of c<id> <name>; house
// si<id> <name> in s<id> <name>; chapters at E <k> in <j> realms[: c<id>
// <name> <k1>[, ...][ and <q> more]][; driven out of c<id> <name> <year>[,
// ...]][; houses moved <h>]".
BlockLine guild_line(const HistoryView& v, const history::HistoryTables& t, const db::FactionRow& f,
                     HistoryLevel level) {
    const db::GuildKindRow* gk = guild_kind_row(t, f.subkind);
    const HistoryView::Event* founding = v.event(f.founding_event);
    const std::int64_t fit = founding != nullptr ? event_value(v, *founding, "fit", 0) : 0;
    const bool renegade = founding != nullptr && event_value(v, *founding, "renegade", 0) == 1;
    std::string head = ", " + (gk != nullptr ? gk->title : std::string("?"));
    head += gk != nullptr && gk->hidden == 1 ? ", hidden" : "";
    head += renegade ? ", renegade" : "";
    BlockLine l{tagged_ref(7, f.id, f.name), txt(head), lit(": founded " + num(f.founded_year) + " "),
                event_ref(f.founding_event), lit(" by "), named(v, 6, f.founder),
                lit(" (" + std::string(FIT_WORDS[static_cast<std::size_t>(std::clamp<std::int64_t>(fit, 0, 8))]) +
                    ") in ")};
    const Id place = founding != nullptr ? founding->row.settlement : 0;
    l.push_back(named(v, 4, place));
    l.push_back(lit(" of "));
    l.push_back(named(v, 3, f.civ));
    // The open house (a kind 8 site of the guild, open at E).
    for (const db::SiteRow& s : t.sites) {
        const HistoryView::Event* o = s.kind == 8 && !s.ended_year ? v.event(s.origin_event) : nullptr;
        if (o != nullptr && event_role(v, *o, "guild") == f.id) {
            l.push_back(lit("; house "));
            l.push_back(named(v, 9, s.id));
            l.push_back(lit(" in "));
            l.push_back(named(v, 4, s.settlement));
        }
    }
    const std::vector<const db::RelationRow*> open = open_chapters(t, f.id);
    std::map<Id, std::int64_t> by_realm;
    for (const db::RelationRow* r : open) {
        const Id o = settlement_owner(t, r->b_id);
        if (o != 0) {
            ++by_realm[o];
        }
    }
    std::vector<std::pair<Id, std::int64_t>> realms(by_realm.begin(), by_realm.end());
    std::stable_sort(realms.begin(), realms.end(),
                     [](const auto& a, const auto& b) { return a.second != b.second ? a.second > b.second : a.first < b.first; });
    l.push_back(lit("; chapters at E " + num(static_cast<std::int64_t>(open.size())) + " in " +
                    num(static_cast<std::int64_t>(realms.size())) + " realms"));
    const std::size_t shown = level == HistoryLevel::full ? realms.size() : std::min<std::size_t>(realms.size(), 4);
    for (std::size_t k = 0; k < shown; ++k) {
        l.push_back(lit(k == 0 ? ": " : ", "));
        l.push_back(named(v, 3, realms[k].first));
        l.push_back(lit(" " + num(realms[k].second)));
    }
    if (shown < realms.size()) {
        l.push_back(lit(" and " + num(static_cast<std::int64_t>(realms.size() - shown)) + " more"));
    }
    const Id driven = kind_id_of(v, "guild_driven_out");
    const Id moved = kind_id_of(v, "guild_house_moved");
    const Id opened = kind_id_of(v, "chapter_opened");
    bool first = true;
    std::int64_t moves = 0;
    for (const HistoryView::Event& e : v.events()) {
        if (e.row.kind == driven && event_role(v, e, "guild") == f.id) {
            l.push_back(lit(first ? "; driven out of " : ", "));
            l.push_back(named(v, 3, event_role(v, e, "civilization")));
            l.push_back(lit(" " + num(e.row.year)));
            first = false;
            // FA-03a 4.1: the towns it was driven from, and its return.
            const history::KindDef* kd = v.catalogue().find_id(e.row.kind);
            const history::RoleDef* town_role = kd != nullptr ? kd->find_role("settlement") : nullptr;
            bool first_town = true;
            for (const db::EventParticipantRow& p : e.participants) {
                if (town_role != nullptr && p.role == town_role->seq) {
                    l.push_back(lit(first_town ? " (" : ", "));
                    l.push_back(named(v, 4, p.entity_id));
                    first_town = false;
                }
            }
            if (!first_town) {
                l.push_back(lit(")"));
            }
            for (const HistoryView::Event& r : v.events()) {
                if (r.row.kind == opened && r.row.id > e.row.id && event_value(v, r, "how", 0) == 5 &&
                    std::find(r.causes.begin(), r.causes.end(), e.row.id) != r.causes.end()) {
                    l.push_back(lit(", returned " + num(r.row.year) + " "));
                    l.push_back(named(v, 4, r.row.settlement));
                    break;
                }
            }
        } else if (e.row.kind == moved && event_role(v, e, "guild") == f.id) {
            ++moves;
        }
    }
    if (moves > 0) {
        l.push_back(lit("; houses moved " + num(moves)));
    }
    return l;
}

// 13.1 item 2 (full): "    s<id> <name> (c<id> <name>) since <year> e<id>".
std::vector<BlockLine> guild_chapter_lines(const HistoryView& v, const history::HistoryTables& t, Id g) {
    std::vector<BlockLine> out;
    for (const db::RelationRow* r : open_chapters(t, g)) {
        out.push_back({lit("    "), named(v, 4, r->b_id), lit(" ("), named(v, 3, settlement_owner(t, r->b_id)),
                       lit(") since " + num(r->since) + " "), event_ref(r->since_event)});
    }
    return out;
}

// 13.1 item 3, FA-03a 4.4: "  guilds: fa<id> <name> (<title>) <k>[, ...]",
// the title's first letter lower-case: the guilds with open
// chapters in the realm's settlements at E, or at its end (the rows in force
// in its last year in the settlements it owned then); empty when none.
BlockLine realm_guilds_line(const HistoryView& /*v*/, const history::HistoryTables& t, const db::CivilizationRow& c) {
    std::map<Id, std::int64_t> count;
    for (const db::RelationRow& r : t.relations) {
        if (r.kind != "chapter" || !is_guild_faction(t, r.a_id)) {  // FA-04: not an order's
            continue;
        }
        bool held = false;
        if (!c.ended_year) {
            held = !r.until && settlement_owner(t, r.b_id) == c.id;
        } else {
            const std::int64_t y = std::max<std::int64_t>(0, *c.ended_year - 1);
            held = r.since <= y && (!r.until || y < *r.until) && owner_at(t, r.b_id, y) == c.id;
        }
        if (held) {
            ++count[r.a_id];
        }
    }
    if (count.empty()) {
        return {};
    }
    BlockLine l{lit("  guilds: ")};
    bool first = true;
    for (const auto& [g, k] : count) {  // ascending faction id
        if (!first) {
            l.push_back(lit(", "));
        }
        first = false;
        std::string name;
        Id subkind = 0;
        for (const db::FactionRow& f : t.factions) {
            name = f.id == g ? f.name : name;
            subkind = f.id == g ? f.subkind : subkind;
        }
        std::string title = "?";
        if (const db::GuildKindRow* gk = guild_kind_row(t, subkind); gk != nullptr && !gk->title.empty()) {
            title = gk->title;
            if (title[0] >= 'A' && title[0] <= 'Z') {
                title[0] = static_cast<char>(title[0] - 'A' + 'a');
            }
        }
        l.push_back(tagged_ref(7, g, name));
        l.push_back(lit(" ("));
        l.push_back(txt(title));
        l.push_back(lit(") " + num(k)));
    }
    return l;
}

// --- FA-04 14.1: the knightly orders ---------------------------------------------------------------------

// The kind 9 sites of order o (by the `order` role of their origin event), ascending id.
std::vector<const db::SiteRow*> order_seats(const HistoryView& v, const history::HistoryTables& t, Id o) {
    std::vector<const db::SiteRow*> out;
    for (const db::SiteRow& s : t.sites) {
        const HistoryView::Event* e = s.kind == 9 ? v.event(s.origin_event) : nullptr;
        if (e != nullptr && event_role(v, *e, "order") == o) {
            out.push_back(&s);
        }
    }
    return out;
}

// The open chapter rows of order o at E, ascending settlement.
std::vector<const db::RelationRow*> order_open_chapters(const history::HistoryTables& t, Id o) {
    std::vector<const db::RelationRow*> out;
    for (const db::RelationRow& r : t.relations) {
        if (r.kind == "chapter" && r.a_type == static_cast<Id>(EntityType::faction) && r.a_id == o && !r.until) {
            out.push_back(&r);
        }
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const db::RelationRow* a, const db::RelationRow* b) { return a->b_id < b->b_id; });
    return out;
}

// The serves row of order o in force at E, or nullptr.
const db::RelationRow* order_serves_at_end(const history::HistoryTables& t, Id o) {
    for (const db::RelationRow& r : t.relations) {
        if (r.kind == "serves" && r.a_type == static_cast<Id>(EntityType::faction) && r.a_id == o && !r.until) {
            return &r;
        }
    }
    return nullptr;
}

constexpr std::array<std::string_view, 3> ORDER_FIT_WORDS = {"a ruler", "a hero", "a champion"};

// 14.1 item 2: "fa<id> <name> (<charge word>): founded <year> e<id> by f<id> <name> (<fit word>) for c<id> <name>;
// sworn to <tag> <name>; seat si<id> <name>[ in s<id> <name>]; <state>[; masters f<id> <name>[, ...]][; fought
// <n>[, decisive <d>]][; chapters at E <k>: c<id> <name>[, ...]]" (FA-04a 8 item 2: the fought part).
BlockLine order_line(const HistoryView& v, const history::HistoryTables& t, const db::FactionRow& f) {
    const HistoryView::Event* founding = v.event(f.founding_event);
    const std::int64_t fit = founding != nullptr ? event_value(v, *founding, "fit", 0) : 0;
    BlockLine l{tagged_ref(7, f.id, f.name), lit(" (" + std::string(history::order_charge_word(f.subkind)) + "): founded " +
                                                 num(f.founded_year) + " "),
                event_ref(f.founding_event), lit(" by "), named(v, 6, f.founder),
                lit(" (" + std::string(ORDER_FIT_WORDS[static_cast<std::size_t>(std::clamp<std::int64_t>(fit, 0, 2))]) +
                    ") for "),
                named(v, 3, f.civ), lit("; sworn to ")};
    // The oath, by the sworn row (2.1).
    Id oath_type = 0, oath = 0;
    for (const db::RelationRow& r : t.relations) {
        if (r.kind == "sworn" && r.a_type == static_cast<Id>(EntityType::faction) && r.a_id == f.id) {
            oath_type = r.b_type;
            oath = r.b_id;
        }
    }
    l.push_back(oath_type == 10 ? artifact_ref(v, t, oath) : named(v, oath_type, oath));
    // The seat: the open one at E, else the last.
    const std::vector<const db::SiteRow*> seats = order_seats(v, t, f.id);
    const db::SiteRow* seat = nullptr;
    for (const db::SiteRow* s : seats) {
        seat = !s->ended_year || seat == nullptr || seat->ended_year ? s : seat;
    }
    if (seat != nullptr) {
        l.push_back(lit("; seat "));
        l.push_back(named(v, 9, seat->id));
        if (seat->settlement != 0) {
            l.push_back(lit(" in "));
            l.push_back(named(v, 4, seat->settlement));
        }
    }
    const db::RelationRow* serves = order_serves_at_end(t, f.id);
    if (f.status == 1 && serves != nullptr) {
        l.push_back(lit("; serving "));
        l.push_back(named(v, 3, serves->b_id));
    } else if (f.status == 4 && serves != nullptr) {
        l.push_back(lit("; in exile with "));
        l.push_back(named(v, 3, serves->b_id));
        l.push_back(lit(" since " + num(serves->since)));
    } else if (f.status == 5) {
        std::int64_t since = 0;
        const Id bereft = kind_id_of(v, "order_bereft");
        for (const HistoryView::Event& e : v.events()) {
            if (e.row.kind == bereft && event_role(v, e, "order") == f.id && event_value(v, e, "outcome", -1) == 0) {
                since = e.row.year;
            }
        }
        l.push_back(lit("; keeping watch since " + num(since)));
    } else if (f.status == 3) {
        l.push_back(lit("; disbanded " + num(f.ended_year.value_or(0)) + " "));
        l.push_back(event_ref(f.ending_event));
    }
    const Id master = kind_id_of(v, "order_master");
    bool first = true;
    for (const HistoryView::Event& e : v.events()) {
        if (e.row.kind == master && event_role(v, e, "order") == f.id) {
            l.push_back(lit(first ? "; masters " : ", "));
            l.push_back(named(v, 6, event_role(v, e, "figure")));
            first = false;
        }
    }
    // FA-04a 8 item 2: the order's 137s and those with decisive 1.
    const Id fought = kind_id_of(v, "order_fought");
    std::int64_t n_fought = 0, n_decisive = 0;
    for (const HistoryView::Event& e : v.events()) {
        if (e.row.kind == fought && event_role(v, e, "order") == f.id) {
            ++n_fought;
            n_decisive += event_value(v, e, "decisive", 0) == 1 ? 1 : 0;
        }
    }
    if (n_fought > 0) {
        l.push_back(lit("; fought " + num(n_fought) + (n_decisive > 0 ? ", decisive " + num(n_decisive) : std::string())));
    }
    const std::vector<const db::RelationRow*> open = order_open_chapters(t, f.id);
    if (!open.empty()) {
        l.push_back(lit("; chapters at E " + num(static_cast<std::int64_t>(open.size()))));
        bool first_realm = true;
        for (const db::RelationRow* r : open) {
            l.push_back(lit(first_realm ? ": " : ", "));
            l.push_back(named(v, 3, settlement_owner(t, r->b_id)));
            first_realm = false;
        }
    }
    return l;
}

// 14.1 item 2 (full): "    si<id> <name> <from>-<to or E> (<ending word or open>)", ascending id.
std::vector<BlockLine> order_seat_lines(const HistoryView& v, const history::HistoryTables& t, Id o) {
    std::vector<BlockLine> out;
    for (const db::SiteRow* s : order_seats(v, t, o)) {
        const std::string to = s->ended_year ? num(*s->ended_year) : std::string("E");
        const std::string how = !s->ended_year ? "open" : (s->ending == 9 ? "taken" : "abandoned");
        out.push_back({lit("    "), named(v, 9, s->id), lit(" " + num(s->origin_year) + "-" + to + " (" + how + ")")});
    }
    return out;
}

// P6-01 7 item 1 (FA-05 audit A5): for each order id, its 136 (founder) and 140 (figure) events in ascending id as
// (year, figure), built in one pass over the events once per report.
using OrderMasters = std::map<Id, std::vector<std::pair<std::int64_t, Id>>>;

OrderMasters order_masters(const HistoryView& v) {
    const Id founded = kind_id_of(v, "order_founded"), master = kind_id_of(v, "order_master");
    OrderMasters out;
    for (const HistoryView::Event& e : v.events()) {  // ascending id, non-decreasing year
        if ((e.row.kind != founded && e.row.kind != master) || e.row.kind == 0) {
            continue;
        }
        out[event_role(v, e, "order")].emplace_back(e.row.year,
                                                    event_role(v, e, e.row.kind == founded ? "founder" : "figure"));
    }
    return out;
}

// FA-05 6 item 7: M(o, Y) as the report reads it, the figure of o's latest 136 (founder) or 140 (figure) with year at
// most y, when that figure has not died by y; 0 otherwise.
Id report_master_of(const OrderMasters& masters, const history::HistoryTables& t, Id o, std::int64_t y) {
    Id m = 0;
    if (const auto it = masters.find(o); it != masters.end()) {
        for (const auto& [year, figure] : it->second) {  // ascending id
            if (year <= y) {
                m = figure;
            }
        }
    }
    for (const db::FigureRow& f : t.figures) {
        if (f.id == m) {
            return !f.died || *f.died > y ? m : 0;
        }
    }
    return 0;
}

// 14.1 item 3: "  orders: fa<id> <name> (<charge word>)[, ...]" for the orders serving the realm at E (or in its
// last year), then " sworn to it: fa<id> <name> (<state word>)[, ...]" for the orders of charge 1 or 6 sworn to it that
// serve elsewhere or keep watch; empty when both are. FA-05 6 item 7: a serving order's entry reads
// "fa<id> <name> (<charge word>, master f<id> <name>)" when M(o, Y) is not 0.
// P6-02 14.1 item 3: "  roads: <n> built (<o> open)[; harbours si<id> <name>[, ...]][; landfalls on L<l>
// <year>[, ...]]", empty when the realm built no road, no harbour and made no landfall.
BlockLine realm_roads_line(const HistoryView& v, const history::HistoryTables& t, const db::CivilizationRow& c) {
    const Id built = kind_id_of(v, "road_built"), landfall = kind_id_of(v, "landfall");
    std::int64_t n = 0, open = 0;
    std::vector<std::pair<std::int64_t, std::int64_t>> landfalls;  // (landmass, year)
    for (const HistoryView::Event& e : v.events()) {
        if (e.row.kind == built && event_role(v, e, "builder") == c.id) {
            ++n;
            for (const db::RelationRow& r : t.relations) {
                open += r.kind == "road" && r.since_event == e.row.id && !r.until ? 1 : 0;
            }
        } else if (e.row.kind == landfall && event_role(v, e, "civilization") == c.id) {
            landfalls.emplace_back(event_value(v, e, "landmass", 0), e.row.year);
        }
    }
    std::vector<Id> harbours;
    for (const db::SiteRow& x : t.sites) {
        if (x.kind == 10 && x.founder_civ == c.id) {
            harbours.push_back(x.id);
        }
    }
    if (n == 0 && harbours.empty() && landfalls.empty()) {
        return {};
    }
    BlockLine l{lit("  roads: " + num(n) + " built (" + num(open) + " open)")};
    for (std::size_t i = 0; i < harbours.size(); ++i) {
        l.push_back(lit(i == 0 ? "; harbours " : ", "));
        l.push_back(named(v, 9, harbours[i]));
    }
    for (std::size_t i = 0; i < landfalls.size(); ++i) {
        l.push_back(lit((i == 0 ? std::string("; landfalls on L") : std::string(", L")) + num(landfalls[i].first) + " " +
                        num(landfalls[i].second)));
    }
    return l;
}

BlockLine realm_orders_line(const HistoryView& v, const history::HistoryTables& t, const OrderMasters& masters,
                            const db::CivilizationRow& c) {
    std::vector<Id> serving;
    for (const db::RelationRow& r : t.relations) {
        if (r.kind != "serves" || r.b_id != c.id) {
            continue;
        }
        bool held = false;
        if (!c.ended_year) {
            held = !r.until;
        } else {
            const std::int64_t y = std::max<std::int64_t>(0, *c.ended_year - 1);
            held = r.since <= y && (!r.until || y < *r.until);
        }
        if (held) {
            serving.push_back(r.a_id);
        }
    }
    std::stable_sort(serving.begin(), serving.end());
    serving.erase(std::unique(serving.begin(), serving.end()), serving.end());
    const std::int64_t y_read = c.ended_year ? std::max<std::int64_t>(0, *c.ended_year - 1) : t.end_year;
    std::vector<Id> sworn;
    for (const db::RelationRow& r : t.relations) {
        if (r.kind == "sworn" && r.b_type == static_cast<Id>(EntityType::civilization) && r.b_id == c.id &&
            std::find(serving.begin(), serving.end(), r.a_id) == serving.end()) {
            const db::RelationRow* s = order_serves_at_end(t, r.a_id);
            for (const db::FactionRow& f : t.factions) {
                if (f.id == r.a_id && f.kind == 3 && (f.subkind == 1 || f.subkind == 6) && (f.status == 5 || (s != nullptr && s->b_id != c.id))) {
                    sworn.push_back(f.id);
                }
            }
        }
    }
    if (serving.empty() && sworn.empty()) {
        return {};
    }
    const auto entry = [&v, &t, &masters, y_read](Id o, bool state) {
        BlockLine x;
        for (const db::FactionRow& f : t.factions) {
            if (f.id == o) {
                x.push_back(tagged_ref(7, o, f.name));
                x.push_back(lit(" (" + std::string(state ? history::order_state_word(f.status) : history::order_charge_word(f.subkind))));
                if (const Id m = state ? 0 : report_master_of(masters, t, o, y_read); m != 0) {
                    // integration ruling L-C5 (proposed): the master's display name (regnal number, epithets), as
                    // the order block's masters and the reference
                    x.push_back(lit(", master "));
                    x.push_back(named(v, 6, m));
                }
                x.push_back(lit(")"));
            }
        }
        return x;
    };
    BlockLine l{lit("  orders:")};
    for (std::size_t i = 0; i < serving.size(); ++i) {
        l.push_back(lit(i == 0 ? " " : ", "));
        for (Segment& g : entry(serving[i], false)) {
            l.push_back(std::move(g));
        }
    }
    for (std::size_t i = 0; i < sworn.size(); ++i) {
        l.push_back(lit(i == 0 ? (serving.empty() ? " sworn to it: " : "; sworn to it: ") : ", "));
        for (Segment& g : entry(sworn[i], true)) {
            l.push_back(std::move(g));
        }
    }
    return l;
}

// 10 item 4: "  gods: blessed by ...; cursed by ...; champion ...; sent ...;
// marked ..."; empty when no act names the realm.
BlockLine realm_gods_line(const HistoryView& v, Id c) {
    std::array<Id, 5> kinds{};
    for (std::size_t i = 0; i < kinds.size(); ++i) {
        kinds[i] = kind_id_of(v, ACT_KEYS[i]);
    }
    std::array<std::vector<PartEntry>, 5> parts;
    for (const HistoryView::Event& e : v.events()) {
        for (std::size_t i = 0; i < kinds.size(); ++i) {
            if (e.row.kind != kinds[i] || event_role(v, e, "civilization") != c) {
                continue;
            }
            const Id who = i == 2 ? event_role(v, e, "figure") : i == 3 ? event_role(v, e, "monster")
                                                               : i == 4 ? event_role(v, e, "site")
                                                                        : event_role(v, e, "actor");
            const Id type = i == 2 ? 6 : i == 3 ? 8 : i == 4 ? 9 : 2;
            parts[i].push_back(PartEntry{BlockLine{named(v, type, who)}, e.row.id});
        }
    }
    BlockLine l{lit("  gods: ")};
    bool first = true;
    static constexpr std::array<std::string_view, 5> HEADS = {"blessed by ", "cursed by ", "champion ", "sent ",
                                                              "marked "};
    for (std::size_t i = 0; i < parts.size(); ++i) {
        append_part(l, first, HEADS[i], parts[i]);
    }
    return first ? BlockLine{} : l;
}

// 10 item 4: "  faith: fa<id> <name> since <year> e<id>[, ...]"; empty when
// the realm never had one.
BlockLine realm_faith_line(const HistoryView& v, const history::HistoryTables& t, Id c) {
    std::vector<const db::RelationRow*> rows;
    for (const db::RelationRow& r : t.relations) {
        if (r.kind == "faith_of" && r.b_type == 3 && r.b_id == c) {
            rows.push_back(&r);
        }
    }
    std::stable_sort(rows.begin(), rows.end(), [](const db::RelationRow* a, const db::RelationRow* b) {
        return a->since != b->since ? a->since < b->since : a->a_id < b->a_id;
    });
    if (rows.empty()) {
        return {};
    }
    BlockLine l{lit("  faith: ")};
    for (std::size_t k = 0; k < rows.size(); ++k) {
        if (k > 0) {
            l.push_back(lit(", then "));  // FA-02 13.1 item 3
        }
        l.push_back(named(v, 7, rows[k]->a_id));
        l.push_back(lit(" since " + num(rows[k]->since) + " "));
        l.push_back(event_ref(rows[k]->since_event));
    }
    return l;
}

// P5-08 12.1 item 2: "  deep: woke ...; sealed ... in ...; lost ...; aided
// ...; aided by ..."; empty when the deep never touched the realm.
BlockLine realm_deep_line(const HistoryView& v, Id c) {
    const Id woken = kind_id_of(v, "deep_woken"), sealed = kind_id_of(v, "deep_sealed");
    const Id wsealed = kind_id_of(v, "warren_sealed"), lost = kind_id_of(v, "hold_lost");
    const Id aided = kind_id_of(v, "ally_aided_hold");
    std::array<std::vector<PartEntry>, 5> parts;
    for (const HistoryView::Event& e : v.events()) {
        const Id k = e.row.kind;
        if (k == woken && event_role(v, e, "civilization") == c) {
            parts[0].push_back(PartEntry{BlockLine{named(v, 8, event_role(v, e, "monster"))}, e.row.id});
        } else if ((k == sealed || k == wsealed) && event_role(v, e, "civilization") == c) {
            parts[1].push_back(PartEntry{BlockLine{named(v, 8, event_role(v, e, "monster")), lit(" in "),
                                                   named(v, 9, event_role(v, e, "lair"))},
                                         e.row.id});
        } else if (k == lost && event_role(v, e, "civilization") == c) {
            parts[2].push_back(PartEntry{BlockLine{named(v, 4, e.row.settlement)}, e.row.id});
        } else if (k == aided) {
            if (event_role(v, e, "ally") == c) {
                parts[3].push_back(PartEntry{BlockLine{named(v, 3, event_role(v, e, "partner"))}, e.row.id});
            }
            if (event_role(v, e, "partner") == c) {
                parts[4].push_back(PartEntry{BlockLine{named(v, 3, event_role(v, e, "ally"))}, e.row.id});
            }
        }
    }
    BlockLine l{lit("  deep: ")};
    bool first = true;
    static constexpr std::array<std::string_view, 5> HEADS = {"woke ", "sealed ", "lost ", "aided ", "aided by "};
    for (std::size_t i = 0; i < parts.size(); ++i) {
        append_part(l, first, HEADS[i], parts[i]);
    }
    return first ? BlockLine{} : l;
}

// --- P5-11 10: artifacts as block lines -------------------------------------------

constexpr std::array<std::string_view, 6> HELD_WORDS = {"kept by", "borne by", "hoarded by",
                                                        "lost in", "buried with", "at"};

// The artifact row of id a, or nullptr (ids 1, 2, ..., checked by the readers).
const db::ArtifactRow* find_artifact(const history::HistoryTables& t, Id a) {
    return a >= 1 && static_cast<std::uint64_t>(a) <= t.artifacts.size() ? &t.artifacts[static_cast<std::size_t>(a - 1)]
                                                                          : nullptr;
}

// The holdings of artifact a in seq order (rows in (artifact, seq) order).
std::span<const db::ArtifactHoldingRow> holdings_of(const history::HistoryTables& t, Id a) {
    const auto lo = std::lower_bound(t.artifact_holdings.begin(), t.artifact_holdings.end(), a,
                                     [](const db::ArtifactHoldingRow& h, Id x) { return h.artifact < x; });
    auto hi = lo;
    while (hi != t.artifact_holdings.end() && hi->artifact == a) {
        ++hi;
    }
    return {lo, hi};
}

// The open holding of artifact a (its last), or nullptr.
const db::ArtifactHoldingRow* open_holding(const history::HistoryTables& t, Id a) {
    const std::span<const db::ArtifactHoldingRow> h = holdings_of(t, a);
    return h.empty() ? nullptr : &h.back();
}

Id figure_civ(const history::HistoryTables& t, Id f) {
    const db::FigureRow* r = find_figure(t, f);
    return r != nullptr ? r->civ : 0;
}

// "<tag> <name>" of an entity; a region by its name at E.
Segment holder_ref(const HistoryView& v, const history::HistoryTables& t, Id type, Id id) {
    if (type == static_cast<Id>(EntityType::region)) {
        const std::string* n = v.region_name_at_year(id, t.end_year);
        return tagged_ref(type, id, n != nullptr ? *n : std::string());
    }
    return named(v, type, id);
}

// 10 item 2: "ar<id> <name>, <kind form>: made <year> e<id> by <maker>[ at
// si<id> <name>] for c<id> <name>; <present> since <year> e<id>".
BlockLine artifact_line(const HistoryView& v, const history::HistoryTables& t, const db::ArtifactRow& a) {
    const std::string* form = v.artifact_kind_text(a.id);
    BlockLine l{tagged_ref(10, a.id, a.name), lit(", ")};
    l.push_back(form != nullptr ? txt(*form) : lit("?"));
    l.push_back(lit(": made " + num(a.made_year) + " "));
    l.push_back(event_ref(a.made_event));
    l.push_back(lit(" by "));
    if (a.maker_kind == 4) {
        l.push_back(named(v, 2, a.god));
    } else {
        l.push_back(named(v, 6, a.maker));
        l.push_back(lit(" of "));
        l.push_back(named(v, 3, a.maker_civ));
    }
    if (a.maker_site != 0) {
        l.push_back(lit(" at "));
        l.push_back(named(v, 9, a.maker_site));
    }
    l.push_back(lit(" for "));
    l.push_back(named(v, 3, a.civ));
    const db::ArtifactHoldingRow* h = open_holding(t, a.id);
    if (h == nullptr) {
        return l;
    }
    switch (h->state) {
        case 1: {
            l.push_back(lit("; kept by "));
            l.push_back(named(v, 3, h->holder));
            // P5-11a 8.4: the seat, the holder's capital at E.
            const db::CivilizationRow* holder = find_civilization(t, h->holder);
            if (holder != nullptr && holder->capital != 0) {
                l.push_back(lit(" at "));
                l.push_back(named(v, 4, holder->capital));
            }
            break;
        }
        case 2:
            l.push_back(lit("; borne by "));
            l.push_back(named(v, 6, h->holder));
            l.push_back(lit(" of "));
            l.push_back(named(v, 3, figure_civ(t, h->holder)));
            break;
        case 3:
            l.push_back(lit("; in the hoard of "));
            l.push_back(named(v, 8, h->holder));
            break;
        case 4: {
            // P5-11a 8.4: a holding opened by an event 119 names who cast it out.
            bool by = false;
            for (const CastOut& x : cast_outs(v)) {
                if (x.event == h->event) {
                    by = true;
                    l.push_back(lit("; cast out by "));
                    l.push_back(named(v, 6, x.figure));
                    l.push_back(lit(" of "));
                    l.push_back(named(v, 3, x.civ));
                    l.push_back(lit(" into "));
                    break;
                }
            }
            if (!by) {
                l.push_back(lit(h->holder_type == 4 ? "; lost in the ruin of " : "; lost in "));
            }
            l.push_back(holder_ref(v, t, h->holder_type, h->holder));
            break;
        }
        case 5:
            l.push_back(lit("; buried with "));
            l.push_back(named(v, 6, h->holder));
            l.push_back(lit(" in "));
            l.push_back(holder_ref(v, t, 5, h->region));
            break;
        default:
            l.push_back(lit("; at "));
            l.push_back(named(v, 9, h->holder));
            break;
    }
    l.push_back(lit(" since " + num(h->from_year) + " "));
    l.push_back(event_ref(h->event));
    // r2 10 item 8: "; evil[, corrupted <n>]".
    if (evil_artifact(t, a)) {
        std::int64_t n = 0;
        for (const Corruption& x : corruptions(v)) {
            n += x.artifact == a.id ? 1 : 0;
        }
        l.push_back(lit(n > 0 ? "; evil, corrupted " + num(n) : std::string("; evil")));
    }
    return l;
}

// r2 10 item 8 (full): "corrupted: <year> c<id> <name> e<id>[; ...]"; empty
// when the artifact turned no one.
BlockLine corrupted_line(const HistoryView& v, Id a) {
    BlockLine l{lit("corrupted: ")};
    bool first = true;
    // P5-11a 8.4: with its event 119, in event id order.
    std::vector<Corruption> items;
    for (const Corruption& x : corruptions(v)) {
        if (x.artifact == a) {
            items.push_back(x);
        }
    }
    std::vector<CastOut> casts;
    for (const CastOut& x : cast_outs(v)) {
        if (x.artifact == a) {
            casts.push_back(x);
        }
    }
    std::size_t ci = 0;
    std::size_t xi = 0;
    while (ci < items.size() || xi < casts.size()) {
        const bool cast = xi < casts.size() && (ci >= items.size() || casts[xi].event < items[ci].event);
        const Id year = cast ? casts[xi].year : items[ci].year;
        l.push_back(lit(std::string(first ? "" : "; ") + num(year) + " "));
        first = false;
        if (cast) {  // "<year> cast out by f<id> <name> of c<id> <name> e<id>"
            l.push_back(lit("cast out by "));
            l.push_back(named(v, 6, casts[xi].figure));
            l.push_back(lit(" of "));
            l.push_back(named(v, 3, casts[xi].civ));
            l.push_back(lit(" "));
            l.push_back(event_ref(casts[xi].event));
            ++xi;
            continue;
        }
        const Corruption& x = items[ci++];
        if (x.figure != 0) {  // r3: "<year> f<id> <name> of c<id> <name> e<id>"
            l.push_back(named(v, 6, x.figure));
            l.push_back(lit(" of "));
        }
        l.push_back(named(v, 3, x.civ));
        l.push_back(lit(" "));
        l.push_back(event_ref(x.event));
    }
    return first ? BlockLine{} : l;
}

// 10 item 2 (full): "held: <from> <state words> <ref> e<id>[; ...]".
BlockLine held_line(const HistoryView& v, const history::HistoryTables& t, Id a) {
    BlockLine l{lit("held: ")};
    bool first = true;
    for (const db::ArtifactHoldingRow& h : holdings_of(t, a)) {
        l.push_back(lit(std::string(first ? "" : "; ") + num(h.from_year) + " " +
                        std::string(word(HELD_WORDS, h.state, 1)) + " "));
        first = false;
        l.push_back(holder_ref(v, t, h.holder_type, h.holder));
        l.push_back(lit(" "));
        l.push_back(event_ref(h.event));
    }
    return l;
}

// 10 item 3: "  artifacts: made for it ar<id> <name> e<id>[, ...]; holds
// ar<id> <name>[, ...]; taken from it ar<id> <name> e<id>[, ...]"; empty when
// every part is. Holds: kept by c or borne by a figure of c at E, or for an
// ended realm in a holding that was in force in its last year.
BlockLine realm_artifacts_line(const HistoryView& v, const history::HistoryTables& t, const db::CivilizationRow& c) {
    struct Item {
        Id artifact = 0, event = 0;
    };
    std::array<std::vector<Item>, 5> parts;
    // r2 10 item 8: corrupted by; P5-11a 8.5: grouped by artifact in the
    // order of each artifact's first event (Item.event its first, last and count).
    struct Chain {
        Id artifact = 0, first = 0, last = 0;
        std::int64_t count = 0;
    };
    std::vector<Chain> chains;
    for (const Corruption& x : corruptions(v)) {
        if (x.civ != c.id) {
            continue;
        }
        const auto it = std::find_if(chains.begin(), chains.end(), [&](const Chain& k) { return k.artifact == x.artifact; });
        if (it == chains.end()) {
            chains.push_back(Chain{x.artifact, x.event, x.event, 1});
        } else {
            it->last = x.event;
            it->count += 1;
        }
    }
    for (const CastOut& x : cast_outs(v)) {  // P5-11a 8.5: cast out
        if (x.civ == c.id) {
            parts[4].push_back(Item{x.artifact, x.event});
        }
    }
    for (const db::ArtifactRow& a : t.artifacts) {
        if (a.civ == c.id) {
            parts[0].push_back(Item{a.id, a.made_event});
        }
        const std::span<const db::ArtifactHoldingRow> hs = holdings_of(t, a.id);
        bool holds = false;
        for (const db::ArtifactHoldingRow& h : hs) {
            const bool ours = (h.state == 1 && h.holder == c.id) || (h.state == 2 && figure_civ(t, h.holder) == c.id);
            const bool open = !h.to_year;
            const bool at_end = c.ended_year ? (h.from_year <= *c.ended_year && (open || *h.to_year >= *c.ended_year))
                                             : open;
            holds = holds || (ours && at_end);
        }
        if (holds) {
            parts[1].push_back(Item{a.id, 0});
        }
        if (a.civ == c.id && !hs.empty()) {
            const db::ArtifactHoldingRow& h = hs.back();
            const bool other = (h.state == 1 && h.holder != c.id) ||
                               (h.state == 2 && figure_civ(t, h.holder) != c.id) || h.state == 3;
            if (other) {
                parts[2].push_back(Item{a.id, h.event});
            }
        }
    }
    BlockLine l{lit("  artifacts: ")};
    bool first = true;
    static constexpr std::array<std::string_view, 5> HEADS = {"made for it ", "holds ", "taken from it ",
                                                              "corrupted by ", "cast out "};
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i == 3 && !chains.empty()) {
            l.push_back(lit(std::string(first ? "" : "; ") + std::string(HEADS[i])));
            first = false;
            for (std::size_t k = 0; k < chains.size() && k < REALM_PART_MAX; ++k) {
                l.push_back(lit(k > 0 ? ", " : ""));
                l.push_back(named(v, 10, chains[k].artifact));
                if (chains[k].count == 1) {
                    l.push_back(lit(" "));
                    l.push_back(event_ref(chains[k].first));
                } else {
                    l.push_back(lit(" x" + num(chains[k].count) + " "));
                    l.push_back(event_ref(chains[k].first));
                    l.push_back(lit(" to "));
                    l.push_back(event_ref(chains[k].last));
                }
            }
            if (chains.size() > REALM_PART_MAX) {
                l.push_back(lit(" and " + num(static_cast<std::int64_t>(chains.size() - REALM_PART_MAX)) + " more"));
            }
            continue;
        }
        if (parts[i].empty()) {
            continue;
        }
        l.push_back(lit(std::string(first ? "" : "; ") + std::string(HEADS[i])));
        first = false;
        for (std::size_t k = 0; k < parts[i].size() && k < REALM_PART_MAX; ++k) {
            if (k > 0) {
                l.push_back(lit(", "));
            }
            l.push_back(named(v, 10, parts[i][k].artifact));
            if (i != 1) {
                l.push_back(lit(" "));
                l.push_back(event_ref(parts[i][k].event));
            }
        }
        if (parts[i].size() > REALM_PART_MAX) {
            l.push_back(lit(" and " + num(static_cast<std::int64_t>(parts[i].size() - REALM_PART_MAX)) + " more"));
        }
    }
    return first ? BlockLine{} : l;
}

// The lines of one civilization's block (6.6 with 24.5, 25.3 to 25.5), the
// report's former Report::civilization written as segments.
class BlockBuilder {
public:
    // `masters` is the report's index of order masters (P6-01 7 item 1); without one the builder makes its own.
    BlockBuilder(const HistoryView& view, const history::HistoryTables& t, HistoryLevel level,
                 const OrderMasters* masters = nullptr)
        : v_(view), t_(t), level_(level), masters_(masters) {}

    std::vector<BlockLine> build(const db::CivilizationRow& c, const history::CivilizationDigest& d) {
        // r19 25.5: an ended realm's block at summary leaves out home, the
        // peak lines and events, with at most MILESTONES_ENDED milestones.
        const bool short_block = level_ == HistoryLevel::summary && c.ended_year.has_value();
        add({lit("c" + num(c.id) + " "), txt(c.name)});
        const db::RaceRow* r = find_race(t_, c.race);
        add({lit("  race: "), entity_named(1, r->id, r->name)});
        const history::RegionInfo* home = find_region(t_, c.home_region);
        if (!short_block) {
            const std::string* biome = find_biome_key(t_, home->biome);
            BlockLine l{lit("  home: "), entity(5, c.home_region), lit(", ")};
            l.push_back(biome != nullptr ? txt(*biome) : lit("?"));
            if (upland(*home)) {
                l.push_back(lit(", upland"));
            }
            add(std::move(l));
        }
        const db::AgeRow* age = find_age(t_, c.founded_year);
        add({lit("  founded: " + num(c.founded_year) + " in "), txt(age->name), lit(" (a" + num(age->id) + "), "),
             event_ref(c.founding_event)});
        if (d.seceded_from != 0) {
            add({lit("  seceded from: "), entity(3, d.seceded_from), lit(", "), event_ref(c.founding_event)});
        }
        const std::string capital = c.ended_year ? "  last capital: " : "  capital: ";
        add({lit(capital), c.capital != 0 ? entity(4, c.capital) : lit("none")});
        if (!short_block) {
            add({lit(d.peak_regions.count > 0 ? "  peak regions: " + num(d.peak_regions.count) + ", " +
                                                    span_of(d.peak_regions.from_year, d.peak_regions.to_year)
                                              : std::string("  peak regions: 0"))});
            add({lit(d.peak_population.population > 0 ? "  peak population: " + num(d.peak_population.population) +
                                                            " in " + num(d.peak_population.year)
                                                      : std::string("  peak population: 0"))});
        }
        // r19 25.3 item 3; P5-06 25.1 (d): ", <d> faded" only when d > 0.
        add({lit("  settlements: " + num(d.settlements_founded) + " founded, " + num(d.settlements_held) +
                 " held at the end, " + num(d.settlements_ruined) + " ruined" +
                 (d.settlements_faded > 0 ? ", " + num(d.settlements_faded) + " faded" : std::string()))});
        add({lit("  wars: " + num(d.wars_declared) + " declared, " + num(d.wars_defended) + " defended; won " +
                 num(d.wars_won) + ", lost " + num(d.wars_lost) + ", drawn " + num(d.wars_drawn) + ", open " +
                 num(d.wars_open))});
        if (level_ == HistoryLevel::full) {
            relations(d);
        } else {
            adversaries(d);
        }
        if (!short_block) {
            add({lit("  events: " + num(d.events))});
        }
        if (!c.ended_year) {
            add({lit("  fate: alive in " + num(t_.end_year) + ": " + pl(d.regions_held, "region") + ", " +
                     pl(d.settlements_held, "settlement") + ", population " + num(d.population))});
        } else {
            add({lit("  fate: ended in " + num(*c.ended_year) + ", "), event_ref(c.ending_event), lit(": "),
                 sentence_of(c.ending_event)});
        }
        // P5-04a 12.2 (v9): at summary, the true count of the realm's own
        // weighty events and the three weightiest (none with more than
        // SUMMARY_LINES_CIVS civilizations); full is unchanged.
        const bool summary = level_ == HistoryLevel::summary;
        add({lit(summary ? "  milestones: " + num(d.milestones_count) : "  milestones:")});
        const bool many = static_cast<std::int64_t>(t_.civilizations.size()) > history::SUMMARY_LINES_CIVS;
        static const std::vector<Id> NONE;
        for (const Id m : !summary ? d.milestones : (many ? NONE : d.milestones_top)) {
            const HistoryView::Event& e = v_.events()[static_cast<std::size_t>(m - 1)];
            const history::KindDef& k = *v_.catalogue().find_id(e.row.kind);  // checked by HistoryView::load
            BlockLine l{lit("    " + event_span(e.row) + " "), event_ref(m), lit(" "), txt(k.key), lit(": "),
                        sentence_of(m)};
            const std::string n = history::history_note(v_, m, c.id);
            if (!n.empty()) {
                l.push_back(lit(" ("));
                l.push_back(txt(n));
                l.push_back(lit(")"));
            }
            add(std::move(l));
        }
        allies(c);  // P5-04 10.3
        vassal_lines(c);  // FA-01 16.1
        if (BlockLine l = realm_guilds_line(v_, t_, c); !l.empty()) {  // FA-03 13.1 item 3
            add(std::move(l));
        }
        if (masters_ == nullptr) {  // P6-01 7 item 1
            own_masters_ = order_masters(v_);
            masters_ = &own_masters_;
        }
        if (BlockLine l = realm_orders_line(v_, t_, *masters_, c); !l.empty()) {  // FA-04 14.1 item 3
            add(std::move(l));
        }
        if (BlockLine l = realm_roads_line(v_, t_, c); !l.empty()) {  // P6-02 14.1 item 3
            add(std::move(l));
        }
        // P5-08 10 item 4, 12.1 item 2: gods, faith and the deep; at summary
        // not with more than SUMMARY_LINES_CIVS civilizations.
        if (!summary || static_cast<std::int64_t>(t_.civilizations.size()) <= history::SUMMARY_LINES_CIVS) {
            for (BlockLine l : {realm_gods_line(v_, c.id), realm_faith_line(v_, t_, c.id), realm_deep_line(v_, c.id),
                                realm_artifacts_line(v_, t_, c)}) {  // P5-11 10 item 3
                if (!l.empty()) {
                    add(std::move(l));
                }
            }
        }
        // P5-06 10.3: the rulers, after the allies; at summary not at all
        // with more than SUMMARY_LINES_CIVS civilizations.
        if (!summary || static_cast<std::int64_t>(t_.civilizations.size()) <= history::SUMMARY_LINES_CIVS) {
            for (BlockLine& l : rulers_lines(v_, t_, c, level_)) {
                add(std::move(l));
            }
        }
        return std::move(lines_);
    }

    // As the report's ref(): a region by its name at E; no name: the tag alone.
    [[nodiscard]] Segment entity(Id type, Id id) const { return entity_segment(v_, t_, type, id); }

private:
    static Segment entity_named(Id type, Id id, const std::string& name) {
        return Segment{SegmentKind::entity, name, type, id};
    }

    void add(BlockLine line) { lines_.push_back(std::move(line)); }

    // P5-04 10.3: the alliances the realm was ever in.
    void allies(const db::CivilizationRow& c) {
        std::vector<const db::RelationRow*> rows;
        for (const db::RelationRow& r : t_.relations) {
            if (r.kind == "alliance" && (r.a_id == c.id || r.b_id == c.id)) {
                rows.push_back(&r);
            }
        }
        std::stable_sort(rows.begin(), rows.end(), [&c](const db::RelationRow* a, const db::RelationRow* b) {
            const Id oa = a->a_id == c.id ? a->b_id : a->a_id;
            const Id ob = b->a_id == c.id ? b->b_id : b->a_id;
            return a->since != b->since ? a->since < b->since : oa < ob;
        });
        std::string head = "  allies: " + num(static_cast<std::int64_t>(rows.size()));
        if (level_ == HistoryLevel::summary) {
            std::vector<Id> at_end;
            for (const db::RelationRow* r : rows) {
                if (!r->until) {
                    at_end.push_back(r->a_id == c.id ? r->b_id : r->a_id);
                }
            }
            std::stable_sort(at_end.begin(), at_end.end());
            // P5-04a 12.3: "c<id> <name>", as the full lines.
            BlockLine l{lit(head)};
            for (std::size_t k = 0; k < at_end.size(); ++k) {
                const db::CivilizationRow* o = find_civilization(t_, at_end[k]);
                l.push_back(lit(k == 0 ? "; at the end: " : ", "));
                l.push_back(tagged_ref(3, at_end[k], o != nullptr ? o->name : std::string()));  // P5-07 12 item 4
            }
            add(std::move(l));
            return;
        }
        add({lit(head)});
        for (const db::RelationRow* r : rows) {
            const Id other = r->a_id == c.id ? r->b_id : r->a_id;
            const db::CivilizationRow* o = find_civilization(t_, other);
            add({lit("    "), tagged_ref(3, other, o != nullptr ? o->name : std::string()),  // P5-07 12 item 4
                 lit(": " + num(r->since) + "-" + (r->until ? num(*r->until) : std::string("E")) + ", " +
                     std::string(alliance_basis_word(v_, r->since_event)))});
        }
    }

    // FA-01 16.1: the bonds in which the realm was the vassal, then its
    // vassals (at full one line per bond).
    void vassal_lines(const db::CivilizationRow& c) {
        std::vector<const db::RelationRow*> as_vassal, as_overlord;
        for (const db::RelationRow& r : t_.relations) {
            if (r.kind != "vassal") {
                continue;
            }
            if (r.a_id == c.id) {
                as_vassal.push_back(&r);
            } else if (r.b_id == c.id) {
                as_overlord.push_back(&r);
            }
        }
        const auto by_since = [](const db::RelationRow* a, const db::RelationRow* b) {
            if (a->since != b->since) return a->since < b->since;
            if (a->a_id != b->a_id) return a->a_id < b->a_id;
            return a->b_id < b->b_id;
        };
        std::stable_sort(as_vassal.begin(), as_vassal.end(), by_since);
        std::stable_sort(as_overlord.begin(), as_overlord.end(), by_since);
        const auto to = [](const db::RelationRow* r) { return r->until ? num(*r->until) : std::string("E"); };
        for (const db::RelationRow* r : as_vassal) {
            const db::CivilizationRow* o = find_civilization(t_, r->b_id);
            add({lit("  overlord: "), tagged_ref(3, r->b_id, o != nullptr ? o->name : std::string()),
                 lit(" " + num(r->since) + "-" + to(r))});
        }
        if (as_overlord.empty()) {
            return;
        }
        BlockLine head{lit("  vassals: " + num(static_cast<std::int64_t>(as_overlord.size())))};
        std::vector<Id> at_end;
        for (const db::RelationRow* r : as_overlord) {
            if (!r->until) {
                at_end.push_back(r->a_id);
            }
        }
        std::stable_sort(at_end.begin(), at_end.end());
        for (std::size_t k = 0; k < at_end.size(); ++k) {
            // FA-01a 4.4 (revises L-V4, L-V11): each vassal named, as a tagged segment, as allies: does.
            const db::CivilizationRow* o = find_civilization(t_, at_end[k]);
            head.push_back(lit(k == 0 ? "; at the end: " : ", "));
            head.push_back(tagged_ref(3, at_end[k], o != nullptr ? o->name : std::string()));
        }
        add(std::move(head));
        if (level_ != HistoryLevel::full) {
            return;
        }
        for (const db::RelationRow* r : as_overlord) {
            const db::CivilizationRow* o = find_civilization(t_, r->a_id);
            add({lit("    "), tagged_ref(3, r->a_id, o != nullptr ? o->name : std::string()),
                 lit(": " + num(r->since) + "-" + to(r) + ", " + std::string(vassal_ending_word(v_, *r)))});
        }
    }

    // r17 24.5: one line per adversary, summary only; r19 25.4: a line for
    // each adversary with a war row, then one count line for the others.
    void adversaries(const history::CivilizationDigest& d) {
        if (d.adversaries.empty()) {
            add({lit("  adversaries: none")});
            return;
        }
        add({lit("  adversaries: " + num(static_cast<std::int64_t>(d.adversaries.size())))});
        // P5-03a 9.2 (v6): no line for the adversaries without war.
        for (const history::CivilizationDigest::Adversary& a : d.adversaries) {
            if (a.wars == 0) {
                continue;
            }
            add({lit("    "), entity(a.type, a.id),
                 lit(": " + pl(a.wars, "war") + ", won " + num(a.won) + ", lost " + num(a.lost) + ", drawn " +
                     num(a.drawn) + ", open " + num(a.open) + ", " + span_of(a.first, a.last) + "; now " + a.state)});
        }
    }

    void relations(const history::CivilizationDigest& d) {
        if (d.relations.empty()) {
            add({lit("  relations: none")});
            return;
        }
        std::vector<std::pair<std::string, std::int64_t>> kinds;  // ascending bytes
        for (const std::size_t i : d.relations) {
            const std::string& k = t_.relations[i].kind;
            const auto it = std::lower_bound(kinds.begin(), kinds.end(), k,
                                             [](const std::pair<std::string, std::int64_t>& a, const std::string& b) {
                                                 return a.first < b;
                                             });
            if (it != kinds.end() && it->first == k) {
                ++it->second;
            } else {
                kinds.insert(it, {k, 1});
            }
        }
        BlockLine head{lit("  relations: " + num(static_cast<std::int64_t>(d.relations.size())) + " (")};
        for (std::size_t k = 0; k < kinds.size(); ++k) {
            if (k > 0) {
                head.push_back(lit(", "));
            }
            head.push_back(txt(kinds[k].first));
            head.push_back(lit(" " + num(kinds[k].second)));
        }
        head.push_back(lit(")"));
        add(std::move(head));
        for (const std::size_t i : d.relations) {
            const db::RelationRow& r = t_.relations[i];
            BlockLine l{lit("    "), txt(r.kind), lit(": "), entity(r.a_type, r.a_id), lit(", "),
                        entity(r.b_type, r.b_id)};
            if (r.until) {
                // r6: a relation that began and ended within one year.
                const std::int64_t last = *r.until == r.since ? r.since : *r.until - 1;
                l.push_back(lit(", " + span_of(r.since, last) + ", "));
                l.push_back(event_ref(r.since_event));
                l.push_back(lit(" to "));
                l.push_back(event_ref(r.until_event));
            } else {
                l.push_back(lit(", since " + num(r.since) + ", "));
                l.push_back(event_ref(r.since_event));
            }
            add(std::move(l));
        }
    }

    const HistoryView& v_;
    const history::HistoryTables& t_;
    HistoryLevel level_;
    const OrderMasters* masters_ = nullptr;  // P6-01 7 item 1: the report's index, or own_masters_
    OrderMasters own_masters_;
    std::vector<BlockLine> lines_;
};

class Report {
public:
    Report(const HistoryView& view, const history::HistoryTables& t, const history::HistoryDigest& d,
           HistoryLevel level, bool with_chronicle = true)
        : v_(view), t_(t), d_(d), level_(level), with_chronicle_(with_chronicle), masters_(order_masters(view)) {
        // FA-05 7 item 7: event(id) indexes by id - 1; the readers keep this
        // unreachable.
        for (std::size_t i = 0; i < v_.events().size(); ++i) {
            if (v_.events()[i].row.id != static_cast<Id>(i) + 1) {
                throw FatalError("history: digest: event ids are not dense");
            }
        }
    }

    std::string build() {
        line(std::string(HISTORY_REPORT_HEADER_V24));  // P6-09a 12
        line(std::string("level = ") + (level_ == HistoryLevel::full ? "full" : "summary"));
        // r17 24.4: the chronicle before the civilization blocks; [phases]
        // at full only.
        settings();
        ages();
        count_phases();
        if (level_ == HistoryLevel::full) {
            phases();
        }
        const std::int64_t before = lines_;
        if (with_chronicle_) {
            chronicle();
        }
        chronicle_lines_ = lines_ - before;
        civilizations();
        present();
        monsters();  // P5-02 12.4
        sites();     // P5-02 12.5
        peoples();   // P5-03 17.2
        alliances();  // P5-04 10.2
        vassalage();  // FA-01 16.1
        figures();    // P5-06 10.2
        pantheon();   // P5-08 10 item 2
        faiths();     // FA-02 13.1 item 2 (P5-08 10 item 3's [cults])
        guilds();     // FA-03 13.1 item 2
        orders();     // FA-04 14.1 item 2
        roads();      // P6-02 14.1 item 2
        artifacts();  // P5-11 10 item 2
        stats();
        return std::move(out_);
    }

    // After build(): the lines outside [chronicle] (P5-02 12.9's O at summary).
    [[nodiscard]] std::int64_t outside_lines() const noexcept { return lines_ - chronicle_lines_; }

private:
    // One line: the trailing-space rule of 6.1, then LF.
    void line(std::string text) {
        std::size_t keep = text.size();
        while (keep > 0 && text[keep - 1] == ' ') {
            --keep;
        }
        out_.append(text, 0, keep);
        for (std::size_t i = keep; i < text.size(); ++i) {
            out_ += "\\x20";
        }
        out_ += '\n';
        ++lines_;
    }

    // --- References (6.1) ---------------------------------------------------

    [[nodiscard]] std::string ref(Id type, Id id) const {
        const std::string tag = std::string(word(PREFIX, type, 1)) + num(id);
        const std::optional<EntityType> t = history::entity_type_from_code(type);
        // r21 26.4: a region by its present name, its name at E.
        const std::string* name = !t ? nullptr
                                  : *t == EntityType::region ? v_.region_name_at_year(id, t_.end_year)
                                                             : v_.name(*t, id);
        if (name == nullptr) {
            return tag;  // types 6 to 9 have no names
        }
        return escape_history_text(*name) + " (" + tag + ")";
    }
    [[nodiscard]] std::string civ(Id id) const { return ref(3, id); }
    [[nodiscard]] std::string settlement(Id id) const { return ref(4, id); }
    [[nodiscard]] std::string region(Id id) const { return ref(5, id); }

    [[nodiscard]] std::string sentence(Id event) const { return escape_history_text(history::render_event(v_, event)); }

    // " (<note>)" or nothing.
    [[nodiscard]] std::string note(Id event, Id civilization) const {
        const std::string n = history::history_note(v_, event, civilization);
        return n.empty() ? std::string() : " (" + escape_history_text(n) + ")";
    }

    [[nodiscard]] const HistoryView::Event& event(Id id) const { return v_.events()[static_cast<std::size_t>(id - 1)]; }
    [[nodiscard]] const history::KindDef& kind_of(const HistoryView::Event& e) const {
        return *v_.catalogue().find_id(e.row.kind);  // checked by HistoryView::load
    }

    [[nodiscard]] const db::RaceRow* race(Id id) const { return find_race(t_, id); }
    [[nodiscard]] const db::GodRow* god(Id id) const {
        for (const db::GodRow& g : t_.gods) {
            if (g.id == id) {
                return &g;
            }
        }
        return nullptr;
    }

    // --- [settings] (6.3) ---------------------------------------------------

    void settings() {
        line("[settings]");
        for (const auto& [key, value] : t_.settings) {
            line(value.empty() ? key + " =" : key + " = " + escape_history_text(value));
        }
    }

    // --- [ages] (6.4) -------------------------------------------------------

    void ages() {
        line("[ages]");
        for (const db::AgeRow& a : t_.ages) {
            std::int64_t founded = 0;
            std::int64_t awakening = 0;
            const history::KindDef* civ_founded = v_.catalogue().find("civ_founded");
            for (const db::CivilizationRow& c : t_.civilizations) {
                if (a.start_year <= c.founded_year && c.founded_year <= a.end_year) {
                    ++founded;
                    awakening += (civ_founded != nullptr && event(c.founding_event).row.kind == civ_founded->id) ? 1 : 0;
                }
            }
            const db::RaceRow* r = race(a.race);          // a present race (P3-03 9.1)
            const db::GodRow* g = god(r->creator_god);    // a god (read_history_tables)
            line("a" + num(a.id) + " " + escape_history_text(a.name) + ": " + span_of(a.start_year, a.end_year) +
                 ", " + pl(a.end_year - a.start_year + 1, "year") + "; " + escape_history_text(r->plural) + " (ra" +
                 num(r->id) + ") made by " + escape_history_text(g->name) + " (g" + num(g->id) + ", " +
                 std::string(word(CAMP, g->camp, 0)) + "); " + pl(founded, "civilization") + " founded: " +
                 num(awakening) + " at the awakening, " + num(founded - awakening) + " by secession");
        }
    }

    // --- [phases] (6.5) -----------------------------------------------------

    void count_phases() {
        phase_events_.assign(t_.phases.size() + 1, 0);
        phase_shown_.assign(t_.phases.size() + 1, 0);
        for (const HistoryView::Event& e : v_.events()) {
            const auto p = static_cast<std::size_t>(e.row.phase);  // a phase id (history_reads_disagree)
            ++phase_events_[p];
            phase_shown_[p] += shown(e.row.id) ? 1 : 0;
        }
    }

    // "<start>-<end>, <pl(years)>[; trigger e<t>]; <pl(m, event)>", shared by
    // [phases] (6.5) and the chronicle's phase headings (24.4).
    [[nodiscard]] std::string phase_tail(const db::PhaseRow& p) const {
        std::string s = span_of(p.start_year, p.end_year) + ", " + pl(p.end_year - p.start_year + 1, "year");
        if (p.trigger_event != 0) {
            s += "; trigger e" + num(p.trigger_event);
        }
        return s + "; " + pl(phase_events_[static_cast<std::size_t>(p.id)], "event");
    }

    void phases() {
        line("[phases]");
        for (const db::PhaseRow& p : t_.phases) {
            line("p" + num(p.id) + " a" + num(p.age) + " " + std::string(phase_word(p.kind)) + " " +
                 phase_tail(p));
        }
    }

    [[nodiscard]] bool shown(Id event) const {
        return level_ == HistoryLevel::full || d_.summary[static_cast<std::size_t>(event - 1)] != 0;
    }

    // --- [civilizations] (6.6) ----------------------------------------------

    void civilizations() {
        line("[civilizations]");
        if (t_.civilizations.empty()) {
            line("(none)");
            return;
        }
        for (std::size_t k = 0; k < t_.civilizations.size(); ++k) {
            civilization(t_.civilizations[k], d_.civilizations[k]);
        }
    }

    // P4-05 4.2: printed from the block lines the browser shows.
    void civilization(const db::CivilizationRow& c, const history::CivilizationDigest& d) {
        for (const BlockLine& l : BlockBuilder(v_, t_, level_, &masters_).build(c, d)) {
            line(block_line_report_text(v_, l));
        }
    }

    // --- [chronicle] (6.7, 21.3, 21.4) --------------------------------------

    void chronicle() {
        const auto events = static_cast<std::int64_t>(v_.events().size());
        line("[chronicle]");
        line("threshold = " + num(level_ == HistoryLevel::full ? 0 : d_.summary_threshold));
        line("events = " + num(events));
        line("shown = " + num(level_ == HistoryLevel::full ? events : d_.summary_events));
        std::size_t next = 0;  // the next event to print, index id - 1
        const std::span<const HistoryView::Event> all = v_.events();
        for (const db::AgeRow& a : t_.ages) {
            line("== a" + num(a.id) + " " + escape_history_text(a.name) + ": " + span_of(a.start_year, a.end_year));
            for (const db::PhaseRow& p : t_.phases) {
                if (p.age != a.id) {
                    continue;
                }
                line("-- p" + num(p.id) + " " + std::string(phase_word(p.kind)) + ": " + phase_tail(p));
                // The events of a phase are consecutive ids (5.3).
                std::vector<const HistoryView::Event*> listed;
                while (next < all.size() && all[next].row.phase == p.id) {
                    if (shown(all[next].row.id)) {
                        listed.push_back(&all[next]);
                    }
                    ++next;
                }
                listed_lines(listed);
                const std::int64_t hidden = phase_events_[static_cast<std::size_t>(p.id)] -
                                            phase_shown_[static_cast<std::size_t>(p.id)];
                if (level_ == HistoryLevel::summary && hidden > 0) {
                    line("(" + pl(hidden, "more event") + " not shown)");
                }
            }
        }
    }

    // P5-04a 12.4: consecutive listed events of kind settlement_mixed or
    // standing_changed of one year whose sentences are equal with the
    // settlement's text replaced by a marker form a group of one line.
    static constexpr char MARK = '\x01';
    struct Grouped {
        std::string key;   // the sentence with the settlement's text as MARK; empty: not groupable
        std::string name;  // the settlement's text
        bool artifact = false;  // P5-11a 8.3: names joined as "A, B and <n> more"
        bool end_chapter = false;  // FA-03a 4.3: every 133 how 4 of the guild and year, adjacent or not
    };
    [[nodiscard]] Grouped grouped(const HistoryView::Event& e) const {
        const std::string& k = kind_of(e).key;
        if (k == "artifact_taken" || k == "artifact_hoarded" || k == "artifact_recovered") {
            return grouped_artifact(e);
        }
        // FA-02 13.1 item 6: a following's spreads grouped by the realm
        // reached, its going under by the town.
        // FA-03 11.2: a guild's chapters of one year grouped by the town.
        const bool spread = k == "cult_spread";
        if (k != "settlement_mixed" && k != "standing_changed" && !spread && k != "cult_hidden" &&
            k != "chapter_opened") {
            return {};
        }
        // FA-03a 4.3: at full, a guild's chapters at the end of the age (how 4) of one year form one line
        // whatever their realms: the span "<settlement> of <civilization>" is the item, "had a house" becomes
        // "had houses".
        if (k == "chapter_opened" && level_ == HistoryLevel::full && value_of(e, "how", 0) == 4) {
            return grouped_end_chapter(e);
        }
        const Id s = role_of(e, spread ? "civilization" : "settlement");
        const auto type = static_cast<std::int64_t>(spread ? EntityType::civilization : EntityType::settlement);
        const history::LinkedText t = history::render_event_linked(v_, e.row.id);
        for (const history::TextLink& l : t.links) {
            if (l.type == type && l.id == s) {
                Grouped g;
                g.name = t.text.substr(l.start, l.length);
                g.key = t.text.substr(0, l.start) + MARK + t.text.substr(l.start + l.length);
                return g;
            }
        }
        return {};
    }

    [[nodiscard]] Grouped grouped_end_chapter(const HistoryView::Event& e) const {
        const Id s = role_of(e, "settlement"), c = role_of(e, "civilization");
        const history::LinkedText t = history::render_event_linked(v_, e.row.id);
        const history::TextLink* town = nullptr;
        const history::TextLink* realm = nullptr;
        for (const history::TextLink& l : t.links) {
            if (town == nullptr && l.type == static_cast<std::int64_t>(EntityType::settlement) && l.id == s) {
                town = &l;
            } else if (town != nullptr && realm == nullptr && l.type == static_cast<std::int64_t>(EntityType::civilization) &&
                       l.id == c) {
                realm = &l;
            }
        }
        if (town == nullptr || realm == nullptr) {
            return {};
        }
        const std::size_t end = realm->start + realm->length;
        std::string before = t.text.substr(0, town->start);
        static constexpr std::string_view ONE = "had a house by";
        if (const std::size_t at = before.find(ONE); at != std::string::npos) {
            before.replace(at, ONE.size(), "had houses by");
        }
        Grouped g;
        g.name = t.text.substr(town->start, end - town->start);
        g.key = before + MARK + t.text.substr(end);
        g.end_chapter = true;
        return g;
    }

    // P5-11a 8.3: the artifact span is the artifact's linked name, ", ", its
    // kind form, and the "," that follows when the next character is ",".
    [[nodiscard]] Grouped grouped_artifact(const HistoryView::Event& e) const {
        const Id a = role_of(e, "artifact");
        const history::LinkedText t = history::render_event_linked(v_, e.row.id);
        for (const history::TextLink& l : t.links) {
            if (l.type != static_cast<std::int64_t>(EntityType::artifact) || l.id != a) {
                continue;
            }
            std::size_t end = l.start + l.length;
            const std::string* form = v_.artifact_kind_text(a);
            if (form != nullptr && t.text.compare(end, 2 + form->size(), ", " + *form) == 0) {
                end += 2 + form->size();
                if (end < t.text.size() && t.text[end] == ',') {
                    end += 1;
                }
            }
            Grouped g;
            g.name = t.text.substr(l.start, l.length);
            g.key = t.text.substr(0, l.start) + MARK + t.text.substr(end);
            g.artifact = true;
            return g;
        }
        return {};
    }

    void listed_lines(const std::vector<const HistoryView::Event*>& listed) {
        std::vector<std::uint8_t> taken(listed.size(), 0);  // FA-03a 4.3: end chapters already joined to an earlier line
        std::size_t i = 0;
        while (i < listed.size()) {
            if (taken[i] != 0) {
                ++i;
                continue;
            }
            const HistoryView::Event& e = *listed[i];
            const Grouped g = grouped(e);
            std::size_t j = i + 1;
            std::vector<std::string> names{g.name};
            if (g.end_chapter) {
                // FA-03a 4.3: one line for every 133 how 4 of one guild and one year, in id order, whatever lies
                // between them; the line stands at the first.
                std::vector<std::size_t> members{i};
                for (std::size_t x = i + 1; x < listed.size() && listed[x]->row.year == e.row.year; ++x) {
                    if (taken[x] != 0 || listed[x]->row.kind != e.row.kind) {
                        continue;
                    }
                    Grouped h = grouped(*listed[x]);
                    if (h.end_chapter && h.key == g.key) {
                        names.push_back(std::move(h.name));
                        members.push_back(x);
                    }
                }
                if (members.size() >= 2) {
                    std::string ids;
                    for (std::size_t x = 0; x < members.size(); ++x) {
                        ids += (x > 0 ? ", e" : "e") + num(listed[members[x]]->row.id);
                        taken[members[x]] = 1;
                    }
                    grouped_line(e, g, names, ids);
                    ++i;
                    continue;
                }
            } else if (!g.key.empty()) {
                while (j < listed.size() && listed[j]->row.kind == e.row.kind && listed[j]->row.year == e.row.year) {
                    Grouped h = grouped(*listed[j]);
                    if (h.key != g.key) {
                        break;
                    }
                    names.push_back(std::move(h.name));
                    ++j;
                }
            }
            if (j - i < 2) {
                event_line(e);
                ++i;
                continue;
            }
            std::string ids;
            for (std::size_t x = i; x < j; ++x) {
                ids += (x > i ? ", e" : "e") + num(listed[x]->row.id);
            }
            grouped_line(e, g, names, ids);
            i = j;
        }
    }

    void grouped_line(const HistoryView::Event& e, const Grouped& g, const std::vector<std::string>& names,
                      const std::string& ids) {
        std::string joined;
        if (g.artifact && names.size() >= 4) {  // P5-11a 8.3: the first two, then a count
            joined = names[0] + ", " + names[1] + " and " + num(static_cast<std::int64_t>(names.size() - 2)) + " more";
        } else {
            for (std::size_t x = 0; x < names.size(); ++x) {
                joined += x == 0 ? "" : (x + 1 == names.size() ? " and " : ", ");
                joined += names[x];
            }
        }
        const std::size_t at = g.key.find(MARK);
        const std::string text = g.key.substr(0, at) + joined + g.key.substr(at + 1);
        line(event_span(e.row) + " " + ids + " " + escape_history_text(kind_of(e).key) + "/" +
             num(e.row.salience) + ": " + escape_history_text(text));
    }

    void event_line(const HistoryView::Event& e) {
        const history::KindDef& k = kind_of(e);
        std::string refs;
        const auto add = [&refs](const std::string& item) {
            refs += refs.empty() ? "" : " ";
            refs += item;
        };
        if (e.row.region != 0) {
            add("@rg" + num(e.row.region));
        }
        if (e.row.settlement != 0) {
            add("@s" + num(e.row.settlement));
        }
        for (const db::EventParticipantRow& p : e.participants) {
            const history::RoleDef& role = k.roles[static_cast<std::size_t>(p.role - 1)];
            add(escape_history_text(role.role) + "=" + std::string(word(PREFIX, p.entity_type, 1)) + num(p.entity_id));
        }
        for (std::size_t i = 0; i < e.values.size(); ++i) {
            if (e.values[i] == 0 && history::value_untold_when_zero(k.key, k.values[i])) {
                continue;  // P6-09a 8.1: floor, curse and maimed are listed only where they apply
            }
            add(escape_history_text(k.values[i]) + "=" + num(e.values[i]));
        }
        std::string s = event_span(e.row) + " e" + num(e.row.id) + " " + escape_history_text(k.key) + "/" +
                        num(e.row.salience) + ": " + sentence(e.row.id) + note(e.row.id, 0) + " {" + refs + "}";
        if (!e.causes.empty()) {
            s += " [causes ";
            for (std::size_t i = 0; i < e.causes.size(); ++i) {
                s += (i > 0 ? ", e" : "e") + num(e.causes[i]);
            }
            s += "]";
        }
        line(std::move(s));
    }

    // --- [present] (6.8) ----------------------------------------------------

    void present() {
        line("[present]");
        line("year: " + num(t_.end_year));
        std::int64_t alive = 0;
        for (const db::CivilizationRow& c : t_.civilizations) {
            alive += c.ended_year ? 0 : 1;
        }
        line("civilizations alive: " + num(alive) + " of " + num(static_cast<std::int64_t>(t_.civilizations.size())));
        for (std::size_t k = 0; k < t_.civilizations.size(); ++k) {
            const db::CivilizationRow& c = t_.civilizations[k];
            const history::CivilizationDigest& d = d_.civilizations[k];
            if (!c.ended_year) {
                line("c" + num(c.id) + " " + escape_history_text(c.name) + ": " + pl(d.regions_held, "region") + ", " +
                     pl(d.settlements_held, "settlement") + ", population " + num(d.population));
            }
        }
        const auto regions = static_cast<std::int64_t>(t_.regions.size());
        std::int64_t held = 0;
        for (const db::RegionControlRow& r : t_.region_control) {
            held += r.to_year ? 0 : 1;
        }
        line("regions: " + num(regions) + "; held " + num(held) + ", free " + num(regions - held));
        if (level_ == HistoryLevel::full) {
            for (const history::RegionInfo& g : t_.regions) {
                const db::RegionControlRow* open = nullptr;
                const auto first = std::lower_bound(t_.region_control.begin(), t_.region_control.end(), g.id,
                                                    [](const db::RegionControlRow& r, Id x) { return r.region < x; });
                for (auto it = first; it != t_.region_control.end() && it->region == g.id; ++it) {
                    if (!it->to_year) {
                        open = &*it;
                    }
                }
                const std::string* present = v_.region_name_at_year(g.id, t_.end_year);  // r21 26.4
                line("  rg" + num(g.id) + " " + escape_history_text(present != nullptr ? *present : g.name) + ": " +
                     (open != nullptr ? civ(open->civ) + " since " + num(open->from_year) : std::string("free")));
            }
        }
        std::array<std::int64_t, 5> status{};
        std::array<std::int64_t, 5> kind{};
        const db::SettlementRow* largest = nullptr;
        for (const db::SettlementRow& s : t_.settlements) {
            ++status[static_cast<std::size_t>(s.status - 1)];
            ++kind[static_cast<std::size_t>(s.kind - 1)];
            if (standing(s.status) && (largest == nullptr || s.population > largest->population)) {
                largest = &s;
            }
        }
        // P5-06 25.1 (d): ", faded <n4>" only when n4 > 0.
        line("settlements: " + num(static_cast<std::int64_t>(t_.settlements.size())) + "; thriving " + num(status[0]) +
             ", declining " + num(status[1]) + ", ruined " + num(status[2]) +
             (status[3] > 0 ? ", faded " + num(status[3]) : std::string()));
        if (level_ == HistoryLevel::full) {
            for (const db::SettlementRow& s : t_.settlements) {
                settlement_line(s);
            }
        }
        line("settlement kinds: hamlet " + num(kind[0]) + ", village " + num(kind[1]) + ", town " + num(kind[2]) +
             ", city " + num(kind[3]) + ", fortress " + num(kind[4]));
        line(largest != nullptr
                 ? "largest settlement: " + settlement(largest->id) + ", population " + num(largest->population)
                 : std::string("largest settlement: none"));
        ruins();
        refuges();
        open_wars();
        standing_claims();
        renamed_regions();  // r21 26.2
        if (level_ == HistoryLevel::full) {
            beasts();  // P5-02 12.3
        }
    }

    // P5-02 12.3: the world totals of each species at E (the last row of each
    // (region, beast) summed), species in ascending id.
    void beasts() {
        std::vector<std::int64_t> total(t_.beasts.size(), 0);
        const std::vector<db::BeastPopulationRow>& rows = t_.beast_populations;
        for (std::size_t i = 0; i < rows.size(); ++i) {
            const bool last = i + 1 == rows.size() || rows[i + 1].region != rows[i].region ||
                              rows[i + 1].beast != rows[i].beast;
            const std::int64_t b = rows[i].beast;
            if (last && b >= 1 && static_cast<std::size_t>(b) <= total.size()) {
                std::int64_t& t = total[static_cast<std::size_t>(b - 1)];
                t = t > std::numeric_limits<std::int64_t>::max() - rows[i].count ? std::numeric_limits<std::int64_t>::max()
                                                                                 : t + rows[i].count;
            }
        }
        std::string l = "beasts:";
        for (std::size_t i = 0; i < t_.beasts.size(); ++i) {
            l += (i == 0 ? " " : ", ") + escape_history_text(t_.beasts[i].plural) + " " + num(total[i]);
        }
        line(std::move(l));
    }

    // P5-02 12.4: [monsters].
    void monsters() {
        line("[monsters]");
        std::array<std::int64_t, 5> status{};
        for (const db::MonsterRow& m : t_.monsters) {
            if (m.status >= 1 && m.status <= 4) {
                ++status[static_cast<std::size_t>(m.status)];
            }
        }
        line("monsters: " + num(static_cast<std::int64_t>(t_.monsters.size())) + "; awake " + num(status[1]) +
             ", asleep " + num(status[2]) + ", slain " + num(status[3]) + ", died " + num(status[4]));
        // Raids and their dead per monster (index id - 1).
        std::vector<std::int64_t> raids(t_.monsters.size(), 0);
        std::vector<std::int64_t> killed(t_.monsters.size(), 0);
        const history::KindDef* raid = v_.catalogue().find("monster_raid");
        // P6-09a 12: the times each monster was maimed.
        std::vector<std::int64_t> maimed(t_.monsters.size(), 0);
        const history::KindDef* driven = v_.catalogue().find("monster_driven_off");
        const std::int64_t maimed_seq = driven != nullptr ? driven->value_seq("maimed") : 0;
        for (const HistoryView::Event& e : v_.events()) {
            if (driven != nullptr && e.row.kind == driven->id && maimed_seq >= 1 &&
                static_cast<std::size_t>(maimed_seq) <= e.values.size() &&
                e.values[static_cast<std::size_t>(maimed_seq - 1)] == 1) {
                const Id who = role_of(e, "monster");
                if (who >= 1 && static_cast<std::size_t>(who) <= maimed.size()) {
                    ++maimed[static_cast<std::size_t>(who - 1)];
                }
            }
            if (raid == nullptr || e.row.kind != raid->id) {
                continue;
            }
            const Id m = role_of(e, "monster");
            const std::int64_t seq = raid->value_seq("dead");
            if (m >= 1 && static_cast<std::size_t>(m) <= raids.size()) {
                ++raids[static_cast<std::size_t>(m - 1)];
                if (seq >= 1 && static_cast<std::size_t>(seq) <= e.values.size()) {
                    std::int64_t& k = killed[static_cast<std::size_t>(m - 1)];
                    const std::int64_t d = std::max<std::int64_t>(0, e.values[static_cast<std::size_t>(seq - 1)]);
                    k = k > std::numeric_limits<std::int64_t>::max() - d ? std::numeric_limits<std::int64_t>::max() : k + d;
                }
            }
        }
        // P5-07 10 item 2: the monsters sealed in at their waking (a sealed
        // horror never wakes again, so its last sleeping event is the seal).
        // r2 10 item 7a: also by a warren_sealed.
        std::vector<std::uint8_t> sealed(t_.monsters.size(), 0);
        for (const std::string_view key : {std::string_view("deep_sealed"), std::string_view("warren_sealed")}) {
            if (const history::KindDef* seal = v_.catalogue().find(key)) {
                for (const HistoryView::Event& e : v_.events()) {
                    const Id m = e.row.kind == seal->id ? role_of(e, "monster") : 0;
                    if (m >= 1 && static_cast<std::size_t>(m) <= sealed.size()) {
                        sealed[static_cast<std::size_t>(m - 1)] = 1;
                    }
                }
            }
        }
        std::vector<const db::MonsterRow*> shown;
        std::int64_t more = 0;
        if (level_ == HistoryLevel::full) {
            for (const db::MonsterRow& m : t_.monsters) {
                shown.push_back(&m);
            }
        } else if (static_cast<std::int64_t>(t_.civilizations.size()) <= history::SUMMARY_LINES_CIVS) {
            // P5-02 12.9 (Paul, 2026-11-23): with more than SUMMARY_LINES_CIVS
            // realms the summary's [monsters] is its count line only.
            for (const db::MonsterRow& m : t_.monsters) {
                if (m.status == 1 || m.status == 2) {
                    shown.push_back(&m);
                }
            }
            // P5-08 12.1 item 3: the awake, then the sealed, then the other
            // asleep; each by hoard.
            const auto rank = [&sealed](const db::MonsterRow* m) {
                return m->status == 1 ? 0 : sealed[static_cast<std::size_t>(m->id - 1)] != 0 ? 1 : 2;
            };
            std::stable_sort(shown.begin(), shown.end(), [&rank](const db::MonsterRow* a, const db::MonsterRow* b) {
                if (rank(a) != rank(b)) {
                    return rank(a) < rank(b);
                }
                return a->hoard != b->hoard ? a->hoard > b->hoard : a->id < b->id;
            });
            // P5-04a 21.5 item 2: every living monster before any ended one,
            // at most four lines in all.
            constexpr std::size_t LINES = history::SUMMARY_MONSTER_LINES + history::SUMMARY_MONSTER_ENDED_LINES;
            if (shown.size() > LINES) {
                shown.resize(LINES);
            }
            // P5-03 10.2: then the ended notable monsters, by harm.
            std::vector<const db::MonsterRow*> ended;
            for (const db::MonsterRow& m : t_.monsters) {
                const auto i = static_cast<std::size_t>(m.id - 1);
                if ((m.status == 3 || m.status == 4) && i < d_.monster_harm.size() &&
                    d_.monster_harm[i] >= history::SUMMARY_MONSTER_HARM_MIN) {
                    ended.push_back(&m);
                }
            }
            std::stable_sort(ended.begin(), ended.end(), [this](const db::MonsterRow* a, const db::MonsterRow* b) {
                const std::int64_t ha = d_.monster_harm[static_cast<std::size_t>(a->id - 1)];
                const std::int64_t hb = d_.monster_harm[static_cast<std::size_t>(b->id - 1)];
                return ha != hb ? ha > hb : a->id < b->id;
            });
            const std::size_t room = std::min(history::SUMMARY_MONSTER_ENDED_LINES, LINES - shown.size());
            if (ended.size() > room) {
                ended.resize(room);
            }
            shown.insert(shown.end(), ended.begin(), ended.end());
            more = static_cast<std::int64_t>(t_.monsters.size()) - static_cast<std::int64_t>(shown.size());
        }
        for (const db::MonsterRow* m : shown) {
            const std::size_t i = static_cast<std::size_t>(m->id - 1);  // ids 1, 2, ... (P5-02 11.4)
            std::string state;
            switch (m->status) {
                case 1: state = "awake"; break;
                case 2:
                    state = sealed[i] != 0 ? "sealed in " + ref(9, m->lair_site) : std::string("asleep");
                    break;
                case 3: {
                    // P5-06 10.3: a slaying by a hero names the hero.
                    const history::KindDef* by_hero = v_.catalogue().find("monster_slain_by_hero");
                    const HistoryView::Event* d = v_.event(m->death_event);
                    const Id hero = by_hero != nullptr && d != nullptr && d->row.kind == by_hero->id ? role_of(*d, "hero") : 0;
                    state = hero != 0 ? "slain by " + ref(6, hero) + " of " + civ(m->slain_by) : "slain by " + civ(m->slain_by);
                    break;
                }
                default: state = "died"; break;
            }
            const db::SiteRow& lair = t_.sites[static_cast<std::size_t>(m->lair_site - 1)];  // a lair (11.4)
            const std::string kind_name = m->kind >= 1 && static_cast<std::size_t>(m->kind) <= t_.monster_kinds.size()
                                              ? escape_history_text(t_.monster_kinds[static_cast<std::size_t>(m->kind - 1)].name)
                                              : std::string("?");
            // P6-09a 12: the lairs it has had (its sites of kind 1) and the
            // times it was maimed (kind 51 with the value maimed).
            // The count is printed only for a monster that moved by a
            // monster_moved (a lair of ending 10), so that a world without
            // roaming kinds reads as at v23 (identity gate I-2): a lair
            // changed by an overrun alone adds nothing to the line.
            std::int64_t lairs_had = 0;
            bool roamed = false;
            for (const db::SiteRow& s : t_.sites) {
                lairs_had += (s.kind == 1 && s.monster == m->id) ? 1 : 0;
                roamed = roamed || (s.kind == 1 && s.monster == m->id && s.ending == 10);
            }
            std::string l = "  m" + num(m->id) + " " + escape_history_text(m->name) + ": " + kind_name + ", " + state +
                            ", lair " + ref(9, lair.id) + (roamed ? "; lairs " + num(lairs_had) : std::string()) +
                            " in " + region(lair.region) + ", since " + num(m->born) +
                            " e" + num(m->born_event) + ", raids " + num(raids[i]) + ", killed " + num(killed[i]) +
                            ", hoard " + num(m->hoard);
            if (m->died) {
                l += ", ended " + num(*m->died) + " e" + num(m->death_event);
            }
            // P5-11 10 item 5: what it hoards at E.
            bool first_hoard = true;
            for (const db::ArtifactRow& a : t_.artifacts) {
                const db::ArtifactHoldingRow* h = open_holding(t_, a.id);
                if (h != nullptr && h->state == 3 && h->holder == m->id) {
                    l += (first_hoard ? ", hoard ar" : ", ar") + num(a.id);
                    first_hoard = false;
                }
            }
            if (maimed[i] > 0) {
                l += "; maimed " + num(maimed[i]);  // P6-09a 12
            }
            line(std::move(l));
        }
        if (more > 0) {
            line("  and " + num(more) + " more");
        }
    }

    // P5-02 12.5: [sites].
    void sites() {
        line("[sites]");
        std::int64_t open = 0, lairs = 0, outposts = 0, mines = 0, towers = 0, shrines = 0, temples = 0, sanctums = 0;
        for (const db::SiteRow& x : t_.sites) {
            open += x.ended_year ? 0 : 1;
            lairs += x.kind == 1 ? 1 : 0;
            outposts += x.kind == 2 ? 1 : 0;
            mines += x.kind == 3 ? 1 : 0;   // P5-04 10.6
            towers += x.kind == 4 ? 1 : 0;  // P5-06 10.4
            shrines += x.kind == 5 ? 1 : 0;  // P5-08 10 item 6
            temples += x.kind == 6 ? 1 : 0;
            sanctums += x.kind == 7 ? 1 : 0;
        }
        line("sites: " + num(static_cast<std::int64_t>(t_.sites.size())) + "; open " + num(open) + "; lairs " +
             num(lairs) + ", outposts " + num(outposts) + ", mines " + num(mines) + ", towers " + num(towers) +
             ", shrines " + num(shrines) + ", temples " + num(temples) + ", sanctums " + num(sanctums));
        if (level_ != HistoryLevel::full) {
            return;
        }
        // P6-09a 12: ending 10, its monster moved on.
        static constexpr std::array<std::string_view, 10> ENDING = {"slain", "died",      "moved",      "lost",  "fell",
                                                                    "quiet", "abandoned", "suppressed", "taken", "moved on"};
        // P5-07 10 item 3: per mine its final depth and its sealing event.
        std::vector<std::int64_t> depth(t_.sites.size(), 0);
        std::vector<const HistoryView::Event*> sealing(t_.sites.size(), nullptr);
        {
            const history::KindDef* delved = v_.catalogue().find("delving_deepened");
            const history::KindDef* seal = v_.catalogue().find("deep_sealed");
            for (const HistoryView::Event& e : v_.events()) {
                const bool is_delve = delved != nullptr && e.row.kind == delved->id;
                const bool is_seal = seal != nullptr && e.row.kind == seal->id;
                const Id s = is_delve || is_seal ? role_of(e, "site") : 0;
                if (s < 1 || static_cast<std::size_t>(s) > t_.sites.size()) {
                    continue;
                }
                const auto i = static_cast<std::size_t>(s - 1);
                if (is_delve) {
                    depth[i] = std::max(depth[i], value_of(e, "depth", 0));
                } else if (sealing[i] == nullptr) {
                    sealing[i] = &e;
                }
            }
        }
        for (const db::SiteRow& x : t_.sites) {
            // P5-06 10.4: a tower, or a library when it stands in a settlement.
            std::string what = x.kind == 1   ? "lair"
                               : x.kind == 2 ? "outpost"
                               : x.kind == 3 ? "mine"
                               : x.kind == 10 ? "harbour of " + block_line_report_text(v_, BlockLine{named(v_, 3, x.founder_civ)})  // P6-02 14.1 item 4: c<id> <name>
                               : x.kind == 5 ? "shrine"  // P5-08 10 item 6
                               : x.kind == 6 ? "temple"
                               : x.kind == 7 ? "sanctum"
                               : x.settlement != 0 ? "library"
                                                   : "tower";
            // P5-08 10 item 6: sacred or profane after a shrine's name; FA-02
            // 13.1 item 4: "temple of <following>", "sanctum of the hidden
            // cult <following>".
            std::string after;
            // A harbour (kind 10) keeps its head; only kinds 5 to 9 read their
            // origin event here.
            if (const HistoryView::Event* o = x.kind >= 5 && x.kind <= 9 ? v_.event(x.origin_event) : nullptr) {
                if (x.kind == 5) {
                    after = value_of(*o, "profane", 0) == 1 ? ", profane" : ", sacred";
                } else if (x.kind == 8) {
                    what = "house of " + ref(7, role_of(*o, "guild"));  // FA-03 13.1 item 4
                } else if (x.kind == 9) {
                    // FA-04 14.1 item 4: "seat of <order> (fa<k>)".
                    const Id ord = role_of(*o, "order");
                    const std::string* n = v_.name(EntityType::faction, ord);
                    what = "seat of " + escape_history_text(n != nullptr ? *n : std::string()) + " (fa" + num(ord) + ")";
                } else if (x.kind == 6) {
                    what = "temple of " + ref(7, role_of(*o, "faction"));
                } else if (kind_of(*o).key == "cult_uncovered") {
                    // FA-02 r2 13.1 item 4: a refuge.
                    what = "refuge of the faithful of " + ref(7, role_of(*o, "faction")) + ", driven from " +
                           settlement(role_of(*o, "settlement"));
                } else {
                    what = "sanctum of the hidden cult " + ref(7, role_of(*o, "faction"));
                }
            }
            std::string l = "  si" + num(x.id) + " " + escape_history_text(x.name) + after + ": " + std::string(what) + " in " +
                            region(x.region) + " at " + num(x.x) + " " + num(x.y) + ", since " + num(x.origin_year) +
                            " e" + num(x.origin_event);
            if (x.founder_civ != 0) {
                l += ", of " + civ(x.founder_civ);
            }
            if (x.kind == 4) {
                const HistoryView::Event* o = v_.event(x.origin_event);
                const Id caster = o != nullptr ? role_of(*o, "figure") : 0;
                l += ", by " + (caster != 0 ? ref(6, caster) : std::string("no one"));
            }
            if (x.settlement != 0) {
                l += ", at " + settlement(x.settlement);
            }
            if (x.kind == 3) {
                const auto i = static_cast<std::size_t>(x.id - 1);  // ids 1, 2, ... (P5-02 11.4)
                if (depth[i] >= 1) {
                    l += ", depth " + num(depth[i]);
                }
                if (sealing[i] != nullptr) {
                    l += ", sealed " + num(sealing[i]->row.year) + " e" + num(sealing[i]->row.id);
                }
            }
            if (x.ended_year) {
                l += "; ended " + num(*x.ended_year) + " e" + num(x.ending_event) + " " +
                     std::string(word(ENDING, x.ending, 1));
            } else {
                l += "; open";
            }
            line(std::move(l));
        }
    }

    void settlement_line(const db::SettlementRow& s) {
        std::string l = "  s" + num(s.id) + " " + escape_history_text(s.name) + ": " +
                        std::string(kind_word(s.kind)) + ", " + std::string(status_word(s.status)) +
                        ", population " + num(s.population) + ", " +
                        (s.owner_civ != 0 ? civ(s.owner_civ) : std::string("no owner")) + ", at " + num(s.x) + " " +
                        num(s.y) + " in " + region(s.region) + ", founded " + num(s.founded_year) + " by " +
                        civ(s.founder_civ);
        if (s.ruined_year) {
            l += ", ruined " + num(*s.ruined_year) + ", e" + num(s.ruin_event);
        }
        if (s.status == 3 || s.status == 4) {
            l += ", last held by " + last_held_by(s.id);  // r17 24.7 (A10)
        }
        line(std::move(l));
    }

    // --- [present]'s lists (24.7) -------------------------------------------

    [[nodiscard]] std::string last_held_by(Id settlement_id) const {
        const Id* c = settlement_row(std::span<const Id>(d_.last_held_by), settlement_id);  // r21 26.7
        return c != nullptr && *c != 0 ? civ(*c) : std::string("no one");
    }

    // The value of key `key` of event e, or `none` when its kind has none.
    [[nodiscard]] std::int64_t value_of(const HistoryView::Event& e, std::string_view key, std::int64_t none) const {
        const std::int64_t seq = kind_of(e).value_seq(key);
        return seq >= 1 && static_cast<std::size_t>(seq) <= e.values.size() ? e.values[static_cast<std::size_t>(seq - 1)]
                                                                            : none;
    }

    // The first participant of `role` (by key) of event e, or 0.
    [[nodiscard]] Id role_of(const HistoryView::Event& e, std::string_view role) const {
        const history::RoleDef* r = kind_of(e).find_role(role);
        if (r == nullptr) {
            return 0;
        }
        for (const db::EventParticipantRow& p : e.participants) {  // seq order
            if (p.role == r->seq) {
                return p.entity_id;
            }
        }
        return 0;
    }

    void ruins() {
        std::vector<const db::SettlementRow*> rows;
        for (const db::SettlementRow& s : t_.settlements) {
            if (s.status == 3) {
                rows.push_back(&s);
            }
        }
        line("ruins: " + num(static_cast<std::int64_t>(rows.size())));
        std::int64_t more = 0;
        if (level_ == HistoryLevel::summary && rows.size() > RUINS_LISTED_MAX) {
            more = static_cast<std::int64_t>(rows.size());
            rows = summary_ruins(std::move(rows));
            more -= static_cast<std::int64_t>(rows.size());
        }
        for (const db::SettlementRow* s : rows) {
            std::string l = "  s" + num(s->id) + " " + escape_history_text(s->name) + " in " + region(s->region);
            // P5-02 12.3: the region's name when it was ruined, if it differs.
            if (s->ruined_year) {
                const std::string* then = v_.region_name_at_year(s->region, *s->ruined_year);
                const std::string* now = v_.region_name_at_year(s->region, t_.end_year);
                if (then != nullptr && now != nullptr && *then != *now) {
                    l += ", then called " + escape_history_text(*then);
                }
            }
            l += ":";
            if (s->ruined_year) {  // set while ruined (5.3: with ruin_event)
                const HistoryView::Event& e = event(s->ruin_event);
                l += " ruined " + num(*s->ruined_year) + ", e" + num(s->ruin_event) + " " + ruin_how(e, s->ending) + ";";
            }
            line(l + " last held by " + last_held_by(s->id));
        }
        if (more > 0) {
            line("  and " + num(more) + " more");
        }
    }

    // P5-03a 9.3: at summary, more than RUINS_LISTED_MAX ruins are listed as
    // the union of the RUINS_EACH oldest, largest and most recent, ascending
    // id. `rows` ascending id, each ruined (ruined_year set).
    static constexpr std::size_t RUINS_LISTED_MAX = 15;
    static constexpr std::size_t RUINS_EACH = 5;
    [[nodiscard]] std::vector<const db::SettlementRow*> summary_ruins(std::vector<const db::SettlementRow*> rows) const {
        std::vector<Id> largest(t_.settlements.size() + 1, 0);  // per settlement id: its largest census population
        for (const db::SettlementCensusRow& c : t_.census) {
            if (c.settlement >= 1 && static_cast<std::size_t>(c.settlement) < largest.size()) {
                Id& x = largest[static_cast<std::size_t>(c.settlement)];
                x = std::max(x, c.population);
            }
        }
        const auto size_of = [&largest](const db::SettlementRow* r) {
            return r->id >= 1 && static_cast<std::size_t>(r->id) < largest.size() ? largest[static_cast<std::size_t>(r->id)]
                                                                                   : Id{0};
        };
        const auto year_of = [](const db::SettlementRow* r) { return r->ruined_year.value_or(0); };
        std::vector<const db::SettlementRow*> chosen;
        const auto take = [&](auto less) {
            std::vector<const db::SettlementRow*> order = rows;
            std::stable_sort(order.begin(), order.end(), less);
            chosen.insert(chosen.end(), order.begin(), order.begin() + static_cast<std::ptrdiff_t>(RUINS_EACH));
        };
        take([&](const db::SettlementRow* a, const db::SettlementRow* b) {
            return year_of(a) != year_of(b) ? year_of(a) < year_of(b) : a->id < b->id;
        });
        take([&](const db::SettlementRow* a, const db::SettlementRow* b) {
            return size_of(a) != size_of(b) ? size_of(a) > size_of(b) : a->id < b->id;
        });
        take([&](const db::SettlementRow* a, const db::SettlementRow* b) {
            return year_of(a) != year_of(b) ? year_of(a) > year_of(b) : a->id > b->id;
        });
        std::stable_sort(chosen.begin(), chosen.end(),
                         [](const db::SettlementRow* a, const db::SettlementRow* b) { return a->id < b->id; });
        chosen.erase(std::unique(chosen.begin(), chosen.end()), chosen.end());
        return chosen;
    }

    // r19 25.3 item 1: how a settlement was ruined, by its ruin event's kind.
    // P5-02 12.3: an overrun, and the plague or famine of an abandonment.
    [[nodiscard]] std::string ruin_how(const HistoryView::Event& e, std::int64_t ending) const {
        const std::string& key = kind_of(e).key;
        if (key == "sacked") {
            const Id by = role_of(e, "attacker");
            return by != 0 ? "sacked by " + civ(by) : std::string("sacked");
        }
        if (key == "settlement_overrun") {
            const Id m = role_of(e, "monster");
            return m != 0 ? "overrun by " + ref(8, m) : std::string("overrun");
        }
        if (key == "hold_lost") {  // P5-07 10 item 4
            const Id m = role_of(e, "monster");
            return m != 0 ? "lost to " + ref(8, m) : std::string("lost");
        }
        std::string after = ending == 3 ? " after plague" : ending == 4 ? " after famine" : "";
        if (ending == 6) {  // P5-03 11.3: the monster of the settlement_fled cause
            for (const Id c : e.causes) {
                const HistoryView::Event& f = event(c);
                if (kind_of(f).key == "settlement_fled") {
                    const Id m = role_of(f, "monster");
                    after = m != 0 ? " for fear of " + ref(8, m) : std::string(" for fear");
                    break;
                }
            }
        }
        if (key == "settlement_abandoned") {
            return "abandoned" + after;
        }
        if (key == "settlement_abandoned_to") {
            return "abandoned" + after + ", survivors to " + settlement(role_of(e, "destination"));
        }
        return escape_history_text(key);
    }

    // r21 26.3 (F3): the refuges still hidden at E.
    void refuges() {
        const history::KindDef* refugees = v_.catalogue().find("refugees_settled");
        std::vector<const db::SettlementRow*> rows;
        std::int64_t n = 0;
        for (const db::SettlementRow& s : t_.settlements) {
            if (refugees != nullptr && standing(s.status) && event(s.founding_event).row.kind == refugees->id) {
                ++n;
                if (hidden_at_end(s.id)) {
                    rows.push_back(&s);
                }
            }
        }
        line("hidden refuges: " + num(static_cast<std::int64_t>(rows.size())) + " of " + num(n) +
             " founded by flight");
        for (const db::SettlementRow* s : rows) {
            const Id origin = role_of(event(s->founding_event), "origin");
            line("  s" + num(s->id) + " " + escape_history_text(s->name) + " in " + region(s->region) + ": " +
                 (s->owner_civ != 0 ? civ(s->owner_civ) : std::string("no owner")) + ", population " +
                 num(s->population) + ", founded " + num(s->founded_year) + " by flight from " + settlement(origin) +
                 ", e" + num(s->founding_event));
        }
    }

    // 26.3: the refuge's refuge_hidden (smallest id) has end_year >= E - 1;
    // "not hidden" when it has none (26.7).
    [[nodiscard]] bool hidden_at_end(Id settlement_id) const {
        const std::int64_t* end = settlement_row(std::span<const std::int64_t>(d_.refuge_hidden_end), settlement_id);
        return end != nullptr && *end >= 0 && *end >= t_.end_year - 1;
    }

    // r21 26.2: every row of region_name with the name it replaced.
    void renamed_regions() {
        const std::span<const db::RegionNameRow> rows = v_.region_names();
        line("renamed regions: " + num(static_cast<std::int64_t>(rows.size())));
        for (std::size_t i = 0; i < rows.size(); ++i) {
            const db::RegionNameRow& r = rows[i];
            const std::string* geographic = v_.name(EntityType::region, r.region);
            const std::string& previous =
                (i > 0 && rows[i - 1].region == r.region) ? rows[i - 1].name
                                                          : (geographic != nullptr ? *geographic : r.name);
            const HistoryView::Event& e = event(r.event);
            std::string l = "  rg" + num(r.region) + ": " + escape_history_text(r.name) + " since " + num(r.from_year) +
                            ", e" + num(r.event);
            if (!e.causes.empty()) {
                const Id c = e.causes.front();
                l += " after e" + num(c) + " " + escape_history_text(kind_of(event(c)).key);
            }
            l += "; formerly " + escape_history_text(previous);
            // FA-01 16.1: the renaming rule's key, from the value rule.
            static constexpr std::array<std::string_view, 8> RULE_KEYS = {
                "conquest", "capital_sack", "great_sack", "slaughter", "plague", "heartland", "ravage", "deep"};
            const std::int64_t rule = value_of(e, "rule", 0);
            if (rule >= 1 && rule <= 8) {
                l += " (" + std::string(RULE_KEYS[static_cast<std::size_t>(rule - 1)]) + ")";
            }
            line(l);
        }
    }

    void open_wars() {
        std::vector<const db::RelationRow*> rows;
        const Id joined = kind_id("ally_joined_war");
        const Id vassal_joined = kind_id("vassal_joined_war");  // FA-01 4.2, 4.3
        const Id defended = kind_id("overlord_defended");
        for (const db::RelationRow& r : t_.relations) {
            if (r.kind != "war" || r.until) {
                continue;
            }
            const Id k = r.since_event >= 1 ? event(r.since_event).row.kind : 0;
            if (k != joined && k != vassal_joined && k != defended) {
                rows.push_back(&r);  // P5-04 10.4: an ally's joined row is not a war
            }
        }
        std::stable_sort(rows.begin(), rows.end(), [](const db::RelationRow* a, const db::RelationRow* b) {
            if (a->since != b->since) return a->since < b->since;
            if (a->a_type != b->a_type) return a->a_type < b->a_type;
            if (a->a_id != b->a_id) return a->a_id < b->a_id;
            if (a->b_type != b->b_type) return a->b_type < b->b_type;
            return a->b_id < b->b_id;
        });
        line("open wars: " + num(static_cast<std::int64_t>(rows.size())));
        for (const db::RelationRow* r : rows) {
            line("  e" + num(r->since_event) + " " + ref(r->a_type, r->a_id) + " against " + ref(r->b_type, r->b_id) +
                 " over " + region(event(r->since_event).row.region) + ", since " + num(r->since));
        }
    }

    void standing_claims() {
        line("standing claims: " + num(static_cast<std::int64_t>(d_.standing_claims.size())));
        for (const Id id : d_.standing_claims) {
            const HistoryView::Event& e = event(id);
            std::string l = "  e" + num(id) + " " + num(e.row.year) + " " + civ(role_of(e, "claimant")) + " on " +
                            civ(role_of(e, "holder")) + ": " + region(e.row.region);
            const history::RoleDef* s = kind_of(e).find_role("settlement");
            bool first = true;
            for (const db::EventParticipantRow& p : e.participants) {
                if (s != nullptr && p.role == s->seq) {
                    l += (first ? ", for " : ", ") + settlement(p.entity_id);
                    first = false;
                }
            }
            line(std::move(l));
        }
    }

    // --- [peoples] (P5-03 17.2) ----------------------------------------------

    void peoples() {
        line("[peoples]");
        static constexpr std::array<std::string_view, 3> BAND = {"hatred", "wariness", "friendship"};
        static constexpr std::array<std::string_view, 4> STANDING = {"subject", "tolerated", "accepted", "ruling"};
        const history::KindDef* met_kind = v_.catalogue().find("peoples_met");
        const history::KindDef* turn_kind = v_.catalogue().find("disposition_turned");
        const auto plural = [this](Id race) {
            const std::string* p = v_.race_plural(race);
            return p != nullptr ? escape_history_text(*p) : "ra" + num(race);
        };
        std::vector<Id> present;
        for (const db::RaceRow& r : t_.races) {
            if (r.present != 0) {
                present.push_back(r.id);
            }
        }
        struct PairLine {
            Id a = 0, b = 0;
            const db::RaceRelationRow* last = nullptr;
            const HistoryView::Event* met = nullptr;
            const HistoryView::Event* turned = nullptr;
            std::int64_t old_band = -1;  // P5-03a 9.4: the band before the last turn
        };
        std::vector<PairLine> pairs;
        for (std::size_t i = 0; i < present.size(); ++i) {
            for (std::size_t j = i + 1; j < present.size(); ++j) {
                pairs.push_back(PairLine{present[i], present[j], nullptr, nullptr, nullptr, -1});
            }
        }
        const auto find_pair = [&pairs](Id a, Id b) -> PairLine* {
            for (PairLine& p : pairs) {
                if (p.a == std::min(a, b) && p.b == std::max(a, b)) {
                    return &p;
                }
            }
            return nullptr;
        };
        for (const db::RaceRelationRow& r : t_.race_relations) {
            if (PairLine* p = find_pair(r.race_a, r.race_b)) {
                p->last = &r;
            }
        }
        for (const HistoryView::Event& e : v_.events()) {
            const bool met = met_kind != nullptr && e.row.kind == met_kind->id;
            const bool turned = turn_kind != nullptr && e.row.kind == turn_kind->id;
            if (!met && !turned) {
                continue;
            }
            if (PairLine* p = find_pair(role_of(e, "race_a"), role_of(e, "race_b"))) {
                // Bands change only at turns: the band before a turn is the
                // previous turn's band, else the meeting's.
                const HistoryView::Event* before = p->turned != nullptr ? p->turned : p->met;
                if (turned) {
                    p->old_band = before != nullptr ? value_of(*before, "band", -1) : -1;
                }
                (met ? p->met : p->turned) = &e;
            }
        }
        std::array<std::int64_t, 3> bands{};
        std::int64_t met_count = 0;
        for (const PairLine& p : pairs) {
            if (p.last != nullptr) {
                ++met_count;
                if (p.last->band >= 0 && p.last->band <= 2) {
                    ++bands[static_cast<std::size_t>(p.last->band)];
                }
            }
        }
        line("pairs: " + num(static_cast<std::int64_t>(pairs.size())) + "; met " + num(met_count) + "; hatred " +
             num(bands[0]) + ", wariness " + num(bands[1]) + ", friendship " + num(bands[2]));
        const bool many = static_cast<std::int64_t>(t_.civilizations.size()) > history::SUMMARY_LINES_CIVS;
        const bool full = level_ == HistoryLevel::full;
        std::vector<std::string> pair_lines;
        for (const PairLine& p : pairs) {
            if (!full && (many || p.turned == nullptr)) {
                continue;
            }
            std::string l = "  " + plural(p.a) + " and " + plural(p.b) + ": ";
            if (p.last == nullptr || p.met == nullptr) {
                l += "never met";
            } else {
                l += std::string(word(BAND, p.last->band, 0)) + " " + num(p.last->disposition) + ", met " +
                     num(p.met->row.year) + " e" + num(p.met->row.id);
                if (value_of(*p.met, "sealed", 0) == 1) {
                    l += " by word";  // P5-03a 9.4
                }
                if (p.turned != nullptr) {
                    l += ", turned " + num(p.turned->row.year) + " e" + num(p.turned->row.id);
                    if (p.old_band >= 0 && p.old_band <= 2) {
                        l += " from " + std::string(word(BAND, p.old_band, 0));
                    }
                }
            }
            pair_lines.push_back(std::move(l));
        }
        for (std::string& l : pair_lines) {
            line(std::move(l));
        }
        // P5-03a 9.4: the races that met no one, then the other unmet pairs,
        // at both levels.
        const auto met_any = [&pairs](Id race) {
            return std::any_of(pairs.begin(), pairs.end(), [race](const PairLine& p) {
                return p.last != nullptr && p.met != nullptr && (p.a == race || p.b == race);
            });
        };
        if (present.size() >= 2U) {
            for (const Id r : present) {
                if (!met_any(r)) {
                    line("  the " + plural(r) + " met no other people");
                }
            }
        }
        std::string unmet;
        for (const PairLine& p : pairs) {
            if ((p.last == nullptr || p.met == nullptr) && met_any(p.a) && met_any(p.b)) {
                unmet += (unmet.empty() ? "" : ", ") + plural(p.a) + " and " + plural(p.b);
            }
        }
        if (!unmet.empty()) {
            line("  never met: " + unmet);
        }
        std::int64_t arrivals = 0, sheltered = 0, expulsions = 0, expelled = 0;
        for (const HistoryView::Event& e : v_.events()) {
            const std::string& key = kind_of(e).key;
            const bool arrived = key == "refugees_arrived";
            if (!arrived && key != "people_expelled") {
                continue;
            }
            const std::int64_t seq = kind_of(e).value_seq("people");
            const std::int64_t people =
                seq >= 1 && static_cast<std::size_t>(seq) <= e.values.size() ? e.values[static_cast<std::size_t>(seq - 1)] : 0;
            (arrived ? arrivals : expulsions) += 1;
            (arrived ? sheltered : expelled) += std::max<std::int64_t>(0, people);
        }
        const std::vector<history::MixedSettlement> mixed = history::mixed_at_end(t_);
        line("mixed: " + pl(static_cast<std::int64_t>(mixed.size()), "settlement") + " at E; refugees: " +
             pl(arrivals, "arrival") + ", " + num(sheltered) + " people; expelled: " + pl(expulsions, "time") + ", " +
             num(expelled) + " people");  // P5-03a 9.4: plurals
        if (!full) {
            return;
        }
        for (const history::MixedSettlement& m : mixed) {
            const db::SettlementRow& s = t_.settlements[static_cast<std::size_t>(m.settlement - 1)];
            std::string l = "  s" + num(s.id) + " " + escape_history_text(s.name) + " (" +
                            (s.owner_civ != 0 ? civ(s.owner_civ) : std::string("no owner")) + "): ";
            // P5-03a 9.4: the ruling race first, then share descending, then
            // race id.
            auto shares = m.shares;
            std::stable_sort(shares.begin(), shares.end(), [](const auto& x, const auto& y) {
                const bool rx = x.standing == 3;
                const bool ry = y.standing == 3;
                if (rx != ry) {
                    return rx;
                }
                return x.share != y.share ? x.share > y.share : x.race < y.race;
            });
            for (std::size_t i = 0; i < shares.size(); ++i) {
                if (i > 0) {
                    l += "; ";
                }
                l += plural(shares[i].race) + " " + num(shares[i].share) + " " +
                     std::string(word(STANDING, shares[i].standing, 0));
            }
            line(std::move(l));
        }
    }

    // --- [stats] (6.9) ------------------------------------------------------

    // r19 25.7 item 4: at summary only the keys of SUMMARY_STATS.
    // --- [alliances] (P5-04 10.2) -------------------------------------------

    [[nodiscard]] Id kind_id(std::string_view key) const {
        const history::KindDef* k = v_.catalogue().find(key);
        return k != nullptr ? k->id : -1;
    }
    [[nodiscard]] std::string civ_tag(Id c) const {
        const db::CivilizationRow* r = find_civilization(t_, c);
        return "c" + num(c) + " " + escape_history_text(r != nullptr ? r->name : std::string());
    }

    void alliances() {
        line("[alliances]");
        const bool full = level_ == HistoryLevel::full;
        const bool counts_only = !full && static_cast<std::int64_t>(t_.civilizations.size()) > history::SUMMARY_LINES_CIVS;
        const Id lapsed = kind_id("alliance_lapsed"), broken = kind_id("alliance_broken");
        const Id spurned = kind_id("alliance_spurned"), betrayed = kind_id("alliance_betrayed");
        const Id formed = kind_id("alliance_formed");
        const Id joined = kind_id("ally_joined_war"), refused = kind_id("ally_refused");
        const Id withdrew = kind_id("ally_withdrew"), shared = kind_id("spoils_shared");
        const Id withheld = kind_id("spoils_withheld"), declared = kind_id("war_declared");
        const Id opened = kind_id("trade_opened"), trade_broken = kind_id("trade_broken");
        const Id arms = kind_id("arms_sold");
        std::vector<const db::RelationRow*> rows, trades;
        for (const db::RelationRow& r : t_.relations) {
            (r.kind == "alliance" ? rows : trades).push_back(&r);
            if (r.kind != "alliance" && r.kind != "trade") {
                trades.pop_back();
            }
        }
        const auto by_from = [](const db::RelationRow* a, const db::RelationRow* b) {
            if (a->since != b->since) return a->since < b->since;
            if (a->a_id != b->a_id) return a->a_id < b->a_id;
            return a->b_id < b->b_id;
        };
        std::stable_sort(rows.begin(), rows.end(), by_from);
        std::stable_sort(trades.begin(), trades.end(), by_from);
        std::int64_t n_formed = 0, n_lapsed = 0, n_broken = 0, n_spurned = 0, n_betrayed = 0, n_realm = 0, standing = 0;
        std::int64_t j_all = 0, j_def = 0, n_ref = 0, n_wd = 0, n_gr = 0, n_wh = 0, p_owed = 0, p_gr = 0;
        std::int64_t wars = 0, n_opened = 0, n_tb = 0, tb[3] = {0, 0, 0}, n_arms = 0;
        std::vector<Id> with_ally;
        for (const HistoryView::Event& e : v_.events()) {
            const Id k = e.row.kind;
            n_formed += k == formed ? 1 : 0;
            n_ref += k == refused ? 1 : 0;
            n_wd += k == withdrew ? 1 : 0;
            wars += k == declared ? 1 : 0;
            n_opened += k == opened ? 1 : 0;
            n_arms += k == arms ? 1 : 0;
            if (k == trade_broken) {
                ++n_tb;
                if (!e.values.empty() && e.values[0] >= 0 && e.values[0] <= 2) {
                    ++tb[e.values[0]];
                }
            }
            if (k == joined) {
                ++j_all;
                j_def += (!e.values.empty() && e.values[0] == 0) ? 1 : 0;
                for (const Id c : e.causes) {
                    if (event(c).row.kind == declared) {
                        with_ally.push_back(c);
                    }
                }
            }
            if (k == shared || k == withheld) {
                const std::int64_t share = e.values.empty() ? 0 : e.values[0];
                p_owed += share;
                (k == shared ? n_gr : n_wh) += 1;
                p_gr += k == shared ? share : 0;
            }
        }
        std::stable_sort(with_ally.begin(), with_ally.end());
        with_ally.erase(std::unique(with_ally.begin(), with_ally.end()), with_ally.end());
        for (const db::RelationRow* r : rows) {
            if (!r->until) {
                ++standing;
                continue;
            }
            const Id k = event(r->until_event).row.kind;
            n_lapsed += k == lapsed ? 1 : 0;
            n_broken += k == broken ? 1 : 0;
            n_spurned += k == spurned ? 1 : 0;
            n_betrayed += k == betrayed ? 1 : 0;
            n_realm += (k != lapsed && k != broken && k != spurned && k != betrayed) ? 1 : 0;
        }
        line("alliances: " + num(n_formed) + " formed, " + num(standing) + " standing at E; ended: " + num(n_lapsed) +
             " lapsed, " + num(n_broken) + " broken, " + num(n_spurned) + " spurned, " + num(n_betrayed) +
             " betrayed, " + num(n_realm) + " with a realm");
        // The alliance lines.
        std::vector<std::string> lines;
        std::int64_t more = 0;
        if (!counts_only) {
            for (const db::RelationRow* r : rows) {
                const Id end_kind = r->until ? event(r->until_event).row.kind : 0;
                if (!full && r->until && end_kind != betrayed && end_kind != spurned) {
                    continue;
                }
                if (!full && static_cast<std::int64_t>(lines.size()) >= history::SUMMARY_ALLIANCES_MAX) {
                    ++more;
                    continue;
                }
                // P5-04a 12.3: the basis part names the foe of bases 1 and 2.
                const HistoryView::Event& f = event(r->since_event);
                const Id foe = role_of(f, "foe");
                const std::int64_t basis = value_of(f, "basis", -1);
                std::string part = std::string(alliance_basis_word(v_, r->since_event));
                if (basis == 1 && foe != 0) {
                    part = "against " + civ_tag(foe);
                } else if (basis == 2 && foe != 0) {
                    part = "in fear of " + civ_tag(foe);
                }
                std::string l = "  " + civ_tag(r->a_id) + " and " + civ_tag(r->b_id) + ": " + num(r->since) + "-" +
                                (r->until ? num(*r->until) : std::string("E")) + ", " + part;
                l += ", e" + num(r->since_event);
                std::int64_t k_renew = 0, k_join = 0, k_ref = 0, k_gr = 0, k_wh = 0;
                Id soured = 0;  // P5-07 10 item 5: the first withholding with grievance 1
                const auto pair_is = [&](Id x, Id y) {
                    return (x == r->a_id && y == r->b_id) || (x == r->b_id && y == r->a_id);
                };
                const std::int64_t last = r->until ? *r->until : t_.end_year;
                // P5-04a 6.3: every due year s + n * term the alliance stood at.
                const std::int64_t term = value_of(f, "term", 0);
                if (term >= 1 && last - 1 >= r->since) {
                    k_renew = (last - 1 - r->since) / term;
                }
                for (const HistoryView::Event& e : v_.events()) {
                    const Id k = e.row.kind;
                    // P5-04a 11 item 9: the shares by id, after the formation and
                    // before the closing event.
                    if ((k == shared || k == withheld) && e.row.id > r->since_event &&
                        (!r->until || e.row.id < r->until_event) &&
                        pair_is(role_of(e, "principal"), role_of(e, "ally"))) {
                        (k == shared ? k_gr : k_wh) += 1;
                        if (k == withheld && soured == 0 && value_of(e, "grievance", 0) == 1) {
                            soured = e.row.id;
                        }
                    }
                    if (e.row.year < r->since || e.row.year > last) {
                        continue;
                    }
                    if ((k == joined || k == refused) && pair_is(role_of(e, "ally"), role_of(e, "partner"))) {
                        (k == joined ? k_join : k_ref) += 1;
                    }
                }
                if (k_renew > 0) {
                    l += "; renewed " + num(k_renew);
                }
                if (k_join > 0 || k_ref > 0) {
                    l += "; joined " + num(k_join) + ", refused " + num(k_ref);
                }
                if (k_gr > 0 || k_wh > 0) {
                    l += "; spoils " + num(k_gr) + " granted, " + num(k_wh) + " withheld";
                }
                if (soured != 0) {
                    l += "; soured e" + num(soured);
                }
                if (r->until) {
                    const std::string_view w = end_kind == lapsed     ? "lapsed"
                                               : end_kind == broken   ? "broken"
                                               : end_kind == spurned  ? "spurned"
                                               : end_kind == betrayed ? "betrayed"
                                                                      : "ended";
                    l += "; " + std::string(w) + " e" + num(r->until_event);
                }
                lines.push_back(std::move(l));
            }
        }
        for (std::string& l : lines) {
            line(std::move(l));
        }
        if (more > 0) {
            line("  and " + num(more) + " more");
        }
        line("calls to arms: " + num(j_all) + " joined (" + num(j_def) + " in defence, " + num(j_all - j_def) +
             " in attack), " + num(n_ref) + " refused, " + num(n_wd) + " withdrew; wars with an ally: " +
             num(static_cast<std::int64_t>(with_ally.size())) + " of " + num(wars));
        if (n_gr + n_wh == 0) {
            line("spoils: none");
        } else {
            line("spoils: " + num(n_gr + n_wh) + " owed, " + num(n_gr) + " granted, " + num(n_wh) + " withheld; " +
                 num(p_owed) + " people owed, " + num(p_gr) + " granted");
        }
        if (!d_.bloc_any) {
            line("largest bloc: none");
        } else {
            // Reading: ASCII text (lint non-ascii-literal), "permille" for the sign.
            std::string l = "largest bloc: " + num(d_.bloc_max) + " permille, c" + num(d_.bloc_max_civ);
            for (std::size_t k = 0; k < d_.bloc_max_allies.size(); ++k) {
                l += (k == 0 ? " with c" : ", c") + num(d_.bloc_max_allies[k]);
            }
            line(l + " in " + num(d_.bloc_max_year));
        }
        std::int64_t trade_standing = 0;
        for (const db::RelationRow* r : trades) {
            trade_standing += r->until ? 0 : 1;
        }
        line("trade: " + num(n_opened) + " opened, " + num(trade_standing) + " standing at E; broken " + num(n_tb) +
             " (war " + num(tb[0]) + ", cooled " + num(tb[1]) + ", out of reach " + num(tb[2]) + "); arms sold " +
             num(n_arms));
        if (!full) {
            return;
        }
        for (const db::RelationRow* r : trades) {
            std::string l = "  " + civ_tag(r->a_id) + " and " + civ_tag(r->b_id) + ": " + num(r->since) + "-" +
                            (r->until ? num(*r->until) : std::string("E")) + ", e" + num(r->since_event);
            const std::int64_t last = r->until ? *r->until : t_.end_year;
            for (const HistoryView::Event& e : v_.events()) {
                if (e.row.kind == arms && e.row.year >= r->since && e.row.year <= last) {
                    const Id seller = role_of(e, "seller");
                    const Id buyer = role_of(e, "buyer");
                    if ((seller == r->a_id && buyer == r->b_id) || (seller == r->b_id && buyer == r->a_id)) {
                        l += "; arms from c" + num(seller);
                        break;
                    }
                }
            }
            if (r->until) {  // P5-04a 12.5
                l += (event(r->until_event).row.kind == trade_broken ? "; broken e" : "; ended e") + num(r->until_event);
            }
            line(std::move(l));
        }
    }

    // --- [vassalage] (FA-01 16.1) -------------------------------------------

    void vassalage() {
        line("[vassalage]");
        const Id submitted = kind_id("vassal_submitted"), tribute = kind_id("vassal_tribute");
        const Id joined = kind_id("vassal_joined_war"), refused = kind_id("vassal_refused");
        const Id rebelled = kind_id("vassal_rebelled"), defended = kind_id("overlord_defended");
        std::int64_t n = 0, after_war = 0;
        for (const HistoryView::Event& e : v_.events()) {
            if (e.row.kind == submitted) {
                ++n;
                after_war += value_of(e, "how", -1) == 0 ? 1 : 0;
            }
        }
        if (n == 0) {
            line("vassalage: none");
            return;
        }
        std::vector<const db::RelationRow*> rows;
        for (const db::RelationRow& r : t_.relations) {
            if (r.kind == "vassal") {
                rows.push_back(&r);
            }
        }
        std::stable_sort(rows.begin(), rows.end(), [](const db::RelationRow* a, const db::RelationRow* b) {
            if (a->since != b->since) return a->since < b->since;
            if (a->a_id != b->a_id) return a->a_id < b->a_id;
            return a->b_id < b->b_id;
        });
        static constexpr std::array<std::string_view, 10> WORDS = {
            "won", "truce", "overlord fell", "overlord bowed", "outgrew", "released", "let go", "absorbed", "ended",
            "standing"};
        std::array<std::int64_t, WORDS.size()> by_word{};
        std::vector<BondEnd> ends;
        for (const db::RelationRow* r : rows) {
            const BondEnd end = vassal_bond_end(v_, *r);
            ends.push_back(end);
            for (std::size_t k = 0; k < WORDS.size(); ++k) {
                by_word[k] += WORDS[k] == end.word ? 1 : 0;
            }
        }
        line("vassalage: " + num(n) + " submitted (" + num(after_war) + " after a war, " + num(n - after_war) +
             " under threat), " + num(by_word[9]) + " standing at E; ended: " + num(by_word[0]) + " won in war, " +
             num(by_word[1]) + " by a truce, " + num(by_word[2]) + " at the overlord's fall, " + num(by_word[3]) +
             " by the overlord's submission, " + num(by_word[4]) + " by weakness, " + num(by_word[5]) +
             " released, " + num(by_word[6]) + " let go, " + num(by_word[7]) + " absorbed, " + num(by_word[8]) +
             " with the vassal's end");
        const bool full = level_ == HistoryLevel::full;
        const bool counts_only = !full && static_cast<std::int64_t>(t_.civilizations.size()) > history::SUMMARY_LINES_CIVS;
        const history::RebellionOutcomes ro = history::rebellion_outcomes(v_, t_.relations);
        std::int64_t shown = 0, more = 0;
        for (std::size_t i = 0; i < rows.size() && !counts_only; ++i) {
            const db::RelationRow& r = *rows[i];
            const BondEnd& end = ends[i];
            if (!full) {
                const bool told = !r.until || end.word == "won" || end.word == "truce" || end.word == "absorbed";
                if (!told) {
                    continue;
                }
                if (shown >= history::SUMMARY_VASSALS_MAX) {
                    ++more;
                    continue;
                }
            }
            ++shown;
            const HistoryView::Event& s = event(r.since_event);
            std::string l = "  " + civ_tag(r.a_id) + " under " + civ_tag(r.b_id) + ": " + num(r.since) + "-" +
                            (r.until ? num(*r.until) : std::string("E")) + ", " +
                            (value_of(s, "how", -1) == 1 ? "under threat" : "after a war") + ", e" + num(r.since_event);
            const Id last = end.event != 0 ? end.event : std::numeric_limits<Id>::max();
            std::int64_t k_tr = 0, people = 0, k_join = 0, k_ref = 0;
            std::vector<Id> rebels;
            for (const HistoryView::Event& e : v_.events()) {
                if (e.row.id <= r.since_event || e.row.id > last) {
                    continue;
                }
                const Id k = e.row.kind;
                if (k == tribute && role_of(e, "payer") == r.a_id && role_of(e, "payee") == r.b_id &&
                    value_of(e, "forfeit", 0) == 0) {
                    ++k_tr;
                    people += value_of(e, "people", 0);
                } else if ((k == joined || k == refused) && role_of(e, "vassal") == r.a_id &&
                           role_of(e, "overlord") == r.b_id) {
                    (k == joined ? k_join : k_ref) += 1;
                } else if (k == rebelled && role_of(e, "rebel") == r.a_id && role_of(e, "overlord") == r.b_id) {
                    rebels.push_back(e.row.id);
                }
            }
            if (k_tr > 0) {
                // FA-05 6 item 5: time/times, person/people.
                l += "; tribute " + num(k_tr) + (k_tr == 1 ? " time, " : " times, ") + num(people) +
                     (people == 1 ? " person" : " people");
            }
            if (k_join > 0 || k_ref > 0) {
                l += "; joined " + num(k_join) + ", refused " + num(k_ref);
            }
            for (std::size_t k = 0; k < rebels.size(); ++k) {
                l += (k == 0 ? "; rebelled e" : ", e") + num(rebels[k]);
                // FA-01a 4.3: a rebellion counted lost (L-V12).
                if (std::binary_search(ro.lost_events.begin(), ro.lost_events.end(), rebels[k])) {
                    l += " (lost)";
                }
            }
            if (r.until) {
                l += "; " + std::string(end.word) + " e" + num(end.event);
            }
            line(std::move(l));
        }
        if (more > 0) {
            line("  and " + num(more) + " more");
        }
        std::int64_t j_all = 0, j_def = 0, n_ref = 0, n_exc = 0, came = 0;
        for (const HistoryView::Event& e : v_.events()) {
            const Id k = e.row.kind;
            if (k == joined) {
                ++j_all;
                j_def += value_of(e, "side", -1) == 0 ? 1 : 0;
            } else if (k == refused) {
                ++n_ref;
                n_exc += value_of(e, "counted", -1) == 0 ? 1 : 0;
            } else if (k == defended) {
                ++came;
            }
        }
        line("calls: " + num(j_all) + " joined (" + num(j_def) + " in defence, " + num(j_all - j_def) +
             " in attack), " + num(n_ref) + " refused (" + num(n_exc) + " excused); overlords came " + num(came));
        line("rebellions: " + num(ro.rebellions) + "; won " + num(ro.won) + ", truce " + num(ro.truce) + ", lost " +
             num(ro.lost) + ", open at E " + num(ro.open));
    }

    // --- [figures] (P5-06 10.2) ---------------------------------------------

    void figures() {
        line("[figures]");
        std::array<std::int64_t, 10> by_role{};
        std::int64_t alive = 0;
        for (const db::FigureRow& f : t_.figures) {
            if (f.role >= 1 && f.role <= 9) {  // P5-08 10 item 7; P5-11 10 item 4: smiths; FA-03: founders
                ++by_role[static_cast<std::size_t>(f.role)];
            }
            alive += (f.status == 1 || f.status == 2) ? 1 : 0;
        }
        const auto n = static_cast<std::int64_t>(t_.figures.size());
        line("figures: " + num(n) + "; rulers " + num(by_role[1]) + ", claimants " + num(by_role[2]) + ", generals " +
             num(by_role[3]) + ", heroes " + num(by_role[4]) + ", casters " + num(by_role[5]) + ", champions " +
             num(by_role[6]) + ", prophets " + num(by_role[7]) + ", smiths " + num(by_role[8]) + ", founders " +
             num(by_role[9]) + "; alive at the end " +
             num(alive));
        const bool full = level_ == HistoryLevel::full;
        if (!full && static_cast<std::int64_t>(t_.civilizations.size()) > history::SUMMARY_LINES_CIVS) {
            return;  // as [monsters] (P5-02 23 item 4): the heading and count line only
        }
        std::vector<const db::FigureRow*> shown;
        for (const db::FigureRow& f : t_.figures) {
            const auto i = static_cast<std::size_t>(f.id - 1);  // ids 1, 2, ... (9.4 F1)
            if (full || (i < d_.figures.size() && d_.figures[i].renown > 0)) {
                shown.push_back(&f);
            }
        }
        if (!full) {
            shown = summary_figures();
        }
        for (const db::FigureRow* f : shown) {
            line("  " + block_line_report_text(v_, figure_line(v_, t_, d_, *f, full)));
        }
        if (const std::int64_t more = n - static_cast<std::int64_t>(shown.size()); more > 0) {
            line("  and " + num(more) + " more");
        }
        std::string books = "books: " + num(static_cast<std::int64_t>(t_.books.size()));
        if (full) {
            for (const db::BookRow& b : t_.books) {
                books += "; " + escape_history_text(b.title) + " by " + ref(6, b.author) + " at " + ref(9, b.site) +
                         ", " + num(b.year) + " e" + num(b.event);
            }
        }
        line(std::move(books));
    }

    // P5-04a 21.5 item 1: the reserved picks (ruler, hero, caster, general:
    // the largest renown of the role; rulers then by the longer reign,
    // casters by more books; then the smaller id), then the other figures of
    // renown >= 1 by (renown descending, id ascending) up to
    // SUMMARY_FIGURES_MAX; printed by (renown descending, id ascending).
    [[nodiscard]] std::vector<const db::FigureRow*> summary_figures() const {
        const auto renown = [this](const db::FigureRow* f) {
            const auto i = static_cast<std::size_t>(f->id - 1);
            return i < d_.figures.size() ? d_.figures[i].renown : 0;
        };
        const auto tie = [this](const db::FigureRow* f) -> std::int64_t {
            if (f->role == 1) {
                return (f->died ? *f->died : t_.end_year) - f->office_from;
            }
            const auto i = static_cast<std::size_t>(f->id - 1);
            return f->role == 5 && i < d_.figures.size() ? d_.figures[i].books : 0;
        };
        std::vector<const db::FigureRow*> chosen;
        // FA-03 13.1 item 5: and a pick for the founders of record (role 9).
        for (const std::int64_t role :
             {std::int64_t{1}, std::int64_t{4}, std::int64_t{5}, std::int64_t{3}, std::int64_t{9}}) {
            const db::FigureRow* best = nullptr;
            for (const db::FigureRow& f : t_.figures) {  // ascending id: the smaller id keeps a tie
                if (f.role != role) {
                    continue;
                }
                if (best == nullptr || renown(&f) > renown(best) ||
                    (renown(&f) == renown(best) && tie(&f) > tie(best))) {
                    best = &f;
                }
            }
            if (best != nullptr && chosen.size() < history::SUMMARY_FIGURES_MAX) {
                chosen.push_back(best);
            }
        }
        std::vector<const db::FigureRow*> rest;
        for (const db::FigureRow& f : t_.figures) {
            if (renown(&f) >= 1 && std::find(chosen.begin(), chosen.end(), &f) == chosen.end()) {
                rest.push_back(&f);
            }
        }
        const auto order = [&renown](const db::FigureRow* a, const db::FigureRow* b) {
            return renown(a) != renown(b) ? renown(a) > renown(b) : a->id < b->id;
        };
        std::stable_sort(rest.begin(), rest.end(), order);
        for (const db::FigureRow* f : rest) {
            if (chosen.size() >= history::SUMMARY_FIGURES_MAX) {
                break;
            }
            chosen.push_back(f);
        }
        std::stable_sort(chosen.begin(), chosen.end(), order);
        return chosen;
    }

    // --- [pantheon] and [cults] (P5-08 10 items 2, 3) ------------------------

    void pantheon() {
        line("[pantheon]");
        const std::vector<std::array<std::int64_t, 5>> acts = acts_by_god(v_);
        std::array<std::int64_t, 5> all{};
        for (const std::array<std::int64_t, 5>& a : acts) {
            for (std::size_t i = 0; i < all.size(); ++i) {
                all[i] += a[i];
            }
        }
        std::int64_t flares = 0;
        for (const auto& [key, value] : d_.stats) {
            flares = key == "divine_flares" ? value : flares;
        }
        const std::span<const db::GodRow> gods = v_.god_rows();
        line("gods: " + num(static_cast<std::int64_t>(gods.size())) + "; acts: " + num(total_of(all)) + " (bless " +
             num(all[0]) + ", curse " + num(all[1]) + ", champion " + num(all[2]) + ", monster " + num(all[3]) +
             ", mark " + num(all[4]) + "); flares: " + num(flares));
        const auto acts_of = [&acts](const db::GodRow& g) {
            return g.id >= 1 && static_cast<std::size_t>(g.id) < acts.size() ? acts[static_cast<std::size_t>(g.id)]
                                                                              : std::array<std::int64_t, 5>{};
        };
        std::vector<const db::GodRow*> shown;
        for (const db::GodRow& g : gods) {
            if (level_ == HistoryLevel::full || total_of(acts_of(g)) > 0 || cult_of_god(t_, g.id) != nullptr) {
                shown.push_back(&g);
            }
        }
        std::int64_t more = 0;
        if (level_ == HistoryLevel::summary) {
            std::stable_sort(shown.begin(), shown.end(), [&acts_of](const db::GodRow* a, const db::GodRow* b) {
                const std::int64_t na = total_of(acts_of(*a));
                const std::int64_t nb = total_of(acts_of(*b));
                return na != nb ? na > nb : a->id < b->id;
            });
            if (shown.size() > history::SUMMARY_GODS_MAX) {
                more = static_cast<std::int64_t>(shown.size() - history::SUMMARY_GODS_MAX);
                shown.resize(history::SUMMARY_GODS_MAX);
            }
        }
        for (const db::GodRow* g : shown) {
            line("  " + block_line_report_text(v_, god_line(t_, *g, acts_of(*g))));
        }
        if (more > 0) {
            line("  and " + num(more) + " more");
        }
    }

    // FA-03 13.1 item 2: [guilds], after [faiths].
    void guilds() {
        line("[guilds]");
        std::vector<const db::FactionRow*> guilds;
        for (const db::FactionRow& f : t_.factions) {
            if (f.kind == 2) {
                guilds.push_back(&f);
            }
        }
        if (guilds.empty()) {
            line("guilds: none");
            return;
        }
        const Id founded = kind_id_of(v_, "guild_founded"), opened = kind_id_of(v_, "chapter_opened");
        const Id driven = kind_id_of(v_, "guild_driven_out"), moved = kind_id_of(v_, "guild_house_moved");
        std::int64_t by_figure = 0, recorded = 0, renegade = 0, n_opened = 0, n_driven = 0, n_moved = 0;
        std::int64_t outcasts = 0;  // FA-03a 4.1: fits 3 to 7
        std::array<std::int64_t, 6> by_how{};
        for (const HistoryView::Event& e : v_.events()) {
            if (e.row.kind == founded) {
                const std::int64_t fit = value_of(e, "fit", 0);
                const bool rec = fit == 8;
                recorded += rec ? 1 : 0;
                by_figure += rec ? 0 : 1;
                outcasts += fit >= 3 && fit <= 7 ? 1 : 0;
                renegade += value_of(e, "renegade", 0) == 1 ? 1 : 0;
            } else if (e.row.kind == opened) {
                ++n_opened;
                const std::int64_t how = value_of(e, "how", 0);
                if (how >= 0 && how <= 5) {
                    ++by_how[static_cast<std::size_t>(how)];
                }
            } else if (e.row.kind == driven) {
                ++n_driven;
            } else if (e.row.kind == moved) {
                ++n_moved;
            }
        }
        std::int64_t at_end = 0;
        std::set<Id> realms;
        for (const db::RelationRow& r : t_.relations) {
            if (r.kind == "chapter" && !r.until && is_guild_faction(t_, r.a_id)) {  // FA-04: not an order's
                ++at_end;
                if (const Id o = settlement_owner(t_, r.b_id); o != 0) {
                    realms.insert(o);
                }
            }
        }
        // FA-03a 4.1: the outcasts among the figures, renegade guilds only when any, returns.
        line("guilds: " + num(static_cast<std::int64_t>(guilds.size())) + " (by a figure of the chronicle " +
             num(by_figure) + ", " + num(outcasts) + " of them exiles or outlaws; by a founder of record " +
             num(recorded) + (renegade > 0 ? "; renegade guilds " + num(renegade) : std::string()) +
             "); chapters at E " + num(at_end) + " in " + num(static_cast<std::int64_t>(realms.size())) +
             " realms; opened " + num(n_opened) + " (by link " + num(by_how[1]) + ", by word " + num(by_how[2]) +
             ", at the end " + num(by_how[4]) + ", returned " + num(by_how[5]) + "); driven out " + num(n_driven) +
             "; houses moved " + num(n_moved));
        for (const db::FactionRow* f : guilds) {
            line("  " + block_line_report_text(v_, guild_line(v_, t_, *f, level_)));
            if (level_ == HistoryLevel::full) {
                for (const BlockLine& l : guild_chapter_lines(v_, t_, f->id)) {
                    line(block_line_report_text(v_, l));
                }
            }
        }
    }

    // FA-04 14.1 item 2: [orders], directly after [guilds].
    void orders() {
        line("[orders]");
        std::vector<const db::FactionRow*> orders;
        for (const db::FactionRow& f : t_.factions) {
            if (f.kind == 3) {
                orders.push_back(&f);
            }
        }
        if (orders.empty()) {
            line("orders: none");
            return;
        }
        const Id founded = kind_id_of(v_, "order_founded"), lost = kind_id_of(v_, "order_seat_lost");
        const Id master = kind_id_of(v_, "order_master");
        std::array<std::int64_t, 3> by_fit{};
        std::array<std::int64_t, 4> at_end{};  // serving, in exile, keeping watch, disbanded
        std::int64_t record = 0, n_lost = 0, n_masters = 0;
        for (const HistoryView::Event& e : v_.events()) {
            if (e.row.kind == founded) {
                const std::int64_t fit = value_of(e, "fit", 0);
                if (fit >= 0 && fit <= 2) {
                    ++by_fit[static_cast<std::size_t>(fit)];
                }
                record += value_of(e, "record", 0) == 1 ? 1 : 0;
            } else if (e.row.kind == lost) {
                ++n_lost;
            } else if (e.row.kind == master) {
                ++n_masters;
            }
        }
        std::int64_t chapters = 0;
        for (const db::FactionRow* f : orders) {
            ++at_end[f->status == 1 ? 0 : (f->status == 4 ? 1 : (f->status == 5 ? 2 : 3))];
            chapters += static_cast<std::int64_t>(order_open_chapters(t_, f->id).size());
        }
        line("orders: " + num(static_cast<std::int64_t>(orders.size())) + " (by rulers " + num(by_fit[0]) +
             ", heroes " + num(by_fit[1]) + ", champions " + num(by_fit[2]) +
             (record > 0 ? "; at the close of the age " + num(record) : std::string()) + "); at E serving " +
             num(at_end[0]) + ", in exile " + num(at_end[1]) + ", keeping watch " + num(at_end[2]) + ", disbanded " +
             num(at_end[3]) + "; seats lost " + num(n_lost) + "; masters " + num(n_masters) + "; chapters at E " +
             num(chapters));
        for (const db::FactionRow* f : orders) {
            line("  " + block_line_report_text(v_, order_line(v_, t_, *f)));
            if (level_ == HistoryLevel::full) {
                for (const BlockLine& l : order_seat_lines(v_, t_, f->id)) {
                    line(block_line_report_text(v_, l));
                }
            }
        }
    }

    // --- [roads] (P6-02 14.1 item 2) ---------------------------------------

    // The population of settlement u at year y: its latest census row at or before y (0 none).
    [[nodiscard]] std::int64_t population_at(Id u, std::int64_t y) const {
        const auto lo = std::lower_bound(t_.census.begin(), t_.census.end(), u,
                                         [](const db::SettlementCensusRow& r, Id x) { return r.settlement < x; });
        std::int64_t p = 0;
        for (auto it = lo; it != t_.census.end() && it->settlement == u && it->year <= y; ++it) {
            p = it->population;
        }
        return p;
    }

    [[nodiscard]] BlockLine road_end(Id town, Id realm) const {
        return BlockLine{named(v_, 4, town), lit(" ("), Segment{SegmentKind::entity, std::string(), 3, realm}, lit(")")};
    }

    // One route line (a road or a sea route) of relation row r.
    [[nodiscard]] BlockLine route_line(const db::RelationRow& r) const {
        static constexpr std::array<std::string_view, 4> MOTIVE = {"trade", "opening", "realm", "pass"};
        static constexpr std::array<std::string_view, 4> REASON = {"ruined", "lost", "ended", "idle"};
        const HistoryView::Event& e = event(r.since_event);
        const bool road = r.kind == "road";
        const Id builder = role_of(e, "builder");
        const Id partner = role_of(e, "partner");
        const Id from = role_of(e, "from"), to = role_of(e, "to");
        BlockLine l{lit("  "), event_ref(e.row.id), lit(" " + num(e.row.year) + (road ? " road " : " sea route "))};
        for (Segment& g : road_end(from, builder)) {
            l.push_back(std::move(g));
        }
        l.push_back(lit(" - "));
        for (Segment& g : road_end(to, partner != 0 ? partner : builder)) {
            l.push_back(std::move(g));
        }
        if (road) {
            const std::int64_t m = value_of(e, "motive", 0);
            std::string tail = ": " + std::string(m >= 1 && m <= 4 ? MOTIVE[static_cast<std::size_t>(m - 1)] : "?") + ", " +
                               num(value_of(e, "borders", 0)) + " borders";
            const std::int64_t p = value_of(e, "passes", 0), k = value_of(e, "cuts", 0), g = value_of(e, "bridges", 0);
            tail += p > 0 ? ", " + num(p) + " passes" : std::string();
            tail += k > 0 ? ", " + num(k) + " cuts" : std::string();
            tail += g > 0 ? ", " + num(g) + " bridges" : std::string();
            l.push_back(lit(tail + "; "));
        } else {
            l.push_back(lit(" by "));
            l.push_back(Segment{SegmentKind::entity, std::string(), 9, r.a_id});
            l.push_back(lit(" - "));
            l.push_back(Segment{SegmentKind::entity, std::string(), 9, r.b_id});
            l.push_back(lit("; "));
        }
        std::int64_t until = t_.end_year;
        if (r.until) {
            const HistoryView::Event& x = event(r.until_event);
            const std::int64_t why = value_of(x, "reason", -1);
            l.push_back(lit("abandoned " + num(*r.until) + " "));
            l.push_back(event_ref(r.until_event));
            l.push_back(lit(" (" + std::string(why >= 0 && why <= 3 ? REASON[static_cast<std::size_t>(why)] : "?") + ")"));
            until = *r.until;
        } else {
            l.push_back(lit("open"));
        }
        if (road ? value_of(e, "motive", 0) <= 2 : true) {  // routes only
            l.push_back(lit("; ends grew " + num(population_at(from, r.since)) + "/" + num(population_at(to, r.since)) +
                            " to " + num(population_at(from, until)) + "/" + num(population_at(to, until))));
        }
        return l;
    }

    [[nodiscard]] BlockLine harbour_line(const db::SiteRow& x, std::span<const HistoryView::Event* const> voyages,
                                         std::span<const HistoryView::Event* const> landfalls) const {
        BlockLine l{lit("  "), named(v_, 9, x.id), lit(": harbour of "), named(v_, 3, x.founder_civ), lit(" at "),
                    named(v_, 4, x.settlement),
                    lit(", " + num(x.origin_year) + "-" + (x.ended_year ? num(*x.ended_year) : std::string("E")) + " (" +
                        (x.ending == 0 ? "open" : x.ending == 4 ? "lost" : "fell") + ")")};
        bool first = true;
        for (const HistoryView::Event* e : voyages) {
            if (role_of(*e, "site") != x.id) {
                continue;
            }
            l.push_back(lit((first ? std::string("; voyages L") : std::string(", L")) + num(value_of(*e, "landmass", 0)) +
                            " " + num(e->row.year) + " "));
            l.push_back(event_ref(e->row.id));
            first = false;
        }
        first = true;
        for (const HistoryView::Event* e : landfalls) {
            if (role_of(*e, "site") != x.id) {
                continue;
            }
            l.push_back(lit(first ? "; landfalls " : ", "));
            l.push_back(named(v_, 4, role_of(*e, "settlement")));
            l.push_back(lit(" " + num(e->row.year)));
            first = false;
        }
        return l;
    }

    void roads() {
        line("[roads]");
        const Id built = kind_id_of(v_, "road_built"), improved = kind_id_of(v_, "pass_improved");
        const Id abandoned = kind_id_of(v_, "road_abandoned"), harbour = kind_id_of(v_, "harbour_built");
        const Id voyage = kind_id_of(v_, "voyage"), landfall = kind_id_of(v_, "landfall");
        const Id sea = kind_id_of(v_, "sea_route_opened");
        std::array<std::int64_t, 4> by_motive{};
        std::int64_t n_roads = 0, n_abandoned = 0, n_passes = 0, cuts = 0, bridges = 0;
        std::int64_t n_harbours = 0, n_voyages = 0, n_landfalls = 0, n_sea = 0;
        std::vector<const HistoryView::Event*> voyages, landfalls;
        for (const HistoryView::Event& e : v_.events()) {
            const Id k = e.row.kind;
            if (k == built) {
                ++n_roads;
                const std::int64_t m = value_of(e, "motive", 0);
                if (m >= 1 && m <= 4) {
                    ++by_motive[static_cast<std::size_t>(m - 1)];
                }
                cuts += value_of(e, "cuts", 0);
                bridges += value_of(e, "bridges", 0);
            } else if (k == improved) {
                ++n_passes;
            } else if (k == abandoned) {
                n_abandoned += value_of(e, "way", 0) == 1 ? 1 : 0;
            } else if (k == harbour) {
                ++n_harbours;
            } else if (k == voyage) {
                ++n_voyages;
                voyages.push_back(&e);
            } else if (k == landfall) {
                ++n_landfalls;
                landfalls.push_back(&e);
            } else if (k == sea) {
                ++n_sea;
            }
        }
        std::vector<const db::RelationRow*> routes;  // by opening event
        std::int64_t roads_open = 0, sea_open = 0;
        for (const db::RelationRow& r : t_.relations) {
            if (r.kind == "road" || r.kind == "sea_route") {
                routes.push_back(&r);
                roads_open += r.kind == "road" && !r.until ? 1 : 0;
                sea_open += r.kind == "sea_route" && !r.until ? 1 : 0;
            }
        }
        std::stable_sort(routes.begin(), routes.end(),
                         [](const db::RelationRow* a, const db::RelationRow* b) { return a->since_event < b->since_event; });
        std::int64_t harbours_open = 0;
        for (const db::SiteRow& x : t_.sites) {
            harbours_open += x.kind == 10 && !x.ended_year ? 1 : 0;
        }
        if (n_roads == 0) {
            line("roads: none");
        } else {
            line("roads: " + num(n_roads) + " (trade " + num(by_motive[0]) + ", opening " + num(by_motive[1]) +
                 ", realm " + num(by_motive[2]) + ", pass " + num(by_motive[3]) + "); open at E " + num(roads_open) +
                 "; abandoned " + num(n_abandoned) + "; passes improved " + num(n_passes) + "; cuts " + num(cuts) +
                 "; bridges " + num(bridges));
        }
        if (n_harbours == 0) {
            line("sea: none");
        } else {
            line("sea: harbours " + num(n_harbours) + " (open at E " + num(harbours_open) + "); voyages " +
                 num(n_voyages) + "; landfalls " + num(n_landfalls) + "; sea routes " + num(n_sea) + " (open at E " +
                 num(sea_open) + ")");
        }
        const bool full = level_ == HistoryLevel::full;
        std::int64_t shown = 0;
        for (const db::RelationRow* r : routes) {
            const HistoryView::Event& e = event(r->since_event);
            const bool route = r->kind == "sea_route" || value_of(e, "motive", 0) <= 2;
            if (!full && (!route || shown >= history::SUMMARY_ROADS_MAX)) {
                continue;
            }
            ++shown;
            line(block_line_report_text(v_, route_line(*r)));
        }
        for (const db::SiteRow& x : t_.sites) {
            if (x.kind != 10) {
                continue;
            }
            const bool landed = std::any_of(landfalls.begin(), landfalls.end(),
                                            [&](const HistoryView::Event* e) { return role_of(*e, "site") == x.id; });
            if (full || landed) {
                line(block_line_report_text(v_, harbour_line(x, voyages, landfalls)));
            }
        }
    }

    // FA-02 13.1 item 2: [faiths], in the place of [cults].
    void faiths() {
        line("[faiths]");
        // FA-03 3.2: the followings are the factions of kind 1.
        std::vector<const db::FactionRow*> cults;
        for (const db::FactionRow& f : t_.factions) {
            if (f.kind == 1) {
                cults.push_back(&f);
            }
        }
        if (cults.empty()) {
            line("faiths: none");
            return;
        }
        std::array<std::int64_t, 4> by_word{};
        for (const db::FactionRow* f : cults) {
            ++by_word[static_cast<std::size_t>(following_rank(t_, *f))];
        }
        std::set<Id> faith_realms;
        std::int64_t hidden_rows = 0;
        for (const db::RelationRow& r : t_.relations) {
            if (r.until) {
                continue;
            }
            if (r.kind == "faith_of" && r.b_type == 3) {
                faith_realms.insert(r.b_id);
            } else if (r.kind == "hidden_in") {
                ++hidden_rows;
            }
        }
        const Id changed = kind_id_of(v_, "faith_changed"), uncovered = kind_id_of(v_, "cult_uncovered");
        std::int64_t n_changed = 0, n_uncovered = 0;
        for (const HistoryView::Event& e : v_.events()) {
            n_changed += e.row.kind == changed ? 1 : 0;
            n_uncovered += e.row.kind == uncovered ? 1 : 0;
        }
        line("faiths: " + num(static_cast<std::int64_t>(cults.size())) + " (religions " + num(by_word[0]) +
             ", cults " + num(by_word[1]) + ", hidden " + num(by_word[2]) + ", ended " + num(by_word[3]) +
             "); realms with a faith at E " + num(static_cast<std::int64_t>(faith_realms.size())) + "; hidden in " +
             num(hidden_rows) + " settlements at E; faiths changed " + num(n_changed) + "; uncovered " +
             num(n_uncovered));
        std::vector<const db::FactionRow*> shown = cults;
        std::int64_t more = 0;
        if (level_ == HistoryLevel::summary) {
            std::stable_sort(shown.begin(), shown.end(), [this](const db::FactionRow* a, const db::FactionRow* b) {
                const std::int64_t ra = following_rank(t_, *a);
                const std::int64_t rb = following_rank(t_, *b);
                return ra != rb ? ra < rb : a->id < b->id;
            });
            if (shown.size() > history::SUMMARY_FAITHS_MAX) {
                more = static_cast<std::int64_t>(shown.size() - history::SUMMARY_FAITHS_MAX);
                shown.resize(history::SUMMARY_FAITHS_MAX);
            }
        }
        for (const db::FactionRow* f : shown) {
            line("  " + block_line_report_text(v_, cult_line(v_, t_, *f, level_)));
        }
        if (more > 0) {
            line("  and " + num(more) + " more");
        }
    }

    // --- [artifacts] (P5-11 10 item 2) --------------------------------------

    void artifacts() {
        line("[artifacts]");
        std::array<std::int64_t, 7> by_state{};
        std::array<std::int64_t, 5> by_maker{};
        std::int64_t deep = 0, evil = 0;
        for (const db::ArtifactRow& a : t_.artifacts) {
            if (a.status >= 1 && a.status <= 6) {
                ++by_state[static_cast<std::size_t>(a.status)];
            }
            if (a.maker_kind >= 1 && a.maker_kind <= 4) {
                ++by_maker[static_cast<std::size_t>(a.maker_kind)];
            }
            deep += a.deep == 1 ? 1 : 0;
            evil += evil_artifact(t_, a) ? 1 : 0;
        }
        std::int64_t changed = 0;
        for (const auto& [key, value] : d_.stats) {
            changed = key == "artifacts_changed_hands" ? value : changed;
        }
        std::int64_t rulers_turned = 0;
        std::int64_t bearers_turned = 0;
        const auto cast_count = static_cast<std::int64_t>(cast_outs(v_).size());
        std::int64_t dark_deeds = 0;
        for (const Corruption& x : corruptions(v_)) {  // r3 10 item 9
            rulers_turned += x.figure == 0 ? 1 : 0;
            bearers_turned += x.figure != 0 ? 1 : 0;
            dark_deeds += x.figure == 0 && x.deed != 0 ? 1 : 0;  // P5-11b 10.4
        }
        line("artifacts: " + num(static_cast<std::int64_t>(t_.artifacts.size())) + " (kept " + num(by_state[1]) +
             ", borne " + num(by_state[2]) + ", hoarded " + num(by_state[3]) + ", lost " + num(by_state[4]) +
             ", buried " + num(by_state[5]) + ", enshrined " + num(by_state[6]) + "); made by smiths " +
             num(by_maker[1] + by_maker[2]) + " (for other realms " + num(by_maker[2]) + "), casters " +
             num(by_maker[3]) + ", gods " + num(by_maker[4]) + "; of deep iron " + num(deep) + "; changed hands " +
             num(changed) + "; evil " + num(evil) + ", rulers corrupted " + num(rulers_turned) +
             ", bearers corrupted " + num(bearers_turned) + ", cast out " + num(cast_count) + ", dark deeds " +
             num(dark_deeds));
        std::vector<const db::ArtifactRow*> shown;
        for (const db::ArtifactRow& a : t_.artifacts) {
            shown.push_back(&a);
        }
        const bool full = level_ == HistoryLevel::full;
        std::int64_t more = 0;
        if (!full) {
            // P5-11b 10.4 (amends P5-11a 8.4): key (evil 0, else 1; S; its
            // events 117 to 119 descending; holdings descending; id), S being
            // hoarded 0, lost but not cast out 1, buried 2, cast out 3,
            // enshrined 4, borne 5, kept 6; two lines kept for S <= 2.
            std::vector<std::int64_t> turns(t_.artifacts.size() + 1, 0);
            for (const Corruption& x : corruptions(v_)) {
                if (x.artifact >= 1 && static_cast<std::size_t>(x.artifact) < turns.size()) {
                    turns[static_cast<std::size_t>(x.artifact)] += 1;
                }
            }
            for (const CastOut& x : cast_outs(v_)) {
                if (x.artifact >= 1 && static_cast<std::size_t>(x.artifact) < turns.size()) {
                    turns[static_cast<std::size_t>(x.artifact)] += 1;
                }
            }
            // The artifacts whose open holding a casting-out opened.
            std::vector<std::uint8_t> cast_now(t_.artifacts.size() + 1, 0);
            for (const CastOut& x : cast_outs(v_)) {
                const std::span<const db::ArtifactHoldingRow> hs = holdings_of(t_, x.artifact);
                if (x.artifact >= 1 && static_cast<std::size_t>(x.artifact) < cast_now.size() && !hs.empty() &&
                    hs.back().event == x.event) {
                    cast_now[static_cast<std::size_t>(x.artifact)] = 1;
                }
            }
            // S by status 1 kept, 2 borne, 3 hoarded, 4 lost, 5 buried, 6 enshrined.
            static constexpr std::array<std::int64_t, 7> S_OF_STATE = {7, 6, 5, 0, 1, 2, 4};
            const auto s_of = [&cast_now](const db::ArtifactRow& a) -> std::int64_t {
                if (a.status == 4 && cast_now[static_cast<std::size_t>(a.id)] != 0) {
                    return 3;
                }
                return a.status >= 1 && a.status <= 6 ? S_OF_STATE[static_cast<std::size_t>(a.status)] : 7;
            };
            const auto before = [&](const db::ArtifactRow* a, const db::ArtifactRow* b) {
                const int ea = evil_artifact(t_, *a) ? 0 : 1;
                const int eb = evil_artifact(t_, *b) ? 0 : 1;
                if (ea != eb) {
                    return ea < eb;
                }
                const std::int64_t sa = s_of(*a);
                const std::int64_t sb = s_of(*b);
                if (sa != sb) {
                    return sa < sb;
                }
                const std::int64_t ta = turns[static_cast<std::size_t>(a->id)];
                const std::int64_t tb = turns[static_cast<std::size_t>(b->id)];
                if (ta != tb) {
                    return ta > tb;
                }
                const std::size_t na = holdings_of(t_, a->id).size();
                const std::size_t nb = holdings_of(t_, b->id).size();
                return na != nb ? na > nb : a->id < b->id;
            };
            std::stable_sort(shown.begin(), shown.end(), before);
            if (shown.size() > history::SUMMARY_ARTIFACTS_MAX) {
                const std::vector<const db::ArtifactRow*> all = shown;  // L
                more = static_cast<std::int64_t>(shown.size() - history::SUMMARY_ARTIFACTS_MAX);
                shown.resize(history::SUMMARY_ARTIFACTS_MAX);
                std::size_t reserved = 0;
                for (const db::ArtifactRow* a : shown) {
                    reserved += s_of(*a) <= 2 ? 1U : 0U;
                }
                // Replace, from the end of shown, kept-like lines (S >= 3) by the
                // first relics of L not shown with S <= 2, up to two in all.
                std::size_t next = history::SUMMARY_ARTIFACTS_MAX;
                std::size_t back = shown.size();
                while (reserved < 2U) {
                    while (next < all.size() && s_of(*all[next]) > 2) {
                        ++next;
                    }
                    while (back > 0 && s_of(*shown[back - 1]) <= 2) {
                        --back;
                    }
                    if (next >= all.size() || back == 0) {
                        break;
                    }
                    shown[back - 1] = all[next];
                    --back;
                    ++next;
                    ++reserved;
                }
                std::stable_sort(shown.begin(), shown.end(), before);  // in L order
            }
        }
        for (const db::ArtifactRow* a : shown) {
            line("  " + block_line_report_text(v_, artifact_line(v_, t_, *a)));
            if (full) {
                line("    " + block_line_report_text(v_, held_line(v_, t_, a->id)));
                if (const BlockLine c = corrupted_line(v_, a->id); !c.empty()) {
                    line("    " + block_line_report_text(v_, c));
                }
            }
        }
        if (more > 0) {
            line("  and " + num(more) + " more");
        }
    }

    void stats() {
        line("[stats]");
        for (const auto& [key, value] : d_.stats) {
            if (level_ == HistoryLevel::summary &&
                std::find(history::SUMMARY_STATS.begin(), history::SUMMARY_STATS.end(), key) ==
                    history::SUMMARY_STATS.end()) {
                continue;
            }
            line(escape_history_text(key) + " = " + (value == history::STAT_NONE ? std::string("-") : num(value)));
        }
        // FA-01 16.1: the one text statistic, last (full only).
        if (level_ == HistoryLevel::full && !d_.blights_by_strength.empty()) {
            line("blights_by_strength = " + d_.blights_by_strength);
        }
        // FA-01a 4.5: appended after blights_by_strength, in this order (full only).
        if (level_ == HistoryLevel::full) {
            line("rebellion_motives = " + d_.rebellion_motives);
            line("refusal_motives = " + d_.refusal_motives);
            line("vassal_summary_pinned = " + num(d_.vassal_summary_pinned));
            // FA-02 13.1 item 8: appended after vassal_summary_pinned.
            for (const auto& [key, value] : d_.faith_stats) {
                line(escape_history_text(key) + " = " + num(value));
            }
            // FA-03 13.1 item 7: appended after refuges_at_end.
            for (const auto& [key, value] : d_.guild_stats) {
                line(escape_history_text(key) + " = " + escape_history_text(value));
            }
            // FA-04 14.1 item 7: appended after the guild statistics.
            for (const auto& [key, value] : d_.order_stats) {
                line(escape_history_text(key) + " = " + escape_history_text(value));
            }
            // P6-02 14.1 item 6: appended after FA-05's.
            for (const auto& [key, value] : d_.road_stats) {
                line(escape_history_text(key) + " = " + escape_history_text(value));
            }
            // P6-09a 12: appended at the end.
            for (const auto& [key, value] : d_.myth_stats) {
                line(escape_history_text(key) + " = " + escape_history_text(value));
            }
        }
    }

    const HistoryView& v_;
    const history::HistoryTables& t_;
    const history::HistoryDigest& d_;
    HistoryLevel level_;
    bool with_chronicle_ = true;  // false: only counting the lines outside it (history_report_digest)
    OrderMasters masters_;        // P6-01 7 item 1: built once per report
    std::string out_;
    std::int64_t lines_ = 0;
    std::int64_t chronicle_lines_ = 0;
    std::vector<std::int64_t> phase_events_;  // index phase id
    std::vector<std::int64_t> phase_shown_;
};

}  // namespace

std::optional<HistoryLevel> parse_history_level(std::string_view text) {
    if (text == "summary") {
        return HistoryLevel::summary;
    }
    if (text == "full") {
        return HistoryLevel::full;
    }
    return std::nullopt;
}

std::string escape_history_text(std::string_view text) {
    static constexpr char HEX[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(text.size());
    for (const char ch : text) {
        const auto b = static_cast<unsigned char>(ch);
        if (b == 0x5CU) {
            out += "\\\\";
        } else if (b < 0x20U || b >= 0x7FU) {
            out += "\\x";
            out += HEX[b >> 4U];
            out += HEX[b & 0x0FU];
        } else {
            out += ch;
        }
    }
    return out;
}

std::string history_entity_tag(std::int64_t type, std::int64_t id) {
    return std::string(word(PREFIX, type, 1)) + num(id);
}

std::vector<BlockLine> civilization_block(const HistoryView& view, const history::HistoryTables& tables,
                                          const history::HistoryDigest& digest, std::int64_t civ,
                                          HistoryLevel level) {
    if (level != HistoryLevel::summary && level != HistoryLevel::full) {
        throw FatalError("civilization_block: bad level");
    }
    const auto it = std::lower_bound(tables.civilizations.begin(), tables.civilizations.end(), civ,
                                     [](const db::CivilizationRow& c, std::int64_t x) { return c.id < x; });
    if (it == tables.civilizations.end() || it->id != civ ||
        digest.civilizations.size() != tables.civilizations.size()) {
        throw FatalError("civilization_block: no civilization " + num(civ));
    }
    const auto k = static_cast<std::size_t>(it - tables.civilizations.begin());
    return BlockBuilder(view, tables, level).build(*it, digest.civilizations[k]);
}

std::vector<BlockLine> figure_block(const HistoryView& view, const history::HistoryTables& tables,
                                    const history::HistoryDigest& digest, std::int64_t figure, HistoryLevel level) {
    if (level != HistoryLevel::summary && level != HistoryLevel::full) {
        throw FatalError("figure_block: bad level");
    }
    const db::FigureRow* f = find_figure(tables, figure);
    if (f == nullptr || f->id != figure) {
        throw FatalError("figure_block: no figure " + num(figure));
    }
    std::vector<BlockLine> out;
    out.push_back(figure_line(view, tables, digest, *f));
    if (f->role == 1) {
        if (const db::CivilizationRow* c = find_civilization(tables, f->civ)) {
            for (BlockLine& l : rulers_lines(view, tables, *c, level)) {
                out.push_back(std::move(l));
            }
        }
    }
    return out;
}

std::vector<BlockLine> god_block(const HistoryView& view, const history::HistoryTables& tables, std::int64_t god) {
    for (const db::GodRow& g : view.god_rows()) {
        if (g.id == god) {
            const std::vector<std::array<std::int64_t, 5>> acts = acts_by_god(view);
            return {god_line(tables, g, acts[static_cast<std::size_t>(g.id)])};
        }
    }
    throw FatalError("god_block: no god " + num(god));
}

std::vector<BlockLine> faction_block(const HistoryView& view, const history::HistoryTables& tables,
                                     std::int64_t faction) {
    for (const db::FactionRow& f : tables.factions) {
        if (f.id == faction && f.kind == 3) {  // FA-04 14.3: an order's [orders] line with its seat lines
            std::vector<BlockLine> out{order_line(view, tables, f)};
            for (BlockLine& l : order_seat_lines(view, tables, f.id)) {
                out.push_back(std::move(l));
            }
            return out;
        }
        if (f.id == faction) {
            return cult_block(view, tables, faction);
        }
    }
    throw FatalError("faction_block: no faction " + num(faction));
}

std::vector<BlockLine> cult_block(const HistoryView& view, const history::HistoryTables& tables, std::int64_t faction) {
    for (const db::FactionRow& f : tables.factions) {
        if (f.id == faction && f.kind == 3) {  // FA-04 14.3: cult_block serves orders too
            return faction_block(view, tables, faction);
        }
        if (f.id == faction && f.kind == 2) {  // FA-03 13.3: a guild's [guilds] line at full, with its chapters
            std::vector<BlockLine> out{guild_line(view, tables, f, HistoryLevel::full)};
            for (BlockLine& l : guild_chapter_lines(view, tables, f.id)) {
                out.push_back(std::move(l));
            }
            return out;
        }
        if (f.id == faction) {
            return {cult_line(view, tables, f, HistoryLevel::full)};
        }
    }
    throw FatalError("cult_block: no cult " + num(faction));
}

std::vector<BlockLine> artifact_block(const HistoryView& view, const history::HistoryTables& tables,
                                      std::int64_t artifact) {
    const db::ArtifactRow* a = find_artifact(tables, artifact);
    if (a == nullptr || a->id != artifact) {
        throw FatalError("artifact_block: no artifact " + num(artifact));
    }
    BlockLine held{lit("  ")};
    for (Segment& g : held_line(view, tables, artifact)) {
        held.push_back(std::move(g));
    }
    return {artifact_line(view, tables, *a), std::move(held)};
}

// P6-09a 15: the monster of a lair its monster moved from, or nullptr.
namespace {
const db::MonsterRow* former_lair_monster(const history::HistoryTables& tables, const db::SiteRow& s) {
    if (s.kind != 1 || s.ending != 10 || !s.ended_year.has_value() || s.monster < 1 ||
        static_cast<std::uint64_t>(s.monster) > tables.monsters.size()) {
        return nullptr;
    }
    const db::MonsterRow& m = tables.monsters[static_cast<std::size_t>(s.monster - 1)];
    return m.id == s.monster ? &m : nullptr;
}
const db::SiteRow* site_row_of(const history::HistoryTables& tables, std::int64_t site) {
    const auto it = std::lower_bound(tables.sites.begin(), tables.sites.end(), site,
                                     [](const db::SiteRow& r, std::int64_t x) { return r.id < x; });
    return it != tables.sites.end() && it->id == site ? &*it : nullptr;
}
}  // namespace

std::string former_lair_text(const history::HistoryTables& tables, std::int64_t site) {
    const db::SiteRow* s = site_row_of(tables, site);
    const db::MonsterRow* m = s != nullptr ? former_lair_monster(tables, *s) : nullptr;
    if (m == nullptr) {
        return {};
    }
    return s->name + " (former lair of " + m->name + "), left in " + num(*s->ended_year);
}

std::vector<BlockLine> monster_block(const HistoryView& view, const history::HistoryTables& tables,
                                     std::int64_t monster) {
    if (monster < 1 || static_cast<std::uint64_t>(monster) > tables.monsters.size() ||
        tables.monsters[static_cast<std::size_t>(monster - 1)].id != monster) {
        throw FatalError("monster_block: no monster " + num(monster));
    }
    const db::MonsterRow& m = tables.monsters[static_cast<std::size_t>(monster - 1)];
    const db::MonsterKindRow* kind = nullptr;
    for (const db::MonsterKindRow& k : tables.monster_kinds) {
        if (k.id == m.kind) {
            kind = &k;
        }
    }
    // The times it was maimed: its monster_driven_off events with maimed 1.
    std::int64_t maimed = 0;
    if (const history::KindDef* driven = view.catalogue().find("monster_driven_off")) {
        for (const HistoryView::Event& e : view.events()) {
            if (e.row.kind == driven->id && event_role(view, e, "monster") == monster &&
                event_value(view, e, "maimed", 0) == 1) {
                ++maimed;
            }
        }
    }
    std::string_view state = "died";
    switch (m.status) {
        case 1: state = "awake"; break;
        case 2: state = "asleep"; break;
        case 3: state = "slain"; break;
        default: break;
    }
    std::vector<BlockLine> out;
    BlockLine head{lit("m" + num(m.id) + " "), txt(m.name), lit(": "), txt(kind != nullptr ? kind->name : std::string("?")),
                   lit(", "), txt(kind != nullptr ? kind->noun : std::string("a monster")),
                   lit("; " + std::string(state) + ", " + num(m.born) + "-" + (m.died ? num(*m.died) : std::string("E")))};
    if (maimed > 0) {
        head.push_back(lit("; maimed " + num(maimed)));
    }
    out.push_back(std::move(head));
    std::int64_t lairs = 0;
    for (const db::SiteRow& s : tables.sites) {
        lairs += (s.kind == 1 && s.monster == monster) ? 1 : 0;
    }
    out.push_back(BlockLine{lit("lairs: " + num(lairs))});
    for (const db::SiteRow& s : tables.sites) {  // ascending id: the order it took them
        if (s.kind != 1 || s.monster != monster) {
            continue;
        }
        BlockLine l{lit("  " + num(s.origin_year) + "-" + (s.ended_year ? num(*s.ended_year) : std::string("E")) + ": "),
                    Segment{SegmentKind::entity, s.name, 9, s.id}};
        if (former_lair_monster(tables, s) != nullptr) {
            l.push_back(lit(" (former lair of "));
            l.push_back(txt(m.name));
            l.push_back(lit("), left in " + num(*s.ended_year)));
        }
        out.push_back(std::move(l));
    }
    return out;
}

std::string block_line_report_text(const HistoryView& view, const BlockLine& line) {
    std::string out;
    for (const Segment& g : line) {
        switch (g.kind) {
            case SegmentKind::literal: out += g.text; break;
            case SegmentKind::text: out += escape_history_text(g.text); break;
            case SegmentKind::entity:
                if (g.text.empty()) {
                    out += history_entity_tag(g.type, g.id);
                } else {
                    out += escape_history_text(g.text) + " (" + history_entity_tag(g.type, g.id) + ")";
                }
                break;
            case SegmentKind::event: out += "e" + num(g.id); break;
            case SegmentKind::sentence: out += escape_history_text(history::render_event(view, g.id)); break;
            case SegmentKind::tagged: out += history_entity_tag(g.type, g.id) + " " + escape_history_text(g.text); break;
        }
    }
    return out;
}

history::LinkedText block_line_display(const HistoryView& view, const BlockLine& line) {
    history::LinkedText out;
    const auto link = [&out](std::size_t start, std::int64_t type, std::int64_t id, bool tagged) {
        out.links.push_back(history::TextLink{static_cast<std::uint32_t>(start),
                                              static_cast<std::uint32_t>(out.text.size() - start), type, id, tagged});
    };
    for (const Segment& g : line) {
        const std::size_t start = out.text.size();
        switch (g.kind) {
            case SegmentKind::literal:
            case SegmentKind::text: out.text += g.text; break;
            case SegmentKind::entity:
                // No name: the tag, untagged, as the report prints it alone.
                out.text += g.text.empty() ? history_entity_tag(g.type, g.id) : g.text;
                link(start, g.type, g.id, !g.text.empty());
                break;
            case SegmentKind::event:
                out.text += "e" + num(g.id);
                link(start, 0, g.id, false);
                break;
            case SegmentKind::tagged:  // P5-07 12 item 4: untagged, B4 adds nothing
                out.text += history_entity_tag(g.type, g.id) + " " + g.text;
                link(start, g.type, g.id, false);
                break;
            case SegmentKind::sentence: {
                history::LinkedText s = history::render_event_linked(view, g.id);
                out.text += s.text;
                for (history::TextLink l : s.links) {
                    l.start += static_cast<std::uint32_t>(start);
                    out.links.push_back(l);
                }
                break;
            }
        }
    }
    return out;
}

history::HistoryDigest history_report_digest(const HistoryView& view, const history::HistoryTables& tables) {
    history::HistoryDigest digest = history::digest_history(view, tables);
    // P5-02 12.9: O is counted on the summary rendered with the set of
    // SUMMARY_BUDGET (no line outside [chronicle] depends on the set, so the
    // chronicle itself is not rendered); the set is chosen again with B when
    // B differs.
    Report summary(view, tables, digest, HistoryLevel::summary, false);
    static_cast<void>(summary.build());
    const std::int64_t budget = history::summary_budget(
        static_cast<std::int64_t>(tables.civilizations.size()), summary.outside_lines(),
        static_cast<std::int64_t>(tables.ages.size()), static_cast<std::int64_t>(tables.phases.size()));
    if (budget != digest.summary_budget) {
        history::choose_summary_set(digest, budget);
    }
    return digest;
}

db::Result<std::string> build_history_report(const db::WorldReader& world, HistoryLevel level) {
    try {
        db::Result<history::HistoryTables> tables = history::read_history_tables(world);
        if (!tables.ok()) {
            return tables.error();
        }
        db::Result<HistoryView> view = HistoryView::load(world);
        if (!view.ok()) {
            return view.error();
        }
        if (const std::optional<std::string> why = history::history_reads_disagree(view.value(), tables.value())) {
            return db::Error{db::ErrorCode::corrupt_layer, *why};
        }
        const history::HistoryDigest digest = history_report_digest(view.value(), tables.value());
        return Report(view.value(), tables.value(), digest, level).build();
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while building the history report"};
    }
}

}  // namespace worldgen::inspect
