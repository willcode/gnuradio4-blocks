#include <boost/ut.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <future>
#include <memory>
#include <span>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

#include <gnuradio-4.0/BlockRegistry.hpp>
#include <gnuradio-4.0/Graph_yaml_importer.hpp>
#include <gnuradio-4.0/PluginLoader.hpp>
#include <gnuradio-4.0/Scheduler.hpp>

#include <gnuradio-4.0/basic/DataSink.hpp>
#include <gnuradio-4.0/basic/GraphBridge.hpp>

#include <gnuradio-4.0/GrBasicBlocks.hpp>
#include <gnuradio-4.0/GrMathBlocks.hpp>

// The two halves of one flow graph, in two files and two schedulers. The bridge name both files carry is their only
// link. The halves arrive through the YAML importer as `gr::Graph`, and neither is reachable here as a typed block.
// The registry lets an application that exported the graph get its ring back without a cast. Its loader does not
// include this header.

namespace {

using namespace std::chrono_literals;

constexpr auto        kDeliveryTimeout = 5s;
constexpr std::size_t kWanted          = 16384UZ;
constexpr std::size_t kCapacity        = 1UZ << 16U;

[[nodiscard]] std::string producerGraph(std::string_view bridgeName) {
    return std::format(R"(
blocks:
  - id: gr::blocks::basic::SignalGenerator<complex<float32>>
    parameters:
      name: iq_source
      sample_rate: !!float32 1000000.0
      signal_type: sin
      tone_frequency: !!float32 10000.0
      amplitude: !!float32 1.0
      chunk_size: !!uint32 4096
  - id: gr::blocks::basic::BridgeSink
    parameters:
      name: bridge_out
      bridge_name: {}
connections:
  - [iq_source, out, bridge_out, in]
)",
        bridgeName);
}

[[nodiscard]] std::string consumerGraph(std::string_view bridgeName, std::string_view signalName) {
    return std::format(R"(
blocks:
  - id: gr::blocks::basic::BridgeSource
    parameters:
      name: bridge_in
      bridge_name: {}
  - id: gr::blocks::math::Real<complex<float32>>
    parameters:
      name: real_part
  - id: gr::blocks::basic::DataSink<float32>
    parameters:
      name: level_sink
      signal_name: {}
connections:
  - [bridge_in, out, real_part, in]
  - [real_part, out, level_sink, in]
)",
        bridgeName, signalName);
}

/// @brief A scheduler running its graph on its own thread, stopped when the test is done with it.
struct Runner {
    gr::scheduler::Simple<>                     scheduler;
    std::future<std::expected<void, gr::Error>> finished;

    explicit Runner(gr::Graph&& graph) {
        boost::ut::expect(scheduler.exchange(std::move(graph)).has_value()) << boost::ut::fatal;
        finished = std::async(std::launch::async, [this] { return scheduler.runAndWait(); });
    }

    Runner(const Runner&)            = delete;
    Runner& operator=(const Runner&) = delete;

    void stop() {
        if (finished.valid()) {
            scheduler.requestStop();
            const auto result = finished.get();
            boost::ut::expect(result.has_value()) << (result.has_value() ? std::string{} : result.error().message);
        }
    }

    ~Runner() { stop(); }
};

/// @brief Enters the blocks of the basic and math families into the global registry.
///
/// A graph names its blocks by id, and the loader finds them in the registry. Each block library registers its blocks
/// when it is loaded. An as-needed link leaves out a shared library that supplies no symbol the binary uses. A static
/// link leaves out an archive member that supplies none. The blocks of a library left out are never registered. The
/// call to each library's init function takes a symbol from it and registers its blocks. A block registered twice keeps
/// one entry.
void registerGraphFamilies() {
    gr::BlockRegistry& registry = gr::globalBlockRegistry();
    gr::blocklib::initGrBasicBlocks(registry);
    gr::blocklib::initGrMathBlocks(registry);
}

} // namespace

