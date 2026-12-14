#ifndef GNURADIO_ALGORITHM_DECIMATOR_LADDER_HPP
#define GNURADIO_ALGORITHM_DECIMATOR_LADDER_HPP

#include <algorithm>
#include <complex>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <tuple>
#include <vector>

#include <gnuradio-4.0/algorithm/filter/HalfbandCascade.hpp>
#include <gnuradio-4.0/algorithm/filter/PolyphaseResampler.hpp>

namespace gr::filter {

/**
 * @brief A designed decimation ladder run over a stream, one span at a time.
 *
 * The ladder's stages run in order. Over complex samples the leading halvings run as one
 * `HalfbandCascade`, which skips a halfband's zero taps and keeps the two phases of each stage
 * apart. Every other stage, and every stage over real samples, runs as a `PolyphaseResampler` at
 * `1/d`. The first stage reads the caller's span where it lies. The last stage writes into the
 * caller's span. A ladder of halvings alone over complex samples copies the cascade's output
 * there. Between the stages the stream passes through two buffers that grow to the largest call
 * and are kept.
 *
 * Every stage starts on silence. The first call already delivers its share, and output `k` sits
 * at input `k*D` less the path's delay. Each stage carries its own history and phase, and a call
 * may end anywhere, mid-stage included. A call of `n` inputs makes at most `maxOutputsFor(n)`
 * outputs. A stage that has not reached its next output holds the samples for a later call. The
 * number of outputs after `N` inputs depends on `N` alone. From a fresh ladder, calls of whole
 * multiples of `D` make exactly `n/D` each. The halfband cascade gives the same bits under any
 * cut. A polyphase stage gives the same bits without a fused multiply-add and may differ in the
 * last bits with one (see `PolyphaseResampler`).
 *
 * The delay is `groupDelaySamples()`. Over real samples it is the design's. The halfband cascade
 * samples each halving's output one sample of that stage's input rate early. Over complex samples
 * the delay is the design's less the stride of every halving the cascade runs.
 *
 * A new stream takes a new ladder. `in` and `out` must not overlap. A default-constructed ladder,
 * like a design without stages, copies its input.
 */
template<typename T>
requires(std::same_as<T, float> || std::same_as<T, std::complex<float>>)
class DecimatorLadder {
    static constexpr bool kHalfbandKernel = std::same_as<T, std::complex<float>>;

public:
    DecimatorLadder() = default;

    /// @brief The ladder @p design describes. Only the halvings that lead the ladder run in the halfband cascade.
    explicit DecimatorLadder(const StagedDecimatorDesign& design) : _delay(design.groupDelaySamples) {
        for (const DecimatorStage& stage : design.stages) {
            _decimation *= stage.decimation;
        }

        std::size_t first = 0UZ;
        if constexpr (kHalfbandKernel) {
            std::vector<std::vector<float>> halvings;
            for (; first < design.stages.size() && design.stages[first].halfband; ++first) {
                halvings.push_back(design.stages[first].taps);
                _delay -= design.stages[first].stride;
            }
            if (!halvings.empty()) {
                _cascade.emplace(std::span<const std::vector<float>>(halvings));
                _cascade->primeWithSilence();
            }
        }
        _tail.reserve(design.stages.size() - first);
        for (std::size_t s = first; s < design.stages.size(); ++s) {
            _tail.emplace_back(1UZ, design.stages[s].decimation, std::span<const float>(design.stages[s].taps));
        }
    }

    /// @brief `D`, the product of the stage decimations, 1 for a ladder without stages.
    [[nodiscard]] std::size_t decimation() const noexcept { return _decimation; }

    /// @brief The path's delay in input samples: output `k` carries input `k*D - groupDelaySamples()`.
    [[nodiscard]] std::uint64_t groupDelaySamples() const noexcept { return _delay; }

    /// @brief `ceil(n/D)`, the most outputs a call of @p nInput samples makes, from any state.
    [[nodiscard]] std::size_t maxOutputsFor(std::size_t nInput) const noexcept { return (nInput + _decimation - 1UZ) / _decimation; }

    /**
     * @brief Consume all of @p in and write the outputs it completes to the front of @p out; returns their number.
     *
     * @p out holds at least `maxOutputsFor(in.size())` samples. A shorter span is refused with
     * `std::invalid_argument` before any stage runs.
     */
    std::size_t process(std::span<const T> in, std::span<T> out) {
        if (out.size() < maxOutputsFor(in.size())) {
            throw std::invalid_argument("DecimatorLadder: the output span is shorter than maxOutputsFor() reports");
        }

        std::span<const T> stream = in;
        if constexpr (kHalfbandKernel) {
            if (_cascade) {
                _front.clear();
                std::ignore = _cascade->push(in, _front);
                stream      = std::span<const T>(_front);
            }
        }

        if (_tail.empty()) {
            std::ranges::copy(stream, out.begin());
            return stream.size();
        }

        for (std::size_t i = 0UZ; i + 1UZ < _tail.size(); ++i) {
            _back.resize(_tail[i].outputsFor(stream.size()));
            std::ignore = _tail[i].process(stream, std::span<T>(_back));
            _front.swap(_back);
            stream = std::span<const T>(_front);
        }
        return _tail.back().process(stream, out);
    }

private:
    std::size_t                        _decimation = 1UZ;
    std::uint64_t                      _delay      = 0ULL;
    std::optional<HalfbandCascade>     _cascade;
    std::vector<PolyphaseResampler<T>> _tail;
    std::vector<T>                     _front; /// the stream between two stages
    std::vector<T>                     _back;
};

} // namespace gr::filter

#endif // GNURADIO_ALGORITHM_DECIMATOR_LADDER_HPP
