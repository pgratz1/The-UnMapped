#pragma once

// The one place of the P6-09a tests' names and values (docs/specs/p6-09a-named-monsters.md r1, lead rulings L-A1 to
// L-A11 in docs/reviews/p6-09a-lead-rulings.md) and the switch that turns the cases needing the 0.61.0 engine on.
//
// The P6-09a tests are written from the spec before the implementation (on 0.60.0) and have not been compiled (the
// test writer had no build slot): expect small compile fixes at integration. The spec's section 3 names no new
// library function, so there is no _impl header: every call below is to API that exists at 0.60.0. What the tests
// assume of the 0.61.0 engine (also in docs/reviews/p6-09a-tests-notes.md, "Assumptions"):
//   1. the data kind `monster` reads the eleven optional fields of 4.1 under the spec's names and types (int, string,
//      bool, array of strings), `history.monsters` the three of 4.3, `derive.creatures` the array of tables `kin`
//      (`creature`, `monster`); the loader supplies absent values, so a Record always holds them (L-A3);
//   2. worldgen/tests/data/named-monsters loads through chrono_test::load_root like geo-small;
//   3. the catalogue rows of 8.1 and the templates of 8.2 (the three-text `maimed` clause, reading T-3);
//   4. the reader messages of 11 in the form of p6_09a_checks.hpp's port (N7's wording is the reference's);
//   5. report v24's fragments at the positions of reading T-9, and the world report's `kin_removed = <n>` line in the
//      block p608aapi::report_block returns;
//   6. hrtest::fixture_names() gains "h33-v24" at integration (the fixture is in the tree; the 0.60.0 readers
//      refuse it, so it is not listed before).
// INTEGRATION: bring game/data to 0.61.0, move the older adapters' GENERATOR_SPEC / SCHEMA_SPEC / STREAMS_SPEC /
// KINDS_SPEC / REPORT_HEADER_SPEC, then define UNMAPPED_P609A_API (the commented line below). Until then INTEGRATED is
// false and every case that needs 0.61.0 starts with P609A_REQUIRE_INTEGRATED(), which returns with a MESSAGE; the
// cases that check the port (p6_09a_checks.hpp) against the golden file run either way.

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "p6_02_api.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P609A_API 1

