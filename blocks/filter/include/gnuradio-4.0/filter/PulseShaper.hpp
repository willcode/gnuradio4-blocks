#ifndef GNURADIO_PULSE_SHAPER_HPP
#define GNURADIO_PULSE_SHAPER_HPP

#include <algorithm>
#include <cmath>
#include <complex>
#include <concepts>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <gnuradio-4.0/Block.hpp>
#include <gnuradio-4.0/BlockRegistry.hpp>
#include <gnuradio-4.0/Port.hpp>
#include <gnuradio-4.0/annotated.hpp>

#include <gnuradio-4.0/algorithm/filter/FilterDesign.hpp>
#include <gnuradio-4.0/algorithm/filter/PolyphaseResampler.hpp>

#include <gnuradio-4.0/filter/TagDelay.hpp>

namespace gr::blocks::filter {

namespace detail {

/// @brief The tap count of a pulse of @p span symbols at @p samplesPerSymbol: `2*ceil(span*sps/2) + 1`, always odd.
[[nodiscard]] constexpr std::uint64_t pulseLength(std::uint64_t samplesPerSymbol, std::uint64_t span) noexcept { return 2ULL * ((span * samplesPerSymbol + 1ULL) / 2ULL) + 1ULL; }

/**
 * @brief A root-raised-cosine pulse of @p length taps, centered, at @p samplesPerSymbol samples a symbol, scaled to
 * `sum h[n]^2 = 1`.
 *
 * The taps are computed and scaled in double and rounded to float once. The two halves are mirrored. The set is
 * exactly symmetric.
 */
[[nodiscard]] inline std::vector<float> unitEnergyRootRaisedCosine(std::size_t length, double samplesPerSymbol, double excessBw) {
    const std::size_t   mid = (length - 1UZ) / 2UZ;
    std::vector<double> pulse(length);
    for (std::size_t i = 0UZ; i <= mid; ++i) {
        const double value      = gr::filter::fir::design::rootRaisedCosineAt((static_cast<double>(i) - static_cast<double>(mid)) / samplesPerSymbol, excessBw);
        pulse[i]                = value;
        pulse[length - 1UZ - i] = value;
    }
    double energy = 0.0;
    for (const double value : pulse) {
        energy += value * value;
    }
    const double       scale = 1.0 / std::sqrt(energy);
    std::vector<float> taps(length);
    for (std::size_t i = 0UZ; i < length; ++i) {
        taps[i] = static_cast<float>(pulse[i] * scale);
    }
    return taps;
}

} // namespace detail

GR_REGISTER_BLOCK(gr::blocks::filter::PulseShaper, [T], [ float, std::complex<float> ])

template<typename T>
requires(std::same_as<T, float> || std::same_as<T, std::complex<float>>)
struct PulseShaper : Block<PulseShaper<T>, Resampling<1UZ, 4UZ, false>> {
    using Description = Doc<R""(
@brief Interpolates symbols by `samples_per_symbol` through a root-raised-cosine pulse of unit energy.

The block follows a symbol mapper in a linear modulator. It takes one symbol per input item and puts out
`samples_per_symbol` samples per symbol. The pulse spans `span` symbols in `2*ceil(span*samples_per_symbol/2) + 1`
taps, scaled so that the squares of the taps sum to one. A symbol of energy `E` therefore puts energy `E` into the
output. A matched filter with the same taps returns each symbol at its own scale at the pulse peak.

The signal occupies `(1 + excess_bw)/2` symbol rates either side of zero. `samples_per_symbol` is at least 2, so that
edge lies inside the Nyquist band for any `excess_bw`. Beyond the edge the spectrum falls to the sidelobes of the pulse
cut off at `span` symbols. A longer span gives a deeper stopband.

The pulse delays the stream by `d = ceil(span*samples_per_symbol/2)` output samples. The peak of input symbol `k` is
output `k*samples_per_symbol + d`. A tag on input `k` moves with all its keys to that output. A `sample_rate` tag
leaves multiplied by `samples_per_symbol`. The block makes no output past its last input. The pulses of the last
`span` symbols are therefore cut short. Append `span` padding symbols to send the last data symbols whole. A tag whose
output lies past the last output leaves at the end-of-stream index, as does a tag past the last input.

A change of any setting applies from the next input symbol. The symbols already in the filter stay in it, and the
new pulse shapes them from then on. Symbols older than the old span enter a longer new span as zeros. A change of
`samples_per_symbol` changes the output rate from that symbol on. The product `span * samples_per_symbol` may ask for
at most 65536 taps. The block refuses a larger product under `span`, and the pulse stays as it was.
)"">;

