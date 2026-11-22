#ifndef GNURADIO_FILEIO_SIGMF_IO_HPP
#define GNURADIO_FILEIO_SIGMF_IO_HPP

#include <gnuradio-4.0/Block.hpp>
#include <gnuradio-4.0/BlockRegistry.hpp>
#include <gnuradio-4.0/Tag.hpp>
#include <gnuradio-4.0/algorithm/fileio/FileIoHelpers.hpp>
#include <gnuradio-4.0/algorithm/sigmf/SampleCodec.hpp>
#include <gnuradio-4.0/algorithm/sigmf/SigMfDocument.hpp>
#include <gnuradio-4.0/algorithm/sigmf/SigMfMetadata.hpp>
#include <gnuradio-4.0/algorithm/sigmf/SigMfPaths.hpp>
#include <gnuradio-4.0/meta/formatter.hpp>
#include <gnuradio-4.0/meta/reflection.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <complex>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <print>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <gnuradio-4.0/fileio/ReplaceFile.hpp>

namespace gr::blocks::fileio {

/**
 * @brief The stream mapping between a SigMF recording and a `Stream<T>`.
 *
 * A recording enters the graph as samples plus tags and settings in the framework's own vocabulary.
 * Six reserved keys carry the signal-processing facts. Eleven `sigmf_`-prefixed keys carry the
 * annotation fields and, verbatim, every field these blocks do not consume.
 */
namespace sigmf_keys {
inline constexpr std::string_view kDatatype            = "sigmf_datatype";
inline constexpr std::string_view kGlobalExtra         = "sigmf_global_extra";
inline constexpr std::string_view kCaptureExtra        = "sigmf_capture_extra";
inline constexpr std::string_view kAnnotationExtra     = "sigmf_annotation_extra";
inline constexpr std::string_view kAnnotationLabel     = "sigmf_annotation_label";
inline constexpr std::string_view kAnnotationLength    = "sigmf_annotation_length";
inline constexpr std::string_view kAnnotationFreqLower = "sigmf_annotation_freq_lower";
inline constexpr std::string_view kAnnotationFreqUpper = "sigmf_annotation_freq_upper";
inline constexpr std::string_view kAnnotationComment   = "sigmf_annotation_comment";
inline constexpr std::string_view kAnnotationGenerator = "sigmf_annotation_generator";
inline constexpr std::string_view kAnnotationUuid      = "sigmf_annotation_uuid";
} // namespace sigmf_keys

namespace sigmf_detail {

/// The five sample types this module registers, matching `BasicFileSink` and `BasicFileSource`.
template<typename T>
concept SigMfSample = std::same_as<T, std::uint8_t> || std::same_as<T, std::int16_t> || std::same_as<T, std::int32_t> || std::same_as<T, float> || std::same_as<T, std::complex<float>>;

/// The value at tag key @p key in @p map, or null when the map has no such key.
[[nodiscard]] inline const pmt::Value* findTag(const property_map& map, std::string_view key) noexcept {
    const auto it = map.find(key);
    return it != map.end() ? &it->second : nullptr;
}

/// Multiply two index terms, reporting an overflow without wrapping.
[[nodiscard]] inline bool checkedMultiply(std::uint64_t lhs, std::uint64_t rhs, std::uint64_t& product) noexcept {
    if (rhs != 0U && lhs > std::numeric_limits<std::uint64_t>::max() / rhs) {
        return false;
    }
    product = lhs * rhs;
    return true;
}

/// Nanoseconds since the Unix epoch, from the host clock.
[[nodiscard]] inline std::uint64_t hostTimeNs() { return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now().time_since_epoch()).count()); }

/// Read a `sigmf_*_extra` string back into a JSON object. An unparsable string is reported.
[[nodiscard]] inline std::optional<gr::sigmf::json::Value> parseExtras(std::string_view text) {
    auto document = gr::sigmf::json::parse(text);
    if (!document || !document->isObject()) {
        return std::nullopt;
    }
    return std::move(*document);
}

/// Append every member of `source` to `destination`, replacing an existing member of the same key.
inline void mergeInto(gr::sigmf::json::Value& destination, const gr::sigmf::json::Value& source) {
    for (std::size_t i = 0UZ; i < source.size(); ++i) {
        destination.set(source.keyAt(i), source.valueAt(i));
    }
}

/// The `gnuradio4` extension these blocks write and read. The `global` field counts the rate changes. The capture
/// field states the rate from the segment's first sample on.
inline constexpr std::string_view kRateChangesField = "gnuradio4:sample_rate_changes";
inline constexpr std::string_view kSegmentRateField = "gnuradio4:sample_rate";
inline constexpr std::string_view kExtensionName    = "gnuradio4";
inline constexpr std::string_view kExtensionVersion = "1.0.0";

} // namespace sigmf_detail

/// The scaling between an integer datatype and a float stream: `unit` maps the integer's full scale to [-1, 1), `raw`
/// keeps the integer's value.
enum class SigMfScaling { unit, raw };

/// The handling of a dataset shorter than its metadata implies: `refuse` the start, or `allow` the items that exist.
enum class SigMfTruncation { refuse, allow };

namespace sigmf_detail {

[[nodiscard]] constexpr gr::sigmf::Scaling codecScaling(SigMfScaling scaling) noexcept { return scaling == SigMfScaling::raw ? gr::sigmf::Scaling::Raw : gr::sigmf::Scaling::Unit; }

/// A refusal of `block` under a SigMF refusal code: "<block>: <code>: <detail>".
[[nodiscard]] inline gr::Error refusal(std::string_view block, std::string_view code, std::string_view detail, std::source_location location = std::source_location::current()) { return gr::Error(std::format("{}: {}: {}", block, code, detail), location); }

/// The recording pair a `file_name` names, which is a plain path or a `file:` address.
[[nodiscard]] inline std::expected<gr::sigmf::RecordingPaths, gr::sigmf::Error> localPair(std::string_view fileName) {
    const std::expected<std::string, gr::Error> localName = gr::algorithm::fileio::localFileName("file_name", fileName);
    if (!localName) {
        return std::unexpected(gr::sigmf::Error{"path_not_local", localName.error().message});
    }
    return gr::sigmf::resolvePair(*localName);
}

/// The refusal of a `file_name` that names no recording pair, or the empty one when it names one.
[[nodiscard]] inline std::optional<std::string> fileNameRefusal(std::string_view fileName) {
    if (fileName.empty()) {
        return std::string("required");
    }
    if (const auto paths = localPair(fileName); !paths) {
        return std::format("{}: {}", paths.error().code, paths.error().message);
    }
    return std::nullopt;
}

} // namespace sigmf_detail

GR_REGISTER_BLOCK(gr::blocks::fileio::SigMfSource, [T], [ uint8_t, int16_t, int32_t, float, std::complex<float> ])

/**
 * @brief Reads a SigMF recording and emits its samples as a stream, with its facts as tags.
 *
 * The block is a source. It reads the `.sigmf-meta`/`.sigmf-data` pair `file_name` names and decodes each item to `T`
 * under `scaling`. `start()` validates the whole description against the dataset and throws with a refusal code and the
 * offending value for a recording it cannot read faithfully. `offset` and `length` select the items of each pass, and
 * `repeat` starts a new pass at the end. `truncation` `allow` plays a dataset shorter than its metadata implies. The
 * `max_*` settings bound what the block reads. The status values from `datatype` to `sha512` report the recording's own
 * description.
 *
 * The tag at index 0 carries the sample rate, the channel count and `sigmf_datatype`. Each capture boundary carries
 * `trigger_name` set to `capture_label`, with `trigger_time`, `frequency` and `n_dropped_samples` where the recording
 * states them. With `emit_annotations`, each annotation becomes a tag of the `sigmf_annotation_*` keys. With
 * `carry_unknown_fields`, the fields the block does not consume ride verbatim under the `sigmf_*_extra` keys.
 *
 * The counters cover one run. `n_samples_emitted`, `n_capture_boundaries` and `n_annotations_emitted` count what the block
 * published. `n_annotations_collided` counts annotations dropped for sharing an index or for falling outside the emitted
 * range. `n_sample_rate_narrowed` counts rates that change when narrowed to `float`. `n_drop_count_saturated` and
 * `n_annotation_length_saturated` count values clamped to `gr::Size_t`. `n_short_reads` counts reads that returned fewer
 * bytes than asked, and a dataset shorter than its metadata. `n_integral_float_indices`, `n_captures_sorted` and
 * `n_annotations_sorted` count what the parser corrected. `n_leading_items_skipped` holds the items before the first capture
 * segment.
 */
template<sigmf_detail::SigMfSample T>
struct SigMfSource : gr::Block<SigMfSource<T>> {
    using Description = Doc<R""(Streams a SigMF recording (a `.sigmf-meta`/`.sigmf-data` pair) as `Stream<T>`.

The recording's sample rate, center frequency, channel count, capture boundaries and dropped-sample
counts become the framework's reserved tag keys. Its annotations and every field this reader does not
consume travel under `sigmf_`-prefixed keys. The reader takes every datatype the SigMF grammar
defines. These are 8, 16 and 32 bits, signed, unsigned or IEEE float, real or complex, in either byte
order. Archives (`.sigmf`) and non-conforming datasets with a per-capture header are not supported.
A `core:dataset` names a file in the metadata file's own directory. A name that is empty, `.` or
`..`, or that holds a path separator is refused as `dataset_not_local`.

A recording that declares the `gnuradio4` extension states a rate per capture segment in
`gnuradio4:sample_rate`. Each such rate becomes a `sample_rate` tag at the segment's first item, and
index 0 carries the rate in force there. A recording that states no rate publishes no `sample_rate`
tag. With more than one channel, `core:sample_start` and `core:sample_count` count channel sets. The
tag indices and `sigmf_annotation_length` count items. With `offset` non-zero, index 0 carries the
frequency, label and carried fields of the segment in force there. Its time is advanced by the skipped
samples when the rate is known.)"">;

    template<typename U, typename... Arguments>
    using A = gr::Annotated<U, Arguments...>;

    using Component                              = gr::sigmf::ComponentOf<T>;
    static constexpr std::size_t kComponentCount = gr::sigmf::componentsPerItem<T>;

    gr::PortOut<T> out;

    struct Settings {
        A<std::string, gr::Visible, Doc<"base name, .sigmf-meta path or .sigmf-data path, required">, gr::StoppedOnly> file_name;
        A<bool, Doc<"restart at the beginning at the end of the recording">>                                           repeat               = false;
        A<gr::Size_t, gr::Visible, Doc<"items skipped at the start of each pass">, gr::StoppedOnly>                    offset               = 0U;
        A<gr::Size_t, gr::Visible, Doc<"largest item count per pass (0 = all)">, gr::StoppedOnly>                      length               = 0U;
        A<SigMfScaling, Doc<"integer scaling, 'unit' to [-1, 1) or 'raw'">, gr::StoppedOnly>                           scaling              = SigMfScaling::unit;
        A<SigMfTruncation, Doc<"short dataset handling, 'refuse' or 'allow'">, gr::StoppedOnly>                        truncation           = SigMfTruncation::refuse;
        A<bool, Doc<"publish the recording's annotations as tags">, gr::StoppedOnly>                                   emit_annotations     = true;
        A<bool, Doc<"carry unconsumed metadata fields under the sigmf_*_extra keys">, gr::StoppedOnly>                 carry_unknown_fields = true;
        A<std::string, Doc<"trigger_name value at every capture boundary">, gr::StoppedOnly>                           capture_label        = std::string("sigmf:capture");
        A<gr::Size_t, gr::Unit<"byte">, Doc<"largest metadata file read">, gr::StoppedOnly>                            max_metadata_bytes   = 16777216U;
        A<gr::Size_t, Doc<"largest capture segment count read">, gr::StoppedOnly>                                      max_captures         = 1048576U;
        A<gr::Size_t, Doc<"largest annotation count read">, gr::StoppedOnly>                                           max_annotations      = 1048576U;
        A<gr::Size_t, gr::Unit<"byte">, Doc<"largest carried-extras document built">, gr::StoppedOnly>                 max_extra_bytes      = 65536U;

