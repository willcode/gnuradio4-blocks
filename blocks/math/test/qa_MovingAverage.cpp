#include <boost/ut.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <limits>
#include <print>
#include <span>
#include <vector>

#include <gnuradio-4.0/math/MovingAverage.hpp>
#include <gnuradio-4.0/meta/UnitTestHelper.hpp>
#include <gnuradio-4.0/testing/InitChecks.hpp>

namespace {

using gr::blocks::math::MovingAverage;

constexpr gr::Size_t kReseed = 4096U;

template<typename T>
[[nodiscard]] MovingAverage<T> makeBlock(gr::property_map settings) {
    MovingAverage<T> block(std::move(settings));
    if (const auto first = block.check({}); !first.has_value()) {
        throw gr::exception(std::format("the block refused its initialization: {}", gr::settings::describeRejected(first.error())));
    }
    return block;
}

template<typename T>
[[nodiscard]] std::vector<T> run(MovingAverage<T>& block, std::span<const T> input, std::size_t chunkSize = 0UZ) {
    std::vector<T>    output(input.size());
    const std::size_t stride = chunkSize == 0UZ ? std::max(input.size(), 1UZ) : chunkSize;
    for (std::size_t base = 0UZ; base < input.size(); base += stride) {
        const std::size_t count = std::min(stride, input.size() - base);
        std::ignore             = block.processBulk(input.subspan(base, count), std::span<T>(output).subspan(base, count));
    }
    return output;
}

/// @brief Deterministic N(0,1)-ish data, so the drift bound is the same number on every machine.
[[nodiscard]] std::vector<float> pseudoRandom(std::size_t nSamples) {
    std::vector<float> input(nSamples);
    std::uint64_t      state = 0x243F6A8885A308D3ULL;
    for (std::size_t i = 0UZ; i < nSamples; ++i) {
        double sum = 0.0;
        for (int k = 0; k < 4; ++k) { // four uniforms summed, close enough to normal for a rounding measurement
            state = state * 6364136223846793005ULL + 1442695040888963407ULL;
            sum += static_cast<double>(state >> 11U) / static_cast<double>(1ULL << 53U) - 0.5;
        }
        input[i] = static_cast<float>(sum);
    }
    return input;
}

[[nodiscard]] std::vector<double> referenceAverage(std::span<const float> input, std::size_t window) {
    std::vector<double> output(input.size());
    for (std::size_t n = 0UZ; n < input.size(); ++n) {
        const std::size_t first = n + 1UZ >= window ? n + 1UZ - window : 0UZ;
        double            sum   = 0.0;
        for (std::size_t at = first; at <= n; ++at) { // ascending, oldest first, in double
            sum += static_cast<double>(input[at]);
        }
        output[n] = sum;
    }
    return output;
}

} // namespace

