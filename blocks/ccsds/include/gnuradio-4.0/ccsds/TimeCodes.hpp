#ifndef GNURADIO_CCSDS_BLOCKS_TIME_CODES_HPP
#define GNURADIO_CCSDS_BLOCKS_TIME_CODES_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <limits>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gnuradio-4.0/Block.hpp>
#include <gnuradio-4.0/BlockRegistry.hpp>
#include <gnuradio-4.0/DataSet.hpp>
#include <gnuradio-4.0/Port.hpp>
#include <gnuradio-4.0/annotated.hpp>

#include <gnuradio-4.0/algorithm/ccsds/TimeCodes.hpp>
#include <gnuradio-4.0/ccsds/RecordHelpers.hpp>

/**
 * @brief `TimeCodeDecode` and `TimeCodeEncode`, thin blocks over the time-code kernel of `gr::ccsds`, CCSDS 301.0-B-4.
 *
 * Each is a 1:1 record block that calls one kernel function and writes one carrier field. The decoded instant goes
 * to `DataSet<T>::timestamp`, the carrier's own `std::int64_t` field, and nowhere else. The field is typed and
 * reflected. A `timestamp` metadata key would state the same fact a second time, with no rule for which one wins.
 * Four producer-private keys carry provenance. They name the code and the time scale, and they hold the resolution
 * and leap-second facts that the field cannot hold. Neither block writes a vocabulary key.
 *
 * `epoch` applies to CUC and CDS alone and is refused for CCS and ASCII. `epoch_ns` is required when `epoch` is
 * 'custom' and refused otherwise. `tai_utc_offset_s` applies to CUC alone and is refused for CDS, CCS and ASCII.
 * `fraction_digits` and `terminator` are refused for the binary codes at any value but their defaults. The decoder
 * refuses any `p_field` for the ASCII codes.
 */
