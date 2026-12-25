// The generator engineer's smoke checks of P6-04a (the independent tests are
// the test writer's): the shipped tuning, the den glyph, the words, and
// invariants 3, 5, 6 and 7 of spec 17 on one 512 world (seed 0), counted
// here from the history rows and the stored tables. Round 2: the neighbouring
// lairs (L-P11) and the floor item (L-P10) on that world and on two worlds of
// a scratch data root with no artifacts and every item chance 0.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include "timeline_support.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/derive/sites.hpp"
#include "worldgen/inspect/markers.hpp"
#include "worldgen/inspect/site_index.hpp"

namespace wdr = worldgen::derive;
namespace wi = worldgen::inspect;
namespace wdb = worldgen::db;

namespace {

namespace fs = std::filesystem;

std::string read_text(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

void write_text(const fs::path& p, const std::string& text) {
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out << text;
}

// A copy of the shipped data root with derive/prizes.toml written from t
// (the two round-2 fields only when `with_new`) and, when `no_artifacts`,
// history.artifacts world_max 0.
fs::path scratch_root(const std::string& name, const wdr::PrizesTuning& t, bool with_new, bool no_artifacts) {
    const fs::path root = fs::path(tltest::detail::scratch().file(name));
    fs::remove_all(root);
    // P6-09a (lead ruling L-A42): the control root, on which seed 0 is the 0.60.0 world this witness was chosen in
    control_root::write(fs::path(UNMAPPED_TEST_SOURCE_ROOT) / "game" / "data", root);
    std::string text = "[derive.prizes]\n";
    for (const wdr::PrizesField& f : wdr::prizes_fields()) {
        if (!with_new && (f.name == "lure_neighbours" || f.name == "floor_item")) {
            continue;
        }
        if (f.late) {
            continue;  // P6-07b: absent, so floor_findables reads 0 and the floor is 8.4's
        }
        text += std::string(f.name) + " = " + std::to_string(t.*(f.member)) + "\n";
    }
    write_text(root / "derive" / "prizes.toml", text);
    if (no_artifacts) {
        std::string a = read_text(root / "history" / "artifacts.toml");
        const std::string from = "world_max = 40";
        const std::size_t at = a.find(from);
        REQUIRE(at != std::string::npos);
        a.replace(at, from.size(), "world_max = 0");
        write_text(root / "history" / "artifacts.toml", a);
    }
    return root;
}

std::string world_of_root(const fs::path& root, const std::string& name, std::uint64_t seed) {
    auto loaded = worldgen::data::load_content(worldgen::data::builtin_kinds(), root);
    REQUIRE_MESSAGE(loaded.ok(), "load_content " << name);
    const worldgen::data::ContentSet& content = *loaded.value;
    worldgen::WorldParams p;
    p.seed = seed;
    p.map_size = 512;
    p.content_hash = worldgen::data::content_hash(content);
    p.history.span = 6000;
    p.history.races = tltest::six_races();
    p.threads = 1;
    const std::string path = tltest::detail::scratch().file(name + ".db");
    const wdb::Status st = worldgen::generate_world(p, content, path, wdb::Overwrite::replace);
    REQUIRE_MESSAGE(st.ok(), "generate_world " << name << ": " << (st.ok() ? "" : st.error().message));
    return path;
}

std::int64_t meta_int(const wdb::WorldReader& r, std::string_view key) {
    const auto text = r.meta(key);
    REQUIRE_MESSAGE(text.has_value(), "meta " << key);
    return std::stoll(*text);
}

std::int64_t octile5(std::int64_t dx, std::int64_t dy) {
    const std::int64_t a = dx < 0 ? -dx : dx, b = dy < 0 ? -dy : dy;
    return 5 * std::max(a, b) + 2 * std::min(a, b);
}

}  // namespace

TEST_CASE("p6-04a engineer: the shipped tuning is the spec's") {
    CHECK(wdr::prizes_tuning_from(tltest::shipped()) == wdr::PrizesTuning{});
    REQUIRE(wdr::prizes_fields().size() == 45U);  // P6-07b: ten late fields after floor_item
    CHECK(wdr::prizes_fields()[1].name == "lure_neighbours");
    CHECK(wdr::prizes_fields()[34].name == "floor_item");
    const wdr::PrizesTuning pt{};
    CHECK(pt.lure_cells == 192);
    CHECK(pt.lure_neighbours == 1);
    CHECK(pt.ore == 500);
    CHECK(pt.ore_lost == 900);
    CHECK(pt.floor_item == 1);
}

TEST_CASE("p6-04a engineer: the den glyph and the words") {
    const wi::Glyph g = wi::marker_glyph(wi::GlyphKey{wi::GLYPH_DEN, false, false});
    CHECK(g.radius == 3);
    std::size_t fill = 0;
    for (const std::uint8_t c : g.cells) {
        fill += c == wi::GLYPH_FILL ? 1U : 0U;
    }
    CHECK(fill == 7U);
    CHECK(wi::site_kind_word(16) == "den");
    CHECK(wi::inhabitant_word(6) == "beasts");
    CHECK(wi::inhabitant_word(7) == "drawn");
    CHECK(wi::goal_word(5) == "item");
    CHECK(wi::goal_word(6) == "cache");
    CHECK(wi::prize_kind_word(4) == "cache");
    CHECK(wi::item_class_word(5) == "staff");
    CHECK(wi::quality_word(3) == "masterwork");
    CHECK(wi::cache_word(5) == "offerings");
}

TEST_CASE("p6-04a engineer: invariants 3, 5, 6 and 7 on seed 0 at 512") {
    tltest::WorldSpec full = tltest::property_world(0, 512);
    full.name = "p604a-seed-0-512";
    const wdb::WorldReader r = tltest::open_reader(tltest::world(full));
    const worldgen::history::LoadedHistory h = tltest::load(r);
    auto si = wi::SiteIndex::load(r, &h);
    REQUIRE_MESSAGE(si.ok(), (si.ok() ? "" : si.error().message));
    const wi::SiteIndex& ix = si.value();
    const wdr::PrizesTuning pt{};

    // Invariant 3: every open state-4 holding is a kind-1 prize of exactly one dungeon.
    std::map<std::int64_t, int> refs;
    for (const wi::PrizeRow& p : ix.prizes()) {
        if (p.kind == 1) {
            ++refs[p.ref];
        }
    }
    std::size_t lost = 0;
    for (const wdb::ArtifactHoldingRow& o : h.tables.artifact_holdings) {
        if (!o.to_year && o.state == 4) {
            ++lost;
            CHECK(refs[o.artifact] == 1);
            const std::int64_t site = ix.dungeon_of_artifact(o.artifact);
            REQUIRE(site != 0);
            REQUIRE(ix.dungeon(site) != nullptr);
            const wi::SiteRow* s = ix.row(site);
            REQUIRE(s != nullptr);
            for (const wi::PrizeRow* p : ix.prizes_of(site)) {
                if (p->kind == 1 && p->ref == o.artifact && p->subkind == 2) {  // carried: a lair near it
                    CHECK(s->kind == 1);
                    CHECK(s->region > 0);
                }
                if (p->kind == 1 && p->ref == o.artifact && p->subkind == 3) {  // denned
                    CHECK(s->kind == 16);
                }
            }
        }
    }
    MESSAGE("lost artifacts at seed 0, 512: " << lost);

    // Invariants 5 to 7.
    std::set<std::int64_t> hoards;
    for (const wi::DungeonRow& d : ix.dungeons()) {
        CHECK(d.levels >= 1);
        CHECK(d.levels <= 4);
        std::size_t lesser = 0;
        std::int64_t first_lesser = 0;
        for (const wi::PrizeRow* p : ix.prizes_of(d.site)) {
            CHECK(p->worth <= pt.worth_max);
            if (p->kind == 2) {
                CHECK(hoards.insert(p->ref).second);
            }
            if (p->kind == 3 || p->kind == 4) {
                ++lesser;
                if (first_lesser == 0) {
                    first_lesser = p->id;
                }
                CHECK((d.goal_type == 5 || d.goal_type == 6));
            }
        }
        CHECK(static_cast<std::int64_t>(lesser) <= pt.lesser_max);
        if (d.goal_type == 5 || d.goal_type == 6) {
            CHECK(d.goal == first_lesser);
        }
    }
}

// Seed 4 at 512 (0.48.0, round 2): three relics carried, all to a lair in a neighbouring region.
TEST_CASE("p6-04a engineer: neighbouring lairs and the floor on seed 4 at 512 (L-P10, L-P11)") {
    tltest::WorldSpec full = tltest::property_world(4, 512);
    full.name = "p604a-seed-4-512";
    const wdb::WorldReader r = tltest::open_reader(tltest::world(full));
    const worldgen::history::LoadedHistory h = tltest::load(r);
    auto si = wi::SiteIndex::load(r, &h);
    REQUIRE_MESSAGE(si.ok(), (si.ok() ? "" : si.error().message));
    const wi::SiteIndex& ix = si.value();
    const wdr::PrizesTuning pt{};
    CHECK(meta_int(r, "prizes.lure_neighbours") == 1);
    CHECK(meta_int(r, "prizes.floor_item") == 1);

    std::set<std::pair<std::int64_t, std::int64_t>> borders;
    auto rb = wdb::read_region_border_rows(r);
    REQUIRE(rb.ok());
    for (const wdb::RegionBorderRow& b : rb.value()) {
        borders.insert({b.a, b.b});
        borders.insert({b.b, b.a});
    }
    std::map<std::int64_t, std::int64_t> wake;
    for (const wdb::MonsterKindRow& k : h.tables.monster_kinds) {
        wake[k.id] = k.wake;
    }
    std::set<std::int64_t> living;  // spec 2: living monster near a cell
    for (const wdb::MonsterRow& m : h.tables.monsters) {
        if ((m.status == 1 || m.status == 2) && wake[m.kind] != 3 && m.lair_site != 0) {
            living.insert(m.lair_site);
        }
    }
    // The candidates of a holding: (D, site) over the own and neighbouring regions.
    const auto best_lair = [&](const wdb::ArtifactHoldingRow& o) {
        std::pair<std::int64_t, std::int64_t> best{0, 0};
        for (const wdb::SiteRow& s : h.tables.sites) {
            const bool near_region = s.region == o.region || borders.count({o.region, s.region}) != 0;
            if (s.kind != 1 || s.ended_year || !near_region || living.count(s.id) == 0) {
                continue;
            }
            const std::int64_t d = octile5(s.x - o.x, s.y - o.y);
            if (d <= 5 * pt.lure_cells && (best.second == 0 || d < best.first)) {
                best = {d, s.id};
            }
        }
        return best.second;
    };
    std::size_t carried = 0, neighbour = 0, items = 0, artifacts = 0;
    for (const wi::PrizeRow& p : ix.prizes()) {
        artifacts += p.kind == 1 ? 1U : 0U;
        items += p.kind == 3 ? 1U : 0U;
    }
    for (const wdb::ArtifactHoldingRow& o : h.tables.artifact_holdings) {
        if (o.to_year || o.state != 4) {
            continue;
        }
        const std::int64_t site = ix.dungeon_of_artifact(o.artifact);
        bool is_carried = false;
        for (const wi::PrizeRow* p : ix.prizes_of(site)) {
            is_carried = is_carried || (p->kind == 1 && p->ref == o.artifact && p->subkind == 2);
        }
        const std::int64_t lair = best_lair(o);
        if (is_carried) {
            ++carried;
            CHECK(site == lair);
            const wi::SiteRow* s = ix.row(site);
            REQUIRE(s != nullptr);
            CHECK((s->region == o.region || borders.count({o.region, s->region}) != 0));
            neighbour += s->region != o.region ? 1U : 0U;
        } else if (!(o.site != 0 && o.site == site)) {
            // A loose relic that no lair took had no candidate (laid relics aside).
            const wi::SiteRow* s = ix.row(site);
            if (s != nullptr && s->kind == 16) {
                CHECK(lair == 0);
            }
        }
    }
    MESSAGE("seed 4 at 512: carried " << carried << ", from a neighbouring region " << neighbour);
    CHECK(neighbour > 0U);  // the witness of L-P11
    const std::int64_t applied = meta_int(r, "prizes.floor_applied");
    CHECK((applied == 0 || applied == 1));
    if (applied == 1) {
        CHECK(items >= 1U);  // P6-07b: the floor of findables may add up to four items beside artifacts
        MESSAGE("floor applied: " << items << " items, " << artifacts << " artifacts");
    }
}

TEST_CASE("p6-04a engineer: the floor item on a world with no artifacts (L-P10)") {
    wdr::PrizesTuning t{};
    for (std::int64_t wdr::PrizesTuning::*m :
         {&wdr::PrizesTuning::order_arms, &wdr::PrizesTuning::tower_staff, &wdr::PrizesTuning::temple_relic,
          &wdr::PrizesTuning::smithwork, &wdr::PrizesTuning::spoils, &wdr::PrizesTuning::mine_smith,
          &wdr::PrizesTuning::sanctum_relic, &wdr::PrizesTuning::regalia, &wdr::PrizesTuning::caster_staff,
          &wdr::PrizesTuning::barrow_arms}) {
        t.*m = 0;
    }
    const std::string on = world_of_root(scratch_root("p604a-floor-on-root", t, true, true), "p604a-floor-on", 0);
    const std::string off = world_of_root(scratch_root("p604a-floor-off-root", t, false, true), "p604a-floor-off", 0);
    const wdb::WorldReader ron = tltest::open_reader(on);
    const wdb::WorldReader roff = tltest::open_reader(off);
    CHECK(meta_int(ron, "prizes.floor_item") == 1);
    CHECK(meta_int(ron, "prizes.floor_applied") == 1);
    CHECK(meta_int(roff, "prizes.floor_item") == 0);
    CHECK(meta_int(roff, "prizes.lure_neighbours") == 0);
    CHECK(meta_int(roff, "prizes.floor_applied") == 0);
    const worldgen::history::LoadedHistory hon = tltest::load(ron);
    const worldgen::history::LoadedHistory hoff = tltest::load(roff);
    auto ion = wi::SiteIndex::load(ron, &hon);  // the reader checks recompute the floor
    auto ioff = wi::SiteIndex::load(roff, &hoff);
    REQUIRE_MESSAGE(ion.ok(), (ion.ok() ? "" : ion.error().message));
    REQUIRE_MESSAGE(ioff.ok(), (ioff.ok() ? "" : ioff.error().message));
    // The two worlds differ only by the floor's row, its dungeon's goal and the rows' ids.
    using Key = std::tuple<std::int64_t, int, int, std::int64_t, int, std::int64_t, std::int64_t, std::int64_t,
                           std::int64_t>;
    std::multiset<Key> a, b;
    std::int64_t floor_site = 0;
    for (const wi::PrizeRow& p : ion.value().prizes()) {
        CHECK(p.kind != 1);
        a.insert(Key{p.site, p.kind, p.subkind, p.ref, p.quality, p.worth, p.civ, p.figure, p.source_event});
        if (p.kind == 3) {
            CHECK(floor_site == 0);
            floor_site = p.site;
        }
    }
    for (const wi::PrizeRow& p : ioff.value().prizes()) {
        CHECK(p.kind != 1);
        CHECK(p.kind != 3);
        b.insert(Key{p.site, p.kind, p.subkind, p.ref, p.quality, p.worth, p.civ, p.figure, p.source_event});
    }
    REQUIRE(floor_site != 0);
    CHECK(a.size() == b.size() + 1U);
    for (const Key& k : b) {
        CHECK(a.count(k) >= b.count(k));
    }
    REQUIRE(ion.value().dungeons().size() == ioff.value().dungeons().size());
    for (std::size_t k = 0; k < ion.value().dungeons().size(); ++k) {
        const wi::DungeonRow& x = ion.value().dungeons()[k];
        const wi::DungeonRow& y = ioff.value().dungeons()[k];
        CHECK(x.site == y.site);
        CHECK(x.inhabitant_type == y.inhabitant_type);
        CHECK(x.levels == y.levels);
        if (x.site == floor_site) {
            const std::vector<const wi::PrizeRow*> rows = ion.value().prizes_of(x.site);
            REQUIRE(!rows.empty());
            CHECK((x.goal_type == 5 || x.goal_type == 6));
        } else {
            CHECK(x.goal_type == y.goal_type);
        }
    }
    MESSAGE("floor item at s" << floor_site);
}
