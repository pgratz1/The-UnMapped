// The names of the knightly orders and their seats (spec
// docs/specs/fa-04-knightly-orders.md 4.6): forms with the slots {emblem},
// {place} and {god}, keyed draws of streams 154 and 155, the world's name
// registry and the name filter; the loop, the word-repeat test, the " of " /
// " at " fallback and the Roman numerals of FA-03 4.6 with FA-03a 1.6 item 2
// (as guilds_names.cpp, reading F-I8).

#include <array>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "conflict_internal.hpp"
#include "worldgen/history/names.hpp"
#include "worldgen/history/orders.hpp"
#include "worldgen/history/peoples.hpp"
#include "worldgen/history/renaming.hpp"

namespace worldgen::history {

using namespace conflict_detail;

namespace {

constexpr std::size_t NAME = 1, SEAT_NAME = 2;  // OrderStream indexes of orders.cpp

char lower(char c) noexcept {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

// The words of a name (split at spaces), each its ASCII letters in lower case.
std::vector<std::string> letter_words(std::string_view name) {
    std::vector<std::string> out;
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
        out.push_back(std::move(letters));
        if (j == std::string_view::npos) {
            break;
        }
        i = j + 1;
    }
    return out;
}

// FA-03 4.6: a word of four letters or more appearing twice.
bool repeats_word(std::string_view name) {
    std::vector<std::string> seen;
    for (std::string& w : letter_words(name)) {
        if (w.size() < 4) {
            continue;
        }
        for (const std::string& o : seen) {
            if (o == w) {
                return true;
            }
        }
        seen.push_back(std::move(w));
    }
    return false;
}

bool holds_of(std::string_view name) {
    for (const std::string& w : letter_words(name)) {
        if (w == "of") {
            return true;
        }
    }
    return false;
}

// " of " + place appended to a filled name, " at " when it already holds "of" (FA-03a 1.6 item 2).
RenamedName with_of(const RenamedName& base, std::string_view place) {
    RenamedName out = base;
    out.joins.push_back(out.name.size());
    out.name += holds_of(base.name) ? " at " : " of ";
    out.joins.push_back(out.name.size());
    out.name += std::string(place);
    return out;
}

// The fallback of FA-03 F-I8 over the attempts in order; the chosen name is
// added to the registry. The index of the attempt and the name, or nullopt.
std::optional<std::pair<std::size_t, std::string>> fallback(NameRegistry& registry, const NameFilter& filter,
                                                            const std::vector<std::pair<RenamedName, std::string>>& attempts,
                                                            const std::string& place) {
    const auto clean = [&](const RenamedName& n) {
        return !name_filtered_at_joins(filter, n.name, n.joins) && !repeats_word(n.name);
    };
    std::optional<std::size_t> base;
    for (std::size_t i = 0; i < attempts.size(); ++i) {
        const RenamedName n = with_of(attempts[i].first, place);
        if (!clean(n)) {
            continue;
        }
        if (!registry.contains(n.name)) {
            registry.add(n.name);
            return std::make_pair(i, n.name);
        }
        if (!base) {
            base = i;
        }
    }
    if (attempts.empty()) {
        return std::nullopt;
    }
    const std::size_t i = base.value_or(0);
    const std::string stem = with_of(attempts[i].first, place).name;
    for (std::uint64_t k = 2; k <= 100; ++k) {
        std::string name = stem + " " + roman(k);
        if (!registry.contains(name)) {
            registry.add(name);
            return std::make_pair(i, std::move(name));
        }
    }
    return std::nullopt;
}

}  // namespace

// {place}: the seat's settlement name, or for a wild seat the region's name now.
std::string OrdersSubsystem::place_name(const StepContext& ctx, const Place& p) const {
    if (p.settlement != 0) {
        return ctx.state().settlement(p.settlement).name;
    }
    if (renaming_ != nullptr) {
        return renaming_->name_now(ctx, p.region);
    }
    return ctx.inputs().regions[static_cast<std::size_t>(p.region - 1)].name;
}

OrdersSubsystem::NameResult OrdersSubsystem::order_name(const StepContext& ctx, std::int64_t o, std::int64_t charge,
                                                        std::int64_t culture, std::int64_t god,
                                                        const std::string& place) {
    const bool holy = charge == HOLY_ORDER;
    const std::vector<std::string>* forms = holy ? &tuning_.default_holy_forms : &tuning_.default_forms;
    if (const auto c = culture_forms_.find(culture); c != culture_forms_.end()) {
        const OrderCultureForms& f = forms_[c->second];
        const std::vector<std::string>& own = holy ? f.holy_forms : f.forms;
        if (!own.empty()) {
            forms = &own;
        }
    }
    const std::vector<std::string>& emblems = tuning_.emblems[static_cast<std::size_t>(charge - 1)];
    const std::string fatal = "history: orders: no name for order " + int_text(o);
    if (forms->empty() || emblems.empty()) {
        fail(fatal);
    }
    std::string god_name;
    if (holy) {
        for (const db::GodRow& g : ctx.inputs().gods) {
            if (g.id == god) {
                god_name = g.name;
            }
        }
    }
    NameRegistry& registry = peoples_.mutable_name_registry();
    const auto acceptable = [&](const RenamedName& n) {
        return !registry.contains(n.name) && !name_filtered_at_joins(peoples_.name_filter(), n.name, n.joins) &&
               !repeats_word(n.name);
    };
    // FA-04a 3.6: attempts 0 to 15 also reject an emblem of any earlier order of the world; attempts 16 to 31
    // are the built loop (reading I-1 of fa-04a-impl-notes: the fallback runs over attempts 16 to 31).
    std::set<std::string> used;
    for (const auto& [id, ord] : orders_) {
        (void)id;
        used.insert(ord.emblem);
    }
    std::vector<std::pair<RenamedName, std::string>> attempts;  // (name, emblem), attempt order
    for (std::uint64_t t = 0; t < 32; ++t) {
        const std::uint64_t fi = ctx.draw(keys_[NAME], word(o), t, 0) % forms->size();
        const std::uint64_t ei = ctx.draw(keys_[NAME], word(o), t, 1) % emblems.size();
        const std::string& emblem = emblems[static_cast<std::size_t>(ei)];
        if (t < 16 && used.count(emblem) != 0) {
            continue;
        }
        const std::array<SlotValue, 3> slots = {SlotValue{"{emblem}", emblem}, SlotValue{"{place}", place},
                                                SlotValue{"{god}", god_name}};
        RenamedName n = fill_slots((*forms)[static_cast<std::size_t>(fi)], slots);
        if (acceptable(n)) {
            registry.add(n.name);
            return NameResult{std::move(n.name), emblem};
        }
        if (t >= 16) {
            attempts.emplace_back(std::move(n), emblem);
        }
    }
    if (std::optional<std::pair<std::size_t, std::string>> r =
            fallback(registry, peoples_.name_filter(), attempts, place)) {
        return NameResult{std::move(r->second), attempts[r->first].second};
    }
    fail(fatal);
}

std::string OrdersSubsystem::seat_name(const StepContext& ctx, std::int64_t h, std::int64_t culture,
                                       const std::string& emblem, const std::string& place) {
    const std::vector<std::string>* forms = &tuning_.default_seat_forms;
    if (const auto c = culture_forms_.find(culture); c != culture_forms_.end() && !forms_[c->second].seat_forms.empty()) {
        forms = &forms_[c->second].seat_forms;
    }
    const std::string fatal = "history: orders: no name for seat " + int_text(h);
    if (forms->empty()) {
        fail(fatal);
    }
    NameRegistry& registry = peoples_.mutable_name_registry();
    const auto acceptable = [&](const RenamedName& n) {
        return !registry.contains(n.name) && !name_filtered_at_joins(peoples_.name_filter(), n.name, n.joins) &&
               !repeats_word(n.name);
    };
    const std::array<SlotValue, 2> slots = {SlotValue{"{emblem}", emblem}, SlotValue{"{place}", place}};
    std::vector<std::pair<RenamedName, std::string>> attempts;
    for (std::uint64_t t = 0; t < 16; ++t) {
        const std::uint64_t fi = ctx.draw(keys_[SEAT_NAME], word(h), t, 0) % forms->size();
        RenamedName n = fill_slots((*forms)[static_cast<std::size_t>(fi)], slots);
        if (acceptable(n)) {
            registry.add(n.name);
            return std::move(n.name);
        }
        attempts.emplace_back(std::move(n), std::string());
    }
    if (std::optional<std::pair<std::size_t, std::string>> r =
            fallback(registry, peoples_.name_filter(), attempts, place)) {
        return std::move(r->second);
    }
    fail(fatal);
}

}  // namespace worldgen::history
