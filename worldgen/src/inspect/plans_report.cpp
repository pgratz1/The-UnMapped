// P6-08 20: the section [plans] of the world report v13.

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
                        break;
                    case derive::PART_BRIDGE: ++bridges; break;
                    case derive::PART_QUAY: ++quays; break;
                    case derive::PART_LANDING: ++landings; break;
                    case derive::PART_PLOT:
                        if (p.use >= derive::PLOT_SQUARE && p.use <= derive::PLOT_BURIAL) {
                            ++landmarks[static_cast<std::size_t>(p.use - derive::PLOT_SQUARE)];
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
            if (r.decay == 0 && (kind == 3 || kind == 4)) {
                across.push_back(a);
            }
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
        return out;
    } catch (const std::bad_alloc&) {
        return db::Error{db::ErrorCode::out_of_memory, "out of memory while building the plans report"};
    }
}

}  // namespace worldgen::inspect
