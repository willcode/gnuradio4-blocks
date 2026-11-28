#ifndef GNURADIO_MATH_MOVING_AVERAGE_HPP
#define GNURADIO_MATH_MOVING_AVERAGE_HPP

#include <algorithm>
#include <complex>
#include <cstdint>
#include <span>
#include <vector>

#include <gnuradio-4.0/Block.hpp>
#include <gnuradio-4.0/BlockRegistry.hpp>
#include <gnuradio-4.0/Port.hpp>
#include <gnuradio-4.0/annotated.hpp>

namespace gr::blocks::math {

namespace detail {

/// @brief The accumulator type: `std::int64_t` for 16- and 32-bit integer samples, `T` otherwise.
template<typename T>
struct WindowAccumulator {
    using type = T;
};
template<>
struct WindowAccumulator<std::int16_t> {
    using type = std::int64_t;
};
template<>
struct WindowAccumulator<std::int32_t> {
    using type = std::int64_t;
};

} // namespace detail

GR_REGISTER_BLOCK(gr::blocks::math::MovingAverage, [T], [ float, std::complex<float>, std::int16_t, std::int32_t ])

template<typename T>
struct MovingAverage : Block<MovingAverage<T>> {
    using TAccumulator = typename detail::WindowAccumulator<T>::type;
    using Description  = Doc<R""(
@brief Outputs the scaled sum of the last `length` samples, kept as a running sum at a cost independent of the window.

Each output is `scale` times the sum of the current input and the `length - 1` inputs before it. The window is causal,
with no delay compensation. The first `length - 1` outputs sum a partial window over a zeroed history. With `vlen`
above 1 a sample is a vector of `vlen` elements, each averaged on its own. Integer samples accumulate in 64 bits.

The running sum is recomputed directly from the window at every output offset, counted from the start of the stream,
that is a multiple of `reseed_interval`. The output is the same however the stream is split into calls. A settings
change applies from the next output, which is recomputed the same way. A `length` change keeps the stored past, and
a `vlen` change clears it.
)"">;

    PortIn<T>  in;
    PortOut<T> out;

    struct Settings {
        Annotated<gr::Size_t, Doc<"window length N in samples">, Limits<Min<1U>>>                                    length          = 4U;
        Annotated<T, Doc<"factor on the window sum, 1/length for a mean">>                                           scale           = T(1);
        Annotated<gr::Size_t, Doc<"reseed at absolute output offsets that are a multiple of this">, Limits<Min<1U>>> reseed_interval = 4096U;
        Annotated<gr::Size_t, Doc<"element count of a vector sample, one average per element">, Limits<Min<1U>>>     vlen            = 1U;

        GR_MAKE_REFLECTABLE(Settings, length, scale, reseed_interval, vlen);
    } settings;

    GR_MAKE_REFLECTABLE(MovingAverage, in, out, settings);

    std::vector<T>            _history{};
    std::vector<TAccumulator> _sum{};
    std::size_t               _capacity = 0UZ;
    std::size_t               _cursor   = 0UZ;
    std::uint64_t             _offset   = 0ULL;
    bool                      _reseed   = true;

    // at the setup every setting reads as changed, and the history and the accumulator are sized here
    void applySettings(const Settings& s) {
        grow(static_cast<std::size_t>(s.length.value) + 1UZ, static_cast<std::size_t>(s.vlen.value));
        _sum.assign(s.vlen, TAccumulator{});
        _reseed = true;
    }

    void reset() {
        std::ranges::fill(_history, T{});
        std::ranges::fill(_sum, TAccumulator{});
        _cursor = 0UZ;
        _offset = 0ULL;
        _reseed = true;
    }

    [[nodiscard]] work::Status processBulk(std::span<const T> input, std::span<T> output) {
        const std::size_t width    = settings.vlen;
        const std::size_t nVectors = std::min(input.size(), output.size()) / width;
        const std::size_t window   = settings.length;
        const std::size_t interval = settings.reseed_interval;

        for (std::size_t v = 0UZ; v < nVectors; ++v) {
            const bool reseed = _reseed || _offset % interval == 0ULL;
            _reseed           = false;
            step(input.subspan(v * width, width), output.subspan(v * width, width), window, reseed);
        }
        return work::Status::OK;
    }

private:
    void grow(std::size_t capacity, std::size_t width) {
        if (_history.size() != _capacity * width) { // a new element width discards the stored past
            _history.assign(capacity * width, T{});
            _cursor   = 0UZ;
            _capacity = capacity;
            return;
        }
        if (capacity <= _capacity) {
            return;
        }
        std::vector<T> grown(capacity * width, T{});
        for (std::size_t k = 0UZ; k < _capacity; ++k) { // the stored past moves to the newest end, oldest first
            const std::size_t from = (_cursor + k) % _capacity;
            std::copy_n(_history.begin() + static_cast<std::ptrdiff_t>(from * width), width, grown.begin() + static_cast<std::ptrdiff_t>((capacity - _capacity + k) * width));
        }
        _history  = std::move(grown);
        _cursor   = 0UZ;
        _capacity = capacity;
    }

    void step(std::span<const T> sample, std::span<T> result, std::size_t window, bool reseed) {
        const std::size_t width = sample.size();
        std::copy_n(sample.begin(), width, _history.begin() + static_cast<std::ptrdiff_t>(_cursor * width));
        _cursor = _cursor + 1UZ == _capacity ? 0UZ : _cursor + 1UZ;

        if (reseed) {
            std::ranges::fill(_sum, TAccumulator{});
            for (std::size_t k = _capacity - window; k < _capacity; ++k) { // ascending, oldest first
                const std::size_t at = (_cursor + k) % _capacity;
                for (std::size_t e = 0UZ; e < width; ++e) {
                    _sum[e] += widen(_history[at * width + e]);
                }
            }
        } else {
            const std::size_t dropped = (_cursor + _capacity - 1UZ - window) % _capacity;
            for (std::size_t e = 0UZ; e < width; ++e) {
                _sum[e] += widen(sample[e]) - widen(_history[dropped * width + e]);
            }
        }

        for (std::size_t e = 0UZ; e < width; ++e) {
            result[e] = scaled(_sum[e]);
        }
        ++_offset;
    }

    [[nodiscard]] static constexpr TAccumulator widen(T value) noexcept {
        if constexpr (std::same_as<T, TAccumulator>) {
            return value;
        } else {
            return static_cast<TAccumulator>(value);
        }
    }

    [[nodiscard]] constexpr T scaled(TAccumulator sum) const noexcept {
        if constexpr (std::same_as<T, TAccumulator>) {
            return settings.scale.value * sum;
        } else {
            return static_cast<T>(static_cast<TAccumulator>(settings.scale.value) * sum);
        }
    }
};

} // namespace gr::blocks::math

#endif // GNURADIO_MATH_MOVING_AVERAGE_HPP