namespace gr::blocks::ccsds {

namespace time_detail {

/// @brief The value for "no epoch was given". It lies outside the axis, and `0` stays a legal custom epoch.
/// `0` is the Unix epoch itself. A setting that read it as absence could not name that instant.
inline constexpr std::int64_t kNoEpoch = std::numeric_limits<std::int64_t>::min();

/// @brief The name a synthesized signal takes where the input names none.
inline constexpr std::string_view kSignalName = "time_code";

/// @brief The picoseconds below a nanosecond a producer recorded beside an instant, 0 to 999.
[[nodiscard]] inline std::uint32_t readSubNs(const property_map* meta) noexcept {
    if (meta == nullptr) {
        return 0U;
    }
    const auto entry = meta->find(property_map::key_type("ccsds_time_sub_ns"));
    if (entry == meta->end()) {
        return 0U;
    }
    const gr::Size_t* value = entry->second.get_if<gr::Size_t>();
    // A value of the wrong type, or one outside what a picosecond residue can be, reads as absent.
    return value != nullptr && *value < 1000U ? static_cast<std::uint32_t>(*value) : 0U;
}

[[nodiscard]] inline gr::ccsds::TimeCodeKind kindFromName(std::string_view code) {
    if (code == "cuc") {
        return gr::ccsds::TimeCodeKind::cuc;
    }
    if (code == "cds") {
        return gr::ccsds::TimeCodeKind::cds;
    }
    if (code == "ccs") {
        return gr::ccsds::TimeCodeKind::ccs;
    }
    if (code == "ascii_a") {
        return gr::ccsds::TimeCodeKind::ascii_a;
    }
    return gr::ccsds::TimeCodeKind::ascii_b;
}

[[nodiscard]] inline bool validCode(std::string_view code) { return code == "cuc" || code == "cds" || code == "ccs" || code == "ascii_a" || code == "ascii_b"; }

/// @brief The layout implicit settings build, validated for the code they apply to.
struct LayoutSettings {
    gr::Size_t coarse_octets    = detail::kUnset;
    gr::Size_t fine_octets      = detail::kUnset;
    gr::Size_t day_octets       = detail::kUnset;
    gr::Size_t submilli_octets  = detail::kUnset;
    bool       day_of_year      = false;
    gr::Size_t subsecond_octets = detail::kUnset;
};

[[nodiscard]] inline gr::ccsds::Layout buildLayout(gr::ccsds::TimeCodeKind kind, bool customEpoch, const LayoutSettings& settings) {
    gr::ccsds::Layout layout{};
    layout.kind         = kind;
    layout.custom_epoch = customEpoch;
    switch (kind) {
    case gr::ccsds::TimeCodeKind::cuc:
        layout.coarse_octets  = static_cast<std::uint8_t>(settings.coarse_octets);
        layout.fine_octets    = static_cast<std::uint8_t>(settings.fine_octets);
        layout.t_field_octets = std::size_t{layout.coarse_octets} + std::size_t{layout.fine_octets};
        break;
    case gr::ccsds::TimeCodeKind::cds:
        layout.day_octets      = static_cast<std::uint8_t>(settings.day_octets);
        layout.submilli_octets = static_cast<std::uint8_t>(settings.submilli_octets);
        layout.t_field_octets  = std::size_t{layout.day_octets} + 4UZ + std::size_t{layout.submilli_octets};
        break;
    case gr::ccsds::TimeCodeKind::ccs:
        layout.day_of_year      = settings.day_of_year;
        layout.subsecond_octets = static_cast<std::uint8_t>(settings.subsecond_octets);
        layout.t_field_octets   = 7UZ + std::size_t{layout.subsecond_octets};
        break;
    default: break;
    }
    return layout;
}

/// @brief Why the CUC octet counts of `s` cannot lay out a code, or nothing when they can.
template<typename TSettings>
[[nodiscard]] std::optional<gr::Refused> cucOctetsRefusal(const TSettings& s) {
    if (s.coarse_octets.value == detail::kUnset) {
        return gr::Refused(s.coarse_octets, "required with code 'cuc'");
    }
    if (s.coarse_octets.value < 1U || s.coarse_octets.value > 7U) {
        return gr::Refused(s.coarse_octets, std::format("out of range [1, 7]: {}", s.coarse_octets.value));
    }
    if (s.fine_octets.value == detail::kUnset) {
        return gr::Refused(s.fine_octets, "required with code 'cuc'");
    }
    if (s.fine_octets.value > 10U) {
        return gr::Refused(s.fine_octets, std::format("out of range [0, 10]: {}", s.fine_octets.value));
    }
    return std::nullopt;
}

/// @brief Why the CDS octet counts of `s` cannot lay out a code, or nothing when they can.
template<typename TSettings>
[[nodiscard]] std::optional<gr::Refused> cdsOctetsRefusal(const TSettings& s) {
    if (s.day_octets.value == detail::kUnset) {
        return gr::Refused(s.day_octets, "required with code 'cds'");
    }
    if (s.day_octets.value != 2U && s.day_octets.value != 3U) {
        return gr::Refused(s.day_octets, std::format("not one of: 2, 3: {}", s.day_octets.value));
    }
    if (s.submillisecond_octets.value == detail::kUnset) {
        return gr::Refused(s.submillisecond_octets, "required with code 'cds'");
    }
    if (s.submillisecond_octets.value != 0U && s.submillisecond_octets.value != 2U && s.submillisecond_octets.value != 4U) {
        return gr::Refused(s.submillisecond_octets, std::format("not one of: 0, 2, 4: {}", s.submillisecond_octets.value));
    }
    return std::nullopt;
}

/// @brief Why the CCS octet count of `s` cannot lay out a code, or nothing when it can.
template<typename TSettings>
[[nodiscard]] std::optional<gr::Refused> ccsOctetsRefusal(const TSettings& s) {
    if (s.subsecond_octets.value == detail::kUnset) {
        return gr::Refused(s.subsecond_octets, "required with code 'ccs'");
    }
    if (s.subsecond_octets.value > 6U) {
        return gr::Refused(s.subsecond_octets, std::format("out of range [0, 6]: {}", s.subsecond_octets.value));
    }
    return std::nullopt;
}

/// @brief The layout settings of a block's accepted settings for the code `kind`.
template<typename TSettings>
[[nodiscard]] LayoutSettings layoutSettingsOf(const TSettings& s, gr::ccsds::TimeCodeKind kind) {
    LayoutSettings layout{};
    switch (kind) {
    case gr::ccsds::TimeCodeKind::cuc:
        layout.coarse_octets = s.coarse_octets.value;
        layout.fine_octets   = s.fine_octets.value;
        break;
    case gr::ccsds::TimeCodeKind::cds:
        layout.day_octets      = s.day_octets.value;
        layout.submilli_octets = s.submillisecond_octets.value;
        break;
    case gr::ccsds::TimeCodeKind::ccs:
        layout.subsecond_octets = s.subsecond_octets.value;
        layout.day_of_year      = s.day_of_year.value;
        break;
    default: break;
    }
    return layout;
}

} // namespace time_detail

GR_REGISTER_BLOCK(gr::blocks::ccsds::TimeCodeDecode)

/*!
@brief Reads a CCSDS time code from the record's payload at a stated offset and writes it to `timestamp`.

The block reads the code from the payload, not from metadata. 133.0-B-2 4.1.4.2.1.5 puts the Time Code Field first
in a packet secondary header. The code therefore sits at a fixed offset in the record `SpacePacketDecode` publishes.
A metadata map does not carry a variable-length octet string. With `require_time = false`, the default, the block
publishes every record whether or not its code decoded. On a failure it leaves `timestamp` untouched and counts the
named fault. There is one counter for each refusal the kernel can state. Two more count a record too short to hold
the code and a wire P-field that contradicts the settings. With `require_time` set, the block drops such a record.

Every length is known before the kernel is called. A record shorter than `offset + p_field + t_field` counts in
`nShortRecord` and never reaches a conversion. `nShortField` remains for the kernel's own `short_field`, which that
check leaves unreachable from here.
*/
struct TimeCodeDecode : Block<TimeCodeDecode> {
    using Description = Doc<"Reads a CCSDS time code from the payload at a stated offset and writes the instant to DataSet::timestamp alone (CCSDS 301.0-B-4)">;

    PortIn<DataSet<std::uint8_t>, Async>  in;
    PortOut<DataSet<std::uint8_t>, Async> out;

