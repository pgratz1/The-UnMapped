// Temporary files and the replacement of an existing output (spec
// docs/specs/p6-09f-audit-fixes.md sections 3, 4, 10 and 12.2, T1 to T8):
// worldgen::db::OutputClaim on its own, and WorldWriter::finalize, which uses
// it. Written from the spec only.
//
// The expected names hold the process id; it comes from dbtest::process_id.

#include <doctest/doctest.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <ostream>  // doctest needs the full type to print strings with the MSVC STL
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include "db_test_support.hpp"
#include "worldgen/core/error.hpp"
#include "worldgen/db/db.hpp"
#include "worldgen/db/output_file.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/db/testing.hpp"

namespace {

namespace fs = std::filesystem;
using worldgen::db::ErrorCode;
using worldgen::db::OutputClaim;
using worldgen::db::Overwrite;
using worldgen::db::ReplaceFaults;
using worldgen::db::Status;
using worldgen::db::WorldWriter;
using worldgen::db::testing::FailureMode;
using worldgen::db::testing::FailurePoint;
using worldgen::db::testing::FsFaults;
using worldgen::db::testing::WriterAccess;
using Bytes = std::vector<std::uint8_t>;
using Names = std::set<std::string>;

constexpr std::uint64_t NEW_SEED = 2024;
constexpr std::uint64_t OLD_SEED = 1;

// "<pid>-<k>", the S of 3.2.
std::string suffix(std::uint64_t k) {
    return worldgen::db::format_u64(static_cast<std::uint64_t>(dbtest::process_id())) + "-" +
           worldgen::db::format_u64(k);
}
std::string partial_name(const std::string& out, std::uint64_t k) { return out + ".partial-" + suffix(k); }
std::string journal_name(const std::string& out, std::uint64_t k) { return partial_name(out, k) + "-journal"; }
std::string aside_name(const std::string& out, std::uint64_t k) { return out + ".replaced-" + suffix(k); }

std::string code_name(ErrorCode c) { return worldgen::db::error_code_name(c); }
template <class T>
std::string code_name(const worldgen::db::Result<T>& r) {
    return r.ok() ? std::string("ok") : code_name(r.code());
}
template <class T>
std::string message_of(const worldgen::db::Result<T>& r) {
    return r.ok() ? std::string() : r.error().message;
}

bool starts_with(std::string_view text, std::string_view prefix) { return text.substr(0, prefix.size()) == prefix; }
bool ends_with(std::string_view text, std::string_view end) {
    return text.size() >= end.size() && text.substr(text.size() - end.size()) == end;
}
bool contains(std::string_view text, std::string_view part) { return text.find(part) != std::string_view::npos; }

// Every file of a directory with its bytes.
std::map<std::string, Bytes> snapshot(const dbtest::TempDir& dir) {
    std::map<std::string, Bytes> files;
    for (const std::string& name : dbtest::dir_entries(dir.path())) {
        files[name] = dbtest::read_file(dir.file(name));
    }
    return files;
}

Status finalize_seed(const std::string& out, std::uint64_t seed, Overwrite overwrite, const FsFaults& faults = {}) {
    WorldWriter writer;
    dbtest::set_standard_meta(writer, seed);
    WriterAccess::set_fs_faults(writer, faults);
    return writer.finalize(out, overwrite);
}

// The bytes of a normally written world, in a directory of its own.
Bytes normal_world(std::uint64_t seed) {
    dbtest::TempDir dir("output-file-reference");
    const std::string out = dir.file("world.db");
    REQUIRE(dbtest::write_empty_world(out, seed).ok());
    return dbtest::read_file(out);
}

Bytes write_old(const std::string& out) {
    REQUIRE(dbtest::write_empty_world(out, OLD_SEED).ok());
    return dbtest::read_file(out);
}

}  // namespace

