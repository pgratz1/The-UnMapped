// P6-09b 13 (generator 0.62.0): the data kind matter (one file per compiled
// kind, matters/<key>.toml) with its kind check, and the tuning definition
// derive.matter.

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
#include "worldgen/derive/matter.hpp"

namespace worldgen::data {

namespace {

bool is_matter_label(std::string_view text) noexcept {
    return derive::matter_label_valid(text);
}

// 13.1: the kind catalogue against the definitions (ascending id); every
// message is "matter <id>: ...". Per definition, in this order: an unknown
// kind; a number that differs from the compiled one; a floor kind disabled;
// each form's braces, placeholders and '|'; the last form's placeholders.
// Then each compiled kind without a file.
std::vector<KindCheckFailure> check_catalogue(std::span<const Definition> defs) {
    std::vector<KindCheckFailure> out;
    std::set<std::string_view> present;
    for (std::size_t i = 0; i < defs.size(); ++i) {
        const Definition& d = defs[i];
        const std::string at = "matter " + d.id + ": ";
        const derive::MatterKind* k = derive::matter_kind(std::string_view(d.id));
        if (k == nullptr) {
            out.push_back(KindCheckFailure{i, at + "unknown kind"});
        } else {
            present.insert(k->key);
            const std::int64_t n = d.record.get_int("number");
            if (n != k->number) {
                out.push_back(KindCheckFailure{i, at + "number " + detail::int_text(n) +
                                                      " differs from the compiled number " +
                                                      detail::int_text(k->number)});
            }
            if (k->floor_only && d.record.get_int("enabled") != 1) {
                out.push_back(KindCheckFailure{i, at + "a floor kind cannot be disabled"});
            }
        }
        const std::vector<Value>& forms = d.record.get_array("forms");
        for (std::size_t j = 0; j < forms.size(); ++j) {
            if (const std::optional<std::string> bad = derive::matter_form_problem(forms[j].as_string())) {
                const std::string where = "forms[" + detail::int_text(static_cast<std::int64_t>(j)) + "]";
                // 13.1: "forms[<i>]: unknown placeholder '<p>'", "forms[<i>]: unbalanced braces", "forms[<i>] holds '|'".
                out.push_back(KindCheckFailure{i, at + where + (bad->rfind("holds", 0) == 0 ? " " : ": ") + *bad});
            }
        }
        if (!forms.empty() && !derive::matter_form_heart_only(forms.back().as_string())) {
            out.push_back(KindCheckFailure{i, at + "the last form may use only {heart}"});
        }
    }
    for (const derive::MatterKind& k : derive::matter_kinds()) {
        if (present.count(k.key) == 0) {
            out.push_back(KindCheckFailure{std::nullopt, "matter " + std::string(k.key) + ": kind " +
                                                             std::string(k.key) + " has no data"});
        }
    }
    return out;
}

}  // namespace

Schema matter_schema() {
    std::vector<Field> fields;
    fields.push_back(Field::required("number", Type::integer(1, 32)));
    fields.push_back(Field::required(
        "label", Type::string(48, StringGrammar{"a label of 1 to 48 printable ASCII bytes", &is_matter_label})));
    fields.push_back(Field::required("base", Type::integer(0, 5000)));
    fields.push_back(Field::required("enabled", Type::integer(0, 1)));
    fields.push_back(Field::required("forms", Type::array(Type::string(96), 1, 8)));
    return Schema(std::move(fields), {});
}

std::vector<KindCheck> matter_kind_checks() {
    return {KindCheck{"matter_catalogue", [](std::span<const Definition> d) { return check_catalogue(d); }}};
}

// 13.2, P6-09e 14.2: definition derive.matter, forty-seven fields in the
// table's order, each optional with the shipped value as its default; one
// cross-field check: endings_max is at least sides_max.
Schema derive_matter_schema() {
    std::vector<Field> fields;
    const derive::MatterTuning shipped{};
    for (const derive::MatterField& f : derive::matter_fields()) {
        fields.push_back(Field::optional(std::string(f.name), Type::integer(f.min, f.max),
                                         Value::integer(shipped.*(f.member))));
    }
    std::vector<Check> checks;
    checks.push_back(Check{"matter_endings", [](const Record& r) -> std::optional<std::string> {
                               if (r.get_int("endings_max") < r.get_int("sides_max")) {
                                   return "endings_max below sides_max";
                               }
                               return std::nullopt;
                           }});
    return Schema(std::move(fields), std::move(checks));
}

}  // namespace worldgen::data
