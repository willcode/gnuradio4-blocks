#ifndef GNURADIO_AX25_AX25_HPP
#define GNURADIO_AX25_AX25_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <iterator>
#include <limits>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gnuradio-4.0/Block.hpp>
#include <gnuradio-4.0/BlockRegistry.hpp>
#include <gnuradio-4.0/DataSet.hpp>
#include <gnuradio-4.0/Port.hpp>
#include <gnuradio-4.0/annotated.hpp>

/**
 * `Ax25Decode` and `Ax25Encode` handle the address, control and protocol-identifier layer of the
 * AX.25 version 2.2 frame. Both are record blocks over `DataSet<std::uint8_t>`.
 *
 * `Ax25Decode` expects a frame without flags, bit stuffing or frame check sequence, as
 * `DelimiterExtractor` and `CrcCheck` leave it. Such a frame holds an address field of two to ten
 * seven-byte subfields, one control byte, a protocol identifier on the two frame types that carry
 * one, and the information field. `Ax25Encode` builds the same layout. `CrcAppend` and
 * `DelimiterFramer` add the check sequence and the framing.
 *
 * The address arithmetic is shifts and masks over a fixed layout. It lives in `detail` in this
 * header, not in the algorithm library. The blocks that use it are in this header.
 *
 * `Ax25Decode` refuses a frame for its structure alone. It does not check the low bits of the
 * callsign bytes or hold the characters to an alphabet. The frame has already passed its integrity
 * check. Real traffic also carries data in those characters. APRS Mic-E encodes a position in the
 * destination callsign, and a character-set rule would drop those frames.
 */
