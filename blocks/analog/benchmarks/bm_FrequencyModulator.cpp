#include <gnuradio-4.0/testing/BenchInterleaved.hpp>

#include <array>
#include <cmath>
#include <complex>
#include <numbers>
#include <span>
#include <vector>

#include <gnuradio-4.0/analog/FrequencyModulator.hpp>

namespace {

constexpr std::size_t kSamplesPerCall = 65536UZ;
constexpr std::size_t kRepeats        = 64UZ;

std::vector<float> makeMessage() {
    std::vector<float> message(kSamplesPerCall);
    for (std::size_t i = 0UZ; i < message.size(); ++i) {
        message[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * 0.013 * static_cast<double>(i)));
    }
    return message;
}

} // namespace

int main() {
    const std::vector<float> input = makeMessage();

    std::vector<std::complex<float>>              modulated(kSamplesPerCall);
    gr::blocks::analog::FrequencyModulator<float> modulator({{"sensitivity", 0.3}});
    std::ignore = modulator.check({});

    std::vector<float>             cosine(kSamplesPerCall);
    gr::blocks::analog::Vco<float> realVco({{"sensitivity", 2.0 * std::numbers::pi * 3000.0}});
    std::ignore = realVco.check({});

    std::vector<std::complex<float>>             phasors(kSamplesPerCall);
    gr::blocks::analog::Vco<std::complex<float>> complexVco({{"sensitivity", 2.0 * std::numbers::pi * 3000.0}});
    std::ignore = complexVco.check({});

    std::array<gr::blocks::testing::bench::Arm, 3UZ> arms{
        gr::blocks::testing::bench::Arm("FrequencyModulator<float>",
            [&modulator, &input, &modulated] {
                std::ignore = modulator.processBulk(std::span<const float>(input), std::span<std::complex<float>>(modulated));
                return static_cast<double>(modulated[kSamplesPerCall / 2UZ].real());
            }),
        gr::blocks::testing::bench::Arm("Vco<float>",
            [&realVco, &input, &cosine] {
                std::ignore = realVco.processBulk(std::span<const float>(input), std::span<float>(cosine));
                return static_cast<double>(cosine[kSamplesPerCall / 2UZ]);
            }),
        gr::blocks::testing::bench::Arm("Vco<complex<float>>",
            [&complexVco, &input, &phasors] {
                std::ignore = complexVco.processBulk(std::span<const float>(input), std::span<std::complex<float>>(phasors));
                return static_cast<double>(phasors[kSamplesPerCall / 2UZ].real());
            }),
    };
    gr::blocks::testing::bench::report(std::span<gr::blocks::testing::bench::Arm>(arms), kSamplesPerCall, kRepeats);
}
