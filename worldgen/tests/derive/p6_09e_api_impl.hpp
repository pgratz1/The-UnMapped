#pragma once

// P6-09e integration (docs/specs/p6-09e-matter-sides.md r2, 17): the functions p6_09e_api.hpp declares, bound to the
// stage's API as built at 0.63.0. Compiled only with UNMAPPED_P609E_API. Written in part 2 of the tests
// (docs/reviews/p6-09e-tests-notes.md); the line formats are those of p6_09e_api.hpp and of the head of
// worldgen/tests/data/matter/grids-sides.txt. The grid world, the index cache and the report texts are those of
// p6_09b_api_impl.hpp (one MatterInput builder for grids.txt and grids-sides.txt).

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "../db_test_support.hpp"
#include "../p3_01_history_support.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/derive/matter.hpp"
#include "worldgen/inspect/matter_index.hpp"

namespace p609eapi {

namespace wdv = worldgen::derive;
namespace wi = worldgen::inspect;
using p609e_f::d;

inline std::vector<std::pair<std::string, I64>> engine_counts() {
    I64 tables = 0;   // the stage's tables: the DDL statements that create a table `matter*`
    for (const std::string_view ddl : worldgen::db::DDL_STATEMENTS) tables += ddl.rfind("CREATE TABLE matter", 0) == 0 ? 1 : 0;
    return {{"kinds", static_cast<I64>(wdv::MATTER_KIND_COUNT)},
            {"fields", static_cast<I64>(wdv::matter_fields().size())},
            {"counts", static_cast<I64>(wdv::matter_count_fields().size())},
            {"meta_keys", static_cast<I64>(wdv::matter_meta_keys().size())},
            {"tables", tables}};
}
inline std::vector<std::string> engine_fields() {
    const wdv::MatterTuning shipped{};
    std::vector<std::string> out;
    for (const wdv::MatterField& f : wdv::matter_fields()) {
        out.push_back(std::string(f.name) + " " + d(static_cast<I64>(f.min)) + " " + d(static_cast<I64>(f.max)) + " " +
                      d(static_cast<I64>(shipped.*(f.member))));
    }
    return out;
}
inline std::vector<std::string> engine_kind_data(const wd::ContentSet& content) {
    std::vector<std::string> out;
    for (const std::string& l : p609bapi::engine_kind_data(content)) out.push_back(l.substr(5));   // without `kind `
    return out;
}
inline std::vector<std::string> engine_opposed() {
    std::vector<std::string> out;
    for (int a = 1; a <= wdv::MATTER_WANT_COUNT; ++a) {
        for (int b = a; b <= wdv::MATTER_WANT_COUNT; ++b) {
            if (wdv::matter_opposed(a, b)) out.push_back(d(a) + " " + d(b));
        }
    }
    return out;
}
inline std::vector<std::pair<std::string, std::string>> words() {
    const auto list = [](int hi, std::string_view (*word)(int) noexcept) {
        std::string s;
        for (int k = 0; k <= hi; ++k) s += (k != 0 ? "|" : "") + std::string(word(k));
        return s;
    };
    return {{"actor", list(14, wi::matter_actor_word)},     {"place", list(8, wi::matter_place_word)},
            {"stance", list(10, wi::matter_stance_word)},   {"want", list(12, wi::matter_want_word)},
            {"reason", list(8, wi::matter_reason_word)},    {"service", list(7, wi::matter_service_word)},
            {"rumour", list(3, wi::matter_rumour_word)}};
}
// The first message of the loader for game/data with derive/matter.toml replaced by `toml_text` ("" when it loads).
inline std::string tuning_message(const std::string& toml_text) {
    namespace fs = std::filesystem;
    static dbtest::TempDir dir("p609e-data");
    static const fs::path root = [] {
        const fs::path r = dir.path() / "root";
        fs::copy(history_test::source_root() / "game" / "data", r, fs::copy_options::recursive);
        return r;
    }();
    const fs::path file = root / "derive" / "matter.toml";
    std::string saved;
    {
        std::ifstream in(file, std::ios::binary);
        std::ostringstream s;
        s << in.rdbuf();
        saved = s.str();
    }
    std::ofstream(file, std::ios::binary | std::ios::trunc) << toml_text;
    const history_test::Load l = history_test::load_disk(root);
    std::ofstream(file, std::ios::binary | std::ios::trunc) << saved;
    if (l.ok()) return "";
    return l.errors.empty() ? std::string("load failed with no message") : std::string(l.errors.front().message);
}

inline std::optional<GridLines> engine_grid_lines(const std::string& name) {
    static const std::vector<p609b_f::Grid> all_grids = p609b_f::parse_grids(p609e_f::grids_path());
    const auto it = std::find_if(all_grids.begin(), all_grids.end(), [&](const p609b_f::Grid& g) { return g.name == name; });
    REQUIRE_MESSAGE(it != all_grids.end(), "no grid " << name << " in grids-sides.txt");
    // the relaxed candidates are printed where the golden prints them (an `expect relaxed` line, or ladder step 2 on)
    const bool relaxed = !p609b_f::lines_with(p609e_f::grid_results(name), "relaxed cand ").empty();
    GridLines out;
    out.lines = p609bapi::grid_lines_of(*it, relaxed);
    out.dark = false;   // the stage does not expose the DARK step (tests notes F-11)
    return out;
}

inline Index index(const std::string& path) {
    const p609bapi::Index x = p609bapi::index(path);
    return {x.error, x.code};
}
inline std::vector<std::string> index_lines(const std::string& path) {
    const p609bapi::detail::Loaded& l = p609bapi::detail::cached(path);
    REQUIRE_MESSAGE(l.index.has_value(), "MatterIndex::load: " << l.error);
    const wi::MatterIndex& x = *l.index;
    std::vector<std::string> out;
    for (const wi::MatterEntry& m : x.rows()) {
        const std::string M = "m" + d(m.id);
        for (const wi::MatterActor& a : m.actors) {
            out.push_back("stance " + M + " " + d(a.seq) + " side " + d(a.side) + " stance " + d(a.stance) + " toward " + d(a.toward_type) + ":" +
                          d(a.toward) + " want " + d(a.want) + " " + d(a.want_type) + ":" + d(a.want_ref) + " ending " + d(a.ending));
        }
        for (const wi::MatterKey& k : m.keys) {
            out.push_back("reason " + M + " " + d(k.seq) + " reason " + d(k.reason) + " " + d(k.reason_type) + ":" + d(k.reason_ref));
        }
        for (const wi::MatterSide& s : m.sides) {
            out.push_back("side " + M + " " + d(s.seq) + " rule " + d(s.rule) + " lead " + d(s.lead) + " want " + d(s.want) + " " + d(s.want_type) +
                          ":" + d(s.want_ref) + " ending " + d(s.ending) + " voice " + d(s.voice) + " open " + d(s.open_type) + ":" + d(s.open_ref) +
                          " service " + d(s.service) + " " + d(s.service_type) + ":" + d(s.service_ref) + " hook " + d(s.service_hook) +
                          " place " + d(s.place));
        }
        for (const wi::MatterEnding& e : m.endings) {
            out.push_back("ending " + M + " " + d(e.seq) + " outcome " + d(e.outcome) + " object " + d(e.object_type) + ":" + d(e.object) +
                          " gainer " + d(e.gainer_type) + ":" + d(e.gainer) + " loser " + d(e.loser_type) + ":" + d(e.loser) + " seal " + d(e.seal) +
                          " side " + d(e.side));
        }
        std::map<std::int64_t, I64> towns;
        for (const wi::MatterRumour& r : m.rumours) {
            out.push_back("rumour " + M + " " + d(r.seq) + " side " + d(r.side) + " source " + d(r.source) + " town " + d(r.settlement) +
                          " point " + d(r.point_type) + ":" + d(r.point_ref) + " place " + d(r.place));
            towns[r.settlement] = 0;
        }
        const wi::MatterSide* dark = wi::dark_side(m);
        out.push_back("dark_side " + M + " " + d(dark != nullptr ? static_cast<I64>(dark->seq) : 0));
        for (auto& [town, rows] : towns) {
            for (const wi::MatterRumour& r : x.heard_in(town)) rows += r.matter == m.id ? 1 : 0;
            out.push_back("heard_in " + M + " " + d(town) + " " + d(rows));
        }
    }
    for (const wi::MatterLink& k : x.links()) {
        out.push_back("link m" + d(k.a) + " m" + d(k.b) + " tie " + d(k.tie) + " " + d(k.type) + ":" + d(k.ref));
    }
    return out;
}
// Round 2 (spec r3, 17): MatterSide::co_leads, which MatterIndex::load fills from the recomputation of GM7.
inline std::map<std::pair<I64, I64>, std::vector<I64>> co_leads(const std::string& path) {
    const p609bapi::detail::Loaded& l = p609bapi::detail::cached(path);
    REQUIRE_MESSAGE(l.index.has_value(), "MatterIndex::load: " << l.error);
    std::map<std::pair<I64, I64>, std::vector<I64>> out;
    for (const wi::MatterEntry& m : l.index->rows()) {
        for (const wi::MatterSide& s : m.sides) {
            for (const int c : s.co_leads) out[{static_cast<I64>(m.id), static_cast<I64>(s.seq)}].push_back(static_cast<I64>(c));
        }
    }
    return out;
}
inline std::string world_report(const std::string& path) { return p609bapi::world_report(path); }
inline std::pair<std::string, std::string> dossier(const std::string& path) { return p609bapi::dossier(path); }

}  // namespace p609eapi
