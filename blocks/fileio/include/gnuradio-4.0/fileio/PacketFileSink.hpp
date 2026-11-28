#ifndef GNURADIO_FILEIO_PACKET_FILE_SINK_HPP
#define GNURADIO_FILEIO_PACKET_FILE_SINK_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <iterator>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>

#include <gnuradio-4.0/Block.hpp>
#include <gnuradio-4.0/BlockRegistry.hpp>
#include <gnuradio-4.0/DataSet.hpp>
#include <gnuradio-4.0/Port.hpp>
#include <gnuradio-4.0/annotated.hpp>

#include <gnuradio-4.0/algorithm/fileio/FileIo.hpp>

namespace gr::blocks::fileio {

namespace detail::packet_file_sink {

/// @brief True when @p name matches `[A-Za-z0-9._-]{1,64}`, is not `.` or `..`, and begins with neither `.` nor `-`.
///
/// The check applies to the concatenated `prefix + identifier + suffix`. Settings of a graph built from a
/// description file are as untrusted as the metadata. Both must draw from the same closed character set.
[[nodiscard]] inline bool isValidFileName(std::string_view name) noexcept {
    if (name.empty() || name.size() > 64UZ) {
        return false;
    }
    if (name == "." || name == "..") {
        return false;
    }
    if (name.front() == '.' || name.front() == '-') {
        return false;
    }
    for (const char character : name) {
        const bool ok = (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') || character == '.' || character == '_' || character == '-';
        if (!ok) {
            return false;
        }
    }
    return true;
}

/// @brief A name rendered for a log line.
///
/// Printable ASCII passes through, every other byte becomes `\xNN`, and a long name is cut short. The identifier
/// arrives as metadata and may carry an escape sequence, a NUL or a kilobyte of text. A refusal message must not
/// pass control bytes to a terminal.
[[nodiscard]] inline std::string escaped(std::string_view name) {
    constexpr std::size_t kMaxShown = 96UZ;
    std::string           out;
    out.reserve(std::min(name.size(), kMaxShown) + 8UZ);
    for (const char character : name.substr(0UZ, std::min(name.size(), kMaxShown))) {
        const std::uint8_t byte = static_cast<std::uint8_t>(character);
        if (byte >= 0x20U && byte < 0x7FU && character != '\\') {
            out.push_back(character);
        } else {
            std::format_to(std::back_inserter(out), "\\x{:02x}", byte);
        }
    }
    if (name.size() > kMaxShown) {
        out += "...";
    }
    return out;
}

} // namespace detail::packet_file_sink

/// The action of a `PacketFileSink` on a file name already taken.
enum class OnExists { refuse, overwrite, unique };

GR_REGISTER_BLOCK(gr::blocks::fileio::PacketFileSink)

struct PacketFileSink : Block<PacketFileSink> {
    using Description = Doc<R""(
@brief Writes each completed gr::Packet<uint8_t> to its own whole file, named from its metadata.

The block runs off the hot path. Its rate is one open, one write and one close per completed file. On a good pass
that is an image every tens of seconds. The design goal is safety, and **the sink never seeks.** It writes a
packet's payload once, contiguous, in one write call. A corrupted offset therefore has no path into the filesystem.
A receiver that seeks to a header-supplied position can produce a sparse file of arbitrary length from one bad
header.

The file name is `prefix + <identifier> + suffix`. The identifier comes from the packet's `id_key` metadata key.
`suffix` is a setting and never comes from received bytes. An operator cannot match an extension chosen by a
received value to the pass that produced it. The assembled name must match `[A-Za-z0-9._-]{1,64}`. It must not be
`.` or `..` and must not begin with `.` or `-`. The check runs *after* concatenation. A `prefix` of `"../"` is
refused like an identifier with a separator. `on_exists` sets the action for a name already taken. `refuse` is
the default. It leaves the existing file untouched and counts the refusal. `overwrite` replaces the file.
`unique` appends `-1`, `-2`, … at the first free index, after the whole name. A `suffix` that spells an extension
lands as `name.bin-1`. The 64-character cap applies to the checked name, not the uniqued one.

`directory` is a plain path or a `file:` address, and another address is refused. A missing directory refuses the
start. A change to `directory` applies at the next start. The write re-creates a directory removed while the graph
runs. Every refusal is counted and reported in a line at `stop()`. A filesystem
that refuses the write is handled the same way. That packet's file is lost, counted in `n_write_failures` and named
on stderr. The graph keeps running and writes the packets still arriving.
)"">;

