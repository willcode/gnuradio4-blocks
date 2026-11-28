#ifndef GNURADIO_FEC_POLAR_BLOCKS_HPP
#define GNURADIO_FEC_POLAR_BLOCKS_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gnuradio-4.0/Block.hpp>
#include <gnuradio-4.0/BlockRegistry.hpp>
#include <gnuradio-4.0/DataSet.hpp>
#include <gnuradio-4.0/Port.hpp>
#include <gnuradio-4.0/annotated.hpp>

#include <gnuradio-4.0/fec/Aff3ctWall.hpp>

/**
 * @brief Record blocks over AFF3CT's Polar family.
 *
 * A Polar code has `n` coded bits, a power of two, and carries `k` bits. `frozen_construction`
 * selects the channels that carry no data. `ga` evaluates the Gaussian approximation at
 * `design_snr_db`. `5g` takes the reliability sequence AFF3CT ships. `PolarEncode` takes
 * `DataSet<std::uint8_t>` records of payload bits and publishes the codeword bits, one item per bit.
 * `PolarDecode` takes `DataSet<float>` records of soft values and publishes the payload bits. A
 * record holds a whole number of frames. `nRecordsRefused` counts each record of another length,
 * which the block drops.
 *
 * A nonzero `crc_width` puts a CRC of that width in each frame. `gr::digital::Crc` computes it
 * under the `crc_*` settings. A frame then carries `k - crc_width` payload bits, which must be a
 * whole number of bytes. A soft value is a log-likelihood ratio, and a positive value carries a
 * one.
 *
 * A settings change that names a construction the adapter cannot build is refused. The block keeps
 * the construction it had. An encode or decode the adapter fails ends the run with its error.
 */
namespace gr::blocks::fec {

namespace detail {

/// The decoder the encode side names to the adapter: it runs none, and takes the aided form only where a signature
/// is set, since the aided form makes the adapter append one.
template<typename TSettings>
[[nodiscard]] std::string polarEncodeDecoder(const TSettings& s) {
    return s.crc_width.value == 0U ? std::string("sc") : std::string("ca_scl");
}

/// Why the settings of a Polar block name no code under `decoder`, or nothing when they name one. The adapter's own
/// construction can still refuse, for a sequence file the release lacks.
template<typename TSettings>
[[nodiscard]] std::optional<gr::Refused> polarRefusal(const TSettings& s, std::string_view decoder, std::size_t listSize) {
    const std::size_t n = s.n.value;
    const std::size_t k = s.k.value;
    if (n == 0UZ || (n & (n - 1UZ)) != 0UZ) {
        return gr::Refused(s.n, std::format("not a power of 2: {}", n));
    }
    if (k == 0UZ || k >= n) {
        return gr::Refused(s.k, std::format("out of range [1, {}]: {}", n - 1UZ, k));
    }
    if (s.frozen_construction.value != "ga" && s.frozen_construction.value != "5g") {
        return gr::Refused(s.frozen_construction, std::format("not one of: ga, 5g: '{}'", s.frozen_construction.value));
    }
    if (decoder != "sc" && decoder != "scl" && decoder != "ca_scl") {
        return gr::Refused("decoder", std::format("not one of: sc, scl, ca_scl: '{}'", decoder));
    }
    const bool        aided = decoder == "ca_scl";
    const std::size_t width = s.crc_width.value;
    if (aided && width == 0UZ) {
        return gr::Refused(s.crc_width, "0 under decoder ca_scl, which needs a CRC to choose a surviving path");
    }
    if (!aided && width != 0UZ) {
        return gr::Refused(s.crc_width, std::format("set under decoder '{}', where only ca_scl uses a CRC: {}", decoder, width));
    }
    if (width >= k) {
        return gr::Refused(s.crc_width, std::format("leaves no payload inside k {}: {}", k, width));
    }
    if (aided && (k - width) % 8UZ != 0UZ) {
        return gr::Refused(s.crc_width, std::format("leaves a payload of {} bits, not whole bytes for the CRC kernel: {}", k - width, width));
    }
    if ((decoder == "scl" || aided) && listSize == 0UZ) {
        return gr::Refused("list_size", "0 under a list decoder");
    }
    if ((decoder == "scl" || aided) && (listSize & (listSize - 1UZ)) != 0UZ) {
        return gr::Refused("list_size", std::format("not a power of 2: {}", listSize));
    }
    return std::nullopt;
}

/// The adapter's configuration of a Polar block's settings under `decoder`.
template<typename TSettings>
[[nodiscard]] wall::PolarSettings polarCode(const TSettings& s, std::string_view decoder, std::size_t listSize) {
    wall::PolarSettings code;
    code.n                  = static_cast<std::size_t>(s.n.value);
    code.k                  = static_cast<std::size_t>(s.k.value);
    code.frozenConstruction = s.frozen_construction.value;
    code.designSnrDb        = s.design_snr_db.value;
    code.decoder            = std::string(decoder);
    code.listSize           = listSize;
    code.crcWidth           = static_cast<std::size_t>(s.crc_width.value);
    code.crcPolynomial      = s.crc_poly.value;
    code.crcInitialValue    = s.crc_initial_value.value;
    code.crcFinalXor        = s.crc_final_xor.value;
    code.crcInputReflected  = s.crc_input_reflected.value;
    code.crcResultReflected = s.crc_result_reflected.value;
    return code;
}

} // namespace detail

GR_REGISTER_BLOCK(gr::blocks::fec::PolarEncode)

/*!
@brief Encodes payload records into Polar codeword records and appends the CRC when one is set.

Each frame of `k - crc_width` payload bits gains its CRC and becomes one `n`-bit codeword. With
`crc_width` zero the payload is all `k` bits. The input record's metadata passes through.
*/
struct PolarEncode : Block<PolarEncode> {
    using Description = Doc<"Encodes payload records into Polar codeword records under the construction the 'n', 'k' and 'frozen_construction' settings name, with the CRC appended when one is set">;

