#pragma once

// P6-07 11: the readers of the placed chronicles and the quest hooks
// (ChronicleIndex, HookIndex), their words, and the world report's blocks
// [chronicles] and [quest_hooks] (13). Sorted vectors with binary search; no
// unordered container.

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "worldgen/db/reader.hpp"
#include "worldgen/db/result.hpp"

namespace worldgen::history {
struct LoadedHistory;
}

namespace worldgen::inspect {

class SiteIndex;
class RoadIndex;
class SpellbookIndex;

struct ChronicleEntry {
    std::int64_t id = 0;
    int kind = 0, subject_type = 0;
    std::int64_t subject = 0, from_year = 0, to_year = 0, events = 0;
    int state = 0;
    std::int64_t site = 0, settlement = 0, from_site = 0, event = 0;
    friend bool operator==(const ChronicleEntry&, const ChronicleEntry&) = default;
};

struct HookParam {
    std::string key;
    int type = 0;
    std::int64_t value = 0;
    friend bool operator==(const HookParam&, const HookParam&) = default;
};

struct HookEntry {
    std::int64_t id = 0;
    int templ = 0;
    int giver_type = 0;
    std::int64_t giver_id = 0;
    int target_type = 0;
    std::int64_t target_id = 0, site = 0, settlement = 0, region = 0, x = 0, y = 0, year = 0, event = 0;
    bool fallback = false, floor = false;
    std::vector<HookParam> params;
    friend bool operator==(const HookEntry&, const HookEntry&) = default;
};

struct TemplateEntry {
    int id = 0;
    std::string key, title, form;
    int cls = 0, target_type = 0, cap = 0;
    friend bool operator==(const TemplateEntry&, const TemplateEntry&) = default;
};

class ChronicleIndex {
public:
    // Reads chronicle and the meta keys of 9.3 (C1: meta_value_invalid,
    // "meta: <key> is missing or not valid"), then C0 and C2 to C6
    // (corrupt_layer). history and sites may be null only when the table is empty.
    [[nodiscard]] static db::Result<ChronicleIndex> load(const db::WorldReader& world,
                                                         const history::LoadedHistory* history,
                                                         const SiteIndex* sites);
    // A test seam: rows already checked; ran() is true.
    [[nodiscard]] static ChronicleIndex from_rows(std::vector<ChronicleEntry> rows);

    [[nodiscard]] const std::vector<ChronicleEntry>& rows() const noexcept { return rows_; }  // ascending id
    [[nodiscard]] const ChronicleEntry* of_subject(int kind, std::int64_t subject) const;
    [[nodiscard]] std::vector<const ChronicleEntry*> at_site(std::int64_t site) const;     // ascending id
    [[nodiscard]] std::vector<const ChronicleEntry*> at_settlement(std::int64_t s) const;  // site 0 rows
    [[nodiscard]] bool ran() const noexcept { return ran_; }

private:
    using Key = std::tuple<std::int64_t, std::int64_t, std::size_t>;  // (key, id, row index)
    std::vector<ChronicleEntry> rows_;
    std::vector<Key> by_site_, by_settlement_;
    bool ran_ = false;
    void build();
    [[nodiscard]] std::vector<const ChronicleEntry*> range(const std::vector<Key>& keys, std::int64_t k) const;
};

class HookIndex {
public:
    // Runs ChronicleIndex::load first and returns its first error, then H0 to
    // H9 (H1: meta_value_invalid; the others corrupt_layer). The three indexes
    // may be null only when quest_hook is empty.
    [[nodiscard]] static db::Result<HookIndex> load(const db::WorldReader& world,
                                                    const history::LoadedHistory* history, const SiteIndex* sites,
                                                    const RoadIndex* roads, const SpellbookIndex* spellbooks);
    [[nodiscard]] static HookIndex from_rows(std::vector<TemplateEntry> templates, std::vector<HookEntry> rows,
                                             ChronicleIndex chronicles);

    [[nodiscard]] const std::vector<TemplateEntry>& templates() const noexcept { return templates_; }
    [[nodiscard]] const std::vector<HookEntry>& rows() const noexcept { return rows_; }
    [[nodiscard]] std::vector<const HookEntry*> of_template(int templ) const;
    // As giver, target or typed parameter (types 22 and 23 not indexed), ascending id.
    [[nodiscard]] std::vector<const HookEntry*> of_entity(int type, std::int64_t id) const;
    // The hooks that point at a site (2), ascending id.
    [[nodiscard]] std::vector<const HookEntry*> at_site(std::int64_t site) const;
    [[nodiscard]] const ChronicleIndex& chronicles() const noexcept { return chronicles_; }
    [[nodiscard]] bool ran() const noexcept { return ran_; }

private:
    using Key = std::tuple<std::int64_t, std::int64_t, std::int64_t, std::size_t>;  // (a, b, id, row index)
    std::vector<TemplateEntry> templates_;
    std::vector<HookEntry> rows_;
    ChronicleIndex chronicles_;
    std::vector<Key> by_entity_, by_site_;
    bool ran_ = false;
    void build();
};

[[nodiscard]] std::string_view chronicle_kind_word(int kind) noexcept;    // "", "annals", "roll of battles"
[[nodiscard]] std::string_view chronicle_state_word(int state) noexcept;  // "", "kept", "left", "plundered", "carried"
[[nodiscard]] std::string_view hook_class_word(int cls) noexcept;         // "", "ready", "tension", "prize talk"

// 13: the blocks [chronicles] and [quest_hooks] of the world report v10.
[[nodiscard]] db::Result<std::string> quest_hooks_section(const db::WorldReader& world);

}  // namespace worldgen::inspect