    PortIn<T>  in;
    PortOut<T> out;

    struct Settings {
        Annotated<gr::Size_t, Unit<"samples">, Doc<"output samples per input symbol">, Limits<Min<2U>>, Visible> samples_per_symbol = 4U;
        Annotated<float, Doc<"root-raised-cosine excess bandwidth">, Limits<Min<0.f>, Max<1.f>>, Visible>        excess_bw          = 0.35f;
        Annotated<gr::Size_t, Unit<"symbols">, Doc<"pulse length in symbols">, Limits<Min<1U>>>                  span               = 11U;

        GR_MAKE_REFLECTABLE(Settings, samples_per_symbol, excess_bw, span);
    } settings;

    GR_MAKE_REFLECTABLE(PulseShaper, in, out, settings);

    std::optional<gr::filter::PolyphaseResampler<T>> _kernel;
    std::vector<float>                               _taps;
    std::uint64_t                                    _interpolation = 4ULL;
    std::uint64_t                                    _twiceDelay    = 0ULL; ///< the pulse delay in half output samples, `length - 1`
    std::uint64_t                                    _inOrigin      = 0ULL;
    std::uint64_t                                    _outOrigin     = 0ULL;
    bool                                             _reorigin      = false;
    detail::TagDelayLine                             _tags;

    std::optional<gr::Refused> checkSettings(const Settings& s) const {
        if (const std::uint64_t length = detail::pulseLength(s.samples_per_symbol, s.span); length > gr::filter::kResamplerMaxTaps) {
            return gr::Refused(s.span, std::format("{} taps at samples_per_symbol {}, above the {} the pulse holds: {}", length, s.samples_per_symbol.value, gr::filter::kResamplerMaxTaps, s.span.value));
        }
        return std::nullopt;
    }

    void applySettings(const Settings& s) {
        const bool live = _kernel.has_value();
        if (live && !s.samples_per_symbol.changed() && !s.excess_bw.changed() && !s.span.changed()) {
            return;
        }
        const bool rateChanged = live && static_cast<std::uint64_t>(s.samples_per_symbol.value) != _interpolation;
        rebuild(s);
        _reorigin = _reorigin || rateChanged;
    }

    void start() {
        _kernel.reset();
        rebuild(settings);
        _tags.reset();
        _inOrigin  = 0ULL;
        _outOrigin = 0ULL;
        _reorigin  = false;
    }

    /// @brief The delay every forwarded tag moves by, in output samples.
    [[nodiscard]] std::uint64_t groupDelay() const noexcept { return _twiceDelay / 2ULL; }

    /// @brief The taps in use.
    [[nodiscard]] std::span<const float> taps() const noexcept { return _taps; }

    /// @brief Design the pulse of @p s, which the check and the limits accept, and swap it in, carrying the symbols in
    /// the old filter.
    void rebuild(const Settings& s) {
        const std::uint64_t l      = s.samples_per_symbol.value;
        const std::uint64_t length = detail::pulseLength(l, s.span.value);

        std::vector<float>                designed = detail::unitEnergyRootRaisedCosine(static_cast<std::size_t>(length), static_cast<double>(l), static_cast<double>(s.excess_bw.value));
        gr::filter::PolyphaseResampler<T> kernel(static_cast<std::size_t>(l), 1UZ, std::span<const float>(designed));
        if (_kernel.has_value()) {
            kernel.primeWith(_kernel->window());
        }

        _kernel.emplace(std::move(kernel));
        _taps          = std::move(designed);
        _interpolation = l;
        _twiceDelay    = length - 1ULL;

        this->input_chunk_size  = 1U;
        this->output_chunk_size = s.samples_per_symbol.value;
    }

