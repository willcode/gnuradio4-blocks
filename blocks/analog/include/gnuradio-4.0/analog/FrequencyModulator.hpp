#ifndef GNURADIO_FREQUENCY_MODULATOR_HPP
#define GNURADIO_FREQUENCY_MODULATOR_HPP

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <concepts>
#include <cstddef>
#include <format>
#include <limits>
#include <numbers>
#include <optional>
#include <span>

#include <gnuradio-4.0/Block.hpp>
#include <gnuradio-4.0/BlockRegistry.hpp>
#include <gnuradio-4.0/Port.hpp>
#include <gnuradio-4.0/algorithm/signal/Phasor.hpp>
#include <gnuradio-4.0/annotated.hpp>

namespace gr::blocks::analog {

namespace detail {

/// @brief The samples each call hands the phase kernel at once.
inline constexpr std::size_t kModulatorTile = 256UZ;

/// @brief The phase increment of one input sample: `scale * sample`, or zero where that product is not finite.
[[nodiscard]] inline double phaseIncrement(double scale, double sample) noexcept {
    const double increment = scale * sample;
    return std::isfinite(increment) ? increment : 0.0;
}

} // namespace detail

GR_REGISTER_BLOCK(gr::blocks::analog::FrequencyModulator, [T], [float])

template<std::floating_point T>
struct FrequencyModulator : Block<FrequencyModulator<T>> {
    using Description = Doc<R""(
@brief Frequency-modulates a complex baseband carrier of unit amplitude with a real message.

The block is the modulator of an FM or FSK transmitter. It takes the message as real samples, after any pre-emphasis,
and puts out one complex sample per input at the same rate: `out[n] = exp(j*phase[n])` with
`phase[n] = phase[n-1] + sensitivity * in[n]`. The phase is 0 before the first sample and after `reset()`. It
accumulates in double precision and is reduced to [-pi, pi] at every sample. A long run keeps the resolution of its
first sample, and the output is the same however the stream is split into calls.

`sensitivity` is the phase advance in radians per sample for an input of 1.0. A message that peaks at 1.0 swings the
carrier by a peak deviation `deviation` in hertz at `sensitivity = 2*pi*deviation/sample_rate`. Keep `sensitivity`
times the peak input below pi. A larger step wraps, and a discriminator reads it as a lower frequency. A new
`sensitivity` keeps the phase: the next sample advances from the phase the last one reached. An input sample that is
not finite, or whose product with `sensitivity` is not, leaves the phase where it is.

`QuadratureDemod` at `gain = 1/sensitivity` recovers the message from the second sample on.
)"">;

    PortIn<T>                in;
    PortOut<std::complex<T>> out;

    struct Settings {
        Annotated<double, Unit<"rad">, Doc<"phase advance in radians per sample per unit input">, Limits<Min<std::numeric_limits<double>::lowest()>>, Visible> sensitivity = 1.0;

        GR_MAKE_REFLECTABLE(Settings, sensitivity);
    } settings;

    GR_MAKE_REFLECTABLE(FrequencyModulator, in, out, settings);

    gr::signal::Phasor<T> _phasor{};

    void reset() { _phasor = gr::signal::Phasor<T>{}; }

