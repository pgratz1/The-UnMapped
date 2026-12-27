// Stage P6-09b matter, 10.4: the title of a matter, built from the kind's
// forms and stored names with no draw. The form index is a function of
// stored ids; the only case rule is the history renderer's: a substituted
// name that starts with "The " after the title's first byte is written
// "the " (render_event's rule, P3-04 8.5 r10; its helper append_name is
// private to history/digest.cpp, so the rule is restated here).

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "derive/matter_internal.hpp"

namespace worldgen::derive::matter_detail {

namespace {

struct Names {
    std::string subject, heart, realm, realm2, people, god;
};

void append_name(std::string& out, const std::string& name) {
    constexpr std::string_view THE = "The ";
    if (!out.empty() && name.size() >= THE.size() && name.compare(0, THE.size(), THE) == 0) {
        out += "the ";
        out.append(name, THE.size(), std::string::npos);
    } else {
        out += name;
    }
}

const std::string* name_of(const Names& n, std::string_view placeholder) {
    if (placeholder == "subject") return &n.subject;
    if (placeholder == "heart") return &n.heart;
    if (placeholder == "realm") return &n.realm;
    if (placeholder == "realm2") return &n.realm2;
    if (placeholder == "people") return &n.people;
    if (placeholder == "god") return &n.god;
    return nullptr;
}

// The form with its placeholders filled; false when one of them is empty.
bool fill(std::string_view form, const Names& n, std::string& out) {
    out.clear();
    for (std::size_t i = 0; i < form.size(); ++i) {
        if (form[i] != '{') {
            out += form[i];
            continue;
        }
        const std::size_t close = form.find('}', i + 1);
        if (close == std::string_view::npos) {
            return false;
        }
        const std::string* name = name_of(n, form.substr(i + 1, close - i - 1));
        if (name == nullptr || name->empty()) {
            return false;
        }
        append_name(out, *name);
        i = close;
    }
    return true;
}

std::string heart_name(const MatterFacts& mf, const Loc& heart) {
    const HookFacts& f = mf.f;
    if (heart.form == MATTER_FORM_SITE) {
        const db::SiteRow* s = by_id(f.in.sites, heart.site);
        if (s != nullptr && !s->name.empty()) {
            return s->name;
        }
    }
    if (heart.form == MATTER_FORM_SITE || heart.form == MATTER_FORM_SETTLEMENT) {
        const db::SettlementRow* u = heart.settlement != 0 ? by_id(f.in.settlements, heart.settlement) : nullptr;
        if (u != nullptr && !u->name.empty()) {
            return u->name;
        }
    }
    return mf.region_name_at_end(heart.region);
}

Names names_of(const MatterFacts& mf, const Composed& m) {
    const HookFacts& f = mf.f;
    const Cand& c = m.cand;
    Names n;
    switch (c.subject_type) {
        case T_MONSTER:
            if (const db::MonsterRow* x = by_id(f.in.monsters, c.subject)) n.subject = x->name;
            break;
        case T_ARTIFACT:
            if (const db::ArtifactRow* x = by_id(f.in.artifacts, c.subject)) n.subject = x->name;
            break;
        case T_CIV:
            if (const db::CivilizationRow* x = by_id(f.in.civilizations, c.subject)) n.subject = x->name;
            break;
        case T_FACTION:
            if (const db::FactionRow* x = by_id(f.in.factions, c.subject)) n.subject = x->name;
            break;
        case T_RACE:
            if (const db::RaceRow* x = by_id(f.in.races, c.subject)) n.subject = x->plural;
            break;
        default: break;  // an event or a structure has no name
    }
    n.heart = heart_name(mf, c.heart);
    std::int64_t realm_race = 0;
    int realms = 0;
    for (const ActorOut& a : m.actors) {  // actor order
        if (a.type == T_CIV && realms < 2) {
            const db::CivilizationRow* x = by_id(f.in.civilizations, a.id);
            if (x != nullptr) {
                (realms == 0 ? n.realm : n.realm2) = x->name;
                realm_race = realms == 0 ? x->race : realm_race;
                ++realms;
            }
        }
        if (a.role == MATTER_ROLE_PEOPLE && a.type == T_RACE && n.people.empty()) {
            if (const db::RaceRow* x = by_id(f.in.races, a.id)) n.people = x->plural;
        }
        if (a.role == MATTER_ROLE_PATRON && a.type == T_GOD && n.god.empty()) {
            if (const db::GodRow* x = by_id(f.in.gods, a.id)) n.god = x->name;
        }
    }
    if (n.people.empty() && realm_race != 0) {
        if (const db::RaceRow* x = by_id(f.in.races, realm_race)) n.people = x->plural;
    }
    return n;
}

// L-B18: the first form of K8 ("The Long War of ...") is used only when the
// war is at least war_min_years (the shipped threshold, not the relaxed one)
// old at E; a younger war, which only the ladder can pick, skips it.
bool form_barred(const MatterFacts& mf, const MatterTuning& t, const Cand& c, std::size_t form) {
    if (c.kind != MATTER_KIND_LONG_WAR || form != 0) {
        return false;
    }
    const db::EventRow* w = mf.f.event(c.subject);
    return w == nullptr || mf.end_year() - w->year < t.war_min_years;
}

// P6-09e 13: more than two occurrences of the bytes " of ".
bool stacked(std::string_view text) {
    constexpr std::string_view OF = " of ";
    int n = 0;
    for (std::size_t at = text.find(OF); at != std::string_view::npos; at = text.find(OF, at + 1)) {
        ++n;
    }
    return n > 2;
}

}  // namespace

void set_title(const MatterFacts& mf, const MatterTuning& t, Composed& m) {
    const Names n = names_of(mf, m);
    const std::vector<std::string>& forms = mf.kind_data(m.cand.kind).forms;
    m.title_fallback = false;
    if (!forms.empty()) {
        const auto count = static_cast<std::int64_t>(forms.size());
        const std::int64_t first = (m.cand.subject + 31 * m.cand.heart.region) % count;
        // P6-09e 13: the first walk skips a form with more than two " of ";
        // when it finds none, the walk is repeated without that rule.
        for (const bool genitive_rule : {true, false}) {
            for (std::int64_t k = 0; k < count; ++k) {
                std::string text;
                const std::size_t i = static_cast<std::size_t>((first + k) % count);
                if (form_barred(mf, t, m.cand, i)) {
                    continue;
                }
                if (fill(forms[i], n, text) && text.size() <= MATTER_TITLE_MAX &&
                    !(genitive_rule && stacked(text))) {
                    m.title = std::move(text);
                    return;
                }
            }
        }
    }
    // The compiled form; the heart's name cut to fit at a byte that ends a character.
    m.title_fallback = true;
    std::size_t len = n.heart.size();
    std::string text;
    for (;;) {
        Names cut = n;
        cut.heart = n.heart.substr(0, len);
        text.clear();
        if (len == 0) {
            text = "The Matter";
            break;
        }
        if (fill(MATTER_FALLBACK_FORM, cut, text) && text.size() <= MATTER_TITLE_MAX) {
            break;
        }
        --len;  // the cut falls before byte len: not before a continuation byte
        while (len > 0 && (static_cast<unsigned char>(n.heart[len]) & 0xC0U) == 0x80U) {
            --len;
        }
    }
    m.title = std::move(text);
}

}  // namespace worldgen::derive::matter_detail
