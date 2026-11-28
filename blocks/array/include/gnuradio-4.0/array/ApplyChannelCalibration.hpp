#ifndef GNURADIO_ARRAY_APPLY_CHANNEL_CALIBRATION_HPP
#define GNURADIO_ARRAY_APPLY_CHANNEL_CALIBRATION_HPP

#include <algorithm>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <gnuradio-4.0/Block.hpp>
#include <gnuradio-4.0/BlockRegistry.hpp>

namespace gr::blocks::array {

GR_REGISTER_BLOCK(gr::blocks::array::ApplyChannelCalibration, [T], [ std::complex<float>, std::complex<double> ])

template<typename T>
struct ApplyChannelCalibration : Block<ApplyChannelCalibration<T>, NoTagPropagation> {
    using Description = Doc<R""(@brief Applies a complex gain and an integer delay to each of N channels.

Input `in#k` reaches output `out#k` multiplied by `gains[k]` and delayed by `delays[k]` samples against the
other channels. The block pays the longest delay D as a lead on every output: output `k` at index `n` is
`gains[k] * in#k[n + D - delays[k]]`. The first `D - delays[k]` samples of input `k` are dropped, and no
output carries inserted zeros. An empty `gains` is a gain of 1 on every channel, and an empty `delays` is no
delay. The block refuses a list of another length than N, and a negative delay. `gains` takes effect from
the next sample processed. `delays` takes effect at the start, and a change while running is refused. A tag
on input `k` reaches output `k` at the output index of its sample. A tag on a dropped sample reaches the
output at its first sample.
)"">;

    std::vector<PortIn<T>>  in  = std::vector<PortIn<T>>(2UZ);
    std::vector<PortOut<T>> out = std::vector<PortOut<T>>(2UZ);

    struct Settings {
        Annotated<gr::Size_t, Visible, Doc<"number of channels N">, Limits<Min<1U>, Max<1024U>>, PortCountFor<"in", "out">> n_channels = 2U;
        Annotated<std::vector<T>, Visible, Doc<"complex gain per channel">>                                                 gains{};
        Annotated<std::vector<std::int32_t>, Visible, Doc<"delay per channel in samples">, StoppedOnly>                     delays{};

        GR_MAKE_REFLECTABLE(Settings, n_channels, gains, delays);
    } settings;

    GR_MAKE_REFLECTABLE(ApplyChannelCalibration, in, out, settings);

    std::vector<T>            _gains{};
    std::vector<std::size_t>  _skip{};    ///< samples of each input still to drop
    std::vector<property_map> _pending{}; ///< tags of dropped samples, per channel

    void start() {
        const std::size_t        n = in.size();
        std::vector<std::size_t> delays(n, 0UZ);
        for (std::size_t k = 0UZ; k < settings.delays->size(); ++k) {
            delays[k] = static_cast<std::size_t>(settings.delays.value[k]);
        }
        const std::size_t lead = std::ranges::max(delays);
        _skip.resize(n);
        for (std::size_t k = 0UZ; k < n; ++k) {
            _skip[k] = lead - delays[k];
        }
        _pending.assign(n, property_map{});
    }

    template<InputSpanLike TInSpan, OutputSpanLike TOutSpan>
    [[nodiscard]] work::Status processBulk(std::span<TInSpan>& inputs, std::span<TOutSpan>& outputs) {
        if (std::ranges::any_of(_skip, [](std::size_t s) { return s > 0UZ; })) {
            for (std::size_t k = 0UZ; k < inputs.size(); ++k) {
                const std::size_t dropped = std::min(_skip[k], inputs[k].size());
                collectTags(inputs[k], 0UZ, dropped, _pending[k]);
                std::ignore = inputs[k].consume(dropped);
                _skip[k] -= dropped;
            }
            for (auto& output : outputs) {
                output.publish(0UZ);
            }
            return work::Status::OK;
        }

        std::size_t n = std::numeric_limits<std::size_t>::max();
        for (const auto& input : inputs) {
            n = std::min(n, input.size());
        }
        for (const auto& output : outputs) {
            n = std::min(n, output.size());
        }
        for (std::size_t k = 0UZ; k < inputs.size(); ++k) {
            auto&       output = outputs[k];
            const auto& input  = inputs[k];
            const T     gain   = _gains[k];
            for (std::size_t i = 0UZ; i < n; ++i) {
                output[i] = gain * input[i];
            }
            if (!_pending[k].empty() && n > 0UZ) {
                output.publishTag(std::move(_pending[k]), 0UZ);
                _pending[k] = property_map{};
            }
            for (const auto& [relIndex, tagMap] : inputs[k].tags()) {
                if (relIndex >= 0 && static_cast<std::size_t>(relIndex) < n) {
                    output.publishTag(tagMap.get(), static_cast<std::size_t>(relIndex));
                }
            }
        }
        for (auto& input : inputs) {
            std::ignore = input.consume(n);
        }
        for (auto& output : outputs) {
            output.publish(n);
        }
        return work::Status::OK;
    }

    std::optional<gr::Refused> checkSettings(const Settings& s) const {
        const std::size_t n = static_cast<std::size_t>(s.n_channels.value);
        gr::Refused       refused;
        if (!s.gains->empty() && s.gains->size() != n) {
            refused.add(s.gains, std::format("not one entry per channel of the {} channels: {}", n, s.gains->size()));
        }
        if (!s.delays->empty() && s.delays->size() != n) {
            refused.add(s.delays, std::format("not one entry per channel of the {} channels: {}", n, s.delays->size()));
        }
        if (const auto negative = std::ranges::find_if(s.delays.value, [](std::int32_t delay) { return delay < 0; }); negative != s.delays->end()) {
            refused.add(s.delays, std::format("negative: {}", *negative));
        }
        return refused.entries.empty() ? std::nullopt : std::optional<gr::Refused>(std::move(refused));
    }

    void applySettings(const Settings& s) {
        const std::size_t n = static_cast<std::size_t>(s.n_channels.value);
        if (s.n_channels.changed()) {
            in.resize(n);
            out.resize(n);
        }
        _gains = s.gains->empty() ? std::vector<T>(n, T{1}) : s.gains.value;
    }

    /// Merges the tags of samples [from, to) of `input` into `merged`.
    static void collectTags(auto& input, std::size_t from, std::size_t to, property_map& merged) {
        for (const auto& [relIndex, tagMap] : input.tags()) {
            if (relIndex < 0 || static_cast<std::size_t>(relIndex) < from || static_cast<std::size_t>(relIndex) >= to) {
                continue;
            }
            for (const auto& [key, value] : tagMap.get()) {
                merged.insert_or_assign(key, value);
            }
        }
    }
};

} // namespace gr::blocks::array

#endif // GNURADIO_ARRAY_APPLY_CHANNEL_CALIBRATION_HPP
