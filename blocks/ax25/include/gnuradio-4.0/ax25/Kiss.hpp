#ifndef GNURADIO_AX25_KISS_HPP
#define GNURADIO_AX25_KISS_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <limits>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <utility>

#include <gnuradio-4.0/Block.hpp>
#include <gnuradio-4.0/BlockRegistry.hpp>
#include <gnuradio-4.0/DataSet.hpp>
#include <gnuradio-4.0/Port.hpp>
#include <gnuradio-4.0/annotated.hpp>

/**
 * KISS puts one command byte in front of each frame passed between a host and a terminal node controller.
 *
 * A KISS frame is that byte followed by the payload, and SLIP framing delimits it on the wire. `DelimiterFramer` and
 * `DelimiterExtractor` apply `gr::digital::slip()` in both directions, and these two blocks handle the command byte.
 * Its high nibble is the controller's port, 0 to 15. Its low nibble is the command. Zero means data, and the values
 * above zero set the controller's radio timing and other parameters. `KissEncode` sends data frames only, and
 * `KissDecode` counts and drops parameter frames.
 *
 * A KISS extension defines command 9 as a timestamp record of eight bytes of big-endian unsigned milliseconds since the
 * Unix epoch. It precedes the data frame it stamps. `emit_timestamp` and `read_timestamp` enable it in each block.
 */
namespace gr::blocks::ax25 {

GR_REGISTER_BLOCK(gr::blocks::ax25::KissDecode)

/*!
@brief Strips the KISS command byte from each de-SLIPped frame and publishes the payload with its port in metadata.

The block takes `DataSet<std::uint8_t>` records, one KISS frame each, and publishes one record per data frame. A command
nibble of zero marks a data frame. The block strips the command byte and publishes the rest. The `kiss_port` metadata
key carries the high nibble, written over the record's own metadata. Any other command marks a parameter frame, which
the block drops and counts in `n_control_frames`. An empty record has no command byte and is counted in `n_refused_empty`.

With `read_timestamp` set, a command nibble of 9 is a timestamp. A nine-byte frame becomes the pending stamp and counts
in `n_timestamps_read`. The next data frame's record carries it as `timestamp = milliseconds * 1'000'000`.
`n_timestamps_unused` counts a pending stamp that a second stamp replaces, one that a change to `read_timestamp` discards,
and one still held. A change to any other setting keeps the pending stamp.

A command-9 frame that is not nine bytes long, or whose milliseconds exceed `2^63 / 10^6`, is dropped and counted in
`n_timestamps_malformed`. That bound is the range of `DataSet::timestamp` in nanoseconds. With `read_timestamp` false, a
command-9 frame is a parameter frame.
*/
struct KissDecode : Block<KissDecode> {
    using Description = Doc<"Strips the KISS command byte from a de-SLIPped record and publishes the payload with 'kiss_port'. It counts the parameter frames it skips. With read_timestamp set, a command-9 frame stamps the next data record">;

    PortIn<DataSet<std::uint8_t>, Async>  in;
    PortOut<DataSet<std::uint8_t>, Async> out;

    struct Settings {
        Annotated<bool, Doc<"read a command-9 frame as the next data frame's timestamp">, Visible> read_timestamp = false;

        GR_MAKE_REFLECTABLE(Settings, read_timestamp);
    } settings;

    struct Status {
        Annotated<std::uint64_t, Doc<"data frames published on out">>                  n_records              = 0U;
        Annotated<std::uint64_t, Doc<"payload bytes those frames carry">>              n_payload_bytes        = 0U;
        Annotated<std::uint64_t, Doc<"empty records">>                                 n_refused_empty        = 0U;
        Annotated<std::uint64_t, Doc<"parameter frames dropped">>                      n_control_frames       = 0U;
        Annotated<std::uint64_t, Doc<"command-9 frames read into the pending stamp">>  n_timestamps_read      = 0U;
        Annotated<std::uint64_t, Doc<"stamps superseded, discarded or still held">>    n_timestamps_unused    = 0U;
        Annotated<std::uint64_t, Doc<"command-9 frames of the wrong length or range">> n_timestamps_malformed = 0U;

        GR_MAKE_REFLECTABLE(Status, n_records, n_payload_bytes, n_refused_empty, n_control_frames, n_timestamps_read, n_timestamps_unused, n_timestamps_malformed);
    } status;

    GR_MAKE_REFLECTABLE(KissDecode, in, out, settings, status);