        GR_MAKE_REFLECTABLE(Settings, file_name, repeat, offset, length, scaling, truncation, emit_annotations, carry_unknown_fields, capture_label, max_metadata_bytes, max_captures, max_annotations, max_extra_bytes);
    } settings;

    struct Status {
        A<std::string, gr::Visible, Doc<"the recording's core:datatype">>         datatype;
        A<std::string, Doc<"the recording's core:version">>                       sigmf_version;
        A<float, gr::Visible, gr::Unit<"Hz">, Doc<"the recording's sample rate">> sample_rate  = 0.f;
        A<gr::Size_t, gr::Visible, Doc<"the recording's channel count">>          num_channels = 1U;
        A<std::uint64_t, Doc<"items one pass emits">>                             n_samples    = 0U;
        A<std::string, Doc<"the recording's core:description">>                   sigmf_description;
        A<std::string, Doc<"the recording's core:author">>                        author;
        A<std::string, Doc<"the recording's core:recorder">>                      recorder;
        A<std::string, Doc<"the recording's core:hw">>                            hardware;
        A<std::string, Doc<"the recording's core:license">>                       license;
        A<std::string, Doc<"the recording's core:sha512, unverified">>            sha512;
        A<std::uint64_t, Doc<"items emitted">>                                    n_samples_emitted             = 0U;
        A<std::uint64_t, Doc<"capture boundaries published">>                     n_capture_boundaries          = 0U;
        A<std::uint64_t, Doc<"annotations published">>                            n_annotations_emitted         = 0U;
        A<std::uint64_t, Doc<"annotations dropped">>                              n_annotations_collided        = 0U;
        A<std::uint64_t, Doc<"sample rates changed by the float narrowing">>      n_sample_rate_narrowed        = 0U;
        A<std::uint64_t, Doc<"dropped-sample counts clamped to gr::Size_t">>      n_drop_count_saturated        = 0U;
        A<std::uint64_t, Doc<"short reads">>                                      n_short_reads                 = 0U;
        A<std::uint64_t, Doc<"index tokens written with an all-zero fraction">>   n_integral_float_indices      = 0U;
        A<std::uint64_t, Doc<"capture arrays sorted">>                            n_captures_sorted             = 0U;
        A<std::uint64_t, Doc<"annotation arrays sorted">>                         n_annotations_sorted          = 0U;
        A<std::uint64_t, Doc<"leading items before the first capture segment">>   n_leading_items_skipped       = 0U;
        A<std::uint64_t, Doc<"annotation lengths clamped to gr::Size_t">>         n_annotation_length_saturated = 0U;

        GR_MAKE_REFLECTABLE(Status, datatype, sigmf_version, sample_rate, num_channels, n_samples, sigmf_description, author, recorder, hardware, license, sha512, //
            n_samples_emitted, n_capture_boundaries, n_annotations_emitted, n_annotations_collided, n_sample_rate_narrowed, n_drop_count_saturated, n_short_reads, //
            n_integral_float_indices, n_captures_sorted, n_annotations_sorted, n_leading_items_skipped, n_annotation_length_saturated);
    } status;

    GR_MAKE_REFLECTABLE(SigMfSource, out, settings, status);

    struct ScheduledTag {
        std::uint64_t index{0U};
        property_map  map{};
        bool          fromCapture{false};
        bool          fromAnnotation{false};
    };

    std::ifstream                  _data{};
    std::vector<ScheduledTag>      _schedule{};
    std::vector<std::byte>         _staging{};
    gr::sigmf::DecodeFn<Component> _decode{nullptr};
    std::size_t                    _bytesPerItem{0UZ};
    std::uint64_t                  _itemsPerPass{0U};
    std::uint64_t                  _itemIndex{0U};
    std::size_t                    _nextTag{0UZ};
    std::uint64_t                  _dataStartByte{0U};
    std::uint64_t                  _firstCollisionIndex{0U};
    std::uint64_t                  _shortfallItems{0U};
    bool                           _started{false};
    std::string                    _summary{};

    using gr::Block<SigMfSource<T>>::Block;

    std::optional<gr::Refused> checkSettings(const Settings& s) const {
        if (const std::optional<std::string> refused = sigmf_detail::fileNameRefusal(s.file_name.value); refused) {
            return gr::Refused(s.file_name, *refused);
        }
        return {};
    }

    void start() {
        resetRunState();
        if (const std::expected<void, gr::Error> opened = openRecording(); !opened) {
            throw gr::exception(opened.error().message, opened.error().sourceLocation);
        }
        _started = true;
    }

    void stop() {
        _data.close();
        _schedule.clear();
        _staging.clear();
        if (_started) {
            reportRun();
            _started = false;
        }
    }

    [[nodiscard]] gr::work::Status processBulk(gr::OutputSpanLike auto& outSpan) {
        if (_itemsPerPass == 0U || _decode == nullptr || _itemIndex >= _itemsPerPass) {
            outSpan.publish(0UZ); // a pass that ran out is done, whichever call observes it
            return gr::work::Status::DONE;
        }
        if (outSpan.size() == 0UZ) {
            outSpan.publish(0UZ);
            return gr::work::Status::INSUFFICIENT_OUTPUT_ITEMS;
        }

        const std::uint64_t remaining = _itemsPerPass - _itemIndex;
        std::size_t         count     = static_cast<std::size_t>(std::min<std::uint64_t>(outSpan.size(), remaining));
        count                         = std::min(count, _staging.size() / _bytesPerItem);
        count                         = countFittingTagRoom(count, outSpan.tags.size());
        if (count == 0UZ) {
            outSpan.publish(0UZ);
            return gr::work::Status::INSUFFICIENT_OUTPUT_ITEMS;
        }

        const std::size_t wantedBytes = count * _bytesPerItem;
        _data.read(reinterpret_cast<char*>(_staging.data()), static_cast<std::streamsize>(wantedBytes));
        const std::size_t readBytes = static_cast<std::size_t>(_data.gcount());
        if (readBytes < wantedBytes) {
            ++status.n_short_reads;
            _data.clear();
            count = readBytes / _bytesPerItem;
            if (count == 0UZ) {
                _itemsPerPass = _itemIndex; // nothing further will arrive from this handle
                outSpan.publish(0UZ);
                return gr::work::Status::DONE;
            }
        }

        std::ignore = _decode(_staging.data(), componentsOf(outSpan.data()), count * kComponentCount);
        publishScheduledTags(outSpan, count);

        _itemIndex += count;
        status.n_samples_emitted += count;
        outSpan.publish(count);

        if (_itemIndex < _itemsPerPass) {
            return gr::work::Status::OK;
        }
        if (settings.repeat) { // a repeat is a discontinuity in content, and the capture tag marks it
            _itemIndex = 0U;
            _nextTag   = 0UZ;
            _data.clear();
            _data.seekg(static_cast<std::streamoff>(_dataStartByte));
            return gr::work::Status::OK;
        }
        return gr::work::Status::DONE;
    }

private:
    [[nodiscard]] static gr::Error refusal(std::string_view code, std::string_view detail, std::source_location location = std::source_location::current()) { return sigmf_detail::refusal("SigMfSource", code, detail, location); }

    void resetRunState() {
        status.n_samples_emitted             = 0U;
        status.n_capture_boundaries          = 0U;
        status.n_annotations_emitted         = 0U;
        status.n_annotations_collided        = 0U;
        status.n_sample_rate_narrowed        = 0U;
        status.n_drop_count_saturated        = 0U;
        status.n_short_reads                 = 0U;
        status.n_integral_float_indices      = 0U;
        status.n_captures_sorted             = 0U;
        status.n_annotations_sorted          = 0U;
        status.n_leading_items_skipped       = 0U;
        status.n_annotation_length_saturated = 0U;
        _schedule.clear();
        _staging.clear();
        _decode              = nullptr;
        _bytesPerItem        = 0UZ;
        _itemsPerPass        = 0U;
        _itemIndex           = 0U;
        _nextTag             = 0UZ;
        _dataStartByte       = 0U;
        _firstCollisionIndex = 0U;
        _shortfallItems      = 0U;
        _started             = false;
        _summary.clear();
        _data.close();
        _data.clear();
    }

    /// The scalar components of a run of items. A real `T` is its own component type.
    [[nodiscard]] static Component* componentsOf(T* items) noexcept {
        if constexpr (std::same_as<Component, T>) {
            return items;
        } else {
            return reinterpret_cast<Component*>(items);
        }
    }

