// worldgen-cli output files (spec docs/specs/p6-09f-audit-fixes.md sections 3 to 5 and 12.3, T9 to T14): `report` and
// `render` never write over the world given with --db, foreign files named like temporaries survive, two runs on one
// output, and the faults of the replacement through the hidden option of worldgen-cli-test-hooks.
//
// Written from the spec only. The worlds are --until none and --test-pattern worlds, so every case is quick.

#include <doctest/doctest.h>

#include <cstddef>
#include <filesystem>
#include <ostream>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <vector>

#include "cli_test_support.hpp"

namespace {

using namespace clitest;
using Args = std::vector<std::string>;

constexpr std::string_view ERROR_PREFIX = "worldgen-cli: error: ";

std::string hint(const std::string& command) { return "worldgen-cli: run 'worldgen-cli " + command + " --help' for usage\n"; }

// The text of section 5.
std::string same_file_line(const std::string& out) {
    return std::string(ERROR_PREFIX) + "output '" + out + "' is the world file given with --db; choose another --out\n";
}

// Every regular file and link under dir with its bytes, by relative name.
std::map<std::string, Bytes> tree(const fs::path& dir) {
    std::map<std::string, Bytes> files;
    for (const auto& e : fs::recursive_directory_iterator(dir)) {
        files[u8(e.path().lexically_relative(dir))] = e.is_regular_file() ? read_bytes(e.path()) : Bytes{};
    }
    return files;
}

// A small world with layers (the test pattern).
fs::path pattern_world(const Sandbox& sb, const std::string& name) {
    return sb.generate({"--test-pattern", "--seed", "3", "--out", u8(sb.file(name))});
}

Args with(Args args, const Args& more) {
    args.insert(args.end(), more.begin(), more.end());
    return args;
}

// `report` in its three forms and `render` in each mode of 6.1. The plan, structure and sky forms would fail later on
// this world; the check of section 5 comes before any file is opened.
struct Command {
    const char* label;
    Args args;
};
std::vector<Command> commands() {
    return {
        {"report", {"report"}},
        {"report --history", {"report", "--history"}},
        {"report --matter", {"report", "--matter"}},
        {"render --layer", {"render", "--layer", "test.ramp"}},
        {"render --composite", {"render", "--composite", "map"}},
        {"render --plan", {"render", "--plan", "1"}},
        {"render --site-plan", {"render", "--site-plan", "1"}},
        {"render --hold-plan", {"render", "--hold-plan", "1"}},
        {"render --sky", {"render", "--sky", "1"}},
    };
}

}  // namespace

// --- T9 ---------------------------------------------------------------------------------------------------------------

TEST_CASE("cli P6-09f T9: a world named <out>.partial survives report and render to <out>") {
    Sandbox sb;
    const fs::path db = pattern_world(sb, "export.partial");
    const Bytes before = read_bytes(db);
    REQUIRE(!before.empty());
    const fs::path out = sb.file("export");
    const ProcessResult plain = sb.cli({"report", "--db", u8(db)});
    REQUIRE(plain.exit_code == EXIT_OK);

    const ProcessResult rep = sb.cli({"report", "--db", u8(db), "--out", u8(out)});
    CHECK_MESSAGE(rep.exit_code == EXIT_OK, rep.err);
    CHECK(read_text(out) == plain.out);
    CHECK(read_bytes(db) == before);
    fs::remove(out);

    const ProcessResult ren = sb.cli({"render", "--db", u8(db), "--layer", "test.ramp", "--out", u8(out)});
    CHECK_MESSAGE(ren.exit_code == EXIT_OK, ren.err);
    CHECK(png_header(read_bytes(out)).valid);
    CHECK(read_bytes(db) == before);
    const auto files = tree(sb.files());
    CHECK(files.size() == 2U);
}

// --- T10 --------------------------------------------------------------------------------------------------------------

