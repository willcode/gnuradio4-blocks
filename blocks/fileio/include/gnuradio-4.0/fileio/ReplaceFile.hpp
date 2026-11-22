#ifndef GNURADIO_FILEIO_REPLACE_FILE_HPP
#define GNURADIO_FILEIO_REPLACE_FILE_HPP

#include <atomic>
#include <cerrno>
#include <chrono>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <process.h>
#include <share.h>
#include <stdlib.h>
#include <sys/stat.h>
// MoveFileExW and GetLastError from kernel32, declared here: windows.h would define ERROR, near and far as macros
// in every file that includes this header.
extern "C" __declspec(dllimport) int __stdcall MoveFileExW(const wchar_t* existingName, const wchar_t* newName, unsigned long flags);
extern "C" __declspec(dllimport) unsigned long __stdcall GetLastError();
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#include <gnuradio-4.0/Message.hpp>

namespace gr::blocks::fileio {

namespace replace_file_detail {

/// The number of names tried before a create gives up on a directory full of matching temporaries.
inline constexpr std::size_t kMaxNameAttempts = 64UZ;

/// The error of a failed step: the step, the file it acted on and the system's error. The step is "resolve", "create",
/// "mode", "write", "flush", "close" or "rename". The file is the link for "resolve", the temporary for "create", "mode",
/// "write", "flush" and "close", and the file replaced for "rename".
[[nodiscard]] inline gr::Error stepError(std::string_view step, const std::filesystem::path& path, int code) { return gr::Error(std::format("'{}': {} failed: {}", path.string(), step, std::error_code(code, std::system_category()).message())); }

#ifdef _WIN32
/// The longest file name component on Windows file systems, 255 UTF-16 units. The name is measured in bytes of its
/// narrow form, which are never fewer than its UTF-16 units.
inline constexpr std::size_t kNameMax = 255UZ;
[[nodiscard]] inline long    processId() { return static_cast<long>(::_getpid()); }
#else
inline constexpr std::size_t kNameMax = static_cast<std::size_t>(NAME_MAX);
[[nodiscard]] inline long    processId() { return static_cast<long>(::getpid()); }
#endif

/// A temporary name beside `path`, distinct per process, per call and per attempt. The name is cut to fit `kNameMax`.
[[nodiscard]] inline std::filesystem::path temporaryFor(const std::filesystem::path& path, std::size_t attempt) {
    static std::atomic<std::uint64_t> sequence{0U};
    const auto                        stamp  = static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    const std::uint64_t               mixed  = stamp ^ (sequence.fetch_add(1U, std::memory_order_relaxed) << 20U) ^ static_cast<std::uint64_t>(attempt);
    const std::string                 suffix = std::format(".{}.{:016x}.tmp", processId(), mixed);
    std::string                       name   = path.filename().string();
    if (name.size() + suffix.size() > kNameMax) {
        name.resize(kNameMax - suffix.size());
    }
    return path.parent_path() / (name + suffix);
}

/// `path`, or the file at the end of the links when `path` is a symbolic link. A link that names nothing, or loops, is an error.
[[nodiscard]] inline std::expected<std::filesystem::path, gr::Error> resolvedFor(const std::filesystem::path& path) {
    std::error_code status;
    const auto      kind = std::filesystem::symlink_status(path, status);
    if (status || !std::filesystem::is_symlink(kind)) {
        return path;
    }
    std::filesystem::path resolved = std::filesystem::canonical(path, status);
    if (status) {
        return std::unexpected(stepError("resolve", path, status.value()));
    }
    return resolved;
}

#ifdef _WIN32
/// The error of a failed step whose code is the C runtime's `errno` (generic) or the system's (from `GetLastError`).
[[nodiscard]] inline gr::Error codeStepError(std::string_view step, const std::filesystem::path& path, std::error_code code) { return gr::Error(std::format("'{}': {} failed: {}", path.string(), step, code.message())); }

/// The steps of `replaceFile` on Windows. "create", "write" and "close" report the C runtime's `errno`; "flush" reports
/// the system's error that `_commit` keeps in `_doserrno`, and "rename" the system's error from `GetLastError`.
[[nodiscard]] inline std::expected<void, gr::Error> replaceWith(const std::filesystem::path& requested, std::string_view text) {
    constexpr unsigned long kReplaceExisting = 0x1UL; // MOVEFILE_REPLACE_EXISTING
    constexpr unsigned long kWriteThrough    = 0x8UL; // MOVEFILE_WRITE_THROUGH

    const auto resolved = resolvedFor(requested);
    if (!resolved) {
        return std::unexpected(resolved.error());
    }
    const std::filesystem::path& path = *resolved;

    std::filesystem::path temporary;
    int                   file  = -1;
    int                   error = 0;
    for (std::size_t attempt = 0UZ; attempt < kMaxNameAttempts && file < 0; ++attempt) {
        temporary = temporaryFor(path, attempt);
        error     = ::_wsopen_s(&file, temporary.c_str(), _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY | _O_NOINHERIT, _SH_DENYNO, _S_IREAD | _S_IWRITE);
        if (error != 0 && error != EEXIST) {
            break;
        }
    }
    if (file < 0) {
        return std::unexpected(codeStepError("create", temporary, std::error_code(error, std::generic_category())));
    }
    const auto abandon = [&temporary](std::string_view step, std::error_code code, int handle) {
        if (handle >= 0) {
            ::_close(handle);
        }
        ::_wunlink(temporary.c_str());
        return std::unexpected(codeStepError(step, temporary, code));
    };

    std::size_t written = 0UZ;
    while (written < text.size()) {
        const std::size_t left  = text.size() - written;
        const unsigned    chunk = left > (1UZ << 30U) ? (1U << 30U) : static_cast<unsigned>(left);
        const int         count = ::_write(file, text.data() + written, chunk);
        if (count < 0) {
            return abandon("write", std::error_code(errno, std::generic_category()), file);
        }
        written += static_cast<std::size_t>(count);
    }
    if (::_commit(file) != 0) {
        const auto code = static_cast<int>(_doserrno); // _commit sets errno to EBADF for every failure
        return abandon("flush", std::error_code(code, std::system_category()), file);
    }
    if (::_close(file) != 0) {
        return abandon("close", std::error_code(errno, std::generic_category()), -1);
    }
    if (::MoveFileExW(temporary.c_str(), path.c_str(), kReplaceExisting | kWriteThrough) == 0) {
        const unsigned long code = ::GetLastError();
        ::_wunlink(temporary.c_str());
        return std::unexpected(stepError("rename", path, static_cast<int>(code)));
    }
    return {};
}
#else
/// The steps of `replaceFile`.
[[nodiscard]] inline std::expected<void, gr::Error> replaceWith(const std::filesystem::path& requested, std::string_view text) {
    const auto resolved = resolvedFor(requested);
    if (!resolved) {
        return std::unexpected(resolved.error());
    }
    const std::filesystem::path& path = *resolved;
    struct ::stat                existing {};
    const bool                   keepsMode = ::stat(path.c_str(), &existing) == 0 && S_ISREG(existing.st_mode);

    std::filesystem::path temporary;
    int                   file = -1;
    for (std::size_t attempt = 0UZ; attempt < kMaxNameAttempts && file < 0; ++attempt) {
        temporary = temporaryFor(path, attempt);
        file      = ::open(temporary.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
        if (file < 0 && errno != EEXIST) {
            break;
        }
    }
    if (file < 0) {
        const int code = errno;
        return std::unexpected(stepError("create", temporary, code));
    }
    const auto abandon = [&temporary](std::string_view step, int code, int handle) {
        if (handle >= 0) {
            ::close(handle);
        }
        ::unlink(temporary.c_str());
        return std::unexpected(stepError(step, temporary, code));
    };

    if (keepsMode && ::fchmod(file, existing.st_mode & 0777) != 0) {
        return abandon("mode", errno, file);
    }
    std::size_t written = 0UZ;
    while (written < text.size()) {
        const ::ssize_t count = ::write(file, text.data() + written, text.size() - written);
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            return abandon("write", errno, file);
        }
        written += static_cast<std::size_t>(count);
    }
    if (::fsync(file) != 0) {
        return abandon("flush", errno, file);
    }
    if (::close(file) != 0) {
        return abandon("close", errno, -1);
    }
    if (::rename(temporary.c_str(), path.c_str()) != 0) {
        const int code = errno;
        ::unlink(temporary.c_str());
        return std::unexpected(stepError("rename", path, code));
    }
    const std::filesystem::path directory = path.has_parent_path() ? path.parent_path() : std::filesystem::path(".");
    if (const int handle = ::open(directory.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC); handle >= 0) {
        std::ignore = ::fsync(handle);
        ::close(handle);
    }
    return {};
}
#endif

} // namespace replace_file_detail

/**
 * @brief Replace the file at `path` with `text`, so that a reader sees the old file or the new one.
 *
 * The text goes to a new temporary file beside `path`, which is flushed to the disk and renamed over
 * `path`. The directory is then flushed. A failure to flush the directory is not reported, because
 * the file is complete under its name. A file that exists keeps its nine permission bits. A new file
 * gets the mode a plain create gets, 0666 less the umask. The owner and the group of the new file are
 * the caller's. A failure removes the temporary and leaves `path` as it was.
 *
 * A symbolic link at `path` stays a link: the file at the end of the links is the one replaced, and the
 * temporary is written beside that file. A link that names nothing, or loops, is refused at the step
 * "resolve", and the error names the link. The error reads "'<file>': <step> failed: <the system's error>".
 *
 * On Windows the new file takes the attributes and access control a new file in the directory gets, and the
 * directory is not flushed. The rename is MoveFileExW with MOVEFILE_WRITE_THROUGH. It refuses a target marked
 * read-only or held open without delete sharing, at the step "rename".
 */
[[nodiscard]] inline std::expected<void, gr::Error> replaceFile(const std::filesystem::path& path, std::string_view text) { return replace_file_detail::replaceWith(path, text); }

} // namespace gr::blocks::fileio

#endif // GNURADIO_FILEIO_REPLACE_FILE_HPP
