// worldgen-cli render: the mode table of the options and the year of the great matter (spec
// docs/specs/p6-09f-audit-fixes.md sections 6, 7 and 12.3, T15 to T18).
//
// Written from the spec only; TABLE below is the table of 6.1 copied from it. The option checks run with a --db that
// does not exist: a usage error (exit 2) proves that the check comes before any file is opened, and a line without a
// fault ends at the missing file (exit 3).

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

#include "cli_test_support.hpp"
#include "png_decode.hpp"
#include "worldgen/db/reader.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/inspect/matter_index.hpp"

namespace {

using namespace clitest;
using Args = std::vector<std::string>;

constexpr std::string_view RENDER_HINT = "worldgen-cli: run 'worldgen-cli render --help' for usage\n";

struct Option {
    const char* name;   // without the dashes
    const char* value;  // nullptr: a flag
    bool map, plan, structure, sky;
    const char* need;   // in mode map; nullptr: none
};

// 6.1 rows 1 to 15, in the order in which they are checked.
constexpr Option TABLE[] = {
    {"level", "0", false, false, true, false, nullptr},
    {"no-legend", nullptr, false, true, false, false, nullptr},
    {"no-veil", nullptr, false, true, false, false, nullptr},
    {"layer", "elevation", true, false, false, false, nullptr},
    {"composite", "map", true, false, false, false, nullptr},
    {"palette", "gray", true, false, false, false, "--layer"},
    {"faded", nullptr, true, false, false, false, "--markers"},
    {"matter", nullptr, true, false, false, false, "--markers"},
    {"no-land-marks", nullptr, true, false, false, false, "--markers"},
    {"no-moods", nullptr, true, false, false, false, "--markers"},
    {"no-creatures", nullptr, true, false, false, false, "--markers"},
    {"plans", nullptr, true, false, false, false, "--composite map"},
    {"year", "0", true, false, false, false, "--composite territory or --markers"},
    {"markers", nullptr, true, false, false, false, nullptr},
    {"scale", "1", true, true, true, false, nullptr},
};

struct Mode {
    const char* selector;
    bool Option::*applies;
};
const Mode OTHER_MODES[] = {
    {"plan", &Option::plan}, {"site-plan", &Option::structure}, {"hold-plan", &Option::structure}, {"sky", &Option::sky}};

Args option_args(const Option& o) {
    Args a = {std::string("--") + o.name};
    if (o.value != nullptr) a.emplace_back(o.value);
    return a;
}

ProcessResult render(const Sandbox& sb, const Args& options) {
    Args args = {"render", "--db", u8(sb.file("no-such-world.db")), "--out", u8(sb.file("x.png"))};
    args.insert(args.end(), options.begin(), options.end());
    return sb.cli(args);
}

std::string joined(const Args& args) {
    std::string s;
    for (const std::string& a : args) s += a + " ";
    return s;
}

void check_refused(const Sandbox& sb, const Args& options, const std::string& message) {
    const std::string line = joined(options);
    CAPTURE(line);
    const ProcessResult r = render(sb, options);
    CHECK(r.exit_code == EXIT_USAGE);
    CHECK(r.out.empty());
    CHECK(r.err == "worldgen-cli: error: " + message + "\n" + std::string(RENDER_HINT));
}

// No usage error: the run ends at the world file, which is missing.
void check_accepted(const Sandbox& sb, const Args& options) {
    const std::string line = joined(options);
    CAPTURE(line);
    const ProcessResult r = render(sb, options);
    CAPTURE(r.err);
    CHECK(r.exit_code == EXIT_INPUT);
}

}  // namespace

// --- T15 --------------------------------------------------------------------------------------------------------------

TEST_CASE("cli P6-09f T15: an option that does not apply to plan, structure or sky is refused with its text") {
    Sandbox sb;
    for (const Mode& mode : OTHER_MODES) {
        const std::string select = std::string("--") + mode.selector;
        check_accepted(sb, {select, "1"});
        for (const Option& o : TABLE) {
            Args args = {select, "1"};
            const Args extra = option_args(o);
            args.insert(args.end(), extra.begin(), extra.end());
            if (o.*(mode.applies)) {
                check_accepted(sb, args);
            } else {
                check_refused(sb, args, std::string("--") + o.name + " does not apply to " + select);
            }
        }
    }
}

