// The names of the guilds and their houses (spec docs/specs/fa-03-guilds.md
// 4.6): forms with the slots {emblem}, {place} and {founder}, keyed draws of
// streams 145 and 146, the world's name registry and the name filter.

#include <array>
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

// " of " + place appended to a filled name, with the joins of the new parts.
RenamedName with_of(const RenamedName& base, std::string_view place) {
    RenamedName out = base;
    out.joins.push_back(out.name.size());
    out.name += " of ";
    out.joins.push_back(out.name.size());
    out.name += std::string(place);
    return out;
}

}  // namespace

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
    RenamedName first;
    std::string first_emblem;
    for (std::uint64_t t = 0; t < 16; ++t) {
        const std::uint64_t fi = ctx.draw(keys_[NAME], word(kind), t, 0) % forms->size();
        const std::uint64_t ei = ctx.draw(keys_[NAME], word(kind), t, 1) % d.emblems.size();
        const std::string& emblem = d.emblems[static_cast<std::size_t>(ei)];
        const std::array<SlotValue, 3> slots = {SlotValue{"{emblem}", emblem}, SlotValue{"{place}", place_name},
                                                SlotValue{"{founder}", founder_name}};
        RenamedName n = fill_slots((*forms)[static_cast<std::size_t>(fi)], slots);
        if (t == 0) {
            first = n;
            first_emblem = emblem;
        }
        if (acceptable(n)) {
            registry.add(n.name);
            return NameResult{std::move(n.name), emblem};
        }
    }
    const RenamedName fallback = with_of(first, place_name);
    if (acceptable(fallback)) {
        registry.add(fallback.name);
        return NameResult{fallback.name, first_emblem};
    }
    // Reading F-I8: rather than stop the world, the fallback takes the
    // smallest Roman numeral >= II that makes it new (as P5-08's places).
    for (std::uint64_t k = 2; k <= 100; ++k) {
        const std::string name = fallback.name + " " + roman(k);
        if (!registry.contains(name)) {
            registry.add(name);
            return NameResult{name, first_emblem};
        }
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
    RenamedName first;
    for (std::uint64_t t = 0; t < 16; ++t) {
        const std::uint64_t fi = ctx.draw(keys_[HOUSE_NAME], word(site), t, 0) % d.house_forms.size();
        RenamedName n = fill_slots(d.house_forms[static_cast<std::size_t>(fi)], slots);
        if (t == 0) {
            first = n;
        }
        if (acceptable(n)) {
            registry.add(n.name);
            return std::move(n.name);
        }
    }
    const RenamedName fallback = with_of(first, place_name);
    if (acceptable(fallback)) {
        registry.add(fallback.name);
        return fallback.name;
    }
    for (std::uint64_t k = 2; k <= 100; ++k) {  // reading F-I8
        const std::string name = fallback.name + " " + roman(k);
        if (!registry.contains(name)) {
            registry.add(name);
            return name;
        }
    }
    fail("history: guilds: no name for the house of guild " + d.key);
}

}  // namespace worldgen::history