    PortIn<DataSet<std::uint8_t>, Async>  in;
    PortOut<DataSet<std::uint8_t>, Async> out;

    struct Settings {
        Annotated<gr::Size_t, Doc<"codeword bits, a power of two">, Visible>                             n                    = 0U;
        Annotated<gr::Size_t, Doc<"payload bits per frame, with the CRC">, Visible>                      k                    = 0U;
        Annotated<std::string, Doc<"'ga' (Gaussian approximation at design_snr_db) or '5g'">, Visible>   frozen_construction  = std::string("ga");
        Annotated<double, Unit<"dB">, Doc<"Eb/N0 where 'ga' freezes the channels">>                      design_snr_db        = 2.5;
        Annotated<gr::Size_t, Unit<"bit">, Doc<"appended signature bits, 0 disabling the CRC">, Visible> crc_width            = 0U;
        Annotated<std::uint64_t, Doc<"generator polynomial, MSB-first, x^w omitted">>                    crc_poly             = 0ULL;
        Annotated<std::uint64_t, Doc<"seed, in the unreflected domain">>                                 crc_initial_value    = 0ULL;
        Annotated<std::uint64_t, Doc<"XORed into the result last">>                                      crc_final_xor        = 0ULL;
        Annotated<bool, Doc<"each message byte enters LSB first">>                                       crc_input_reflected  = false;
        Annotated<bool, Doc<"the register is bit-reversed before crc_final_xor">>                        crc_result_reflected = false;

        GR_MAKE_REFLECTABLE(Settings, n, k, frozen_construction, design_snr_db, crc_width, crc_poly, crc_initial_value, crc_final_xor, crc_input_reflected, crc_result_reflected);
    } settings;

    GR_MAKE_REFLECTABLE(PolarEncode, in, out, settings);

    std::optional<wall::PolarCodec> _codec{};
    bool                            _configured = false;

    // Plain members, reported once at stop().
    std::uint64_t nRecords        = 0ULL; ///< records written to `out`
    std::uint64_t nFrames         = 0ULL; ///< codewords those records carry
    std::uint64_t nRecordsRefused = 0ULL; ///< records of any other length

    std::optional<gr::Refused> checkSettings(const Settings& s) const { return detail::polarRefusal(s, detail::polarEncodeDecoder(s), 1UZ); }

    void applySettings(const Settings& s) {
        std::expected<wall::PolarCodec, gr::Error> made = wall::PolarCodec::make(detail::polarCode(s, detail::polarEncodeDecoder(s), 1UZ));
        if (!made) {
            this->fail(s.frozen_construction, made.error().message);
            return;
        }
        _codec      = std::move(*made);
        _configured = true;
    }

