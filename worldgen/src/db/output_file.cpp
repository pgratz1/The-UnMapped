// Temporary output files and the rename into place (spec P6-09f 3, 4).

#include "worldgen/db/output_file.hpp"

#include <cerrno>
#include <optional>
#include <system_error>
#include <utility>

#include "worldgen/core/error.hpp"
#include "worldgen/db/schema.hpp"
#include "worldgen/db/utf8_path.hpp"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdio>
#else
#include <fcntl.h>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace worldgen::db {

namespace fs = std::filesystem;

namespace {

constexpr std::uint32_t MAX_ATTEMPTS = 100;  // P6-09f D-7

std::uint64_t process_id() noexcept {
#if defined(_WIN32)
    return static_cast<std::uint64_t>(GetCurrentProcessId());
#else
    return static_cast<std::uint64_t>(getpid());
#endif
}

// Creates path as an empty file, failing with EEXIST if anything has the name.
struct Creation {
    int error = 0;         // errno value, 0 for success
    bool created = false;  // the file was created (true with an error if closing it failed)
};

// mode is the POSIX creation mode, before the umask; Windows has none.
Creation create_exclusively(const fs::path& path, [[maybe_unused]] std::uint32_t mode) noexcept {
#if defined(_WIN32)
    std::FILE* file = nullptr;
    const errno_t error = _wfopen_s(&file, path.c_str(), L"wbx");
    if (error != 0 || file == nullptr) {
        return Creation{error != 0 ? static_cast<int>(error) : EIO, false};
    }
    const bool closed = std::fclose(file) == 0;
#else
    const int fd =
        ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, static_cast<mode_t>(mode));
    if (fd < 0) {
        return Creation{errno, false};
    }
    const bool closed = ::close(fd) == 0;
#endif
    return Creation{closed ? 0 : errno, true};
}

// Anything at path, a dangling symbolic link included.
bool name_in_use(const fs::path& path) noexcept {
    std::error_code ec;
    return fs::exists(fs::symlink_status(path, ec));
}

// The rename calls of one place(), real or simulated.
class Renames {
public:
    explicit Renames(std::uint32_t failing) noexcept : failing_(failing) {}

    // rename(from, to), or a simulated failure.
    std::error_code run(const fs::path& from, const fs::path& to, bool fault) {
        if (failing_ > 0U) {
            --failing_;
            fault = true;
        }
        if (fault) {
            return std::make_error_code(std::errc::permission_denied);
        }
        std::error_code ec;
        fs::rename(from, to, ec);
        return ec;
    }

private:
    std::uint32_t failing_;
};

Error rename_error(std::string message) {
    return Error{ErrorCode::output_rename_failed, std::move(message)};
}

}  // namespace

OutputClaim::OutputClaim(std::string_view out_utf8, const std::string& suffix)
    : out_utf8_(out_utf8),
      partial_utf8_(out_utf8_ + ".partial-" + suffix),
      aside_utf8_(out_utf8_ + ".replaced-" + suffix),
      out_(path_from_utf8(out_utf8_)),
      partial_(path_from_utf8(partial_utf8_)),
      journal_(path_from_utf8(partial_utf8_ + "-journal")),
      aside_(path_from_utf8(aside_utf8_)) {}

OutputClaim::OutputClaim(OutputClaim&& other) noexcept
    : state_(std::exchange(other.state_, State::idle)),
      out_utf8_(std::move(other.out_utf8_)),
      partial_utf8_(std::move(other.partial_utf8_)),
      aside_utf8_(std::move(other.aside_utf8_)),
      out_(std::move(other.out_)),
      partial_(std::move(other.partial_)),
      journal_(std::move(other.journal_)),
      aside_(std::move(other.aside_)) {}

OutputClaim& OutputClaim::operator=(OutputClaim&& other) noexcept {
    if (this != &other) {
        release();
        state_ = std::exchange(other.state_, State::idle);
        out_utf8_ = std::move(other.out_utf8_);
        partial_utf8_ = std::move(other.partial_utf8_);
        aside_utf8_ = std::move(other.aside_utf8_);
        out_ = std::move(other.out_);
        partial_ = std::move(other.partial_);
        journal_ = std::move(other.journal_);
        aside_ = std::move(other.aside_);
    }
    return *this;
}

