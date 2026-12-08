// The data of FA-03 (spec docs/specs/fa-03-guilds.md 10.2 to 10.4): kind
// guild (guilds/), the culture field naming.guild_forms and definition
// history.guilds.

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

// ASCII letters, single spaces, ' and -, and the slots of `slots` (each at
// most once); no leading or trailing space; at least one letter.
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

constexpr std::array<std::string_view, 3> GUILD_SLOTS = {"{emblem}", "{place}", "{founder}"};
constexpr std::array<std::string_view, 2> HOUSE_SLOTS = {"{emblem}", "{place}"};

bool is_valid_guild_form(std::string_view text) noexcept {
    return valid_slot_form(text, GUILD_SLOTS);
}

bool is_valid_house_form(std::string_view text) noexcept {
    return valid_slot_form(text, HOUSE_SLOTS);
}

bool is_valid_emblem(std::string_view text) noexcept {
    return valid_slot_form(text, std::span<const std::string_view>());
}

StringGrammar guild_form_grammar() noexcept {
    return StringGrammar{"a guild form (letters, spaces, ' and -, with at most one each of {emblem}, {place} and {founder})",
                         &is_valid_guild_form};
}

StringGrammar house_form_grammar() noexcept {
    return StringGrammar{"a guild house form (letters, spaces, ' and -, with at most one each of {emblem} and {place})",
                         &is_valid_house_form};
}

StringGrammar emblem_grammar() noexcept {
    return StringGrammar{"an emblem (letters, spaces, ' and -)", &is_valid_emblem};
}

std::vector<KindCheckFailure> check_guilds_six(std::span<const Definition> defs) {
    std::set<std::int64_t> orders;
    for (const Definition& d : defs) {
        orders.insert(d.record.get_int("order"));
    }
    if (defs.size() != 6 || orders.size() != 6) {
        return {KindCheckFailure{std::nullopt, "guild definitions are not six with order 1 to 6"}};
    }
    return {};
}

std::vector<KindCheckFailure> check_guilds_sides(std::span<const Definition> defs) {
    std::int64_t bright = 0, dark = 0, both = 0;
    for (const Definition& d : defs) {
        const std::string& s = d.record.get_string("side");
        bright += s == "bright" ? 1 : 0;
        dark += s == "dark" ? 1 : 0;
        both += s == "both" ? 1 : 0;
    }
    if (bright != 2 || dark != 2 || both != 2) {
        return {KindCheckFailure{std::nullopt, "guild sides are not two bright, two dark and two both"}};
    }
    return {};
}

std::vector<KindCheckFailure> check_guild_window(std::span<const Definition> defs) {
    std::vector<KindCheckFailure> out;
    for (std::size_t i = 0; i < defs.size(); ++i) {
        const std::int64_t a = defs[i].record.get_int("open_permille");
        const std::int64_t b = defs[i].record.get_int("late_permille");
        if (a >= b) {
            out.push_back(KindCheckFailure{i, "guild " + defs[i].id + " open_permille " + int_text(a) +
                                                  " is not below late_permille " + int_text(b)});
        }
    }
    return out;
}

std::vector<KindCheckFailure> check_guild_founder(std::span<const Definition> defs) {
    std::vector<KindCheckFailure> out;
    for (std::size_t i = 0; i < defs.size(); ++i) {
        std::set<std::string> seen;
        for (const Value& v : defs[i].record.get_array("founders")) {
            const std::string& w = v.as_string();
            const auto words = guild_founder_words();
            const bool known = std::find(words.begin(), words.end(), w) != words.end();
            if (!known || !seen.insert(w).second) {
                out.push_back(KindCheckFailure{i, "guild " + defs[i].id + " founder " + w + " is unknown"});
                break;
            }
        }
    }
    return out;
}

