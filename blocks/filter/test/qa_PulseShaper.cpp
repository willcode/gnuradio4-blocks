#include <boost/ut.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <concepts>
#include <cstdint>
#include <format>
#include <limits>
#include <numbers>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include <gnuradio-4.0/algorithm/filter/FilterDesign.hpp>
#include <gnuradio-4.0/filter/PulseShaper.hpp>

#include <gnuradio-4.0/testing/InitChecks.hpp>
#include <gnuradio-4.0/testing/TestSpans.hpp>

namespace {

using gr::blocks::filter::PulseShaper;
namespace test = gr::blocks::testing::span;

using CF = std::complex<float>;

/// A 64-bit count narrowed to an index. The template keeps the cast where `std::size_t` is 32 bits, and gcc's
/// `-Wuseless-cast` stays quiet where both are the same 64-bit type.
template<std::integral To, std::integral From>
[[nodiscard]] constexpr To narrowIndex(From value) noexcept {
    return static_cast<To>(value);
}

template<typename T>
[[nodiscard]] PulseShaper<T> makeShaper(gr::property_map settings) {
    PulseShaper<T> block(std::move(settings));
    if (const auto first = block.check({}); !first.has_value()) {
        throw gr::exception(std::format("the block refused its initialization: {}", gr::settings::describeRejected(first.error())));
    }
    block.start();
    return block;
}

/// the keys the block refused or failed, empty when every key applied
template<typename T>
[[nodiscard]] gr::settings::Rejected apply(PulseShaper<T>& block, const gr::property_map& settings) {
    return gr::testing::setAndApply(block, settings);
}

/// the reason under @p key, empty when the result names no such key
[[nodiscard]] std::string reasonFor(const gr::settings::Rejected& rejected, std::string_view key) {
    const auto found = std::ranges::find_if(rejected, [key](const gr::settings::Rejection& rejection) { return rejection.key == key; });
    return found == rejected.end() ? std::string{} : found->reason;
}

/// @brief Runs @p input through @p block in calls of @p chunk symbols, the whole input in one call at 0.
template<typename T>
[[nodiscard]] std::vector<T> run(PulseShaper<T>& block, std::span<const T> input, std::size_t chunk = 0UZ) {
    const std::size_t l      = block.output_chunk_size.value;
    const std::size_t stride = chunk == 0UZ ? std::max(input.size(), 1UZ) : chunk;
    std::vector<T>    output(input.size() * l);
    for (std::size_t base = 0UZ; base < input.size(); base += stride) {
        const std::size_t count = std::min(stride, input.size() - base);
        std::ignore             = block.processBulk(input.subspan(base, count), std::span<T>(output).subspan(base * l, count * l));
    }
    return output;
}

/// @brief Unit-power QPSK symbols from a fixed seed.
[[nodiscard]] std::vector<CF> qpskSymbols(std::size_t n, std::uint64_t seed) {
    const float     a = static_cast<float>(std::numbers::sqrt2 / 2.0);
    std::vector<CF> symbols(n);
    for (CF& symbol : symbols) {
        seed ^= seed << 13U;
        seed ^= seed >> 7U;
        seed ^= seed << 17U;
        symbol = CF((seed & 1ULL) != 0ULL ? a : -a, (seed & 2ULL) != 0ULL ? a : -a);
    }
    return symbols;
}

/// @brief The pulse the settings describe, computed here in double: `2*ceil(span*sps/2) + 1` taps of unit energy.
[[nodiscard]] std::vector<double> expectedPulse(std::size_t sps, std::size_t span, double excessBw) {
    const std::size_t   length = 2UZ * ((span * sps + 1UZ) / 2UZ) + 1UZ;
    const double        mid    = static_cast<double>(length - 1UZ) / 2.0;
    std::vector<double> pulse(length);
    double              energy = 0.0;
    for (std::size_t n = 0UZ; n < length; ++n) {
        pulse[n] = gr::filter::fir::design::rootRaisedCosineAt((static_cast<double>(n) - mid) / static_cast<double>(sps), excessBw);
        energy += pulse[n] * pulse[n];
    }
    for (double& value : pulse) {
        value /= std::sqrt(energy);
    }
    return pulse;
}

} // namespace