    struct Settings {
        Annotated<std::string, Doc<"required code, 'cuc', 'cds', 'ccs', 'ascii_a' or 'ascii_b'">, Visible>                   code{};
        Annotated<std::string, Doc<"P-field source, 'explicit' from the wire (default) or 'implicit' from layout settings">> p_field{std::string()};
        Annotated<gr::Size_t, Doc<"octets into the payload at which the code begins">>                                       offset = 0U;
        Annotated<std::string, Doc<"epoch, 'tai1958' or 'custom', CUC and CDS only">>                                        epoch{std::string("tai1958")};
        Annotated<std::int64_t, Doc<"custom epoch in Unix nanoseconds, 0 included">>                                         epoch_ns{time_detail::kNoEpoch};
        Annotated<std::int32_t, Doc<"TAI minus UTC at the coded instant, CUC only">>                                         tai_utc_offset_s = 0;
        Annotated<bool, Doc<"remove the code's octets from the published payload">>                                          strip            = false;
        Annotated<bool, Doc<"drop records whose code fails to decode">>                                                      require_time     = false;

        Annotated<gr::Size_t, Doc<"CUC coarse octets, 1 to 7, implicit p_field only">>            coarse_octets{detail::kUnset};
        Annotated<gr::Size_t, Doc<"CUC fine octets, 0 to 10, implicit p_field only">>             fine_octets{detail::kUnset};
        Annotated<gr::Size_t, Doc<"CDS day octets, 2 or 3, implicit p_field only">>               day_octets{detail::kUnset};
        Annotated<gr::Size_t, Doc<"CDS submillisecond octets, 0, 2 or 4, implicit p_field only">> submillisecond_octets{detail::kUnset};
        Annotated<bool, Doc<"CCS day-of-year form, implicit p_field only">>                       day_of_year = false;
        Annotated<gr::Size_t, Doc<"CCS subsecond octets, 0 to 6, implicit p_field only">>         subsecond_octets{detail::kUnset};

        GR_MAKE_REFLECTABLE(Settings, code, p_field, offset, epoch, epoch_ns, tai_utc_offset_s, strip, require_time, coarse_octets, fine_octets, day_octets, submillisecond_octets, day_of_year, subsecond_octets);
    } settings;

    GR_MAKE_REFLECTABLE(TimeCodeDecode, in, out, settings);

    std::uint64_t nDecoded                = 0ULL;
    std::uint64_t nShortRecord            = 0ULL;
    std::uint64_t nShortField             = 0ULL;
    std::uint64_t nBadPField              = 0ULL;
    std::uint64_t nReservedCode           = 0ULL;
    std::uint64_t nNoEpochDefined         = 0ULL;
    std::uint64_t nReservedResolution     = 0ULL;
    std::uint64_t nBadBcd                 = 0ULL;
    std::uint64_t nBadCharacter           = 0ULL;
    std::uint64_t nIncompleteCalendar     = 0ULL;
    std::uint64_t nSegmentOutOfRange      = 0ULL;
    std::uint64_t nAxisOverflow           = 0ULL;
    std::uint64_t nPFieldMismatch         = 0ULL;
    std::uint64_t nLeapSecondValues       = 0ULL;
    std::uint64_t nSubNanosecondTruncated = 0ULL;
    std::uint64_t nPrecisionDiscarded     = 0ULL;

    bool                    _configured = false;
    gr::ccsds::TimeCodeKind _kind       = gr::ccsds::TimeCodeKind::cuc;
    bool                    _isAscii    = false;
    bool                    _implicit   = false;
    gr::ccsds::Layout       _layout{};

    void start() { rebuild(); }