namespace gr::blocks::ax25 {

/// @brief The unnumbered frame types `Ax25Encode` builds.
enum class ControlType : std::uint8_t { ui, dm, sabm, disc, ua, sabme, frmr, xid, test };

/// @brief The address key `Ax25AddressFilter` compares; `unset` until a host names one.
enum class AddressDirection : std::uint8_t { unset, destination, source, either };

namespace detail {

constexpr std::size_t kSubfieldBytes = 7UZ;  ///< bytes in one address subfield
constexpr std::size_t kCallsignChars = 6UZ;  ///< callsign characters in a subfield, padded with spaces on the right
constexpr std::size_t kMaxRepeaters  = 8UZ;  ///< repeater subfields a path may name
constexpr std::size_t kMaxSubfields  = 10UZ; ///< destination, source and the repeaters together

constexpr unsigned kHighBit      = 0x80U; ///< the C bit on a destination or source subfield, the H bit on a repeater
constexpr unsigned kReservedBits = 0x60U; ///< the reserved pair, transmitted as 11
constexpr unsigned kSsidMask     = 0x1EU; ///< the SSID's four bits inside the SSID byte
constexpr unsigned kExtensionBit = 0x01U; ///< clear while further subfields follow, set on the last one
constexpr unsigned kPollFinalBit = 0x10U; ///< the poll/final bit of every control byte
constexpr unsigned kMaxSsid      = 15U;
constexpr unsigned kMaxByte      = 255U;

/// @brief The nine named unnumbered modifiers, with the poll/final bit clear.
constexpr std::array<std::pair<unsigned, std::string_view>, 9UZ> kUnnumbered{{{0x03U, "UI"}, {0x0FU, "DM"}, {0x2FU, "SABM"}, {0x43U, "DISC"}, {0x63U, "UA"}, {0x6FU, "SABME"}, {0x87U, "FRMR"}, {0xAFU, "XID"}, {0xE3U, "TEST"}}};

/// @brief The callsign, the SSID and the repeated ('*') marker of one address subfield.
struct Address {
    std::string call{};
    unsigned    ssid     = 0U;
    bool        repeated = false;
};

/// @brief What a control byte says about the frame it opens.
struct Control {
    std::string_view type{};         ///< the type name the decoded record carries
    gr::Size_t       masked    = 0U; ///< the control byte with the poll/final bit cleared
    gr::Size_t       nr        = 0U; ///< the receive sequence number, on I and supervisory frames
    gr::Size_t       ns        = 0U; ///< the send sequence number, on I frames
    bool             pollFinal = false;
    bool             named     = true;  ///< false for an unlisted unnumbered modifier, which decodes as "U"
    bool             hasPid    = false; ///< true on the I and UI frames, the two types that carry a protocol identifier
    bool             hasNr     = false;
    bool             hasNs     = false;
};

/// @brief The result of parsing a frame: Ok, or the reason it could not be parsed.
enum class Outcome : std::uint8_t { Ok, ShortFrame, AddressOverrun };

/// @brief One parsed frame, down to the offset its information field starts at.
struct Frame {
    Outcome     outcome = Outcome::ShortFrame;
    std::string destination{};
    std::string source{};
    std::string via{};
    Control     control{};
    gr::Size_t  pid          = 0U;
    std::size_t infoAt       = 0UZ;
    bool        command      = false;
    bool        commandKnown = false; ///< false when both C bits agree, the pre-2.2 convention with no command flag
};

/// @brief Render @p subfield as `CALL`, `CALL-N`, or a repeater's `CALL-N*` when its H bit is set.
[[nodiscard]] inline std::string subfieldText(std::span<const std::uint8_t> subfield, bool repeater) {
    std::string text;
    text.reserve(kCallsignChars + 4UZ);
    for (std::size_t i = 0UZ; i < kCallsignChars; ++i) {
        text.push_back(static_cast<char>(subfield[i] >> 1U));
    }
    while (!text.empty() && text.back() == ' ') {
        text.pop_back();
    }
    if (const unsigned ssid = (subfield[kCallsignChars] & kSsidMask) >> 1U; ssid != 0U) {
        std::format_to(std::back_inserter(text), "-{}", ssid);
    }
    if (repeater && (subfield[kCallsignChars] & kHighBit) != 0U) {
        text.push_back('*');
    }
    return text;
}

/// @brief Parses @p text as one address. A text the grammar refuses returns an error that names the rule.
///
/// A trailing '*' is accepted on a repeater alone and sets its H bit. A chain that regenerates received frames uses it
/// to reproduce them. A new frame carries no '*' and leaves the bit clear.
[[nodiscard]] inline std::expected<Address, gr::Error> addressFromText(std::string_view text, bool repeater) {
    Address          address;
    std::string_view rest = text;
    if (repeater && rest.ends_with('*')) {
        address.repeated = true;
        rest.remove_suffix(1UZ);
    }

    const std::size_t      dash = rest.find('-');
    const std::string_view call = dash == std::string_view::npos ? rest : rest.substr(0UZ, dash);
    if (call.empty() || call.size() > kCallsignChars) {
        return std::unexpected(gr::Error(std::format("a callsign is one to six characters of 'A'-'Z' and '0'-'9', got '{}'", text)));
    }
    for (const char character : call) {
        const bool letter = character >= 'A' && character <= 'Z';
        const bool digit  = character >= '0' && character <= '9';
        if (!letter && !digit) {
            return std::unexpected(gr::Error(std::format("a callsign is one to six characters of 'A'-'Z' and '0'-'9', got '{}'", text)));
        }
    }

    if (dash != std::string_view::npos) {
        const std::string_view digits = rest.substr(dash + 1UZ);
        if (digits.empty() || digits.size() > 2UZ) {
            return std::unexpected(gr::Error(std::format("an SSID is a one or two digit number in [0, 15], got '{}'", text)));
        }
        unsigned ssid = 0U;
        for (const char digit : digits) {
            if (digit < '0' || digit > '9') {
                return std::unexpected(gr::Error(std::format("an SSID is a one or two digit number in [0, 15], got '{}'", text)));
            }
            ssid = ssid * 10U + static_cast<unsigned>(digit - '0');
        }
        if (ssid > kMaxSsid) {
            return std::unexpected(gr::Error(std::format("an SSID is a one or two digit number in [0, 15], got '{}'", text)));
        }
        address.ssid = ssid;
    }

    address.call.assign(call);
    return address;
}

/// @brief Read @p text as a comma-separated repeater path, refusing a ninth hop.
[[nodiscard]] inline std::expected<std::vector<Address>, gr::Error> viaFromText(std::string_view text) {
    std::vector<Address> hops;
    if (text.empty()) {
        return hops;
    }
    for (std::size_t at = 0UZ;;) {
        const std::size_t      comma = text.find(',', at);
        const std::string_view hop   = comma == std::string_view::npos ? text.substr(at) : text.substr(at, comma - at);
        if (hops.size() == kMaxRepeaters) {
            return std::unexpected(gr::Error(std::format("a path names at most eight repeaters, got '{}'", text)));
        }
        std::expected<Address, gr::Error> parsed = addressFromText(hop, true);
        if (!parsed) {
            return std::unexpected(std::move(parsed.error()));
        }
        hops.push_back(std::move(*parsed));
        if (comma == std::string_view::npos) {
            return hops;
        }
        at = comma + 1UZ;
    }
}

/// @brief Append @p address as a subfield, @p highBit carrying the C or H bit and @p last the extension bit.
inline void packAddress(const Address& address, bool highBit, bool last, std::vector<std::uint8_t>& frame) {
    for (std::size_t i = 0UZ; i < kCallsignChars; ++i) {
        const char character = i < address.call.size() ? address.call[i] : ' ';
        frame.push_back(static_cast<std::uint8_t>(static_cast<unsigned>(static_cast<unsigned char>(character)) << 1U));
    }
    frame.push_back(static_cast<std::uint8_t>((highBit ? kHighBit : 0U) | kReservedBits | (address.ssid << 1U) | (last ? kExtensionBit : 0U)));
}

/// @brief Classify @p control by its low bits, modulo 8.
///
/// An unlisted unnumbered modifier is reported as type "U" with the masked byte kept. The frame is still valid, and
/// refusing it would lose valid traffic.
[[nodiscard]] inline Control classify(std::uint8_t control) noexcept {
    Control        result;
    const unsigned value = control;
    result.pollFinal     = (value & kPollFinalBit) != 0U;
    result.masked        = value & ~kPollFinalBit;

    if ((value & 0x01U) == 0U) {
        result.type   = "I";
        result.hasPid = true;
        result.hasNr  = true;
        result.hasNs  = true;
        result.ns     = (value >> 1U) & 0x07U;
        result.nr     = (value >> 5U) & 0x07U;
        return result;
    }
    if ((value & 0x03U) == 0x01U) {
        constexpr std::array<std::string_view, 4UZ> kSupervisory{"RR", "RNR", "REJ", "SREJ"};
        result.type  = kSupervisory[(value >> 2U) & 0x03U];
        result.hasNr = true;
        result.nr    = (value >> 5U) & 0x07U;
        return result;
    }
    for (const auto& [modifier, name] : kUnnumbered) {
        if (modifier == result.masked) {
            result.type   = name;
            result.hasPid = name == "UI";
            return result;
        }
    }
    result.type  = "U";
    result.named = false;
    return result;
}

/// @brief The control byte of @p type with its poll/final bit clear. `kUnnumbered` lists the types in `ControlType`'s order.
[[nodiscard]] constexpr std::uint8_t controlOf(ControlType type) noexcept { return static_cast<std::uint8_t>(kUnnumbered[static_cast<std::size_t>(type)].first); }

/// @brief Parses @p frame by position, seven bytes per subfield, then the control byte and the protocol identifier.
[[nodiscard]] inline Frame parseFrame(std::span<const std::uint8_t> frame) {
    Frame       parsed;
    std::size_t at         = 0UZ;
    std::size_t subfields  = 0UZ;
    bool        closed     = false;
    bool        destCbit   = false;
    bool        sourceCbit = false;

    while (subfields < kMaxSubfields) {
        if (at + kSubfieldBytes > frame.size()) {
            parsed.outcome = Outcome::ShortFrame;
            return parsed;
        }
        const std::span<const std::uint8_t> subfield = frame.subspan(at, kSubfieldBytes);
        std::string                         text     = subfieldText(subfield, subfields >= 2UZ);
        if (subfields == 0UZ) {
            parsed.destination = std::move(text);
            destCbit           = (subfield[kCallsignChars] & kHighBit) != 0U;
        } else if (subfields == 1UZ) {
            parsed.source = std::move(text);
            sourceCbit    = (subfield[kCallsignChars] & kHighBit) != 0U;
        } else {
            if (!parsed.via.empty()) {
                parsed.via.push_back(',');
            }
            parsed.via += text;
        }
        at += kSubfieldBytes;
        ++subfields;
        if ((subfield[kCallsignChars] & kExtensionBit) != 0U) {
            closed = true;
            break;
        }
    }
    if (!closed) {
        parsed.outcome = Outcome::AddressOverrun;
        return parsed;
    }
    if (subfields < 2UZ || at >= frame.size()) {
        // An address field that ends after the destination has no source subfield. One that ends at the record's end
        // has no control byte. Both frames are shorter than the structure requires.
        parsed.outcome = Outcome::ShortFrame;
        return parsed;
    }

    parsed.control      = classify(frame[at]);
    parsed.command      = destCbit;
    parsed.commandKnown = destCbit != sourceCbit;
    ++at;
    if (parsed.control.hasPid) {
        if (at >= frame.size()) {
            parsed.outcome = Outcome::ShortFrame;
            return parsed;
        }
        parsed.pid = frame[at];
        ++at;
    }
    parsed.infoAt  = at;
    parsed.outcome = Outcome::Ok;
    return parsed;
}

} // namespace detail

GR_REGISTER_BLOCK(gr::blocks::ax25::Ax25Decode)

/*!
@brief Decodes one validated AX.25 frame per record into its information field and writes its address layer to metadata.

The output record's items are the information field. The field is often empty. A UA or DISC frame carries none, and
its record has zero items and carries everything in the keys. The block copies the input record's metadata and writes
its own keys over it. Keys that earlier blocks such as `CrcCheck` and `DelimiterExtractor` wrote stay beside the
frame's own keys.

`ax25_destination`, `ax25_source` and `ax25_via` hold the text forms. An address reads `CALL` or `CALL-N`. A repeater
whose H bit is set gains a trailing `*`. `ax25_via` joins the path with commas and is empty when the frame has none.
`ax25_type` names the frame type. `ax25_poll_final` carries the poll/final bit. The sequence numbers, the protocol
identifier and the masked control byte appear on the frame types that have them. `ax25_command` appears only when the
two C bits differ, as version 2.2 encodes them. Two equal C bits follow the older convention and carry no information.
The block then omits the key.

The block refuses two structures, publishes nothing for them and counts them. One is a record too short for the
structure parsed so far. The other is an address field whose tenth subfield still has its extension bit clear. Both
counts are reported at `stop()`. The next record decodes normally.
*/
struct Ax25Decode : Block<Ax25Decode> {
    using Description = Doc<"Decodes one FCS-stripped AX.25 frame per record into its information field and writes the address, control and PID fields to metadata">;