const boost::ut::suite<"MovingAverage"> movingAverageTests = [] {
    using namespace boost::ut;

    "the startup window is partial and defined"_test = [] {
        MovingAverage<float>     block = makeBlock<float>({{"length", 4U}, {"scale", 1.f}});
        const std::vector<float> input{1.f, 2.f, 3.f, 4.f, 5.f};
        expect(that % (run<float>(block, std::span<const float>(input)) == std::vector<float>{1.f, 3.f, 6.f, 10.f, 14.f}));
    };

    "an impulse produces exactly length outputs"_test = [] {
        constexpr gr::Size_t kWindow = 8U;
        MovingAverage<float> block   = makeBlock<float>({{"length", kWindow}, {"scale", 0.25f}});
        std::vector<float>   input(40UZ, 0.f);
        input[3UZ] = 1.f;

        const std::vector<float> output = run<float>(block, std::span<const float>(input));
        for (std::size_t n = 0UZ; n < output.size(); ++n) {
            const bool inWindow = n >= 3UZ && n < 3UZ + kWindow;
            expect(eq(output[n], inWindow ? 0.25f : 0.f)) << "at " << n;
        }
    };

    "each vector element gets its own average"_test = [] {
        // Three lanes, each a constant of its own, through a window of four. Four equal binary fractions times 0.25
        // sum exactly in float, so the settled lanes read their constants exactly, and the startup reads the partial
        // window of each lane alone.
        constexpr std::size_t          kWidth   = 3UZ;
        constexpr std::size_t          kVectors = 8UZ;
        constexpr std::array<float, 3> kLane{1.f, -2.f, 0.5f};
        std::vector<float>             input(kVectors * kWidth);
        for (std::size_t k = 0UZ; k < kVectors; ++k) {
            std::ranges::copy(kLane, input.begin() + static_cast<std::ptrdiff_t>(k * kWidth));
        }

        MovingAverage<float>     block  = makeBlock<float>({{"length", 4U}, {"scale", 0.25f}, {"vlen", static_cast<gr::Size_t>(kWidth)}});
        const std::vector<float> output = run<float>(block, std::span<const float>(input));
        std::vector<float>       want(input.size());
        for (std::size_t k = 0UZ; k < kVectors; ++k) {
            for (std::size_t e = 0UZ; e < kWidth; ++e) {
                want[k * kWidth + e] = static_cast<float>(std::min(k + 1UZ, 4UZ)) * kLane[e] * 0.25f;
            }
        }
        expect(that % (output == want));
    };

    "a live length change takes effect at a defined sample and reseeds there"_test = [] {
        constexpr std::size_t    kSwitch = 1000UZ;
        const std::vector<float> input   = pseudoRandom(3000UZ);

        const auto drive = [&input](std::size_t chunkSize) {
            MovingAverage<float> block = makeBlock<float>({{"length", 8U}, {"scale", 1.f}});
            std::vector<float>   first = run<float>(block, std::span<const float>(input).first(kSwitch), chunkSize);
            expect(gr::testing::setAndApply(block, {{"length", 4U}}).empty()) << "the change is taken";
            std::vector<float> second = run<float>(block, std::span<const float>(input).subspan(kSwitch), chunkSize);
            first.insert(first.end(), second.begin(), second.end());
            return first;
        };

        const std::vector<float> want = drive(0UZ);
        double                   sum  = 0.0;
        for (std::size_t k = 0UZ; k < 4UZ; ++k) { // real history, summed fresh at the sample the change lands on
            sum += static_cast<double>(input[kSwitch - 3UZ + k]);
        }
        expect(lt(std::abs(static_cast<double>(want[kSwitch]) - sum), 1e-5)) << "the first output after the change is a full new window";
        expect(gt(std::abs(static_cast<double>(want[kSwitch - 1UZ]) - sum), 1e-5)) << "and the sample before it is still the old one";

        for (const std::size_t chunkSize : {1UZ, 7UZ, 4096UZ}) {
            expect(std::ranges::equal(drive(chunkSize), want)) << "chunk size " << chunkSize << " across the change";
        }
    };

    "the reseed keeps the drift bounded"_test = [] {
        constexpr std::size_t    kWindow = 64UZ;
        const std::vector<float> input   = pseudoRandom(1000000UZ);

        const std::vector<double> want = referenceAverage(std::span<const float>(input), kWindow);

        const auto drift = [&input, &want](gr::Size_t interval) {
            MovingAverage<float>     block = makeBlock<float>({{"length", static_cast<gr::Size_t>(kWindow)}, {"scale", 1.f}, {"reseed_interval", interval}});
            const std::vector<float> got   = run<float>(block, std::span<const float>(input), 997UZ);
            double                   worst = 0.0;
            for (std::size_t n = 0UZ; n < got.size(); ++n) {
                worst = std::max(worst, std::abs(static_cast<double>(got[n]) - want[n]));
            }
            return worst;
        };

        const double reseeded  = drift(kReseed);
        const double unbounded = drift(1000000000U); // no reseed inside a million samples
        std::println("MovingAverage drift over 1e6 samples: {:.3e} at R = {}, {:.3e} with no reseed", reseeded, kReseed, unbounded);
        expect(lt(reseeded, 5.2e-5)) << "the bound is a factor of two above the drift this accumulator shows";
        expect(gt(unbounded, 2.0 * reseeded)) << "and the reseed is what holds it there";
    };

    "a zero length, reseed_interval or vlen is refused"_test = [] {
        expect(gr::testing::initRefused<MovingAverage<float>>({{"length", 0U}})) << "zero length";
        expect(gr::testing::initRefused<MovingAverage<float>>({{"reseed_interval", 0U}})) << "zero reseed_interval";
        expect(gr::testing::initRefused<MovingAverage<float>>({{"vlen", 0U}})) << "zero vlen";

        MovingAverage<float> block = makeBlock<float>({{"length", 8U}});
        expect(gr::testing::refusesAll(block, {{"length", 0U}})) << "a set refuses it too";
        expect(eq(block.settings.length.value, 8U)) << "and the block keeps its window";
    };

    "nanoseconds per sample"_test = [] {
        if (std::getenv("ENABLE_BENCHMARK_TESTS") == nullptr) {
            return; // opt-in, since a throughput figure needs a controlled run
        }
        using Clock = std::chrono::steady_clock;

        const std::vector<float> x = pseudoRandom(1UZ << 16);
        std::vector<float>       y(x.size());

        struct Arm {
            const char*      label;
            gr::property_map settings;
        };
        const Arm     kArms[]  = {{"MovingAverage<float> N=16", {{"length", 16U}, {"scale", 1.f / 16.f}}}, {"MovingAverage<float> N=1024", {{"length", 1024U}, {"scale", 1.f / 1024.f}}}};
        constexpr int kRepeats = 7;

        std::vector<MovingAverage<float>> blocks;
        for (const Arm& arm : kArms) {
            blocks.push_back(makeBlock<float>(arm.settings));
        }

        std::vector<double> best(std::size(kArms), 1e30);
        std::vector<double> worst(std::size(kArms), 0.0);
        for (int repeat = 0; repeat < kRepeats; ++repeat) { // arms interleaved, so a thermal drift moves all of them
            for (std::size_t a = 0UZ; a < std::size(kArms); ++a) {
                const auto start = Clock::now();
                std::ignore      = blocks[a].processBulk(std::span<const float>(x), std::span<float>(y));
                const double ns  = static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count()) / static_cast<double>(x.size());
                best[a]          = std::min(best[a], ns);
                worst[a]         = std::max(worst[a], ns);
            }
        }
        for (std::size_t a = 0UZ; a < std::size(kArms); ++a) {
            std::println("{}: best {:.3f} ns/sample, spread {:.3f} ns", kArms[a].label, best[a], worst[a] - best[a]);
        }
    };
};

int main() { /* tests are automatically registered and run */ }