TEST_CASE("cli P6-09f T15: a second selector counts as 6.2 step 1 resolves it, in either order on the line") {
    Sandbox sb;
    check_refused(sb, {"--sky", "1", "--plan", "1"}, "--sky does not apply to --plan");
    check_refused(sb, {"--plan", "1", "--sky", "1"}, "--sky does not apply to --plan");
    for (const std::string select : {"--site-plan", "--hold-plan"}) {
        for (const std::string other : {"--plan", "--sky"}) {
            check_refused(sb, {select, "1", other, "1"}, other + " does not apply to " + select);
            check_refused(sb, {other, "1", select, "1"}, other + " does not apply to " + select);
        }
        // both: --plan comes first in the table
        check_refused(sb, {"--sky", "1", "--plan", "1", select, "1"}, "--plan does not apply to " + select);
    }
}

TEST_CASE("cli P6-09f T15: --level, --no-legend and --no-veil in mode map") {
    Sandbox sb;
    for (const Args& base : {Args{"--composite", "map"}, Args{"--layer", "elevation"}, Args{}}) {
        // with no selector at all too: step 3 comes before step 4
        const auto with = [&](const Args& more) {
            Args a = base;
            a.insert(a.end(), more.begin(), more.end());
            return a;
        };
        check_refused(sb, with({"--level", "0"}), "--level applies to --site-plan and --hold-plan only");
        check_refused(sb, with({"--no-legend"}), "--no-legend applies to --plan only");
        check_refused(sb, with({"--no-veil"}), "--no-veil applies to --plan only");
    }
}

TEST_CASE("cli P6-09f 6.2 step 3: of several faults the first of the table is reported, whatever the order on the line") {
    Sandbox sb;
    check_refused(sb, {"--plan", "1", "--markers", "--matter", "--level", "0"}, "--level does not apply to --plan");
    check_refused(sb, {"--plan", "1", "--markers", "--matter"}, "--matter does not apply to --plan");
    check_refused(sb, {"--sky", "1", "--scale", "1", "--year", "0", "--faded"}, "--faded does not apply to --sky");
    check_refused(sb, {"--hold-plan", "1", "--markers", "--composite", "map", "--no-veil"}, "--no-veil does not apply to --hold-plan");
    check_refused(sb, {"--composite", "map", "--no-veil", "--level", "0"}, "--level applies to --site-plan and --hold-plan only");
}

// --- T16 --------------------------------------------------------------------------------------------------------------

TEST_CASE("cli P6-09f T16: every need of mode map, unmet and met") {
    Sandbox sb;
    for (const Option& o : TABLE) {
        if (o.need == nullptr) continue;
        // `regions` meets no need; --layer elevation meets that of --palette only
        for (const Args& base : {Args{"--composite", "regions"}, Args{"--layer", "elevation"}}) {
            Args args = base;
            const Args extra = option_args(o);
            args.insert(args.end(), extra.begin(), extra.end());
            if (std::string_view(o.need) == "--layer" && base[0] == "--layer") {
                check_accepted(sb, args);
            } else {
                check_refused(sb, args, std::string("--") + o.name + " applies to " + o.need + " only");
            }
        }
    }
    // the needs that differ by composite: --plans wants map, --year wants territory
    check_refused(sb, {"--composite", "territory", "--plans"}, "--plans applies to --composite map only");
    check_refused(sb, {"--composite", "map", "--year", "0"}, "--year applies to --composite territory or --markers only");
    // met
    check_accepted(sb, {"--composite", "map", "--plans"});
    check_accepted(sb, {"--composite", "territory", "--year", "0"});
    check_accepted(sb, {"--composite", "regions", "--year", "0", "--markers"});
    check_accepted(sb, {"--layer", "elevation", "--markers", "--faded", "--matter", "--no-land-marks", "--no-moods", "--no-creatures", "--year", "0", "--palette", "gray", "--scale", "1"});
}

TEST_CASE("cli P6-09f T16: steps 2, 4 and 5 of the check and their order") {
    Sandbox sb;
    const std::string both = "render needs one of --site-plan and --hold-plan, not both";
    const std::string one = "render needs exactly one of --layer and --composite";
    check_refused(sb, {"--site-plan", "1", "--hold-plan", "1"}, both);
    check_refused(sb, {"--hold-plan", "1", "--site-plan", "1", "--matter"}, both);  // step 2 before step 3
    check_refused(sb, {}, one);
    check_refused(sb, {"--layer", "elevation", "--composite", "map"}, one);
    check_refused(sb, {"--matter"}, one);  // step 4 before step 5
    check_refused(sb, {"--markers", "--scale", "1"}, one);
    // step 5: the first of the table
    check_refused(sb, {"--composite", "map", "--year", "0", "--no-moods", "--matter"}, "--matter applies to --markers only");
    check_refused(sb, {"--composite", "map", "--matter", "--palette", "gray"}, "--palette applies to --layer only");
    // 6.3: an unmet need is reported before a bad value
    check_refused(sb, {"--composite", "nonsense", "--matter"}, "--matter applies to --markers only");
    check_refused(sb, {"--composite", "map", "--scale", "0", "--faded"}, "--faded applies to --markers only");
    check_refused(sb, {"--composite", "map", "--palette", "nonsense"}, "--palette applies to --layer only");
}

