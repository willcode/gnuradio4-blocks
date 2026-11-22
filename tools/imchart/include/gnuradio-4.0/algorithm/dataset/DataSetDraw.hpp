#ifndef GNURADIO_DATASETDRAW_HPP
#define GNURADIO_DATASETDRAW_HPP

#include <algorithm>
#include <cassert>
#include <complex>
#include <cstddef>
#include <expected>
#include <format>
#include <limits>
#include <source_location>
#include <string>
#include <utility>
#include <vector>

#include <gnuradio-4.0/DataSet.hpp>
#include <gnuradio-4.0/Message.hpp>
#include <gnuradio-4.0/algorithm/ImChart.hpp>
#include <gnuradio-4.0/algorithm/dataset/DataSetHelper.hpp>

namespace gr::dataset {

struct DefaultChartConfig {
    std::size_t                chart_width  = 130UZ;
    std::size_t                chart_height = 28UZ;
    gr::graphs::ResetChartView reset_view   = gr::graphs::ResetChartView::KEEP;
};

/// @brief Draws @p dataSet, all signals or the one at @p signalIndex; returns an error for a DataSet without signal values, axis values or signal ranges, an inconsistent one or one the chart refuses.
template<DataSetLike TDataSet>
[[nodiscard]] std::expected<void, gr::Error> draw(const TDataSet& dataSet, const DefaultChartConfig config = {}, std::size_t signalIndex = std::numeric_limits<std::size_t>::max(), std::source_location location = std::source_location::current()) {
    using TValueType          = typename TDataSet::value_type;
    const bool plotAllSignals = signalIndex == std::numeric_limits<std::size_t>::max() || signalIndex >= dataSet.size();

    if (dataSet.signal_values.empty()                                    // check for empty data
        || dataSet.axis_values.empty() || dataSet.axis_values[0].empty() // empty axis definition
        || dataSet.signal_ranges.empty()                                 // empty min/max definition
    ) {
        return std::unexpected(gr::Error("draw(const DataSet&, ...) - DataSet holds nothing to draw", location));
    }

    std::expected<void, gr::Error> dsCheck = dataset::checkConsistency(dataSet);
    if (!dsCheck) {
        return std::unexpected(gr::Error(std::format("draw(const DataSet&, ...) - DataSet is not consistent - Error:\n{}", dsCheck.error().message), location));
    }

    if (config.reset_view == gr::graphs::ResetChartView::RESET) {
        gr::graphs::resetView();
    }

    auto adjustRange = [](TValueType min, TValueType max) {
        min                     = std::min(min, TValueType(0));
        max                     = std::max(max, TValueType(0));
        const TValueType margin = (max - min) * static_cast<TValueType>(0.2);
        return std::pair<double, double>{min - margin, max + margin};
    };
    assert(!dataSet.axis_values.empty());
    assert(!dataSet.signal_ranges.empty());
    const TValueType xMin = dataSet.axisValues(0UZ).front();
    const TValueType xMax = dataSet.axisValues(0UZ).back();
    TValueType       yMin = std::numeric_limits<TValueType>::max();
    TValueType       yMax = std::numeric_limits<TValueType>::lowest();

    if (plotAllSignals) {
        if constexpr (std::is_arithmetic_v<TValueType>) {
            const auto [min, max] = std::ranges::minmax_element(dataSet.signal_values);
            yMin                  = std::min(yMin, *min);
            yMax                  = std::max(yMax, *max);
        } else if constexpr (gr::meta::complex_like<TValueType>) {
            const auto [min, max] = std::ranges::minmax_element(dataSet.signal_values, //
                [](const TValueType& a, const TValueType& b) { return std::abs(a) < std::abs(b); });

            yMin = std::abs(yMin) > std::abs(*min) ? *min : yMin;
            yMax = std::abs(yMax) < std::abs(*min) ? *max : yMax;
        } else {
            static_assert(std::is_arithmetic_v<TValueType> || std::is_same_v<TValueType, std::complex<typename TValueType::value_type>>, "Unsupported type for DataSet");
        }
    } else {
        yMin = dataSet.signalRange(signalIndex).min;
        yMax = dataSet.signalRange(signalIndex).max;
    }

    auto chart        = gr::graphs::ImChart<std::dynamic_extent, std::dynamic_extent>({{xMin, xMax}, adjustRange(yMin, yMax)}, config.chart_width, config.chart_height);
    chart.axis_name_x = std::format("{} [{}]", dataSet.axisName(0UZ), dataSet.axisUnit(0UZ));
    if (plotAllSignals) {
        chart.axis_name_y = std::format("{} [{}]", dataSet.signalQuantity(0UZ), dataSet.signalUnit(0UZ));
    } else {
        chart.axis_name_y = std::format("{} [{}]", dataSet.signalQuantity(signalIndex), dataSet.signalUnit(signalIndex));
    }

    if (plotAllSignals) {
        for (std::size_t i = 0UZ; i < dataSet.size(); i++) {
            if (auto drawn = chart.draw<>(dataSet.axisValues(0UZ), dataSet.signalValues(i), dataSet.signalName(i)); !drawn) {
                return std::unexpected(drawn.error());
            }

            if (!dataSet.timing_events.empty() && !dataSet.timing_events[i].empty()) {
                std::vector<TValueType> tagVector(dataSet.signal_values.size());
                if constexpr (std::is_floating_point_v<TValueType>) {
                    std::ranges::fill(tagVector, std::numeric_limits<TValueType>::quiet_NaN());
                } else {
                    std::ranges::fill(tagVector, std::numeric_limits<TValueType>::lowest());
                }
                for (const auto& [index, tag] : dataSet.timing_events[i]) {
                    if (index < 0 || index >= static_cast<std::ptrdiff_t>(tagVector.size())) {
                        continue;
                    }
                    tagVector[static_cast<std::size_t>(index)] = dataSet.signal_values[static_cast<std::size_t>(index)];
                }

                if (auto drawn = chart.draw<gr::graphs::Style::Marker>(dataSet.axisValues(0UZ), tagVector, "Tags"); !drawn) {
                    return std::unexpected(drawn.error());
                }
            }
        }
    } else { // plot single signal
        if (auto drawn = chart.draw<>(dataSet.axisValues(0UZ), dataSet.signalValues(signalIndex), dataSet.signalName(signalIndex)); !drawn) {
            return std::unexpected(drawn.error());
        }
    }

    if (auto rendered = chart.draw(); !rendered) {
        return std::unexpected(rendered.error());
    }
    return {};
}

struct MountainRangeConfig {
    std::size_t                chart_width    = 130UZ;
    std::size_t                chart_height   = 28UZ;
    std::size_t                x_offset_chars = 2UZ;
    std::size_t                y_offset_chars = 2UZ;
    std::size_t                color_index    = std::numeric_limits<std::size_t>::max(); // max = rotating colors
    gr::graphs::ResetChartView reset_view     = gr::graphs::ResetChartView::KEEP;
};

/**
 * @brief Draw a DataSet as a mountain range (waterfall) visualization.
 *
 * If the DataSet contains multiple signals, each signal becomes a trace.
 * Traces are drawn with configurable x/y offsets to create a 3D-like effect.
 *
 * @param dataSet The DataSet to visualize
 * @param config Mountain range configuration (offsets, colors, chart size)
 * @param location Source location for error reporting
 * @return an error for a DataSet without signal values, axis values or signal ranges, for an inconsistent one, or for one the chart refuses
 */
template<DataSetLike TDataSet>
[[nodiscard]] std::expected<void, gr::Error> drawMountainRange(const TDataSet& dataSet, const MountainRangeConfig& config = {}, std::source_location location = std::source_location::current()) {
    using TValueType = typename TDataSet::value_type;

    if (dataSet.signal_values.empty()                                    // check for empty data
        || dataSet.axis_values.empty() || dataSet.axis_values[0].empty() // empty axis definition
        || dataSet.signal_ranges.empty()                                 // empty min/max definition
    ) {
        return std::unexpected(gr::Error("drawMountainRange(const DataSet&, ...) - DataSet holds nothing to draw", location));
    }

    std::expected<void, gr::Error> dsCheck = dataset::checkConsistency(dataSet);
    if (!dsCheck) {
        return std::unexpected(gr::Error(std::format("drawMountainRange(const DataSet&, ...) - DataSet is not consistent - Error:\n{}", dsCheck.error().message), location));
    }

    if (config.reset_view == gr::graphs::ResetChartView::RESET) {
        gr::graphs::resetView();
    }

    // compute global y-range across all signals
    TValueType yMin = std::numeric_limits<TValueType>::max();
    TValueType yMax = std::numeric_limits<TValueType>::lowest();
    if constexpr (std::is_arithmetic_v<TValueType>) {
        const auto [min, max] = std::ranges::minmax_element(dataSet.signal_values);
        yMin                  = *min;
        yMax                  = *max;
    } else if constexpr (gr::meta::complex_like<TValueType>) {
        const auto [min, max] = std::ranges::minmax_element(dataSet.signal_values, [](const TValueType& a, const TValueType& b) { return std::abs(a) < std::abs(b); });
        yMin                  = *min;
        yMax                  = *max;
    }

    auto adjustRange = [](TValueType min, TValueType max) {
        min                     = std::min(min, TValueType(0));
        max                     = std::max(max, TValueType(0));
        const TValueType margin = (max - min) * static_cast<TValueType>(0.2);
        return std::pair<double, double>{min - margin, max + margin};
    };

    const TValueType xMin = dataSet.axisValues(0UZ).front();
    const TValueType xMax = dataSet.axisValues(0UZ).back();

    auto chart        = gr::graphs::ImChart<std::dynamic_extent, std::dynamic_extent>({{xMin, xMax}, adjustRange(yMin, yMax)}, config.chart_width, config.chart_height);
    chart.axis_name_x = std::format("{} [{}]", dataSet.axisName(0UZ), dataSet.axisUnit(0UZ));
    chart.axis_name_y = std::format("{} [{}]", dataSet.signalQuantity(0UZ), dataSet.signalUnit(0UZ));

    // collect all signals as traces for the mountain range
    const std::size_t                    nSignals = dataSet.size();
    std::vector<std::vector<TValueType>> traces;
    traces.reserve(nSignals);
    for (std::size_t i = 0UZ; i < nSignals; ++i) {
        auto signalSpan = dataSet.signalValues(i);
        traces.emplace_back(signalSpan.begin(), signalSpan.end());
    }

    // determine base label from DataSet or use generic name
    std::string baseLabel = dataSet.signal_names.empty() ? "signal" : dataSet.signal_names[0];
    if (nSignals == 1UZ && !dataSet.signal_names.empty()) {
        baseLabel = dataSet.signal_names[0];
    } else {
        baseLabel = "trace";
    }

    if (auto drawn = chart.drawMountainRange(dataSet.axisValues(0UZ), traces, baseLabel, config.x_offset_chars, config.y_offset_chars, config.color_index); !drawn) {
        return std::unexpected(drawn.error());
    }
    return chart.draw();
}

/**
 * @brief Draw multiple DataSets as a mountain range (waterfall) visualization.
 *
 * Each DataSet (assumed to have a single signal) becomes one trace.
 *
 * @param dataSets Vector of DataSets to visualize
 * @param config Mountain range configuration
 * @param location Source location for error reporting
 * @return an error for no DataSet, for an empty first one, or for one the chart refuses
 */
template<DataSetLike TDataSet>
[[nodiscard]] std::expected<void, gr::Error> drawMountainRange(const std::vector<TDataSet>& dataSets, const MountainRangeConfig& config = {}, std::source_location location = std::source_location::current()) {
    using TValueType = typename TDataSet::value_type;

    if (dataSets.empty()) {
        return std::unexpected(gr::Error("drawMountainRange(const std::vector<DataSet>&, ...) - no DataSet to draw", location));
    }

    // use the first DataSet as reference for axis
    const auto& refDataSet = dataSets.front();
    if (refDataSet.signal_values.empty() || refDataSet.axis_values.empty() || refDataSet.axis_values[0].empty()) {
        return std::unexpected(gr::Error("drawMountainRange(const std::vector<DataSet>&, ...) - the first DataSet holds nothing to draw", location));
    }

    if (config.reset_view == gr::graphs::ResetChartView::RESET) {
        gr::graphs::resetView();
    }

    // compute global y-range across all DataSets
    TValueType yMin = std::numeric_limits<TValueType>::max();
    TValueType yMax = std::numeric_limits<TValueType>::lowest();
    for (const auto& ds : dataSets) {
        if constexpr (std::is_arithmetic_v<TValueType>) {
            const auto [min, max] = std::ranges::minmax_element(ds.signal_values);
            yMin                  = std::min(yMin, *min);
            yMax                  = std::max(yMax, *max);
        }
    }

    auto adjustRange = [](TValueType min, TValueType max) {
        min                     = std::min(min, TValueType(0));
        max                     = std::max(max, TValueType(0));
        const TValueType margin = (max - min) * static_cast<TValueType>(0.2);
        return std::pair<double, double>{min - margin, max + margin};
    };

    const TValueType xMin = refDataSet.axisValues(0UZ).front();
    const TValueType xMax = refDataSet.axisValues(0UZ).back();

    auto chart        = gr::graphs::ImChart<std::dynamic_extent, std::dynamic_extent>({{xMin, xMax}, adjustRange(yMin, yMax)}, config.chart_width, config.chart_height);
    chart.axis_name_x = std::format("{} [{}]", refDataSet.axisName(0UZ), refDataSet.axisUnit(0UZ));
    chart.axis_name_y = std::format("{} [{}]", refDataSet.signalQuantity(0UZ), refDataSet.signalUnit(0UZ));

    // collect all signals as traces
    std::vector<std::vector<TValueType>> traceData;
    traceData.reserve(dataSets.size());
    for (const auto& ds : dataSets) {
        traceData.emplace_back(ds.signalValues(0UZ).begin(), ds.signalValues(0UZ).end());
    }

    if (auto drawn = chart.drawMountainRange(refDataSet.axisValues(0UZ), traceData, "trace", config.x_offset_chars, config.y_offset_chars, config.color_index); !drawn) {
        return std::unexpected(drawn.error());
    }
    return chart.draw();
}

} // namespace gr::dataset

#endif // GNURADIO_DATASETDRAW_HPP