    std::optional<gr::Refused> checkSettings(const Settings& s) const {
        if (!time_detail::validCode(s.code.value)) {
            return gr::Refused(s.code, std::format("not one of: cuc, cds, ccs, ascii_a, ascii_b: '{}'", s.code.value));
        }
        if (!s.p_field->empty() && s.p_field.value != "explicit" && s.p_field.value != "implicit") {
            return gr::Refused(s.p_field, std::format("not one of: explicit, implicit: '{}'", s.p_field.value));
        }
        if (s.epoch.value != "tai1958" && s.epoch.value != "custom") {
            return gr::Refused(s.epoch, std::format("not one of: tai1958, custom: '{}'", s.epoch.value));
        }
        const gr::ccsds::TimeCodeKind kind     = time_detail::kindFromName(s.code.value);
        const bool                    isAscii  = kind == gr::ccsds::TimeCodeKind::ascii_a || kind == gr::ccsds::TimeCodeKind::ascii_b;
        const bool                    implicit = s.p_field.value == "implicit";

        // The empty string is the setting's own sentinel for "never staged", distinct from both legal
        // names. `epoch_ns` uses the same approach against the nanosecond axis. 3.5.2 gives the ASCII
        // codes no P-field. Naming either value is refused for them, even the name of the default. A
        // decode that never touched the setting reads it as unset and proceeds.
        if (isAscii && !s.p_field->empty()) {
            return gr::Refused(s.p_field, std::format("set for code '{}', which 3.5.2 gives no P-field: '{}'", s.code.value, s.p_field.value));
        }
        // CUC and CDS count from an epoch. CCS and ASCII carry a calendar date and have no epoch.
        const bool hasEpoch = kind == gr::ccsds::TimeCodeKind::cuc || kind == gr::ccsds::TimeCodeKind::cds;
        if (!hasEpoch && s.epoch.value != "tai1958") {
            return gr::Refused(s.epoch, std::format("set for code '{}', a calendar code that counts from no epoch: '{}'", s.code.value, s.epoch.value));
        }
        if (!hasEpoch && s.epoch_ns.value != time_detail::kNoEpoch) {
            return gr::Refused(s.epoch_ns, std::format("set for code '{}', a calendar code that counts from no epoch: {}", s.code.value, s.epoch_ns.value));
        }
        if (hasEpoch && s.epoch.value == "custom" && s.epoch_ns.value == time_detail::kNoEpoch) {
            return gr::Refused(s.epoch_ns, "required with epoch 'custom'");
        }
        if (s.epoch.value != "custom" && s.epoch_ns.value != time_detail::kNoEpoch) {
            return gr::Refused(s.epoch_ns, std::format("set with epoch '{}', which takes none: {}", s.epoch.value, s.epoch_ns.value));
        }
        if (kind != gr::ccsds::TimeCodeKind::cuc && s.tai_utc_offset_s.value != 0) {
            return gr::Refused(s.tai_utc_offset_s, std::format("set for code '{}', where only CUC is TAI-based: {}", s.code.value, s.tai_utc_offset_s.value));
        }

        const bool wantsCuc = implicit && kind == gr::ccsds::TimeCodeKind::cuc;
        const bool wantsCds = implicit && kind == gr::ccsds::TimeCodeKind::cds;
        const bool wantsCcs = implicit && kind == gr::ccsds::TimeCodeKind::ccs;
        if (!wantsCuc && s.coarse_octets.value != detail::kUnset) {
            return gr::Refused(s.coarse_octets, std::format("set outside p_field 'implicit' with code 'cuc': {}", s.coarse_octets.value));
        }
        if (!wantsCuc && s.fine_octets.value != detail::kUnset) {
            return gr::Refused(s.fine_octets, std::format("set outside p_field 'implicit' with code 'cuc': {}", s.fine_octets.value));
        }
        if (!wantsCds && s.day_octets.value != detail::kUnset) {
            return gr::Refused(s.day_octets, std::format("set outside p_field 'implicit' with code 'cds': {}", s.day_octets.value));
        }
        if (!wantsCds && s.submillisecond_octets.value != detail::kUnset) {
            return gr::Refused(s.submillisecond_octets, std::format("set outside p_field 'implicit' with code 'cds': {}", s.submillisecond_octets.value));
        }
        if (!wantsCcs && s.subsecond_octets.value != detail::kUnset) {
            return gr::Refused(s.subsecond_octets, std::format("set outside p_field 'implicit' with code 'ccs': {}", s.subsecond_octets.value));
        }
        if (!wantsCcs && s.day_of_year.value) {
            // in explicit mode the P-field's own bit names the variation
            return gr::Refused(s.day_of_year, "set outside p_field 'implicit' with code 'ccs': true");
        }
        if (wantsCuc) {
            if (std::optional<gr::Refused> refused = time_detail::cucOctetsRefusal(s)) {
                return refused;
            }
        }
        if (wantsCds) {
            if (std::optional<gr::Refused> refused = time_detail::cdsOctetsRefusal(s)) {
                return refused;
            }
        }
        if (wantsCcs) {
            if (std::optional<gr::Refused> refused = time_detail::ccsOctetsRefusal(s)) {
                return refused;
            }
        }
        return std::nullopt;
    }

    void applySettings(const Settings& /*s*/) { rebuild(); }

    void rebuild() {
        _kind     = time_detail::kindFromName(settings.code.value);
        _isAscii  = _kind == gr::ccsds::TimeCodeKind::ascii_a || _kind == gr::ccsds::TimeCodeKind::ascii_b;
        _implicit = settings.p_field.value == "implicit";
        if (_implicit && !_isAscii) {
            _layout = time_detail::buildLayout(_kind, settings.epoch.value == "custom", time_detail::layoutSettingsOf(settings, _kind));
        }
        _configured = true;
    }

    void stop() { detail::reportCounters(*this, "TimeCodeDecode", {{"decoded", nDecoded}, {"short record", nShortRecord}, {"short field", nShortField}, {"bad p-field", nBadPField}, {"reserved code", nReservedCode}, {"no epoch defined", nNoEpochDefined}, {"reserved resolution", nReservedResolution}, {"bad bcd", nBadBcd}, {"bad character", nBadCharacter}, {"incomplete calendar", nIncompleteCalendar}, {"segment out of range", nSegmentOutOfRange}, {"axis overflow", nAxisOverflow}, {"p-field mismatch", nPFieldMismatch}, {"leap second values", nLeapSecondValues}, {"sub-nanosecond truncated", nSubNanosecondTruncated}, {"precision discarded", nPrecisionDiscarded}}); }