    /// Validate the whole recording, then open the dataset. Every failure here refuses the start.
    [[nodiscard]] std::expected<void, gr::Error> openRecording() {
        const auto paths = sigmf_detail::localPair(settings.file_name.value);
        if (!paths) {
            return std::unexpected(refusal(paths.error().code, std::format("{}, which this block does not open", paths.error().message)));
        }
        const std::filesystem::path& metaPath = paths->metadata;

        std::error_code fileStatus;
        if (!std::filesystem::exists(metaPath, fileStatus)) {
            return std::unexpected(refusal("meta_not_found", std::format("'{}' does not exist", metaPath.string())));
        }
        if (!std::filesystem::is_regular_file(metaPath, fileStatus)) {
            return std::unexpected(refusal("path_unreadable", std::format("'{}' is not a regular file", metaPath.string())));
        }
        const std::uintmax_t metaSize = std::filesystem::file_size(metaPath, fileStatus);
        if (fileStatus) {
            return std::unexpected(refusal("path_unreadable", std::format("'{}': {}", metaPath.string(), fileStatus.message())));
        }
        if (metaSize > static_cast<std::uintmax_t>(settings.max_metadata_bytes.value)) {
            return std::unexpected(refusal("meta_too_large", std::format("'{}' is {} bytes, above the bound of {}", metaPath.string(), metaSize, settings.max_metadata_bytes.value)));
        }
        std::ifstream metaStream(metaPath, std::ios::binary);
        if (!metaStream) {
            return std::unexpected(refusal("path_unreadable", std::format("'{}' could not be opened for reading", metaPath.string())));
        }
        std::string text(static_cast<std::size_t>(metaSize), '\0');
        metaStream.read(text.data(), static_cast<std::streamsize>(text.size()));
        text.resize(static_cast<std::size_t>(std::max<std::streamsize>(metaStream.gcount(), 0)));

        const gr::sigmf::Limits  limits{static_cast<std::uint64_t>(settings.max_captures.value), static_cast<std::uint64_t>(settings.max_annotations.value), gr::sigmf::kMaxUnsortedEntries};
        gr::sigmf::ParseCounters counters{};
        auto                     parsed = gr::sigmf::parse(text, limits, counters);
        status.n_integral_float_indices = counters.nIntegralFloatIndices;
        status.n_captures_sorted        = counters.nCapturesSorted;
        status.n_annotations_sorted     = counters.nAnnotationsSorted;
        if (!parsed) {
            return std::unexpected(refusal(parsed.error().code, parsed.error().message));
        }
        const gr::sigmf::Metadata& metadata = *parsed;

        if (auto badVersion = gr::sigmf::checkVersion(metadata.global.version); badVersion) {
            return std::unexpected(refusal(badVersion->code, badVersion->message));
        }

        auto fileType = gr::sigmf::parseDatatype(metadata.global.datatype);
        if (!fileType) {
            return std::unexpected(refusal(fileType.error(), std::format("'core:datatype' is '{}'", metadata.global.datatype)));
        }
        if (fileType->domain != gr::sigmf::domainOf<T>()) {
            return std::unexpected(refusal("datatype_domain", std::format("'core:datatype' is '{}' but the port carries '{}'", metadata.global.datatype, gr::meta::type_name<T>())));
        }
        auto decoder = gr::sigmf::selectDecoder<Component>(*fileType, sigmf_detail::codecScaling(settings.scaling));
        if (!decoder) {
            return std::unexpected(refusal(decoder.error(), std::format("'core:datatype' is '{}' and the port carries '{}'", metadata.global.datatype, gr::meta::type_name<T>())));
        }
        _decode       = *decoder;
        _bytesPerItem = fileType->bytesPerSample();

        if (metadata.global.metadataOnly.value_or(false)) {
            return std::unexpected(refusal("metadata_only", "'core:metadata_only' is true, so there is no dataset to stream"));
        }
        auto located = gr::sigmf::datasetPath(metaPath, metadata.global);
        if (!located) {
            return std::unexpected(refusal(located.error().code, located.error().message));
        }
        const std::filesystem::path& dataPath = *located;
        if (metadata.global.dataset) {
            if (!std::filesystem::exists(dataPath, fileStatus)) {
                return std::unexpected(refusal("nonconforming_dataset", std::format("'core:dataset' names '{}', which does not exist", dataPath.string())));
            }
        } else if (!std::filesystem::exists(dataPath, fileStatus)) {
            return std::unexpected(refusal("data_not_found", std::format("'{}' does not exist", dataPath.string())));
        }
        if (!std::filesystem::is_regular_file(dataPath, fileStatus)) {
            return std::unexpected(refusal("path_unreadable", std::format("'{}' is not a regular file", dataPath.string())));
        }

        if (auto badDocument = gr::sigmf::validateForStreaming(metadata); badDocument) {
            return std::unexpected(refusal(badDocument->code, badDocument->message));
        }

        const std::uintmax_t dataSize = std::filesystem::file_size(dataPath, fileStatus);
        if (fileStatus) {
            return std::unexpected(refusal("path_unreadable", std::format("'{}': {}", dataPath.string(), fileStatus.message())));
        }
        if (std::expected<void, gr::Error> built = buildSchedule(metadata, dataPath, static_cast<std::uint64_t>(dataSize)); !built) {
            return built;
        }

        _data.open(dataPath, std::ios::binary);
        if (!_data) {
            return std::unexpected(refusal("path_unreadable", std::format("'{}' could not be opened for reading", dataPath.string())));
        }
        _data.seekg(static_cast<std::streamoff>(_dataStartByte));
        return {};
    }

    /// Reflect the recording's own description onto the status values.
    void reflectMetadata(const gr::sigmf::Metadata& metadata) {
        status.datatype          = metadata.global.datatype;
        status.sigmf_version     = metadata.global.version;
        status.sigmf_description = metadata.global.description.value_or("");
        status.author            = metadata.global.author.value_or("");
        status.recorder          = metadata.global.recorder.value_or("");
        status.hardware          = metadata.global.hardware.value_or("");
        status.license           = metadata.global.license.value_or("");
        status.sha512            = metadata.global.sha512.value_or("");
        status.num_channels      = static_cast<gr::Size_t>(metadata.global.numChannels.value_or(1U));

        if (metadata.global.sampleRate) {
            const float narrowed = static_cast<float>(*metadata.global.sampleRate);
            status.sample_rate   = narrowed;
            if (static_cast<double>(narrowed) != *metadata.global.sampleRate) {
                status.n_sample_rate_narrowed = 1U;
            }
        } else {
            status.sample_rate = 0.f;
        }
    }

    /// Build the carriage document for one object kind. An oversized document is refused, not truncated.
    ///
    /// `core:sample_rate` and `core:frequency` are carried although this block consumes them. The
    /// sample rate loses precision when narrowed to the reserved `float` key. The carried exact
    /// original makes the round trip reconstructible.
    [[nodiscard]] std::expected<std::string, gr::Error> carriageFor(const gr::sigmf::json::Value& extra, std::string_view consumedKey, std::optional<double> consumedValue) {
        if (!settings.carry_unknown_fields) {
            return std::string();
        }
        gr::sigmf::json::Value document = extra;
        if (consumedValue) {
            document.set(consumedKey, gr::sigmf::json::Value::fromDouble(*consumedValue));
        }
        if (document.size() == 0UZ) {
            return std::string();
        }
        std::string text = gr::sigmf::json::write(document);
        if (text.size() > static_cast<std::size_t>(settings.max_extra_bytes.value)) {
            return std::unexpected(refusal("extras_too_large", std::format("a carried document is {} bytes, above the bound of {}", text.size(), settings.max_extra_bytes.value)));
        }
        return text;
    }