    PortIn<DataSet<std::uint8_t>, Async>  in;
    PortOut<DataSet<std::uint8_t>, Async> out;

    struct Status {
        Annotated<std::uint64_t, Doc<"records published on out">>                    n_records         = 0U;
        Annotated<std::uint64_t, Doc<"information bytes those records carry">>       n_info_bytes      = 0U;
        Annotated<std::uint64_t, Doc<"records shorter than the structure requires">> n_refused_short   = 0U;
        Annotated<std::uint64_t, Doc<"address fields past ten subfields">>           n_refused_address = 0U;

        GR_MAKE_REFLECTABLE(Status, n_records, n_info_bytes, n_refused_short, n_refused_address);
    } status;

    GR_MAKE_REFLECTABLE(Ax25Decode, in, out, status);

    void stop() {
        std::string report;
        const auto  append = [&report](std::string_view label, std::uint64_t count) {
            if (count > 0ULL) {
                std::format_to(std::back_inserter(report), "{}{}: {}", report.empty() ? "" : ", ", label, count);
            }
        };
        append("records", status.n_records.value);
        append("info bytes", status.n_info_bytes.value);
        append("short frames", status.n_refused_short.value);
        append("address overruns", status.n_refused_address.value);
        if (!report.empty()) {
            std::println(stderr, "gr::blocks::ax25::Ax25Decode '{}': {}", this->name, report);
        }
    }

