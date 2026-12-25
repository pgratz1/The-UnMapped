// The control root of P6-09a (p6_09a_control_root.hpp; lead ruling L-A42 (a)) as a loaded content set and as a
// scratch directory, for the worldgen tests. Every suite of a stage before P6-09a that names a shipped world takes
// its content from here; game/data as it is (thirteen monster kinds) is chrono_test::shipped_061().
#pragma once

#include <doctest/doctest.h>

#include <filesystem>
#include <string>
#include <utility>

#include "db_test_support.hpp"
#include "p6_09a_control_root.hpp"
#include "p6_09a_identity.hpp"
#include "worldgen/data/content.hpp"
#include "worldgen/data/data_root.hpp"
#include "worldgen/data/load_error.hpp"
#include "worldgen/data/schema.hpp"

namespace control_root {

inline std::filesystem::path game_data() { return std::filesystem::path(UNMAPPED_TEST_SOURCE_ROOT) / "game" / "data"; }

inline worldgen::data::MemoryDataRoot memory_root() {
    namespace wd = worldgen::data;
    wd::MemoryDataRoot root;
    for (Directory& d : files(game_data())) {
        wd::MemoryDirectory md{d.name, {}};
        for (File& f : d.files) md.entries.push_back(wd::MemoryEntry{f.name, std::move(f.bytes), false});
        root.directories.push_back(std::move(md));
    }
    return root;
}

// The control root, loaded in memory (nothing is written).
inline const worldgen::data::ContentSet& content() {
    namespace wd = worldgen::data;
    static const wd::ContentSet c = [] {
        auto r = wd::load_content_from_memory(wd::builtin_kinds(), memory_root());
        std::string errors;
        for (const wd::LoadError& e : r.errors) errors += e.to_string() + "\n";
        REQUIRE_MESSAGE(r.ok(), "the control root does not load:\n" << errors);
        return std::move(*r.value);
    }();
    return c;
}

// The control root on disk, for a test that hands a path to the loader: one scratch copy per process, outside the
// repository.
inline const std::filesystem::path& directory() {
    static dbtest::TempDir dir("p609a-control-root");
    static const std::filesystem::path root = [] {
        const std::filesystem::path r = dir.path() / "data";
        write(game_data(), r);
        return r;
    }();
    return root;
}

}   // namespace control_root
