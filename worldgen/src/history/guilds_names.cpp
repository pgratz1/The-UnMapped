// The names of the guilds and their houses (spec docs/specs/fa-03-guilds.md
// 4.6): forms with the slots {emblem}, {place} and {founder}, keyed draws of
// streams 145 and 146, the world's name registry and the name filter; the
// fallback's joiner of FA-03a 1.6.

#include <array>
#include <optional>
#include <utility>
#include <string>
#include <string_view>
#include <vector>

#include "conflict_internal.hpp"
#include "worldgen/history/figures.hpp"
#include "worldgen/history/guilds.hpp"
#include "worldgen/history/names.hpp"
#include "worldgen/history/peoples.hpp"
#include "worldgen/history/renaming.hpp"

namespace worldgen::history {

using namespace conflict_detail;

namespace {

constexpr std::size_t NAME = 2, HOUSE_NAME = 3;  // GuildStream indexes of guilds.cpp

char lower(char c) noexcept {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

// 4.6: a word (split at spaces) of four letters or more appearing twice,
// its letters compared case-insensitively.
bool repeats_word(std::string_view name) {
    std::vector<std::string> words;
    std::size_t i = 0;
    while (i <= name.size()) {
        const std::size_t j = name.find(' ', i);
        const std::string_view w = name.substr(i, j == std::string_view::npos ? std::string_view::npos : j - i);
        std::string letters;
        for (const char c : w) {
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
                letters.push_back(lower(c));
            }
        }
        if (letters.size() >= 4) {
            for (const std::string& o : words) {
                if (o == letters) {
                    return true;
                }
            }
            words.push_back(std::move(letters));
        }
        if (j == std::string_view::npos) {
            break;
        }
        i = j + 1;
    }
    return false;
}

// FA-03a 1.6 item 2: the name holds the word "of" (a run between spaces,
// its ASCII letters compared lower-case).
bool holds_of(std::string_view name) {
    std::size_t i = 0;
    while (i <= name.size()) {
        const std::size_t j = name.find(' ', i);
        const std::string_view w = name.substr(i, j == std::string_view::npos ? std::string_view::npos : j - i);
        std::string letters;
        for (const char c : w) {
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
                letters.push_back(lower(c));
            }
        }
        if (letters == "of") {
            return true;
        }
        if (j == std::string_view::npos) {
            break;
        }
        i = j + 1;
    }
    return false;
}

// " of " + place appended to a filled name, with the joins of the new parts;
// " at " when the name already holds "of" (FA-03a 1.6 item 2).
RenamedName with_of(const RenamedName& base, std::string_view place) {
    RenamedName out = base;
    out.joins.push_back(out.name.size());
    out.name += holds_of(base.name) ? " at " : " of ";
    out.joins.push_back(out.name.size());
    out.name += std::string(place);
    return out;
}

}  // namespace

// Reading F-I8: the fallback of 4.6, over the attempts in order: the first
// "<attempt> of <place>" that is new, passes the filter and repeats no
// word; failing that, the first such name that passes the filter and the
// word test (attempt 0's when none does) with the smallest Roman numeral
// >= II that makes it new (as P5-08's places). The index of the attempt, or
// std::nullopt; the name is in fallback_text_ and added to the registry.
std::optional<std::size_t> GuildsSubsystem::fallback_name(
    NameRegistry& registry, const std::vector<std::pair<RenamedName, std::string>>& attempts,
    const std::string& place) {
    const auto clean = [&](const RenamedName& n) {
        return !name_filtered_at_joins(peoples_.name_filter(), n.name, n.joins) && !repeats_word(n.name);
    };
    std::optional<std::size_t> base;
    for (std::size_t i = 0; i < attempts.size(); ++i) {
        const RenamedName n = with_of(attempts[i].first, place);
        if (!clean(n)) {
            continue;
        }
        if (!registry.contains(n.name)) {
            registry.add(n.name);
            fallback_text_ = n.name;
            return i;
        }
        if (!base) {
            base = i;
        }
    }
    const std::size_t i = base.value_or(0);
    if (attempts.empty()) {
        return std::nullopt;
    }
    const std::string stem = with_of(attempts[i].first, place).name;
    for (std::uint64_t k = 2; k <= 100; ++k) {
        std::string name = stem + " " + roman(k);
        if (!registry.contains(name)) {
            registry.add(name);
            fallback_text_ = std::move(name);
            return i;
        }
    }
    return std::nullopt;
}