    [[nodiscard]] work::Status processBulk(InputSpanLike auto& inSpan, OutputSpanLike auto& outSpan) {
        std::size_t consumed = 0UZ;
        std::size_t made     = 0UZ;
        for (; consumed < inSpan.size() && made < outSpan.size(); ++consumed) {
            const DataSet<std::uint8_t>&        record = inSpan[consumed];
            const std::span<const std::uint8_t> bytes(record.signal_values);
            const detail::Frame                 parsed = detail::parseFrame(bytes);
            if (parsed.outcome != detail::Outcome::Ok) {
                ++(parsed.outcome == detail::Outcome::ShortFrame ? status.n_refused_short.value : status.n_refused_address.value);
                continue;
            }

            DataSet<std::uint8_t> info;
            const auto            payload = bytes.subspan(parsed.infoAt);
            info.signal_values.assign(payload.begin(), payload.end());
            info.extents.push_back(static_cast<std::int32_t>(info.signal_values.size()));
            info.signal_names.emplace_back(record.signal_names.empty() ? std::string("ax25") : record.signal_names[0UZ]);
            info.timing_events.resize(1UZ);
            info.meta_information.resize(1UZ);
            property_map& map = info.meta_information[0UZ];
            if (!record.meta_information.empty()) {
                map = record.meta_information[0UZ]; // the input metadata passes through, and the block's keys overwrite it
            }
            map.insert_or_assign(property_map::key_type("ax25_destination"), pmt::Value(parsed.destination));
            map.insert_or_assign(property_map::key_type("ax25_source"), pmt::Value(parsed.source));
            map.insert_or_assign(property_map::key_type("ax25_via"), pmt::Value(parsed.via));
            map.insert_or_assign(property_map::key_type("ax25_type"), pmt::Value(std::string(parsed.control.type)));
            map.insert_or_assign(property_map::key_type("ax25_poll_final"), pmt::Value(parsed.control.pollFinal));
            if (!parsed.control.named) {
                map.insert_or_assign(property_map::key_type("ax25_control"), pmt::Value(parsed.control.masked));
            }
            if (parsed.control.hasPid) {
                map.insert_or_assign(property_map::key_type("ax25_pid"), pmt::Value(parsed.pid));
            }
            if (parsed.control.hasNr) {
                map.insert_or_assign(property_map::key_type("ax25_nr"), pmt::Value(parsed.control.nr));
            }
            if (parsed.control.hasNs) {
                map.insert_or_assign(property_map::key_type("ax25_ns"), pmt::Value(parsed.control.ns));
            }
            if (parsed.commandKnown) {
                map.insert_or_assign(property_map::key_type("ax25_command"), pmt::Value(parsed.command));
            }

            ++status.n_records.value;
            status.n_info_bytes.value += info.signal_values.size();
            outSpan[made] = std::move(info);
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

GR_REGISTER_BLOCK(gr::blocks::ax25::Ax25Encode)

/*!
@brief Builds one AX.25 frame per record around its information field, without the frame check sequence.

The addresses are settings. A transmitter's own call and its path belong to the station, not to one frame. They follow
the text grammar that `Ax25Decode` writes. A callsign is one to six characters of `A`-`Z` and `0`-`9`, with an
optional `-N` for N from 0 to 15. A repeater may carry a trailing `*`, which sets its H bit. A setting outside the
grammar is refused when it is set, with an error that names the setting. A chain with an unreadable callsign stops
before it starts. An empty `destination` or `source` holds the block not ready.

A record may override `ax25_destination`, `ax25_source`, `ax25_via`, `ax25_command`, `ax25_poll_final` or `ax25_pid`
for its own frame. A digipeater or a test uses these overrides to regenerate frames it read. An override arrives
mid-stream. The block drops a record whose override fails the grammar, names the key in a message and counts the
record in `n_refused_override`. The chain keeps running. The next record is built from the settings again.

`control_type` names the frame type, an unnumbered one. The block builds no I or supervisory frame. Their sequence numbers belong to a
connected-mode state machine, and this block numbers no frames. The reserved SSID bits go out as `11`. `command` true
sends the command pair of C bits, destination 1 and source 0. `command` false sends the response pair. The block
emits a protocol identifier on UI frames alone. UI is the only accepted type that carries one. `pid` defaults to
0xF0, the no-layer-3 value that APRS and plain text use.
*/
struct Ax25Encode : Block<Ax25Encode> {
    using Description = Doc<"Builds an AX.25 frame from each record of information bytes by adding the address field, control byte and PID. The frame carries no check sequence or flags">;

    PortIn<DataSet<std::uint8_t>, Async>  in;
    PortOut<DataSet<std::uint8_t>, Async> out;

    struct Settings {
        Annotated<std::string, Doc<"destination address, 'CALL' or 'CALL-N'">, Visible>                            destination{};
        Annotated<std::string, Doc<"source address, 'CALL' or 'CALL-N'">, Visible>                                 source{};
        Annotated<std::string, Doc<"up to eight comma-separated repeater hops, '*' setting the H bit">, Visible>   via{};
        Annotated<bool, Doc<"send the command pair of C bits, else the response pair">>                            command      = true;
        Annotated<bool, Doc<"the poll/final bit of the control byte">>                                             poll_final   = false;
        Annotated<gr::Size_t, Doc<"protocol identifier of a UI frame">, Limits<Max<255U>>>                         pid          = 0xF0U;
        Annotated<ControlType, Doc<"'ui', 'dm', 'sabm', 'disc', 'ua', 'sabme', 'frmr', 'xid' or 'test'">, Visible> control_type = ControlType::ui;

        GR_MAKE_REFLECTABLE(Settings, destination, source, via, command, poll_final, pid, control_type);
    } settings;

    struct Status {
        Annotated<std::uint64_t, Doc<"frames published on out">>                             n_records          = 0U;
        Annotated<std::uint64_t, Doc<"bytes those frames carry">>                            n_frame_bytes      = 0U;
        Annotated<std::uint64_t, Doc<"records whose metadata override the grammar refuses">> n_refused_override = 0U;

        GR_MAKE_REFLECTABLE(Status, n_records, n_frame_bytes, n_refused_override);
    } status;

    GR_MAKE_REFLECTABLE(Ax25Encode, in, out, settings, status);

    detail::Address              _destination{};
    detail::Address              _source{};
    std::vector<detail::Address> _via{};
    std::uint8_t                 _control    = 0x03U;
    bool                         _hasPid     = true;
    bool                         _configured = false;

    std::optional<gr::Refused> checkSettings(const Settings& s) const {
        if (s.destination.value.empty()) {
            return gr::Refused(s.destination, "required");
        }
        if (s.source.value.empty()) {
            return gr::Refused(s.source, "required");
        }
        if (std::expected<detail::Address, gr::Error> parsed = detail::addressFromText(s.destination.value, false); !parsed) {
            return gr::Refused(s.destination, parsed.error().message);
        }
        if (std::expected<detail::Address, gr::Error> parsed = detail::addressFromText(s.source.value, false); !parsed) {
            return gr::Refused(s.source, parsed.error().message);
        }
        if (std::expected<std::vector<detail::Address>, gr::Error> hops = detail::viaFromText(s.via.value); !hops) {
            return gr::Refused(s.via, hops.error().message);
        }
        return {};
    }

    /// @brief Rebuilds the frame's fixed parts from the settings `checkSettings` accepted.
    void applySettings(const Settings& s) {
        std::expected<detail::Address, gr::Error>              destination = detail::addressFromText(s.destination.value, false);
        std::expected<detail::Address, gr::Error>              source      = detail::addressFromText(s.source.value, false);
        std::expected<std::vector<detail::Address>, gr::Error> hops        = detail::viaFromText(s.via.value);
        if (!destination || !source || !hops) {
            this->fail(s.destination, !destination ? destination.error().message : (!source ? source.error().message : hops.error().message));
            return;
        }
        _destination = std::move(*destination);
        _source      = std::move(*source);
        _via         = std::move(*hops);
        _control     = detail::controlOf(s.control_type.value);
        _hasPid      = s.control_type.value == ControlType::ui;
        _configured  = true;
    }

    void stop() {
        std::string report;
        const auto  append = [&report](std::string_view label, std::uint64_t count) {
            if (count > 0ULL) {
                std::format_to(std::back_inserter(report), "{}{}: {}", report.empty() ? "" : ", ", label, count);
            }
        };
        append("records", status.n_records.value);
        append("frame bytes", status.n_frame_bytes.value);
        append("overrides refused", status.n_refused_override.value);
        if (!report.empty()) {
            std::println(stderr, "gr::blocks::ax25::Ax25Encode '{}': {}", this->name, report);
        }
    }

    [[nodiscard]] work::Status processBulk(InputSpanLike auto& inSpan, OutputSpanLike auto& outSpan) {
        if (!_configured) { // inert until destination and source are set
            std::ignore = inSpan.consume(0UZ);
            outSpan.publish(0UZ);
            return work::Status::ERROR;
        }

        std::size_t consumed = 0UZ;
        std::size_t made     = 0UZ;
        for (; consumed < inSpan.size() && made < outSpan.size(); ++consumed) {
            const DataSet<std::uint8_t>& record = inSpan[consumed];
            const property_map*          meta   = record.meta_information.empty() ? nullptr : &record.meta_information[0UZ];

            detail::Address              theirs    = _destination;
            detail::Address              ours      = _source;
            std::vector<detail::Address> path      = _via;
            bool                         asCommand = settings.command.value;
            bool                         asPoll    = settings.poll_final.value;
            gr::Size_t                   asPid     = settings.pid.value;
            bool                         refused   = false;

            if (const std::optional<std::string> text = string(meta, "ax25_destination"); text.has_value()) {
                refused = !overrideAddress(*text, false, "ax25_destination", theirs);
            }
            if (!refused) {
                if (const std::optional<std::string> text = string(meta, "ax25_source"); text.has_value()) {
                    refused = !overrideAddress(*text, false, "ax25_source", ours);
                }
            }
            if (!refused) {
                if (const std::optional<std::string> text = string(meta, "ax25_via"); text.has_value()) {
                    if (std::expected<std::vector<detail::Address>, gr::Error> hops = detail::viaFromText(*text); hops) {
                        path = std::move(*hops);
                    } else {
                        std::println(stderr, "gr::blocks::ax25::Ax25Encode '{}': dropping a record whose ax25_via override {}", this->name, hops.error().message);
                        refused = true;
                    }
                }
            }
            if (!refused) {
                if (const std::optional<bool> flag = boolean(meta, "ax25_command"); flag.has_value()) {
                    asCommand = *flag;
                }
                if (const std::optional<bool> flag = boolean(meta, "ax25_poll_final"); flag.has_value()) {
                    asPoll = *flag;
                }
                if (const std::optional<gr::Size_t> value = number(meta, "ax25_pid"); value.has_value()) {
                    if (*value > detail::kMaxByte) {
                        std::println(stderr, "gr::blocks::ax25::Ax25Encode '{}': dropping a record whose ax25_pid override is {}, which is not a byte", this->name, *value);
                        refused = true;
                    } else {
                        asPid = *value;
                    }
                }
            }
            if (refused) {
                ++status.n_refused_override.value;
                continue;
            }

            DataSet<std::uint8_t> frame;
            frame.signal_values.reserve((2UZ + path.size()) * detail::kSubfieldBytes + 2UZ + record.signal_values.size());
            detail::packAddress(theirs, asCommand, false, frame.signal_values);
            detail::packAddress(ours, !asCommand, path.empty(), frame.signal_values);
            for (std::size_t hop = 0UZ; hop < path.size(); ++hop) {
                detail::packAddress(path[hop], path[hop].repeated, hop + 1UZ == path.size(), frame.signal_values);
            }
            frame.signal_values.push_back(static_cast<std::uint8_t>(_control | (asPoll ? detail::kPollFinalBit : 0U)));
            if (_hasPid) {
                frame.signal_values.push_back(static_cast<std::uint8_t>(asPid));
            }
            frame.signal_values.insert(frame.signal_values.end(), record.signal_values.begin(), record.signal_values.end());

            frame.extents.push_back(static_cast<std::int32_t>(frame.signal_values.size()));
            frame.signal_names.emplace_back(record.signal_names.empty() ? std::string("ax25") : record.signal_names[0UZ]);
            frame.timing_events.resize(1UZ);
            frame.meta_information.resize(1UZ);
            if (meta != nullptr) {
                frame.meta_information[0UZ] = *meta; // the record's metadata passes through, and the block adds no keys
            }

            ++status.n_records.value;
            status.n_frame_bytes.value += frame.signal_values.size();
            outSpan[made] = std::move(frame);
            ++made;
        }

        std::ignore = inSpan.consume(consumed);
        outSpan.publish(made);
        if (made == 0UZ && consumed == 0UZ) {
            return outSpan.size() == 0UZ ? work::Status::INSUFFICIENT_OUTPUT_ITEMS : work::Status::INSUFFICIENT_INPUT_ITEMS;
        }
        return work::Status::OK;
    }

private:
    /// @brief One record's address override, stating the key it failed under and leaving @p target alone when it did.
    [[nodiscard]] bool overrideAddress(const std::string& text, bool repeater, std::string_view key, detail::Address& target) {
        std::expected<detail::Address, gr::Error> parsed = detail::addressFromText(text, repeater);
        if (!parsed) {
            std::println(stderr, "gr::blocks::ax25::Ax25Encode '{}': dropping a record whose {} override {}", this->name, key, parsed.error().message);
            return false;
        }
        target = std::move(*parsed);
        return true;
    }

    [[nodiscard]] static std::optional<std::string> string(const property_map* map, const char* key) {
        if (map == nullptr) {
            return std::nullopt;
        }
        const auto entry = map->find(property_map::key_type(key));
        return entry == map->end() ? std::nullopt : std::optional<std::string>(entry->second.value_or(std::string{}));
    }

    [[nodiscard]] static std::optional<bool> boolean(const property_map* map, const char* key) {
        if (map == nullptr) {
            return std::nullopt;
        }
        const auto entry = map->find(property_map::key_type(key));
        return entry == map->end() ? std::nullopt : std::optional<bool>(entry->second.value_or(false));
    }

    /// @brief A numeric override. A key holding something that is not a number reads back out of range and is refused.
    [[nodiscard]] static std::optional<gr::Size_t> number(const property_map* map, const char* key) {
        if (map == nullptr) {
            return std::nullopt;
        }
        const auto entry = map->find(property_map::key_type(key));
        return entry == map->end() ? std::nullopt : std::optional<gr::Size_t>(entry->second.value_or(gr::Size_t{0x100U}));
    }
};

GR_REGISTER_BLOCK(gr::blocks::ax25::Ax25AddressFilter)

/*!
@brief Routes a decoded AX.25 frame to `ok` or `fail` by the address keys in its metadata.

The block reads the `ax25_destination`, `ax25_source` and `ax25_via` keys that `Ax25Decode` writes. It does not parse
the frame's bytes. `direction` selects the key that `address` is compared against. It takes `"destination"`,
`"source"` or `"either"`. It is required and has no default, because addressed-to and heard-from are different
streams. `address` is `CALL` or `CALL-N`. Without an SSID it matches any SSID. With one it matches that SSID exactly.

A non-empty `digipeater` gives a frame a second way to match. The block checks it only when `address` did not match.
It matches when `ax25_via` names that hop with the trailing `*`. `Ax25Decode` writes the `*` for a hop whose H bit is
set. `digipeater` follows the `address` grammar. The `*` belongs to the frame, and a `*` in the setting is refused.
Both settings are refused when set outside the grammar. A misspelled callsign is then an error at
configuration time. It does not become a filter that never matches.

A record that lacks every key `direction` names goes to `fail` and is counted in `n_missing_key`. The block does not
try the digipeater path for it. Under `"either"` both keys must be absent. A record with one key present that does
not match is an ordinary failure. A key of the wrong type reads as absent. The block writes no metadata on either
port. The frame's keys are identical on both outputs, and the output port already shows whether the record matched.

`fail` is `gr::Optional`. When `fail` is connected, it bounds the loop as `ok` does. A refused record that finds no
room on `fail` stays in the input buffer for the next call. When `fail` is unconnected, the block drops a refused
record and counts it in `n_failed`.
*/
struct Ax25AddressFilter : Block<Ax25AddressFilter> {
    using Description = Doc<"Routes a decoded AX.25 frame to 'ok' or 'fail' by 'address', 'direction' and an optional 'digipeater' hop. It reads only ax25_destination, ax25_source and ax25_via">;

    PortIn<DataSet<std::uint8_t>, Async>            in;
    PortOut<DataSet<std::uint8_t>, Async>           ok;
    PortOut<DataSet<std::uint8_t>, Async, Optional> fail;

    struct Settings {
        Annotated<std::string, Doc<"callsign, 'CALL' matching any SSID or 'CALL-N' matching one">, Visible>     address{};
        Annotated<AddressDirection, Doc<"address key, 'destination', 'source' or 'either'">, Visible>           direction = AddressDirection::unset;
        Annotated<std::string, Doc<"repeater callsign that also matches when marked '*' in ax25_via">, Visible> digipeater{};

        GR_MAKE_REFLECTABLE(Settings, address, direction, digipeater);
    } settings;

    struct Status {
        Annotated<std::uint64_t, Doc<"records published on ok">>                           n_records     = 0U;
        Annotated<std::uint64_t, Doc<"records refused, routed to fail or dropped">>        n_failed      = 0U;
        Annotated<std::uint64_t, Doc<"refused records missing every key direction names">> n_missing_key = 0U;

        GR_MAKE_REFLECTABLE(Status, n_records, n_failed, n_missing_key);
    } status;

    GR_MAKE_REFLECTABLE(Ax25AddressFilter, in, ok, fail, settings, status);

    detail::Address _address{};
    bool            _hasSsid = false;
    detail::Address _digipeater{};
    bool            _digipeaterHasSsid = false;
    bool            _configured        = false;

    std::optional<gr::Refused> checkSettings(const Settings& s) const {
        if (s.address.value.empty()) {
            return gr::Refused(s.address, "required");
        }
        if (s.direction.value == AddressDirection::unset) {
            return gr::Refused(s.direction, "required");
        }
        if (std::expected<detail::Address, gr::Error> parsed = detail::addressFromText(s.address.value, false); !parsed) {
            return gr::Refused(s.address, parsed.error().message);
        }
        // the setting names a hop without the '*' marker, as `address` names an address
        if (std::expected<detail::Address, gr::Error> parsed = detail::addressFromText(s.digipeater.value, false); !s.digipeater.value.empty() && !parsed) {
            return gr::Refused(s.digipeater, parsed.error().message);
        }
        return {};
    }

    /// @brief Rebuilds the parsed addresses from the settings `checkSettings` accepted.
    void applySettings(const Settings& s) {
        std::expected<detail::Address, gr::Error> address = detail::addressFromText(s.address.value, false);
        if (!address) {
            Block<Ax25AddressFilter>::fail(s.address, address.error().message); // the port `fail` hides the name
            return;
        }
        detail::Address digipeater{};
        if (!s.digipeater.value.empty()) {
            std::expected<detail::Address, gr::Error> parsed = detail::addressFromText(s.digipeater.value, false);
            if (!parsed) {
                Block<Ax25AddressFilter>::fail(s.digipeater, parsed.error().message);
                return;
            }
            digipeater = std::move(*parsed);
        }
        _address           = std::move(*address);
        _hasSsid           = s.address.value.find('-') != std::string::npos;
        _digipeater        = std::move(digipeater);
        _digipeaterHasSsid = s.digipeater.value.find('-') != std::string::npos;
        _configured        = true;
    }

    void stop() {
        std::string report;
        const auto  append = [&report](std::string_view label, std::uint64_t count) {
            if (count > 0ULL) {
                std::format_to(std::back_inserter(report), "{}{}: {}", report.empty() ? "" : ", ", label, count);
            }
        };
        append("records", status.n_records.value);
        append("failed", status.n_failed.value);
        append("missing key", status.n_missing_key.value);
        if (!report.empty()) {
            std::println(stderr, "gr::blocks::ax25::Ax25AddressFilter '{}': {}", this->name, report);
        }
    }

    [[nodiscard]] work::Status processBulk(InputSpanLike auto& inSpan, OutputSpanLike auto& okSpan, OutputSpanLike auto& failSpan) {
        if (!_configured) { // inert until address and direction are set
            std::ignore = inSpan.consume(0UZ);
            okSpan.publish(0UZ);
            failSpan.publish(0UZ);
            return work::Status::ERROR;
        }

        std::size_t consumed = 0UZ;
        std::size_t made     = 0UZ;
        std::size_t refused  = 0UZ;
        // A connected `fail` bounds the loop as `ok` does. A refused record with no room on `fail` waits in the input
        // buffer for the next call. Counting it and writing it nowhere would lose it.
        const std::size_t failRoom = failSpan.isConnected ? failSpan.size() : std::numeric_limits<std::size_t>::max();
        for (; consumed < inSpan.size() && made < okSpan.size() && refused < failRoom; ++consumed) {
            const DataSet<std::uint8_t>& record = inSpan[consumed];
            const property_map*          meta   = record.meta_information.empty() ? nullptr : &record.meta_information[0UZ];

            const Verdict verdict = classify(meta);
            if (verdict == Verdict::Matched) {
                ++status.n_records.value;
                okSpan[made] = record;
                ++made;
                continue;
            }
            ++status.n_failed.value;
            if (verdict == Verdict::MissingKey) {
                ++status.n_missing_key.value;
            }
            if (failSpan.isConnected) {
                failSpan[refused] = record;
                ++refused;
            }
        }

        std::ignore = inSpan.consume(consumed);
        okSpan.publish(made);
        failSpan.publish(refused);
        if (made == 0UZ && refused == 0UZ && consumed == 0UZ) {
            const bool noRoom = okSpan.size() == 0UZ || (failSpan.isConnected && failSpan.size() == 0UZ);
            return noRoom ? work::Status::INSUFFICIENT_OUTPUT_ITEMS : work::Status::INSUFFICIENT_INPUT_ITEMS;
        }
        return work::Status::OK;
    }

private:
    enum class Verdict : std::uint8_t { Matched, Failed, MissingKey };

    /// @brief @p key read as a string, an absent or wrongly typed key reading back as no value at all.
    [[nodiscard]] static std::optional<std::string> stringKey(const property_map* map, const char* key) {
        if (map == nullptr) {
            return std::nullopt;
        }
        const auto entry = map->find(property_map::key_type(key));
        if (entry == map->end()) {
            return std::nullopt;
        }
        const std::pmr::string* value = entry->second.get_if<std::pmr::string>();
        return value == nullptr ? std::nullopt : std::optional<std::string>(std::string(value->begin(), value->end()));
    }

    /// @brief Whether @p text parses as the address that `address` names, under its SSID rule.
    [[nodiscard]] bool addressMatches(const std::string& text) const {
        const std::expected<detail::Address, gr::Error> parsed = detail::addressFromText(text, false);
        if (!parsed) {
            return false; // a value the grammar refuses matches nothing
        }
        if (parsed->call != _address.call) {
            return false;
        }
        return !_hasSsid || parsed->ssid == _address.ssid;
    }

    /// @brief Whether `digipeater` names a hop present in @p via with its repeated ('*') marker.
    [[nodiscard]] bool digipeaterMatches(const std::string& via) const {
        if (settings.digipeater.value.empty()) {
            return false;
        }
        for (std::size_t at = 0UZ; at <= via.size();) {
            const std::size_t      comma = via.find(',', at);
            const std::string_view hop   = comma == std::string::npos ? std::string_view(via).substr(at) : std::string_view(via).substr(at, comma - at);
            // a hop the grammar does not accept names no repeater, and the hops beside it still do
            const std::expected<detail::Address, gr::Error> parsed = detail::addressFromText(hop, true);
            if (parsed && parsed->repeated && parsed->call == _digipeater.call && (!_digipeaterHasSsid || parsed->ssid == _digipeater.ssid)) {
                return true;
            }
            if (comma == std::string::npos) {
                break;
            }
            at = comma + 1UZ;
        }
        return false;
    }

    /// @brief Classifies one record as matched, failed, or missing the keys `direction` names.
    [[nodiscard]] Verdict classify(const property_map* meta) const {
        const AddressDirection direction        = settings.direction.value;
        const bool             checkDestination = direction == AddressDirection::destination || direction == AddressDirection::either;
        const bool             checkSource      = direction == AddressDirection::source || direction == AddressDirection::either;

        const std::optional<std::string> destination = checkDestination ? stringKey(meta, "ax25_destination") : std::nullopt;
        const std::optional<std::string> source      = checkSource ? stringKey(meta, "ax25_source") : std::nullopt;

        if (!destination.has_value() && !source.has_value()) {
            return Verdict::MissingKey;
        }
        if ((destination.has_value() && addressMatches(*destination)) || (source.has_value() && addressMatches(*source))) {
            return Verdict::Matched;
        }
        if (digipeaterMatches(stringKey(meta, "ax25_via").value_or(std::string{}))) {
            return Verdict::Matched;
        }
        return Verdict::Failed;
    }
};

} // namespace gr::blocks::ax25

#endif // GNURADIO_AX25_AX25_HPP