namespace p609aapi {

namespace wd = worldgen::data;
using I64 = std::int64_t;

inline constexpr const char* GENERATOR_SPEC = "0.61.0";
inline constexpr I64 SCHEMA_SPEC = 36;                                       // 10 (no DDL)
inline constexpr I64 STREAMS_SPEC = 185;                                     // 9
inline constexpr I64 KINDS_SPEC = 149;                                       // 8.1
inline constexpr const char* REPORT_HEADER_SPEC = "# worldgen history v24";  // 12
inline constexpr const char* ROAM_STREAM = "hist.monsters.roam";             // 9: stream 185
inline constexpr I64 KIND_MOVED = 149, SITE_ENDING_MOVED_ON = 10, ENDING_MOVED = 3, LAIR = 1;
inline constexpr I64 AWAKE = 1, ASLEEP = 2, SLAIN = 3, DIED = 4;
inline constexpr I64 MONSTER_T = 8, SITE_T = 9;
inline constexpr I64 ROAM_WEIGHT_MAX = 1000000, GROWTH_FLOOR = 500;          // 6.6, 6.7
inline constexpr const char* TEMPLATE_149 = "Driven from {former}, {monster} took a new lair at {lair} in {@region}.";
inline constexpr const char* CLAUSE_48 = "{curse?|, and a wasting lay on the land for a year|, and a wasting lay on the land for # years}";
// reading T-3: three texts (0, 1, more), since a two-text choice gives its first text for the value 1
inline constexpr const char* CLAUSE_51 = "{maimed?|; its wounds closed, and it was not slain|; its wounds closed, and it was not slain}";

#if defined(UNMAPPED_P609A_API)
inline constexpr bool INTEGRATED = true;
#else
inline constexpr bool INTEGRATED = false;
#endif
inline bool engine_is_061() { return worldgen::GENERATOR_VERSION == std::string_view(GENERATOR_SPEC); }
inline bool live() { return INTEGRATED && engine_is_061(); }

#define P609A_REQUIRE_INTEGRATED()                                                                       \
    do {                                                                                                 \
        if (!p609aapi::live()) {                                                                         \
            MESSAGE("P6-09a: not integrated (UNMAPPED_P609A_API off or the engine is not 0.61.0): skipped"); \
            return;                                                                                      \
        }                                                                                                \
    } while (false)

// --- the golden file ---------------------------------------------------------------------------------------------------

inline const std::vector<std::string>& golden_lines() {
    static const std::vector<std::string> lines = [] {
        std::ifstream in(history_test::source_root() / "worldgen" / "tests" / "golden" / "p6-09a-history.txt",
                         std::ios::binary);
        REQUIRE_MESSAGE(in.good(), "missing golden/p6-09a-history.txt");
        std::vector<std::string> out;
        std::string line;
        while (std::getline(in, line)) {
            if (!line.empty() && line[0] != '#') out.push_back(line);
        }
        return out;
    }();
    return lines;
}
// The lines `<tag> ...` without the tag.
inline std::vector<std::string> with_tag(const std::string& tag) {
    std::vector<std::string> out;
    for (const std::string& l : golden_lines()) {
        if (l.rfind(tag + " ", 0) == 0) out.push_back(l.substr(tag.size() + 1));
    }
    return out;
}
inline std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    std::string cur;
    for (const char c : s) {
        if (c == sep) {
            out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    out.push_back(cur);
    return out;
}
// "a -> b": (a, b); a line without " -> " gives (line, "").
inline std::pair<std::string, std::string> arrow(const std::string& s) {
    const std::size_t at = s.rfind(" -> ");
    return at == std::string::npos ? std::make_pair(s, std::string()) : std::make_pair(s.substr(0, at), s.substr(at + 4));
}
inline std::vector<I64> ints(const std::string& s, char sep) {
    std::vector<I64> out;
    if (s.empty() || s == "-") return out;
    for (const std::string& x : split(s, sep)) out.push_back(std::stoll(x));
    return out;
}

// --- 4.1, 4.2, 4.3 -----------------------------------------------------------------------------------------------------

struct Myth {   // the eleven fields, in the record's order
    I64 id_rank = 0, habitat_min = 0, shore_weight = 0;
    std::string lair_ground = "any";
    std::vector<std::string> lair_biomes;
    std::string prey = "any";
    bool hero_only = false;
    I64 roams = 0, curse_permille = 0, curse_years = 0, floor_rank = 0;
    friend bool operator==(const Myth&, const Myth&) = default;
};
inline const std::vector<std::string>& myth_fields() {
    static const std::vector<std::string> v = {"id_rank",   "habitat_min", "shore_weight",   "lair_ground", "lair_biomes", "prey",
                                               "hero_only", "roams",       "curse_permille", "curse_years", "floor_rank"};
    return v;
}
inline const std::vector<std::string>& new_kind_keys() {   // 6.1: ids 10 to 13 with the shipped data
    static const std::vector<std::string> v = {"griffin", "hag", "hydra", "lake_serpent"};
    return v;
}
inline const std::vector<std::string>& old_kind_keys() {   // ids 1 to 9 (invariant 12)
    static const std::vector<std::string> v = {"dragon", "giant", "ogre", "troll", "undead", "wyvern", "ymrach", "ysgarth", "zhakul"};
    return v;
}
inline const std::map<std::string, Myth>& shipped_myth() {   // 4.2's last table
    static const std::map<std::string, Myth> m = {
        {"griffin", {1, 0, 0, "high", {}, "any", false, 2, 0, 0, 3}},
        {"hag", {1, 0, 0, "biome", {"wet_woodland", "fen", "marsh", "temperate_forest"}, "any", false, 0, 60, 40, 4}},
        {"hydra", {1, 400, 0, "biome", {"fen", "marsh"}, "any", true, 0, 0, 0, 1}},
        {"lake_serpent", {1, 120, 1000, "lake_shore", {}, "shore", false, 0, 0, 0, 2}}};
    return m;
}
struct TuningField {
    const char* name;
    I64 lo, hi, absent, shipped;
};
inline const std::vector<TuningField>& tuning_fields() {   // 4.3
    static const std::vector<TuningField> v = {{"prey_shore_cells", 1, 32, 4, 4},
                                               {"curse_max_permille", 0, 500, 150, 150},
                                               {"floor_after_permille", 0, 1000, 0, 800}};
    return v;
}
inline const std::vector<std::pair<std::string, std::string>>& shipped_kin() {   // 4.3, 14
    static const std::vector<std::pair<std::string, std::string>> v = {
        {"fen_hag", "hag"}, {"griffin", "griffin"}, {"hydra", "hydra"}, {"lake_serpent", "lake_serpent"}};
    return v;
}
inline const std::vector<std::string>& stats_keys() {   // 12, appended at the end, in order
    static const std::vector<std::string> v = {"monsters_moved", "monsters_maimed", "wastings_laid", "monster_floor",
                                               "monsters_new_kinds"};
    return v;
}

// --- content (API that exists at 0.60.0) --------------------------------------------------------------------------------

inline const wd::Definition* definition(const wd::ContentSet& c, const std::string& kind, const std::string& id) {
    for (const wd::KindContent& k : c.kinds) {
        if (k.kind != kind) continue;
        for (const wd::Definition& d : k.definitions) {
            if (d.id == id) return &d;
        }
    }
    return nullptr;
}
inline const wd::Value* field(const wd::Definition& d, const std::string& name) {
    for (std::size_t i = 0; i < d.record.size(); ++i) {
        if (d.record.name_at(i) == name) return &d.record.value_at(i);
    }
    return nullptr;
}
inline I64 int_field(const wd::Definition& d, const std::string& name, I64 absent) {
    const wd::Value* v = field(d, name);
    return v == nullptr ? absent : v->as_int();
}
// The eleven fields of a monster definition; a field the record lacks reads as its absent value.
inline Myth myth_of(const wd::Definition& d) {
    Myth m;
    m.id_rank = int_field(d, "id_rank", 0);
    m.habitat_min = int_field(d, "habitat_min", 0);
    m.shore_weight = int_field(d, "shore_weight", 0);
    if (const wd::Value* v = field(d, "lair_ground")) m.lair_ground = v->as_string();
    if (const wd::Value* v = field(d, "lair_biomes")) {
        for (const wd::Value& b : v->as_array()) m.lair_biomes.push_back(b.as_string());
    }
    if (const wd::Value* v = field(d, "prey")) m.prey = v->as_string();
    if (const wd::Value* v = field(d, "hero_only")) m.hero_only = v->as_bool();
    m.roams = int_field(d, "roams", 0);
    m.curse_permille = int_field(d, "curse_permille", 0);
    m.curse_years = int_field(d, "curse_years", 0);
    m.floor_rank = int_field(d, "floor_rank", 0);
    return m;
}
inline std::map<std::string, Myth> myths_of(const wd::ContentSet& c) {
    std::map<std::string, Myth> out;
    for (const wd::KindContent& k : c.kinds) {
        if (k.kind != "monster") continue;
        for (const wd::Definition& d : k.definitions) out[d.id] = myth_of(d);
    }
    return out;
}
// A monster kind's biome weights (P5-02 4.2: `biomes` is an array of { biome, weight }).
inline std::map<std::string, I64> biome_weights(const wd::Definition& d) {
    std::map<std::string, I64> out;
    const wd::Value* v = field(d, "biomes");
    if (v == nullptr) return out;
    for (const wd::Value& row : v->as_array()) {
        // a table inside an array is a Record (Value::as_record)
        const wd::Record& r = row.as_record();
        std::string key;
        I64 w = 0;
        for (std::size_t i = 0; i < r.size(); ++i) {
            if (r.name_at(i) == "biome") key = r.value_at(i).as_string();
            if (r.name_at(i) == "weight") w = r.value_at(i).as_int();
        }
        out[key] = w;
    }
    return out;
}
inline std::map<std::string, I64> monsters_tuning(const wd::ContentSet& c) {
    std::map<std::string, I64> out;
    const wd::Definition* d = definition(c, "history", "monsters");
    REQUIRE_MESSAGE(d != nullptr, "no history.monsters");
    for (const TuningField& f : tuning_fields()) out[f.name] = int_field(*d, f.name, f.absent);
    return out;
}

inline const wd::ContentSet& shipped() { return chrono_test::shipped_061(); }   // game/data as it is: thirteen kinds
// The `kin = [...]` field of a derive/creatures.toml text replaced by `text` (one line; empty removes the field).
// The shipped file writes the array over several lines, one row per line, closed by a line `]` (integration: the
// tests' assumption 2 was a one-line array).
inline void replace_kin(std::string& bytes, const std::string& text) {
    const std::size_t at = bytes.rfind("\nkin =") ;
    REQUIRE_MESSAGE(at != std::string::npos, "derive/creatures.toml has no `kin =`");
    const std::size_t line_end = bytes.find('\n', at + 1);
    std::size_t end = line_end;
    if (bytes.substr(at + 1, line_end - at - 1).find(']') == std::string::npos) {
        const std::size_t close = bytes.find("\n]", at + 1);
        REQUIRE_MESSAGE(close != std::string::npos, "derive/creatures.toml: `kin = [` is not closed by a line `]`");
        end = bytes.find('\n', close + 1);
    }
    if (end == std::string::npos) end = bytes.size();
    bytes.replace(at + 1, end - at - 1, text);
}
// 20.3: the fixture root (geo-small plus the four kinds with raised rates; p6_09a_serve.py named-root).
inline const wd::ContentSet& named_content() {
    static const wd::ContentSet c =
        chrono_test::load_root(history_test::source_root() / "worldgen" / "tests" / "data" / "named-monsters");
    return c;
}
// 16 I-2: the shipped data without the four monster files and with floor_after_permille 0 (the test code's
// assembly, 20.5; in memory, nothing is written).
inline const wd::ContentSet& kinds_off_content() {
    static const wd::ContentSet c = [] {
        wd::MemoryDataRoot root = chrono_test::shipped_memory_root();
        bool floor_done = false;
        for (wd::MemoryDirectory& d : root.directories) {
            if (d.name == "monsters") {
                d.entries.erase(std::remove_if(d.entries.begin(), d.entries.end(),
                                               [](const wd::MemoryEntry& f) {
                                                   const auto& ks = new_kind_keys();
                                                   return std::any_of(ks.begin(), ks.end(), [&](const std::string& k) {
                                                       return f.name == k + ".toml";
                                                   });
                                               }),
                                d.entries.end());
            }
            if (d.name == "derive") {
                // the engine's reading E-4 (lead ruling L-A20): `creatures_kin` refuses a pair whose monster kind is
                // gone, so the kinds-off root also drops `kin` (spec 0 says "every other file as shipped"; open for
                // the lead, integration notes)
                for (wd::MemoryEntry& f : d.entries) {
                    if (f.name == "creatures.toml") replace_kin(f.bytes, "");
                }
            }
            if (d.name != "history") continue;
            for (wd::MemoryEntry& f : d.entries) {
                if (f.name != "monsters.toml") continue;
                const std::string key = "floor_after_permille";
                const std::size_t at = f.bytes.find("\n" + key);
                REQUIRE_MESSAGE(at != std::string::npos, "history/monsters.toml has no floor_after_permille");
                const std::size_t end = f.bytes.find('\n', at + 1);
                f.bytes.replace(at + 1, (end == std::string::npos ? f.bytes.size() : end) - at - 1, key + " = 0");
                floor_done = true;
            }
        }
        REQUIRE(floor_done);
        auto r = wd::load_content_from_memory(wd::builtin_kinds(), root);
        REQUIRE_MESSAGE(r.ok(), "the kinds-off root does not load:\n" << chrono_test::errors_text(r.errors));
        return std::move(*r.value);
    }();
    return c;
}

inline std::string generated(std::uint64_t seed, I64 size, const wd::ContentSet& content, const std::string& tag,
                             std::uint32_t threads = 1) {
    return fa04api::generated(seed, size, content, "p609a-" + tag, threads);
}
// A world with --monster-pressure `pressure` (as history_monsters_golden_test.cpp's world_of).
inline std::string generated_pressure(std::uint64_t seed, I64 size, const std::string& pressure, const wd::ContentSet& content) {
    static std::map<std::string, std::string> cache;
    const std::string key = std::to_string(seed) + "-" + std::to_string(size) + "-" + pressure;
    if (const auto it = cache.find(key); it != cache.end()) return it->second;
    chrono_api::Params p = chrono_test::params_with(6000, chrono_test::races_of_text("all"));
    p.pressure = pressure;
    const std::string path = chrono_test::world_dir().file("p609a-pressure-" + key + ".db");
    worldgen::WorldParams wp = chrono_test::world_params(seed, size, p, content, std::nullopt, 1);
    REQUIRE(worldgen::generate_world(wp, content, path, worldgen::db::Overwrite::refuse).ok());
    cache[key] = path;
    return path;
}

}  // namespace p609aapi
