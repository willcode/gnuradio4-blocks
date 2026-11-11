#ifndef GNURADIO_ALGORITHM_SIGMF_PATHS_HPP
#define GNURADIO_ALGORITHM_SIGMF_PATHS_HPP

#include <gnuradio-4.0/algorithm/sigmf/SigMfMetadata.hpp>

#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>

/**
 * @brief The two files of a SigMF recording, resolved from a name.
 *
 * A recording is a metadata file `<base>.sigmf-meta` and a dataset `<base>.sigmf-data`. The
 * functions here work on the names alone. They do not check that a file exists.
 */
namespace gr::sigmf {

/// Which file a name names: the base without a suffix, the metadata or the dataset.
enum class NamedHalf : std::uint8_t { base, metadata, dataset };

struct RecordingPaths {
    std::filesystem::path metadata{};             ///< `<base>.sigmf-meta`
    std::filesystem::path dataset{};              ///< `<base>.sigmf-data`, the dataset of a conforming recording
    NamedHalf             named{NamedHalf::base}; ///< the half the resolved name carried
};

inline constexpr std::string_view kMetadataSuffix = ".sigmf-meta";
inline constexpr std::string_view kDatasetSuffix  = ".sigmf-data";
inline constexpr std::string_view kArchiveSuffix  = ".sigmf";

/**
 * @brief Resolve a name to both files of its recording.
 *
 * `x`, `x.sigmf-meta` and `x.sigmf-data` all name the recording with base `x`. Refuses an empty name
 * (`no_file_name`) and a name ending in `.sigmf`, which names an archive (`archive_unsupported`).
 */
[[nodiscard]] inline std::expected<RecordingPaths, Error> resolvePair(std::string_view named) {
    if (named.empty()) {
        return std::unexpected(Error{"no_file_name", "the recording name is empty"});
    }
    NamedHalf        half = NamedHalf::base;
    std::string_view base = named;
    if (named.ends_with(kMetadataSuffix)) {
        half = NamedHalf::metadata;
        base = named.substr(0UZ, named.size() - kMetadataSuffix.size());
    } else if (named.ends_with(kDatasetSuffix)) {
        half = NamedHalf::dataset;
        base = named.substr(0UZ, named.size() - kDatasetSuffix.size());
    } else if (named.ends_with(kArchiveSuffix)) {
        return std::unexpected(Error{"archive_unsupported", std::format("'{}' names a .sigmf archive", named)});
    }
    RecordingPaths paths;
    paths.metadata = std::string(base) + std::string(kMetadataSuffix);
    paths.dataset  = std::string(base) + std::string(kDatasetSuffix);
    paths.named    = half;
    return paths;
}

/**
 * @brief The dataset the document at `metadataPath` describes.
 *
 * A stated `core:dataset` names a file in the metadata file's directory. Without one the dataset is
 * `<base>.sigmf-data` beside the metadata. Refuses a document with `core:metadata_only` true
 * (`metadata_only`). Refuses a `core:dataset` that is empty, absolute, `.` or `..`, or that holds a `/`
 * or a `\` (`dataset_not_local`).
 */
[[nodiscard]] inline std::expected<std::filesystem::path, Error> datasetPath(const std::filesystem::path& metadataPath, const Global& global) {
    if (global.metadataOnly.value_or(false)) {
        return std::unexpected(Error{"metadata_only", "'core:metadata_only' is true, so there is no dataset"});
    }
    if (!global.dataset) {
        std::string text = metadataPath.string();
        if (std::string_view(text).ends_with(kMetadataSuffix)) {
            text.resize(text.size() - kMetadataSuffix.size());
        }
        return std::filesystem::path(text + std::string(kDatasetSuffix));
    }
    const std::string& name = *global.dataset;
    if (name.empty() || name == "." || name == ".." || name.find_first_of("/\\") != std::string::npos) {
        return std::unexpected(Error{"dataset_not_local", std::format("'core:dataset' is '{}', which does not name a file beside the metadata", name)});
    }
    return metadataPath.parent_path() / name;
}

} // namespace gr::sigmf

#endif // GNURADIO_ALGORITHM_SIGMF_PATHS_HPP