    PortIn<Packet<std::uint8_t>> in;

    struct Settings {
        Annotated<std::string, Doc<"output directory, required">, Visible>     directory{};
        Annotated<std::string, Doc<"prepended to the identifier">>             prefix{""};
        Annotated<std::string, Doc<"appended after the identifier">>           suffix{""};
        Annotated<OnExists, Doc<"'refuse', 'overwrite' or 'unique'">, Visible> on_exists{OnExists::refuse};
        Annotated<std::string, Doc<"the metadata key naming the file">>        id_key{"file_id"};

        GR_MAKE_REFLECTABLE(Settings, directory, prefix, suffix, on_exists, id_key);
    } settings;

    struct Status {
        Annotated<std::uint64_t, Doc<"files written">>                            n_files_written  = 0ULL;
        Annotated<std::uint64_t, Doc<"payload bytes written">>                    n_bytes_written  = 0ULL;
        Annotated<std::uint64_t, Doc<"packets refused for their file name">>      n_refused_name   = 0ULL; ///< the assembled name fails the character class or the traversal guard
        Annotated<std::uint64_t, Doc<"packets refused for a missing identifier">> n_refused_no_id  = 0ULL; ///< no metadata map, or id_key absent, or not a string
        Annotated<std::uint64_t, Doc<"packets refused for an empty payload">>     n_refused_empty  = 0ULL;
        Annotated<std::uint64_t, Doc<"packets refused for a name taken">>         n_refused_exists = 0ULL; ///< on_exists is refuse and the file is already there
        Annotated<std::uint64_t, Doc<"packets the filesystem refused">>           n_write_failures = 0ULL; ///< the filesystem refused the open, the write or the final flush

        GR_MAKE_REFLECTABLE(Status, n_files_written, n_bytes_written, n_refused_name, n_refused_no_id, n_refused_empty, n_refused_exists, n_write_failures);
    } status;

    GR_MAKE_REFLECTABLE(PacketFileSink, in, settings, status);

    std::filesystem::path _directory{}; ///< the local path `directory` names, set at start()

    /// @brief The local directory `directory` names, or the error that says why it names none.
    [[nodiscard]] static std::expected<std::filesystem::path, gr::Error> localDirectory(std::string_view directory) {
        const std::expected<std::string, gr::Error> local = gr::algorithm::fileio::localFileName("directory", directory);
        if (!local.has_value()) {
            return std::unexpected(local.error());
        }
        // a directory such as "data:" is a plain path, but a file in it, "data:/name", reads as an address
        if (!gr::algorithm::fileio::localFileName("directory", (std::filesystem::path(local.value()) / "name").string()).has_value()) {
            return std::unexpected(gr::Error(std::format("directory not a plain path or a file: address: '{}'", directory)));
        }
        return std::filesystem::path(local.value());
    }

    std::optional<gr::Refused> checkSettings(const Settings& s) const {
        if (s.directory.value.empty()) {
            return gr::Refused(s.directory, "required");
        }
        if (const std::expected<std::filesystem::path, gr::Error> local = localDirectory(s.directory.value); !local.has_value()) {
            return gr::Refused(s.directory, local.error().message);
        }
        return {};
    }

    void start() {
        const std::expected<std::filesystem::path, gr::Error> local = localDirectory(settings.directory.value);
        if (!local.has_value()) {
            throw gr::exception(local.error().message, local.error().sourceLocation);
        }
        std::error_code ec;
        if (!std::filesystem::exists(local.value(), ec) || !std::filesystem::is_directory(local.value(), ec)) {
            throw gr::exception(std::format("directory '{}' does not exist", settings.directory.value));
        }
        _directory = local.value();
    }