TEST_CASE("cli P6-09f T10: an output that is the world file is refused, in every spelling, with and without --force") {
    Sandbox sb;
    const fs::path db = pattern_world(sb, "w.db");
    fs::create_directories(sb.file("sub"));
    const std::string dir = u8(sb.files());

    std::vector<std::string> spellings = {u8(db), dir + "/./w.db", dir + "/sub/../w.db"};
    std::error_code ec;
    fs::create_symlink(db, sb.file("link.db"), ec);
    if (ec) {
        MESSAGE("symbolic link skipped: it cannot be created here (", ec.message(), ")");
    } else {
        spellings.push_back(u8(sb.file("link.db")));
    }
    ec.clear();
    fs::create_hard_link(db, sb.file("hard.db"), ec);
    if (ec) {
        MESSAGE("hard link skipped: it cannot be created here (", ec.message(), ")");
    } else {
        spellings.push_back(u8(sb.file("hard.db")));
    }

    const auto before = tree(sb.files());
    for (const Command& c : commands()) {
        for (const std::string& out : spellings) {
            for (const bool force : {false, true}) {
                CAPTURE(c.label);
                CAPTURE(out);
                CAPTURE(force);
                Args args = with(c.args, {"--db", u8(db), "--out", out});
                if (force) args.push_back("--force");
                const ProcessResult r = sb.cli(args);
                CAPTURE(r.err);
                CHECK(r.exit_code == EXIT_USAGE);
                CHECK(r.out.empty());
                // '<out>' for a spelling that is not normalized: the spec does not say whether it is printed as given
                // or normalized (P0-04 amendment 4 normalizes printed paths); either is accepted there.
                const bool as_given = r.err == same_file_line(out) + hint(c.args[0]);
                const bool normal = r.err == same_file_line(u8(from_u8(out).lexically_normal())) + hint(c.args[0]);
                CHECK((as_given || normal));
            }
        }
    }
    CHECK((tree(sb.files()) == before));
}

TEST_CASE("cli P6-09f T10: a relative output, and --db given in another spelling") {
    Sandbox sb;
    const fs::path db = pattern_world(sb, "w.db");
    const Bytes before = read_bytes(db);
    RunOptions in_files;
    in_files.cwd = sb.files();
    for (const Args& paths : {Args{"--db", "w.db", "--out", "./w.db"}, Args{"--db", "./w.db", "--out", u8(db)}}) {
        for (const Args& command : {Args{"report"}, Args{"render", "--layer", "test.ramp"}}) {
            const ProcessResult r = sb.cli(with(with(command, paths), {"--force"}), in_files);
            CAPTURE(r.err);
            CHECK(r.exit_code == EXIT_USAGE);
            CHECK(contains(r.err, "' is the world file given with --db; choose another --out\n"));
        }
    }
    CHECK(read_bytes(db) == before);
    CHECK(tree(sb.files()).size() == 1U);
}

TEST_CASE("cli P6-09f 5 (D-5): a default output path that leads to the world file is refused before 'already exists'") {
    Sandbox sb;
    const fs::path db = pattern_world(sb, "w.db");
    const Bytes before = read_bytes(db);
    fs::create_directories(sb.out_dir());
    const fs::path out = sb.out_dir() / "w.test.ramp.png";
    std::error_code ec;
    fs::create_hard_link(db, out, ec);
    if (ec) {
        MESSAGE("skipped: hard links cannot be created here (", ec.message(), ")");
        return;
    }
    for (const bool force : {false, true}) {
        CAPTURE(force);
        Args args = {"render", "--db", u8(db), "--layer", "test.ramp"};
        if (force) args.push_back("--force");
        const ProcessResult r = sb.cli(args);
        CHECK(r.exit_code == EXIT_USAGE);
        CHECK(r.out.empty());
        CHECK(r.err == same_file_line(u8(out.lexically_normal())) + hint("render"));
        CHECK(read_bytes(db) == before);
        CHECK(fs::equivalent(db, out));
    }
}

// --- T11 --------------------------------------------------------------------------------------------------------------

TEST_CASE("cli P6-09f T11: --force still replaces another file; a missing --db with an existing --out is exit 3") {
    Sandbox sb;
    const fs::path db = pattern_world(sb, "w.db");
    const Bytes before = read_bytes(db);
    const std::string report = sb.cli({"report", "--db", u8(db)}).out;
    REQUIRE(!report.empty());
    const fs::path out = sb.file("other.txt");

    write_text(out, "old");
    const ProcessResult rep = sb.cli({"report", "--db", u8(db), "--out", u8(out), "--force"});
    CHECK_MESSAGE(rep.exit_code == EXIT_OK, rep.err);
    CHECK(read_text(out) == report);

    write_text(out, "old");
    const ProcessResult ren = sb.cli({"render", "--db", u8(db), "--layer", "test.ramp", "--out", u8(out), "--force"});
    CHECK_MESSAGE(ren.exit_code == EXIT_OK, ren.err);
    CHECK(png_header(read_bytes(out)).valid);

    // another world file is not the input
    const fs::path other = sb.generate({"--until", "none", "--seed", "8", "--out", u8(sb.file("other.db"))});
    const ProcessResult over = sb.cli({"report", "--db", u8(db), "--out", u8(other), "--force"});
    CHECK_MESSAGE(over.exit_code == EXIT_OK, over.err);
    CHECK(read_text(other) == report);

    write_text(out, "old");
    for (const Args& command : {Args{"report"}, Args{"render", "--layer", "test.ramp"}}) {
        for (const bool force : {false, true}) {
            CAPTURE(command[0]);
            CAPTURE(force);
            Args args = with(command, {"--db", u8(sb.file("missing.db")), "--out", u8(out)});
            if (force) args.push_back("--force");
            const ProcessResult r = sb.cli(args);
            CAPTURE(r.err);
            CHECK(r.exit_code == EXIT_INPUT);
            CHECK(read_text(out) == "old");
        }
    }
    CHECK(read_bytes(db) == before);
}

