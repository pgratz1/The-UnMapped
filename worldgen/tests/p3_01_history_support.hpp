#pragma once

// Loading helpers for the P3-01 library tests: a data root made of the
// shipped biomes/ and worldgen/ (read from game/data) and the history files
// of p3_01_history_data.hpp, loaded through the production registry; the
// shipped and fixture roots on disk; the golden file p3-01-data.txt.
// Existing P0-03 API only.

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "p3_01_history_data.hpp"
#include "worldgen/data/content.hpp"
#include "worldgen/data/load_error.hpp"
#include "worldgen/data/schema.hpp"

#ifndef UNMAPPED_TEST_SOURCE_ROOT
#error "UNMAPPED_TEST_SOURCE_ROOT must name the repository root"
#endif
#ifndef UNMAPPED_P3_01_GOLDEN_PATH
#error "UNMAPPED_P3_01_GOLDEN_PATH must name worldgen/tests/golden/p3-01-data.txt"
#endif

namespace history_test {

namespace wd = worldgen::data;
using history_data::Files;

inline std::filesystem::path source_root() { return std::filesystem::path(UNMAPPED_TEST_SOURCE_ROOT); }

inline std::string read_text(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "cannot open " << p.string());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// One directory of a root on disk, as a MemoryDirectory (names sorted).
inline wd::MemoryDirectory directory_from_disk(const std::filesystem::path& root, const std::string& name) {
    wd::MemoryDirectory d{name, {}};
    for (const auto& entry : std::filesystem::directory_iterator(root / name)) {
        d.entries.push_back(wd::MemoryEntry{entry.path().filename().string(), read_text(entry.path()), false});
    }
    std::sort(d.entries.begin(), d.entries.end(),
              [](const wd::MemoryEntry& a, const wd::MemoryEntry& b) { return a.name < b.name; });
    return d;
}

// biomes/ and worldgen/ of the shipped game/data, read once per process;
// from generator 0.17.0 (P3-08) also the required kinds name_filter
// (P3-02 r5 11.2) and placename (P1-06 r3 4.1), whose shipped files are
// normative and committed; from 0.45.0 (P6-03 11) the required kind derive.
inline const std::vector<wd::MemoryDirectory>& geography_directories() {
    static const std::vector<wd::MemoryDirectory> dirs = {
        directory_from_disk(source_root() / "game" / "data", "asterisms"),   // P6-08d 9 (required)
        directory_from_disk(source_root() / "game" / "data", "biomes"),
        directory_from_disk(source_root() / "game" / "data", "creatures"),   // P6-08a 9
        directory_from_disk(source_root() / "game" / "data", "derive"),   // P6-03 11 (L-N3: required)
        directory_from_disk(source_root() / "game" / "data", "matters"),   // P6-09b 13.1 (required)
        directory_from_disk(source_root() / "game" / "data", "name_filters"),
        directory_from_disk(source_root() / "game" / "data", "placenames"),
        directory_from_disk(source_root() / "game" / "data", "plan_kits"),   // P6-08 14 (required)
        directory_from_disk(source_root() / "game" / "data", "quest_hooks"),   // P6-07 (required)
        directory_from_disk(source_root() / "game" / "data", "structure_kits"),   // P6-09 13 (required)
        directory_from_disk(source_root() / "game" / "data", "structure_styles"),   // P6-09 14 (required)
        directory_from_disk(source_root() / "game" / "data", "worldgen"),
    };
    return dirs;
}

struct Load {
    std::optional<wd::ContentSet> content;
    std::vector<wd::LoadError> errors;
    [[nodiscard]] bool ok() const noexcept { return content.has_value(); }
};

inline Load to_load(wd::LoadResult<wd::ContentSet> r) {
    Load out;
    out.errors = std::move(r.errors);
    if (r.value.has_value()) {
        out.content = std::move(*r.value);
    }
    return out;
}

// The shipped geography directories plus `files` (races/, cultures/,
// history/ as given; a directory with no file in `files` is missing).
inline Load load(const Files& files) {
    wd::MemoryDataRoot root;
    root.directories = geography_directories();
    for (wd::MemoryDirectory& d : history_data::directories(files)) {
        root.directories.push_back(std::move(d));
    }
    return to_load(wd::load_content_from_memory(wd::builtin_kinds(), root));
}

inline Load load_disk(const std::filesystem::path& root) {
    return to_load(wd::load_content(wd::builtin_kinds(), root));
}

inline std::string dump(const Load& l) {
    std::string s;
    for (const wd::LoadError& e : l.errors) {
        s += e.to_string() + "\n";
    }
    return s;
}

inline bool contains(std::string_view s, std::string_view part) { return s.find(part) != std::string_view::npos; }

// P6-09a (lead ruling L-A6): the fixture roots keep nine monster kinds and hold none of the stage's new fields. These
// two helpers narrow the "identical copies" tests of the older stages: the four kind files of P6-09a 3, and
// history/monsters.toml without the three tuning fields of 4.3 (and their two comment lines).
inline const std::vector<std::string>& p609a_kind_files() {
    static const std::vector<std::string> v = {"griffin.toml", "hag.toml", "hydra.toml", "lake_serpent.toml"};
    return v;
}
inline bool is_p609a_kind_file(std::string_view name) {
    for (const std::string& f : p609a_kind_files()) {
        if (name == f) return true;
    }
    return false;
}
inline std::string without_p609a_tuning(const std::string& text) {
    std::istringstream in(text);
    std::string out;
    std::size_t dropped = 0;
    for (std::string l; std::getline(in, l);) {
        const bool field = l.rfind("prey_shore_cells = ", 0) == 0 || l.rfind("curse_max_permille = ", 0) == 0 ||
                           l.rfind("floor_after_permille = ", 0) == 0;
        const bool comment = l.rfind("# P6-09a 4.3 ", 0) == 0 || l.rfind("# share of the span after which the floor acts", 0) == 0;
        if (field || comment) {
            dropped += field ? 1U : 0U;
            continue;
        }
        out += l + "\n";
    }
    REQUIRE_MESSAGE(dropped == 3U, "history/monsters.toml does not hold the three fields of P6-09a 4.3");
    return out;
}

// The content of the spec listings (REQUIREs that it loads).
inline const wd::ContentSet& shipped_content() {
    static const wd::ContentSet c = [] {
        Load l = load(history_data::shipped_files());
        REQUIRE_MESSAGE(l.ok(), dump(l));
        return std::move(*l.content);
    }();
    return c;
}

// The golden file of P3-01 8.3 test 9: "<root> <hex>" per line.
inline std::map<std::string, std::string> golden_hashes() {
    std::map<std::string, std::string> out;
    std::istringstream in(read_text(std::filesystem::path(UNMAPPED_P3_01_GOLDEN_PATH)));
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') {
            continue;
        }
        const std::size_t sp = line.find(' ');
        REQUIRE(sp != std::string::npos);
        out[line.substr(0, sp)] = line.substr(sp + 1);
    }
    return out;
}

}  // namespace history_test