    static constexpr unsigned      kTimestampNibble = 9U;
    static constexpr std::size_t   kTimestampBytes  = 9UZ; // the command byte plus eight bytes of milliseconds
    static constexpr std::uint64_t kMaxMilliseconds = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max() / 1'000'000LL);

    std::optional<std::int64_t> _pendingTimestamp{}; ///< nanoseconds, ready for the next data frame's DataSet::timestamp
    bool                        _stamping = false;   ///< the read_timestamp in force
    /// @brief The unused stamps already retired. `n_timestamps_unused` adds the one still held.
    std::uint64_t _timestampsUnusedBanked = 0ULL;

    /// @brief Discards a pending stamp when `read_timestamp` changes and counts it as a superseded one.
    void applySettings(const Settings& s) {
        if (s.read_timestamp.value == _stamping) {
            return;
        }
        _stamping = s.read_timestamp.value;
        if (_pendingTimestamp.has_value()) {
            ++_timestampsUnusedBanked;
            _pendingTimestamp.reset();
        }
        countUnusedTimestamps();
    }

    /// @brief Reports the counters and changes no state.
    void stop() {
        // Each processBulk call leaves the counters complete, and the pending stamp stays with the worker.
        std::string report;
        const auto  append = [&report](std::string_view label, std::uint64_t count) {
            if (count > 0ULL) {
                std::format_to(std::back_inserter(report), "{}{}: {}", report.empty() ? "" : ", ", label, count);
            }
        };
        append("records", status.n_records.value);
        append("payload bytes", status.n_payload_bytes.value);
        append("empty records refused", status.n_refused_empty.value);
        append("control frames", status.n_control_frames.value);
        append("timestamps read", status.n_timestamps_read.value);
        append("timestamps unused", status.n_timestamps_unused.value);
        append("timestamps malformed", status.n_timestamps_malformed.value);
        if (!report.empty()) {
            std::println(stderr, "gr::blocks::ax25::KissDecode '{}': {}", this->name, report);
        }
    }

    [[nodiscard]] work::Status processBulk(InputSpanLike auto& inSpan, OutputSpanLike auto& outSpan) {
        std::size_t consumed = 0UZ;
        std::size_t made     = 0UZ;
        for (; consumed < inSpan.size() && made < outSpan.size(); ++consumed) {
            const DataSet<std::uint8_t>& record = inSpan[consumed];
            if (record.signal_values.empty()) {
                ++status.n_refused_empty.value;
                continue;
            }
            const unsigned command = record.signal_values[0UZ];
            const unsigned nibble  = command & 0x0FU;
            if (nibble != 0U) {
                if (settings.read_timestamp.value && nibble == kTimestampNibble) {
                    readTimestampFrame(record);
                } else {
                    ++status.n_control_frames.value;
                }
                continue;
            }

            DataSet<std::uint8_t> payload;
            payload.signal_values.assign(record.signal_values.begin() + 1, record.signal_values.end());
            payload.extents.push_back(static_cast<std::int32_t>(payload.signal_values.size()));
            payload.signal_names.emplace_back(record.signal_names.empty() ? std::string("kiss") : record.signal_names[0UZ]);
            payload.timing_events.resize(1UZ);
            payload.meta_information.resize(1UZ);
            property_map& map = payload.meta_information[0UZ];
            if (!record.meta_information.empty()) {
                map = record.meta_information[0UZ]; // the record's metadata passes through, the port key written over it
            }
            map.insert_or_assign(property_map::key_type("kiss_port"), pmt::Value(gr::Size_t{command >> 4U}));
            if (settings.read_timestamp.value && _pendingTimestamp.has_value()) {
                payload.timestamp = *_pendingTimestamp;
                _pendingTimestamp.reset();
            }

            ++status.n_records.value;
            status.n_payload_bytes.value += payload.signal_values.size();
            outSpan[made] = std::move(payload);
            ++made;
        }

        countUnusedTimestamps(); // a stamp still held has no data frame yet, and only the worker thread reads it
        std::ignore = inSpan.consume(consumed);
        outSpan.publish(made);
        if (made == 0UZ && consumed == 0UZ) {
            return outSpan.size() == 0UZ ? work::Status::INSUFFICIENT_OUTPUT_ITEMS : work::Status::INSUFFICIENT_INPUT_ITEMS;
        }
        return work::Status::OK;
    }

private:
    /// @brief Sets `n_timestamps_unused` to the retired stamps plus the stamp still waiting for a data frame.
    void countUnusedTimestamps() noexcept { status.n_timestamps_unused.value = _timestampsUnusedBanked + (_pendingTimestamp.has_value() ? 1ULL : 0ULL); }