    void countStatus(gr::ccsds::TimeStatus status) {
        switch (status) {
        case gr::ccsds::TimeStatus::short_field: ++nShortField; break;
        case gr::ccsds::TimeStatus::bad_p_field: ++nBadPField; break;
        case gr::ccsds::TimeStatus::reserved_code: ++nReservedCode; break;
        case gr::ccsds::TimeStatus::no_epoch_defined: ++nNoEpochDefined; break;
        case gr::ccsds::TimeStatus::reserved_resolution: ++nReservedResolution; break;
        case gr::ccsds::TimeStatus::bad_bcd: ++nBadBcd; break;
        case gr::ccsds::TimeStatus::bad_character: ++nBadCharacter; break;
        case gr::ccsds::TimeStatus::incomplete_calendar: ++nIncompleteCalendar; break;
        case gr::ccsds::TimeStatus::segment_out_of_range: ++nSegmentOutOfRange; break;
        case gr::ccsds::TimeStatus::axis_overflow: ++nAxisOverflow; break;
        default: break;
        }
    }

    [[nodiscard]] work::Status processBulk(InputSpanLike auto& inSpan, OutputSpanLike auto& outSpan) {
        if (!_configured) {
            std::ignore = inSpan.consume(0UZ);
            outSpan.publish(0UZ);
            return work::Status::ERROR;
        }

        std::size_t consumed = 0UZ;
        std::size_t made     = 0UZ;
        for (; consumed < inSpan.size() && made < outSpan.size(); ++consumed) {
            const DataSet<std::uint8_t>&        record = inSpan[consumed];
            const std::span<const std::uint8_t> bytes(record.signal_values);

            if (bytes.size() < std::size_t{settings.offset.value}) {
                ++nShortRecord;
                if (settings.require_time.value) {
                    continue;
                }
                DataSet<std::uint8_t> passthrough = record;
                outSpan[made]                     = std::move(passthrough);
                ++made;
                continue;
            }

            const std::span<const std::uint8_t>                      fromOffset     = bytes.subspan(settings.offset.value);
            gr::ccsds::Layout                                        layout         = _layout;
            std::size_t                                              consumedOctets = 0UZ;
            std::expected<gr::ccsds::Instant, gr::ccsds::TimeStatus> decodedTime;

            if (_isAscii) {
                std::string_view  text(reinterpret_cast<const char*>(fromOffset.data()), fromOffset.size());
                const std::size_t nul = text.find('\0');
                if (nul != std::string_view::npos) {
                    text = text.substr(0UZ, nul);
                }
                decodedTime = gr::ccsds::decodeAscii(text, _kind);
                // The code ends at the NUL that closes it, or at the end of the payload when there is
                // no NUL. A NUL belongs to the code it terminates, and `strip` removes it with the code.
                consumedOctets = nul != std::string_view::npos ? nul + 1UZ : text.size();
            } else {
                if (!_implicit) {
                    const auto pField = gr::ccsds::parsePField(fromOffset);
                    if (!pField && pField.error() == gr::ccsds::TimeStatus::short_field) {
                        // The payload does not reach the end of the P-field. The record is short of the
                        // code, and nothing has been parsed from it yet.
                        ++nShortRecord;
                        if (settings.require_time.value) {
                            continue;
                        }
                        outSpan[made] = record;
                        ++made;
                        continue;
                    }
                    if (!pField) {
                        countStatus(pField.error());
                        if (settings.require_time.value) {
                            continue;
                        }
                        outSpan[made] = record;
                        ++made;
                        continue;
                    }
                    layout = *pField;
                    // The wire declares the code and its epoch, and the settings declare the same two
                    // facts. When they disagree, the block refuses the record. Decoding under the wire's
                    // facts would make `ccsds_time_code` name a code the instant did not come from.
                    // The settings would have the decoder read a field of one width as a field of another.
                    if (layout.kind != _kind || layout.custom_epoch != (settings.epoch.value == "custom")) {
                        ++nPFieldMismatch;
                        if (settings.require_time.value) {
                            continue;
                        }
                        outSpan[made] = record;
                        ++made;
                        continue;
                    }
                }
                const std::size_t needed = layout.p_field_octets + gr::ccsds::timeFieldOctets(layout);
                if (fromOffset.size() < needed) {
                    ++nShortRecord;
                    if (settings.require_time.value) {
                        continue;
                    }
                    outSpan[made] = record;
                    ++made;
                    continue;
                }
                const std::int64_t epochNs = settings.epoch.value == "custom" ? settings.epoch_ns.value : 0;
                decodedTime                = gr::ccsds::decode(fromOffset.subspan(layout.p_field_octets), layout, epochNs, settings.tai_utc_offset_s.value);
                consumedOctets             = needed;
            }

            if (!decodedTime) {
                countStatus(decodedTime.error());
                if (settings.require_time.value) {
                    continue;
                }
                DataSet<std::uint8_t> passthrough = record;
                outSpan[made]                     = std::move(passthrough);
                ++made;
                continue;
            }
            const gr::ccsds::Instant& instant = *decodedTime;

            DataSet<std::uint8_t> decoded;
            if (settings.strip.value) {
                decoded.signal_values.assign(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(settings.offset.value));
                decoded.signal_values.insert(decoded.signal_values.end(), bytes.begin() + static_cast<std::ptrdiff_t>(settings.offset.value + consumedOctets), bytes.end());
            } else {
                decoded.signal_values.assign(bytes.begin(), bytes.end());
            }
            detail::startRecord(record, decoded, time_detail::kSignalName);
            decoded.timestamp = instant.ns;
            property_map& map = decoded.meta_information[0UZ];
            // The configured code, which the P-field refusal above makes truthful in explicit mode too.
            map.insert_or_assign(property_map::key_type("ccsds_time_code"), pmt::Value(std::string(settings.code.value)));
            map.insert_or_assign(property_map::key_type("ccsds_time_scale"), pmt::Value(std::string(instant.tai ? "tai" : "utc")));
            if (instant.sub_ns_ps != 0U) {
                map.insert_or_assign(property_map::key_type("ccsds_time_sub_ns"), pmt::Value(gr::Size_t{instant.sub_ns_ps}));
                ++nSubNanosecondTruncated;
            }
            if (instant.leap) {
                map.insert_or_assign(property_map::key_type("ccsds_time_leap_second"), pmt::Value(true));
                ++nLeapSecondValues;
            }
            if (instant.precision_discarded_digits != 0U) {
                // A producer emitting more digits than the axis and its picosecond residue can hold
                // together sends a precision neither can carry. The count records it.
                ++nPrecisionDiscarded;
            }

            ++nDecoded;
            outSpan[made] = std::move(decoded);
            ++made;
        }

        std::ignore = inSpan.consume(consumed);
        outSpan.publish(made);
        if (made == 0UZ && consumed == 0UZ) {
            return outSpan.size() == 0UZ ? work::Status::INSUFFICIENT_OUTPUT_ITEMS : work::Status::INSUFFICIENT_INPUT_ITEMS;
        }
        return work::Status::OK;
    }
};

GR_REGISTER_BLOCK(gr::blocks::ccsds::TimeCodeEncode)

/*!
@brief Reads `in.timestamp` and writes a CCSDS time code into the payload at a stated offset.

The block treats a `timestamp` of `0` like any other. Zero is the Unix epoch, a legal instant. Treating it as
"unset" would silently drop legitimate records at exactly that value. A graph that encodes only known times must
filter on a field that states it, not on a sentinel that a legal instant can equal. Both P-field modes need the
layout settings.
*/
struct TimeCodeEncode : Block<TimeCodeEncode> {
    using Description = Doc<"Writes DataSet::timestamp into the payload as a CCSDS time code at a stated offset (CCSDS 301.0-B-4)">;