// --- T12 --------------------------------------------------------------------------------------------------------------

TEST_CASE("cli P6-09f T12: two reports to one output at once") {
    Sandbox sb;
    const fs::path db = pattern_world(sb, "w.db");
    const std::string report = sb.cli({"report", "--db", u8(db)}).out;
    REQUIRE(!report.empty());
#if defined(_WIN32)
    constexpr bool WINDOWS = true;
#else
    constexpr bool WINDOWS = false;
#endif
    for (int round = 0; round < 10; ++round) {
        CAPTURE(round);
        const fs::path dir = sb.file("t12");
        fs::create_directories(dir);
        const fs::path out = dir / "report.txt";
        if (round % 2 == 1) write_text(out, "old");
        ProcessResult results[2];
        bool failed[2] = {false, false};
        const auto run = [&](std::size_t i) {
            try {
                const fs::path io = sb.root() / (i == 0 ? "io-a" : "io-b");
                fs::create_directories(io);
                results[i] = run_process(WORLDGEN_CLI_PATH, {"report", "--db", u8(db), "--out", u8(out), "--force"}, u8(sb.cwd()),
                                         {{"UNMAPPED_BUILD_ROOT", u8(sb.root())}}, u8(io));
            } catch (...) {
                failed[i] = true;
            }
        };
        std::thread a(run, std::size_t{0});
        std::thread b(run, std::size_t{1});
        a.join();
        b.join();
        REQUIRE(!failed[0]);
        REQUIRE(!failed[1]);
        CAPTURE(results[0].err);
        CAPTURE(results[1].err);
        CHECK((results[0].exit_code == EXIT_OK || results[1].exit_code == EXIT_OK));
        for (const ProcessResult& r : results) {
            CHECK((r.exit_code == EXIT_OK || (WINDOWS && r.exit_code == EXIT_OUTPUT)));
        }
        CHECK(read_text(out) == report);
        for (const auto& [name, bytes] : tree(dir)) {
            if (name == "report.txt") continue;
            CAPTURE(name);
            // Windows only: an aside copy that an error names
            CHECK((WINDOWS && contains(name, ".replaced-") && (contains(results[0].err, name) || contains(results[1].err, name))));
        }
        fs::remove_all(dir);
    }
}

// --- T13 --------------------------------------------------------------------------------------------------------------

