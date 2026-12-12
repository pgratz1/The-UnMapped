// The data of FA-04 (spec docs/specs/fa-04-knightly-orders.md 11.3, 11.4):
// definition history.orders and the culture fields naming.order_forms,
// order_holy_forms and order_seat_forms.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "data/text.hpp"
#include "worldgen/data/content.hpp"
#include "worldgen/data/schema.hpp"

namespace worldgen::data {

namespace {

using detail::int_text;

constexpr bool is_ascii_letter(char c) noexcept {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

// FA-03 10.2's grammar (as kinds_guilds.cpp): ASCII letters, single spaces,
// ' and -, and the slots of `slots` (each at most once); no leading or
// trailing space; at least one letter.
bool valid_slot_form(std::string_view text, std::span<const std::string_view> slots) noexcept {
    if (text.empty() || text.front() == ' ' || text.back() == ' ') {
        return false;
    }
    std::array<std::size_t, 3> seen{};
    bool letter = false;
    std::size_t i = 0;
    while (i < text.size()) {
        const char c = text[i];
        if (c == '{') {
            bool matched = false;
            for (std::size_t k = 0; k < slots.size() && k < seen.size(); ++k) {
                if (text.substr(i, slots[k].size()) == slots[k]) {
                    ++seen[k];
                    i += slots[k].size();
                    matched = true;
                    break;
                }
            }
            if (!matched) {
                return false;
            }
            continue;
        }
        if (c == ' ') {
            if (i + 1 < text.size() && text[i + 1] == ' ') {
                return false;
            }
        } else if (is_ascii_letter(c)) {
            letter = true;
        } else if (c != '\'' && c != '-') {
            return false;
        }
        ++i;
    }
    return letter && std::all_of(seen.begin(), seen.end(), [](std::size_t n) { return n <= 1; });
}

constexpr std::array<std::string_view, 2> ORDER_SLOTS = {"{emblem}", "{place}"};
constexpr std::array<std::string_view, 3> HOLY_SLOTS = {"{emblem}", "{place}", "{god}"};

bool is_valid_order_form(std::string_view text) noexcept {
    return valid_slot_form(text, ORDER_SLOTS);
}

bool is_valid_holy_form(std::string_view text) noexcept {
    return valid_slot_form(text, HOLY_SLOTS);
}

bool is_valid_emblem(std::string_view text) noexcept {
    return valid_slot_form(text, std::span<const std::string_view>());
}

StringGrammar emblem_grammar() noexcept {
    return StringGrammar{"an emblem (letters, spaces, ' and -)", &is_valid_emblem};
}

bool has_slot(std::string_view form, std::string_view slot) noexcept {
    return form.find(slot) != std::string_view::npos;
}

Schema charge_record(const Type& type) {
    std::vector<Field> fields;
    for (const std::string_view w : order_charge_words()) {
        fields.push_back(Field::required(std::string(w), type));
    }
    return Schema(std::move(fields));
}

// The first form of `field` (a list of strings) without `slot`, or nullopt.
std::optional<std::string> first_without(const Record& r, std::string_view field, std::string_view slot) {
    for (const Value& v : r.get_array(field)) {
        if (!has_slot(v.as_string(), slot)) {
            return v.as_string();
        }
    }
    return std::nullopt;
}

// 11.4: the culture fields' checks, one message per form.
std::vector<KindCheckFailure> check_culture_order_forms(std::span<const Definition> defs, std::string_view field,
                                                        std::string_view slot, std::string_view what) {
    std::vector<KindCheckFailure> out;
    for (std::size_t i = 0; i < defs.size(); ++i) {
        const Value* naming = defs[i].record.find("naming");
        const Value* list = naming != nullptr ? naming->as_record().find(field) : nullptr;
        if (list == nullptr) {
            continue;
        }
        for (const Value& v : list->as_array()) {
            if (!has_slot(v.as_string(), slot)) {
                out.push_back(KindCheckFailure{i, "culture " + defs[i].id + " " + std::string(what) + " \"" +
                                                      v.as_string() + "\" has no " + std::string(slot)});
            }
        }
    }
    return out;
}

}  // namespace

std::span<const std::string_view> order_charge_words() noexcept {
    static constexpr std::array<std::string_view, 6> WORDS = {"border", "pass", "holy", "horror", "relic", "hunt"};
    return WORDS;
}

std::span<const std::string_view> order_founder_words() noexcept {
    static constexpr std::array<std::string_view, 3> WORDS = {"ruler", "hero", "champion"};
    return WORDS;
}

StringGrammar order_form_grammar() noexcept {
    return StringGrammar{"an order form (letters, spaces, ' and -, with at most one each of {emblem} and {place})",
                         &is_valid_order_form};
}

StringGrammar order_holy_form_grammar() noexcept {
    return StringGrammar{
        "a holy order form (letters, spaces, ' and -, with at most one each of {emblem}, {place} and {god})",
        &is_valid_holy_form};
}

std::vector<KindCheck> culture_order_kind_checks() {
    std::vector<KindCheck> out;
    out.push_back(KindCheck{"order_form_emblem", [](std::span<const Definition> d) {
                                return check_culture_order_forms(d, "order_forms", "{emblem}", "order form");
                            }});
    out.push_back(KindCheck{"order_holy_form_god", [](std::span<const Definition> d) {
                                return check_culture_order_forms(d, "order_holy_forms", "{god}", "order holy form");
                            }});
    out.push_back(KindCheck{"order_seat_form_emblem", [](std::span<const Definition> d) {
                                return check_culture_order_forms(d, "order_seat_forms", "{emblem}", "order seat form");
                            }});
    return out;
}

Schema history_orders_schema() {
    // FA-04 11.3, in the table's order.
    const auto i = [](std::string_view name, std::int64_t min, std::int64_t max) {
        return Field::required(std::string(name), Type::integer(min, max));
    };
    const auto forms = [](std::string_view name, StringGrammar g) {
        return Field::required(std::string(name), Type::array(Type::string(48, g), 1, 9));
    };
    std::vector<Field> fields{
        i("enabled", 0, 1),
        i("open_permille", 0, 1000),
        i("close_permille", 0, 1000),
        i("great_war_battles", 1, 1000),
        i("great_war_years", 1, 10000),
        Field::required("found_permille", Type::record(charge_record(Type::integer(0, 1000)))),
        Field::required("founders", Type::record(charge_record(Type::array(Type::string(16), 1, 3)))),
        i("realm_orders_max", 1, 8),
        i("world_orders_max", 1, 12),   // P6-01 4: at most the `order` role's 12
        i("seat_spacing", 0, 200),
        Field::required("fate", Type::record(Schema(std::vector<Field>{i("watch", 0, 1000), i("exile", 0, 1000),
                                                                       i("end", 0, 1000)}))),
        i("master_permille", 0, 1000),
        i("chapter_permille", 0, 1000),
        i("chapter_max", 0, 16),
        i("battle_permille", 0, 500),  // FA-04a 7.1
        i("seat_battle_permille", 0, 500),
        i("master_battle_permille", 0, 500),
        i("side_battle_max", 0, 1000),
        i("late_window", 0, 1),     // FA-05 10 (C1)
        i("hunt_seat_only", 0, 1),  // FA-05 11 (C2)
        Field::required("emblems", Type::record(charge_record(Type::array(Type::string(32, emblem_grammar()), 4, 32)))),
        forms("default_forms", order_form_grammar()),
        forms("default_holy_forms", order_holy_form_grammar()),
        forms("default_seat_forms", order_form_grammar()),
    };
    std::vector<Check> checks{
        Check{"orders_window",
              [](const Record& r) -> std::optional<std::string> {
                  const std::int64_t a = r.get_int("open_permille");
                  const std::int64_t b = r.get_int("close_permille");
                  if (a < b) {
                      return std::nullopt;
                  }
                  return "orders open_permille " + int_text(a) + " is not below close_permille " + int_text(b);
              }},
        Check{"orders_founder",
              [](const Record& r) -> std::optional<std::string> {
                  const Record& f = r.get_record("founders");
                  const std::span<const std::string_view> known = order_founder_words();
                  for (const std::string_view charge : order_charge_words()) {
                      std::set<std::string> seen;
                      for (const Value& v : f.get_array(charge)) {
                          const std::string& w = v.as_string();
                          // FA-04 r2 11.3: a hunt order is founded by its slayer only, never a ruler.
                          if (std::find(known.begin(), known.end(), w) == known.end() || !seen.insert(w).second ||
                              (charge == "hunt" && w == "ruler")) {
                              return "orders founders " + std::string(charge) + " word " + w + " is unknown";
                          }
                      }
                  }
                  return std::nullopt;
              }},
        Check{"orders_form_emblem",
              [](const Record& r) -> std::optional<std::string> {
                  for (const std::string_view field : {std::string_view("default_forms"),
                                                       std::string_view("default_seat_forms")}) {
                      if (std::optional<std::string> f = first_without(r, field, "{emblem}")) {
                          return "orders default form \"" + *f + "\" has no {emblem}";
                      }
                  }
                  return std::nullopt;
              }},
        Check{"orders_form_god",
              [](const Record& r) -> std::optional<std::string> {
                  if (std::optional<std::string> f = first_without(r, "default_holy_forms", "{god}")) {
                      return "orders default holy form \"" + *f + "\" has no {god}";
                  }
                  return std::nullopt;
              }},
        Check{"orders_fate",
              [](const Record& r) -> std::optional<std::string> {
                  if (r.get_int("enabled") == 1 && r.get_record("fate").get_int("end") == 0) {
                      return std::string("orders fate end is 0");
                  }
                  return std::nullopt;
              }},
    };
    return Schema(std::move(fields), std::move(checks));
}

}  // namespace worldgen::data