    PortIn<DataSet<std::uint8_t>, Async>  in;
    PortOut<DataSet<std::uint8_t>, Async> out;

    struct Settings {
        Annotated<std::string, Doc<"the required code: 'cuc', 'cds', 'ccs', 'ascii_a' or 'ascii_b'">, Visible> code{};
        Annotated<std::string, Doc<"P-field preamble, 'explicit' written or 'implicit' omitted">>              p_field{std::string("explicit")};
        Annotated<gr::Size_t, Doc<"octets into the payload at which the code is written">>                     offset = 0U;
        Annotated<bool, Doc<"insert the code at offset, else overwrite in place">>                             insert = true;
        Annotated<std::string, Doc<"epoch ('tai1958' or 'custom'), used by CUC and CDS alone">>                epoch{std::string("tai1958")};
        Annotated<std::int64_t, Doc<"custom epoch in Unix nanoseconds, 0 included">>                           epoch_ns{time_detail::kNoEpoch};
        Annotated<std::int32_t, Doc<"TAI minus UTC at the coded instant, used by CUC alone">>                  tai_utc_offset_s = 0;
        Annotated<gr::Size_t, Doc<"fractional-second digits, 0 to 9, ASCII codes only">>                       fraction_digits  = 6U;
        Annotated<bool, Doc<"emit the optional trailing 'Z', ASCII codes only">>                               terminator       = true;

        Annotated<gr::Size_t, Doc<"CUC coarse octets, 1 to 7">>            coarse_octets{detail::kUnset};
        Annotated<gr::Size_t, Doc<"CUC fine octets, 0 to 10">>             fine_octets{detail::kUnset};
        Annotated<gr::Size_t, Doc<"CDS day octets, 2 or 3">>               day_octets{detail::kUnset};
        Annotated<gr::Size_t, Doc<"CDS submillisecond octets, 0, 2 or 4">> submillisecond_octets{detail::kUnset};
        Annotated<bool, Doc<"CCS day-of-year form">>                       day_of_year = false;
        Annotated<gr::Size_t, Doc<"CCS subsecond octets, 0 to 6">>         subsecond_octets{detail::kUnset};

        GR_MAKE_REFLECTABLE(Settings, code, p_field, offset, insert, epoch, epoch_ns, tai_utc_offset_s, fraction_digits, terminator, coarse_octets, fine_octets, day_octets, submillisecond_octets, day_of_year, subsecond_octets);
    } settings;

    GR_MAKE_REFLECTABLE(TimeCodeEncode, in, out, settings);