    [[nodiscard]] std::expected<void, gr::Error> buildSchedule(const gr::sigmf::Metadata& metadata, const std::filesystem::path& dataPath, std::uint64_t dataSize) {
        reflectMetadata(metadata);

        const std::uint64_t trailingBytes = metadata.global.trailingBytes.value_or(0U);
        if (trailingBytes > dataSize) {
            return std::unexpected(refusal("data_truncated", std::format("'{}' is {} bytes, below the {} trailing bytes the metadata states", dataPath.string(), dataSize, trailingBytes)));
        }
        const std::uint64_t usableBytes = dataSize - trailingBytes;
        if (usableBytes % static_cast<std::uint64_t>(_bytesPerItem) != 0U) {
            return std::unexpected(refusal("data_not_whole_samples", std::format("{} usable bytes are not a whole multiple of the {}-byte item stride", usableBytes, _bytesPerItem)));
        }
        const std::uint64_t itemsPerSample = static_cast<std::uint64_t>(status.num_channels.value);
        const std::uint64_t itemsInFile    = usableBytes / static_cast<std::uint64_t>(_bytesPerItem);
        if (itemsInFile % itemsPerSample != 0U) {
            return std::unexpected(refusal("data_not_whole_samples", std::format("{} items are not a whole multiple of the {} interleaved channels", itemsInFile, itemsPerSample)));
        }

        const std::uint64_t globalOffset = metadata.global.offset.value_or(0U);
        const std::uint64_t streamBase   = metadata.captures.front().sampleStart;
        const std::uint64_t leadingGap   = streamBase - globalOffset; // validateForStreaming proved this is non-negative
        std::uint64_t       leadingItems = 0U;
        if (!sigmf_detail::checkedMultiply(leadingGap, itemsPerSample, leadingItems)) {
            return std::unexpected(refusal("index_overflow", std::format("the leading gap of {} samples overflows the item index", leadingGap)));
        }
        if (leadingItems > itemsInFile) {
            return std::unexpected(refusal("data_truncated", std::format("the first capture segment begins {} items into a dataset holding {}", leadingItems, itemsInFile)));
        }
        status.n_leading_items_skipped = leadingItems;

        const std::uint64_t availableItems = itemsInFile - leadingItems;
        const std::uint64_t impliedSamples = impliedSampleCount(metadata, streamBase);
        std::uint64_t       impliedItems   = 0U;
        if (!sigmf_detail::checkedMultiply(impliedSamples, itemsPerSample, impliedItems)) {
            return std::unexpected(refusal("index_overflow", std::format("the implied span of {} samples overflows the item index", impliedSamples)));
        }
        if (impliedItems > availableItems) {
            if (settings.truncation != SigMfTruncation::allow) {
                return std::unexpected(refusal("data_truncated", std::format("the metadata implies {} items, the dataset holds {}, a shortfall of {}", impliedItems, availableItems, impliedItems - availableItems)));
            }
            _shortfallItems = impliedItems - availableItems;
            ++status.n_short_reads;
        }

        const std::uint64_t skipItems = static_cast<std::uint64_t>(settings.offset.value);
        std::uint64_t       emitted   = availableItems > skipItems ? availableItems - skipItems : 0U;
        if (settings.length.value != 0U) {
            emitted = std::min(emitted, static_cast<std::uint64_t>(settings.length.value));
        }
        _itemsPerPass    = emitted;
        status.n_samples = emitted;
        _dataStartByte   = (leadingItems + skipItems) * static_cast<std::uint64_t>(_bytesPerItem);

        // A recording that declares the gnuradio4 extension states its rates per segment. Those fields become tags
        // and leave the carriage.
        const bool segmentRates = gr::sigmf::declaresExtension(metadata.global.extra, sigmf_detail::kExtensionName);
        const auto rateOf       = [segmentRates](const gr::sigmf::Capture& capture) -> std::optional<double> {
            if (const gr::sigmf::json::Value* field = segmentRates ? capture.extra.find(sigmf_detail::kSegmentRateField) : nullptr; field != nullptr && field->isNumber()) {
                return field->number().real;
            }
            return std::nullopt;
        };
        const auto carriedOf = [segmentRates](const gr::sigmf::json::Value& extra, std::string_view consumed) {
            gr::sigmf::json::Value carried = extra;
            if (segmentRates) {
                carried.erase(consumed);
            }
            return carried;
        };
        const std::expected<std::string, gr::Error> globalExtra = carriageFor(carriedOf(metadata.global.extra, sigmf_detail::kRateChangesField), "core:sample_rate", metadata.global.sampleRate);
        if (!globalExtra) {
            return std::unexpected(globalExtra.error());
        }

        std::map<std::uint64_t, ScheduledTag> byIndex;
        const auto                            slotFor = [&byIndex](std::uint64_t index) -> ScheduledTag& {
            auto [it, inserted] = byIndex.try_emplace(index);
            if (inserted) {
                it->second.index = index;
            }
            return it->second;
        };

        // The segments before the first emitted item, followed to find what is in force there. The frequency is the
        // last one stated. The time runs on from the last stated time at the rate in force, across dropped samples.
        std::optional<double>        rateAtStart = metadata.global.sampleRate; // the rate in force at the first emitted item
        std::optional<std::size_t>   inForce;                                  // the last segment beginning before that item
        std::optional<double>        frequencyInForce;
        std::optional<std::uint64_t> clockBaseNs;           // the last stated time
        double                       clockAdvanceNs  = 0.0; // the time elapsed since it, up to the segment in force
        bool                         boundaryAtStart = false;
        const auto                   runClock        = [&clockBaseNs, &clockAdvanceNs](std::uint64_t elapsedSamples, std::optional<double> rate) {
            if (elapsedSamples == 0U) {
                return;
            }
            if (!rate || *rate <= 0.0) {
                clockBaseNs.reset(); // the time cannot run on without a rate
                return;
            }
            clockAdvanceNs += static_cast<double>(elapsedSamples) * 1e9 / *rate;
        };
        for (std::size_t i = 0UZ; i < metadata.captures.size(); ++i) {
            const gr::sigmf::Capture&   capture     = metadata.captures[i];
            const std::optional<double> segmentRate = rateOf(capture);
            if (segmentRate && static_cast<double>(static_cast<float>(*segmentRate)) != *segmentRate) {
                ++status.n_sample_rate_narrowed;
            }
            std::uint64_t                        index   = 0U;
            const std::expected<bool, gr::Error> inRange = tagIndexFor(capture.sampleStart, streamBase, itemsPerSample, skipItems, index);
            if (!inRange) {
                return std::unexpected(inRange.error());
            }
            if (!*inRange) {
                if (inForce) {
                    const gr::sigmf::Capture& previous = metadata.captures[*inForce];
                    runClock(capture.sampleStart - previous.sampleStart + gr::sigmf::droppedBetween(previous, capture).value_or(0U), rateAtStart);
                }
                if (capture.datetime) {
                    if (const auto stamp = gr::sigmf::parseDatetimeNs(*capture.datetime); stamp) {
                        clockBaseNs    = *stamp;
                        clockAdvanceNs = 0.0;
                    }
                }
                if (capture.frequency) {
                    frequencyInForce = capture.frequency;
                }
                inForce     = i;
                rateAtStart = segmentRate ? segmentRate : rateAtStart;
                continue;
            }
            if (index == 0U) {
                boundaryAtStart = true;
                rateAtStart     = segmentRate ? segmentRate : rateAtStart;
            }
            ScheduledTag& slot = slotFor(index);
            slot.fromCapture   = true;
            gr::tag::put(slot.map, gr::tag::TRIGGER_NAME, settings.capture_label.value);
            gr::tag::put(slot.map, gr::tag::TRIGGER_OFFSET, 0.f);
            if (capture.datetime) {
                if (const auto stamp = gr::sigmf::parseDatetimeNs(*capture.datetime); stamp) {
                    gr::tag::put(slot.map, gr::tag::TRIGGER_TIME, *stamp);
                }
            }
            if (capture.frequency) {
                gr::tag::put(slot.map, gr::tag::FREQUENCY, *capture.frequency);
            }
            if (i > 0UZ) {
                if (const auto dropped = gr::sigmf::droppedBetween(metadata.captures[i - 1UZ], capture); dropped && *dropped > 0U) {
                    constexpr std::uint64_t kMaxDropCount = std::numeric_limits<gr::Size_t>::max();
                    std::uint64_t           value         = *dropped;
                    if (value > kMaxDropCount) {
                        value = kMaxDropCount;
                        ++status.n_drop_count_saturated;
                    }
                    gr::tag::put(slot.map, gr::tag::N_DROPPED_SAMPLES, static_cast<gr::Size_t>(value));
                }
            }
            if (segmentRate) {
                gr::tag::put(slot.map, gr::tag::SAMPLE_RATE, static_cast<float>(*segmentRate));
            }
            const std::expected<std::string, gr::Error> captureExtra = carriageFor(carriedOf(capture.extra, sigmf_detail::kSegmentRateField), "core:frequency", capture.frequency);
            if (!captureExtra) {
                return std::unexpected(captureExtra.error());
            }
            if (!captureExtra->empty()) {
                gr::tag::put(slot.map, sigmf_keys::kCaptureExtra, *captureExtra);
            }
        }

        if (inForce && !boundaryAtStart) { // the first emitted item lies inside a segment, which index 0 then describes
            const gr::sigmf::Capture& capture = metadata.captures[*inForce];
            ScheduledTag&             slot    = slotFor(0U);
            slot.fromCapture                  = true;
            gr::tag::put(slot.map, gr::tag::TRIGGER_NAME, settings.capture_label.value);
            gr::tag::put(slot.map, gr::tag::TRIGGER_OFFSET, 0.f);
            runClock(skipItems / itemsPerSample - (capture.sampleStart - streamBase), rateAtStart);
            if (clockBaseNs) {
                gr::tag::put(slot.map, gr::tag::TRIGGER_TIME, *clockBaseNs + static_cast<std::uint64_t>(std::round(clockAdvanceNs)));
            }
            if (frequencyInForce) {
                gr::tag::put(slot.map, gr::tag::FREQUENCY, *frequencyInForce);
            }
            const std::expected<std::string, gr::Error> captureExtra = carriageFor(carriedOf(capture.extra, sigmf_detail::kSegmentRateField), "core:frequency", capture.frequency);
            if (!captureExtra) {
                return std::unexpected(captureExtra.error());
            }
            if (!captureExtra->empty()) {
                gr::tag::put(slot.map, sigmf_keys::kCaptureExtra, *captureExtra);
            }
        }

        if (settings.emit_annotations) {
            std::vector<std::uint64_t> annotated;
            for (const gr::sigmf::Annotation& annotation : metadata.annotations) {
                std::uint64_t index = 0U;
                if (annotation.sampleStart < streamBase) { // inside the leading gap, annotating items that are not emitted
                    noteDroppedAnnotation(annotation.sampleStart);
                    continue;
                }
                const std::expected<bool, gr::Error> inRange = tagIndexFor(annotation.sampleStart, streamBase, itemsPerSample, skipItems, index);
                if (!inRange) {
                    return std::unexpected(inRange.error());
                }
                if (!*inRange) {
                    noteDroppedAnnotation(annotation.sampleStart);
                    continue;
                }
                if (std::ranges::find(annotated, index) != annotated.end()) {
                    noteDroppedAnnotation(annotation.sampleStart); // a property_map cannot hold two values under one key
                    continue;
                }
                annotated.push_back(index);
                ScheduledTag& slot  = slotFor(index);
                slot.fromAnnotation = true;
                if (annotation.label) {
                    gr::tag::put(slot.map, sigmf_keys::kAnnotationLabel, *annotation.label);
                }
                if (annotation.sampleCount) { // channel sets in the file, items on the tag
                    constexpr std::uint64_t kMaxLength = std::numeric_limits<gr::Size_t>::max();
                    std::uint64_t           items      = 0U;
                    if (!sigmf_detail::checkedMultiply(*annotation.sampleCount, itemsPerSample, items) || items > kMaxLength) {
                        items = kMaxLength;
                        ++status.n_annotation_length_saturated;
                    }
                    gr::tag::put(slot.map, sigmf_keys::kAnnotationLength, static_cast<gr::Size_t>(items));
                }
                if (annotation.freqLower) {
                    gr::tag::put(slot.map, sigmf_keys::kAnnotationFreqLower, *annotation.freqLower);
                }
                if (annotation.freqUpper) {
                    gr::tag::put(slot.map, sigmf_keys::kAnnotationFreqUpper, *annotation.freqUpper);
                }
                if (annotation.comment) {
                    gr::tag::put(slot.map, sigmf_keys::kAnnotationComment, *annotation.comment);
                }
                if (annotation.generator) {
                    gr::tag::put(slot.map, sigmf_keys::kAnnotationGenerator, *annotation.generator);
                }
                if (annotation.uuid) {
                    gr::tag::put(slot.map, sigmf_keys::kAnnotationUuid, *annotation.uuid);
                }
                const std::expected<std::string, gr::Error> annotationExtra = carriageFor(annotation.extra, {}, std::nullopt);
                if (!annotationExtra) {
                    return std::unexpected(annotationExtra.error());
                }
                if (!annotationExtra->empty()) {
                    gr::tag::put(slot.map, sigmf_keys::kAnnotationExtra, *annotationExtra);
                }
            }
        }

        if (_itemsPerPass > 0U) { // the recording's own description rides the tag at stream index 0
            ScheduledTag& slot = slotFor(0U);
            if (rateAtStart) {
                gr::tag::put(slot.map, gr::tag::SAMPLE_RATE, static_cast<float>(*rateAtStart));
            }
            gr::tag::put(slot.map, gr::tag::NUM_CHANNELS, status.num_channels.value);
            gr::tag::put(slot.map, sigmf_keys::kDatatype, metadata.global.datatype);
            if (!globalExtra->empty()) {
                gr::tag::put(slot.map, sigmf_keys::kGlobalExtra, *globalExtra);
            }
        }

        _schedule.reserve(byIndex.size());
        for (auto& [index, entry] : byIndex) {
            if (index < _itemsPerPass) {
                _schedule.push_back(std::move(entry));
            } else if (entry.fromAnnotation) {
                ++status.n_annotations_collided;
            }
        }

        // One staging allocation for the whole run, sized from the port's chunk bound. A floor keeps a block driven
        // outside a graph, where the port reports no size, from reading one item per call.
        const std::size_t chunkItems = std::clamp(out.bufferSize(), 4096UZ, 65536UZ);
        _staging.assign(chunkItems * _bytesPerItem, std::byte{});
        return {};
    }

    void noteDroppedAnnotation(std::uint64_t sampleStart) {
        if (status.n_annotations_collided == 0U) {
            _firstCollisionIndex = sampleStart;
        }
        ++status.n_annotations_collided;
    }

    /// The highest sample index the metadata refers to, relative to the first capture boundary.
    [[nodiscard]] static std::uint64_t impliedSampleCount(const gr::sigmf::Metadata& metadata, std::uint64_t streamBase) {
        std::uint64_t implied = 1U; // the first capture segment's own sample
        for (const gr::sigmf::Capture& capture : metadata.captures) {
            implied = std::max(implied, capture.sampleStart - streamBase + 1U);
        }
        for (const gr::sigmf::Annotation& annotation : metadata.annotations) {
            if (annotation.sampleStart < streamBase) {
                continue;
            }
            const std::uint64_t span = std::max<std::uint64_t>(annotation.sampleCount.value_or(1U), 1U);
            const std::uint64_t end  = annotation.sampleStart - streamBase;
            if (end > std::numeric_limits<std::uint64_t>::max() - span) {
                continue;
            }
            implied = std::max(implied, end + span);
        }
        return implied;
    }

    /// The stream index of a SigMF sample index, or false when it falls outside the emitted range.
    [[nodiscard]] std::expected<bool, gr::Error> tagIndexFor(std::uint64_t sampleStart, std::uint64_t streamBase, std::uint64_t itemsPerSample, std::uint64_t skipItems, std::uint64_t& index) const {
        if (sampleStart < streamBase) {
            return false;
        }
        std::uint64_t items = 0U;
        if (!sigmf_detail::checkedMultiply(sampleStart - streamBase, itemsPerSample, items)) {
            return std::unexpected(refusal("index_overflow", std::format("a sample index of {} overflows the item index", sampleStart)));
        }
        if (items < skipItems) {
            return false;
        }
        index = items - skipItems;
        return true;
    }

    /// Shorten the produced range until every tag inside it fits the span's tag capacity. A recording with
    /// annotations denser than one span carries is emitted over more calls, and no tag is lost. The placement is
    /// unchanged because every index is absolute.
    [[nodiscard]] std::size_t countFittingTagRoom(std::size_t count, std::size_t tagRoom) const {
        if (tagRoom == 0UZ) {
            return count; // a span with no room for tags still carries its samples and does not stall
        }
        std::size_t admitted = 0UZ;
        for (std::size_t entry = _nextTag; entry < _schedule.size() && _schedule[entry].index < _itemIndex + count; ++entry) {
            if (admitted == tagRoom) {
                return static_cast<std::size_t>(_schedule[entry].index - _itemIndex);
            }
            ++admitted;
        }
        return count;
    }

    void publishScheduledTags(gr::OutputSpanLike auto& outSpan, std::size_t count) {
        while (_nextTag < _schedule.size() && _schedule[_nextTag].index < _itemIndex + count) {
            const ScheduledTag& entry = _schedule[_nextTag];
            if (entry.index >= _itemIndex) {
                outSpan.publishTag(property_map(entry.map), static_cast<std::size_t>(entry.index - _itemIndex));
                if (entry.fromCapture) {
                    ++status.n_capture_boundaries;
                }
                if (entry.fromAnnotation) {
                    ++status.n_annotations_emitted;
                }
            }
            ++_nextTag;
        }
    }

