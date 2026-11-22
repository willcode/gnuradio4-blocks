#ifndef GNURADIO_DIGITAL_CONSTELLATION_BLOCKS_HPP
#define GNURADIO_DIGITAL_CONSTELLATION_BLOCKS_HPP

#include <algorithm>
#include <array>
#include <complex>
#include <concepts>
#include <cstdint>
#include <expected>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gnuradio-4.0/Block.hpp>
#include <gnuradio-4.0/BlockRegistry.hpp>
#include <gnuradio-4.0/Port.hpp>
#include <gnuradio-4.0/annotated.hpp>

#include <gnuradio-4.0/algorithm/digital/Constellation.hpp>

#include <gnuradio-4.0/digital/ConstellationSettings.hpp>

namespace gr::blocks::digital {

namespace detail {

/**
 * @brief The tables differential coding runs on, built once per settings change.
 *
 * A step is a turn by `2*pi/steps`, the constellation's own rotational symmetry. `sector[label]` counts the steps
 * from the first sector to the label's point: the sector at the phase offset for PSK, the first quadrant for square
 * QAM. `turned[t*M + label]` is the label of the label's point turned by `t` steps. Both are empty when the coding
 * is off.
 */
struct DifferentialTables {
    std::size_t               steps = 0UZ;
    std::size_t               arity = 0UZ;
    std::vector<std::uint8_t> sector;
    std::vector<std::uint8_t> turned;

    [[nodiscard]] bool active() const noexcept { return steps > 1UZ; }
};

inline constexpr std::string_view kNoRotationalSymmetry = "differential coding turns points by the constellation's rotational symmetry, and this constellation has none; use 'bpsk', 'qpsk', 'psk8', 'psk' or 'qam'";

template<std::floating_point F>
[[nodiscard]] std::expected<DifferentialTables, gr::Error> differentialTables(const gr::digital::Constellation<F>& constellation) {
    const std::size_t steps = constellation.rotationalSymmetry();
    if (steps < 2UZ) {
        return std::unexpected(gr::Error(kNoRotationalSymmetry));
    }
    const std::size_t  arity   = constellation.size();
    const auto         sectors = constellation.grayToRotation();
    DifferentialTables tables{steps, arity, std::vector<std::uint8_t>(arity), std::vector<std::uint8_t>(steps * arity)};
    for (std::size_t label = 0UZ; label < arity; ++label) {
        const std::complex<F> point = constellation.point(static_cast<std::uint8_t>(label));
        if (sectors.has_value()) {
            tables.sector[label] = (*sectors)[label];
        } else {
            tables.sector[label] = static_cast<std::uint8_t>(point.imag() > F{0} ? (point.real() > F{0} ? 0U : 1U) : (point.real() < F{0} ? 2U : 3U));
        }
        for (std::size_t t = 0UZ; t < steps; ++t) {
            const std::complex<F> turn       = std::polar(F{1}, static_cast<F>(2.0 * std::numbers::pi * static_cast<double>(t) / static_cast<double>(steps)));
            tables.turned[t * arity + label] = constellation.nearestDecision(point * turn);
        }
    }
    return tables;
}

} // namespace detail

GR_REGISTER_BLOCK(gr::blocks::digital::ConstellationDecoder, [T], [float])

template<std::floating_point F>
struct ConstellationDecoder : Block<ConstellationDecoder<F>> {
    using Description = Doc<R""(
@brief The hard decision: the label of the constellation point nearest each input sample.

The definition is the nearest point, ties to the lowest symbol, and that is what a `custom` constellation gets. A
geometry that admits a cheaper exact answer takes it - a square QAM slices per axis, a PSK constellation takes an
angle sector - resolved once, at construction, from the points themselves, with no virtual call.

The output byte is the point's label, and the labeling is Gray. The decision is exactly scale-invariant for PSK but
not for QAM, which compares against absolute levels - an AGC holding the input at the constellation's own scale is a
stated precondition of every QAM decision.

With `differential` set, the block decides each sample and turns the decision back by the steps the previous decision
lies from the first sector. It removes the coding `ConstellationEncoder` applies with the same setting. A carrier
recovered only up to one such step then still yields the data, from the second symbol on. The first decision after a
start is turned back from the first sector. A settings change keeps the previous decision's sector. Turning
`differential` on starts from the first sector.

The block is one symbol in, one symbol out, so every input tag key passes through at its own offset.

`arity` is read by psk and qam, `phase_offset` and `label_xor` by psk, and `points`, interleaved re, im, by custom.
)"">;

    PortIn<std::complex<F>> in;
    PortOut<std::uint8_t>   out;

