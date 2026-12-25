// P6-09a, spec 20.2 step 9: the ONE helper that narrows the identity tests of the earlier stages.
//
// The identity goldens (p1-07-identity.txt, p6-01-identity.txt to p6-09d-identity.txt) record past versions and are
// not re-recorded. Since lead ruling L-A42 their tests run on the control root (shipped cases) and on fixture roots,
// where by I-2 and I-3 a 0.61.0 world equals the 0.60.0 world in every `hash --detail` line except `file`,
// `schema`, `table meta` and the three catalogue tables of 8.1. Each identity test already leaves out `file`,
// `schema` and `table meta`; this helper takes out the three catalogue lines, which is all that P6-09a may move there
// (a narrower cut than I-1's table list, which a world of the real game/data needs: those worlds are the P6-09a
// suite's, history_monsters_p609a_control_test.cpp). It also takes the two template clauses of 8.2 out of a
// template, for the tests that compare a template with an older record.
#pragma once

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace p609a_identity {

// A `hash --detail` line of one of the three catalogue tables, bare or after a case name (`<case> table event_kind <hex>`).
inline bool is_catalogue_line(std::string_view line) {
    for (const std::string_view t : {std::string_view("table event_kind "), std::string_view("table event_kind_role "),
                                     std::string_view("table event_kind_value ")}) {
        const std::size_t at = line.find(t);
        if (at != std::string_view::npos && (at == 0 || line[at - 1] == ' ')) return true;
    }
    return false;
}

// A line that holds the hash of a whole history report (`[<case> ]history summary <hex>` or `history full <hex>`). By
// I-2 the report differs in its header (format v24, versions) and the five new [stats] lines, so its hash cannot be
// held against a past record; history_monsters_p609a_control_test.cpp compares the report line by line instead.
inline bool is_history_hash_line(std::string_view line) {
    for (const std::string_view t : {std::string_view("history summary "), std::string_view("history full ")}) {
        const std::size_t at = line.find(t);
        if (at != std::string_view::npos && (at == 0 || line[at - 1] == ' ') && line.size() == at + t.size() + 64U) return true;
    }
    return false;
}

// The lines without the three catalogue lines and the history report hashes, in order.
inline std::vector<std::string> narrowed(std::vector<std::string> lines) {
    lines.erase(std::remove_if(lines.begin(), lines.end(),
                               [](const std::string& l) { return is_catalogue_line(l) || is_history_hash_line(l); }),
                lines.end());
    return lines;
}

// A template without the clauses `{curse?...}` (kind 48) and `{maimed?...}` (kind 51) of P6-09a 8.2, and with the
// critic round's choice `{moved? from| back to}` of kind 51 (impl notes 10.6, L-A62) read at moved = 0, which is the
// earlier text ` back to`.
inline std::string without_clauses(std::string templ) {
    const std::string choice = "{moved? from| back to}";
    if (const std::size_t at = templ.find(choice); at != std::string::npos) templ.replace(at, choice.size(), " back to");
    for (const char* open : {"{curse?", "{maimed?"}) {
        const std::size_t a = templ.find(open);
        if (a == std::string::npos) continue;
        const std::size_t b = templ.find('}', a);
        if (b != std::string::npos) templ.erase(a, b + 1 - a);
    }
    return templ;
}

}   // namespace p609a_identity
