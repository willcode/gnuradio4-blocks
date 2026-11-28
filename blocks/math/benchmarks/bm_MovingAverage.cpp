#include <benchmark.hpp>

#include <gnuradio-4.0/testing/BenchInterleaved.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <gnuradio-4.0/math/MovingAverage.hpp>

namespace {

constexpr std::size_t kSamples = 65536UZ;
constexpr std::size_t kRounds  = 200UZ;

std::vector<float> generateInput() {
    std::vector<float> input(kSamples);
    for (std::size_t i = 0UZ; i < kSamples; ++i) {
        input[i] = -1.f + 2.f * static_cast<float>((i * 7919UZ) % 1000UZ) / 1000.f; // values between -1 and 1
    }
    return input;
}

[[nodiscard]] gr::blocks::math::MovingAverage<float> makeBlock(gr::Size_t length) {
    gr::blocks::math::MovingAverage<float> block({{"length", length}, {"scale", 1.f / static_cast<float>(length)}});
    if (!block.check({}).has_value()) {
        std::fprintf(stderr, "MovingAverage length %u: the block refused its settings\n", static_cast<unsigned>(length));
        std::_Exit(1);
    }
    return block;
}

} // namespace

int main() {
    const std::vector<float> in = generateInput();
    std::vector<float>       out(kSamples);
    auto                     short16  = makeBlock(16U);
    auto                     long1024 = makeBlock(1024U);
    const auto               pass     = [&in, &out](gr::blocks::math::MovingAverage<float>& block) {
        std::ignore = block.processBulk(std::span<const float>(in), std::span<float>(out));
        ::benchmark::force_to_memory(out);
        return 0.0;
    };
    std::vector<gr::blocks::testing::bench::Arm> arms;
    arms.emplace_back("MovingAverage<float32> length 16", [&] { return pass(short16); });
    arms.emplace_back("MovingAverage<float32> length 1024", [&] { return pass(long1024); });
    gr::blocks::testing::bench::report(std::span<gr::blocks::testing::bench::Arm>(arms), kSamples, kRounds);
    std::fflush(stdout);
    std::_Exit(0);
}
