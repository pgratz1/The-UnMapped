// P6-07 8 (generator 0.51.0): the data kind quest_hook (one file per compiled
// template, quest_hooks/<key>.toml) with its kind check, and the tuning
// definition derive.hooks.

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "data/text.hpp"
#include "worldgen/data/content.hpp"
#include "worldgen/data/schema.hpp"
#include "worldgen/derive/hooks.hpp"

namespace worldgen::data {

namespace {

bool is_hook_title(std::string_view text) noexcept {
    return derive::hook_title_valid(text);
}

// 8.1: the template catalogue against the definitions (ascending id): an
// unknown template, a number that differs from the compiled one, a number
// used twice, then (against the directory) each compiled template without a
// file. Every message is "quest_hook <id>: ...".
std::vector<KindCheckFailure> check_catalogue(std::span<const Definition> defs) {
    std::vector<KindCheckFailure> out;
    std::map<std::int64_t, std::string> numbers;
    std::set<std::string_view> present;
    for (std::size_t i = 0; i < defs.size(); ++i) {
        const Definition& d = defs[i];
        const std::int64_t n = d.record.get_int("number");
        const derive::HookTemplate* t = derive::hook_template(d.id);
        if (t == nullptr) {
            out.push_back(KindCheckFailure{i, "quest_hook " + d.id + ": unknown template"});
        } else {
            present.insert(t->key);
            if (n != t->number) {
                out.push_back(KindCheckFailure{i, "quest_hook " + d.id + ": number " + detail::int_text(n) +
                                                      " differs from the compiled number " +
                                                      detail::int_text(t->number)});
            }
        }
        const auto [it, fresh] = numbers.emplace(n, d.id);
        if (!fresh) {
            out.push_back(KindCheckFailure{i, "quest_hook " + d.id + ": number " + detail::int_text(n) +
                                                  " is also the number of " + it->second});
        }
    }
    for (const derive::HookTemplate& t : derive::hook_templates()) {
        if (present.count(t.key) == 0) {
            out.push_back(KindCheckFailure{std::nullopt, "quest_hook " + std::string(t.key) + ": template " +
                                                             std::string(t.key) + " has no data"});
        }
    }
    return out;
}

}  // namespace

Schema quest_hook_schema() {
    std::vector<Field> fields;
    fields.push_back(Field::required("number", Type::integer(1, 64)));
    fields.push_back(Field::required(
        "title", Type::string(48, StringGrammar{"a title of 1 to 48 printable ASCII bytes", &is_hook_title})));
    fields.push_back(Field::required("form", Type::enumeration({"recover", "clear", "find", "deliver"})));
    fields.push_back(Field::required("cap", Type::integer(0, 1000)));
    return Schema(std::move(fields), {});
}

std::vector<KindCheck> quest_hook_kind_checks() {
    return {KindCheck{"quest_hook_catalogue", [](std::span<const Definition> d) { return check_catalogue(d); }}};
}

// 8.2: definition derive.hooks, fifteen fields in the table's order, each optional
// with the shipped value as its default (P6-07b 7.2: the five late fields 0); no cross-field check.
Schema derive_hooks_schema() {
    std::vector<Field> fields;
    const derive::HooksTuning shipped{};
    for (const derive::HooksField& f : derive::hooks_fields()) {
        // P6-07b 7.2: the five late fields read 0 when absent (the 0.51.0 rules).
        fields.push_back(Field::optional(std::string(f.name), Type::integer(f.min, f.max),
                                         Value::integer(f.late ? 0 : shipped.*(f.member))));
    }
    return Schema(std::move(fields), {});
}

}  // namespace worldgen::data
