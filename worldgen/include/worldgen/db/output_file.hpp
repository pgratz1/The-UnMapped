#pragma once

// Temporary files beside an output, and the step that moves a finished file
// into place (spec P6-09f sections 3 and 4). One implementation for
// WorldWriter::finalize and for the files worldgen-cli writes.
//
// Names, for an output <out> and the suffix S = <pid>-<k> (the process id and
// an attempt counter, canonical decimals):
//   <out>.partial-<S>           the partial, created exclusively
//   <out>.partial-<S>-journal   its journal, named by SQLite
//   <out>.replaced-<S>          the aside copy of a replaced <out> (place)
// The process id reaches file names and error messages only, never a world.

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

#include "worldgen/db/result.hpp"

namespace worldgen::db {

// TEST SUPPORT ONLY: simulated faults of OutputClaim::place (P6-09f 4.3).
// All off by default. A simulated call does not touch the filesystem and
// reports permission denied. The flags matter only when the first rename
// fails, so a test sets failing_renames = 1 with them.
struct ReplaceFaults {
    std::uint32_t failing_renames = 0;  // the first n rename calls fail, in call order
    bool aside_error = false;           // moving the existing <out> aside fails
    bool retry_error = false;           // the second rename of the partial fails
    bool restore_error = false;         // moving the aside copy back fails
    bool aside_remove_error = false;    // removing the aside copy after a successful retry fails
};

// The claim of one run on one suffix S of <out>. While its partial exists, no
// other run that follows the same rules can take S, so the journal and the
// aside name of S belong to the claim too. Every other file, whatever its
// name, is left alone.
class OutputClaim {
public:
    // Claims the first free suffix, k = 0 to 99, by creating the partial
    // exclusively as an empty file (P6-09f 3.3). A suffix whose journal or
    // aside name is in use counts as taken. output_write_failed if the
    // partial cannot be created or all 100 names are taken.
    // mode is the POSIX creation mode of the partial, less the umask, and so
    // the mode of a new <out>; it is ignored on Windows. WorldWriter passes
    // 0644, the mode SQLite gives a file it creates (L-F1); worldgen-cli
    // passes 0666, the mode std::ofstream gives one (L-F14).
    // Precondition: out_utf8 is accepted by path_from_utf8 and not empty.
    [[nodiscard]] static Result<OutputClaim> create(std::string_view out_utf8, std::uint32_t mode);

    OutputClaim(OutputClaim&& other) noexcept;
    OutputClaim& operator=(OutputClaim&& other) noexcept;
    OutputClaim(const OutputClaim&) = delete;
    OutputClaim& operator=(const OutputClaim&) = delete;
    // Unless placed: removes the partial and its journal, nothing else.
    ~OutputClaim();

    [[nodiscard]] const std::string& partial_utf8() const noexcept { return partial_utf8_; }
    [[nodiscard]] const std::string& aside_utf8() const noexcept { return aside_utf8_; }

    // Renames the partial to <out> (P6-09f 4.1). The caller has made its own
    // last check that <out> does not exist when replace is false.
    //
    // If the rename fails, replace is true, <out> is a regular file and the
    // fallback is enabled (always on Windows; elsewhere only when the failure
    // was simulated through faults), <out> is moved to the aside name and the
    // rename is tried once more; then the aside copy is removed (if that
    // fails it stays, and the result is still Ok), or moved back if the retry
    // failed. Every error is output_rename_failed, and after every error the
    // bytes of the old <out> exist, at <out> or at the aside name that the
    // message gives. FatalError if the claim was placed or moved from.
    [[nodiscard]] Status place(bool replace, const ReplaceFaults& faults = {});

private:
    enum class State : std::uint8_t {
        idle,     // owns no file
        created,  // owns the partial only
        claimed,  // owns the partial and the journal and aside names
    };

    OutputClaim(std::string_view out_utf8, const std::string& suffix);
    void release() noexcept;

    State state_ = State::idle;
    std::string out_utf8_;
    std::string partial_utf8_;
    std::string aside_utf8_;
    std::filesystem::path out_;
    std::filesystem::path partial_;
    std::filesystem::path journal_;
    std::filesystem::path aside_;
};

}  // namespace worldgen::db