    struct Settings {
        Annotated<gr::digital::ConstellationFamily, ConstellationSettingsDoc, Visible> constellation = gr::digital::ConstellationFamily::qpsk;
        Annotated<gr::Size_t, Unit<"symbols">, Doc<"constellation order">>             arity         = 4U;
        Annotated<F, Unit<"rad">, Doc<"psk rotation">>                                 phase_offset  = F{0};
        Annotated<gr::Size_t, Doc<"psk label offset">>                                 label_xor     = 0U;
        Annotated<std::vector<F>, Doc<"custom points">>                                points{};
        Annotated<gr::digital::Normalization, Doc<"point normalization">>              normalization = gr::digital::Normalization::power;
        Annotated<bool, Doc<"undo the turn coding of the encoder">>                    differential  = false;

        GR_MAKE_REFLECTABLE(Settings, constellation, arity, phase_offset, label_xor, points, normalization, differential);
    } settings;

    GR_MAKE_REFLECTABLE(ConstellationDecoder, in, out, settings);

    gr::digital::Constellation<F> _constellation = gr::digital::Constellation<F>::qpsk();
    detail::DifferentialTables    _differential{};
    std::size_t                   _previousSector = 0UZ;

    std::optional<gr::Refused> checkSettings(const Settings& s) const {
        std::expected<gr::digital::Constellation<F>, gr::Error> built = constellationOf(s);
        if (!built) {
            gr::Refused refused;
            forConstellationSetting(s, [&refused, &built](const auto& member) { refused.add(member, built.error().message); });
            return refused;
        }
        if (s.differential && built->rotationalSymmetry() < 2UZ) {
            return gr::Refused(s.differential, detail::kNoRotationalSymmetry);
        }
        return {};
    }

    void start() { _previousSector = 0UZ; }

    void applySettings(const Settings& s) {
        std::expected<gr::digital::Constellation<F>, gr::Error> built = constellationOf(s);
        if (!built) {
            forConstellationSetting(s, [this, &built](const auto& member) { this->fail(member, built.error().message); });
            return;
        }
        std::expected<detail::DifferentialTables, gr::Error> tables = s.differential ? detail::differentialTables(*built) : detail::DifferentialTables{};
        if (!tables) {
            this->fail(s.differential, tables.error().message);
            return;
        }
        _constellation  = std::move(*built);
        _differential   = std::move(*tables);
        _previousSector = _differential.active() ? _previousSector % _differential.steps : 0UZ;
    }

    [[nodiscard]] std::expected<gr::digital::Constellation<F>, gr::Error> constellationOf(const Settings& s) const { return constellationFromSettings<F>(s.constellation.value, s.arity.value, s.phase_offset.value, s.label_xor.value, s.points.value, s.normalization.value); }

    [[nodiscard]] std::size_t bitsPerSymbol() const { return _constellation.bitsPerSymbol(); }

    [[nodiscard]] work::Status processBulk(std::span<const std::complex<F>> input, std::span<std::uint8_t> output) {
        const std::size_t nSamples = std::min(input.size(), output.size());
        _constellation.hardDecisions(input.first(nSamples), output.first(nSamples));
        if (_differential.active()) {
            const std::size_t steps      = _differential.steps;
            const std::size_t pointCount = _differential.arity;
            for (std::size_t i = 0UZ; i < nSamples; ++i) {
                const std::uint8_t decision = output[i];
                output[i]                   = _differential.turned[((steps - _previousSector) % steps) * pointCount + decision];
                _previousSector             = _differential.sector[decision];
            }
        }
        return work::Status::OK;
    }
};

GR_REGISTER_BLOCK(gr::blocks::digital::ConstellationSoftDecoder, [T], [float])

// The declared rate is the declared constellation's: qpsk carries two bits, and the apply hook follows the setting from
// there.
template<std::floating_point F>
struct ConstellationSoftDecoder : Block<ConstellationSoftDecoder<F>, Resampling<1UZ, 2UZ, false>> {
    using Description = Doc<R""(
@brief `bitsPerSymbol()` log-likelihood ratios per input symbol, most significant bit first.

A positive value means the bit is one, `ln(P(b=1|z)/P(b=0|z))`; much of the coding literature writes the ratio the
other way up, so anything crossing that boundary needs one negation.

`noise_power` is `N0`, and the soft decision compares a distance against it, so unlike the hard decision it is
scale-sensitive for every constellation: an AGC holding the input at the constellation's own scale is a stated
precondition. `max_log` is the default and needs no transcendental; it is exact for BPSK and QPSK and within about
`ln 2` elsewhere. The block is a 1:`m` interpolator whose ratio follows the constellation, so changing
`constellation` changes the rate.

`arity` is read by psk and qam, `phase_offset` and `label_xor` by psk, and `points`, interleaved re, im, by custom.
`noise_power` is the total complex noise power N0, linear. The exact LLR algorithm costs a logarithm per point.
)"">;