// FA-03a 3.2: the words of occasions are the classes of 1.1, each at most once.
std::vector<KindCheckFailure> check_guild_occasion(std::span<const Definition> defs) {
    std::vector<KindCheckFailure> out;
    for (std::size_t i = 0; i < defs.size(); ++i) {
        std::set<std::string> seen;
        const Value* list = defs[i].record.find("occasions");
        if (list == nullptr) {
            continue;
        }
        for (const Value& v : list->as_array()) {
            const std::string& w = v.as_string();
            const auto words = guild_occasion_words();
            const bool known = std::find(words.begin(), words.end(), w) != words.end();
            if (!known || !seen.insert(w).second) {
                out.push_back(KindCheckFailure{i, "guild " + defs[i].id + " occasion " + w + " is unknown"});
                break;
            }
        }
    }
    return out;
}

bool has_emblem(std::string_view form) noexcept {
    return form.find("{emblem}") != std::string_view::npos;
}

// FA-03a 1.6 item 1, 3.2: every guild form and house form holds {emblem}.
std::vector<KindCheckFailure> check_guild_form_emblem(std::span<const Definition> defs) {
    std::vector<KindCheckFailure> out;
    for (std::size_t i = 0; i < defs.size(); ++i) {
        for (const std::string_view field : {std::string_view("forms"), std::string_view("house_forms")}) {
            for (const Value& v : defs[i].record.get_array(field)) {
                if (!has_emblem(v.as_string())) {
                    out.push_back(KindCheckFailure{i, "guild " + defs[i].id + " form \"" + v.as_string() +
                                                          "\" has no {emblem}"});
                }
            }
        }
    }
    return out;
}

// FA-03a 3.2: the culture field naming.guild_forms follows the same check.
std::vector<KindCheckFailure> check_culture_guild_form_emblem(std::span<const Definition> defs) {
    std::vector<KindCheckFailure> out;
    for (std::size_t i = 0; i < defs.size(); ++i) {
        const Value* naming = defs[i].record.find("naming");
        const Value* gf = naming != nullptr ? naming->as_record().find("guild_forms") : nullptr;
        if (gf == nullptr) {
            continue;
        }
        const Record& r = gf->as_record();
        for (std::size_t k = 0; k < r.size(); ++k) {
            for (const Value& v : r.value_at(k).as_array()) {
                if (!has_emblem(v.as_string())) {
                    out.push_back(KindCheckFailure{i, "culture " + defs[i].id + " guild form \"" + v.as_string() +
                                                          "\" has no {emblem}"});
                }
            }
        }
    }
    return out;
}

}  // namespace

std::span<const std::string_view> guild_occasion_words() noexcept {
    static constexpr std::array<std::string_view, 8> WORDS = {"war_end",       "fallen_city", "pestilence",
                                                              "monsters",      "cult_put_down", "trade",
                                                              "dark_reign",    "throne_disputed"};
    return WORDS;
}

std::span<const std::string_view> guild_founder_words() noexcept {
    static constexpr std::array<std::string_view, 8> WORDS = {
        "general", "hero", "tower_caster", "exiled_claimant", "exile", "forsworn", "butcher", "deed_exile"};
    return WORDS;
}

std::span<const std::string_view> guild_form_keys() noexcept {
    static constexpr std::array<std::string_view, 6> KEYS = {"company", "college", "warband",
                                                             "coven",   "thieves", "assassins"};
    return KEYS;
}

Schema guild_schema() {
    std::vector<Field> fields{
        Field::required("order", Type::integer(1, 6)),
        Field::required("title", Type::string(48)),
        Field::required("noun", Type::string(32)),
        Field::required("side", Type::enumeration({"bright", "dark", "both"})),
        Field::required("work", Type::string(128)),
        Field::required("hidden", Type::integer(0, 1)),
        Field::required("founders", Type::array(Type::string(32), 1, 4)),
        Field::required("founder_ages", Type::enumeration({"general", "hero", "caster"})),
        Field::required("min_kind", Type::integer(1, 5)),
        Field::required("open_permille", Type::integer(0, 1000)),
        Field::required("late_permille", Type::integer(0, 1000)),
        Field::required("forms", Type::array(Type::string(48, guild_form_grammar()), 1, 9)),
        Field::required("emblems", Type::array(Type::string(32, emblem_grammar()), 4, 32)),
        Field::required("house_forms", Type::array(Type::string(48, house_form_grammar()), 1, 9)),
        // FA-03a 3.2 (generator 0.38.0): the occasion classes, absent or empty none.
        Field::optional("occasions", Type::array(Type::string(32), 0, 8), Value::array({})),
    };
    return Schema(std::move(fields));
}

