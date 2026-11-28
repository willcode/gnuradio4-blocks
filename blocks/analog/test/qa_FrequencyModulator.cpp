#include <boost/ut.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <limits>
#include <numbers>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gnuradio-4.0/analog/FrequencyModulator.hpp>
#include <gnuradio-4.0/testing/InitChecks.hpp>

namespace {

using gr::blocks::analog::FrequencyModulator;
using gr::blocks::analog::Vco;

using CF = std::complex<float>;

constexpr double kTwoPi = 2.0 * std::numbers::pi;

[[nodiscard]] bool longTestsEnabled() { return std::getenv("ENABLE_LONG_TESTS") != nullptr; }

template<typename TBlock>
[[nodiscard]] TBlock make(gr::property_map settings = {}) {
    TBlock block(std::move(settings));
    if (const auto first = block.check({}); !first.has_value()) {
        throw gr::exception(std::format("the block refused its initialization: {}", gr::settings::describeRejected(first.error())));
    }
    return block;
}

/// each key of @p settings that the block refused or failed to apply
template<typename TBlock>
[[nodiscard]] gr::settings::Rejected apply(TBlock& block, const gr::property_map& settings) {
    return gr::testing::setAndApply(block, settings);
}

/// the reason the result gives for @p key, or an empty text
[[nodiscard]] std::string reasonFor(const gr::settings::Rejected& rejected, std::string_view key) {
    const auto found = std::ranges::find_if(rejected, [key](const gr::settings::Rejection& rejection) { return rejection.key == key; });
    return found == rejected.end() ? std::string{} : found->reason;
}

/// @brief Uniform values in [low, high) from a fixed seed.
[[nodiscard]] std::vector<float> uniform(std::size_t n, float low, float high, std::uint64_t seed) {
    std::vector<float> values(n);
    for (float& value : values) {
        seed ^= seed << 13U;
        seed ^= seed >> 7U;
        seed ^= seed << 17U;
        value = low + (high - low) * static_cast<float>(static_cast<double>(seed >> 11U) * 0x1p-53);
    }
    return values;
}

/// @brief Runs @p input through @p block in calls of @p chunk samples, the whole input in one call at 0.
template<typename TOut, typename TBlock>
[[nodiscard]] std::vector<TOut> run(TBlock& block, std::span<const float> input, std::size_t chunk = 0UZ) {
    std::vector<TOut> output(input.size());
    const std::size_t stride = chunk == 0UZ ? std::max(input.size(), 1UZ) : chunk;
    for (std::size_t base = 0UZ; base < input.size(); base += stride) {
        const std::size_t count = std::min(stride, input.size() - base);
        std::ignore             = block.processBulk(input.subspan(base, count), std::span<TOut>(output).subspan(base, count));
    }
    return output;
}

template<typename TOut>
[[nodiscard]] bool identical(const std::vector<TOut>& a, const std::vector<TOut>& b) {
    return a.size() == b.size() && std::ranges::equal(a, b);
}

/// @brief Whether two runs agree sample for sample within @p tolerance, a few float steps of a unit-magnitude output.
template<typename TOut>
[[nodiscard]] bool agree(const std::vector<TOut>& a, const std::vector<TOut>& b, double tolerance = 1e-5) {
    return a.size() == b.size() && std::ranges::equal(a, b, [tolerance](const TOut& x, const TOut& y) { return static_cast<double>(std::abs(x - y)) <= tolerance; });
}

} // namespace

const boost::ut::suite<"FrequencyModulator"> frequencyModulatorTests = [] {
    using namespace boost::ut;

    "split calls reproduce one call"_test = [] {
        const std::vector<float> x     = uniform(5000UZ, -4.f, 4.f, 0x243f6a8885a308d3ULL);
        auto                     whole = make<FrequencyModulator<float>>({{"sensitivity", 1.3}});
        const std::vector<CF>    once  = run<CF>(whole, x);
        auto                     split = make<FrequencyModulator<float>>({{"sensitivity", 1.3}});
        expect(agree(run<CF>(split, x, 257UZ), once)) << "calls of 257 samples";
    };

    "an input that is not finite leaves the phase where it is"_test = [] {
        std::vector<float> x = uniform(64UZ, -1.f, 1.f, 0x082efa98ec4e6c89ULL);
        std::vector<float> z = x;
        x[10UZ]              = std::numeric_limits<float>::quiet_NaN();
        x[20UZ]              = std::numeric_limits<float>::infinity();
        z[10UZ]              = 0.f;
        z[20UZ]              = 0.f;
        auto withGaps        = make<FrequencyModulator<float>>({{"sensitivity", 2.0}});
        auto withZeros       = make<FrequencyModulator<float>>({{"sensitivity", 2.0}});
        expect(identical(run<CF>(withGaps, x), run<CF>(withZeros, z))) << "each such sample counts as zero";
    };

    "the phase after a long run of a constant input stays within the kernel's bound"_test = [] {
        // 0.375 * 2 = 0.75 exactly, and n * 0.75 is exact in double for every n below 2^51. The reference phase is
        // then exact: remainder() reduces exactly by the same 2*pi the kernel uses.
        constexpr double      kSensitivity = 0.375;
        constexpr float       kInput       = 2.f;
        constexpr double      kStep        = kSensitivity * static_cast<double>(kInput);
        constexpr std::size_t kChunk       = 65536UZ;
        const std::size_t     nSamples     = longTestsEnabled() ? 1'000'000'000UZ : 10'000'000UZ;

        auto                     block = make<FrequencyModulator<float>>({{"sensitivity", kSensitivity}});
        const std::vector<float> x(kChunk, kInput);
        std::vector<CF>          y(kChunk);
        double                   worst = 0.0;
        for (std::size_t done = 0UZ; done < nSamples; done += kChunk) {
            const std::size_t count = std::min(kChunk, nSamples - done);
            std::ignore             = block.processBulk(std::span<const float>(x).first(count), std::span<CF>(y).first(count));
            for (const std::size_t n : {0UZ, count - 1UZ}) {
                const double exact = std::remainder(static_cast<double>(done + n + 1UZ) * kStep, kTwoPi);
                worst              = std::max(worst, std::abs(std::complex<double>(y[n]) - std::polar(1.0, exact)));
            }
        }
        // Each step rounds a sum below 4 in magnitude to double, an error of at most 2^-52. The float output adds
        // at most 2^-24 to the distance.
        const double bound = static_cast<double>(nSamples) * 0x1p-52 + 0x1p-24;
        expect(le(worst, bound)) << std::format("after {} samples the largest distance is {:.3g} against a bound of {:.3g}", nSamples, worst, bound);
    };
};

