#ifndef GNURADIO_FEC_LDPC_BLOCKS_HPP
#define GNURADIO_FEC_LDPC_BLOCKS_HPP

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gnuradio-4.0/Block.hpp>
#include <gnuradio-4.0/BlockRegistry.hpp>
#include <gnuradio-4.0/DataSet.hpp>
#include <gnuradio-4.0/Port.hpp>
#include <gnuradio-4.0/annotated.hpp>

#include <gnuradio-4.0/fec/Aff3ctWall.hpp>

/**
 * @brief Record blocks over AFF3CT's LDPC family.
 *
 * The code is a parity-check matrix, and `k` and `n` follow from it. `standard` names one of the
 * matrices AFF3CT ships, or `alist_path` names a matrix in an alist file. Exactly one of the two is
 * set, and neither has a default. `LdpcEncode` takes `DataSet<std::uint8_t>` records of information
 * bits and publishes coded bits, one item per bit. `LdpcDecode` takes `DataSet<float>` records of
 * log-likelihood ratios and publishes the information bits. A positive value carries a one, the
 * magnitude is confidence, and zero is an erasure. A hard-decision receiver presents its bits as
 * saturated values of that sign.
 *
 * A record holds a whole number of frames, of `k` bits into the encoder and of `n` values into the
 * decoder. A record of another length is dropped and counted in `nRecordsRefused`.
 *
 * A settings change that names a code the adapter cannot build is refused, and the block keeps the
 * code it had. A failed encode or decode ends the run with the adapter's error.
 */
namespace gr::blocks::fec {

namespace detail {

/// Why the settings of an LDPC block name no matrix, or nothing when they name one.
template<typename TSettings>
[[nodiscard]] std::optional<gr::Refused> ldpcMatrixRefusal(const TSettings& s) {
    if (!s.standard->empty() && !s.alist_path->empty()) {
        return gr::Refused(s.alist_path, std::format("set beside standard '{}', and a code is one matrix: '{}'", s.standard.value, s.alist_path.value));
    }
    if (s.standard->empty() && s.alist_path->empty()) {
        return gr::Refused(s.standard, "required, or alist_path");
    }
    if (!s.standard->empty()) {
        const std::vector<std::string> names = wall::ldpcStandards();
        if (std::ranges::find(names, s.standard.value) == names.end()) {
            std::string list;
            for (const std::string& name : names) {
                list += list.empty() ? name : ", " + name;
            }
            return gr::Refused(s.standard, std::format("not one of: {}: '{}'", list, s.standard.value));
        }
    }
    return std::nullopt;
}

} // namespace detail

GR_REGISTER_BLOCK(gr::blocks::fec::LdpcEncode)

/*!
@brief Encodes information-bit records into LDPC codeword records.

Each frame of `k` information bits becomes one `n`-bit codeword. Metadata passes through
unchanged. The block derives the generator matrix from the parity-check matrix once per
configuration, the costly step of an LDPC encoder.
*/
struct LdpcEncode : Block<LdpcEncode> {
    using Description = Doc<"Encodes information-bit records into LDPC codeword records under the matrix the 'standard' or 'alist_path' setting names">;

    PortIn<DataSet<std::uint8_t>, Async>  in;
    PortOut<DataSet<std::uint8_t>, Async> out;

    struct Settings {
        Annotated<std::string, Doc<"name of a parity-check matrix the pinned AFF3CT release ships">, Visible> standard{};
        Annotated<std::string, Doc<"path of a parity-check matrix in alist form">, Visible>                   alist_path{};

        GR_MAKE_REFLECTABLE(Settings, standard, alist_path);
    } settings;

    GR_MAKE_REFLECTABLE(LdpcEncode, in, out, settings);

    std::optional<wall::LdpcCodec> _codec{};
    bool                           _configured = false;

    // Counters, reported once at stop().
    std::uint64_t nRecords        = 0ULL; ///< records published on `out`
    std::uint64_t nFrames         = 0ULL; ///< codewords those records carry
    std::uint64_t nRecordsRefused = 0ULL; ///< records whose length was not a whole number of frames

    std::optional<gr::Refused> checkSettings(const Settings& s) const { return detail::ldpcMatrixRefusal(s); }

