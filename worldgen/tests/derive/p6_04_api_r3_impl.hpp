// P6-04 r3 (docs/specs/p6-04-sites-dungeon-records.md section 31, 13): the SiteIndex seams the r3 implementation adds,
// included by p6_04_api.hpp only when UNMAPPED_P604_R3 is defined. Each library name is a GUESS from the spec's 13;
// adapt this file only. Needs p6_04_api_impl.hpp's `idx`.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace p604api {

inline std::vector<I64> index_tombs_at(const std::string& path, std::int32_t cell, I64 year) {
    std::vector<I64> out;
    for (const auto id : idx(path).tombs_at(cell, year)) out.push_back(static_cast<I64>(id));   // GUESS: SiteIndex::tombs_at
    return out;
}
inline I64 index_burial_settlement(const std::string& path, I64 site) { return idx(path).burial_settlement(site); }   // GUESS

}  // namespace p604api