    [[nodiscard]] work::Status processBulk(std::span<const T> input, std::span<std::complex<T>> output) noexcept {
        const std::size_t                          nSamples = std::min(input.size(), output.size());
        const double                               scale    = settings.sensitivity;
        std::array<double, detail::kModulatorTile> increments;
        for (std::size_t base = 0UZ; base < nSamples; base += detail::kModulatorTile) {
            const std::size_t count = std::min(detail::kModulatorTile, nSamples - base);
            // The kernel emits a sample and then adds the next increment. The first increment of the tile is added
            // here, each later one after the sample before it, and the last sample of the tile adds nothing.
            std::ignore = _phasor.setPhase(_phasor.phase() + detail::phaseIncrement(scale, static_cast<double>(input[base])));
            for (std::size_t i = 1UZ; i < count; ++i) {
                increments[i - 1UZ] = detail::phaseIncrement(scale, static_cast<double>(input[base + i]));
            }
            increments[count - 1UZ] = 0.0;
            _phasor.fillModulated(std::span<const double>(increments.data(), count), output.subspan(base, count));
        }
        return work::Status::OK;
    }
};

GR_REGISTER_BLOCK(gr::blocks::analog::Vco, [T], [ float, std::complex<float> ])

template<typename T>
requires(std::same_as<T, float> || std::same_as<T, std::complex<float>>)
struct Vco : Block<Vco<T>> {
    using Description = Doc<R""(
@brief Generates a sinusoid whose frequency follows a real control input, as a voltage-controlled oscillator does.

The block takes a real control stream and puts out one sample per input at the same rate: `amplitude * cos(phase[n])`
for a float output and `amplitude * exp(j*phase[n])` for a complex one. The phase is 0 at the first sample and after
`reset()`. After each sample it advances by `sensitivity * in[n] / sample_rate`. A control input `v` held constant
gives a tone at `sensitivity * v / (2*pi)` hertz. The phase accumulates in double precision and is reduced to
[-pi, pi] at every sample. The output is the same however the stream is split into calls.

`sensitivity` is in radians per second per unit input. Its default of `2*pi` gives one hertz per unit. `sample_rate`
is the rate of the stream in hertz. `amplitude` scales the output. A change of any of them keeps the phase: the next
sample advances from the phase the last one reached. The block refuses a `sensitivity` whose ratio to `sample_rate`
overflows a double. A control sample that is not finite, or whose phase step is not, leaves the phase where it is.
)"">;

    PortIn<float> in;
    PortOut<T>    out;

    struct Settings {
        Annotated<float, Unit<"Hz">, Doc<"rate of the control stream">, Limits<Over<0.f>>>                                                                       sample_rate = 48000.f;
        Annotated<double, Unit<"rad/s">, Doc<"phase advance in radians per second per unit input">, Limits<Min<std::numeric_limits<double>::lowest()>>, Visible> sensitivity = 2.0 * std::numbers::pi;
        Annotated<float, Doc<"peak output amplitude">, Limits<Min<std::numeric_limits<float>::lowest()>>, Visible>                                               amplitude   = 1.f;

        GR_MAKE_REFLECTABLE(Settings, sample_rate, sensitivity, amplitude);
    } settings;

    GR_MAKE_REFLECTABLE(Vco, in, out, settings);

    gr::signal::Phasor<float> _phasor{};
    double                    _step = 1.0; ///< radians per sample per unit input

    std::optional<gr::Refused> checkSettings(const Settings& s) const {
        if (!std::isfinite(s.sensitivity.value / static_cast<double>(s.sample_rate.value))) {
            return gr::Refused(s.sensitivity, std::format("over sample_rate {} gives a phase step that is not finite: {}", s.sample_rate.value, s.sensitivity.value));
        }
        return std::nullopt;
    }

    void applySettings(const Settings& s) { _step = s.sensitivity.value / static_cast<double>(s.sample_rate.value); }

    void reset() { _phasor = gr::signal::Phasor<float>{}; }

    [[nodiscard]] work::Status processBulk(std::span<const float> input, std::span<T> output) noexcept {
        const std::size_t                                       nSamples = std::min(input.size(), output.size());
        std::array<double, detail::kModulatorTile>              increments;
        std::array<std::complex<float>, detail::kModulatorTile> phasors;
        for (std::size_t base = 0UZ; base < nSamples; base += detail::kModulatorTile) {
            const std::size_t count = std::min(detail::kModulatorTile, nSamples - base);
            for (std::size_t i = 0UZ; i < count; ++i) {
                increments[i] = detail::phaseIncrement(_step, static_cast<double>(input[base + i]));
            }
            _phasor.fillModulated(std::span<const double>(increments.data(), count), std::span<std::complex<float>>(phasors.data(), count));
            for (std::size_t i = 0UZ; i < count; ++i) {
                if constexpr (std::same_as<T, float>) {
                    output[base + i] = settings.amplitude.value * phasors[i].real();
                } else {
                    output[base + i] = settings.amplitude.value * phasors[i];
                }
            }
        }
        return work::Status::OK;
    }
};

} // namespace gr::blocks::analog

#endif // GNURADIO_FREQUENCY_MODULATOR_HPP