TEST_CASE("cli P6-09f T13: the faults of the replacement through report --test-output-faults") {
    Sandbox sb;
    const fs::path db = pattern_world(sb, "w.db");
    const std::string report = sb.cli({"report", "--db", u8(db)}).out;
    REQUIRE(!report.empty());

    struct Row {
        const char* list;
        int exit_code;
        int out;  // 0 absent, 1 old, 2 new
        bool aside_left;
        const char* text;  // a fixed part of the message of 4.1
    };
    const Row rows[] = {
        {"place", EXIT_OK, 2, false, ""},
        {"place,aside", EXIT_OUTPUT, 1, false, "; moving the existing file aside also failed: "},
        {"place,retry", EXIT_OUTPUT, 1, false, "; the existing file was put back\n"},
        {"place,retry,restore", EXIT_OUTPUT, 0, true, "; the existing file is kept as '"},
        {"place,aside-remove", EXIT_OK, 2, true, ""},
    };
    for (const Row& row : rows) {
        CAPTURE(row.list);
        const fs::path dir = sb.file("t13");
        fs::create_directories(dir);
        const fs::path out = dir / "report.txt";
        write_text(out, "the old report");
        const ProcessResult r =
            sb.hooks({"report", "--db", u8(db), "--out", u8(out), "--force", "--test-output-faults", row.list});
        CAPTURE(r.err);
        CHECK(r.exit_code == row.exit_code);
        if (row.exit_code != EXIT_OK) {
            CHECK(r.out.empty());
            CHECK(starts_with(r.err, std::string(ERROR_PREFIX) + "cannot rename '" + u8(out) + ".partial-"));
            CHECK(contains(r.err, "' to '" + u8(out) + "': "));
            CHECK(contains(r.err, row.text));
        }
        CHECK(file_exists(out) == (row.out != 0));
        if (row.out != 0) CHECK(read_text(out) == (row.out == 1 ? std::string("the old report") : report));
        std::size_t asides = 0;
        for (const auto& [name, bytes] : tree(dir)) {
            if (name == "report.txt") continue;
            CAPTURE(name);
            CHECK(starts_with(name, "report.txt.replaced-"));
            CHECK(std::string(bytes.begin(), bytes.end()) == "the old report");
            if (row.exit_code != EXIT_OK) CHECK(contains(r.err, "; the existing file is kept as '" + u8(dir / from_u8(name)) + "'\n"));
            ++asides;
        }
        CHECK(asides == (row.aside_left ? 1U : 0U));
        fs::remove_all(dir);
    }

    // no old output: nothing to move aside, exit 4, nothing left
    const fs::path fresh = sb.file("fresh.txt");
    const ProcessResult none = sb.hooks({"report", "--db", u8(db), "--out", u8(fresh), "--force", "--test-output-faults", "place"});
    CHECK(none.exit_code == EXIT_OUTPUT);
    CHECK_FALSE(file_exists(fresh));
    CHECK(tree(sb.files()).size() == 1U);

    // an unknown word, and the normal binary
    for (const char* list : {"place,foo", "replace", "place,"}) {
        CAPTURE(list);
        const ProcessResult bad = sb.hooks({"report", "--db", u8(db), "--out", u8(fresh), "--test-output-faults", list});
        CHECK(bad.exit_code == EXIT_USAGE);
        CHECK_FALSE(file_exists(fresh));
    }
    const ProcessResult normal = sb.cli({"report", "--db", u8(db), "--out", u8(fresh), "--test-output-faults", "place"});
    CHECK(normal.exit_code == EXIT_USAGE);
    CHECK(contains(normal.err, "--test-output-faults"));
    CHECK_FALSE(file_exists(fresh));
    for (const bool hooks : {false, true}) {
        const ProcessResult help = hooks ? sb.hooks({"report", "--help"}) : sb.cli({"report", "--help"});
        CHECK(help.exit_code == EXIT_OK);
        CHECK_FALSE(contains(help.out, "test-output-faults"));
    }
}

// --- T14 --------------------------------------------------------------------------------------------------------------

TEST_CASE("cli P6-09f T14: a failing command leaves foreign files named like temporaries") {
    Sandbox sb;
    const fs::path db = pattern_world(sb, "w.db");
    const fs::path out = sb.file("taken");
    write_text(out, "old");
    write_text(sb.file("taken.partial"), "foreign");
    write_text(sb.file("taken.partial-journal"), "foreign journal");
    const auto before = tree(sb.files());
    for (const Args& command :
         {Args{"report", "--db", u8(db)}, Args{"render", "--db", u8(db), "--layer", "test.ramp"}, Args{"generate", "--test-pattern", "--seed", "5"}}) {
        CAPTURE(command[0]);
        const ProcessResult exists = sb.cli(with(command, {"--out", u8(out)}));
        CAPTURE(exists.err);
        CHECK(exists.exit_code == EXIT_OUTPUT);
        CHECK((tree(sb.files()) == before));
        const ProcessResult missing = sb.cli(with(command, {"--out", u8(sb.file("no/such/taken"))}));
        CAPTURE(missing.err);
        CHECK(missing.exit_code == EXIT_OUTPUT);
        CHECK((tree(sb.files()) == before));
    }
    // and a command that succeeds leaves them too (section 3.4)
    REQUIRE(sb.cli({"report", "--db", u8(db), "--out", u8(out), "--force"}).exit_code == EXIT_OK);
    CHECK(read_text(sb.file("taken.partial")) == "foreign");
    CHECK(read_text(sb.file("taken.partial-journal")) == "foreign journal");
    fs::remove(sb.file("taken.partial-journal"));  // its name contains `.partial-`, which the sandbox refuses
}