const boost::ut::suite<"Vco"> vcoTests = [] {
    using namespace boost::ut;

    "split calls reproduce one call"_test = [] {
        const std::vector<float> x = uniform(5000UZ, -5.f, 5.f, 0xbe5466cf34e90c6cULL);
        const gr::property_map   settings{{"sample_rate", 1000.f}, {"sensitivity", 1500.0}, {"amplitude", 0.5f}};
        auto                     wholeC = make<Vco<CF>>(settings);
        auto                     wholeR = make<Vco<float>>(settings);
        const std::vector<CF>    onceC  = run<CF>(wholeC, x);
        const std::vector<float> onceR  = run<float>(wholeR, x);
        auto                     splitC = make<Vco<CF>>(settings);
        auto                     splitR = make<Vco<float>>(settings);
        expect(agree(run<CF>(splitC, x, 257UZ), onceC)) << "complex, calls of 257 samples";
        expect(agree(run<float>(splitR, x, 257UZ), onceR)) << "float, calls of 257 samples";
    };

    "a refused setting leaves the output unchanged"_test = [] {
        const std::vector<float> x    = uniform(2000UZ, -3.f, 3.f, 0xc0ac29b7c97c50ddULL);
        const auto               head = std::span<const float>(x).first(900UZ);
        const auto               tail = std::span<const float>(x).subspan(900UZ);
        const gr::property_map   settings{{"sample_rate", 8000.f}, {"sensitivity", 4000.0}, {"amplitude", 1.5f}};
        auto                     reference = make<Vco<CF>>(settings);
        std::ignore                        = run<CF>(reference, head);
        const std::vector<CF> expected     = run<CF>(reference, tail);

        constexpr float  kNaN = std::numeric_limits<float>::quiet_NaN();
        constexpr double kInf = std::numeric_limits<double>::infinity();
        for (const gr::property_map& refused : {gr::property_map{{"sample_rate", 0.f}}, gr::property_map{{"sample_rate", -8000.f}}, gr::property_map{{"sample_rate", kNaN}}, gr::property_map{{"sensitivity", kInf}}, gr::property_map{{"amplitude", kNaN}}}) {
            const std::string key(refused.begin()->first);
            auto              block = make<Vco<CF>>(settings);
            std::ignore             = run<CF>(block, head);
            expect(!reasonFor(apply(block, refused), key).empty()) << std::format("{} is refused by its limits", key);
            expect(identical(run<CF>(block, tail), expected)) << std::format("after a refused {} the output is the same, bit for bit", key);
        }

        // each value lies inside its limits, and their ratio overflows
        auto block               = make<Vco<CF>>(settings);
        std::ignore              = run<CF>(block, head);
        const std::string reason = reasonFor(apply(block, {{"sample_rate", 1e-30f}, {"sensitivity", 1e300}, {"amplitude", 3.f}}), "sensitivity");
        expect(!reason.empty()) << "a ratio that is not finite refuses the batch under sensitivity";
        expect(identical(run<CF>(block, tail), expected)) << "no value of the refused batch reaches the output";
    };

    "a control sample that is not finite leaves the phase where it is"_test = [] {
        std::vector<float> x = uniform(64UZ, -1.f, 1.f, 0x7a6b2f1c0d9e8f3aULL);
        std::vector<float> z = x;
        x[5UZ]               = -std::numeric_limits<float>::infinity();
        x[40UZ]              = std::numeric_limits<float>::quiet_NaN();
        z[5UZ]               = 0.f;
        z[40UZ]              = 0.f;
        auto withGaps        = make<Vco<float>>({{"sample_rate", 100.f}, {"sensitivity", 300.0}});
        auto withZeros       = make<Vco<float>>({{"sample_rate", 100.f}, {"sensitivity", 300.0}});
        expect(identical(run<float>(withGaps, x), run<float>(withZeros, z))) << "each such sample counts as zero";
    };
};

int main() { /* not needed for ut */ }
