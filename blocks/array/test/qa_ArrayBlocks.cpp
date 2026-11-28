#include <boost/ut.hpp>

#include <complex>
#include <cstddef>
#include <cstdint>
#include <format>
#include <numbers>
#include <string>
#include <vector>

#include <gnuradio-4.0/DataSet.hpp>
#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Scheduler.hpp>
#include <gnuradio-4.0/Tensor.hpp>
#include <gnuradio-4.0/array/ApplyChannelCalibration.hpp>
#include <gnuradio-4.0/array/CovarianceEstimate.hpp>
#include <gnuradio-4.0/array/LinearCombine.hpp>
#include <gnuradio-4.0/testing/ArraySource.hpp>
#include <gnuradio-4.0/testing/InitChecks.hpp>
#include <gnuradio-4.0/testing/TagMonitors.hpp>

namespace {

using CF = std::complex<float>;

[[nodiscard]] std::string reasonFor(const gr::settings::Rejected& rejected, std::string_view key) {
    const auto found = std::ranges::find_if(rejected, [key](const gr::settings::Rejection& rejection) { return rejection.key == key; });
    return found == rejected.end() ? std::string{} : found->reason;
}

[[nodiscard]] gr::Tensor<CF> flat(std::vector<CF> entries) { return gr::Tensor<CF>(gr::data_from, entries); }

} // namespace

const boost::ut::suite<"array blocks"> arrayBlocks = [] {
    using namespace boost::ut;
    using namespace gr;
    using gr::blocks::array::ApplyChannelCalibration;
    using gr::blocks::array::CovarianceEstimate;
    using gr::blocks::array::LinearCombine;
    using gr::blocks::testing::ArraySource;
    using gr::blocks::testing::ProcessFunction;
    using gr::blocks::testing::TagSink;

    "CovarianceEstimate of one plane wave holds the phase between the elements"_test = [] {
        constexpr gr::Size_t kWindow = 4U;
        Graph                g;
        auto&                src  = g.emplaceBlock<ArraySource<CF>>(property_map{{"num_elements", gr::Size_t{2U}}, {"angles", std::vector<double>{30.0}}, {"spacing", 0.5}, {"n_samples", gr::Size_t{2U * kWindow}}});
        auto&                cov  = g.emplaceBlock<CovarianceEstimate<CF>>(property_map{{"n_inputs", gr::Size_t{2U}}, {"window", kWindow}});
        auto&                sink = g.emplaceBlock<TagSink<DataSet<CF>, ProcessFunction::USE_PROCESS_BULK>>(property_map{{"log_tags", false}});
        expect(g.connect(src, "out#0", cov, "in#0").has_value());
        expect(g.connect(src, "out#1", cov, "in#1").has_value());
        expect(g.connect<"out", "in">(cov, sink).has_value());

        gr::scheduler::Simple sch;
        if (auto ret = sch.exchange(std::move(g)); !ret) {
            throw std::runtime_error(std::format("failed to initialize scheduler: {}", ret.error()));
        }
        expect(sch.runAndWait().has_value());

        // element 1 leads element 0 by 2*pi*0.5*sin(30 deg) = pi/2, so in0 * conj(in1) = -j
        const std::vector<std::complex<double>> expected{{1.0, 0.0}, {0.0, -1.0}, {0.0, 1.0}, {1.0, 0.0}};
        expect(eq(sink._samples.size(), 2UZ)) << "one estimate per window";
        for (std::size_t w = 0UZ; w < sink._samples.size(); ++w) {
            const DataSet<CF>& estimate = sink._samples[w];
            expect(eq(estimate.signal_values.size(), 4UZ));
            for (std::size_t i = 0UZ; i < std::min(estimate.signal_values.size(), expected.size()); ++i) {
                const CF got = estimate.signal_values[i];
                expect(lt(std::abs(std::complex<double>(got) - expected[i]), 1e-5)) << std::format("window {} entry {}: {} {}", w, i, got.real(), got.imag());
            }
            const auto start = estimate.meta_information.empty() ? gr::pmt::Value{} : estimate.meta_information[0].at("window_start");
            expect(eq(start.value_or(std::uint64_t{99}), std::uint64_t{w} * std::uint64_t{kWindow})) << "window_start names the window's first sample";
        }
    };

    "LinearCombine refuses weights whose extents disagree with its ports"_test = [] {
        LinearCombine<CF> combine(property_map{{"weights", flat({CF{1.f}, CF{-1.f}})}});
        expect(combine.check({}).has_value()) << "a 1 x 2 list fits one output of two inputs";
        const gr::settings::Rejected refused = gr::testing::setAndApply(combine, property_map{{"weights", flat({CF{1.f}, CF{1.f}, CF{1.f}})}});
        const std::string            reason  = reasonFor(refused, "weights");
        expect(!reason.empty()) << "three weights for one output of two inputs are refused under weights";
        expect(eq(combine.settings.weights->size(), 2UZ)) << "a refused set leaves the weights in force";
        expect(!reasonFor(gr::testing::setAndApply(combine, property_map{{"n_outputs", gr::Size_t{2U}}}), "weights").empty()) << "more outputs without new weights are refused under weights";
        expect(gr::testing::setAndApply(combine, property_map{{"n_outputs", gr::Size_t{2U}}, {"weights", flat({CF{1.f}, CF{0.f}, CF{0.f}, CF{1.f}})}}).empty()) << "ports and weights change together";
        expect(eq(combine.out.size(), 2UZ));
    };

    "LinearCombine without weights sums its two inputs"_test = [] {
        LinearCombine<CF> combine;
        expect(combine.check({}).has_value()) << "the defaults are taken";
        expect(eq(combine.settings.weights->size(), 2UZ));
        expect(combine.settings.weights.value.data()[0] == CF{1.f} && combine.settings.weights.value.data()[1] == CF{1.f});
    };

    "ApplyChannelCalibration refuses lists that are not one per channel, and a negative delay"_test = [] {
        ApplyChannelCalibration<CF> calibration(property_map{{"n_channels", gr::Size_t{2U}}});
        expect(calibration.check({}).has_value());
        expect(!reasonFor(gr::testing::setAndApply(calibration, property_map{{"gains", std::vector<CF>{CF{1.f}, CF{2.f}, CF{3.f}}}}), "gains").empty()) << "three gains for two channels";
        expect(!reasonFor(gr::testing::setAndApply(calibration, property_map{{"delays", std::vector<std::int32_t>{1}}}), "delays").empty()) << "one delay for two channels";
        expect(!reasonFor(gr::testing::setAndApply(calibration, property_map{{"delays", std::vector<std::int32_t>{0, -2}}}), "delays").empty()) << "a negative delay";
        expect(gr::testing::setAndApply(calibration, property_map{{"delays", std::vector<std::int32_t>{0, 2}}}).empty()) << "one delay per channel is taken";
    };
};

int main() { /* not needed for UT */ }