    void reportRun() {
        std::string line = std::format("SigMfSource '{}': {} items emitted", this->name, status.n_samples_emitted.value);
        const auto  note = [&line](std::string_view text) { line.append(text); };
        if (status.n_capture_boundaries.value != 0U) {
            note(std::format(", {} capture boundaries", status.n_capture_boundaries.value));
        }
        if (status.n_annotations_emitted.value != 0U) {
            note(std::format(", {} annotations", status.n_annotations_emitted.value));
        }
        if (status.n_annotations_collided.value != 0U) {
            note(std::format(", {} annotations dropped (first at sample {}: an index already carried one, or it fell outside the emitted range)", status.n_annotations_collided.value, _firstCollisionIndex));
        }
        if (status.n_sample_rate_narrowed.value != 0U) {
            note(std::format(", {} sample rates did not survive narrowing to float", status.n_sample_rate_narrowed.value));
        }
        if (status.n_drop_count_saturated.value != 0U) {
            note(std::format(", {} dropped-sample counts saturated", status.n_drop_count_saturated.value));
        }
        if (status.n_short_reads.value != 0U) {
            note(std::format(", {} short reads, a shortfall of {} items", status.n_short_reads.value, _shortfallItems));
        }
        if (status.n_integral_float_indices.value != 0U) {
            note(std::format(", {} index tokens written with an all-zero fraction", status.n_integral_float_indices.value));
        }
        if (status.n_captures_sorted.value != 0U) {
            note(", 'captures' arrived unsorted and was sorted");
        }
        if (status.n_annotations_sorted.value != 0U) {
            note(", 'annotations' arrived unsorted and was sorted");
        }
        if (status.n_leading_items_skipped.value != 0U) {
            note(std::format(", {} leading items no capture segment describes were skipped", status.n_leading_items_skipped.value));
        }
        if (status.n_annotation_length_saturated.value != 0U) {
            note(std::format(", {} annotation lengths saturated", status.n_annotation_length_saturated.value));
        }
        _summary = std::move(line);
        std::println("{}", _summary);
    }
};

static_assert(gr::BlockLike<SigMfSource<std::complex<float>>>);

GR_REGISTER_BLOCK(gr::blocks::fileio::SigMfSink, [T], [ uint8_t, int16_t, int32_t, float, std::complex<float> ])

/**
 * @brief Writes a stream and the tags describing it as a conforming SigMF recording.
 *
 * The block is a sink. It writes `<file_name>.sigmf-data` as the stream arrives, encoded under `datatype` and
 * `scaling`, and composes `<file_name>.sigmf-meta` from the tags it has seen. With `overwrite` false, a start where
 * either file exists is refused. `sample_rate` and `num_channels` stand until the first tag of that key. `max_bytes`
 * ends the recording at that dataset size, and `meta_rewrite_period` rewrites the metadata every that many items. At
 * `stop()` the block flushes and closes the dataset, then writes the metadata. A reader that finds the metadata file
 * finds the whole dataset behind it. A failure at `stop()` goes out as an error message.
 *
 * The counters cover one run. `n_samples_written`, `n_captures_written` and `n_annotations_written` count what the block
 * wrote, and `n_samples_clipped` the components that saturated in an integer format. `n_captures_dropped` and
 * `n_annotations_dropped` count entries past `max_captures` and `max_annotations`. `n_sample_rate_changes` counts the rate
 * changes, and `n_datatype_changes_ignored` the `sigmf_datatype` tags the block ignored. `n_carried_rate_superseded` counts a
 * carried exact rate that the observed rate replaced. `n_meta_keys_overridden` counts carried keys a derived field
 * displaced, `n_meta_keys_dropped` carried keys this block never writes, and `n_extras_unparsable` carried documents that
 * are not a JSON object. `n_tags_aligned` counts tags moved down to a channel-set boundary, `n_items_cut` the items of a
 * partial last channel set, `n_entries_cut` the segments and annotations that began in it, and `n_annotations_shortened`
 * the annotations cut to end at the last written sample.
 */
template<sigmf_detail::SigMfSample T>
struct SigMfSink : gr::Block<SigMfSink<T>> {
    using Description = Doc<R""(Writes a `Stream<T>` as a SigMF recording (a `.sigmf-meta`/`.sigmf-data` pair).

The reserved `sample_rate`, `num_channels`, `frequency`, `trigger_time` and `n_dropped_samples` keys
become the recording's global fields and capture segments. The `sigmf_annotation_*` keys become its
annotation list. The `sigmf_*_extra` documents are written back verbatim. `core:sha512` is never
written. A hash of another file's bytes would be a false statement about these bytes.

SigMF states one `core:sample_rate` per recording, in `global`, and none per capture segment. A
`sample_rate` tag that changes the rate in force opens a capture segment at its sample, and the
recording's `core:sample_rate` is the rate in force at the end. A recording whose rate changed also
carries `gnuradio4:sample_rate_changes`, the count of changes, in `global`. It carries
`gnuradio4:sample_rate` in its first segment and in each segment a change opened. That field is the
rate from the segment's first sample on. A segment without that field runs at the rate of the last
segment before it that states one. SigMF requires a declaration of every namespace outside `core`.
Such a recording lists `gnuradio4` in `core:extensions` with version 1.0.0 and `optional` true.
A recording without a rate change carries no `gnuradio4` field and no declaration of it.

With more than one channel, `core:sample_start`, `core:global_index` and `core:sample_count` count
channel sets, and the tag indices and `sigmf_annotation_length` count items. A tag off a channel-set
boundary moves down to the boundary and is counted. A length in items rounds up to whole channel
sets. A stream that ends inside a channel set loses that partial set from the dataset at `stop()`.
The segments and annotations that begin in the cut set are removed and counted. `max_bytes` rounds
down to whole channel sets. An annotation that runs past the last written sample is shortened to end
there and counted.

The metadata file is replaced through a sibling temporary. A reader never sees a partial one. The
dataset is not flushed to the disk before a periodic rewrite. After a power loss, the last periodic
metadata can name more samples than the dataset holds. The written datatype is little-endian. A carried `_be` spelling under `datatype = "auto"` is written as
its `_le` counterpart and counted as an ignored datatype change.)"">;

    template<typename U, typename... Arguments>
    using A = gr::Annotated<U, Arguments...>;

    using Component                              = gr::sigmf::ComponentOf<T>;
    static constexpr std::size_t kComponentCount = gr::sigmf::componentsPerItem<T>;

    static constexpr std::string_view kRateChangesField = sigmf_detail::kRateChangesField;
    static constexpr std::string_view kSegmentRateField = sigmf_detail::kSegmentRateField;
    static constexpr std::string_view kExtensionName    = sigmf_detail::kExtensionName;
    static constexpr std::string_view kExtensionVersion = sigmf_detail::kExtensionVersion;

    /// A rate taking effect at a sample.
    struct RateChange {
        std::uint64_t sampleStart{0U};
        float         rate{0.f};
    };

    gr::PortIn<T> in;

    struct Settings {
        A<std::string, gr::Visible, Doc<"base path of the .sigmf-data and .sigmf-meta pair, required">, gr::StoppedOnly> file_name;
        A<bool, Doc<"replace existing output files">, gr::StoppedOnly>                                                   overwrite     = false;
        A<std::string, gr::Visible, Doc<"a SigMF datatype spelling, or 'auto' to follow the stream">, gr::StoppedOnly>   datatype      = std::string("auto");
        A<SigMfScaling, Doc<"float scaling, 'unit' to the integer's full scale or 'raw'">, gr::StoppedOnly>              scaling       = SigMfScaling::unit;
        A<float, gr::Visible, gr::Unit<"Hz">, Doc<"sample rate until the first sample_rate tag">>                        sample_rate   = 0.f;
        A<gr::Size_t, gr::Visible, Doc<"channel count until the first num_channels tag">>                                num_channels  = 1U;
        A<std::string, Doc<"trigger_name value that opens a capture segment">>                                           capture_label = std::string("sigmf:capture");
        A<std::string, Doc<"core:recorder, replacing a carried value">>                                                  recorder      = std::string("gnuradio4");
        A<std::string, Doc<"core:description, written when non-empty">>                                                  sigmf_description;
        A<std::string, Doc<"core:author, written when non-empty">>                                                       author;
        A<std::string, Doc<"core:hw, written when non-empty">>                                                           hardware;
        A<std::string, Doc<"core:license, written when non-empty">>                                                      license;
        A<bool, Doc<"write the carried sigmf_*_extra documents back">>                                                   carry_unknown_fields = true;
        A<bool, Doc<"record the sigmf_annotation_* keys as annotations">>                                                emit_annotations     = true;
        A<gr::Size_t, Doc<"largest capture segment count written">>                                                      max_captures         = 1048576U;
        A<gr::Size_t, Doc<"largest annotation count written">>                                                           max_annotations      = 1048576U;
        A<std::uint64_t, gr::Unit<"byte">, Doc<"dataset size that ends the recording (0 = unlimited)">>                  max_bytes            = 0U;
        A<gr::Size_t, Doc<"items between metadata rewrites (0 = off)">>                                                  meta_rewrite_period  = 0U;

        GR_MAKE_REFLECTABLE(Settings, file_name, overwrite, datatype, scaling, sample_rate, num_channels, capture_label, recorder, sigmf_description, author, hardware, license, //
            carry_unknown_fields, emit_annotations, max_captures, max_annotations, max_bytes, meta_rewrite_period);
    } settings;

    struct Status {
        A<std::uint64_t, Doc<"items written">>                                   n_samples_written          = 0U;
        A<std::uint64_t, Doc<"components saturated in an integer format">>       n_samples_clipped          = 0U;
        A<std::uint64_t, Doc<"capture segments written">>                        n_captures_written         = 0U;
        A<std::uint64_t, Doc<"annotations written">>                             n_annotations_written      = 0U;
        A<std::uint64_t, Doc<"capture segments past max_captures">>              n_captures_dropped         = 0U;
        A<std::uint64_t, Doc<"annotations past max_annotations">>                n_annotations_dropped      = 0U;
        A<std::uint64_t, Doc<"sample rate changes">>                             n_sample_rate_changes      = 0U;
        A<std::uint64_t, Doc<"sigmf_datatype tags ignored">>                     n_datatype_changes_ignored = 0U;
        A<std::uint64_t, Doc<"carried exact rates the observed rate replaced">>  n_carried_rate_superseded  = 0U;
        A<std::uint64_t, Doc<"carried keys a derived field displaced">>          n_meta_keys_overridden     = 0U;
        A<std::uint64_t, Doc<"carried keys dropped from the written metadata">>  n_meta_keys_dropped        = 0U;
        A<std::uint64_t, Doc<"carried documents unparsable as a JSON object">>   n_extras_unparsable        = 0U;
        A<std::uint64_t, Doc<"tags moved down to a channel-set boundary">>       n_tags_aligned             = 0U;
        A<std::uint64_t, Doc<"items of a partial last channel set">>             n_items_cut                = 0U;
        A<std::uint64_t, Doc<"segments and annotations in the cut channel set">> n_entries_cut              = 0U;
        A<std::uint64_t, Doc<"annotations cut at the last written sample">>      n_annotations_shortened    = 0U;

        GR_MAKE_REFLECTABLE(Status, n_samples_written, n_samples_clipped, n_captures_written, n_annotations_written, n_captures_dropped, n_annotations_dropped, n_sample_rate_changes, //
            n_datatype_changes_ignored, n_carried_rate_superseded, n_meta_keys_overridden, n_meta_keys_dropped, n_extras_unparsable, n_tags_aligned, n_items_cut, n_entries_cut,       //
            n_annotations_shortened);
    } status;

    GR_MAKE_REFLECTABLE(SigMfSink, in, settings, status);

