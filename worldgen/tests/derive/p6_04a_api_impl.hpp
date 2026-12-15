#pragma once

// P6-04a integration (docs/specs/p6-04a-dungeon-prizes.md r1): the only file of the P6-04a tests that calls the new
// library API. Compiled only with UNMAPPED_P604A_API (p6_04a_api.hpp). Every library name below is the spec's (12.4,
// 13); where the spec leaves the exact spelling open it is marked GUESS: adapt this file only.

#include <string>
#include <vector>

#include "worldgen/derive/sites.hpp"
#include "worldgen/inspect/markers.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace p604aapi {

namespace ws = worldgen::derive;
namespace wi = worldgen::inspect;

inline p604a_f::Tuning prizes_tuning(const wd::ContentSet& content) {
    p604a_f::Tuning t = p604a_f::shipped_tuning();
    for (const wd::KindContent& k : content.kinds) {
        if (k.kind != "derive") continue;
        for (const wd::Definition& def : k.definitions) {
            if (def.id != "prizes") continue;
            for (const p604a_f::Field& f : p604a_f::fields()) {
                if (const wd::Value* v = def.record.find(f.name); v != nullptr) t[f.name] = v->as_int();
            }
        }
    }
    return t;
}

inline p604a_f::Tuning engine_default_tuning() {
    const ws::PrizesTuning r{};   // GUESS: the struct's name (12.4 names prizes_tuning_from); its members are 10's fields
    return {{"lure_cells", r.lure_cells}, {"den_max_cells", r.den_max_cells}, {"den_menace_min", r.den_menace_min},
            {"ended_temple_relics", r.ended_temple_relics}, {"lesser_max", r.lesser_max}, {"cache_sacked", r.cache_sacked},
            {"cache_overrun", r.cache_overrun}, {"cache_plague", r.cache_plague}, {"cache_famine", r.cache_famine}, {"cache_left", r.cache_left},
            {"cache_fled", r.cache_fled}, {"order_arms", r.order_arms}, {"tower_staff", r.tower_staff}, {"temple_relic", r.temple_relic},
            {"smithwork", r.smithwork}, {"leavings", r.leavings}, {"spoils", r.spoils}, {"ore", r.ore}, {"ore_lost", r.ore_lost},
            {"mine_smith", r.mine_smith}, {"offerings", r.offerings}, {"sanctum_relic", r.sanctum_relic}, {"grave_goods", r.grave_goods},
            {"regalia", r.regalia}, {"caster_staff", r.caster_staff}, {"barrow_arms", r.barrow_arms},
            {"town_worth_permille", r.town_worth_permille}, {"leavings_worth_permille", r.leavings_worth_permille},
            {"ore_worth_per_level", r.ore_worth_per_level}, {"offerings_worth", r.offerings_worth},
            {"grave_worth_permille", r.grave_worth_permille}, {"worth_max", r.worth_max}, {"long_reign_years", r.long_reign_years}};
}

inline p604a_f::PRow to_row(const wi::PrizeRow& p) {
    return {p.id, p.site, p.kind, p.subkind, p.ref, p.quality, p.worth, p.civ, p.figure, p.source_event};
}
inline std::vector<p604a_f::PRow> index_prizes(const std::string& path) {
    std::vector<p604a_f::PRow> out;
    for (const wi::PrizeRow& p : p604api::idx(path).prizes()) out.push_back(to_row(p));
    return out;
}
inline std::vector<I64> index_prizes_of(const std::string& path, I64 site) {
    std::vector<I64> out;
    for (const wi::PrizeRow* p : p604api::idx(path).prizes_of(site)) out.push_back(p->id);
    return out;
}
inline std::optional<p604a_f::PRow> index_prize(const std::string& path, I64 id) {
    const wi::PrizeRow* p = p604api::idx(path).prize(id);
    if (p == nullptr) return std::nullopt;
    return to_row(*p);
}
inline I64 index_dungeon_of_artifact(const std::string& path, I64 artifact) { return p604api::idx(path).dungeon_of_artifact(artifact); }

inline std::vector<I64> index_from_rows_prizes(const std::vector<p604a_f::PRow>& prizes, I64 site) {
    std::vector<wi::PrizeRow> rows;
    std::vector<wi::DungeonRow> dungeons;
    std::set<I64> sites;
    for (const auto& r : prizes) {
        wi::PrizeRow p{};
        p.id = r[0];
        p.site = r[1];
        p.kind = static_cast<int>(r[2]);
        p.subkind = static_cast<int>(r[3]);
        p.ref = r[4];
        p.quality = static_cast<int>(r[5]);
        p.worth = r[6];
        p.civ = r[7];
        p.figure = r[8];
        p.source_event = r[9];
        rows.push_back(p);
        sites.insert(r[1]);
    }
    for (const I64 s : sites) {
        wi::DungeonRow g{};
        g.site = s;
        dungeons.push_back(g);
    }
    const wi::SiteIndex idx = wi::SiteIndex::from_rows({}, std::move(dungeons), {}, std::move(rows), 64);   // the new overload (13)
    std::vector<I64> out;
    for (const wi::PrizeRow* p : idx.prizes_of(site)) out.push_back(p->id);
    return out;
}
inline std::size_t index_from_rows_old_prizes() {
    const wi::SiteIndex idx = wi::SiteIndex::from_rows({}, {}, {}, 64);   // the old overload: no prizes
    return idx.prizes().size();
}

inline std::string word_prize_kind(int kind) { return std::string(wi::prize_kind_word(kind)); }
inline std::string word_item_class(int c) { return std::string(wi::item_class_word(c)); }
inline std::string word_quality(int q) { return std::string(wi::quality_word(q)); }
inline std::string word_cache(int k) { return std::string(wi::cache_word(k)); }

inline std::vector<std::string> engine_glyph_den() {
    wi::Glyph g;
    try {
        g = wi::marker_glyph(wi::GlyphKey{static_cast<std::uint8_t>(p604a_f::GLYPH_DEN), false, false});
    } catch (const worldgen::FatalError&) {
        return {};
    }
    const auto n = static_cast<std::size_t>(2 * g.radius + 1);
    std::vector<std::string> out;
    for (std::size_t j = 0; j < n; ++j) {
        std::string row;
        for (std::size_t i = 0; i < n; ++i) {
            const auto c = g.cells[j * n + i];
            row += c == wi::GLYPH_FILL ? 'F' : c == wi::GLYPH_INK ? 'K' : c == wi::GLYPH_NONE ? '.' : '?';
        }
        out.push_back(row);
    }
    return out;
}

// INTEGRATION item 3 of p6_04a_api.hpp: not bound yet (the library's in-memory entry point is the engineer's choice).
inline std::optional<std::vector<std::string>> engine_grid_lines(const std::string&) { return std::nullopt; }

}  // namespace p604aapi
