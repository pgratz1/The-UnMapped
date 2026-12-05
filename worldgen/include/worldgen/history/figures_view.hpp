#pragma once

// The const reads the other history subsystems make of the figures (spec
// docs/specs/p5-06-figures.md 7.1). Declared apart from figures.hpp so that
// conflict, peoples, monsters and alliances can hold a FigureView without
// including the subsystem.

#include <cstdint>
#include <vector>

namespace worldgen::history {

// Valid from construction: with nothing named every factor is neutral. With
// no view set, every reader is as at 0.26.0.
class FigureView {
public:
    virtual ~FigureView() = default;
    // 7.2: the strain factor of civ's current reign, normalized by its race
    // (1000 with no reign).
    [[nodiscard]] virtual std::int64_t strain_permille(std::int64_t civ) const = 0;
    // 7.3: the factor on strain toward an ally (1000 with no reign).
    [[nodiscard]] virtual std::int64_t allied_strain_permille(std::int64_t civ) const = 0;
    // 7.3: added to the grant of a share of spoils (0 with no reign; may be negative).
    [[nodiscard]] virtual std::int64_t spoils_permille(std::int64_t civ) const = 0;
    // P5-04a 2: the temper code of civ's current reign (0 steady, 1 warlike,
    // 2 peaceable, 3 grasping, 4 just); -1 with no reign. P5-11 r2 7.7: the
    // effective temper (a corruption's while it is in force).
    [[nodiscard]] virtual std::int64_t temper(std::int64_t civ) const {
        (void)civ;
        return -1;
    }
    // 7.4: added to split_permille at a crisis of civ in year `year` (P5-04a
    // 11 item 8, P5-06 audit A3: the crisis year, ctx.year() of peoples' step).
    [[nodiscard]] virtual std::int64_t split_bonus_permille(std::int64_t civ, std::int64_t year) const = 0;
    // 7.6: the serving general of civ in the war of declaration event `war`;
    // figure 0: none (skill 0).
    struct General {
        std::int64_t figure = 0, skill = 0;
    };
    [[nodiscard]] virtual General general_of(std::int64_t war, std::int64_t civ) const = 0;
    // 7.7: civ's living hero; figure 0: none (every term 0). fall_permille
    // is the chance that a failed hunt kills the hero (engineer's reading:
    // the tuning hero_fall_permille, which monsters applies).
    struct Hero {
        std::int64_t figure = 0, hunt_permille = 0, might_permille = 0, fall_permille = 0;
    };
    [[nodiscard]] virtual Hero hero_of(std::int64_t civ) const = 0;
    // 8.5: the stage's write check.
    [[nodiscard]] virtual bool figure_exists(std::int64_t figure) const = 0;
    // P5-08 7.5: civ's living champion (role 6), living caster and reigning
    // recorded ruler; 0 none. Defaults for views that keep no figures.
    [[nodiscard]] virtual std::int64_t champion_of(std::int64_t civ) const {
        (void)civ;
        return 0;
    }
    [[nodiscard]] virtual std::int64_t caster_of(std::int64_t civ) const {
        (void)civ;
        return 0;
    }
    [[nodiscard]] virtual std::int64_t ruler_figure(std::int64_t civ) const {
        (void)civ;
        return 0;
    }
    // P5-11 7.3: a figure's role, civilization, whether it lives (status 1
    // or 2) and its place of death (all 0 for an unknown id); the open kind 4
    // site whose master is the caster, or whose last master it was when it
    // has died (0 none). Defaults for views that keep no figures.
    struct Brief {
        std::int64_t role = 0, civ = 0;
        bool alive = false;
        std::int64_t death_region = 0, death_settlement = 0;
        // P5-11a 12.1: a general's skill (else 0) and the might slain so far
        // (the deed slew_might).
        std::int64_t skill = 0, slew_might = 0;
        // P5-11b 4.2: the figure's status (1 alive, 2 in exile, ...; 0 unknown).
        std::int64_t status = 0;
    };
    [[nodiscard]] virtual Brief brief(std::int64_t figure) const {
        (void)figure;
        return {};
    }
    [[nodiscard]] virtual std::int64_t caster_site(std::int64_t figure) const {
        (void)figure;
        return 0;
    }
    // P5-11 r2 7.7: civ's current reign (number 0: no reign) and the
    // corruption in force on it (corrupt_* 0: none). A default for views
    // that keep no reigns.
    // P5-11a 12.1: the drawn temper (-1 with no reign) and the corrupted
    // one while a corruption is in force (else -1).
    struct ReignBrief {
        std::int64_t number = 0, start = 0, figure = 0, corrupt_event = 0, corrupt_artifact = 0;
        std::int64_t temper = -1, corrupt_temper = -1;
    };
    [[nodiscard]] virtual ReignBrief reign_brief(std::int64_t civ) const {
        (void)civ;
        return {};
    }
    // P5-11a 12.1: max(0, year - the reign's start) x 1000 div the
    // generation of civ's race (0 with no reign); the spoils term of the
    // reign's drawn temper (0 with no reign).
    [[nodiscard]] virtual std::int64_t reign_permille(std::int64_t civ, std::int64_t year) const {
        (void)civ;
        (void)year;
        return 0;
    }
    [[nodiscard]] virtual std::int64_t spoils_permille_drawn(std::int64_t civ) const {
        (void)civ;
        return 0;
    }
    // FA-03 3.2: the living figures (status 1 or 2), ascending id, and a
    // figure's standing (all 0 for an unknown id). Defaults for views that
    // keep no figures.
    struct Standing {
        std::int64_t role = 0, civ = 0, status = 0;          // status as figure.status
        std::int64_t skill = 0, battles_won = 0, slain = 0;  // a general's skill and battles won; monsters slain
        std::int64_t tower = 0;                              // the open kind 4 site whose master it is, 0 none
        std::int64_t host = 0, place_region = 0;             // an exile's host (0 the wilds) and the region it is in
        std::int64_t deed_event = 0;                         // FA-03 3.2
        std::int64_t exile_event = 0;                        // its kind 82 `exiled`, 0 none
        bool bearer_corrupted = false;
    };
    [[nodiscard]] virtual std::vector<std::int64_t> living_figures() const { return {}; }
    [[nodiscard]] virtual Standing standing(std::int64_t figure) const {
        (void)figure;
        return {};
    }
};

}  // namespace worldgen::history