// --- T17 --------------------------------------------------------------------------------------------------------------

TEST_CASE("cli P6-09f T17: render --matter draws the final year only") {
    Sandbox sb;
    const fs::path db = sb.generate({"--seed", "0", "--map-size", "512", "--out", u8(sb.file("w.db"))});
    std::int64_t end = 0;
    {
        auto reader = worldgen::db::WorldReader::open(u8(db));
        REQUIRE(reader.ok());
        const auto text = reader.value().meta("history_end_year");
        REQUIRE(text.has_value());
        for (const char c : std::string(*text)) {
            REQUIRE((c >= '0' && c <= '9'));
            end = end * 10 + (c - '0');
        }
    }
    REQUIRE(end > 1);
    const auto number = [](std::int64_t v) { return worldgen::db::format_u64(static_cast<std::uint64_t>(v)); };
    const fs::path out = sb.file("m.png");
    const auto run = [&](const Args& more) {
        Args args = {"render", "--db", u8(db), "--composite", "map", "--markers", "--out", u8(out)};
        args.insert(args.end(), more.begin(), more.end());
        return sb.cli(args);
    };

    for (const std::int64_t year : {std::int64_t{0}, end - 1}) {
        CAPTURE(year);
        const ProcessResult r = run({"--matter", "--year", number(year)});
        CHECK(r.exit_code == EXIT_USAGE);
        CHECK(r.out.empty());
        CHECK(r.err == "worldgen-cli: error: --matter shows the final year only; --year " + number(year) + " is not the final year " +
                           number(end) + " of world file '" + u8(db) + "'\n" + std::string(RENDER_HINT));
        CHECK_FALSE(file_exists(out));
    }
    // a year beyond the history keeps its own message
    const ProcessResult beyond = run({"--matter", "--year", number(end + 1)});
    CHECK(beyond.exit_code == EXIT_USAGE);
    CHECK(starts_with(beyond.err, "worldgen-cli: error: --year " + number(end + 1) + " is outside the history of world file '" + u8(db) +
                                      "' (0 to " + number(end) + ")\n"));
    CHECK_FALSE(file_exists(out));

    const auto pixels = [&](const Args& more) {
        const ProcessResult r = run(more);
        INFO("stderr: ", r.err);
        REQUIRE(r.exit_code == EXIT_OK);
        const pngtest::Image img = pngtest::decode(read_bytes(out));
        REQUIRE(img.ok);
        fs::remove(out);
        return img.rgb;
    };
    const auto implied = pixels({"--matter"});
    const auto given = pixels({"--matter", "--year", number(end)});
    const auto without = pixels({});
    CHECK((implied == given));
    REQUIRE(implied.size() == without.size());
    CHECK((implied != without));
    // the other years still render without --matter
    CHECK(pixels({"--year", number(end - 1)}).size() == without.size());
}

// --- T18 --------------------------------------------------------------------------------------------------------------

TEST_CASE("cli P6-09f T18: matter_visible, and the help text of --matter") {
    using worldgen::inspect::matter_visible;
    for (const std::int64_t end : {std::int64_t{2000}, std::int64_t{6000}, std::int64_t{12000}}) {
        CHECK(matter_visible(end, end));
        CHECK_FALSE(matter_visible(0, end));
        CHECK_FALSE(matter_visible(end - 1, end));
        CHECK_FALSE(matter_visible(end + 1, end));
    }
    static_assert(matter_visible(6000, 6000) && !matter_visible(5999, 6000));

    Sandbox sb;
    const ProcessResult help = sb.cli({"render", "--help"});
    CHECK(help.exit_code == EXIT_OK);
    CHECK(contains(help.out,
                   "\n  --matter            with --markers, in the final year only: rings around the places of the great matter,\n"
                   "                      two cells wide of its heart and one of the others (needs the great matter record)\n"));
}
