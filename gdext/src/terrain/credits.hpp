#pragma once

// The credits file of game/assets/ (spec V3D-09 6.3, 6.4).
//
// Plain C++, no Godot types: the [[asset]] rows of every manifest.toml
// under game/assets/ (the vegetation manifest of V3D-08 and V3D-09 and the
// terrain manifest of V3D-07 alike: only the keys below are read) and the
// text of 6.4 built from them. gdext/tools/vegetation_prep/make_credits.py
// writes game/assets/CREDITS.txt with the same bytes; the unit test U115
// (spec U112, gdext/tests/credits_test.cpp) compares the two. Used by the
// unit tests only.

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace unmapped::terrain {

// What the credits read of one [[asset]] row (absent keys are empty).
struct CreditAsset {
    std::string name;
    std::string licence;
    std::string source;
    std::string title;
    std::string author;
    std::string attribution;
    std::string changes;
    std::string set;
    std::string statement_date;
    std::string licence_confirmed;
};

// The [[asset]] rows of one manifest, in file order; std::nullopt (error
// set) when the text is not TOML or an asset row is not a table.
[[nodiscard]] std::optional<std::vector<CreditAsset>> credit_assets(std::string_view toml, std::string* error);

// 6.4: the header line, then for each section with entries a blank line,
// its title, a rule of '-' as long as the title, and its entries:
//  - "Attribution required" (CC-BY-3.0, CC-BY-4.0, CC-BY-SA-3.0, CC-BY-SA-4.0): one entry per
//    distinct (title, author, changes) (as built: spec 6.4 says (title, author); the dead trees
//    derived from a living pack carry their own changes), ascending by title, author, changes (bytes),
//    "<attribution> Modified: <changes>" and "  Used as: <names>", the
//    attribution and changes of the entry's first asset by name, a blank
//    line between entries;
//  - "CC0 1.0 (no attribution required; listed with thanks)" (CC0-1.0): one
//    line per distinct (source, author, licence_confirmed), ascending,
//    "<source>: <names>", with " by <author>" after the source when the
//    author is given and the source does not already contain it, and " (confirmed CC0 by the author on <date>)" at the
//    end when licence_confirmed is; an asset with a set is named by its set.
//    (As built, 2026-12-19: the section "Used under the author's statement"
//    is gone with the licence id author-statement; the WOODLAND sets are
//    CC0, credited to their author.)
// Name lists are distinct and ascending, joined by ", ". LF, one trailing
// newline. Assets of any other licence are not listed.
[[nodiscard]] std::string credits_text(std::span<const CreditAsset> assets);

inline constexpr const char* CREDITS_HEADER =
    "Credits for the assets under game/assets/. Generated from the manifests by make_credits.py; do not edit.";
inline constexpr const char* CREDITS_FILE = "CREDITS.txt";

// Every manifest.toml under root (recursively, ascending by path relative
// to root, '/'-separated), its assets in that order, then credits_text.
// std::nullopt (error set) when a manifest cannot be read or parsed.
[[nodiscard]] std::optional<std::string> credits_for_tree(const std::filesystem::path& root, std::string* error);

}  // namespace unmapped::terrain
