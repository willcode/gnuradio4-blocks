#include <benchmark.hpp>

#include <gnuradio-4.0/testing/BenchInterleaved.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <tuple>
#include <vector>

#include <gnuradio-4.0/math/Reduce.hpp>

namespace {

constexpr std::size_t kSamples = 65536UZ;
constexpr std::size_t kRounds  = 200UZ;

template<typename T>
std::vector<T> generateInput() {
    std::vector<T> input(kSamples);
    for (std::size_t i = 0UZ; i < kSamples; ++i) {
        // values between -10 and 10
        const float value = -10.f + 20.f * static_cast<float>((i * 7919UZ) % 1000UZ) / 1000.f;
        if constexpr (gr::meta::complex_like<T>) {
            input[i] = T(value, 1.f - value);
        } else {
            input[i] = static_cast<T>(value);
        }
    }
    return input;
}

using Arm = gr::blocks::testing::bench::Arm;

// one pass reduces the whole input in groups of n, as one processBulk call over whole groups does
template<template<typename> typename TAlias, typename T>
Arm makeArm(std::string name, std::size_t n) {
    using TBlock = TAlias<T>;
    using R      = typename TBlock::R;
    struct State {
        std::vector<T> in  = generateInput<T>();
        std::vector<R> out = std::vector<R>{};
        TBlock         block{};
    };
    auto state = std::make_shared<State>();
    state->out.resize(kSamples / n);
    return Arm{std::move(name), [state] {
                   std::ignore = state->block.reduceGroups(std::span<const T>(state->in), std::span<R>(state->out));
                   ::benchmark::force_to_memory(state->out);
                   return 0.0;
               }};
}

} // namespace

int main() {
    using namespace gr::blocks::math;
    std::array arms{makeArm<Sum, float>("Sum<float32> n 4", 4UZ), makeArm<Sum, float>("Sum<float32> n 64", 64UZ), makeArm<Max, float>("Max<float32> n 4", 4UZ), makeArm<Max, float>("Max<float32> n 64", 64UZ), makeArm<Rms, std::complex<float>>("Rms<complex<float32>> n 64", 64UZ)};

    // interleaved arms, one pass of each in turn, the warm-up passes dropped
    gr::blocks::testing::bench::report(std::span<Arm>(arms), kSamples, kRounds);
    std::fflush(stdout);
    std::_Exit(0);
}