    void stop() {
        std::string report;
        const auto  append = [&report](std::string_view label, std::uint64_t count) {
            if (count > 0ULL) {
                std::format_to(std::back_inserter(report), "{}{}: {}", report.empty() ? "" : ", ", label, count);
            }
        };
        append("files written", status.n_files_written);
        append("bytes written", status.n_bytes_written);
        append("refused name", status.n_refused_name);
        append("refused no id", status.n_refused_no_id);
        append("refused empty", status.n_refused_empty);
        append("refused exists", status.n_refused_exists);
        append("write failures", status.n_write_failures);
        if (!report.empty()) {
            std::println(stderr, "gr::blocks::fileio::PacketFileSink '{}': {}", this->name, report);
        }
    }

    [[nodiscard]] work::Status processBulk(InputSpanLike auto& inSpan) {
        if (inSpan.empty()) {
            return work::Status::INSUFFICIENT_INPUT_ITEMS;
        }
        for (std::size_t i = 0UZ; i < inSpan.size(); ++i) {
            writeOne(inSpan[i]);
        }
        std::ignore = inSpan.consume(inSpan.size());
        return work::Status::OK;
    }

private:
    /// @brief The identifier at `id_key`, or nothing when the map is absent, the key is missing or the value is not a string.
    ///
    /// A value of another type reads as absent and raises no error.
    [[nodiscard]] std::optional<std::string> readIdentifier(const Packet<std::uint8_t>& packet) const {
        if (packet.meta_information.empty()) {
            return std::nullopt;
        }
        const property_map& map = packet.meta_information[0UZ];
        const auto          it  = map.find(property_map::key_type(settings.id_key.value));
        if (it == map.end()) {
            return std::nullopt;
        }
        const std::pmr::string* value = it->second.get_if<std::pmr::string>();
        if (value == nullptr) {
            return std::nullopt;
        }
        return std::string(std::string_view(*value));
    }

    /// @brief The first free path under `on_exists`, or nothing where `refuse` finds the name already taken.
    [[nodiscard]] std::optional<std::filesystem::path> resolvePath(const std::string& fileName) {
        const std::filesystem::path base = _directory / fileName;
        if (settings.on_exists == OnExists::overwrite) {
            return base;
        }
        std::error_code ec;
        if (!std::filesystem::exists(base, ec)) {
            return base;
        }
        if (settings.on_exists == OnExists::refuse) {
            return std::nullopt;
        }
        // unique: append -1, -2, ... at the first free index
        for (std::uint64_t index = 1ULL;; ++index) {
            const std::filesystem::path candidate = _directory / std::format("{}-{}", fileName, index);
            if (!std::filesystem::exists(candidate, ec)) {
                return candidate;
            }
        }
    }

    void writeOne(const Packet<std::uint8_t>& packet) {
        const std::optional<std::string> identifier = readIdentifier(packet);
        if (!identifier.has_value()) {
            ++status.n_refused_no_id;
            return;
        }
        if (packet.signal_values.empty()) {
            ++status.n_refused_empty;
            return;
        }

        const std::string fileName = settings.prefix.value + *identifier + settings.suffix.value;
        if (!detail::packet_file_sink::isValidFileName(fileName)) {
            ++status.n_refused_name;
            // The rejected name lets an operator match the refusal to the pass that produced it. The name arrived as
            // data. The escaping rendering prints it, and a control byte in it cannot reach a terminal.
            std::println(stderr, "gr::blocks::fileio::PacketFileSink '{}': refusing name '{}' (identifier '{}')", this->name, detail::packet_file_sink::escaped(fileName), detail::packet_file_sink::escaped(*identifier));
            return;
        }

        const std::optional<std::filesystem::path> path = resolvePath(fileName);
        if (!path.has_value()) {
            ++status.n_refused_exists;
            return;
        }

        const std::span<const std::uint8_t> bytes(packet.signal_values);
        auto                                result = gr::algorithm::fileio::write(path->string(), bytes, gr::algorithm::fileio::WriterConfig{.mode = gr::algorithm::fileio::WriteMode::overwrite});
        if (!result.has_value()) {
            // A full disk or a refused open costs this one file. The failure is counted and named, and the graph
            // keeps running: a stop would also lose the packets still arriving.
            ++status.n_write_failures;
            std::println(stderr, "gr::blocks::fileio::PacketFileSink '{}': {}", this->name, result.error().message);
            return;
        }
        ++status.n_files_written;
        status.n_bytes_written += bytes.size();
    }
};

} // namespace gr::blocks::fileio

#endif // GNURADIO_FILEIO_PACKET_FILE_SINK_HPP