TEST_SUITE("db.output_file") {

// --- T1 -------------------------------------------------------------------

TEST_CASE("P6-09f T1: a claim's names, the empty partial, a second claim beside the first") {
    dbtest::TempDir dir("claim-names");
    const std::string out = dir.file("world.db");
    std::optional<OutputClaim> first;
    {
        auto r = OutputClaim::create(out, 0644U);
        REQUIRE_MESSAGE(r.ok(), message_of(r));
        first.emplace(std::move(r).value());
    }
    CHECK(first->partial_utf8() == partial_name(out, 0));
    CHECK(first->aside_utf8() == aside_name(out, 0));
    REQUIRE(dbtest::exists(partial_name(out, 0)));
    CHECK(dbtest::read_file(partial_name(out, 0)).empty());
    CHECK(dbtest::dir_entries(dir.path()) == Names{"world.db.partial-" + suffix(0)});

    std::optional<OutputClaim> second;
    {
        auto r = OutputClaim::create(out, 0644U);
        REQUIRE_MESSAGE(r.ok(), message_of(r));
        second.emplace(std::move(r).value());
    }
    CHECK(second->partial_utf8() == partial_name(out, 1));
    CHECK(second->aside_utf8() == aside_name(out, 1));
    CHECK(dbtest::dir_entries(dir.path()) == Names{"world.db.partial-" + suffix(0), "world.db.partial-" + suffix(1)});

    SUBCASE("the first goes: the second's file stays") {
        first.reset();
        CHECK(dbtest::dir_entries(dir.path()) == Names{"world.db.partial-" + suffix(1)});
        // k starts at 0 in every call of create (3.2)
        auto again = OutputClaim::create(out, 0644U);
        REQUIRE(again.ok());
        CHECK(again.value().partial_utf8() == partial_name(out, 0));
    }
    SUBCASE("the second goes: the first's file stays") {
        second.reset();
        CHECK(dbtest::dir_entries(dir.path()) == Names{"world.db.partial-" + suffix(0)});
    }
    first.reset();
    second.reset();
    CHECK(dbtest::dir_entries(dir.path()).empty());
}

TEST_CASE("P6-09f 3.1: the destructor removes the partial and its journal, nothing else; a moved-from claim owns nothing") {
    dbtest::TempDir dir("claim-destructor");
    const std::string out = dir.file("world.db");
    {
        auto r = OutputClaim::create(out, 0644U);
        REQUIRE(r.ok());
        {
            const OutputClaim moved = std::move(r).value();
            CHECK(moved.partial_utf8() == partial_name(out, 0));
            CHECK(dbtest::exists(partial_name(out, 0)));
            dbtest::write_file(partial_name(out, 0), Bytes{1, 2, 3});
            dbtest::write_file(journal_name(out, 0), Bytes{4});
            dbtest::write_file(aside_name(out, 0), Bytes{5, 6});
            dbtest::write_file(out + ".partial", Bytes{7});
        }
        const Names left = {"world.db.partial", "world.db.replaced-" + suffix(0)};
        CHECK(dbtest::dir_entries(dir.path()) == left);
        // a file that now takes the name is not the claim's: the moved-from object leaves it
        dbtest::write_file(partial_name(out, 0), Bytes{8});
    }
    CHECK(dbtest::read_file(partial_name(out, 0)) == Bytes{8});
    CHECK(dbtest::read_file(aside_name(out, 0)) == Bytes{5, 6});
}

TEST_CASE("P6-09f 3.1, 4.1: place puts the partial's bytes at <out>; a placed claim removes nothing") {
    for (const bool replace : {false, true}) {
        CAPTURE(replace);
        dbtest::TempDir dir("claim-place");
        const std::string out = dir.file("out.txt");
        if (replace) {
            dbtest::write_file(out, Bytes{9, 9, 9, 9});
        }
        {
            auto r = OutputClaim::create(out, 0644U);
            REQUIRE(r.ok());
            OutputClaim claim = std::move(r).value();
            dbtest::write_file(claim.partial_utf8(), Bytes{1, 2, 3});
            const Status placed = claim.place(replace);
            CHECK_MESSAGE(placed.ok(), message_of(placed));
            CHECK(dbtest::dir_entries(dir.path()) == Names{"out.txt"});
            // another writer's file under the released name
            dbtest::write_file(partial_name(out, 0), Bytes{8});
        }
        CHECK(dbtest::read_file(out) == Bytes{1, 2, 3});
        CHECK(dbtest::read_file(partial_name(out, 0)) == Bytes{8});
    }
}

#if !defined(_WIN32)
TEST_CASE("P6-09f 3.3, 11 (L-F1): the partial and the world file have mode 0644 less the umask") {
    dbtest::TempDir dir("claim-mode");
    const std::string out = dir.file("world.db");
    // An ofstream creates with 0666 less the umask; 0644 less the umask is that without the write bits of group and others.
    const std::string probe = dir.file("probe");
    dbtest::write_file(probe, Bytes{1});
    const auto perms_of = [](const std::string& p) { return fs::status(worldgen::db::path_from_utf8(p)).permissions(); };
    const fs::perms expected = perms_of(probe) & ~(fs::perms::group_write | fs::perms::others_write);
    {
        auto r = OutputClaim::create(out, 0644U);
        REQUIRE(r.ok());
        CHECK(perms_of(r.value().partial_utf8()) == expected);
    }
    REQUIRE(dbtest::write_empty_world(out, NEW_SEED).ok());
    CHECK(perms_of(out) == expected);
}
#endif

// --- T2, T3 ---------------------------------------------------------------

TEST_CASE("P6-09f T2: foreign temporary files survive byte for byte and do not affect the world") {
    const Bytes expected = normal_world(NEW_SEED);
    for (const Overwrite overwrite : {Overwrite::refuse, Overwrite::replace}) {
        CAPTURE(static_cast<int>(overwrite));
        dbtest::TempDir dir("foreign-survive");
        const std::string out = dir.file("world.db");
        if (overwrite == Overwrite::replace) {
            REQUIRE(write_old(out) != expected);
        }
        REQUIRE(dbtest::write_empty_world(out + ".partial", 77).ok());  // a world of another seed
        dbtest::write_file(out + ".partial-journal", Bytes(1536, 0x5A));
        dbtest::write_file(partial_name(out, 0), Bytes(700, 0xC3));
        std::map<std::string, Bytes> want = snapshot(dir);
        want["world.db"] = expected;

        const Status status = finalize_seed(out, NEW_SEED, overwrite);
        CHECK_MESSAGE(status.ok(), message_of(status));
        CHECK((snapshot(dir) == want));
    }
}

TEST_CASE("P6-09f T3: a foreign journal or aside file of a suffix makes finalize take the next one") {
    const Bytes expected = normal_world(NEW_SEED);
    for (const bool journal : {true, false}) {
        for (const Overwrite overwrite : {Overwrite::refuse, Overwrite::replace}) {
            CAPTURE(journal);
            CAPTURE(static_cast<int>(overwrite));
            dbtest::TempDir dir("foreign-suffix");
            const std::string out = dir.file("world.db");
            const std::string foreign = journal ? journal_name(out, 0) : aside_name(out, 0);
            dbtest::write_file(foreign, Bytes(512, 0x11));
            {
                auto r = OutputClaim::create(out, 0644U);
                REQUIRE(r.ok());
                CHECK(r.value().partial_utf8() == partial_name(out, 1));
                CHECK_FALSE(dbtest::exists(partial_name(out, 0)));  // the empty partial of k = 0 is removed again
            }
            if (overwrite == Overwrite::replace) {
                (void)write_old(out);
            }
            FsFaults faults;
            faults.failing_renames = overwrite == Overwrite::replace ? 1U : 0U;  // replace: through the aside name too
            const Status status = finalize_seed(out, NEW_SEED, overwrite, faults);
            CHECK_MESSAGE(status.ok(), message_of(status));
            CHECK(dbtest::read_file(out) == expected);
            CHECK(dbtest::read_file(foreign) == Bytes(512, 0x11));
            CHECK(dbtest::dir_entries(dir.path()).size() == 2U);
        }
    }
}

TEST_CASE("P6-09f 3.3 step 2, 3: a directory or a dangling symbolic link at a name counts as taken") {
    dbtest::TempDir dir("foreign-kinds");
    const std::string out = dir.file("world.db");
    fs::create_directory(worldgen::db::path_from_utf8(partial_name(out, 0)));
    fs::create_directory(worldgen::db::path_from_utf8(aside_name(out, 1)));
    std::uint64_t k = 2;
    const fs::path target = dir.path() / "nowhere";
    std::error_code ec;
    fs::create_symlink(target, worldgen::db::path_from_utf8(partial_name(out, 2)), ec);
    if (ec) {
        MESSAGE("symbolic links skipped: they cannot be created here (", ec.message(), ")");
    } else {
        fs::create_symlink(target, worldgen::db::path_from_utf8(journal_name(out, 3)), ec);
        REQUIRE(!ec);
        k = 4;
    }
    const Names before = dbtest::dir_entries(dir.path());
    {
        auto r = OutputClaim::create(out, 0644U);
        REQUIRE_MESSAGE(r.ok(), message_of(r));
        CHECK(r.value().partial_utf8() == partial_name(out, k));
    }
    CHECK(dbtest::dir_entries(dir.path()) == before);
    CHECK_FALSE(fs::exists(target));
}

// --- T4 -------------------------------------------------------------------

TEST_CASE("P6-09f T4: with 100 suffixes taken nothing is written, removed or changed") {
    dbtest::TempDir dir("foreign-hundred");
    const std::string out = dir.file("world.db");
    for (std::uint64_t k = 0; k < 100; ++k) {
        const Bytes mark = {static_cast<std::uint8_t>(k), 0xEE};
        // the three ways a suffix is taken, in turn
        dbtest::write_file(k % 3U == 0U ? partial_name(out, k) : k % 3U == 1U ? journal_name(out, k) : aside_name(out, k), mark);
    }
    const auto before = snapshot(dir);
    REQUIRE(before.size() == 100U);
    const std::string expected = "cannot create a temporary file beside '" + out + "': 100 names are taken";

    const auto claim = OutputClaim::create(out, 0644U);
    CHECK(code_name(claim) == code_name(ErrorCode::output_write_failed));
    CHECK(message_of(claim) == expected);
    CHECK((snapshot(dir) == before));

    for (const Overwrite overwrite : {Overwrite::refuse, Overwrite::replace}) {
        const Status status = finalize_seed(out, NEW_SEED, overwrite);
        CHECK(code_name(status) == code_name(ErrorCode::output_write_failed));
        CHECK(message_of(status) == expected);
        CHECK((snapshot(dir) == before));
    }

    // k = 99 is the last one tried: with it free the claim is made
    REQUIRE(fs::remove(worldgen::db::path_from_utf8(partial_name(out, 99))));
    const auto last = OutputClaim::create(out, 0644U);
    REQUIRE_MESSAGE(last.ok(), message_of(last));
    CHECK(last.value().partial_utf8() == partial_name(out, 99));
}

TEST_CASE("P6-09f 3.3 step 2: any other failure to create names the partial") {
    dbtest::TempDir dir("claim-no-parent");
    const std::string out = dir.file("missing/world.db");
    const auto claim = OutputClaim::create(out, 0644U);
    CHECK(code_name(claim) == code_name(ErrorCode::output_write_failed));
    const std::string start = "cannot create '" + partial_name(out, 0) + "': ";
    CHECK_MESSAGE(starts_with(message_of(claim), start), message_of(claim));
    CHECK(message_of(claim).size() > start.size());
    CHECK(dbtest::dir_entries(dir.path()).empty());
}

// --- T5 -------------------------------------------------------------------

TEST_CASE("P6-09f T5: two writers of one output at once") {
    constexpr std::uint64_t SEEDS[2] = {11, 22};
    const Bytes worlds[2] = {normal_world(SEEDS[0]), normal_world(SEEDS[1])};
    REQUIRE(worlds[0] != worlds[1]);
    for (const Overwrite overwrite : {Overwrite::refuse, Overwrite::replace}) {
        for (int round = 0; round < 12; ++round) {
            CAPTURE(static_cast<int>(overwrite));
            CAPTURE(round);
            dbtest::TempDir dir("two-writers");
            const std::string out = dir.file("world.db");
            if (overwrite == Overwrite::replace && round % 2 == 1) {
                (void)write_old(out);
            }
            // Each thread writes only its own slot; the checks run after the join (no doctest assertion in a thread).
            std::string codes[2];
            std::string messages[2];
            std::atomic<int> ready{0};
            const auto run = [&](std::size_t i) {
                try {
                    WorldWriter writer;
                    dbtest::set_standard_meta(writer, SEEDS[i]);
                    ready.fetch_add(1);
                    while (ready.load() < 2) {
                        std::this_thread::yield();
                    }
                    const Status status = writer.finalize(out, overwrite);
                    codes[i] = code_name(status);
                    messages[i] = message_of(status);
                } catch (...) {
                    codes[i] = "exception";
                    ready.fetch_add(1);  // never leave the other thread waiting
                }
            };
            std::thread a(run, std::size_t{0});
            std::thread b(run, std::size_t{1});
            a.join();
            b.join();
            CAPTURE(codes[0]);
            CAPTURE(codes[1]);
            CAPTURE(messages[0]);
            CAPTURE(messages[1]);

            CHECK((codes[0] == "ok" || codes[1] == "ok"));
            const Bytes got = dbtest::read_file(out);
            CHECK(((codes[0] == "ok" && got == worlds[0]) || (codes[1] == "ok" && got == worlds[1])));
#if defined(_WIN32)
            constexpr bool WINDOWS = true;
#else
            constexpr bool WINDOWS = false;
#endif
            for (const std::string& code : codes) {
                const bool lost = (overwrite == Overwrite::refuse && code == code_name(ErrorCode::output_exists)) ||
                                  (WINDOWS && code == code_name(ErrorCode::output_rename_failed));
                CHECK((code == "ok" || lost));
            }
            for (const std::string& name : dbtest::dir_entries(dir.path())) {
                if (name == "world.db") {
                    continue;
                }
                CAPTURE(name);
                // Windows only: an aside copy that an error names
                const bool named = contains(messages[0], name) || contains(messages[1], name);
                CHECK((WINDOWS && contains(name, ".replaced-") && named));
            }
        }
    }
}

// --- T6, T7 ---------------------------------------------------------------

struct FaultRow {
    const char* label;
    bool aside_error;
    bool retry_error;
    bool restore_error;
    bool aside_remove_error;
    bool ok;
    int out;          // 0 absent, 1 the old bytes, 2 the new bytes
    bool aside_left;  // the aside copy holds the old bytes
};

constexpr FaultRow FAULT_ROWS[] = {
    {"none", false, false, false, false, true, 2, false},
    {"aside", true, false, false, false, false, 1, false},
    {"retry", false, true, false, false, false, 1, false},
    {"retry, restore", false, true, true, false, false, 0, true},
    {"aside-remove", false, false, false, true, true, 2, true},
};

void set_faults(ReplaceFaults& f, const FaultRow& row) {
    f.failing_renames = 1;
    f.aside_error = row.aside_error;
    f.retry_error = row.retry_error;
    f.restore_error = row.restore_error;
    f.aside_remove_error = row.aside_remove_error;
}

// The message of 4.1 for an error row; the system messages between its fixed parts are not pinned.
void check_replace_message(const std::string& message, const std::string& out, const FaultRow& row) {
    CAPTURE(message);
    CHECK(starts_with(message, "cannot rename '" + partial_name(out, 0) + "' to '" + out + "': "));
    CHECK(contains(message, "; moving the existing file aside also failed: ") == row.aside_error);
    CHECK(contains(message, "; the retry failed: ") == row.retry_error);
    CHECK(ends_with(message, "; the existing file was put back") == (row.retry_error && !row.restore_error));
    CHECK(ends_with(message, "; the existing file is kept as '" + aside_name(out, 0) + "'") == row.restore_error);
}

void check_fault_row(const dbtest::TempDir& dir, const std::string& out, const Status& status, const FaultRow& row,
                     const Bytes& old_bytes, const Bytes& new_bytes) {
    CHECK(code_name(status) == (row.ok ? std::string("ok") : code_name(ErrorCode::output_rename_failed)));
    if (!status.ok()) {
        check_replace_message(status.error().message, out, row);
    }
    std::map<std::string, Bytes> want;
    if (row.out != 0) {
        want["world.db"] = row.out == 1 ? old_bytes : new_bytes;
    }
    if (row.aside_left) {
        want["world.db.replaced-" + suffix(0)] = old_bytes;
    }
    CHECK((snapshot(dir) == want));  // no partial in any row
}

TEST_CASE("P6-09f T6: faults while replacing an old output: its bytes always exist somewhere (finalize)") {
    const Bytes new_bytes = normal_world(NEW_SEED);
    for (const FaultRow& row : FAULT_ROWS) {
        CAPTURE(row.label);
        dbtest::TempDir dir("faults-finalize");
        const std::string out = dir.file("world.db");
        const Bytes old_bytes = write_old(out);
        REQUIRE(old_bytes != new_bytes);
        FsFaults faults;
        set_faults(faults, row);
        const Status status = finalize_seed(out, NEW_SEED, Overwrite::replace, faults);
        check_fault_row(dir, out, status, row, old_bytes, new_bytes);
    }
}

TEST_CASE("P6-09f T6: the same rows for OutputClaim::place") {
    const Bytes old_bytes(100, 0x01);
    const Bytes new_bytes(60, 0x02);
    for (const FaultRow& row : FAULT_ROWS) {
        CAPTURE(row.label);
        dbtest::TempDir dir("faults-place");
        const std::string out = dir.file("world.db");
        dbtest::write_file(out, old_bytes);
        ReplaceFaults faults;
        set_faults(faults, row);
        std::optional<Status> status;
        {
            auto r = OutputClaim::create(out, 0644U);
            REQUIRE(r.ok());
            OutputClaim claim = std::move(r).value();
            dbtest::write_file(claim.partial_utf8(), new_bytes);
            status.emplace(claim.place(true, faults));
        }
        check_fault_row(dir, out, *status, row, old_bytes, new_bytes);
    }
}

TEST_CASE("P6-09f 4.3: the fault flags matter only when the first rename fails") {
    const Bytes new_bytes = normal_world(NEW_SEED);
    dbtest::TempDir dir("faults-idle");
    const std::string out = dir.file("world.db");
    (void)write_old(out);
    FsFaults faults;
    faults.aside_error = true;
    faults.retry_error = true;
    faults.restore_error = true;
    faults.aside_remove_error = true;
    const Status status = finalize_seed(out, NEW_SEED, Overwrite::replace, faults);
    CHECK_MESSAGE(status.ok(), message_of(status));
    CHECK(dbtest::read_file(out) == new_bytes);
    CHECK(dbtest::dir_entries(dir.path()) == Names{"world.db"});
}

TEST_CASE("P6-09f T7: a failing rename with no old output, and under refuse") {
    for (const Overwrite overwrite : {Overwrite::refuse, Overwrite::replace}) {
        CAPTURE(static_cast<int>(overwrite));
        dbtest::TempDir dir("faults-no-output");
        const std::string out = dir.file("world.db");
        FsFaults faults;
        faults.failing_renames = 1;
        const Status status = finalize_seed(out, NEW_SEED, overwrite, faults);
        CHECK(code_name(status) == code_name(ErrorCode::output_rename_failed));
        // step 2 returns `first` alone: no fallback ran
        const std::string message = message_of(status);
        CAPTURE(message);
        CHECK(starts_with(message, "cannot rename '" + partial_name(out, 0) + "' to '" + out + "': "));
        CHECK_FALSE(contains(message, "; "));
        CHECK(dbtest::dir_entries(dir.path()).empty());
    }
}

TEST_CASE("P6-09f 4.1 step 2: no fallback under refuse, nor for an <out> that is not a regular file") {
    ReplaceFaults faults;
    faults.failing_renames = 1;
    SUBCASE("refuse, a file at <out>") {
        dbtest::TempDir dir("no-fallback-refuse");
        const std::string out = dir.file("world.db");
        dbtest::write_file(out, Bytes{1, 2});
        auto r = OutputClaim::create(out, 0644U);
        REQUIRE(r.ok());
        const Status status = r.value().place(false, faults);
        CHECK(code_name(status) == code_name(ErrorCode::output_rename_failed));
        CHECK_FALSE(contains(message_of(status), "; "));
        CHECK(dbtest::read_file(out) == Bytes{1, 2});
        CHECK_FALSE(dbtest::exists(aside_name(out, 0)));
    }
    SUBCASE("replace, a directory at <out>") {
        dbtest::TempDir dir("no-fallback-directory");
        const std::string out = dir.file("world.db");
        fs::create_directory(worldgen::db::path_from_utf8(out));
        {
            auto r = OutputClaim::create(out, 0644U);
            REQUIRE(r.ok());
            const Status status = r.value().place(true, faults);
            CHECK(code_name(status) == code_name(ErrorCode::output_rename_failed));
            CHECK_FALSE(contains(message_of(status), "; "));
        }
        CHECK(fs::is_directory(worldgen::db::path_from_utf8(out)));
        CHECK(dbtest::dir_entries(dir.path()) == Names{"world.db"});
    }
}

// --- T8 -------------------------------------------------------------------

TEST_CASE("P6-09f T8: a failure at any point leaves the directory as it was, a foreign .partial included") {
    constexpr FailurePoint POINTS[] = {FailurePoint::after_meta, FailurePoint::after_integrity_check,
                                       FailurePoint::after_vacuum, FailurePoint::after_close, FailurePoint::after_verify};
    for (const Overwrite overwrite : {Overwrite::refuse, Overwrite::replace}) {
        dbtest::TempDir dir("failure-points");
        const std::string out = dir.file("world.db");
        if (overwrite == Overwrite::replace) {
            (void)write_old(out);
        }
        dbtest::write_file(out + ".partial", Bytes(300, 0x77));
        const auto before = snapshot(dir);
        for (const FailurePoint point : POINTS) {
            for (const FailureMode mode : {FailureMode::throw_fatal, FailureMode::return_error}) {
                CAPTURE(static_cast<int>(overwrite));
                CAPTURE(static_cast<int>(point));
                CAPTURE(static_cast<int>(mode));
                WorldWriter writer;
                dbtest::set_standard_meta(writer, NEW_SEED);
                WriterAccess::set_failure_point(writer, point, mode);
                if (mode == FailureMode::throw_fatal) {
                    CHECK_THROWS_AS((void)writer.finalize(out, overwrite), worldgen::FatalError);
                } else {
                    CHECK(code_name(writer.finalize(out, overwrite)) == code_name(ErrorCode::output_write_failed));
                }
                CHECK((snapshot(dir) == before));  // while the writer still lives
            }
        }
    }
}

}  // TEST_SUITE