    void stop() {
        const std::array<std::pair<std::string_view, std::uint64_t>, 3UZ> counters{{{"records", nRecords}, {"frames", nFrames}, {"records refused", nRecordsRefused}}};
        detail::report("gr::blocks::fec::PolarEncode", this->name, counters);
    }

    [[nodiscard]] work::Status processBulk(InputSpanLike auto& inSpan, OutputSpanLike auto& outSpan) {
        if (!_configured) { // inert until the settings name a construction
            std::ignore = inSpan.consume(0UZ);
            outSpan.publish(0UZ);
            return work::Status::ERROR;
        }
        const std::size_t payload = _codec->payloadBits();
        const std::size_t coded   = _codec->codedBits();

        std::size_t consumed = 0UZ;
        std::size_t made     = 0UZ;
        for (; consumed < inSpan.size() && made < outSpan.size(); ++consumed) {
            const DataSet<std::uint8_t>& record = inSpan[consumed];
            const std::size_t            bits   = record.signal_values.size();
            if (bits == 0UZ || bits % payload != 0UZ) {
                ++nRecordsRefused;
                continue;
            }
            const std::size_t frames = bits / payload;

            DataSet<std::uint8_t> word;
            word.signal_values.resize(frames * coded);
            for (std::size_t f = 0UZ; f < frames; ++f) {
                if (std::expected<void, gr::Error> encoded = _codec->encode(std::span<const std::uint8_t>(record.signal_values).subspan(f * payload, payload), std::span<std::uint8_t>(word.signal_values).subspan(f * coded, coded)); !encoded) {
                    this->emitErrorMessage("processBulk", encoded.error());
                    return work::Status::ERROR;
                }
            }
            detail::carry(word, record);

            ++nRecords;
            nFrames += frames;
            outSpan[made] = std::move(word);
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

GR_REGISTER_BLOCK(gr::blocks::fec::PolarDecode)

/*!
@brief Decodes soft Polar codeword records into payload records, with the account and CRC verdict in metadata.

Each frame of `n` soft values yields `k - crc_width` payload bits. `decoder` selects 'sc',
successive cancellation, 'scl', its list form over `list_size` paths, or 'ca_scl', the list form
that keeps a path whose CRC checks. 'ca_scl' takes a nonzero `crc_width`, and the other two take
zero. The list forms run AFF3CT's naive implementations. The fast ones fail at the pinned release.

The block adds its account to the record's metadata. `corrected_errors` gains the number of coded
bits that differ between the received frame and the re-encoded decode. Under 'ca_scl' alone,
`uncorrectable_errors` gains the frames where no path checks. The block then delivers the payload
of the best path.
*/
struct PolarDecode : Block<PolarDecode> {
    using Description = Doc<"Decodes soft Polar codeword records into payload records and accumulates the channel's account and the CRC verdict in metadata">;

    PortIn<DataSet<float>, Async>         in;
    PortOut<DataSet<std::uint8_t>, Async> out;

    struct Settings {
        Annotated<gr::Size_t, Doc<"codeword bits, a power of two">, Visible>                    n                    = 0U;
        Annotated<gr::Size_t, Doc<"decoded bits per frame, with the CRC">, Visible>             k                    = 0U;
        Annotated<std::string, Doc<"the encoder's construction, 'ga' or '5g'">, Visible>        frozen_construction  = std::string("ga");
        Annotated<double, Unit<"dB">, Doc<"design point of the 'ga' construction">>             design_snr_db        = 2.5;
        Annotated<std::string, Doc<"'sc', 'scl' or 'ca_scl'">, Visible>                         decoder              = std::string("sc");
        Annotated<gr::Size_t, Doc<"paths a list decoder carries">, Visible>                     list_size            = 8U;
        Annotated<gr::Size_t, Unit<"bit">, Doc<"signature bits the encoder appended">, Visible> crc_width            = 0U;
        Annotated<std::uint64_t, Doc<"generator polynomial, MSB-first, x^w omitted">>           crc_poly             = 0ULL;
        Annotated<std::uint64_t, Doc<"seed, in the unreflected domain">>                        crc_initial_value    = 0ULL;
        Annotated<std::uint64_t, Doc<"XORed into the result last">>                             crc_final_xor        = 0ULL;
        Annotated<bool, Doc<"each message byte enters LSB first">>                              crc_input_reflected  = false;
        Annotated<bool, Doc<"the register is bit-reversed before crc_final_xor">>               crc_result_reflected = false;

        GR_MAKE_REFLECTABLE(Settings, n, k, frozen_construction, design_snr_db, decoder, list_size, crc_width, crc_poly, crc_initial_value, crc_final_xor, crc_input_reflected, crc_result_reflected);
    } settings;

    GR_MAKE_REFLECTABLE(PolarDecode, in, out, settings);

    std::optional<wall::PolarCodec> _codec{};
    bool                            _configured = false;

    // Plain members, reported once at stop().
    std::uint64_t nRecords             = 0ULL; ///< records written to `out`
    std::uint64_t nFrames              = 0ULL; ///< codewords those records carried
    std::uint64_t nRecordsRefused      = 0ULL; ///< records of any other length
    std::uint64_t nCorrectedErrors     = 0ULL; ///< coded bits between the frames received and the frames decoded
    std::uint64_t nUncorrectableFrames = 0ULL; ///< frames whose delivered payload failed the CRC

    std::optional<gr::Refused> checkSettings(const Settings& s) const { return detail::polarRefusal(s, s.decoder.value, static_cast<std::size_t>(s.list_size.value)); }

    void applySettings(const Settings& s) {
        std::expected<wall::PolarCodec, gr::Error> made = wall::PolarCodec::make(detail::polarCode(s, s.decoder.value, static_cast<std::size_t>(s.list_size.value)));
        if (!made) {
            this->fail(s.frozen_construction, made.error().message);
            return;
        }
        _codec      = std::move(*made);
        _configured = true;
    }

    void stop() {
        const std::array<std::pair<std::string_view, std::uint64_t>, 5UZ> counters{{{"records", nRecords}, {"frames", nFrames}, {"records refused", nRecordsRefused}, //
            {"corrected errors", nCorrectedErrors}, {"uncorrectable frames", nUncorrectableFrames}}};
        detail::report("gr::blocks::fec::PolarDecode", this->name, counters);
    }

    [[nodiscard]] work::Status processBulk(InputSpanLike auto& inSpan, OutputSpanLike auto& outSpan) {
        if (!_configured) { // inert until the settings name a construction
            std::ignore = inSpan.consume(0UZ);
            outSpan.publish(0UZ);
            return work::Status::ERROR;
        }
        const std::size_t payload = _codec->payloadBits();
        const std::size_t coded   = _codec->codedBits();
        const bool        aided   = settings.crc_width.value != 0U;

        std::size_t consumed = 0UZ;
        std::size_t made     = 0UZ;
        for (; consumed < inSpan.size() && made < outSpan.size(); ++consumed) {
            const DataSet<float>& record = inSpan[consumed];
            const std::size_t     values = record.signal_values.size();
            if (values == 0UZ || values % coded != 0UZ) {
                ++nRecordsRefused;
                continue;
            }
            const std::size_t frames = values / coded;

            DataSet<std::uint8_t> info;
            info.signal_values.resize(frames * payload);
            gr::Size_t corrected     = 0U;
            gr::Size_t uncorrectable = 0U;
            for (std::size_t f = 0UZ; f < frames; ++f) {
                const std::expected<wall::DecodeReport, gr::Error> report = _codec->decode(std::span<const float>(record.signal_values).subspan(f * coded, coded), std::span<std::uint8_t>(info.signal_values).subspan(f * payload, payload));
                if (!report) {
                    this->emitErrorMessage("processBulk", report.error());
                    return work::Status::ERROR;
                }
                corrected += static_cast<gr::Size_t>(report->correctedErrors);
                uncorrectable += report->refused ? 1U : 0U;
            }
            detail::carry(info, record);

            property_map& map       = info.meta_information[0UZ];
            map["corrected_errors"] = gr::Size_t{detail::metaOr<gr::Size_t>(map, "corrected_errors", 0U) + corrected};
            if (aided) { // without a CRC no frame is refused, and the key is left out
                map["uncorrectable_errors"] = gr::Size_t{detail::metaOr<gr::Size_t>(map, "uncorrectable_errors", 0U) + uncorrectable};
            }

            ++nRecords;
            nFrames += frames;
            nCorrectedErrors += corrected;
            nUncorrectableFrames += uncorrectable;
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

} // namespace gr::blocks::fec

#endif // GNURADIO_FEC_POLAR_BLOCKS_HPP