    /**
     * @brief Place each input tag with all its keys on the output that carries its symbol's peak, from the current
     * phase origin.
     *
     * Input `k` maps to output `k*L + d`. A tag whose output a later call makes is held for that call. A tag is placed
     * once, when it crosses, under the rate and the delay in force then. Tags leave in the order they arrived. A tag
     * held past the stream's last output leaves at the end-of-stream index. A `samples_per_symbol` change takes its new
     * origin here.
     */
    template<typename TInputSpans, typename TOutputSpans>
    void forwardTags(TInputSpans& inputSpans, TOutputSpans& outputSpans, std::size_t processedIn) {
        if (_reorigin) {
            gr::for_each_reader_span(
                [this](auto& portSpan) {
                    if (portSpan.isSync && portSpan.isConnected) {
                        _inOrigin = static_cast<std::uint64_t>(portSpan.streamIndex);
                    }
                },
                inputSpans);
            gr::for_each_writer_span(
                [this](auto& portSpan) {
                    if (portSpan.isSync && portSpan.isConnected) {
                        _outOrigin = static_cast<std::uint64_t>(portSpan.streamIndex);
                    }
                },
                outputSpans);
            _reorigin = false;
        }

        gr::for_each_reader_span(
            [processedIn, this](auto& portSpan) {
                if (!portSpan.isSync || !portSpan.isConnected) {
                    return;
                }
                _tags.take(portSpan, processedIn, [this](std::uint64_t at, property_map& tag) {
                    this->scaleSampleRateByChunkRatio(tag);
                    return _outOrigin + detail::mapDelayedOffset(at - _inOrigin, _interpolation, 1ULL, _twiceDelay);
                });
            },
            inputSpans);

        gr::for_each_writer_span(
            [processedIn, this](auto& portSpan) {
                if (!portSpan.isSync || !portSpan.isConnected) {
                    return;
                }
                const std::size_t made = detail::TagDelayLine::outputsToMake(processedIn, portSpan.size(), static_cast<std::size_t>(_interpolation));
                if (made > 0UZ) { // a call that makes nothing publishes nothing
                    _tags.release(portSpan, made, false);
                }
            },
            outputSpans);
    }

    /// @brief Make the outputs of the stream's last inputs that the output span holds, and publish every held tag and
    /// every tag past the last input, at the end-of-stream index for a tag past the last output.
    template<InputSpanLike TInput, OutputSpanLike TOutput>
    [[nodiscard]] work::Status processEpilogue(TInput& input, TOutput& output) {
        if (detail::dropAtStop(*this, _tags, output)) {
            return work::Status::OK;
        }
        const std::size_t l       = static_cast<std::size_t>(_interpolation);
        const std::size_t symbols = std::min(input.size(), output.size() / l);
        if (symbols > 0UZ) {
            std::ignore = processBulk(std::span<const T>(input.data(), symbols), std::span<T>(output.data(), symbols * l));
        }
        _tags.takeRemainder(this->in, static_cast<std::uint64_t>(input.streamIndex) + static_cast<std::uint64_t>(input.size()), [this](property_map& tag) { this->scaleSampleRateByChunkRatio(tag); });
        _tags.release(output, symbols * l, true);
        output.publish(symbols * l);
        return work::Status::OK;
    }

    [[nodiscard]] work::Status processBulk(std::span<const T> input, std::span<T> output) {
        const std::size_t made = _kernel->process(input, output);
        if (made != output.size()) {
            throw gr::exception(std::format("{} input symbols yield {} outputs, not the {} reserved", input.size(), made, output.size()));
        }
        return work::Status::OK;
    }
};

} // namespace gr::blocks::filter

#endif // GNURADIO_PULSE_SHAPER_HPP