    /// @brief Reads a command-9 frame into the pending stamp or counts it malformed. Does not throw.
    void readTimestampFrame(const DataSet<std::uint8_t>& record) {
        if (record.signal_values.size() != kTimestampBytes) {
            ++status.n_timestamps_malformed.value;
            return;
        }
        std::uint64_t milliseconds = 0ULL;
        for (std::size_t i = 1UZ; i < kTimestampBytes; ++i) {
            milliseconds = (milliseconds << 8U) | static_cast<std::uint64_t>(record.signal_values[i]);
        }
        if (milliseconds > kMaxMilliseconds) { // beyond signed nanoseconds, and the multiplication below would wrap
            ++status.n_timestamps_malformed.value;
            return;
        }
        if (_pendingTimestamp.has_value()) { // superseded before any data frame consumed it
            ++_timestampsUnusedBanked;
        }
        _pendingTimestamp = static_cast<std::int64_t>(milliseconds) * 1'000'000LL;
        ++status.n_timestamps_read.value;
    }
};

GR_REGISTER_BLOCK(gr::blocks::ax25::KissEncode)

/*!
@brief Puts a KISS data command byte in front of each record.

The block takes `DataSet<std::uint8_t>` records and publishes each as a KISS data frame for `DelimiterFramer` to
SLIP-frame. The command byte's high nibble is the `kiss_port` setting, or the record's own `kiss_port` metadata key
where it has one. Its low nibble is zero, the data command. The block drops a record whose key names a port outside 0
to 15 and counts it in `n_refused_override`. Metadata passes through, and the block adds no keys.

With `emit_timestamp` set, a record with a nonzero `DataSet::timestamp` gets a command-9 frame ahead of it. That frame
holds the command byte and eight bytes of `timestamp / 1'000'000`, big-endian unsigned, truncated toward zero to whole
milliseconds. A zero `timestamp` means the field is unset. Such a record gets no stamp frame and is counted in
`n_timestamps_unavailable`.
*/
struct KissEncode : Block<KissEncode> {
    using Description = Doc<"Prepends the KISS data command byte, its high nibble the 'kiss_port' setting or the record's own override. With emit_timestamp set, a command-9 frame precedes each record whose DataSet::timestamp is non-zero">;

    PortIn<DataSet<std::uint8_t>, Async>  in;
    PortOut<DataSet<std::uint8_t>, Async> out;

    struct Settings {
        Annotated<gr::Size_t, Doc<"terminal node controller port">, Visible, Limits<Max<15U>>>              kiss_port      = 0U;
        Annotated<bool, Doc<"precede each record with a non-zero timestamp by a command-9 frame">, Visible> emit_timestamp = false;

        GR_MAKE_REFLECTABLE(Settings, kiss_port, emit_timestamp);
    } settings;

    struct Status {
        Annotated<std::uint64_t, Doc<"frames published on out">>                         n_records                = 0U;
        Annotated<std::uint64_t, Doc<"records with an out-of-range kiss_port key">>      n_refused_override       = 0U;
        Annotated<std::uint64_t, Doc<"records with emit_timestamp set and timestamp 0">> n_timestamps_unavailable = 0U;

        GR_MAKE_REFLECTABLE(Status, n_records, n_refused_override, n_timestamps_unavailable);
    } status;

    GR_MAKE_REFLECTABLE(KissEncode, in, out, settings, status);

    static constexpr gr::Size_t  kMaxPort        = 15U;
    static constexpr std::size_t kTimestampBytes = 9UZ; // the command byte plus eight bytes of milliseconds

    void stop() {
        std::string report;
        const auto  append = [&report](std::string_view label, std::uint64_t count) {
            if (count > 0ULL) {
                std::format_to(std::back_inserter(report), "{}{}: {}", report.empty() ? "" : ", ", label, count);
            }
        };
        append("records", status.n_records.value);
        append("overrides refused", status.n_refused_override.value);
        append("timestamps unavailable", status.n_timestamps_unavailable.value);
        if (!report.empty()) {
            std::println(stderr, "gr::blocks::ax25::KissEncode '{}': {}", this->name, report);
        }
    }