    std::uint64_t nEncoded      = 0ULL;
    std::uint64_t nAxisOverflow = 0ULL;
    std::uint64_t nShortRecord  = 0ULL;

    bool                    _configured = false;
    gr::ccsds::TimeCodeKind _kind       = gr::ccsds::TimeCodeKind::cuc;
    bool                    _isAscii    = false;
    bool                    _explicit   = true;
    gr::ccsds::Layout       _layout{};

    void start() { rebuild(); }

    std::optional<gr::Refused> checkSettings(const Settings& s) const {
        if (!time_detail::validCode(s.code.value)) {
            return gr::Refused(s.code, std::format("not one of: cuc, cds, ccs, ascii_a, ascii_b: '{}'", s.code.value));
        }
        if (s.p_field.value != "explicit" && s.p_field.value != "implicit") {
            return gr::Refused(s.p_field, std::format("not one of: explicit, implicit: '{}'", s.p_field.value));
        }
        if (s.epoch.value != "tai1958" && s.epoch.value != "custom") {
            return gr::Refused(s.epoch, std::format("not one of: tai1958, custom: '{}'", s.epoch.value));
        }
        const gr::ccsds::TimeCodeKind kind    = time_detail::kindFromName(s.code.value);
        const bool                    isAscii = kind == gr::ccsds::TimeCodeKind::ascii_a || kind == gr::ccsds::TimeCodeKind::ascii_b;

        if (isAscii && s.p_field.value != "explicit") {
            return gr::Refused(s.p_field, std::format("not 'explicit' for code '{}', which 3.5.2 gives no P-field: '{}'", s.code.value, s.p_field.value));
        }
        // CUC and CDS count from an epoch. CCS and ASCII code a calendar date, with no epoch.
        const bool hasEpoch = kind == gr::ccsds::TimeCodeKind::cuc || kind == gr::ccsds::TimeCodeKind::cds;
        if (!hasEpoch && s.epoch.value != "tai1958") {
            return gr::Refused(s.epoch, std::format("set for code '{}', a calendar code that counts from no epoch: '{}'", s.code.value, s.epoch.value));
        }
        if (!hasEpoch && s.epoch_ns.value != time_detail::kNoEpoch) {
            return gr::Refused(s.epoch_ns, std::format("set for code '{}', a calendar code that counts from no epoch: {}", s.code.value, s.epoch_ns.value));
        }
        if (hasEpoch && s.epoch.value == "custom" && s.epoch_ns.value == time_detail::kNoEpoch) {
            return gr::Refused(s.epoch_ns, "required with epoch 'custom'");
        }
        if (s.epoch.value != "custom" && s.epoch_ns.value != time_detail::kNoEpoch) {
            return gr::Refused(s.epoch_ns, std::format("set with epoch '{}', which takes none: {}", s.epoch.value, s.epoch_ns.value));
        }
        if (kind != gr::ccsds::TimeCodeKind::cuc && s.tai_utc_offset_s.value != 0) {
            return gr::Refused(s.tai_utc_offset_s, std::format("set for code '{}', where only CUC is TAI-based: {}", s.code.value, s.tai_utc_offset_s.value));
        }
        if (isAscii && s.fraction_digits.value > 9U) {
            return gr::Refused(s.fraction_digits, std::format("out of range [0, 9]: {}", s.fraction_digits.value));
        }
        if (!isAscii && s.fraction_digits.value != 6U) {
            return gr::Refused(s.fraction_digits, std::format("set for code '{}', where only the ASCII codes write a decimal fraction: {}", s.code.value, s.fraction_digits.value));
        }
        if (!isAscii && !s.terminator.value) {
            return gr::Refused(s.terminator, std::format("set for code '{}', where only the ASCII codes have the optional trailing 'Z': false", s.code.value));
        }

        if (kind == gr::ccsds::TimeCodeKind::cuc) {
            if (std::optional<gr::Refused> refused = time_detail::cucOctetsRefusal(s)) {
                return refused;
            }
        } else if (s.coarse_octets.value != detail::kUnset) {
            return gr::Refused(s.coarse_octets, std::format("set for code '{}', where only CUC takes it: {}", s.code.value, s.coarse_octets.value));
        } else if (s.fine_octets.value != detail::kUnset) {
            return gr::Refused(s.fine_octets, std::format("set for code '{}', where only CUC takes it: {}", s.code.value, s.fine_octets.value));
        }
        if (kind == gr::ccsds::TimeCodeKind::cds) {
            if (std::optional<gr::Refused> refused = time_detail::cdsOctetsRefusal(s)) {
                return refused;
            }
        } else if (s.day_octets.value != detail::kUnset) {
            return gr::Refused(s.day_octets, std::format("set for code '{}', where only CDS takes it: {}", s.code.value, s.day_octets.value));
        } else if (s.submillisecond_octets.value != detail::kUnset) {
            return gr::Refused(s.submillisecond_octets, std::format("set for code '{}', where only CDS takes it: {}", s.code.value, s.submillisecond_octets.value));
        }
        if (kind == gr::ccsds::TimeCodeKind::ccs) {
            if (std::optional<gr::Refused> refused = time_detail::ccsOctetsRefusal(s)) {
                return refused;
            }
        } else if (s.subsecond_octets.value != detail::kUnset) {
            return gr::Refused(s.subsecond_octets, std::format("set for code '{}', where only CCS takes it: {}", s.code.value, s.subsecond_octets.value));
        } else if (s.day_of_year.value) {
            // it names the 3.4.1.2 variation of the calendar code
            return gr::Refused(s.day_of_year, std::format("set for code '{}', where only CCS takes it: true", s.code.value));
        }
        return std::nullopt;
    }

