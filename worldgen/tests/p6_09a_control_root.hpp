// The control root of P6-09a (spec 16 I-2; lead ruling L-A42, condition (a)): ONE assembly, used by every suite.
//
// The control root is game/data without the four monster kind files of P6-09a, with `floor_after_permille = 0` in
// history/monsters.toml and without `kin` in derive/creatures.toml (the engine's reading E-4, ruling L-A20: a kin
// pair that names a missing monster is refused). By I-2 the engine on that root writes the 0.60.0 world in every
// history and derived byte, so a golden of an earlier stage that names a shipped world holds on it; only its V and F
// lines (versions, schema, report formats, counts, catalogue rows and hashes, content hashes, `table meta`, the new
// report keys) differ, and those are re-recorded from the Python references (L-M1 extended).
//
// This header uses the standard library only, so that the CLI tests can include it. files() is the assembly;
// write() puts it on disk for `--data` (never inside the repository: the caller gives a scratch directory).
// chrono_test::shipped() (history/p3_03_chronology_support.hpp) loads files() in memory.
#pragma once

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace control_root {

struct File {
    std::string name;
    std::string bytes;
};
struct Directory {
    std::string name;
    std::vector<File> files;
};

inline const std::vector<std::string>& new_kinds() {   // P6-09a 3: the four kinds, in key order
    static const std::vector<std::string> v = {"griffin", "hag", "hydra", "lake_serpent"};
    return v;
}

inline std::string slurp(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    if (!in.good()) throw std::runtime_error("control root: cannot open " + p.generic_string());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// derive/creatures.toml without `kin`: the lines from `kin = [` to the closing line `]` (or the one line).
inline std::string without_kin(const std::string& bytes) {
    std::istringstream in(bytes);
    std::string kept;
    bool in_kin = false, dropped = false;
    for (std::string l; std::getline(in, l);) {
        if (!in_kin && l.rfind("kin =", 0) == 0) {
            in_kin = l.find(']') == std::string::npos;
            dropped = true;
            continue;
        }
        if (in_kin) {
            in_kin = l.rfind("]", 0) != 0;
            continue;
        }
        kept += l + "\n";
    }
    if (!dropped) throw std::runtime_error("control root: derive/creatures.toml has no `kin =`");
    return kept;
}

// history/monsters.toml with floor_after_permille = 0.
inline std::string without_floor(const std::string& bytes) {
    std::istringstream in(bytes);
    std::string out;
    bool done = false;
    for (std::string l; std::getline(in, l);) {
        if (l.rfind("floor_after_permille", 0) == 0) {
            l = "floor_after_permille = 0";
            done = true;
        }
        out += l + "\n";
    }
    if (!done) throw std::runtime_error("control root: history/monsters.toml has no floor_after_permille");
    return out;
}

// The control root's files: every kind directory of `game_data` sorted by name, its files sorted by name.
inline std::vector<Directory> files(const std::filesystem::path& game_data) {
    namespace fs = std::filesystem;
    std::vector<fs::path> dirs;
    for (const auto& e : fs::directory_iterator(game_data)) {
        if (e.is_directory()) dirs.push_back(e.path());
    }
    std::sort(dirs.begin(), dirs.end());
    std::vector<Directory> out;
    std::size_t removed = 0;
    for (const fs::path& d : dirs) {
        Directory dir{d.filename().string(), {}};
        std::vector<fs::path> fl;
        for (const auto& e : fs::directory_iterator(d)) {
            if (e.is_regular_file()) fl.push_back(e.path());
        }
        std::sort(fl.begin(), fl.end());
        for (const fs::path& f : fl) {
            const std::string name = f.filename().string();
            if (dir.name == "monsters" &&
                std::any_of(new_kinds().begin(), new_kinds().end(), [&](const std::string& k) { return name == k + ".toml"; })) {
                ++removed;
                continue;
            }
            std::string bytes = slurp(f);
            if (dir.name == "derive" && name == "creatures.toml") bytes = without_kin(bytes);
            if (dir.name == "history" && name == "monsters.toml") bytes = without_floor(bytes);
            dir.files.push_back(File{name, std::move(bytes)});
        }
        out.push_back(std::move(dir));
    }
    if (removed != new_kinds().size()) throw std::runtime_error("control root: game/data does not hold the four kind files");
    return out;
}

// Writes the control root under `dst` (created; must not exist inside the repository).
inline void write(const std::filesystem::path& game_data, const std::filesystem::path& dst) {
    namespace fs = std::filesystem;
    for (const Directory& d : files(game_data)) {
        fs::create_directories(dst / d.name);
        for (const File& f : d.files) {
            std::ofstream o(dst / d.name / f.name, std::ios::binary);
            o.write(f.bytes.data(), static_cast<std::streamsize>(f.bytes.size()));
            if (!o.good()) throw std::runtime_error("control root: cannot write " + (dst / d.name / f.name).generic_string());
        }
    }
}

}   // namespace control_root
