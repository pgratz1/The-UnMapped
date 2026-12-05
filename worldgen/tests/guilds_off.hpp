// FA-03 integration part 2 (docs/reviews/fa-03-integration-notes.md, "Part 2"): the tests of the stages before FA-03
// and their golden files run on content with history.guilds.enabled = 0, so that their independent references (which
// have no whole-chain replay of the guilds, FA-03 tests notes F-T1) replay the worlds they compare against. The guilds'
// interplay with the earlier stages is tested by FA-03's own tests on the data as it is. Only the record's `enabled`
// changes, so the content hash is that of the same root with `enabled = 0` written on disk.
#pragma once

#include <cstddef>
#include <string>
#include <utility>

#include "worldgen/data/content.hpp"

namespace fa03_off {

inline worldgen::data::ContentSet guilds_off(worldgen::data::ContentSet c) {
    namespace wd = worldgen::data;
    for (wd::KindContent& k : c.kinds) {
        if (k.kind != "history") continue;
        for (wd::Definition& d : k.definitions) {
            if (d.id != "guilds") continue;
            wd::Record r;
            for (std::size_t i = 0; i < d.record.size(); ++i) {
                const std::string& n = d.record.name_at(i);
                r.add(n, n == "enabled" ? wd::Value::integer(0) : d.record.value_at(i));
            }
            d.record = std::move(r);
        }
    }
    return c;
}

}  // namespace fa03_off
