#pragma once

// Shared helpers of the FA-03a property tests (history_guilds_fa03a_property_test.cpp and _property_b_test.cpp; spec
// docs/specs/fa-03a-guild-followups.md r1, 7.2 item 11): one world's checks at 0.38.0 (FA-03's, through
// fa_03_property_common.hpp: both readers, G1 to G13, FA-03 15 on rows with the 0.38.0 branches, the draw-level replay
// with streams 151 and 152 and the drive per million, FA-02's and the earlier stages' checks; then FA-03a 6 on rows),
// the paths a world shows, and the golden stats of fa-03-guilds.txt's world cases (re-recorded at 0.38.0 by the
// reference's whole-world replay).

#include <doctest/doctest.h>

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "fa_03_property_common.hpp"
#include "fa_03a_checks.hpp"

namespace fa03a_prop {

// The 0.38.0 paths a world shows: occasions by class, bands, returns, motives, house moves into a town with or without
// another guild's house.
inline std::set<std::string> paths_of(const fa03_check::World& w) {
    std::set<std::string> seen = fa03_prop::paths_of(w);
    for (const std::int64_t e : w.of("guild_founded")) {
        seen.insert("occasion " + std::to_string(w.val(e, "occasion")));
        seen.insert("band " + std::to_string(w.val(e, "band")));
    }
    for (const std::int64_t e : w.of("guild_driven_out")) {
        seen.insert("towns " + std::to_string(std::min<std::size_t>(3U, w.w.role(e, "settlement").size())));
    }
    if (!fa03_check::summary_pins(w).empty() && fa03_check::summary_pins(w).size() == 12U) seen.insert("pins full");
    return seen;
}
inline fa03_check::World check_world(const std::string& path, const worldgen::data::ContentSet& content,
                                     const std::string& label, bool earlier = true) {
    CAPTURE(label);
    fa03_check::World w = fa03_prop::check_world(path, content, label, earlier);
    CHECK(fa03_check::rows_038(w));   // the 0.38.0 catalogue (132 occasion and band)
    const fa03_check::Limits l = fa03_check::limits_of(content);
    CHECK(fa03a_check::violations(w, l, fa03a_check::emblems_of(content)) == std::vector<std::string>{});
    CHECK(fa03_check::summary_pins(w).size() <= static_cast<std::size_t>(fa03aapi::SUMMARY_GUILD_PINNED));
    return w;
}
// RB2 (8.1, reported here; validation judges it): 132 after Y_late(s), not in E - 1.
inline std::int64_t after_close(const fa03_check::World& w, const worldgen::data::ContentSet& content) {
    const fa03_check::Limits l = fa03_check::limits_of(content);
    std::int64_t n = 0;
    for (const std::int64_t e : w.of("guild_founded")) {
        const auto it = l.win.find(w.val(e, "guild_kind"));
        if (it == l.win.end()) continue;
        const std::int64_t yl = fa03_f::windows(w.E(), it->second.first, it->second.second).second;
        n += (w.year(e) > yl && w.year(e) != w.E() - 1) ? 1 : 0;
    }
    return n;
}
inline std::string joined(const std::set<std::string>& s) { return fa03_prop::joined(s); }

}  // namespace fa03a_prop