    std::ofstream                      _data{};
    gr::sigmf::RecordingPaths          _paths{};
    std::vector<std::byte>             _staging{};
    gr::sigmf::EncodeFn<Component>     _encode{nullptr};
    gr::sigmf::Datatype                _fileType{};
    bool                               _datatypeFixed{false};
    std::size_t                        _bytesPerItem{0UZ};
    std::uint64_t                      _itemsWritten{0U};
    std::uint64_t                      _droppedTotal{0U};
    bool                               _anyDropSeen{false};
    bool                               _finished{false};
    std::optional<float>               _observedRate{}; ///< the rate in force
    std::vector<RateChange>            _rateSegments{}; ///< the first rate at sample 0, then each change, in channel sets
    std::optional<gr::Size_t>          _observedChannels{};
    std::optional<double>              _carriedRate{};
    std::uint64_t                      _itemsSinceRewrite{0U};
    bool                               _started{false};
    std::vector<gr::sigmf::Capture>    _captures{};
    std::vector<gr::sigmf::Annotation> _annotations{};
    gr::sigmf::json::Value             _globalExtra{gr::sigmf::json::Value::makeObject()};
    std::string                        _summary{};

    using gr::Block<SigMfSink<T>>::Block;

    std::optional<gr::Refused> checkSettings(const Settings& s) const {
        if (const std::optional<std::string> refused = sigmf_detail::fileNameRefusal(s.file_name.value); refused) {
            return gr::Refused(s.file_name, *refused);
        }
        if (s.datatype.value != "auto") {
            if (const std::expected<Format, gr::Error> format = formatFor(s.datatype.value, s.scaling); !format) {
                return gr::Refused(s.datatype, format.error().message);
            }
        }
        return {};
    }

    void start() {
        resetRunState();
        if (const std::expected<void, gr::Error> opened = openDataset(); !opened) {
            throw gr::exception(opened.error().message, opened.error().sourceLocation);
        }
        _started = true;
    }

    void stop() {
        if (!_started) { // a refused start leaves no file to describe
            return;
        }
        _started = false;
        _data.flush();
        _data.close(); // the dataset is complete before the metadata describing it appears
        const std::expected<void, gr::Error> cut     = dropPartialChannelSet();
        const std::expected<void, gr::Error> written = writeMetadataFile(true); // a failed cut still leaves a description
        if (!cut) {
            this->emitErrorMessage("stop", cut.error());
        } else if (!written) {
            this->emitErrorMessage("stop", written.error());
        }
        reportRun();
        _paths = {};
    }

    [[nodiscard]] gr::work::Status processBulk(gr::InputSpanLike auto& inSpan) {
        if (!_data.is_open()) {
            std::ignore = inSpan.consume(0UZ);
            return gr::work::Status::ERROR;
        }
        if (_finished) {
            std::ignore = inSpan.consume(0UZ);
            return gr::work::Status::DONE;
        }
        if (inSpan.size() == 0UZ) {
            std::ignore = inSpan.consume(0UZ);
            return gr::work::Status::INSUFFICIENT_INPUT_ITEMS;
        }

        if (!_datatypeFixed) {
            if (const std::expected<void, gr::Error> fixed = fixDatatypeFromStream(inSpan); !fixed) {
                this->emitErrorMessage("processBulk", fixed.error());
                std::ignore = inSpan.consume(0UZ);
                return gr::work::Status::ERROR;
            }
        }

        if (!_observedChannels) {
            observeChannels(inSpan);
        }
        std::size_t count = inSpan.size();
        if (settings.max_bytes.value != 0U) {
            std::uint64_t limit = settings.max_bytes.value / static_cast<std::uint64_t>(_bytesPerItem);
            limit -= limit % channelCount(); // the recording ends on a whole channel set
            const std::uint64_t room = limit > _itemsWritten ? limit - _itemsWritten : 0U;
            if (room == 0U) {
                _finished   = true;
                std::ignore = inSpan.consume(0UZ);
                return gr::work::Status::DONE;
            }
            count = static_cast<std::size_t>(std::min<std::uint64_t>(count, room));
        }

        applyTags(inSpan, count);
        ensureFirstCapture();

        const std::size_t wantedBytes = count * _bytesPerItem;
        if (_staging.size() < wantedBytes) {
            _staging.assign(wantedBytes, std::byte{});
        }
        status.n_samples_clipped += _encode(componentsOf(inSpan.data()), _staging.data(), count * kComponentCount);
        _data.write(reinterpret_cast<const char*>(_staging.data()), static_cast<std::streamsize>(wantedBytes));
        if (!_data) {
            this->emitErrorMessage("processBulk", gr::Error(std::format("writing {} bytes failed (disk full or I/O error)", wantedBytes)));
            std::ignore = inSpan.consume(0UZ);
            return gr::work::Status::ERROR;
        }

        _itemsWritten += count;
        status.n_samples_written += count;
        _itemsSinceRewrite += count;
        if (settings.meta_rewrite_period.value != 0U && _itemsSinceRewrite >= static_cast<std::uint64_t>(settings.meta_rewrite_period.value)) {
            _data.flush();
            std::ignore        = writeMetadataFile(false);
            _itemsSinceRewrite = 0U;
        }

        std::ignore = inSpan.consume(count);
        return gr::work::Status::OK;
    }

private:
    /// An encoder for one written datatype.
    struct Format {
        gr::sigmf::Datatype            type{};
        gr::sigmf::EncodeFn<Component> encode{nullptr};
    };

    [[nodiscard]] static gr::Error refusal(std::string_view code, std::string_view detail, std::source_location location = std::source_location::current()) { return sigmf_detail::refusal("SigMfSink", code, detail, location); }

    /// The encoder for `fileType` under `scaling`, or the refusal "<code>: <detail>".
    [[nodiscard]] static std::expected<Format, gr::Error> formatFor(const gr::sigmf::Datatype& fileType, SigMfScaling scaling) {
        if (!gr::sigmf::isWriteLegal(fileType)) {
            return std::unexpected(gr::Error(std::format("datatype_unknown: '{}' is not a datatype this block writes", gr::sigmf::spellDatatype(fileType))));
        }
        if (fileType.domain != gr::sigmf::domainOf<T>()) {
            return std::unexpected(gr::Error(std::format("datatype_domain: the datatype is '{}' but the port carries '{}'", gr::sigmf::spellDatatype(fileType), gr::meta::type_name<T>())));
        }
        auto encoder = gr::sigmf::selectEncoder<Component>(fileType, sigmf_detail::codecScaling(scaling));
        if (!encoder) {
            return std::unexpected(gr::Error(std::format("{}: the datatype is '{}' and the port carries '{}'", encoder.error(), gr::sigmf::spellDatatype(fileType), gr::meta::type_name<T>())));
        }
        return Format{fileType, *encoder};
    }

    [[nodiscard]] static std::expected<Format, gr::Error> formatFor(std::string_view spelling, SigMfScaling scaling) {
        const auto parsed = gr::sigmf::parseDatatype(spelling);
        if (!parsed) {
            return std::unexpected(gr::Error(std::format("datatype_unknown: '{}' is not a datatype this block writes", spelling)));
        }
        return formatFor(*parsed, scaling);
    }

    /// Resolve the recording pair and open the dataset. An explicit datatype is fixed before any file is touched.
    [[nodiscard]] std::expected<void, gr::Error> openDataset() {
        const auto paths = sigmf_detail::localPair(settings.file_name.value);
        if (!paths) {
            return std::unexpected(refusal(paths.error().code, std::format("{}, which this block does not write", paths.error().message)));
        }
        _paths = *paths;

        if (settings.datatype.value != "auto") {
            const std::expected<Format, gr::Error> format = formatFor(settings.datatype.value, settings.scaling);
            if (!format) {
                return std::unexpected(gr::Error(std::format("SigMfSink: {}", format.error().message)));
            }
            fixDatatype(*format);
        }

        const std::filesystem::path& dataPath = _paths.dataset;
        const std::filesystem::path& metaPath = _paths.metadata;
        if (!settings.overwrite) {
            std::error_code fileStatus;
            if (std::filesystem::exists(dataPath, fileStatus)) {
                return std::unexpected(refusal("exists", std::format("'{}' exists and 'overwrite' is false", dataPath.string())));
            }
            if (std::filesystem::exists(metaPath, fileStatus)) {
                return std::unexpected(refusal("exists", std::format("'{}' exists and 'overwrite' is false", metaPath.string())));
            }
        }

        std::error_code fileStatus;
        if (dataPath.has_parent_path() && !dataPath.parent_path().empty()) {
            std::filesystem::create_directories(dataPath.parent_path(), fileStatus);
        }
        _data.open(dataPath, std::ios::binary | std::ios::trunc);
        if (!_data) {
            return std::unexpected(refusal("path_unwritable", std::format("'{}' could not be opened for writing", dataPath.string())));
        }
        return {};
    }

    void resetRunState() {
        status.n_samples_written          = 0U;
        status.n_samples_clipped          = 0U;
        status.n_captures_written         = 0U;
        status.n_annotations_written      = 0U;
        status.n_captures_dropped         = 0U;
        status.n_annotations_dropped      = 0U;
        status.n_sample_rate_changes      = 0U;
        status.n_datatype_changes_ignored = 0U;
        status.n_carried_rate_superseded  = 0U;
        status.n_meta_keys_overridden     = 0U;
        status.n_meta_keys_dropped        = 0U;
        status.n_extras_unparsable        = 0U;
        status.n_tags_aligned             = 0U;
        status.n_items_cut                = 0U;
        status.n_entries_cut              = 0U;
        status.n_annotations_shortened    = 0U;
        _captures.clear();
        _annotations.clear();
        _globalExtra = gr::sigmf::json::Value::makeObject();
        _staging.clear();
        _encode        = nullptr;
        _fileType      = {};
        _datatypeFixed = false;
        _bytesPerItem  = 0UZ;
        _itemsWritten  = 0U;
        _droppedTotal  = 0U;
        _anyDropSeen   = false;
        _finished      = false;
        _observedRate.reset();
        _rateSegments.clear();
        _observedChannels.reset();
        _carriedRate.reset();
        _itemsSinceRewrite = 0U;
        _started           = false;
        _summary.clear();
        _paths = {};
        _data.close();
        _data.clear();
    }

    /// The component pointer for a run of items. For a real `T` it points at the items themselves.
    [[nodiscard]] static const Component* componentsOf(const T* items) noexcept {
        if constexpr (std::same_as<Component, T>) {
            return items;
        } else {
            return reinterpret_cast<const Component*>(items);
        }
    }

    void fixDatatype(const Format& format) {
        _encode        = format.encode;
        _fileType      = format.type;
        _bytesPerItem  = format.type.bytesPerSample();
        _datatypeFixed = true;
    }

    /// With `datatype = "auto"`, the first span's `sigmf_datatype` tag sets the format. That call
    /// fixes the format permanently. A later tag cannot change a file already being written. A
    /// big-endian spelling is written in little-endian order. A spelling this block cannot write, or
    /// one of another domain, is replaced by the stream type's own.
    [[nodiscard]] std::expected<void, gr::Error> fixDatatypeFromStream(gr::InputSpanLike auto& inSpan) {
        std::string spelling(gr::sigmf::canonicalDatatypeFor<T>());
        for (const auto& [relIndex, tagMapRef] : inSpan.tags()) {
            if (relIndex > 0) {
                continue;
            }
            if (const pmt::Value* carried = sigmf_detail::findTag(tagMapRef.get(), sigmf_keys::kDatatype); carried != nullptr) {
                spelling = carried->value_or(std::string(spelling));
                break;
            }
        }
        auto parsed = gr::sigmf::parseDatatype(spelling);
        if (parsed) {
            parsed->bigEndian = false;
        }
        if (!parsed || parsed->domain != gr::sigmf::domainOf<T>() || !gr::sigmf::isWriteLegal(*parsed)) {
            parsed = gr::sigmf::parseDatatype(std::string(gr::sigmf::canonicalDatatypeFor<T>()));
        }
        const std::expected<Format, gr::Error> format = formatFor(*parsed, settings.scaling);
        if (!format) {
            return std::unexpected(format.error());
        }
        fixDatatype(*format);
        return {};
    }

