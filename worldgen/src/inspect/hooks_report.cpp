// P6-07 13: the blocks [chronicles] and [quest_hooks] of the world report v10.

#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "worldgen/db/schema.hpp"
#include "worldgen/derive/hooks.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/hook_index.hpp"
#include "worldgen/inspect/route_index.hpp"
#include "worldgen/inspect/site_index.hpp"
#include "worldgen/inspect/spellbook_index.hpp"

namespace worldgen::inspect {

db::Result<std::string> quest_hooks_section(const db::WorldReader& world) {
    try {
        db::Result<history::LoadedHistory> loaded = history::load_history(world);
        if (!loaded.ok()) {
            return loaded.error();
        }
        const history::LoadedHistory& h = loaded.value();
        db::Result<SiteIndex> sites = SiteIndex::load(world, &h);
        if (!sites.ok()) {
            return sites.error();
        }
        db::Result<RoadIndex> roads = RoadIndex::load(world, &h);
        if (!roads.ok()) {
            return roads.error();
        }
        db::Result<SpellbookIndex> books = SpellbookIndex::load(world, &h, &sites.value());
        if (!books.ok()) {
            return books.error();
        }
        db::Result<HookIndex> index = HookIndex::load(world, &h, &sites.value(), &roads.value(), &books.value());
        if (!index.ok()) {
            return index.error();
        }
        const HookIndex& ix = index.value();
        const SiteIndex& si = sites.value();
        const derive::HooksMeta meta = derive::hooks_meta_from([&world](const std::string& key) { return world.meta(key); });
        const auto num = [](std::int64_t v) { return db::format_i64(v); };
        const auto n = [](std::size_t v) { return static_cast<std::int64_t>(v); };
        std::string out;
        const auto line = [&out](std::string_view key, const std::string& value) {
            out += std::string(key) + " = " + value + "\n";
        };
        const auto slashed = [&num](const auto& values, std::size_t from) {
            std::string s;
            for (std::size_t i = from; i < values.size(); ++i) {
                s += (i == from ? "" : "/") + num(values[i]);
            }
            return s;
        };
        // [chronicles]
        const std::vector<ChronicleEntry>& ch = ix.chronicles().rows();
        std::array<std::int64_t, 3> by_kind{};
        std::array<std::int64_t, 5> by_state{};
        std::int64_t in_dungeons = 0;
        for (const ChronicleEntry& k : ch) {
            if (k.kind >= 1 && k.kind <= 2) ++by_kind[static_cast<std::size_t>(k.kind)];
            if (k.state >= 1 && k.state <= 4) ++by_state[static_cast<std::size_t>(k.state)];
            in_dungeons += k.site != 0 && si.dungeon(k.site) != nullptr ? 1 : 0;
        }
        out += "[chronicles]\n";
        line("chronicles", num(n(ch.size())));
        line("by_kind", slashed(by_kind, 1));
        line("by_state", slashed(by_state, 1));
        line("in_dungeons", num(in_dungeons));
        line("survived", num(meta.survived));
        // [quest_hooks]
        std::array<std::int64_t, derive::HOOK_TEMPLATE_COUNT + 1> by_template{};
        std::array<std::int64_t, 4> by_class{};
        std::array<std::int64_t, 4> givers{};  // realm, settlement, faction, figure
        std::set<std::int64_t> pointed;
        for (const HookEntry& r : ix.rows()) {
            if (r.templ >= 1 && r.templ <= derive::HOOK_TEMPLATE_COUNT) {
                ++by_template[static_cast<std::size_t>(r.templ)];
                const derive::HookTemplate* t = derive::hook_template(r.templ);
                ++by_class[static_cast<std::size_t>(t->cls)];
            }
            switch (r.giver_type) {
                case 3: ++givers[0]; break;
                case 4: ++givers[1]; break;
                case 7: ++givers[2]; break;
                case 6: ++givers[3]; break;
                default: break;
            }
        }
        for (const DungeonRow& d : si.dungeons()) {
            if (!ix.at_site(d.site).empty()) {
                pointed.insert(d.site);
            }
        }
        std::int64_t present = 0;
        for (std::size_t i = 1; i < by_template.size(); ++i) {
            present += by_template[i] > 0 ? 1 : 0;
        }
        std::set<std::int64_t> prize_sites;
        std::int64_t findables = 0, findables_hooked = 0;
        std::int64_t findable_prizes = 0, findable_prizes_hooked = 0;  // v11 (P6-07b 10)
        for (const PrizeRow& p : si.prizes()) {
            prize_sites.insert(p.site);
            if (p.kind == 1 || p.kind == 3) {
                ++findables;
                findables_hooked += pointed.count(p.site) != 0 ? 1 : 0;
                ++findable_prizes;
                findable_prizes_hooked += pointed.count(p.site) != 0 ? 1 : 0;
            }
        }
        for (const SpellbookRow& b : books.value().rows()) {
            if (b.site != 0 && si.dungeon(b.site) != nullptr) {
                ++findables;
                findables_hooked += pointed.count(b.site) != 0 ? 1 : 0;
            }
        }
        for (const ChronicleEntry& k : ch) {
            if (k.state == 2 && k.site != 0 && si.dungeon(k.site) != nullptr) {
                ++findables;
                findables_hooked += pointed.count(k.site) != 0 ? 1 : 0;
            }
        }
        std::int64_t unhooked = 0;
        for (const std::int64_t s : prize_sites) {
            unhooked += pointed.count(s) == 0 ? 1 : 0;
        }
        out += "[quest_hooks]\n";
        line("templates", num(n(ix.templates().size())));
        line("hooks", num(n(ix.rows().size())));
        line("templates_present", num(present));
        line("by_template", slashed(by_template, 1));
        line("by_class", slashed(by_class, 1));
        line("givers", slashed(givers, 0));
        line("fallback", num(meta.fallback));
        line("capped", num(meta.capped));
        line("floor_added", num(meta.floor_added));
        line("floor_short", num(meta.floor_short));
        line("variety_short", num(meta.variety_short));
        line("dungeons_hooked", num(n(pointed.size())));
        line("prize_dungeons", num(n(prize_sites.size())));
        line("prize_dungeons_unhooked", num(unhooked));
        line("findables", num(findables));
        line("findables_hooked", num(findables_hooked));
        line("findable_prizes_hooked", num(findable_prizes_hooked) + "/" + num(findable_prizes));
        return out;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while building the section [quest_hooks]"};
    }
}

}  // namespace worldgen::inspect
