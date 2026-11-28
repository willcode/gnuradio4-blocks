#ifndef GNURADIO_ARRAY_COVARIANCE_ESTIMATE_HPP
#define GNURADIO_ARRAY_COVARIANCE_ESTIMATE_HPP

#include <algorithm>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <vector>

#include <gnuradio-4.0/Block.hpp>
#include <gnuradio-4.0/BlockRegistry.hpp>
#include <gnuradio-4.0/DataSet.hpp>
#include <gnuradio-4.0/Tensor.hpp>
#include <gnuradio-4.0/algorithm/math/Covariance.hpp>

namespace gr::blocks::array {

/// How an estimate weights the samples it averages.
enum class CovarianceAveraging : std::uint8_t { block, exponential };

GR_REGISTER_BLOCK(gr::blocks::array::CovarianceEstimate, [T], [ std::complex<float>, std::complex<double> ])

template<typename T>
struct CovarianceEstimate : Block<CovarianceEstimate<T>> {
    using Description = Doc<R""(@brief Estimates the N x N sample covariance of N inputs and publishes one DataSet per window.

Entry `[i][j]` of the estimate is the average of `in[i] * conj(in[j])`, so the matrix is Hermitian. The inputs
are `in#0` to `in#N-1`, sized by `n_inputs`. Every `window` samples the block publishes the estimate as a
DataSet of extents N x N, row by row. With `mode` 'block' each estimate averages the window's samples with
equal weight. With `mode` 'exponential' the estimate runs across windows: a sample k samples old has the
weight `forgetting_factor^k`, and the sum is divided by the sum of the weights. The two axes of the DataSet
are the row element and the column element, with values 0 to N-1. Its signal is named `covariance`, and the
signal's meta information holds `window_start`, the input index of the window's first sample. A change of
a setting restarts the window.
)"">;

    std::vector<PortIn<T>>     in = std::vector<PortIn<T>>(2UZ);
    PortOut<DataSet<T>, Async> out;

    struct Settings {
        Annotated<gr::Size_t, Visible, Doc<"number of inputs N">, Limits<Min<1U>, Max<1024U>>, PortCountFor<"in">> n_inputs          = 2U;
        Annotated<gr::Size_t, Visible, Doc<"samples per estimate">, Limits<Min<1U>>>                               window            = 1024U;
        Annotated<CovarianceAveraging, Visible, Doc<"'block' or 'exponential'">>                                   mode              = CovarianceAveraging::block;
        Annotated<double, Doc<"weight per sample of age in exponential mode">, Limits<Over<0.0>, Max<1.0>>>        forgetting_factor = 0.99;

        GR_MAKE_REFLECTABLE(Settings, n_inputs, window, mode, forgetting_factor);
    } settings;

    GR_MAKE_REFLECTABLE(CovarianceEstimate, in, out, settings);

    using real_type = gr::meta::fundamental_base_value_type_t<T>;

    gr::math::CovarianceAccumulator<T> _accumulator{};
    std::vector<T>                     _snapshot{};
    gr::Tensor<T>                      _matrix{};
    std::size_t                        _filled      = 0UZ;
    std::uint64_t                      _windowStart = 0U;

    void start() {
        _filled      = 0UZ;
        _windowStart = 0U;
        restartWindow();
    }

    template<InputSpanLike TInSpan>
    [[nodiscard]] work::Status processBulk(std::span<TInSpan>& inputs, OutputSpanLike auto& outSpan) {
        std::size_t available = std::numeric_limits<std::size_t>::max();
        for (const auto& input : inputs) {
            available = std::min(available, input.size());
        }
        const std::size_t windowSize = static_cast<std::size_t>(settings.window.value);
        const std::size_t untilClose = windowSize - _filled;
        const std::size_t room       = outSpan.size();
        const std::size_t limit      = room == 0UZ ? untilClose - 1UZ : untilClose + (room - 1UZ) * windowSize;
        const std::size_t take       = std::min(available, limit);

        std::size_t made = 0UZ;
        for (std::size_t s = 0UZ; s < take; ++s) {
            for (std::size_t k = 0UZ; k < inputs.size(); ++k) {
                _snapshot[k] = inputs[k][s];
            }
            std::ignore = _accumulator.add(std::span<const T>(_snapshot));
            if (++_filled == windowSize) {
                outSpan[made++] = estimate();
                _windowStart += windowSize;
                _filled = 0UZ;
            }
        }

        for (auto& input : inputs) {
            std::ignore = input.consume(take);
        }
        outSpan.publish(made);
        return work::Status::OK;
    }

    void applySettings(const Settings& s) {
        if (s.n_inputs.changed()) {
            in.resize(static_cast<std::size_t>(s.n_inputs.value));
        }
        restartWindow();
    }

    /// Rebuilds the accumulator from the settings and starts a new window at the next sample.
    void restartWindow() {
        const std::size_t windowSize = static_cast<std::size_t>(settings.window.value);
        _accumulator                 = gr::math::CovarianceAccumulator<T>(in.size(), windowSize);
        if (settings.mode.value == CovarianceAveraging::exponential) {
            std::ignore = _accumulator.setExponentialAveraging(static_cast<real_type>(settings.forgetting_factor.value)); // the limits keep the factor in (0, 1]
        } else {
            _accumulator.setBlockAveraging(windowSize);
        }
        _snapshot.assign(in.size(), T{});
        _windowStart += _filled;
        _filled = 0UZ;
    }

    [[nodiscard]] DataSet<T> estimate() {
        _accumulator.matrix(_matrix);
        const std::size_t n = in.size();

        DataSet<T> dataSet;
        dataSet.axis_names = {"row element", "column element"};
        dataSet.axis_units = {"", ""};
        std::vector<T> elements(n);
        for (std::size_t i = 0UZ; i < n; ++i) {
            elements[i] = T{static_cast<real_type>(i)};
        }
        dataSet.axis_values       = {elements, elements};
        dataSet.extents           = {static_cast<std::int32_t>(n), static_cast<std::int32_t>(n)};
        dataSet.layout            = LayoutRight{};
        dataSet.signal_names      = {"covariance"};
        dataSet.signal_quantities = {"covariance"};
        dataSet.signal_units      = {""};
        dataSet.signal_values.assign(_matrix.data(), _matrix.data() + n * n);
        dataSet.meta_information = {property_map{{std::pmr::string("window_start"), pmt::Value(_windowStart)}}};
        return dataSet;
    }
};

} // namespace gr::blocks::array

#endif // GNURADIO_ARRAY_COVARIANCE_ESTIMATE_HPP
