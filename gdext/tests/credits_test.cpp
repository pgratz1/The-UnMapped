// Spec V3D-09 10.1 (built id, interface: spec id + 3): U115 (spec U112), the
// credits file (credits.hpp; make_credits.py writes the same bytes).

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "terrain/credits.hpp"

using namespace unmapped::terrain;

namespace {

std::filesystem::path assets_dir() { return std::filesystem::path(UNMAPPED_ART_DIR); }

}  // namespace

TEST_CASE("U115 (spec U112) credits: the format of 6.4 and the committed CREDITS.txt") {
    const std::string manifest = R"(version = 2
[[asset]]
name = "lp_oak_2"
licence = "CC-BY-4.0"
source = "Sketchfab"
title = "Oak trees pack"
author = "LOLIPOP"
attribution = "This work is based on \"Oak trees pack\" by LOLIPOP licensed under CC-BY-4.0"
changes = "Converted to glb."
[[asset]]
name = "lp_oak_1"
licence = "CC-BY-4.0"
source = "Sketchfab"
title = "Oak trees pack"
author = "LOLIPOP"
attribution = "This work is based on \"Oak trees pack\" by LOLIPOP licensed under CC-BY-4.0"
changes = "Converted to glb; impostors rebaked."
[[asset]]
name = "dead_1"
licence = "CC-BY-4.0"
title = "Dead Trees Demo"
author = "Quadra3D"
attribution = "Dead Trees Demo by Quadra3D, CC-BY-4.0"
changes = "LODs reduced."
[[asset]]
name = "wl_spruce"
licence = "CC0-1.0"
source = "WOODLAND"
author = "Outobugi"
licence_confirmed = "2026-12-17"
set = "Spruces"
statement_date = "2026-11-27"
[[asset]]
name = "wl_aspen"
licence = "CC0-1.0"
source = "WOODLAND"
author = "Outobugi"
licence_confirmed = "2026-12-17"
set = "Aspen"
statement_date = "2026-11-27"
[[asset]]
name = "sc_bracken"
licence = "CC0-1.0"
source = "Sketchfab, ffishAsia"
author = "ffishAsia"
[[asset]]
name = "old_statement"
licence = "author-statement"
source = "WOODLAND"
set = "Juniper"
[[asset]]
name = "fern_02"
licence = "CC0-1.0"
source = "Poly Haven"
[[asset]]
name = "boulder_01"
licence = "CC0-1.0"
source = "Poly Haven"
[[asset]]
name = "Grass004"
licence = "CC0-1.0"
source = "ambientCG"
[[asset]]
name = "nc_thing"
licence = "CC-BY-NC-4.0"
)";
    std::string error;
    const auto assets = credit_assets(manifest, &error);
    REQUIRE_MESSAGE(assets.has_value(), error);
    CHECK(assets->size() == 11);
    const std::string want =
        "Credits for the assets under game/assets/. Generated from the manifests by make_credits.py; do not edit.\n"
        "\n"
        "Attribution required\n"
        "--------------------\n"
        "Dead Trees Demo by Quadra3D, CC-BY-4.0 Modified: LODs reduced.\n"
        "  Used as: dead_1\n"
        "\n"
        // As built: one entry per (title, author, changes), so a pack's
        // derived assets keep their own changes.
        "This work is based on \"Oak trees pack\" by LOLIPOP licensed under CC-BY-4.0 Modified: Converted to glb.\n"
        "  Used as: lp_oak_2\n"
        "\n"
        "This work is based on \"Oak trees pack\" by LOLIPOP licensed under CC-BY-4.0 Modified: Converted to glb; impostors rebaked.\n"
        "  Used as: lp_oak_1\n"
        "\n"
        // As built (2026-12-19): no section for the author's statement; a
        // CC0 asset is credited to its author (unless the source names
        // him) with the date of his confirmation, and named by its set.
        "CC0 1.0 (no attribution required; listed with thanks)\n"
        "-----------------------------------------------------\n"
        "Poly Haven: boulder_01, fern_02\n"
        "Sketchfab, ffishAsia: sc_bracken\n"
        "WOODLAND by Outobugi: Aspen, Spruces (confirmed CC0 by the author on 2026-12-17)\n"
        "ambientCG: Grass004\n";
    CHECK(credits_text(*assets) == want);
    // A section with no entries is left out.
    const auto only_cc0 = credit_assets("[[asset]]\nname = \"a\"\nlicence = \"CC0-1.0\"\nsource = \"Poly Haven\"\n", &error);
    REQUIRE(only_cc0.has_value());
    CHECK(credits_text(*only_cc0) == std::string(CREDITS_HEADER) +
                                         "\n\nCC0 1.0 (no attribution required; listed with thanks)\n"
                                         "-----------------------------------------------------\nPoly Haven: a\n");
    CHECK(credits_text({}) == std::string(CREDITS_HEADER) + "\n");
    CHECK(!credit_assets("not toml = = =", &error).has_value());

    // The committed manifests against the committed credits file.
    const auto text = credits_for_tree(assets_dir(), &error);
    REQUIRE_MESSAGE(text.has_value(), error);
    CHECK(text->find("Poly Haven: ") != std::string::npos);
    CHECK(text->find("ambientCG: ") != std::string::npos);
    const std::filesystem::path committed = assets_dir() / CREDITS_FILE;
    if (!std::filesystem::exists(committed)) {
        // Written by the asset prep's last step (make_credits.py); until it is committed there is nothing to compare.
        MESSAGE("game/assets/CREDITS.txt is not committed yet: run gdext/tools/vegetation_prep/make_credits.py");
        return;
    }
    std::ifstream in(committed, std::ios::binary);
    const std::string file((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK_MESSAGE(file == *text, "game/assets/CREDITS.txt differs from the manifests: run make_credits.py");
}
