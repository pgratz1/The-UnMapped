// Output locations and file writing (spec P0-04 sections 4.3, 4.4).

#include "output.hpp"

#include <filesystem>
#include <fstream>
#include <optional>
#include <system_error>
#include <utility>

#include "platform.hpp"
#include "worldgen/db/utf8_path.hpp"

namespace cli {

namespace fs = std::filesystem;
using worldgen::db::ErrorCode;
using worldgen::db::OutputClaim;
using worldgen::db::path_from_utf8;
using worldgen::db::path_to_utf8;

Exit exit_for(ErrorCode code) noexcept {
    switch (code) {
        case ErrorCode::output_exists:
        case ErrorCode::output_parent_missing:
        case ErrorCode::output_write_failed:
        case ErrorCode::output_rename_failed:
            return Exit::output;
        case ErrorCode::out_of_memory:
        case ErrorCode::sql_rejected:
            return Exit::internal;
        case ErrorCode::file_unreadable:
        case ErrorCode::not_sqlite:
        case ErrorCode::not_world:
        case ErrorCode::unsupported_schema_version:
        case ErrorCode::meta_key_missing:
        case ErrorCode::meta_value_invalid:
        case ErrorCode::layer_not_found:
        case ErrorCode::corrupt_layer:
        case ErrorCode::sqlite_error:
        case ErrorCode::table_not_found:
        case ErrorCode::no_primary_key:
        case ErrorCode::real_value:
        case ErrorCode::history_missing:
            return Exit::input;
    }
    return Exit::internal;
}

void fail_with(const worldgen::db::Error& error) {
    if (error.code == ErrorCode::output_exists) {
        // The writer's wording speaks of "allowing overwriting"; say how.
        throw Failure(Exit::output, error.message + " (pass --force to replace it)");
    }
    throw Failure(exit_for(error.code), error.message);
}

namespace {

constexpr std::string_view ROOT_VARIABLE = "UNMAPPED_BUILD_ROOT";

// The variable's value, or std::nullopt if it is unset or empty. A value
// that is not valid UTF-16 (Windows) is a usage error, never "unset", so a
// malformed UNMAPPED_BUILD_ROOT cannot silently fall back to another root.
std::optional<std::string> variable(const char* name) {
    platform::EnvironmentValue env = platform::environment_utf8(name);
    if (env.invalid) {
        throw Failure(Exit::usage, std::string(name) + " is not valid UTF-16; fix it or pass --out");
    }
    if (env.value && env.value->empty()) {
        return std::nullopt;
    }
    return std::move(env.value);
}

// The build root (P0-04 4.3), or a usage error.
fs::path build_root() {
    if (const std::optional<std::string> root = variable(ROOT_VARIABLE.data())) {
        const fs::path p = path_from_utf8(*root);
        if (!p.is_absolute()) {
            throw Failure(Exit::usage, "UNMAPPED_BUILD_ROOT is '" + *root +
                                           "', which is not an absolute path; set it to an absolute path or pass --out");
        }
        return p;
    }
#if defined(_WIN32)
    const char* const fallback = "LOCALAPPDATA";
    const std::optional<std::string> base = variable(fallback);
    const fs::path suffix = path_from_utf8("the-unmapped");
#else
    const char* const fallback = "HOME";
    const std::optional<std::string> base = variable(fallback);
    const fs::path suffix = path_from_utf8(".cache/the-unmapped");
#endif
    if (!base) {
        throw Failure(Exit::usage, std::string("no default output location: neither UNMAPPED_BUILD_ROOT nor ") +
                                       fallback + " is set; pass --out");
    }
    const fs::path p = path_from_utf8(*base);
    if (!p.is_absolute()) {
        throw Failure(Exit::usage, std::string("no default output location: ") + fallback + " is '" + *base +
                                       "', which is not an absolute path; pass --out");
    }
    return p / suffix;
}

std::string shown(const fs::path& p) {
    return path_to_utf8(p);
}

}  // namespace

std::string default_output_dir() {
    const fs::path dir = build_root() / path_from_utf8("out");
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec || !fs::is_directory(dir)) {
        throw Failure(Exit::output, "cannot create the default output directory '" + shown(dir) + "'" +
                                        (ec ? ": " + ec.message() : std::string()));
    }
    return path_to_utf8(dir);
}

std::string absolute_utf8(std::string_view path_utf8) {
    std::error_code ec;
    fs::path p = fs::absolute(path_from_utf8(path_utf8), ec);
    if (ec) {
        p = path_from_utf8(path_utf8);
    }
    return path_to_utf8(p.lexically_normal());
}

void check_output_location(std::string_view path_utf8, bool force) {
    if (path_utf8.empty()) {
        throw Failure(Exit::output, "output path is empty");
    }
    const fs::path out = path_from_utf8(path_utf8);
    const std::string name(path_utf8);
    std::error_code ec;
    // symlink_status: anything at the path, a dangling symbolic link
    // included, counts as existing; a link is never followed.
    const fs::file_status status = fs::symlink_status(out, ec);
    if (fs::exists(status)) {
        if (fs::is_directory(status)) {
            throw Failure(Exit::output, "output '" + name + "' is a directory");
        }
        if (!force) {
            throw Failure(Exit::output, "output '" + name + "' already exists (pass --force to replace it)");
        }
    }
    fs::path parent = out.parent_path();
    if (parent.empty()) {
        parent = fs::path(".");
    }
    if (!fs::is_directory(parent, ec)) {
        throw Failure(Exit::output, "cannot write '" + name + "': the directory '" + shown(parent) +
                                        "' does not exist");
    }
}

bool is_same_file(std::string_view a_utf8, std::string_view b_utf8) {
    std::error_code ec;
    return fs::equivalent(path_from_utf8(a_utf8), path_from_utf8(b_utf8), ec) && !ec;
}

void write_file_atomically(std::string_view path_utf8, std::span<const std::uint8_t> bytes, bool force,
                           const worldgen::db::ReplaceFaults& faults) {
    check_output_location(path_utf8, force);
    // From here every exit removes the partial unless it was placed.
    worldgen::db::Result<OutputClaim> created = OutputClaim::create(path_utf8, 0666U);
    if (!created.ok()) {
        throw Failure(Exit::output, created.error().message);
    }
    OutputClaim claim = std::move(created).value();
    {
        std::ofstream file(path_from_utf8(claim.partial_utf8()), std::ios::binary | std::ios::trunc);
        if (!file) {
            throw Failure(Exit::output, "cannot open '" + claim.partial_utf8() + "'");
        }
        if (!bytes.empty()) {
            file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        }
        file.close();
        if (!file) {
            throw Failure(Exit::output, "writing '" + claim.partial_utf8() + "' failed");
        }
    }
    // Checked again just before the rename; the window in between is
    // accepted, as for world files (P0-02 14.7).
    std::error_code ec;
    if (!force && fs::exists(fs::symlink_status(path_from_utf8(path_utf8), ec))) {
        throw Failure(Exit::output,
                      "output '" + std::string(path_utf8) + "' already exists (pass --force to replace it)");
    }
    if (const worldgen::db::Status placed = claim.place(force, faults); !placed.ok()) {
        throw Failure(Exit::output, placed.error().message);
    }
}

}  // namespace cli
