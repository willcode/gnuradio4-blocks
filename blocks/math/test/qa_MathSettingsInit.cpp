#include <boost/ut.hpp>

#include <format>
#include <string>
#include <vector>

#include <gnuradio-4.0/math/BitPacking.hpp>
#include <gnuradio-4.0/testing/InitChecks.hpp>

// Each bit packer initializes at its defaults and with each setting alone off its default: its settings hook runs at
// every initialization with every setting changed.
const boost::ut::suite<"math blocks initialize at each setting"> settingsInitTests = [] {
    using namespace boost::ut;
    using namespace gr::blocks::math;
    using gr::testing::initFailures;
    using gr::testing::OffDefault;
    const auto report = [](const std::vector<std::string>& failures) { return std::format("{}", failures); };

    const std::vector<OffDefault> packing{{"k", gr::Size_t{4U}}, {"bit_order", std::string("lsb_first")}, {"flush_partial", false}};
    const std::vector<OffDefault> repacking{{"bits_in", gr::Size_t{2U}}, {"bits_out", gr::Size_t{4U}}, {"input_bit_order", std::string("lsb_first")}, {"output_bit_order", std::string("lsb_first")}};

    "PackBits"_test = [&] {
        const auto failures = initFailures<PackBits>(packing);
        expect(failures.empty()) << report(failures);
    };

    "UnpackBits"_test = [&] {
        const auto failures = initFailures<UnpackBits>(packing);
        expect(failures.empty()) << report(failures);
    };

    "RepackBits"_test = [&] {
        std::vector<OffDefault> streamRepacking = repacking;
        streamRepacking.push_back({"flush_partial", false});
        const auto failures = initFailures<RepackBits>(streamRepacking);
        expect(failures.empty()) << report(failures);
    };

    "RecordRepackBits"_test = [&] {
        const auto failures = initFailures<RecordRepackBits>(repacking);
        expect(failures.empty()) << report(failures);
    };
};

int main() { /* not needed for ut */ }
