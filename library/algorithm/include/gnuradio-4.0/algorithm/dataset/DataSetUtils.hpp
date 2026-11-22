#ifndef GNURADIO_DATASETUTILS_HPP
#define GNURADIO_DATASETUTILS_HPP

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <numbers>
#include <vector>

#include <gnuradio-4.0/DataSet.hpp>
#include <gnuradio-4.0/Message.hpp>
#include <gnuradio-4.0/algorithm/dataset/DataSetHelper.hpp>

namespace gr::dataset {

/// @brief One DataSet holding the single signal of each argument; an argument with other axis values or not one signal is an error.
template<typename T, typename... TDataSets>
[[nodiscard]] std::expected<DataSet<T>, gr::Error> merge(const DataSet<T>& first, const TDataSets&... others) {
    DataSet<T> mergedDataSet;

    mergedDataSet.timestamp   = first.timestamp;
    mergedDataSet.axis_names  = first.axis_names;
    mergedDataSet.axis_units  = first.axis_units;
    mergedDataSet.axis_values = first.axis_values;

    // Prepare to accumulate all other fields
    mergedDataSet.extents.emplace_back(static_cast<std::int32_t>(first.signal_values.size())); // 1-dim data .> size of 1-dim data
    mergedDataSet.signal_names.reserve(sizeof...(others) + 1UZ);
    mergedDataSet.signal_units.reserve(sizeof...(others) + 1UZ);
    mergedDataSet.signal_values.reserve(first.signal_values.size() * (sizeof...(others) + 1UZ));
    mergedDataSet.signal_ranges.reserve(sizeof...(others) + 1UZ);
    mergedDataSet.meta_information.reserve(sizeof...(others) + 1UZ);
    mergedDataSet.timing_events.reserve(sizeof...(others) + 1UZ);

    // Helper lambda to add data from a single DataSet
    auto addDataSet = [&mergedDataSet](const DataSet<T>& ds, size_t dsIndex) -> std::expected<void, gr::Error> {
        if (ds.axis_values != mergedDataSet.axis_values) {
            return std::unexpected(gr::Error(std::format("incompatible axis_values for DataSet {}", dsIndex)));
        }
        if (ds.signal_names.size() > 1UZ || ds.signal_names.empty()) {
            return std::unexpected(gr::Error(std::format("incompatible signal_name.size={} for DataSet {}", ds.signal_names.size(), dsIndex)));
        }

        // append signal values
        mergedDataSet.signal_values.insert(mergedDataSet.signal_values.end(), ds.signal_values.begin(), ds.signal_values.end());
        mergedDataSet.signal_ranges.push_back(ds.signal_ranges[0]);

        // append signal metadata
        mergedDataSet.signal_names.insert(mergedDataSet.signal_names.end(), ds.signal_names.begin(), ds.signal_names.end());
        mergedDataSet.signal_quantities.insert(mergedDataSet.signal_quantities.end(), ds.signal_quantities.begin(), ds.signal_quantities.end());
        mergedDataSet.signal_units.insert(mergedDataSet.signal_units.end(), ds.signal_units.begin(), ds.signal_units.end());
        mergedDataSet.meta_information.insert(mergedDataSet.meta_information.end(), ds.meta_information.begin(), ds.meta_information.end());

        // append timing events - N.B. index remain referenced to the original index of the sub-DataSet
        mergedDataSet.timing_events.push_back(ds.timing_events[0]);
        return {};
    };

    std::size_t                    dsIndex = 0UZ;
    std::expected<void, gr::Error> added   = addDataSet(first, dsIndex++); // add the first DataSet
    ((added = added ? addDataSet(others, dsIndex++) : added), ...);        // add the other DataSets up to the first refusal
    if (!added) {
        return std::unexpected(added.error());
    }
    return mergedDataSet;
}

namespace generate {
enum class WaveType { Sine, Cosine };

template<typename T>
DataSet<T> waveform(WaveType waveType, size_t length, T samplingRate, T frequency, T amplitude = T(1), T offset = T(0)) {
    DataSet<T> dataSet;

    dataSet.timestamp = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now().time_since_epoch()).count(); // Current time in nanoseconds

    dataSet.axis_names        = {"Time"};
    dataSet.axis_units        = {"s"};
    dataSet.signal_names      = {waveType == WaveType::Sine ? "Sine Wave" : "Cosine Wave"};
    dataSet.signal_quantities = {"Voltage"};
    dataSet.signal_units      = {"V"};

    dataSet.extents.emplace_back(static_cast<std::int32_t>(length));
    dataSet.axis_values.resize(1); // Only one axis (time)
    dataSet.axis_values[0].reserve(length);
    dataSet.signal_values.reserve(length);
    dataSet.signal_ranges.push_back({0, 1}); // placeholder for min/max values
    dataSet.meta_information.resize(1);
    dataSet.timing_events.resize(1); // resizing to have one set of timing events

    T dt            = T(1) / samplingRate; // time step
    T previousValue = offset * amplitude * ((waveType == WaveType::Sine) ? std::sin(T(0)) : std::cos(T(0)));
    for (size_t i = 0; i < length; ++i) {
        const T t            = T(i) * dt;
        const T phase        = T(2) * std::numbers::pi_v<T> * frequency * t;
        T       currentValue = offset + amplitude * ((waveType == WaveType::Sine) ? std::sin(phase) : std::cos(phase));
        dataSet.axis_values[0].push_back(t);
        dataSet.signal_values.push_back(currentValue);

        // check for zero crossing by seeing if the signs of previous and current values differ
        if ((previousValue < 0 && currentValue >= 0) || (previousValue > 0 && currentValue <= 0)) {
            dataSet.timing_events[0].emplace_back(static_cast<std::ptrdiff_t>(i), property_map{{"type", "Zero Crossing"}});
        }
        previousValue = currentValue;
    }

    // Update the signal ranges with actual min and max
    auto [min, max]          = std::ranges::minmax_element(dataSet.signal_values);
    dataSet.signal_ranges[0] = {*min, *max};

    return dataSet;
}

} // namespace generate

} // namespace gr::dataset

#endif // GNURADIO_DATASETUTILS_HPP