    [[nodiscard]] work::Status processBulk(InputSpanLike auto& inSpan, OutputSpanLike auto& outSpan) {
        std::size_t consumed = 0UZ;
        std::size_t made     = 0UZ;
        bool        roomHold = false; ///< a record was left in the buffer for want of output slots, not for want of input
        for (; consumed < inSpan.size(); ++consumed) {
            const DataSet<std::uint8_t>& record = inSpan[consumed];

            // A stamped record needs two output slots, and a stamp is published only with its frame.
            const bool        stamping = settings.emit_timestamp.value && record.timestamp != 0;
            const std::size_t needed   = stamping ? 2UZ : 1UZ;
            if (made + needed > outSpan.size()) {
                roomHold = true;
                break;
            }

            const property_map* meta = record.meta_information.empty() ? nullptr : &record.meta_information[0UZ];
            gr::Size_t          port = settings.kiss_port.value;
            if (const std::optional<gr::Size_t> named = number(meta, "kiss_port"); named.has_value()) {
                if (*named > kMaxPort) {
                    std::println(stderr, "gr::blocks::ax25::KissEncode '{}': dropping a record whose kiss_port override is {}, which is no port", this->name, *named);
                    ++status.n_refused_override.value;
                    continue;
                }
                port = *named;
            }

            if (settings.emit_timestamp.value && record.timestamp == 0) {
                ++status.n_timestamps_unavailable.value;
            }
            if (stamping) {
                outSpan[made] = timestampFrame(record.timestamp);
                ++made;
            }

            // The frame is sized once and written in place. GCC 14 falsely reports -Wfree-nonheap-object for push_back()
            // after reserve() here.
            DataSet<std::uint8_t> framed;
            framed.signal_values.resize(record.signal_values.size() + 1UZ);
            framed.signal_values[0UZ] = static_cast<std::uint8_t>(port << 4U);
            std::ranges::copy(record.signal_values, std::next(framed.signal_values.begin()));
            framed.extents.push_back(static_cast<std::int32_t>(framed.signal_values.size()));
            framed.signal_names.emplace_back(record.signal_names.empty() ? std::string("kiss") : record.signal_names[0UZ]);
            framed.timing_events.resize(1UZ);
            framed.meta_information.resize(1UZ);
            if (meta != nullptr) {
                framed.meta_information[0UZ] = *meta; // the record's metadata passes through, and the block adds no keys
            }

            ++status.n_records.value;
            outSpan[made] = std::move(framed);
            ++made;
        }

        std::ignore = inSpan.consume(consumed);
        outSpan.publish(made);
        if (made == 0UZ && consumed == 0UZ) {
            // A record held for lack of slots is short of output, whatever the input port holds. One free slot is not
            // room for a stamped record. Reporting a shortage of input would name the wrong port.
            return (roomHold || outSpan.size() == 0UZ) ? work::Status::INSUFFICIENT_OUTPUT_ITEMS : work::Status::INSUFFICIENT_INPUT_ITEMS;
        }
        return work::Status::OK;
    }

private:
    /// @brief The port a record names. A key holding something that is not a number reads back out of range.
    [[nodiscard]] static std::optional<gr::Size_t> number(const property_map* map, const char* key) {
        if (map == nullptr) {
            return std::nullopt;
        }
        const auto entry = map->find(property_map::key_type(key));
        return entry == map->end() ? std::nullopt : std::optional<gr::Size_t>(entry->second.value_or(gr::Size_t{0x100U}));
    }

    /// @brief The command-9 frame for @p timestampNs, the command byte followed by its milliseconds, big-endian.
    [[nodiscard]] static DataSet<std::uint8_t> timestampFrame(std::int64_t timestampNs) {
        const std::uint64_t milliseconds = static_cast<std::uint64_t>(timestampNs / 1'000'000LL); // truncating toward zero

        DataSet<std::uint8_t> stamp;
        stamp.signal_values.reserve(kTimestampBytes);
        stamp.signal_values.push_back(0x09U);
        for (int shift = 56; shift >= 0; shift -= 8) {
            stamp.signal_values.push_back(static_cast<std::uint8_t>((milliseconds >> static_cast<unsigned>(shift)) & 0xFFU));
        }
        stamp.extents.push_back(static_cast<std::int32_t>(stamp.signal_values.size()));
        stamp.signal_names.emplace_back("kiss");
        stamp.timing_events.resize(1UZ);
        stamp.meta_information.resize(1UZ);
        return stamp;
    }
};

} // namespace gr::blocks::ax25

#endif // GNURADIO_AX25_KISS_HPP