    /// The first `num_channels` tag at the span's first item sets the channel count before the span is sized.
    void observeChannels(gr::InputSpanLike auto& inSpan) {
        for (const auto& [relIndex, tagMapRef] : inSpan.tags()) {
            if (relIndex > 0) {
                continue;
            }
            if (const pmt::Value* channels = sigmf_detail::findTag(tagMapRef.get(), gr::tag::NUM_CHANNELS.key()); channels != nullptr) {
                if (const gr::Size_t* value = channels->get_if<gr::Size_t>(); value != nullptr) {
                    _observedChannels = *value;
                    return;
                }
            }
        }
    }

    /// A stream that ends inside a channel set leaves items no SigMF sample describes. They are cut
    /// from the dataset and counted in `n_items_cut`. The item counters exclude them. A segment, rate
    /// change or annotation that begins in the cut set is removed and counted in `n_entries_cut`.
    [[nodiscard]] std::expected<void, gr::Error> dropPartialChannelSet() {
        const std::uint64_t partial = _itemsWritten % channelCount();
        if (partial == 0U) {
            return {};
        }
        _itemsWritten -= partial;
        status.n_samples_written -= partial;
        status.n_items_cut = partial;

        const std::uint64_t cutSample = _itemsWritten / channelCount();
        const auto          pastCut   = [cutSample](std::uint64_t sampleStart) { return sampleStart != 0U && sampleStart >= cutSample; };
        status.n_entries_cut += std::erase_if(_captures, [&pastCut](const gr::sigmf::Capture& segment) { return pastCut(segment.sampleStart); });
        status.n_entries_cut += std::erase_if(_annotations, [cutSample](const gr::sigmf::Annotation& annotation) { return annotation.sampleStart >= cutSample; });
        const std::size_t changesCut = std::erase_if(_rateSegments, [&pastCut](const RateChange& change) { return pastCut(change.sampleStart); });
        if (changesCut != 0UZ) {
            status.n_sample_rate_changes -= changesCut;
            _observedRate = _rateSegments.back().rate; // the first rate, at sample 0, is never cut
        }

        std::error_code fileStatus;
        std::filesystem::resize_file(_paths.dataset, _itemsWritten * static_cast<std::uint64_t>(_bytesPerItem), fileStatus);
        if (fileStatus) {
            return std::unexpected(refusal("path_unwritable", std::format("'{}' could not be cut to whole channel sets: {}", _paths.dataset.string(), fileStatus.message())));
        }
        return {};
    }

    /// Items per channel set. A count of zero is taken as one.
    [[nodiscard]] std::size_t channelCount() const { return std::max<std::size_t>(_observedChannels.value_or(settings.num_channels.value), 1UZ); }

    void applyTags(gr::InputSpanLike auto& inSpan, std::size_t count) {
        for (const auto& [relIndex, tagMapRef] : inSpan.tags()) {
            const std::size_t offsetInSpan = relIndex < 0 ? 0UZ : static_cast<std::size_t>(relIndex);
            if (offsetInSpan >= count && offsetInSpan != 0UZ) {
                continue; // a tag past this call's items is presented again with the items it describes
            }
            applyTag(tagMapRef.get(), _itemsWritten + offsetInSpan);
        }
    }

    /// Apply one tag at a stream item. The recording's indices count channel sets. The tag's segment
    /// and annotation begin at the channel set holding its item.
    void applyTag(const property_map& map, std::uint64_t itemIndex) {
        bool opensSegment = false;

        if (const pmt::Value* channels = sigmf_detail::findTag(map, gr::tag::NUM_CHANNELS.key()); channels != nullptr) {
            if (const gr::Size_t* value = channels->get_if<gr::Size_t>(); value != nullptr) {
                if (!_observedChannels) {
                    _observedChannels = *value;
                } else if (*value != *_observedChannels) {
                    ++status.n_meta_keys_overridden;
                }
            }
        }
        const std::uint64_t channels    = channelCount();
        const std::uint64_t sampleIndex = itemIndex / channels;

        if (const pmt::Value* rate = sigmf_detail::findTag(map, gr::tag::SAMPLE_RATE.key()); rate != nullptr) {
            if (const float* value = rate->get_if<float>(); value != nullptr) {
                if (!_observedRate) { // the first rate supersedes the fallback from sample 0
                    _observedRate = *value;
                    _rateSegments.push_back({0U, *value});
                } else if (*value != *_observedRate) {
                    ++status.n_sample_rate_changes;
                    _observedRate = *value;
                    _rateSegments.push_back({sampleIndex, *value});
                    opensSegment = true;
                }
            }
        }
        if (const pmt::Value* carried = sigmf_detail::findTag(map, sigmf_keys::kDatatype); carried != nullptr && _datatypeFixed) {
            // a tag arriving after the format was fixed cannot change a file already being written
            if (carried->value_or(std::string("")) != gr::sigmf::spellDatatype(_fileType)) {
                ++status.n_datatype_changes_ignored;
            }
        }
        if (const pmt::Value* carried = sigmf_detail::findTag(map, sigmf_keys::kGlobalExtra); carried != nullptr) {
            mergeExtras(carried->value_or(std::string("")), _globalExtra);
        }

        std::optional<double>        frequency;
        std::optional<std::uint64_t> triggerTime;
        std::optional<std::uint64_t> dropped;
        if (const pmt::Value* value = sigmf_detail::findTag(map, gr::tag::FREQUENCY.key()); value != nullptr) {
            if (const double* carried = value->get_if<double>(); carried != nullptr) {
                frequency    = *carried;
                opensSegment = true;
            }
        }
        if (const pmt::Value* value = sigmf_detail::findTag(map, gr::tag::TRIGGER_NAME.key()); value != nullptr) {
            if (value->value_or(std::string("")) == settings.capture_label.value) {
                opensSegment = true;
            }
        }
        if (const pmt::Value* value = sigmf_detail::findTag(map, gr::tag::TRIGGER_TIME.key()); value != nullptr) {
            if (const std::uint64_t* carried = value->get_if<std::uint64_t>(); carried != nullptr) {
                triggerTime = *carried;
            }
        }
        if (const pmt::Value* value = sigmf_detail::findTag(map, gr::tag::N_DROPPED_SAMPLES.key()); value != nullptr) {
            if (const gr::Size_t* carried = value->get_if<gr::Size_t>(); carried != nullptr && *carried > 0U) {
                dropped      = static_cast<std::uint64_t>(*carried);
                opensSegment = true;
            }
        }

        if (opensSegment) {
            gr::sigmf::Capture* segment = openSegment(sampleIndex);
            if (segment != nullptr) {
                if (dropped) {
                    _droppedTotal += *dropped;
                    _anyDropSeen         = true;
                    segment->globalIndex = sampleIndex + _droppedTotal;
                }
                if (frequency) {
                    segment->frequency = *frequency;
                }
                if (triggerTime) {
                    segment->datetime = gr::sigmf::formatDatetimeNs(*triggerTime);
                }
                if (const pmt::Value* carried = sigmf_detail::findTag(map, sigmf_keys::kCaptureExtra); carried != nullptr) {
                    mergeExtras(carried->value_or(std::string("")), segment->extra);
                }
            }
        }

        const bool annotates = settings.emit_annotations && appendAnnotation(map, sampleIndex, channels);
        if ((opensSegment || annotates) && itemIndex % channels != 0U) {
            ++status.n_tags_aligned;
        }
    }

    /// Two tags at one index that both open a segment open one segment with both facts. A segment is
    /// identified by its index, and two segments at one index cannot be ordered. A new segment's
    /// `core:global_index` counts every sample dropped before it.
    [[nodiscard]] gr::sigmf::Capture* openSegment(std::uint64_t sampleIndex) {
        if (!_captures.empty() && _captures.back().sampleStart == sampleIndex) {
            return &_captures.back();
        }
        if (_captures.size() >= static_cast<std::size_t>(settings.max_captures.value)) {
            ++status.n_captures_dropped;
            return nullptr;
        }
        gr::sigmf::Capture segment{};
        segment.sampleStart = sampleIndex;
        segment.globalIndex = sampleIndex + _droppedTotal;
        _captures.push_back(std::move(segment));
        return &_captures.back();
    }

    /// The sink states a segment at the dataset's first sample in every recording. Without a tag for
    /// that segment, its `core:datetime` is the host clock at the first call.
    void ensureFirstCapture() {
        if (!_captures.empty() && _captures.front().sampleStart == 0U) {
            return;
        }
        gr::sigmf::Capture segment{};
        segment.sampleStart = 0U;
        segment.datetime    = gr::sigmf::formatDatetimeNs(sigmf_detail::hostTimeNs());
        _captures.insert(_captures.begin(), std::move(segment));
    }

    /// Record the tag's annotation keys, if any, as an annotation. Returns true when the tag carries one.
    [[nodiscard]] bool appendAnnotation(const property_map& map, std::uint64_t sampleIndex, std::uint64_t channels) {
        gr::sigmf::Annotation annotation{};
        bool                  present    = false;
        const auto            readString = [&map, &present](std::string_view key, std::optional<std::string>& slot) {
            if (const pmt::Value* value = sigmf_detail::findTag(map, key); value != nullptr) {
                slot    = value->value_or(std::string(""));
                present = true;
            }
        };
        const auto readDouble = [&map, &present](std::string_view key, std::optional<double>& slot) {
            if (const pmt::Value* value = sigmf_detail::findTag(map, key); value != nullptr) {
                if (const double* carried = value->get_if<double>(); carried != nullptr) {
                    slot    = *carried;
                    present = true;
                }
            }
        };
        readString(sigmf_keys::kAnnotationLabel, annotation.label);
        readString(sigmf_keys::kAnnotationComment, annotation.comment);
        readString(sigmf_keys::kAnnotationGenerator, annotation.generator);
        readString(sigmf_keys::kAnnotationUuid, annotation.uuid);
        readDouble(sigmf_keys::kAnnotationFreqLower, annotation.freqLower);
        readDouble(sigmf_keys::kAnnotationFreqUpper, annotation.freqUpper);
        if (const pmt::Value* value = sigmf_detail::findTag(map, sigmf_keys::kAnnotationLength); value != nullptr) {
            if (const gr::Size_t* carried = value->get_if<gr::Size_t>(); carried != nullptr) {
                annotation.sampleCount = (static_cast<std::uint64_t>(*carried) + channels - 1U) / channels;
                present                = true;
            }
        }
        if (const pmt::Value* value = sigmf_detail::findTag(map, sigmf_keys::kAnnotationExtra); value != nullptr) {
            mergeExtras(value->value_or(std::string("")), annotation.extra);
            present = true;
        }
        if (!present) {
            return false;
        }
        if (_annotations.size() >= static_cast<std::size_t>(settings.max_annotations.value)) {
            ++status.n_annotations_dropped;
            return true;
        }
        annotation.sampleStart = sampleIndex;
        _annotations.push_back(std::move(annotation));
        return true;
    }

    void mergeExtras(std::string_view text, gr::sigmf::json::Value& destination) {
        if (!settings.carry_unknown_fields) {
            return;
        }
        if (text.empty()) {
            return;
        }
        const auto document = sigmf_detail::parseExtras(text);
        if (!document) {
            ++status.n_extras_unparsable;
            return;
        }
        sigmf_detail::mergeInto(destination, *document);
    }