const boost::ut::suite<"pulse shaper"> pulseShaperTests = [] {
    using namespace boost::ut;

    "a symbol's pulse is the root-raised-cosine of unit energy, its peak d outputs late"_test = [] {
        struct Case {
            gr::Size_t sps;
            gr::Size_t span;
            float      excessBw;
        };
        // 3 * 5 is odd, and that pulse takes two taps more than the product
        constexpr Case kCases[] = {{4U, 11U, 0.35f}, {3U, 5U, 0.25f}};
        std::string    failures;
        for (const Case& c : kCases) {
            auto              block = makeShaper<CF>({{"samples_per_symbol", c.sps}, {"span", c.span}, {"excess_bw", c.excessBw}});
            const auto        h     = expectedPulse(c.sps, c.span, static_cast<double>(c.excessBw));
            const std::size_t d     = (static_cast<std::size_t>(c.span) * c.sps + 1UZ) / 2UZ;
            const CF          a(0.6f, -0.8f);

            std::vector<CF> input(h.size() / c.sps + 2UZ, CF{});
            input[0UZ]                    = a;
            const std::vector<CF> y       = run(block, std::span<const CF>(input));
            double                energy  = 0.0;
            double                worst   = 0.0;
            std::size_t           peak    = 0UZ;
            double                outside = 0.0;
            for (std::size_t n = 0UZ; n < y.size(); ++n) {
                energy += std::norm(std::complex<double>(y[n]));
                if (std::abs(y[n]) > std::abs(y[peak])) {
                    peak = n;
                }
                if (n < h.size()) {
                    worst = std::max(worst, std::abs(std::complex<double>(y[n]) - std::complex<double>(a) * h[n]));
                } else {
                    outside = std::max(outside, static_cast<double>(std::abs(y[n])));
                }
            }
            const bool placed = narrowIndex<std::size_t>(block.groupDelay()) == d && peak == d && block.taps().size() == h.size();
            const bool shaped = std::abs(energy - std::norm(std::complex<double>(a))) <= 1e-5 && worst <= 1e-6 && outside == 0.0;
            if (!placed || !shaped) {
                failures += std::format("sps {}, span {}, excess_bw {}: peak at {}, delay {}, {} taps, energy {}, worst tap error {}; ", c.sps, c.span, c.excessBw, peak, block.groupDelay(), block.taps().size(), energy, worst);
            }
        }
        expect(failures.empty()) << failures;
    };

    "span padding symbols send the last symbols whole, and one fewer cuts the last pulse"_test = [] {
        struct Case {
            std::size_t sps;
            std::size_t span;
        };
        // sps 3 with span 5 makes an odd product
        constexpr Case  kCases[] = {{4UZ, 11UZ}, {3UZ, 5UZ}};
        constexpr float kExcess  = 0.35f;
        std::string     failures;
        for (const Case& c : kCases) {
            const auto            h       = expectedPulse(c.sps, c.span, static_cast<double>(kExcess));
            const std::vector<CF> data    = qpskSymbols(2UZ * c.span + 3UZ, 0xa4093822299f31d0ULL);
            const std::size_t     fullEnd = (data.size() - 1UZ) * c.sps + h.size(); // one past the last output the data's pulses reach
            for (const std::size_t padding : {c.span, c.span - 1UZ}) {
                std::vector<CF> input = data;
                input.resize(data.size() + padding, CF{});
                auto                  block = makeShaper<CF>({{"samples_per_symbol", static_cast<gr::Size_t>(c.sps)}, {"span", static_cast<gr::Size_t>(c.span)}, {"excess_bw", kExcess}});
                const std::vector<CF> y     = run(block, std::span<const CF>(input));

                double worst = 0.0;
                for (std::size_t n = 0UZ; n < std::min(y.size(), fullEnd); ++n) {
                    std::complex<double> sum{};
                    for (std::size_t k = 0UZ; k < data.size(); ++k) {
                        if (n >= k * c.sps && n - k * c.sps < h.size()) {
                            sum += std::complex<double>(data[k]) * h[n - k * c.sps];
                        }
                    }
                    worst = std::max(worst, std::abs(std::complex<double>(y[n]) - sum));
                }
                const bool whole = y.size() >= fullEnd;
                if (worst > 1e-5 || whole != (padding == c.span)) {
                    failures += std::format("sps {}, span {}, {} padding symbols: pulses {}, worst error {}, {} outputs against {} needed; ", c.sps, c.span, padding, whole ? "whole" : "cut short", worst, y.size(), fullEnd);
                }
            }
        }
        expect(failures.empty()) << failures;
    };

    "a change keeps the symbols in the filter, and the new pulse shapes them from the next symbol"_test = [] {
        const std::vector<CF> symbols = qpskSymbols(400UZ, 0x3f84d5b5b5470917ULL);
        constexpr std::size_t kSeam   = 150UZ;
        const auto            head    = std::span<const CF>(symbols).first(kSeam);
        const auto            tail    = std::span<const CF>(symbols).subspan(kSeam);

        struct Change {
            gr::property_map settings;
            std::size_t      sps;
        };
        // the span stays or falls: every symbol the new pulse reaches is in the old filter
        const Change kChanges[] = {{{{"excess_bw", 0.8f}}, 4UZ}, {{{"span", 6U}}, 4UZ}, {{{"samples_per_symbol", 2U}}, 2UZ}};
        std::string  failures;
        for (const Change& change : kChanges) {
            auto block                     = makeShaper<CF>({{"samples_per_symbol", 4U}, {"span", 8U}, {"excess_bw", 0.35f}});
            std::ignore                    = run(block, head);
            const bool            accepted = apply(block, change.settings).empty();
            const std::vector<CF> after    = run(block, tail);

            gr::property_map fresh{{"samples_per_symbol", 4U}, {"span", 8U}, {"excess_bw", 0.35f}};
            for (const auto& [key, value] : change.settings) {
                fresh.insert_or_assign(key, value);
            }
            auto                  reference = makeShaper<CF>(fresh);
            const std::vector<CF> whole     = run(reference, std::span<const CF>(symbols));
            const bool            same      = after.size() == (symbols.size() - kSeam) * change.sps && std::ranges::equal(after, std::span<const CF>(whole).subspan(kSeam * change.sps), [](const CF& x, const CF& y) { return std::abs(x - y) <= 1e-6f; });
            if (!accepted || !same || static_cast<std::size_t>(block.output_chunk_size.value) != change.sps) {
                failures += std::format("{} outputs after {}; ", after.size(), change.settings.begin()->first);
            }
        }
        expect(failures.empty()) << failures;
    };

    "a refused product of samples_per_symbol and span leaves the output unchanged"_test = [] {
        const std::vector<CF>  symbols = qpskSymbols(300UZ, 0x452821e638d01377ULL);
        const auto             head    = std::span<const CF>(symbols).first(120UZ);
        const auto             tail    = std::span<const CF>(symbols).subspan(120UZ);
        const gr::property_map settings{{"samples_per_symbol", 4U}, {"span", 6U}, {"excess_bw", 0.35f}};
        auto                   reference = makeShaper<CF>(settings);
        std::ignore                      = run(reference, head);
        const std::vector<CF> expected   = run(reference, tail);

        // each value lies inside its limits, and the product asks for more taps than the pulse holds
        auto block               = makeShaper<CF>(settings);
        std::ignore              = run(block, head);
        const std::string reason = reasonFor(apply(block, {{"samples_per_symbol", 1024U}, {"span", 128U}}), "span");
        expect(!reason.empty()) << "the product refuses the batch under span";
        expect(std::ranges::equal(run(block, tail), expected)) << "no value of the refused batch reaches the output";
        expect(eq(block.settings.samples_per_symbol.value, 4U) && eq(block.settings.span.value, 6U) && eq(block.settings.excess_bw.value, 0.35f)) << "the settings keep their last accepted values";
    };

    "a tag moves to its symbol's peak, and a sample_rate leaves multiplied by samples_per_symbol"_test = [] {
        const gr::property_map::key_type rateKey{gr::tag::SAMPLE_RATE.key()};
        constexpr float                  kRate = 1200.f;
        constexpr std::size_t            kStep = 25UZ;
        constexpr std::size_t            kSeam = 50UZ;
        auto                             block = makeShaper<float>({{"samples_per_symbol", 4U}, {"span", 6U}});
        const std::vector<float>         x(100UZ, 1.f);
        // the third tag lies after a change of samples_per_symbol from 4 to 2 at input 50
        const std::vector<gr::Tag> tags{{10UZ, gr::property_map{{rateKey, gr::pmt::Value(kRate)}, {"mark", 1}}}, {40UZ, gr::property_map{{"mark", 2}}}, {60UZ, gr::property_map{{rateKey, gr::pmt::Value(2.f * kRate)}, {"mark", 3}}}};

        test::Capture<float> result;
        std::vector<float>   scratch(4UZ * kStep);
        const auto           dBefore = narrowIndex<std::size_t>(block.groupDelay());
        std::size_t          outBase = 0UZ;
        for (std::size_t base = 0UZ; base < x.size(); base += kStep) {
            if (base == kSeam) {
                expect(apply(block, {{"samples_per_symbol", 2U}}).empty()) << "the change is taken";
            }
            const std::size_t       l     = block.output_chunk_size.value;
            const auto              first = std::ranges::lower_bound(tags, base, std::ranges::less{}, &gr::Tag::index);
            const auto              last  = std::ranges::lower_bound(tags, base + kStep, std::ranges::less{}, &gr::Tag::index);
            test::InputSpan<float>  inSpan(std::span<const float>(x).subspan(base, kStep), base, std::span<const gr::Tag>(first, last));
            test::OutputSpan<float> outSpan(std::span<float>(scratch).first(l * kStep), outBase, &result.tags);
            auto                    inputs  = std::tie(inSpan);
            auto                    outputs = std::tie(outSpan);
            block.forwardTags(inputs, outputs, kStep);
            std::ignore = block.processBulk(std::span<const float>(inSpan), std::span<float>(outSpan));
            outBase += l * kStep;
        }

        const auto               dAfter = narrowIndex<std::size_t>(block.groupDelay());
        std::vector<std::size_t> at;
        std::vector<float>       rates;
        for (const gr::Tag& seen : result.tags) {
            at.push_back(static_cast<std::size_t>(seen.index));
            if (const auto found = seen.map.find(rateKey); found != seen.map.end()) {
                rates.push_back(found->second.value_or(0.f));
            }
        }
        // after the change input k lies at 4*50 + 2*(k - 50) plus the new delay
        const std::vector<std::size_t> expectedAt{4UZ * 10UZ + dBefore, 4UZ * 40UZ + dBefore, 4UZ * kSeam + 2UZ * (60UZ - kSeam) + dAfter};
        expect(that % (at == expectedAt)) << "outputs 4k + d before the change, and from the change's own origin after it";
        expect(that % (rates == std::vector<float>{4.f * kRate, 2.f * 2.f * kRate})) << "the rate of the output stream, at the samples per symbol in force";
    };
};

int main() { /* tests are automatically registered and run */ }