const boost::ut::suite<"graph bridge registry"> bridgeRegistryTests = [] {
    using namespace boost::ut;
    using namespace gr::blocks::basic;

    registerGraphFamilies();

    "two loaded graphs joined only by the bridge name carry the stream across"_test = [] {
        constexpr std::string_view kBridge = "qa_bridge_stream";
        constexpr std::string_view kSignal = "qa_bridge_level";

        auto ring = std::make_shared<BridgeState>();
        ring->configure(kCapacity);
        expect(globalBridgeRegistry().publish(kBridge, ring).has_value()) << fatal;

        auto consumer = gr::loadGrc(gr::globalPluginLoader(), consumerGraph(kBridge, kSignal));
        auto producer = gr::loadGrc(gr::globalPluginLoader(), producerGraph(kBridge));

        Runner consuming(std::move(*consumer));
        Runner producing(std::move(*producer));

        std::shared_ptr<StreamingPoller<float>> poller;
        std::vector<float>                      samples;

        const auto deadline = std::chrono::steady_clock::now() + kDeliveryTimeout;
        bool       enough   = false;
        while (!enough && std::chrono::steady_clock::now() < deadline) {
            if (poller == nullptr) {
                poller = globalDataSinkRegistry().getStreamingPoller<float>(DataSinkQuery::signalName(std::string{kSignal}), {.overflowPolicy = OverflowPolicy::Drop});
                std::this_thread::sleep_for(2ms);
                continue;
            }
            while (poller->process([&samples](std::span<const float> data) { samples.insert(samples.end(), data.begin(), data.end()); })) {
            }
            enough = samples.size() >= kWanted;
            if (!enough) {
                std::this_thread::sleep_for(2ms);
            }
        }
        producing.stop();
        consuming.stop();

        expect(enough) << std::format("{} of {} samples crossed the bridge", samples.size(), kWanted) << fatal;

        float highest = 0.0f;
        for (const float sample : samples) {
            expect(le(std::abs(sample), 1.0f + 1e-5f)) << std::format("a sample of {:.6f} arrived, past the generator's amplitude", sample);
            highest = std::max(highest, std::abs(sample));
        }
        expect(ge(highest, 0.5f)) << "every sample that crossed was near zero; the tone did not cross intact";

        const auto counters = globalBridgeRegistry().counters(kBridge);
        expect(counters.has_value()) << fatal;
        expect(eq(counters->capacity, kCapacity));

        globalBridgeRegistry().withdraw(kBridge);
        expect(globalBridgeRegistry().find(kBridge) == nullptr);
    };

    "a name carries one ring, and publishing it twice is refused"_test = [] {
        constexpr std::string_view kBridge = "qa_bridge_once";

        auto first = std::make_shared<BridgeState>();
        first->configure(64UZ);
        expect(globalBridgeRegistry().publish(kBridge, first).has_value()) << fatal;

        const std::expected<void, gr::Error> second = globalBridgeRegistry().publish(kBridge, std::make_shared<BridgeState>());
        expect(!second.has_value()) << "a second publish under the name is refused";
        expect(globalBridgeRegistry().find(kBridge) == first) << "the refused publish replaced the ring already there";

        globalBridgeRegistry().withdraw(kBridge);
        expect(globalBridgeRegistry().find(kBridge) == nullptr);
        expect(!globalBridgeRegistry().counters(kBridge).has_value());
    };

    "a block naming an unpublished bridge refuses, naming itself and the bridge"_test = [] {
        gr::property_map settings;
        settings["name"]        = std::string("consumer_end");
        settings["bridge_name"] = std::string("qa_bridge_absent");

        BridgeSource source(settings);

        std::string refusal;
        try {
            source.init(source.progress);
        } catch (const gr::exception& error) {
            refusal = error.message;
        }
        expect(!refusal.empty()) << "an unpublished bridge name was taken in silence, which a DONE cannot be told from";
        expect(refusal.find("consumer_end") != std::string::npos) << refusal;
        expect(refusal.find("qa_bridge_absent") != std::string::npos) << refusal;
        expect(source.bridge == nullptr);
    };

    "a block joined by name joins its ring again when it starts after a stop"_test = [] {
        using enum gr::lifecycle::State;
        constexpr std::string_view kBridge = "qa_bridge_restart";

        auto ring = std::make_shared<BridgeState>();
        ring->configure(8UZ);
        expect(globalBridgeRegistry().publish(kBridge, ring).has_value()) << fatal;

        gr::property_map settings;
        settings["bridge_name"] = std::string(kBridge);
        BridgeSource source(settings);
        BridgeSink   sink(settings);
        source.init(source.progress);
        sink.init(sink.progress);

        const auto restart = [](auto& block) {
            for (const gr::lifecycle::State next : {RUNNING, REQUESTED_STOP, STOPPED, INITIALISED, RUNNING}) {
                if (!block.changeStateTo(next).has_value()) {
                    return false;
                }
            }
            return true;
        };
        expect(restart(source)) << fatal;
        expect(restart(sink)) << fatal;
        expect(source.bridge == ring) << "the source reads the named ring in its second run";
        expect(sink.bridge == ring) << "the sink writes the named ring in its second run";

        std::ignore = source.changeStateTo(REQUESTED_STOP);
        std::ignore = sink.changeStateTo(REQUESTED_STOP);
        globalBridgeRegistry().withdraw(kBridge);
    };
};

int main() { return boost::ut::cfg<boost::ut::override>.run(); }