    void applySettings(const Settings& /*s*/) { rebuild(); }

    void rebuild() {
        _kind     = time_detail::kindFromName(settings.code.value);
        _isAscii  = _kind == gr::ccsds::TimeCodeKind::ascii_a || _kind == gr::ccsds::TimeCodeKind::ascii_b;
        _explicit = settings.p_field.value == "explicit";
        if (!_isAscii) {
            _layout = time_detail::buildLayout(_kind, settings.epoch.value == "custom", time_detail::layoutSettingsOf(settings, _kind));
        }
        _configured = true;
    }

    void stop() { detail::reportCounters(*this, "TimeCodeEncode", {{"encoded", nEncoded}, {"axis overflow", nAxisOverflow}, {"short record", nShortRecord}}); }

    [[nodiscard]] work::Status processBulk(InputSpanLike auto& inSpan, OutputSpanLike auto& outSpan) {
        if (!_configured) {
            std::ignore = inSpan.consume(0UZ);
            outSpan.publish(0UZ);
            return work::Status::ERROR;
        }

        std::size_t consumed = 0UZ;
        std::size_t made     = 0UZ;
        for (; consumed < inSpan.size() && made < outSpan.size(); ++consumed) {
            const DataSet<std::uint8_t>& record = inSpan[consumed];
            // The record's own field carries the nanoseconds. A decoder may have recorded the picoseconds
            // below one nanosecond in the metadata beside it. The layouts that can hold them write them
            // back out. Those are CDS with four submillisecond octets and CCS with five or six.
            const gr::ccsds::Instant instant{.ns = record.timestamp, .sub_ns_ps = time_detail::readSubNs(detail::metaOf(record)), .leap = false, .tai = settings.tai_utc_offset_s.value == 0, .precision_discarded_digits = 0U};
            const std::int64_t       epochNs = settings.epoch.value == "custom" ? settings.epoch_ns.value : 0;

            std::vector<std::uint8_t> code_bytes;
            bool                      ok = false;
            if (_isAscii) {
                const auto text = gr::ccsds::encodeAscii(instant, _kind, static_cast<std::uint8_t>(settings.fraction_digits.value), settings.terminator.value);
                if (text) {
                    const std::span<const char> characters = text->view();
                    code_bytes.assign(characters.begin(), characters.end());
                    ok = true;
                } else {
                    ++nAxisOverflow;
                }
            } else {
                gr::ccsds::PField pField{};
                if (_explicit) {
                    pField = gr::ccsds::writePField(_layout).value_or(gr::ccsds::PField{});
                }
                const auto tField = gr::ccsds::encode(instant, _layout, epochNs, settings.tai_utc_offset_s.value);
                if (tField) {
                    code_bytes.assign(pField.view().begin(), pField.view().end());
                    code_bytes.insert(code_bytes.end(), tField->view().begin(), tField->view().end());
                    ok = true;
                } else {
                    ++nAxisOverflow;
                }
            }
            if (!ok) {
                continue;
            }

            DataSet<std::uint8_t>               encoded;
            const std::span<const std::uint8_t> bytes(record.signal_values);
            if (settings.insert.value) {
                const std::size_t at = std::min(std::size_t{settings.offset.value}, bytes.size());
                encoded.signal_values.assign(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(at));
                encoded.signal_values.insert(encoded.signal_values.end(), code_bytes.begin(), code_bytes.end());
                encoded.signal_values.insert(encoded.signal_values.end(), bytes.begin() + static_cast<std::ptrdiff_t>(at), bytes.end());
            } else {
                if (bytes.size() < settings.offset.value + code_bytes.size()) {
                    ++nShortRecord;
                    continue;
                }
                encoded.signal_values.assign(bytes.begin(), bytes.end());
                std::ranges::copy(code_bytes, encoded.signal_values.begin() + static_cast<std::ptrdiff_t>(settings.offset.value));
            }
            detail::startRecord(record, encoded, time_detail::kSignalName);
            encoded.timestamp = record.timestamp;

            ++nEncoded;
            outSpan[made] = std::move(encoded);
            ++made;
        }

        std::ignore = inSpan.consume(consumed);
        outSpan.publish(made);
        if (made == 0UZ && consumed == 0UZ) {
            return outSpan.size() == 0UZ ? work::Status::INSUFFICIENT_OUTPUT_ITEMS : work::Status::INSUFFICIENT_INPUT_ITEMS;
        }
        return work::Status::OK;
    }
};

} // namespace gr::blocks::ccsds

#endif // GNURADIO_CCSDS_BLOCKS_TIME_CODES_HPP