std::vector<KindCheck> guild_kind_checks() {
    std::vector<KindCheck> out;
    out.push_back(KindCheck{"guilds_six", [](std::span<const Definition> d) { return check_guilds_six(d); }});
    out.push_back(KindCheck{"guilds_sides", [](std::span<const Definition> d) { return check_guilds_sides(d); }});
    out.push_back(KindCheck{"guild_window", [](std::span<const Definition> d) { return check_guild_window(d); }});
    out.push_back(KindCheck{"guild_founder", [](std::span<const Definition> d) { return check_guild_founder(d); }});
    out.push_back(KindCheck{"guild_occasion", [](std::span<const Definition> d) { return check_guild_occasion(d); }});
    out.push_back(
        KindCheck{"guild_form_emblem", [](std::span<const Definition> d) { return check_guild_form_emblem(d); }});
    return out;
}

std::vector<KindCheck> culture_guild_kind_checks() {
    std::vector<KindCheck> out;
    out.push_back(KindCheck{"guild_form_emblem",
                            [](std::span<const Definition> d) { return check_culture_guild_form_emblem(d); }});
    return out;
}

Schema culture_guild_forms_schema() {
    std::vector<Field> fields;
    for (const std::string_view k : guild_form_keys()) {
        fields.push_back(Field::optional(std::string(k), Type::array(Type::string(48, guild_form_grammar()), 0, 9),
                                         Value::array({})));
    }
    return Schema(std::move(fields));
}

Value culture_guild_forms_default() {
    Record r;
    for (const std::string_view k : guild_form_keys()) {
        r.add(std::string(k), Value::array({}));
    }
    return Value::record(std::move(r));
}

Schema history_guilds_schema() {
    // FA-03 10.4, in the table's order.
    const auto i = [](std::string_view name, std::int64_t min, std::int64_t max) {
        return Field::required(std::string(name), Type::integer(min, max));
    };
    std::vector<Field> fields{
        i("enabled", 0, 1),
        i("found_permille", 0, 1000),
        i("founder_skill_min", 0, 1000000),
        i("founder_battles_min", 0, 1000),
        i("founder_slain_min", 0, 1000),
        i("grow_permille", 0, 1000),
        i("realm_chapters_max", 1, 16),
        i("reopen_years", 0, 10000),
        i("spread_permille", 0, 1000),
        i("spread_step_max", 1, 16),
        i("word_permille", 0, 1000),
        i("word_years", 0, 10000),
        Field::required("drive_motive_permille",
                        Type::record(Schema(std::vector<Field>{i("just", 0, 4000), i("dark", 0, 4000),
                                                               i("war", 0, 4000)}))),
        i("return_years", 0, 10000),
        // FA-03a 3.1 (generator 0.38.0): drive_permille is replaced by
        // drive_ppm; the new fields are optional, absent 0.
        Field::optional("drive_ppm", Type::integer(0, 1000000), Value::integer(0)),
        Field::optional("record_span_permille", Type::integer(0, 1000), Value::integer(0)),
        Field::optional("record_margin_years", Type::integer(0, 1000), Value::integer(0)),
        Field::optional("occasion_years", Type::integer(0, 1000), Value::integer(0)),
        Field::optional("return_permille", Type::integer(0, 1000), Value::integer(0)),
    };
    std::vector<Check> checks{
        Check{"guilds_spread",
              [](const Record& r) -> std::optional<std::string> {
                  const std::int64_t a = r.get_int("spread_permille");
                  const std::int64_t b = r.get_int("word_permille");
                  if (a >= b) {
                      return std::nullopt;
                  }
                  return "spread_permille " + int_text(a) + " is below word_permille " + int_text(b);
              }},
    };
    return Schema(std::move(fields), std::move(checks));
}

}  // namespace worldgen::data