    PortIn<std::complex<F>> in;
    PortOut<F>              out;

    struct Settings {
        Annotated<gr::digital::ConstellationFamily, ConstellationSettingsDoc, Visible> constellation = gr::digital::ConstellationFamily::qpsk;
        Annotated<gr::Size_t, Unit<"symbols">, Doc<"constellation order">>             arity         = 4U;
        Annotated<F, Unit<"rad">, Doc<"psk rotation">>                                 phase_offset  = F{0};
        Annotated<gr::Size_t, Doc<"psk label offset">>                                 label_xor     = 0U;
        Annotated<std::vector<F>, Doc<"custom points">>                                points{};
        Annotated<gr::digital::Normalization, Doc<"point normalization">>              normalization  = gr::digital::Normalization::power;
        Annotated<F, Doc<"noise power">, Limits<Over<F{0}>>>                           noise_power    = F{1};
        Annotated<gr::digital::SoftAlgorithm, Doc<"LLR algorithm">>                    soft_algorithm = gr::digital::SoftAlgorithm::max_log;

        GR_MAKE_REFLECTABLE(Settings, constellation, arity, phase_offset, label_xor, points, normalization, noise_power, soft_algorithm);
    } settings;

    GR_MAKE_REFLECTABLE(ConstellationSoftDecoder, in, out, settings);

    gr::digital::Constellation<F> _constellation = gr::digital::Constellation<F>::qpsk();
    std::size_t                   _bits          = 2UZ;

    std::optional<gr::Refused> checkSettings(const Settings& s) const {
        if (std::expected<gr::digital::Constellation<F>, gr::Error> built = constellationOf(s); !built) {
            gr::Refused refused;
            forConstellationSetting(s, [&refused, &built](const auto& member) { refused.add(member, built.error().message); });
            return refused;
        }
        return {};
    }

    void applySettings(const Settings& s) {
        std::expected<gr::digital::Constellation<F>, gr::Error> built = constellationOf(s);
        if (!built) {
            forConstellationSetting(s, [this, &built](const auto& member) { this->fail(member, built.error().message); });
            return;
        }
        _constellation = std::move(*built);
        _bits          = _constellation.bitsPerSymbol();

        this->input_chunk_size  = 1U;
        this->output_chunk_size = static_cast<gr::Size_t>(_bits);
    }

    [[nodiscard]] std::expected<gr::digital::Constellation<F>, gr::Error> constellationOf(const Settings& s) const { return constellationFromSettings<F>(s.constellation.value, s.arity.value, s.phase_offset.value, s.label_xor.value, s.points.value, s.normalization.value); }

    [[nodiscard]] std::size_t bitsPerSymbol() const noexcept { return _bits; }

    /// @brief One input symbol becomes `m` outputs, so a tag at input `t` belongs at output `m*t` — integer, in `std::size_t`.
    /// When the stream ends, each tag not yet forwarded lands at the end-of-stream index.
    template<typename TInputSpans, typename TOutputSpans>
    void forwardTags(TInputSpans& inputSpans, TOutputSpans& outputSpans, std::size_t processedIn) {
        if (processedIn == 0UZ) {
            const std::pmr::string endOfStream = static_cast<std::pmr::string>(gr::tag::END_OF_STREAM);
            gr::for_each_reader_span(
                [&outputSpans, &endOfStream](auto& inSpan) {
                    if (!inSpan.isSync || !inSpan.isConnected) {
                        return;
                    }
                    for (const gr::Tag& tag : inSpan.rawTags) {
                        if (tag.index < inSpan.streamIndex) { // forwarded by an earlier call
                            continue;
                        }
                        property_map map = tag.map;
                        map.erase(endOfStream);
                        if (!map.empty()) {
                            gr::for_each_writer_span([&map](auto& outSpan) { outSpan.publishTag(map, 0UZ); }, outputSpans);
                        }
                    }
                },
                inputSpans);
            return;
        }
        const std::size_t                                 bits = _bits;
        std::vector<std::pair<std::size_t, property_map>> arriving;
        gr::for_each_reader_span(
            [&arriving, processedIn, bits](auto& span) {
                if (!span.isSync || !span.isConnected) {
                    return;
                }
                for (const auto& [relIndex, tagMap] : span.tags(processedIn)) {
                    if (relIndex < 0) { // already forwarded when it first arrived
                        continue;
                    }
                    arriving.emplace_back(bits * static_cast<std::size_t>(relIndex), tagMap.get());
                }
            },
            inputSpans);
        if (arriving.empty()) {
            return;
        }
        gr::for_each_writer_span(
            [&arriving](auto& span) {
                if (!span.isSync || !span.isConnected) {
                    return;
                }
                for (const auto& [offset, tagMap] : arriving) {
                    if (offset < span.size()) {
                        span.publishTag(tagMap, offset);
                    }
                }
            },
            outputSpans);
    }