OutputClaim::~OutputClaim() {
    release();
}

void OutputClaim::release() noexcept {
    std::error_code ec;  // nothing more can be done if a removal fails
    // The partial goes last: it holds the suffix. If it went first, another
    // claimant could take the suffix before the journal is removed, and lose
    // its own live journal (L-F13).
    if (state_ == State::claimed) {
        fs::remove(journal_, ec);
    }
    if (state_ != State::idle) {
        fs::remove(partial_, ec);
    }
    state_ = State::idle;
}

Result<OutputClaim> OutputClaim::create(std::string_view out_utf8, std::uint32_t mode) {
    const std::string pid = format_u64(process_id());
    for (std::uint32_t k = 0; k < MAX_ATTEMPTS; ++k) {
        OutputClaim claim(out_utf8, pid + "-" + format_u64(k));
        const Creation made = create_exclusively(claim.partial_, mode);
        if (made.created) {
            claim.state_ = State::created;  // from here the destructor removes the partial
        } else if (made.error == EEXIST) {
            continue;
        }
        if (made.error != 0) {
            return Error{ErrorCode::output_write_failed,
                         "cannot create '" + claim.partial_utf8_ +
                             "': " + std::error_code(made.error, std::generic_category()).message()};
        }
        // SQLite would delete a foreign journal beside an empty database, and
        // a rename would overwrite a foreign aside file (P6-09f D-2).
        if (name_in_use(claim.journal_) || name_in_use(claim.aside_)) {
            continue;  // removes the empty partial, not the foreign file
        }
        claim.state_ = State::claimed;
        return claim;
    }
    return Error{ErrorCode::output_write_failed,
                 "cannot create a temporary file beside '" + std::string(out_utf8) + "': 100 names are taken"};
}

Status OutputClaim::place(bool replace, const ReplaceFaults& faults) {
    if (state_ != State::claimed) {
        fatal("OutputClaim::place: the claim was placed or moved from");
    }
    Renames renames(faults.failing_renames);

    // Step 1. std::filesystem::rename replaces an existing regular file on
    // POSIX (rename(2), atomic) and is expected to on MSVC (MoveFileExW with
    // MOVEFILE_REPLACE_EXISTING).
    const std::error_code first_ec = renames.run(partial_, out_, false);
    if (!first_ec) {
        state_ = State::idle;
        return Ok{};
    }

    // Step 2. The fallback, for the case that Windows refuses anyway.
#if defined(_WIN32)
    const bool fallback_enabled = true;
#else
    const bool fallback_enabled = faults.failing_renames > 0U;  // the failure above was simulated
#endif
    const std::string first =
        "cannot rename '" + partial_utf8_ + "' to '" + out_utf8_ + "': " + first_ec.message();
    std::error_code type_ec;
    if (!replace || !fallback_enabled || !fs::is_regular_file(out_, type_ec) || type_ec) {
        return rename_error(first);
    }

    // Step 3.
    if (const std::error_code ec = renames.run(out_, aside_, faults.aside_error)) {
        return rename_error(first + "; moving the existing file aside also failed: " + ec.message());
    }

    // Step 4.
    const std::error_code retry_ec = renames.run(partial_, out_, faults.retry_error);
    if (!retry_ec) {
        state_ = State::idle;
        if (!faults.aside_remove_error) {
            std::error_code ignored;  // the new file is in place; the aside copy stays (P6-09f D-8)
            fs::remove(aside_, ignored);
        }
        return Ok{};
    }

    // Step 5. Only a name known to be free is renamed onto.
    const std::string retry = first + "; the retry failed: " + retry_ec.message();
    std::error_code status_ec;
    if (fs::symlink_status(out_, status_ec).type() == fs::file_type::not_found &&
        !renames.run(aside_, out_, faults.restore_error)) {
        return rename_error(retry + "; the existing file was put back");
    }
    return rename_error(retry + "; the existing file is kept as '" + aside_utf8_ + "'");
}

}  // namespace worldgen::db
