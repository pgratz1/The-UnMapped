// P6-08 20: the section [plans] of the world report v13 (P6-08b v14, P6-08c v15).
// P6-08c 17: PlanIndex::verify (PL7) runs here, so report --db refuses a tampered plan.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <string>
#include <vector>

#include "worldgen/db/schema.hpp"
#include "worldgen/derive/plans.hpp"
#include "worldgen/history/timeline.hpp"
#include "worldgen/inspect/plan_index.hpp"

namespace worldgen::inspect {

db::Result<std::string> plans_section(const db::WorldReader& world) {
    try {
        db::Result<history::LoadedHistory> loaded = history::load_history(world);
        if (!loaded.ok()) {
            return loaded.error();
        }
        db::Result<PlanIndex> index = PlanIndex::load(world, &loaded.value());
        if (!index.ok()) {
            return index.error();
        }
        if (index.value().has_plans()) {
            const db::Status verified = index.value().verify(world, &loaded.value());
            if (!verified.ok()) {
                return verified.error();
            }
        }
        const PlanIndex& ix = index.value();
        db::Result<std::vector<db::PlanPartRow>> raw = db::read_plan_part_rows(world);
        if (!raw.ok()) {
            return raw.error();
        }
        const auto num = [](std::int64_t v) { return db::format_i64(v); };
        std::int64_t standing = 0, ruins = 0, two_kit = 0, mixed = 0, walled = 0, gates = 0, field_gates = 0, streets = 0,
                     lanes = 0, bridges = 0,
                     quays = 0, landings = 0, non_empty = 0, across_max = 0;
        std::array<std::int64_t, 7> landmarks{};
        std::array<std::int64_t, 7> civic{};  // P6-08b 19: uses 17 to 23
        std::int64_t access_lanes = 0, tunnels = 0, lot_rows = 0, lots = 0;
        std::vector<std::int64_t> town_lots;
        // P6-08c 19
        std::int64_t terraces = 0, trunks = 0, towers = 0, arcs = 0, galleries = 0, lots_below = 0, veiled = 0;
        std::array<std::int64_t, 7> more{};  // uses 24 to 30
        std::vector<std::int64_t> town_dwellings;
        // P6-08c r4 19
        std::int64_t hill = 0, mountain = 0, formed_standing = 0, mountain_standing = 0, governing = 0, guild_halls = 0,
                     shop_rows = 0, shops = 0;
        std::vector<std::pair<std::int64_t, std::int64_t>> by_kit;  // (race, count)
        for (const db::PlanKitRow& k : ix.kits()) {
            by_kit.emplace_back(k.race, 0);
        }
        std::vector<std::int64_t> across;
        for (const PlanRow& r : ix.rows()) {
            (r.decay == 0 ? standing : ruins) += 1;
            two_kit += r.kit != r.owner_kit ? 1 : 0;
            for (auto& [race, c] : by_kit) {
                c += race == r.kit ? 1 : 0;
            }
            const std::span<const PlanPart> ps = ix.parts(r.id);
            non_empty += ps.empty() ? 0 : 1;
            std::vector<std::int64_t> races;
            bool wall = false;
            for (const PlanPart& p : ps) {
                switch (p.kind) {
                    case derive::PART_WALL: wall = true; break;
                    case derive::PART_GATE:
                        ++gates;
                        field_gates += p.use == derive::GATE_FIELD ? 1 : 0;
                        break;
                    case derive::PART_STREET:
                        ++streets;
                        lanes += p.use == derive::STREET_LANE ? 1 : 0;
                        access_lanes += p.use == derive::STREET_ACCESS ? 1 : 0;
                        arcs += p.use == derive::STREET_ARC ? 1 : 0;
                        break;
                    case derive::PART_TERRACE: ++terraces; break;
                    case derive::PART_TRUNK: trunks += static_cast<std::int64_t>(p.points.size()); break;
                    case derive::PART_TOWER: ++towers; break;
                    case derive::PART_BRIDGE: ++bridges; break;
                    case derive::PART_QUAY: ++quays; break;
                    case derive::PART_LANDING: ++landings; break;
                    case derive::PART_TUNNEL:
                        ++tunnels;
                        galleries += p.use == derive::TUNNEL_GALLERY ? 1 : 0;
                        break;
                    case derive::PART_LOT_ROW:
                        ++lot_rows;
                        lots += p.use;
                        shop_rows += p.width == 1 ? 1 : 0;
                        shops += p.width == 1 ? p.use : 0;
                        break;
                    case derive::PART_PLOT:
                        if (p.use >= derive::PLOT_SQUARE && p.use <= derive::PLOT_BURIAL) {
                            ++landmarks[static_cast<std::size_t>(p.use - derive::PLOT_SQUARE)];
                        } else if (p.use >= derive::PLOT_MARKET && p.use <= derive::PLOT_WAYSHRINE) {
                            ++civic[static_cast<std::size_t>(p.use - derive::PLOT_MARKET)];
                        } else if (p.use >= derive::PLOT_SHRINE && p.use <= derive::PLOT_GREAT) {
                            ++more[static_cast<std::size_t>(p.use - derive::PLOT_SHRINE)];
                        } else if (p.use == derive::PLOT_GOV) {
                            ++governing;
                        } else if (p.use == derive::PLOT_GUILD_HALL) {
                            ++guild_halls;
                        }
                        break;
                    case derive::PART_DISTRICT:
                        if (std::find(races.begin(), races.end(), p.race) == races.end()) {
                            races.push_back(p.race);
                        }
                        break;
                    default: break;
                }
            }
            mixed += races.size() >= 2U ? 1 : 0;
            walled += wall ? 1 : 0;
            const std::int64_t a = ix.across(r.id);
            across_max = std::max(across_max, a);
            const int kind = ix.kind(r.id);
            hill += r.form == derive::FORM_HILL ? 1 : 0;
            mountain += r.form == derive::FORM_MOUNTAIN ? 1 : 0;
            if (r.decay == 0 && kind >= 3 && kind <= 5 && r.form > 0) {
                ++formed_standing;
                mountain_standing += r.form == derive::FORM_MOUNTAIN ? 1 : 0;
            }
            if (r.decay == 0 && (kind == 3 || kind == 4)) {
                across.push_back(a);
            }
            if (r.decay == 0 && kind == 3) {
                town_lots.push_back(ix.lots(r.id));
                town_dwellings.push_back(ix.dwellings(r.id));
            }
            lots_below += ix.lots_below(r.id);
            veiled += r.veil > 0 ? 1 : 0;
        }
        std::stable_sort(across.begin(), across.end());
        const std::int64_t p50 = across.empty() ? 0 : across[(across.size() - 1) / 2];
        std::int64_t point_bytes = 0;
        for (const db::PlanPartRow& p : raw.value()) {
            point_bytes += static_cast<std::int64_t>(p.points.size());
        }
        const derive::PlansCounters& m = ix.counters();
        std::string out = "[plans]\n";
        const auto line = [&out](std::string_view key, const std::string& v) {
            out += std::string(key) + " = " + v + "\n";
        };
        line("plans", num(static_cast<std::int64_t>(ix.rows().size())));
        line("standing", num(standing));
        line("ruins", num(ruins));
        std::string kits;
        for (std::size_t i = 0; i < by_kit.size(); ++i) {
            kits += (i == 0 ? "" : "/") + num(by_kit[i].second);
        }
        line("by_kit", kits);
        line("two_kit", num(two_kit));
        line("mixed", num(mixed));
        line("walled", num(walled));
        line("gates", num(gates));
        line("field_gates", num(field_gates));
        line("streets", num(streets));
        line("lanes", num(lanes));
        line("bridges", num(bridges));
        std::string lm;
        for (std::size_t i = 0; i < landmarks.size(); ++i) {
            lm += (i == 0 ? "" : "/") + num(landmarks[i]);
        }
        line("landmarks", lm);
        line("landmarks_unplaced", num(m.landmarks_unplaced));
        line("across_p50", num(p50));
        line("across_max", num(across_max));
        line("rays_cut_permille", num(non_empty == 0 ? 0 : m.rays_cut * 1000 / (16 * non_empty)));
        line("quays", num(quays));
        line("landings", num(landings));
        line("empty", num(m.empty));
        line("floor_applied", num(m.floor_applied));
        line("parts", num(static_cast<std::int64_t>(raw.value().size())));
        line("point_bytes", num(point_bytes));
        // P6-08b 19: the v14 lines
        std::stable_sort(town_lots.begin(), town_lots.end());
        line("recentred", num(m.recentred));
        line("squares", num(landmarks[0]));
        std::string cv;
        for (std::size_t i = 0; i < civic.size(); ++i) {
            cv += (i == 0 ? "" : "/") + num(civic[i]);
        }
        line("civic", cv);
        line("civic_unplaced", num(m.civic_unplaced));
        line("floor_missed", num(m.floor_missed));
        line("access_lanes", num(access_lanes));
        line("landmarks_by_access", num(m.landmarks_by_access));
        line("landmarks_unreached", num(m.landmarks_unreached));
        line("tunnels", num(tunnels));
        line("lot_rows", num(lot_rows));
        line("lots", num(lots));
        line("lots_p50_town", num(town_lots.empty() ? 0 : town_lots[(town_lots.size() - 1) / 2]));
        // P6-08c 19: the v15 lines
        std::stable_sort(town_dwellings.begin(), town_dwellings.end());
        line("terraces", num(terraces));
        line("trunks", num(trunks));
        line("towers", num(towers));
        line("arcs", num(arcs));
        line("galleries", num(galleries));
        line("lots_below", num(lots_below));
        line("dwellings_p50_town",
             num(town_dwellings.empty() ? 0 : town_dwellings[(town_dwellings.size() - 1) / 2]));
        line("gate_only", num(m.gate_only));
        line("needle_capped", num(m.needle_capped));
        line("great_missed", num(m.great_missed));
        line("dwelling_missed", num(m.dwelling_missed));
        line("veiled", num(veiled));
        std::string mo;
        for (std::size_t i = 0; i < more.size(); ++i) {
            mo += (i == 0 ? "" : "/") + num(more[i]);
        }
        line("landmarks_more", mo);
        // P6-08c r4 19, still v15; then lead ruling L-C9's line
        line("hill", num(hill));
        line("mountain", num(mountain));
        line("mountain_p_standing", num(formed_standing == 0 ? 0 : mountain_standing * 1000 / formed_standing));
        line("governing", num(governing));
        line("gov_missed", num(m.gov_missed));
        line("guild_halls", num(guild_halls));
        line("guild_hall_unplaced", num(m.guild_hall_unplaced));
        line("shop_rows", num(shop_rows));
        line("shops", num(shops));
        line("shop_missed", num(m.shop_missed));
        line("needle_undone", num(m.needle_undone));
        // P6-08c r5 19 (10.16), still v15
        std::int64_t links = 0, moved_far = 0, moved_max = 0;
        for (const PlanRow& r : ix.rows()) {
            for (const PlanPart& p : ix.parts(r.id)) {
                links += p.kind == derive::PART_STREET && p.use == derive::STREET_LINK ? 1 : 0;
            }
            const std::int64_t x = r.cx, y = r.cy;
            moved_far += x * x + y * y > 80 * 80 ? 1 : 0;
            if (r.sliver >= derive::SLIVER_MOVED && r.sliver <= derive::SLIVER_FORCED) {
                moved_max = std::max(moved_max, ix.moved_m(r.id));
            }
        }
        line("sliver_moved", num(m.sliver[0]));
        line("sliver_steep", num(m.sliver[1]));
        line("sliver_ruin", num(m.sliver[2]));
        line("sliver_forced", num(m.sliver[3]));
        line("sliver_failed", num(m.sliver[4]));
        line("links", num(links));
        line("moved_far", num(moved_far));
        line("moved_max", num(moved_max));
        return out;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while building the plans report"};
    }
}

}  // namespace worldgen::inspect