    [[nodiscard]] work::Status processBulk(std::span<const std::complex<F>> input, std::span<F> output) {
        const std::size_t nSymbols = std::min(input.size(), output.size() / _bits);
        // noise_power's limit keeps it positive, and the output holds bitsPerSymbol() values for each symbol taken
        std::ignore = _constellation.softDecisions(input.first(nSymbols), settings.noise_power, output.first(nSymbols * _bits), settings.soft_algorithm);
        return work::Status::OK;
    }
};

GR_REGISTER_BLOCK(gr::blocks::digital::ConstellationEncoder, [T], [float])

template<std::floating_point F>
struct ConstellationEncoder : Block<ConstellationEncoder<F>> {
    using Description = Doc<R""(
@brief The point for each input symbol: the modulator's map from labels to the complex plane.

A stream byte cannot read past the point list: the symbol is masked to the arity, so a BPSK encoder handed the byte 200
emits the point for `200 mod 2`. Reducing rather than throwing is the same rule the differential coder states, that a
stream value must not be able to stop a graph.

The points carry the normalization the constellation was built with, applied once, at construction, to the point list.
Nothing is scaled per sample and no scale factor is carried separately, which is why there is no method that
renormalizes in place.

With `differential` set, the block codes each symbol as a turn of the previous output point. A step is a turn by
`2*pi/M` for PSK and a quarter turn for square QAM, the constellation's own rotational symmetry. The output point is
the input symbol's point turned by the steps the previous output point lies from the first sector. The first sector
is the one at the phase offset for PSK and the first quadrant for QAM. A receiver that recovers the carrier only up to
one such step then still recovers the data, from the second symbol on. `ConstellationDecoder` with the same setting
removes the coding. A constellation without rotational symmetry refuses the setting. The coding starts from the first
sector at each start. A settings change keeps the previous output point's sector. Turning `differential` on starts
from the first sector.

The block is one symbol in, one symbol out, so every input tag key passes through at its own offset.

`arity` is read by psk and qam, `phase_offset` and `label_xor` by psk, and `points`, interleaved re, im, by custom.
)"">;

    PortIn<std::uint8_t>     in;
    PortOut<std::complex<F>> out;

    struct Settings {
        Annotated<gr::digital::ConstellationFamily, ConstellationSettingsDoc, Visible> constellation = gr::digital::ConstellationFamily::qpsk;
        Annotated<gr::Size_t, Unit<"symbols">, Doc<"constellation order">>             arity         = 4U;
        Annotated<F, Unit<"rad">, Doc<"psk rotation">>                                 phase_offset  = F{0};
        Annotated<gr::Size_t, Doc<"psk label offset">>                                 label_xor     = 0U;
        Annotated<std::vector<F>, Doc<"custom points">>                                points{};
        Annotated<gr::digital::Normalization, Doc<"point normalization">>              normalization = gr::digital::Normalization::power;
        Annotated<bool, Doc<"code each symbol as a turn of the previous point">>       differential  = false;

        GR_MAKE_REFLECTABLE(Settings, constellation, arity, phase_offset, label_xor, points, normalization, differential);
    } settings;

    GR_MAKE_REFLECTABLE(ConstellationEncoder, in, out, settings);

    gr::digital::Constellation<F> _constellation = gr::digital::Constellation<F>::qpsk();
    detail::DifferentialTables    _differential{};
    std::size_t                   _previousSector = 0UZ;

    std::optional<gr::Refused> checkSettings(const Settings& s) const {
        std::expected<gr::digital::Constellation<F>, gr::Error> built = constellationOf(s);
        if (!built) {
            gr::Refused refused;
            forConstellationSetting(s, [&refused, &built](const auto& member) { refused.add(member, built.error().message); });
            return refused;
        }
        if (s.differential && built->rotationalSymmetry() < 2UZ) {
            return gr::Refused(s.differential, detail::kNoRotationalSymmetry);
        }
        return {};
    }

    void start() { _previousSector = 0UZ; }