GuildsSubsystem::NameResult GuildsSubsystem::guild_name(const StepContext& ctx, std::int64_t kind,
                                                        std::int64_t culture, std::int64_t place,
                                                        std::int64_t founder) {
    const GuildDef& d = def(kind);
    const std::vector<std::string>* forms = &d.forms;
    if (const auto c = culture_forms_.find(culture); c != culture_forms_.end()) {
        if (const auto f = c->second.find(d.key); f != c->second.end() && !f->second.empty()) {
            forms = &f->second;
        }
    }
    if (forms->empty() || d.emblems.empty()) {
        fail("history: guilds: no name for guild " + d.key);
    }
    NameRegistry& registry = peoples_.mutable_name_registry();
    const std::string place_name = ctx.state().settlement(place).name;
    const std::string founder_name(figures_ != nullptr ? figures_->figure_name(founder) : std::string_view());
    const auto acceptable = [&](const RenamedName& n) {
        return !registry.contains(n.name) && !name_filtered_at_joins(peoples_.name_filter(), n.name, n.joins) &&
               !repeats_word(n.name);
    };
    std::vector<std::pair<RenamedName, std::string>> attempts;  // (name, emblem), attempt order
    for (std::uint64_t t = 0; t < 16; ++t) {
        const std::uint64_t fi = ctx.draw(keys_[NAME], word(kind), t, 0) % forms->size();
        const std::uint64_t ei = ctx.draw(keys_[NAME], word(kind), t, 1) % d.emblems.size();
        const std::string& emblem = d.emblems[static_cast<std::size_t>(ei)];
        const std::array<SlotValue, 3> slots = {SlotValue{"{emblem}", emblem}, SlotValue{"{place}", place_name},
                                                SlotValue{"{founder}", founder_name}};
        RenamedName n = fill_slots((*forms)[static_cast<std::size_t>(fi)], slots);
        if (acceptable(n)) {
            registry.add(n.name);
            return NameResult{std::move(n.name), emblem};
        }
        attempts.emplace_back(std::move(n), emblem);
    }
    if (std::optional<std::size_t> i = fallback_name(registry, attempts, place_name)) {
        return NameResult{fallback_text_, attempts[*i].second};
    }
    fail("history: guilds: no name for guild " + d.key);
}

std::string GuildsSubsystem::house_name(const StepContext& ctx, const Guild& g, std::int64_t site,
                                        std::int64_t settlement) {
    const GuildDef& d = def(g.kind);
    if (d.house_forms.empty()) {
        fail("history: guilds: no name for the house of guild " + d.key);
    }
    NameRegistry& registry = peoples_.mutable_name_registry();
    const std::string place_name = ctx.state().settlement(settlement).name;
    const auto acceptable = [&](const RenamedName& n) {
        return !registry.contains(n.name) && !name_filtered_at_joins(peoples_.name_filter(), n.name, n.joins) &&
               !repeats_word(n.name);
    };
    const std::array<SlotValue, 2> slots = {SlotValue{"{emblem}", g.emblem}, SlotValue{"{place}", place_name}};
    std::vector<std::pair<RenamedName, std::string>> attempts;
    for (std::uint64_t t = 0; t < 16; ++t) {
        const std::uint64_t fi = ctx.draw(keys_[HOUSE_NAME], word(site), t, 0) % d.house_forms.size();
        RenamedName n = fill_slots(d.house_forms[static_cast<std::size_t>(fi)], slots);
        if (acceptable(n)) {
            registry.add(n.name);
            return std::move(n.name);
        }
        attempts.emplace_back(std::move(n), std::string());
    }
    if (fallback_name(registry, attempts, place_name)) {
        return fallback_text_;
    }
    fail("history: guilds: no name for the house of guild " + d.key);
}

}  // namespace worldgen::history
