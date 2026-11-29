#include "terrain/credits.hpp"

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <system_error>
#include <tuple>
#include <utility>

#include <toml.hpp>

namespace unmapped::terrain {

namespace {

std::string join(const std::set<std::string>& names) {
    std::string out;
    for (const std::string& n : names) {
        out += out.empty() ? "" : ", ";
        out += n;
    }
    return out;
}

std::string section(const std::string& title, const std::string& body) {
    return "\n" + title + "\n" + std::string(title.size(), '-') + "\n" + body;
}

}  // namespace

std::optional<std::vector<CreditAsset>> credit_assets(std::string_view text, std::string* error) {
    toml::table root;
    try {
        root = toml::parse(text);
    } catch (const toml::parse_error& e) {
        if (error != nullptr) {
            *error = std::string(e.description());
        }
        return std::nullopt;
    }
    std::vector<CreditAsset> out;
    const toml::array* assets = root["asset"].as_array();
    if (assets == nullptr) {
        return out;
    }
    for (const toml::node& node : *assets) {
        const toml::table* t = node.as_table();
        if (t == nullptr) {
            if (error != nullptr) {
                *error = "asset is not a table";
            }
            return std::nullopt;
        }
        const auto get = [t](const char* key) { return (*t)[key].value_or(std::string()); };
        CreditAsset a;
        a.name = get("name");
        a.licence = get("licence");
        a.source = get("source");
        a.title = get("title");
        a.author = get("author");
        a.attribution = get("attribution");
        a.changes = get("changes");
        a.set = get("set");
        a.statement_date = get("statement_date");
        out.push_back(std::move(a));
    }
    return out;
}

std::string credits_text(std::span<const CreditAsset> assets) {
    struct ByEntry {
        std::set<std::string> names;
        const CreditAsset* first = nullptr;
    };
    std::map<std::tuple<std::string, std::string, std::string>, ByEntry> by;  // (title, author, changes)
    std::map<std::pair<std::string, std::string>, std::set<std::string>> statement;
    std::map<std::string, std::set<std::string>> cc0;
    for (const CreditAsset& a : assets) {
        if (a.licence == "CC-BY-3.0" || a.licence == "CC-BY-4.0" || a.licence == "CC-BY-SA-3.0" || a.licence == "CC-BY-SA-4.0") {
            ByEntry& e = by[{a.title, a.author, a.changes}];
            e.names.insert(a.name);
            if (e.first == nullptr || a.name < e.first->name) {
                e.first = &a;
            }
        } else if (a.licence == "author-statement") {
            statement[{a.source, a.statement_date}].insert(a.set);
        } else if (a.licence == "CC0-1.0") {
            cc0[a.source].insert(a.name);
        }
    }
    std::string out = std::string(CREDITS_HEADER) + "\n";
    if (!by.empty()) {
        std::string body;
        for (const auto& [key, e] : by) {
            body += body.empty() ? "" : "\n";
            body += e.first->attribution + " Modified: " + e.first->changes + "\n";
            body += "  Used as: " + join(e.names) + "\n";
        }
        out += section("Attribution required", body);
    }
    if (!statement.empty()) {
        std::string body;
        for (const auto& [key, sets] : statement) {
            body += key.first + ": " + join(sets) + " (statement of " + key.second + ", quoted in the manifest)\n";
        }
        out += section("Used under the author's statement", body);
    }
    if (!cc0.empty()) {
        std::string body;
        for (const auto& [source, names] : cc0) {
            body += source + ": " + join(names) + "\n";
        }
        out += section("CC0 1.0 (no attribution required; listed with thanks)", body);
    }
    return out;
}

std::optional<std::string> credits_for_tree(const std::filesystem::path& root, std::string* error) {
    std::vector<std::pair<std::string, std::filesystem::path>> manifests;
    std::error_code ec;
    for (auto it = std::filesystem::recursive_directory_iterator(root, ec); !ec && it != std::filesystem::recursive_directory_iterator();
         it.increment(ec)) {
        if (it->is_regular_file() && it->path().filename() == "manifest.toml") {
            std::error_code rel_ec;
            const std::filesystem::path rel = std::filesystem::relative(it->path(), root, rel_ec);
            manifests.emplace_back((rel_ec ? it->path() : rel).generic_string(), it->path());
        }
    }
    if (ec) {
        if (error != nullptr) {
            *error = root.generic_string() + ": " + ec.message();
        }
        return std::nullopt;
    }
    std::sort(manifests.begin(), manifests.end());
    std::vector<CreditAsset> all;
    for (const auto& [rel, path] : manifests) {
        std::ifstream in(path, std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::string why;
        std::optional<std::vector<CreditAsset>> assets = credit_assets(text, &why);
        if (!assets) {
            if (error != nullptr) {
                *error = rel + ": " + why;
            }
            return std::nullopt;
        }
        all.insert(all.end(), assets->begin(), assets->end());
    }
    return credits_text(all);
}

}  // namespace unmapped::terrain