    void applySettings(const Settings& s) {
        std::expected<gr::digital::Constellation<F>, gr::Error> built = constellationOf(s);
        if (!built) {
            forConstellationSetting(s, [this, &built](const auto& member) { this->fail(member, built.error().message); });
            return;
        }
        std::expected<detail::DifferentialTables, gr::Error> tables = s.differential ? detail::differentialTables(*built) : detail::DifferentialTables{};
        if (!tables) {
            this->fail(s.differential, tables.error().message);
            return;
        }
        _constellation  = std::move(*built);
        _differential   = std::move(*tables);
        _previousSector = _differential.active() ? _previousSector % _differential.steps : 0UZ;
    }

    [[nodiscard]] std::expected<gr::digital::Constellation<F>, gr::Error> constellationOf(const Settings& s) const { return constellationFromSettings<F>(s.constellation.value, s.arity.value, s.phase_offset.value, s.label_xor.value, s.points.value, s.normalization.value); }

    [[nodiscard]] std::size_t bitsPerSymbol() const { return _constellation.bitsPerSymbol(); }

    [[nodiscard]] work::Status processBulk(std::span<const std::uint8_t> input, std::span<std::complex<F>> output) noexcept {
        const std::size_t nSamples = std::min(input.size(), output.size());
        if (!_differential.active()) {
            for (std::size_t i = 0UZ; i < nSamples; ++i) {
                output[i] = _constellation.point(input[i]);
            }
            return work::Status::OK;
        }
        const std::size_t pointCount = _differential.arity;
        for (std::size_t i = 0UZ; i < nSamples; ++i) {
            const std::uint8_t label = _differential.turned[_previousSector * pointCount + (static_cast<std::size_t>(input[i]) & (pointCount - 1UZ))];
            output[i]                = _constellation.point(label);
            _previousSector          = _differential.sector[label];
        }
        return work::Status::OK;
    }
};

GR_REGISTER_BLOCK(gr::blocks::digital::SymbolMap)

struct SymbolMap : Block<SymbolMap> {
    using Description = Doc<R""(
@brief A byte permutation: `out[n] = map[in[n]]`.

The table is 256 entries because the index is a byte, so stream data cannot make the lookup read out of range whatever
the constellation's arity, which is the reason not to shrink it to `M`. A supplied table shorter than 256 fills the
rest with identity; a longer one is refused rather than being silently truncated.

Its use is the Gray-to-rotation permutation a differential chain needs: differential coding requires a rotation-ordered
labeling, `c[(s+1) mod M] = c[s] * exp(j*2*pi/M)`, which a Gray labeling is not for `M >= 4`. The permutation belongs
on the data — `symbol_map` before the differential encoder on transmit, after the differential decoder on receive —
rather than inside the constellation, which keeps the hard and the soft decision from disagreeing about which labeling
is in force. `Constellation::rotationToGray()` and `grayToRotation()` supply the tables.

The block is 1:1, so every input tag key passes through at its own offset.

A `map` shorter than 256 entries is filled with the identity.
)"">;

    PortIn<std::uint8_t>  in;
    PortOut<std::uint8_t> out;

    struct Settings {
        Annotated<std::vector<std::uint8_t>, Doc<"symbol map">, Visible> map{};

        GR_MAKE_REFLECTABLE(Settings, map);
    } settings;

    GR_MAKE_REFLECTABLE(SymbolMap, in, out, settings);

    std::array<std::uint8_t, 256> _table = identityTable();

    std::optional<gr::Refused> checkSettings(const Settings& s) const {
        if (s.map.value.size() > _table.size()) {
            return gr::Refused(s.map, "above 256 entries");
        }
        return {};
    }

    void applySettings(const Settings& s) {
        for (std::size_t i = 0UZ; i < _table.size(); ++i) {
            _table[i] = i < s.map.value.size() ? s.map.value[i] : static_cast<std::uint8_t>(i);
        }
    }

    [[nodiscard]] work::Status processBulk(std::span<const std::uint8_t> input, std::span<std::uint8_t> output) noexcept {
        const std::size_t nSamples = std::min(input.size(), output.size());
        for (std::size_t i = 0UZ; i < nSamples; ++i) {
            output[i] = _table[input[i]];
        }
        return work::Status::OK;
    }

    [[nodiscard]] static constexpr std::array<std::uint8_t, 256> identityTable() noexcept {
        std::array<std::uint8_t, 256> table{};
        for (std::size_t i = 0UZ; i < table.size(); ++i) {
            table[i] = static_cast<std::uint8_t>(i);
        }
        return table;
    }
};

} // namespace gr::blocks::digital

#endif // GNURADIO_DIGITAL_CONSTELLATION_BLOCKS_HPP