    void applySettings(const Settings& s) {
        wall::LdpcSettings code;
        code.standard  = s.standard.value;
        code.alistPath = s.alist_path.value;
        // The encode side runs no decoder, and the adapter is given its cheapest schedule.
        code.decoder    = std::string("min_sum");
        code.iterations = 1UZ;

        std::expected<wall::LdpcCodec, gr::Error> made = wall::LdpcCodec::make(code);
        if (!made) {
            if (s.alist_path->empty()) {
                this->fail(s.standard, made.error().message);
            } else {
                this->fail(s.alist_path, made.error().message);
            }
            return;
        }
        _codec      = std::move(*made);
        _configured = true;
    }

    void stop() {
        const std::array<std::pair<std::string_view, std::uint64_t>, 3UZ> counters{{{"records", nRecords}, {"frames", nFrames}, {"records refused", nRecordsRefused}}};
        detail::report("gr::blocks::fec::LdpcEncode", this->name, counters);
    }

    [[nodiscard]] work::Status processBulk(InputSpanLike auto& inSpan, OutputSpanLike auto& outSpan) {
        if (!_configured) { // inert until the settings name a matrix
            std::ignore = inSpan.consume(0UZ);
            outSpan.publish(0UZ);
            return work::Status::ERROR;
        }
        const std::size_t k = _codec->payloadBits();
        const std::size_t n = _codec->codedBits();

        std::size_t consumed = 0UZ;
        std::size_t made     = 0UZ;
        for (; consumed < inSpan.size() && made < outSpan.size(); ++consumed) {
            const DataSet<std::uint8_t>& record = inSpan[consumed];
            const std::size_t            bits   = record.signal_values.size();
            if (bits == 0UZ || bits % k != 0UZ) {
                ++nRecordsRefused;
                continue;
            }
            const std::size_t frames = bits / k;

            DataSet<std::uint8_t> coded;
            coded.signal_values.resize(frames * n);
            for (std::size_t f = 0UZ; f < frames; ++f) {
                if (std::expected<void, gr::Error> encoded = _codec->encode(std::span<const std::uint8_t>(record.signal_values).subspan(f * k, k), std::span<std::uint8_t>(coded.signal_values).subspan(f * n, n)); !encoded) {
                    this->emitErrorMessage("processBulk", encoded.error());
                    return work::Status::ERROR;
                }
            }
            detail::carry(coded, record);

            ++nRecords;
            nFrames += frames;
            outSpan[made] = std::move(coded);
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

GR_REGISTER_BLOCK(gr::blocks::fec::LdpcDecode)

/*!
@brief Decodes soft LDPC codeword records into information-bit records, with the account and verdict in metadata.

Each frame of `n` values yields `k` information bits. `decoder` selects the belief-propagation
rule, and `normalization` scales each check message under 'normalized_min_sum'. A decode runs at
most `n_iterations` iterations. With `early_exit` it stops at the first whose syndrome checks.

The verdict travels with the record. `corrected_errors` gains the coded bits where the received
frame and the frame re-encoded from the decode differ. `uncorrectable_errors` gains the count of
frames whose syndrome still failed after the last iteration, and the block delivers its estimate
of those frames too. Each count is added to the value the key already held. Every other key passes
through unchanged, and a record without a metadata map gains one.
*/
struct LdpcDecode : Block<LdpcDecode> {
    using Description = Doc<"Decodes soft LDPC codeword records into information-bit records and accumulates the channel's account and the syndrome's verdict in metadata">;

    PortIn<DataSet<float>, Async>         in;
    PortOut<DataSet<std::uint8_t>, Async> out;

    struct Settings {
        Annotated<std::string, Doc<"matrix by its name in the pinned AFF3CT release">, Visible>                           standard{};
        Annotated<std::string, Doc<"matrix as an alist file at this path">, Visible>                                      alist_path{};
        Annotated<std::string, Doc<"'bp_flooding', 'bp_horizontal_layered', 'min_sum' or 'normalized_min_sum'">, Visible> decoder       = std::string("normalized_min_sum");
        Annotated<float, Doc<"the factor the normalized min-sum rule scales a check message by">>                         normalization = 0.75F;
        Annotated<gr::Size_t, Doc<"belief propagation iterations before the decode gives up">, Visible, Limits<Min<1U>>>  n_iterations  = 50U;
        Annotated<bool, Doc<"stop at the first iteration whose syndrome checks">>                                         early_exit    = true;

        GR_MAKE_REFLECTABLE(Settings, standard, alist_path, decoder, normalization, n_iterations, early_exit);
    } settings;

    GR_MAKE_REFLECTABLE(LdpcDecode, in, out, settings);

    std::optional<wall::LdpcCodec> _codec{};
    bool                           _configured = false;

    // Counters, reported once at stop().
    std::uint64_t nRecords             = 0ULL; ///< records published on `out`
    std::uint64_t nFrames              = 0ULL; ///< codewords those records carried
    std::uint64_t nRecordsRefused      = 0ULL; ///< records whose length was not a whole number of frames
    std::uint64_t nCorrectedErrors     = 0ULL; ///< coded bits between the frames received and the frames decoded
    std::uint64_t nUncorrectableFrames = 0ULL; ///< frames whose syndrome still failed after the last iteration

    std::optional<gr::Refused> checkSettings(const Settings& s) const {
        if (std::optional<gr::Refused> refused = detail::ldpcMatrixRefusal(s)) {
            return refused;
        }
        if (s.decoder.value != "bp_flooding" && s.decoder.value != "bp_horizontal_layered" && s.decoder.value != "min_sum" && s.decoder.value != "normalized_min_sum") {
            return gr::Refused(s.decoder, std::format("not one of: bp_flooding, bp_horizontal_layered, min_sum, normalized_min_sum: '{}'", s.decoder.value));
        }
        return std::nullopt;
    }

    void applySettings(const Settings& s) {
        wall::LdpcSettings code;
        code.standard      = s.standard.value;
        code.alistPath     = s.alist_path.value;
        code.decoder       = s.decoder.value;
        code.normalization = s.normalization.value;
        code.iterations    = static_cast<std::size_t>(s.n_iterations.value);
        code.earlyExit     = s.early_exit.value;

        std::expected<wall::LdpcCodec, gr::Error> made = wall::LdpcCodec::make(code);
        if (!made) {
            if (s.alist_path->empty()) {
                this->fail(s.standard, made.error().message);
            } else {
                this->fail(s.alist_path, made.error().message);
            }
            return;
        }
        _codec      = std::move(*made);
        _configured = true;
    }

    void stop() {
        const std::array<std::pair<std::string_view, std::uint64_t>, 5UZ> counters{{{"records", nRecords}, {"frames", nFrames}, {"records refused", nRecordsRefused}, //
            {"corrected errors", nCorrectedErrors}, {"uncorrectable frames", nUncorrectableFrames}}};
        detail::report("gr::blocks::fec::LdpcDecode", this->name, counters);
    }

    [[nodiscard]] work::Status processBulk(InputSpanLike auto& inSpan, OutputSpanLike auto& outSpan) {
        if (!_configured) { // inert until the settings name a matrix
            std::ignore = inSpan.consume(0UZ);
            outSpan.publish(0UZ);
            return work::Status::ERROR;
        }
        const std::size_t k = _codec->payloadBits();
        const std::size_t n = _codec->codedBits();

        std::size_t consumed = 0UZ;
        std::size_t made     = 0UZ;
        for (; consumed < inSpan.size() && made < outSpan.size(); ++consumed) {
            const DataSet<float>& record = inSpan[consumed];
            const std::size_t     values = record.signal_values.size();
            if (values == 0UZ || values % n != 0UZ) {
                ++nRecordsRefused;
                continue;
            }
            const std::size_t frames = values / n;

            DataSet<std::uint8_t> info;
            info.signal_values.resize(frames * k);
            gr::Size_t corrected     = 0U;
            gr::Size_t uncorrectable = 0U;
            for (std::size_t f = 0UZ; f < frames; ++f) {
                const std::expected<wall::DecodeReport, gr::Error> report = _codec->decode(std::span<const float>(record.signal_values).subspan(f * n, n), std::span<std::uint8_t>(info.signal_values).subspan(f * k, k));
                if (!report) {
                    this->emitErrorMessage("processBulk", report.error());
                    return work::Status::ERROR;
                }
                corrected += static_cast<gr::Size_t>(report->correctedErrors);
                uncorrectable += report->refused ? 1U : 0U;
            }
            detail::carry(info, record);

            property_map& map           = info.meta_information[0UZ];
            map["corrected_errors"]     = gr::Size_t{detail::metaOr<gr::Size_t>(map, "corrected_errors", 0U) + corrected};
            map["uncorrectable_errors"] = gr::Size_t{detail::metaOr<gr::Size_t>(map, "uncorrectable_errors", 0U) + uncorrectable};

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

#endif // GNURADIO_FEC_LDPC_BLOCKS_HPP