    /// Compose the metadata document from the accumulated state, on section 8.5's precedence.
    [[nodiscard]] gr::sigmf::Metadata composeMetadata(bool countReconciliation) {
        gr::sigmf::Metadata metadata{};
        metadata.global.datatype = _datatypeFixed ? gr::sigmf::spellDatatype(_fileType) : std::string(gr::sigmf::canonicalDatatypeFor<T>());
        metadata.global.version  = std::string(gr::sigmf::kWrittenVersion);
        metadata.global.recorder = settings.recorder.value;

        const gr::Size_t channels = _observedChannels.value_or(settings.num_channels.value);
        if (channels != 1U) {
            metadata.global.numChannels = static_cast<std::uint64_t>(channels);
        }

        if (const gr::sigmf::json::Value* carried = _globalExtra.find("core:sample_rate"); carried != nullptr && carried->isNumber()) {
            _carriedRate = carried->number().real;
        }
        const float rate = _observedRate.value_or(settings.sample_rate.value);
        if (rate != 0.f) {
            if (_carriedRate && static_cast<float>(*_carriedRate) == rate) {
                metadata.global.sampleRate = *_carriedRate; // the exact original, reproduced
            } else {
                metadata.global.sampleRate = static_cast<double>(rate);
                if (_carriedRate && countReconciliation) {
                    ++status.n_carried_rate_superseded;
                }
            }
        }

        applyCarriedGlobal(metadata, countReconciliation);

        if (!settings.sigmf_description.value.empty()) {
            metadata.global.description = settings.sigmf_description.value;
        }
        if (!settings.author.value.empty()) {
            metadata.global.author = settings.author.value;
        }
        if (!settings.hardware.value.empty()) {
            metadata.global.hardware = settings.hardware.value;
        }
        if (!settings.license.value.empty()) {
            metadata.global.license = settings.license.value;
        }

        metadata.captures = _captures;
        if (!_anyDropSeen) { // without a drop the recording asserts no acquisition continuity
            for (gr::sigmf::Capture& segment : metadata.captures) {
                segment.globalIndex.reset();
            }
        } else {
            for (gr::sigmf::Capture& segment : metadata.captures) {
                if (!segment.globalIndex) {
                    segment.globalIndex = segment.sampleStart;
                }
            }
        }
        for (gr::sigmf::Capture& segment : metadata.captures) {
            liftCarried(segment.extra, gr::sigmf::kCaptureKnownKeys, segment, countReconciliation);
        }
        if (status.n_sample_rate_changes == 0U) {
            // A recording without a rate change carries no field of this block's namespace. Its declaration is withdrawn.
            std::ignore = gr::sigmf::withdrawExtension(metadata.global.extra, kExtensionName);
        } else {
            if (const gr::sigmf::json::Value* carried = metadata.global.extra.find("core:extensions"); carried != nullptr && !carried->isArray()) {
                metadata.global.extra.set("core:extensions", gr::sigmf::json::Value::makeArray()); // a carried core:extensions that is not an array is replaced by an empty one
            }
            std::ignore = gr::sigmf::declareExtension(metadata.global.extra, kExtensionName, kExtensionVersion, true);
            metadata.global.extra.set(kRateChangesField, gr::sigmf::json::Value::fromUnsigned(status.n_sample_rate_changes));
            for (const RateChange& change : _rateSegments) {
                const auto segment = std::ranges::lower_bound(metadata.captures, change.sampleStart, {}, &gr::sigmf::Capture::sampleStart);
                if (segment != metadata.captures.end() && segment->sampleStart == change.sampleStart) { // absent when dropped at max_captures
                    segment->extra.set(kSegmentRateField, gr::sigmf::json::Value::fromDouble(static_cast<double>(change.rate)));
                }
            }
        }
        metadata.annotations        = _annotations;
        const std::uint64_t written = _itemsWritten / channelCount();
        for (gr::sigmf::Annotation& annotation : metadata.annotations) {
            dropKnown(annotation.extra, gr::sigmf::kAnnotationKnownKeys, countReconciliation);
            if (annotation.sampleCount && annotation.sampleStart < written && *annotation.sampleCount > written - annotation.sampleStart) {
                annotation.sampleCount = written - annotation.sampleStart; // a span ends at the last written sample
                if (countReconciliation) {
                    ++status.n_annotations_shortened;
                }
            }
        }
        return metadata;
    }

    /// Distribute the carried global document. A derived field wins. A field this block never writes
    /// is dropped. A non-empty operator setting wins. Everything else is written back.
    void applyCarriedGlobal(gr::sigmf::Metadata& metadata, bool countReconciliation) {
        static constexpr std::array<std::string_view, 6> kDerived{"core:datatype", "core:version", "core:num_channels", "core:offset", "core:recorder", kRateChangesField};
        static constexpr std::array<std::string_view, 4> kNeverWritten{"core:sha512", "core:dataset", "core:trailing_bytes", "core:metadata_only"};

        gr::sigmf::json::Value remaining = gr::sigmf::json::Value::makeObject();
        for (std::size_t i = 0UZ; i < _globalExtra.size(); ++i) {
            const std::string&            key   = _globalExtra.keyAt(i);
            const gr::sigmf::json::Value& value = _globalExtra.valueAt(i);
            if (std::ranges::find(kDerived, key) != kDerived.end()) {
                if (countReconciliation) {
                    ++status.n_meta_keys_overridden;
                }
                continue;
            }
            if (std::ranges::find(kNeverWritten, key) != kNeverWritten.end()) {
                if (countReconciliation) {
                    ++status.n_meta_keys_dropped;
                }
                continue;
            }
            if (key == "core:sample_rate") {
                continue; // reconciled against the observed rate before this point
            }
            if (key == "core:description" && value.isString()) {
                metadata.global.description = value.str();
                continue;
            }
            if (key == "core:author" && value.isString()) {
                metadata.global.author = value.str();
                continue;
            }
            if (key == "core:hw" && value.isString()) {
                metadata.global.hardware = value.str();
                continue;
            }
            if (key == "core:license" && value.isString()) {
                metadata.global.license = value.str();
                continue;
            }
            remaining.append(key, value);
        }
        metadata.global.extra = std::move(remaining);
    }

    /// Lift a carried capture field into its typed slot when the stream supplied none. A carried key
    /// this block derives loses to the derived value and is counted.
    void liftCarried(gr::sigmf::json::Value& extra, std::span<const std::string_view> known, gr::sigmf::Capture& segment, bool countReconciliation) {
        gr::sigmf::json::Value remaining = gr::sigmf::json::Value::makeObject();
        for (std::size_t i = 0UZ; i < extra.size(); ++i) {
            const std::string&            key   = extra.keyAt(i);
            const gr::sigmf::json::Value& value = extra.valueAt(i);
            if (key == kSegmentRateField) {
                if (countReconciliation) {
                    ++status.n_meta_keys_overridden;
                }
                continue;
            }
            if (std::ranges::find(known, key) == known.end()) {
                remaining.append(key, value);
                continue;
            }
            if (key == "core:frequency" && !segment.frequency && value.isNumber()) {
                segment.frequency = value.number().real;
                continue;
            }
            if (key == "core:datetime" && !segment.datetime && value.isString()) {
                segment.datetime = value.str();
                continue;
            }
            if (countReconciliation) {
                ++status.n_meta_keys_overridden;
            }
        }
        extra = std::move(remaining);
    }

    void dropKnown(gr::sigmf::json::Value& extra, std::span<const std::string_view> known, bool countReconciliation) {
        gr::sigmf::json::Value remaining = gr::sigmf::json::Value::makeObject();
        for (std::size_t i = 0UZ; i < extra.size(); ++i) {
            if (std::ranges::find(known, extra.keyAt(i)) == known.end()) {
                remaining.append(extra.keyAt(i), extra.valueAt(i));
                continue;
            }
            if (countReconciliation) {
                ++status.n_meta_keys_overridden;
            }
        }
        extra = std::move(remaining);
    }

    /// Write the metadata file. A periodic rewrite that fails is dropped, and the final write reports its failure.
    [[nodiscard]] std::expected<void, gr::Error> writeMetadataFile(bool isFinal) {
        if (_paths.metadata.empty()) {
            return {};
        }
        if (isFinal) {
            ensureFirstCapture();
        } else if (_captures.empty()) {
            return {};
        }
        const gr::sigmf::Metadata metadata = composeMetadata(isFinal);
        auto                      text     = gr::sigmf::write(metadata);
        if (!text) {
            if (isFinal) {
                return std::unexpected(refusal(text.error().code, text.error().message));
            }
            return {};
        }
        if (const auto replaced = replaceFile(_paths.metadata, *text); !replaced) {
            if (isFinal) {
                return std::unexpected(refusal("path_unwritable", replaced.error().message));
            }
            return {};
        }
        if (isFinal) {
            status.n_captures_written    = metadata.captures.size();
            status.n_annotations_written = metadata.annotations.size();
        }
        return {};
    }

    void reportRun() {
        std::string line = std::format("SigMfSink '{}': {} items written, {} capture segments, {} annotations", this->name, status.n_samples_written.value, status.n_captures_written.value, status.n_annotations_written.value);
        const auto  note = [&line](std::string_view text) { line.append(text); };
        if (status.n_samples_clipped.value != 0U) {
            note(std::format(", {} components saturated", status.n_samples_clipped.value));
        }
        if (status.n_captures_dropped.value != 0U) {
            note(std::format(", {} capture segments dropped at the bound", status.n_captures_dropped.value));
        }
        if (status.n_annotations_dropped.value != 0U) {
            note(std::format(", {} annotations dropped at the bound", status.n_annotations_dropped.value));
        }
        if (status.n_sample_rate_changes.value != 0U) {
            note(std::format(", {} sample-rate changes (first {}, last {})", status.n_sample_rate_changes.value, static_cast<double>(_rateSegments.front().rate), static_cast<double>(_observedRate.value_or(0.f))));
        }
        if (status.n_datatype_changes_ignored.value != 0U) {
            note(std::format(", {} sigmf_datatype tags ignored", status.n_datatype_changes_ignored.value));
        }
        if (status.n_carried_rate_superseded.value != 0U) {
            note(", the carried exact sample rate lost to the observed one");
        }
        if (status.n_meta_keys_overridden.value != 0U) {
            note(std::format(", {} carried keys a derived field displaced", status.n_meta_keys_overridden.value));
        }
        if (status.n_meta_keys_dropped.value != 0U) {
            note(std::format(", {} carried keys this sink never writes", status.n_meta_keys_dropped.value));
        }
        if (status.n_extras_unparsable.value != 0U) {
            note(std::format(", {} carried documents were not a JSON object", status.n_extras_unparsable.value));
        }
        if (status.n_tags_aligned.value != 0U) {
            note(std::format(", {} tags moved down to a channel-set boundary", status.n_tags_aligned.value));
        }
        if (status.n_items_cut.value != 0U) {
            note(std::format(", {} items of a partial channel set cut, with {} segments and annotations in it", status.n_items_cut.value, status.n_entries_cut.value));
        }
        if (status.n_annotations_shortened.value != 0U) {
            note(std::format(", {} annotations shortened to end at the last written sample", status.n_annotations_shortened.value));
        }
        _summary = std::move(line);
        std::println("{}", _summary);
    }
};

static_assert(gr::BlockLike<SigMfSink<std::complex<float>>>);

} // namespace gr::blocks::fileio

#endif // GNURADIO_FILEIO_SIGMF_IO_HPP
