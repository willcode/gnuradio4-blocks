/* The recipes gate. Every recipe listed in blocks/recipes/index.yaml loads through the
 * standard YAML definitions machinery. It instantiates as a composite block with its
 * exported ports in place. A recipe is data, and this test checks it. A general recipe's
 * required parameters are part of its contract. Instantiating it with no parameters must
 * refuse by name. Instantiating it with the parameters must derive the interior settings,
 * and derive them again when a parameter changes live. */
#include <atomic>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdlib>
#include <expected>
#include <filesystem>
#include <format>
#include <limits>
#include <mutex>
#include <numbers>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <boost/ut.hpp>

#include <fstream>
#include <sstream>

#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <gnuradio-4.0/BlockRegistry.hpp>
#include <gnuradio-4.0/Graph_yaml_importer.hpp>
#include <gnuradio-4.0/PluginLoader.hpp>
#include <gnuradio-4.0/Scheduler.hpp>

#include <gnuradio-4.0/GrAnalogBlocks.hpp>
#include <gnuradio-4.0/GrAx25Blocks.hpp>
#include <gnuradio-4.0/GrBasicBlocks.hpp>
#include <gnuradio-4.0/GrDigitalBlocks.hpp>
#include <gnuradio-4.0/GrFecBlocks.hpp>
#include <gnuradio-4.0/GrFileIoBlocks.hpp>
#include <gnuradio-4.0/GrFilterBlocks.hpp>
#include <gnuradio-4.0/GrMathBlocks.hpp>
#include <gnuradio-4.0/GrOfdmBlocks.hpp>
#include <gnuradio-4.0/GrSyncBlocks.hpp>
#ifdef GNURADIO4_HAVE_NETWORK_BLOCKS
#include <gnuradio-4.0/GrNetworkBlocks.hpp>
#endif // GNURADIO4_HAVE_NETWORK_BLOCKS

#include <gnuradio-4.0/algorithm/digital/Scrambler.hpp>
#include <gnuradio-4.0/algorithm/fec/Convolutional.hpp>
#include <gnuradio-4.0/algorithm/fec/ReedSolomon.hpp>
#include <gnuradio-4.0/algorithm/filter/FilterDesign.hpp>
#include <gnuradio-4.0/analog/FmEmphasis.hpp>
#include <gnuradio-4.0/ax25/Kiss.hpp>
#include <gnuradio-4.0/digital/AccessCodeCorrelator.hpp>
#include <gnuradio-4.0/digital/DelimiterExtractor.hpp>
// the socket legs need the optional network family
#ifdef GNURADIO4_HAVE_NETWORK_BLOCKS
#include <gnuradio-4.0/network/TcpByteIo.hpp>
#endif // GNURADIO4_HAVE_NETWORK_BLOCKS

#include <gnuradio-4.0/recipes/KissFileRead.hpp>
#include <gnuradio-4.0/recipes/KissFileWrite.hpp>
#ifdef GNURADIO4_HAVE_NETWORK_BLOCKS
#include <gnuradio-4.0/recipes/KissServe.hpp>
#endif // GNURADIO4_HAVE_NETWORK_BLOCKS
#include <gnuradio-4.0/recipes/KissStreamDecode.hpp>
#include <gnuradio-4.0/recipes/NbfmDemod.hpp>
#include <gnuradio-4.0/recipes/NbfmTransmit.hpp>
#include <gnuradio-4.0/recipes/WbfmMonoDemod.hpp>
#include <gnuradio-4.0/recipes/WbfmTransmit.hpp>
#include <gnuradio-4.0/testing/TagMonitors.hpp>

#include "RecipeHeaderEmitter.hpp"

namespace qa_recipes {

/// @brief Enters the blocks of every linked family into the global registry.
///
/// A recipe names its blocks by id. A shared library registers its blocks only when the binary takes a symbol from it,
/// and an as-needed link drops a library that supplies none. Each init call takes a symbol from its library and
/// registers its blocks. Without a call, the recipes that name those blocks fail to load. A block registered twice keeps
/// one entry.
void registerLinkedFamilies() {
    gr::BlockRegistry& registry = gr::globalBlockRegistry();
    std::size_t        failed   = 0UZ;
    failed += gr::blocklib::initGrAnalogBlocks(registry);
    failed += gr::blocklib::initGrAx25Blocks(registry);
    failed += gr::blocklib::initGrBasicBlocks(registry);
    failed += gr::blocklib::initGrDigitalBlocks(registry);
    failed += gr::blocklib::initGrFecBlocks(registry);
    failed += gr::blocklib::initGrFileIoBlocks(registry);
    failed += gr::blocklib::initGrFilterBlocks(registry);
    failed += gr::blocklib::initGrMathBlocks(registry);
    failed += gr::blocklib::initGrOfdmBlocks(registry);
    failed += gr::blocklib::initGrSyncBlocks(registry);
#ifdef GNURADIO4_HAVE_NETWORK_BLOCKS
    failed += gr::blocklib::initGrNetworkBlocks(registry);
#endif // GNURADIO4_HAVE_NETWORK_BLOCKS
    if (failed) {
        std::print("Warning: Failed to init {} blocks\n", failed);
    }
}

/// The recipes directory, which the test run hands over through the environment.
[[nodiscard]] std::string recipesSourcePath() {
    const char* path = std::getenv("RECIPES_SOURCE_PATH");
    boost::ut::expect(path != nullptr && *path != '\0') << "RECIPES_SOURCE_PATH is not set" << boost::ut::fatal;
    return path;
}

/// Runs `scheduler` until its graph ends. Under Emscripten the run takes a thread of its own. fileio refuses to block
/// the main WASM thread.
std::expected<void, gr::Error> runToEnd(gr::scheduler::Simple<>& scheduler) {
#ifdef __EMSCRIPTEN__
    std::expected<void, gr::Error> finished;
    std::thread                    worker([&scheduler, &finished] { finished = scheduler.runAndWait(); });
    worker.join();
    return finished;
#else
    return scheduler.runAndWait();
#endif
}

gr::PluginLoader makeRecipeLoader() {
    static gr::SchedulerRegistry          schedulerRegistry;
    static const std::vector<std::string> paths{recipesSourcePath()};
    return gr::PluginLoader(gr::globalBlockRegistry(), schedulerRegistry, paths);
}

// exportedInputPorts()/exportedOutputPorts() return a nested map:
//   { blockUniqueName -> { internalPortName -> { "exportedName" -> name } } }
std::vector<std::string> exportedNames(const gr::property_map& portsMap) {
    std::vector<std::string> names;
    for (const auto& [blockName, portInfoValue] : portsMap) {
        const auto* portMap = portInfoValue.get_if<gr::property_map>();
        if (portMap == nullptr) {
            continue;
        }
        for (const auto& [internalName, exportInfoValue] : *portMap) {
            const auto* exportMap = exportInfoValue.get_if<gr::property_map>();
            if (exportMap == nullptr) {
                continue;
            }
            if (const auto it = exportMap->find("exportedName"); it != exportMap->end()) {
                names.emplace_back(it->second.value_or(std::string_view{}));
            }
        }
    }
    return names;
}

[[nodiscard]] std::shared_ptr<gr::BlockModel> interiorByName(const std::shared_ptr<gr::BlockModel>& composite, std::string_view name) {
    if (composite == nullptr || composite->graph() == nullptr) {
        return nullptr;
    }
    for (const auto& candidate : composite->graph()->blocks()) {
        if (candidate->name() == name) {
            return candidate;
        }
    }
    return nullptr;
}

[[nodiscard]] double numericOf(const gr::pmt::Value& value) { return gr::recipe::detail::doubleOf(value).value_or(0.0); }

[[nodiscard]] std::string stringOf(const gr::pmt::Value& value) { return std::string(value.value_or(std::string_view{})); }

/// the value a block holds for @p key, empty when the read holds none
[[nodiscard]] std::optional<gr::pmt::Value> settingOf(const std::shared_ptr<gr::BlockModel>& block, std::string_view key) {
    const std::expected<gr::settings::Value, gr::settings::Rejected> read = block->get(key);
    if (!read.has_value() || !read->isValue()) {
        return std::nullopt;
    }
    return read->value;
}

/// a call on a recipe composite's parameters that waits for no inner block, its refusal as one error
[[nodiscard]] std::expected<void, gr::Error> setParameters(const std::shared_ptr<gr::BlockModel>& composite, const gr::property_map& changes) {
    const std::expected<gr::settings::Values, gr::settings::Rejected> result = composite->set(changes, gr::settings::noWait);
    if (!result.has_value()) {
        return std::unexpected(gr::Error(gr::settings::describeRejected(result.error())));
    }
    return {};
}

/// the amplitude of one frequency in a real stream, and its share of the stream's mean square
struct ToneReading {
    double amplitude{};
    double powerShare{};
};

/// A single-frequency DFT bin evaluated at an arbitrary frequency, so the reading does not depend on the
/// window length landing on a transform grid.
[[nodiscard]] ToneReading readTone(std::span<const float> samples, double frequency, double sampleRate) {
    double real  = 0.0;
    double imag  = 0.0;
    double power = 0.0;
    for (std::size_t i = 0UZ; i < samples.size(); ++i) {
        const double angle = 2.0 * std::numbers::pi * frequency * static_cast<double>(i) / sampleRate;
        const double value = static_cast<double>(samples[i]);
        real += value * std::cos(angle);
        imag -= value * std::sin(angle);
        power += value * value;
    }
    const double count      = static_cast<double>(samples.size());
    const double meanSquare = power / count;
    const double amplitude  = 2.0 * std::hypot(real, imag) / count;
    return {amplitude, meanSquare > 0.0 ? 0.5 * amplitude * amplitude / meanSquare : 0.0};
}

/// @brief The gain at @p frequency of the first-order section `y[n] = b0*x[n] + b1*x[n-1] + p*y[n-1]` at @p sampleRate.
[[nodiscard]] double sectionGain(const gr::blocks::analog::detail::EmphasisSection& section, double frequency, double sampleRate) {
    const std::complex<double> delay = std::polar(1.0, -2.0 * std::numbers::pi * frequency / sampleRate);
    return std::abs((section.b0 + section.b1 * delay) / (1.0 - section.p * delay));
}

/// @brief Runs @p audio through a transmit composite into a receive composite and returns the received audio.
template<typename TTransmit, typename TReceive>
[[nodiscard]] std::vector<float> runLoopback(const typename TTransmit::Parameters& transmitParameters, const typename TReceive::Parameters& receiveParameters, const std::vector<float>& audio) {
    using gr::blocks::testing::ProcessFunction;

    gr::Graph         graph;
    gr::Tensor<float> values(audio.begin(), audio.end());
    auto&             source   = graph.emplaceBlock<gr::blocks::testing::TagSource<float, ProcessFunction::USE_PROCESS_BULK>>({{"n_samples_max", static_cast<gr::Size_t>(audio.size())}, {"values", values}, {"mark_tag", false}});
    const auto        transmit = TTransmit::emplace(graph, transmitParameters);
    const auto        receive  = TReceive::emplace(graph, receiveParameters);
    auto&             sink     = graph.emplaceBlock<gr::blocks::testing::TagSink<float, ProcessFunction::USE_PROCESS_BULK>>({{"name", "audio"}});
    boost::ut::expect(transmit != nullptr && receive != nullptr) << boost::ut::fatal;

    const auto sourceModel = gr::graph::findBlock(graph, source);
    const auto sinkModel   = gr::graph::findBlock(graph, sink);
    boost::ut::expect(sourceModel.has_value() && sinkModel.has_value()) << boost::ut::fatal;
    boost::ut::expect(graph.connect(*sourceModel, gr::PortDefinition{"out"}, transmit, gr::PortDefinition{"in"}).has_value());
    boost::ut::expect(graph.connect(transmit, gr::PortDefinition{"out"}, receive, gr::PortDefinition{"in"}).has_value());
    boost::ut::expect(graph.connect(receive, gr::PortDefinition{"out"}, *sinkModel, gr::PortDefinition{"in"}).has_value());

    gr::scheduler::Simple scheduler;
    boost::ut::expect(scheduler.exchange(std::move(graph)).has_value()) << boost::ut::fatal;
    const auto finished = runToEnd(scheduler);
    boost::ut::expect(finished.has_value()) << (finished.has_value() ? std::string{} : finished.error().message);
    return std::vector<float>(sink._samples.begin(), sink._samples.end());
}

/// @brief A sine of @p amplitude at @p frequency, @p n samples at @p sampleRate.
[[nodiscard]] std::vector<float> sineTone(std::size_t n, double amplitude, double frequency, double sampleRate) {
    std::vector<float> tone(n);
    for (std::size_t i = 0UZ; i < n; ++i) {
        tone[i] = static_cast<float>(amplitude * std::sin(2.0 * std::numbers::pi * frequency * static_cast<double>(i) / sampleRate));
    }
    return tone;
}

/// @brief Runs @p name over @p input under the scheduler and returns what the sink received.
///
/// A recipe's numbers mean something only if the chain they configure demodulates. Each functional case below runs
/// through a real graph.
template<typename TIn, typename TOut>
[[nodiscard]] std::vector<TOut> runRecipe(std::string_view name, const gr::property_map& parameters, const std::vector<TIn>& input) {
    using gr::blocks::testing::ProcessFunction;

    auto loader    = makeRecipeLoader();
    auto composite = loader.instantiate(std::string(name), parameters);
    boost::ut::expect(composite != nullptr) << name << boost::ut::fatal;

    gr::Graph       graph;
    gr::Tensor<TIn> values(input.begin(), input.end());
    auto&           source = graph.emplaceBlock<gr::blocks::testing::TagSource<TIn, ProcessFunction::USE_PROCESS_BULK>>({{"n_samples_max", static_cast<gr::Size_t>(input.size())}, {"values", values}, {"mark_tag", false}});
    auto&           sink   = graph.emplaceBlock<gr::blocks::testing::TagSink<TOut, ProcessFunction::USE_PROCESS_BULK>>({{"name", "recipe_out"}});
    const auto      demod  = graph.addBlock(std::move(composite));

    const auto sourceModel = gr::graph::findBlock(graph, source);
    const auto sinkModel   = gr::graph::findBlock(graph, sink);
    boost::ut::expect(sourceModel.has_value() && sinkModel.has_value()) << boost::ut::fatal;
    boost::ut::expect(graph.connect(*sourceModel, gr::PortDefinition{"out"}, demod, gr::PortDefinition{"in"}).has_value()) << name;
    boost::ut::expect(graph.connect(demod, gr::PortDefinition{"out"}, *sinkModel, gr::PortDefinition{"in"}).has_value()) << name;

    gr::scheduler::Simple scheduler;
    boost::ut::expect(scheduler.exchange(std::move(graph)).has_value()) << boost::ut::fatal;
    const auto finished = runToEnd(scheduler);
    boost::ut::expect(finished.has_value()) << (finished.has_value() ? std::string{} : finished.error().message);
    return std::vector<TOut>(sink._samples.begin(), sink._samples.end());
}

/// @brief A sink for a record-typed recipe output, collecting what the chain publishes.
struct CcsdsRecordSink : gr::Block<CcsdsRecordSink> {
    gr::PortIn<gr::DataSet<std::uint8_t>, gr::Async> in;
    GR_MAKE_REFLECTABLE(CcsdsRecordSink, in);
    std::vector<gr::DataSet<std::uint8_t>> _records;
    [[nodiscard]] gr::work::Status         processBulk(gr::InputSpanLike auto& inSpan) {
        for (const auto& r : inSpan) {
            _records.push_back(r);
        }
        std::ignore = inSpan.consume(inSpan.size());
        return gr::work::Status::OK;
    }
};

// ─── the four KISS recipes, with a record source, an endless byte source and a graph runner ──────────────────────

/// @brief A source of prepared records, feeding a composite's `in` port and reporting DONE once exhausted.
struct KissRecordSource : gr::Block<KissRecordSource> {
    gr::PortOut<gr::DataSet<std::uint8_t>, gr::Async> out;
    GR_MAKE_REFLECTABLE(KissRecordSource, out);
    std::vector<gr::DataSet<std::uint8_t>> _records{};
    std::size_t                            _pos = 0UZ;
    // A chain ending in a socket outlives its own record queue. The peer may still be connecting when the last
    // record is consumed. The source can then idle instead of ending the graph. Left false, it reports DONE, and a
    // graph writing to a file terminates on its own.
    bool _neverDone = false;

    [[nodiscard]] gr::work::Status processBulk(gr::OutputSpanLike auto& outSpan) {
        if (_pos >= _records.size()) {
            outSpan.publish(0UZ);
            return _neverDone ? gr::work::Status::INSUFFICIENT_INPUT_ITEMS : gr::work::Status::DONE;
        }
        const std::size_t n = std::min(outSpan.size(), _records.size() - _pos);
        for (std::size_t i = 0UZ; i < n; ++i) {
            outSpan[i] = _records[_pos + i];
        }
        outSpan.publish(n);
        _pos += n;
        return gr::work::Status::OK;
    }
};

/// @brief One record, its bytes and its carrier timestamp, shaped as the KISS recipes' `in` port expects.
[[nodiscard]] gr::DataSet<std::uint8_t> kissPayload(std::vector<std::uint8_t> bytes, std::int64_t timestamp = 0) {
    gr::DataSet<std::uint8_t> record;
    record.signal_values = std::move(bytes);
    record.extents.push_back(static_cast<std::int32_t>(record.signal_values.size()));
    record.signal_names.emplace_back("kiss");
    record.timing_events.resize(1UZ);
    record.meta_information.resize(1UZ);
    record.timestamp = timestamp;
    return record;
}

// the network family is optional, and the socket legs depend on it
#ifdef GNURADIO4_HAVE_NETWORK_BLOCKS
/// @brief Runs a graph in a background thread until it is stopped.
///
/// `KissServe`'s sink and its I/O thread have no natural end. The test performs the teardown and does not wait for
/// scheduler.runAndWait() to return.
struct KissGraphRunner {
    gr::scheduler::Simple<> scheduler;
    std::thread             worker;

    explicit KissGraphRunner(gr::Graph&& graph) {
        boost::ut::expect(scheduler.exchange(std::move(graph)).has_value());
        worker = std::thread([this] { std::ignore = scheduler.runAndWait(); });
    }
    KissGraphRunner(const KissGraphRunner&)            = delete;
    KissGraphRunner& operator=(const KissGraphRunner&) = delete;

    void stop() {
        scheduler.requestStop();
        if (worker.joinable()) {
            worker.join();
        }
    }
    ~KissGraphRunner() { stop(); }
};

template<typename F>
[[nodiscard]] bool kissWaitUntil(F&& ready, std::chrono::milliseconds deadline = std::chrono::milliseconds(8000)) {
    const auto until = std::chrono::steady_clock::now() + deadline;
    while (std::chrono::steady_clock::now() < until) {
        if (ready()) {
            return true;
        }
        std::this_thread::yield();
    }
    return ready();
}

/// @brief An ephemeral loopback port, taken from a throwaway socket bound to port 0.
///
/// The socket reads back the port the kernel chose and closes. `KissServe`'s own listener can then bind that port a
/// moment later.
[[nodiscard]] std::uint16_t reserveKissPort() {
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    boost::ut::expect(fd >= 0) << "could not open a socket to reserve a port";
    ::sockaddr_in address{};
    address.sin_family      = AF_INET;
    address.sin_addr.s_addr = ::htonl(INADDR_LOOPBACK);
    address.sin_port        = 0;
    boost::ut::expect(::bind(fd, reinterpret_cast<const ::sockaddr*>(&address), static_cast<::socklen_t>(sizeof(address))) == 0);
    ::socklen_t length = static_cast<::socklen_t>(sizeof(address));
    boost::ut::expect(::getsockname(fd, reinterpret_cast<::sockaddr*>(&address), &length) == 0);
    const std::uint16_t port = ::ntohs(address.sin_port);
    std::ignore              = ::close(fd);
    return port;
}

/// @brief A byte-stream sink whose collection the test thread may read while the graph is still running.
struct KissByteSink : gr::Block<KissByteSink> {
    gr::PortIn<std::uint8_t> in;
    GR_MAKE_REFLECTABLE(KissByteSink, in);

    mutable std::mutex        _mutex;
    std::vector<std::uint8_t> _bytes{};

    [[nodiscard]] std::size_t count() const {
        std::lock_guard lock(_mutex);
        return _bytes.size();
    }

    [[nodiscard]] std::vector<std::uint8_t> take() const {
        std::lock_guard lock(_mutex);
        return _bytes;
    }

    [[nodiscard]] gr::work::Status processBulk(gr::InputSpanLike auto& inSpan) {
        {
            std::lock_guard lock(_mutex);
            for (std::size_t i = 0UZ; i < inSpan.size(); ++i) {
                _bytes.push_back(inSpan[i]);
            }
        }
        std::ignore = inSpan.consume(inSpan.size());
        return gr::work::Status::OK;
    }
};
#endif // GNURADIO4_HAVE_NETWORK_BLOCKS

/// @brief The bytes `KissFileWrite` writes to a file for @p records.
///
/// The bytes are the KISS-over-SLIP wire form of the encode, frame and flatten chain `KissServe` also carries.
/// @p path is written and then removed.
[[nodiscard]] std::vector<std::uint8_t> kissWireForm(const std::vector<gr::DataSet<std::uint8_t>>& records, gr::property_map writeParameters, const std::string& path) {
    std::filesystem::remove(path);
    writeParameters["file_name"] = std::pmr::string(path);
    writeParameters["mode"]      = std::pmr::string("overwrite");

    auto loader    = makeRecipeLoader();
    auto composite = loader.instantiate("gr::recipes::KissFileWrite", writeParameters);
    boost::ut::expect(composite != nullptr) << boost::ut::fatal;

    gr::Graph graph;
    auto&     source       = graph.emplaceBlock<KissRecordSource>();
    source._records        = records;
    const auto chain       = graph.addBlock(std::move(composite));
    const auto sourceModel = gr::graph::findBlock(graph, source);
    boost::ut::expect(sourceModel.has_value()) << boost::ut::fatal;
    boost::ut::expect(graph.connect(*sourceModel, gr::PortDefinition{"out"}, chain, gr::PortDefinition{"in"}).has_value());

    gr::scheduler::Simple scheduler;
    boost::ut::expect(scheduler.exchange(std::move(graph)).has_value()) << boost::ut::fatal;
    boost::ut::expect(runToEnd(scheduler).has_value());

    std::vector<std::uint8_t> wire;
    {
        std::ifstream in(path, std::ios::binary);
        boost::ut::expect(bool(in)) << boost::ut::fatal;
        wire.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    std::filesystem::remove(path);
    return wire;
}

/// @brief The records `KissFileRead` decodes from @p wire, through a file at @p path that is written and then removed.
[[nodiscard]] std::vector<gr::DataSet<std::uint8_t>> kissReadBack(std::span<const std::uint8_t> wire, gr::property_map readParameters, const std::string& path) {
    {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        boost::ut::expect(bool(out)) << boost::ut::fatal;
        out.write(reinterpret_cast<const char*>(wire.data()), static_cast<std::streamsize>(wire.size()));
    }
    readParameters["file_name"] = std::pmr::string(path);

    auto loader    = makeRecipeLoader();
    auto composite = loader.instantiate("gr::recipes::KissFileRead", readParameters);
    boost::ut::expect(composite != nullptr) << boost::ut::fatal;

    gr::Graph  graph;
    auto&      sink      = graph.emplaceBlock<CcsdsRecordSink>();
    const auto chain     = graph.addBlock(std::move(composite));
    const auto sinkModel = gr::graph::findBlock(graph, sink);
    boost::ut::expect(sinkModel.has_value()) << boost::ut::fatal;
    boost::ut::expect(graph.connect(chain, gr::PortDefinition{"out"}, *sinkModel, gr::PortDefinition{"in"}).has_value());

    gr::scheduler::Simple scheduler;
    boost::ut::expect(scheduler.exchange(std::move(graph)).has_value()) << boost::ut::fatal;
    boost::ut::expect(runToEnd(scheduler).has_value());
    std::filesystem::remove(path);
    return sink._records;
}

/// @brief A deterministic bit stream. A failure then comes from the chain and not from the random draw.
[[nodiscard]] std::vector<int> sourceBits(std::size_t count, std::uint64_t seed = 0x9e3779b97f4a7c15ULL) {
    std::vector<int> bits(count);
    std::uint64_t    state = seed;
    for (int& bit : bits) {
        state ^= state << 13U;
        state ^= state >> 7U;
        state ^= state << 17U;
        bit = static_cast<int>(state & 1ULL);
    }
    return bits;
}

/// @brief The best agreement between the recovered signs and @p bits over lags up to @p maxLag, and its lag.
///
/// Each chain here carries filter and loop delays that the recipe does not compensate. The alignment is therefore
/// searched and not derived. The test measures the agreement and not the lag.
struct Agreement {
    double      fraction = 0.0;
    std::size_t lag      = 0UZ;
    bool        inverted = false;
};

[[nodiscard]] Agreement bestAgreement(std::span<const float> soft, std::span<const int> bits, std::size_t skip, std::size_t maxLag, bool allowInversion) {
    Agreement best;
    for (std::size_t lag = 0UZ; lag <= maxLag; ++lag) {
        for (const bool invert : {false, true}) {
            if (invert && !allowInversion) {
                continue;
            }
            std::size_t matched = 0UZ;
            std::size_t counted = 0UZ;
            for (std::size_t k = skip; k + lag < soft.size() && k < bits.size(); ++k) {
                const int decided = (soft[k + lag] > 0.f) != invert ? 1 : 0;
                matched += decided == bits[k] ? 1UZ : 0UZ;
                ++counted;
            }
            if (counted == 0UZ) {
                continue;
            }
            const double fraction = static_cast<double>(matched) / static_cast<double>(counted);
            if (fraction > best.fraction) {
                best = {fraction, lag, invert};
            }
        }
    }
    return best;
}

/// @brief Phase-continuous binary FSK on a real carrier, the audio a sound card delivers to an AFSK receiver.
[[nodiscard]] std::vector<float> afskAudio(std::span<const int> bits, double sampleRate, double symbolRate, double markHz, double spaceHz) {
    const auto         perSymbol = static_cast<std::size_t>(sampleRate / symbolRate);
    std::vector<float> audio;
    audio.reserve(bits.size() * perSymbol);
    double phase = 0.0;
    for (const int bit : bits) {
        const double tone = bit == 1 ? markHz : spaceHz;
        for (std::size_t n = 0UZ; n < perSymbol; ++n) {
            audio.push_back(static_cast<float>(std::cos(phase)));
            phase += 2.0 * std::numbers::pi * tone / sampleRate;
        }
    }
    return audio;
}

/// @brief Root-raised-cosine shaped BPSK at complex baseband, with a residual carrier offset the receiver must find.
[[nodiscard]] std::vector<std::complex<float>> bpskBaseband(std::span<const int> symbols, std::size_t samplesPerSymbol, double rolloff, double offsetCyclesPerSample, double phase0) {
    const auto shape = gr::filter::fir::design::designRootRaisedCosine(8UZ * samplesPerSymbol + 1UZ, static_cast<double>(samplesPerSymbol), 1.0, rolloff, 1.0).value();

    std::vector<float> impulses(symbols.size() * samplesPerSymbol, 0.f);
    for (std::size_t k = 0UZ; k < symbols.size(); ++k) {
        impulses[k * samplesPerSymbol] = symbols[k] == 1 ? 1.f : -1.f;
    }

    std::vector<std::complex<float>> out(impulses.size());
    for (std::size_t n = 0UZ; n < impulses.size(); ++n) {
        double sum = 0.0;
        for (std::size_t k = 0UZ; k < shape.size() && k <= n; ++k) {
            sum += static_cast<double>(shape[k]) * static_cast<double>(impulses[n - k]);
        }
        const double angle = 2.0 * std::numbers::pi * offsetCyclesPerSample * static_cast<double>(n) + phase0;
        out[n]             = std::complex<float>(static_cast<float>(sum * std::cos(angle)), static_cast<float>(sum * std::sin(angle)));
    }
    return out;
}

/// @brief Runs @p input through the registry blocks and recipes of @p stages in order and returns what the sink
/// received. A stage is a registry name and its parameters.
template<typename TIn, typename TOut>
[[nodiscard]] std::vector<TOut> runChain(const std::vector<std::pair<std::string, gr::property_map>>& stages, const std::vector<TIn>& input) {
    using gr::blocks::testing::ProcessFunction;

    auto            loader = makeRecipeLoader();
    gr::Graph       graph;
    gr::Tensor<TIn> values(input.begin(), input.end());
    auto&           source = graph.emplaceBlock<gr::blocks::testing::TagSource<TIn, ProcessFunction::USE_PROCESS_BULK>>({{"n_samples_max", static_cast<gr::Size_t>(input.size())}, {"values", values}, {"mark_tag", false}});
    auto&           sink   = graph.emplaceBlock<gr::blocks::testing::TagSink<TOut, ProcessFunction::USE_PROCESS_BULK>>({{"name", "chain_out"}});

    const auto sourceModel = gr::graph::findBlock(graph, source);
    const auto sinkModel   = gr::graph::findBlock(graph, sink);
    boost::ut::expect(sourceModel.has_value() && sinkModel.has_value()) << boost::ut::fatal;
    std::shared_ptr<gr::BlockModel> previous = *sourceModel;
    for (const auto& [name, parameters] : stages) {
        auto stage = loader.instantiate(name, parameters);
        boost::ut::expect(stage != nullptr) << name << boost::ut::fatal;
        const auto added = graph.addBlock(std::move(stage));
        boost::ut::expect(graph.connect(previous, gr::PortDefinition{"out"}, added, gr::PortDefinition{"in"}).has_value()) << name;
        previous = added;
    }
    boost::ut::expect(graph.connect(previous, gr::PortDefinition{"out"}, *sinkModel, gr::PortDefinition{"in"}).has_value());

    gr::scheduler::Simple scheduler;
    boost::ut::expect(scheduler.exchange(std::move(graph)).has_value()) << boost::ut::fatal;
    const auto finished = runToEnd(scheduler);
    boost::ut::expect(finished.has_value()) << (finished.has_value() ? std::string{} : finished.error().message);
    return std::vector<TOut>(sink._samples.begin(), sink._samples.end());
}

/// @brief Deterministic bytes, each from the same generator as sourceBits().
[[nodiscard]] std::vector<std::uint8_t> sourceBytes(std::size_t count, std::uint64_t seed) {
    const std::vector<int>    bits = sourceBits(8UZ * count, seed);
    std::vector<std::uint8_t> bytes(count, 0U);
    for (std::size_t i = 0UZ; i < bits.size(); ++i) {
        bytes[i / 8UZ] = static_cast<std::uint8_t>((static_cast<unsigned>(bytes[i / 8UZ]) << 1U) | static_cast<unsigned>(bits[i]));
    }
    return bytes;
}

/// @brief The bytes a receiver's symbol decisions carry, aligned to the source and compared with it.
///
/// The receive chains delay the symbols by their filters and loops, and the alignment is searched over @p maxLag
/// symbols on a window after @p skip. The bytes then rebuilt from the decisions, most significant bit first, must
/// equal the source bytes from the first whole byte after @p skip to the last byte the decisions cover.
struct ByteRecovery {
    std::size_t lag      = 0UZ;
    std::size_t compared = 0UZ;
    std::size_t wrong    = 0UZ;
};

[[nodiscard]] ByteRecovery recoverBytes(std::span<const std::uint8_t> decisions, std::span<const std::uint8_t> source, std::size_t bitsPerSymbol, std::size_t skip, std::size_t maxLag) {
    const std::size_t         perByte = 8UZ / bitsPerSymbol;
    std::vector<std::uint8_t> symbols;
    for (const std::uint8_t byte : source) {
        for (std::size_t j = perByte; j-- > 0UZ;) {
            symbols.push_back(static_cast<std::uint8_t>((byte >> (j * bitsPerSymbol)) & ((1U << bitsPerSymbol) - 1U)));
        }
    }
    ByteRecovery best{0UZ, 0UZ, std::numeric_limits<std::size_t>::max()};
    for (std::size_t lag = 0UZ; lag <= maxLag; ++lag) {
        std::size_t misses = 0UZ;
        for (std::size_t k = skip; k < skip + 200UZ && k + lag < decisions.size() && k < symbols.size(); ++k) {
            misses += decisions[k + lag] != symbols[k] ? 1UZ : 0UZ;
        }
        if (misses < best.wrong) {
            best = {lag, 0UZ, misses};
        }
    }
    ByteRecovery result{best.lag, 0UZ, 0UZ};
    for (std::size_t b = (skip + perByte - 1UZ) / perByte; b < source.size() && (b + 1UZ) * perByte + best.lag <= decisions.size(); ++b) {
        std::uint8_t rebuilt = 0U;
        for (std::size_t j = 0UZ; j < perByte; ++j) {
            rebuilt = static_cast<std::uint8_t>((rebuilt << bitsPerSymbol) | decisions[b * perByte + j + best.lag]);
        }
        ++result.compared;
        result.wrong += rebuilt != source[b] ? 1UZ : 0UZ;
    }
    return result;
}

} // namespace qa_recipes

using namespace qa_recipes;

const boost::ut::suite<"recipes"> RecipeTests = [] {
    using namespace boost::ut;

    registerLinkedFamilies();

    "every indexed recipe loads; bare instantiation succeeds or refuses only for required parameters"_test = [] {
        auto        loader = makeRecipeLoader();
        const auto& defs   = loader.definitionForBlockName();
        expect(!defs.empty()) << "the index listed no recipes, or was not read";
        for (const auto& [name, definition] : defs) {
            const auto bare = gr::detail::instantiateBlockFromYamlDefinition(loader, definition, {});
            if (!bare.has_value()) {
                expect(bare.error().message.contains("recipe_parameter_required")) << name << ": " << bare.error().message;
            }
        }
    };

    "NbfmDemod demands its rate and deviation and derives its discriminator gain"_test = [] {
        auto loader = makeRecipeLoader();

        auto bare = loader.instantiate("gr::recipes::NbfmDemod");
        expect(bare == nullptr) << "the general recipe must not instantiate with hidden defaults";

        gr::property_map parameters;
        parameters["sample_rate"] = 96000.0f;
        parameters["deviation"]   = 5000.0f;
        auto composite            = loader.instantiate("gr::recipes::NbfmDemod", parameters);
        expect(composite != nullptr) << "instantiate with the required parameters";
        if (composite == nullptr) {
            return;
        }

        const auto inputs  = exportedNames(composite->exportedInputPorts());
        const auto outputs = exportedNames(composite->exportedOutputPorts());
        expect(eq(inputs.size(), 1UZ) && eq(outputs.size(), 1UZ));
        expect(std::ranges::find(inputs, "in") != inputs.end() && std::ranges::find(outputs, "out") != outputs.end());

        const auto discriminator = interiorByName(composite, "discriminator");
        expect(discriminator != nullptr);
        if (discriminator == nullptr) {
            return;
        }
        const auto gain = settingOf(discriminator, "gain");
        expect(gain.has_value());
        if (gain.has_value()) {
            expect(eq(static_cast<float>(numericOf(*gain)), static_cast<float>(96000.0 / (2.0 * std::numbers::pi * 5000.0)))) << "the derivation reached the discriminator";
        }
        const auto deemphasis = interiorByName(composite, "deemphasis");
        expect(deemphasis != nullptr);
        if (deemphasis != nullptr) {
            const auto tau = settingOf(deemphasis, "tau");
            expect(tau.has_value());
            if (tau.has_value()) {
                expect(eq(numericOf(*tau), 7.5e-05)) << "the defaulted parameter forwarded";
            }
        }
    };

    "FskDemodAudio demands the rate and the symbol rate, names both when it refuses, and derives its three blocks"_test = [] {
        auto loader = makeRecipeLoader();

        expect(loader.instantiate("gr::recipes::FskDemodAudio") == nullptr) << "the general recipe must not instantiate with hidden defaults";

        // The generic leg above requires only that a refusal carry the family's key. This leg requires that this recipe
        // refuse, and that the message name both parameters a link needs.
        bool        indexed = false;
        const auto& defs    = loader.definitionForBlockName();
        for (const auto& [name, definition] : defs) {
            if (name != "gr::recipes::FskDemodAudio") {
                continue;
            }
            indexed         = true;
            const auto bare = gr::detail::instantiateBlockFromYamlDefinition(loader, definition, {});
            expect(!bare.has_value()) << "a bare instantiation is refused";
            if (!bare.has_value()) {
                const std::string message = bare.error().message;
                expect(message.contains("recipe_parameter_required")) << message;
                expect(message.contains("sample_rate")) << message;
                expect(message.contains("symbol_rate")) << message;
            }
        }
        expect(indexed) << "the recipe is in index.yaml";

        gr::property_map parameters;
        parameters["sample_rate"] = 48000.0f;
        parameters["symbol_rate"] = 9600.0f;
        auto composite            = loader.instantiate("gr::recipes::FskDemodAudio", parameters);
        expect(composite != nullptr) << "instantiate with the required parameters";
        if (composite == nullptr) {
            return;
        }

        const auto inputs  = exportedNames(composite->exportedInputPorts());
        const auto outputs = exportedNames(composite->exportedOutputPorts());
        expect(eq(inputs.size(), 1UZ) && eq(outputs.size(), 1UZ));
        expect(std::ranges::find(inputs, "in") != inputs.end() && std::ranges::find(outputs, "out") != outputs.end());

        // the two derivations the recipe performs, at the 9600-baud packet radio rate it targets
        const auto lowpass = interiorByName(composite, "lowpass");
        expect(lowpass != nullptr);
        if (lowpass != nullptr) {
            const auto cutoff = settingOf(lowpass, "cutoff");
            expect(cutoff.has_value());
            if (cutoff.has_value()) {
                expect(eq(numericOf(*cutoff), 4800.0)) << "the post-detection cutoff is half the symbol rate";
            }
        }
        const auto timing = interiorByName(composite, "timing");
        expect(timing != nullptr);
        if (timing != nullptr) {
            const auto sps = settingOf(timing, "samples_per_symbol");
            expect(sps.has_value());
            if (sps.has_value()) {
                expect(eq(numericOf(*sps), 5.0)) << "9600 baud out of a 48 kHz recording is exactly five samples a symbol";
            }
        }
    };

    "SampleClockOffset turns parts per million into a resampling rate"_test = [] {
        auto loader = makeRecipeLoader();

        // A clock error has a meaningful zero. Unlike the general demodulators, this recipe has defaults and
        // instantiates with no parameters.
        auto nominal = loader.instantiate("gr::recipes::SampleClockOffset");
        expect(nominal != nullptr) << "a defaulted clock offset is a valid, and inert, channel";

        gr::property_map parameters;
        parameters["ppm"] = 20.0;
        auto composite    = loader.instantiate("gr::recipes::SampleClockOffset", parameters);
        expect(composite != nullptr);
        if (composite == nullptr) {
            return;
        }

        const auto inputs  = exportedNames(composite->exportedInputPorts());
        const auto outputs = exportedNames(composite->exportedOutputPorts());
        expect(eq(inputs.size(), 1UZ) && eq(outputs.size(), 1UZ));
        expect(std::ranges::find(inputs, "in") != inputs.end() && std::ranges::find(outputs, "out") != outputs.end());

        const auto clock = interiorByName(composite, "clock");
        expect(clock != nullptr);
        if (clock == nullptr) {
            return;
        }
        const auto rate = settingOf(clock, "rate");
        expect(rate.has_value());
        if (rate.has_value()) {
            expect(eq(numericOf(*rate), 1.0 + 20.0e-6)) << "20 ppm fast is 1 + 20e-6 output samples per input";
        }
    };

    "FskDemod demands the link's own numbers, derives the discriminator gain, and re-derives live"_test = [] {
        auto loader = makeRecipeLoader();

        auto bare = loader.instantiate("gr::recipes::FskDemod");
        expect(bare == nullptr) << "the general recipe must not instantiate with hidden defaults";

        constexpr double kSampleRate      = 48000.0;
        constexpr double kSymbolRate      = 4800.0;
        constexpr double kModulationIndex = 0.5;

        gr::property_map parameters;
        parameters["sample_rate"]      = static_cast<float>(kSampleRate);
        parameters["symbol_rate"]      = static_cast<float>(kSymbolRate);
        parameters["modulation_index"] = kModulationIndex;
        auto composite                 = loader.instantiate("gr::recipes::FskDemod", parameters);
        expect(composite != nullptr) << "instantiate with the required parameters";
        if (composite == nullptr) {
            return;
        }

        const auto inputs  = exportedNames(composite->exportedInputPorts());
        const auto outputs = exportedNames(composite->exportedOutputPorts());
        expect(eq(inputs.size(), 1UZ) && eq(outputs.size(), 1UZ));
        expect(std::ranges::find(inputs, "in") != inputs.end() && std::ranges::find(outputs, "out") != outputs.end());

        const auto discriminator = interiorByName(composite, "discriminator");
        expect(discriminator != nullptr);
        if (discriminator != nullptr) {
            const auto gain = settingOf(discriminator, "gain");
            expect(gain.has_value());
            if (gain.has_value()) {
                expect(eq(static_cast<float>(numericOf(*gain)), static_cast<float>(kSampleRate / (kSymbolRate * std::numbers::pi * kModulationIndex)))) << "the gain hands the transmitted PAM grid back";
            }
        }

        const auto timing = interiorByName(composite, "timing");
        expect(timing != nullptr);
        if (timing != nullptr) {
            const auto sps = settingOf(timing, "samples_per_symbol");
            expect(sps.has_value());
            if (sps.has_value()) {
                expect(eq(numericOf(*sps), kSampleRate / kSymbolRate)) << "timing recovery runs at the rate the link states";
            }
            const auto detector = settingOf(timing, "detector");
            expect(detector.has_value());
            if (detector.has_value()) {
                expect(eq(stringOf(*detector), std::string("mueller_muller"))) << "a string parameter left at its default is substituted like any other";
            }
        }

        const auto channel = interiorByName(composite, "channel");
        expect(channel != nullptr);
        if (channel != nullptr) {
            const auto cutoff = settingOf(channel, "cutoff");
            expect(cutoff.has_value());
            if (cutoff.has_value()) {
                expect(eq(numericOf(*cutoff), 0.6 * kSymbolRate)) << "the filter ahead of the discriminator is what keeps it above the click threshold";
            }
        }

        const auto lowpass = interiorByName(composite, "lowpass");
        expect(lowpass != nullptr);
        if (lowpass != nullptr) {
            const auto cutoff = settingOf(lowpass, "cutoff");
            expect(cutoff.has_value());
            if (cutoff.has_value()) {
                expect(eq(numericOf(*cutoff), 0.5 * kSymbolRate)) << "the post-detection lowpass passes half a symbol rate";
            }
        }

        const auto preamble = interiorByName(composite, "preamble");
        expect(preamble != nullptr);
        if (preamble != nullptr) {
            const auto symbols = settingOf(preamble, "preamble_symbols");
            expect(symbols.has_value());
            if (symbols.has_value()) {
                expect(eq(numericOf(*symbols), 0.0)) << "the burst timing preset is a wire until a link states the training symbols it opens with";
            }
            const auto rate = settingOf(preamble, "symbol_rate");
            expect(rate.has_value());
            if (rate.has_value()) {
                expect(eq(static_cast<float>(numericOf(*rate)), static_cast<float>(kSymbolRate))) << "and it reads the link's own rates, so the tone it looks for is at half the symbol rate";
            }
        }

        const auto slicer = interiorByName(composite, "slicer");
        expect(slicer != nullptr);
        if (slicer != nullptr) {
            const auto levels = settingOf(slicer, "n_levels");
            expect(levels.has_value());
            if (levels.has_value()) {
                expect(eq(numericOf(*levels), 2.0)) << "two levels is the defaulted grid";
            }
        }

        auto* wrapper = dynamic_cast<gr::GraphWrapper<gr::Graph>*>(composite.get());
        expect(wrapper != nullptr);
        if (wrapper == nullptr) {
            return;
        }
        gr::property_map change;
        change["modulation_index"] = 1.0;
        change["detector"]         = std::pmr::string("gardner");
        const auto applied         = setParameters(composite, change);
        expect(applied.has_value()) << (applied.has_value() ? "" : applied.error().message);
        if (discriminator != nullptr) {
            const auto staged = gr::settings::heldValues(discriminator->get());
            const auto gainIt = staged.find("gain");
            expect(gainIt != staged.end()) << "the re-derived gain is staged";
            if (gainIt != staged.end()) {
                expect(eq(static_cast<float>(numericOf(gainIt->second)), static_cast<float>(kSampleRate / (kSymbolRate * std::numbers::pi * 1.0)))) << "doubling the index halves the gain, live";
            }
        }
        if (timing != nullptr) {
            const auto staged     = gr::settings::heldValues(timing->get());
            const auto detectorIt = staged.find("detector");
            expect(detectorIt != staged.end()) << "the re-substituted detector is staged";
            if (detectorIt != staged.end()) {
                expect(eq(stringOf(detectorIt->second), std::string("gardner"))) << "a string parameter re-substitutes live, like a derived number";
            }
        }
    };

    "WbfmMonoDemod hands back the modulating tone at the deviation ratio"_test = [] {
        // The signal is one audio tone at a stated peak deviation, on a station 50 kHz above the front end's center.
        // The recipe's `deviation` is the reference full deviation. The chain's audio must be that tone at the ratio
        // of the two times the de-emphasis gain at the tone, and nothing else. The tuner, the channel decimation, the
        // discriminator gain at the channel rate, the audio ratio and the de-emphasis each move one of those.
        using CF = std::complex<float>;
        using gr::blocks::testing::ProcessFunction;

        constexpr double      kSampleRate = 480000.0; // the front end's rate
        constexpr double      kDecimation = 2.0;      // to a 240 kHz channel
        constexpr double      kOffset     = 50000.0;  // the station's offset from the center
        constexpr double      kAudioRate  = 48000.0;
        constexpr double      kTone       = 1000.0;
        constexpr double      kDeviation  = 15000.0;  // what the signal actually swings
        constexpr double      kReference  = 75000.0;  // what the recipe scales against
        constexpr double      kTau        = 75e-6;    // the recipe's default de-emphasis
        constexpr std::size_t kInput      = 120000UZ; // 250 ms at the front end's rate

        gr::Tensor<CF> values;
        values.reserve(kInput);
        double phase = 0.0;
        for (std::size_t n = 0UZ; n < kInput; ++n) {
            values.push_back(CF(static_cast<float>(std::cos(phase)), static_cast<float>(std::sin(phase))));
            const double t = static_cast<double>(n) / kSampleRate;
            phase += 2.0 * std::numbers::pi * (kOffset + kDeviation * std::sin(2.0 * std::numbers::pi * kTone * t)) / kSampleRate;
        }

        gr::Graph  graph;
        auto&      source = graph.emplaceBlock<gr::blocks::testing::TagSource<CF, ProcessFunction::USE_PROCESS_BULK>>({{"n_samples_max", static_cast<gr::Size_t>(kInput)}, {"values", values}, {"mark_tag", false}});
        const auto demod  = gr::recipes::WbfmMonoDemod::emplace(graph, [] {
            gr::recipes::WbfmMonoDemod::Parameters parameters(static_cast<float>(kSampleRate));
            parameters.channel_decimation = static_cast<std::uint32_t>(kDecimation);
            parameters.offset_hz          = kOffset;
            return parameters;
        }());
        expect(demod != nullptr) << boost::ut::fatal;
        auto& sink = graph.emplaceBlock<gr::blocks::testing::TagSink<float, ProcessFunction::USE_PROCESS_BULK>>({{"name", "audio"}});

        const auto sourceModel = gr::graph::findBlock(graph, source);
        const auto sinkModel   = gr::graph::findBlock(graph, sink);
        expect(sourceModel.has_value() && sinkModel.has_value()) << boost::ut::fatal;
        expect(graph.connect(*sourceModel, gr::PortDefinition{"out"}, demod, gr::PortDefinition{"in"}).has_value());
        expect(graph.connect(demod, gr::PortDefinition{"out"}, *sinkModel, gr::PortDefinition{"in"}).has_value());

        gr::scheduler::Simple scheduler;
        expect(scheduler.exchange(std::move(graph)).has_value()) << boost::ut::fatal;
        const auto finished = runToEnd(scheduler);
        expect(finished.has_value()) << (finished.has_value() ? std::string{} : finished.error().message);

        // The resampler's filter is not compensated. The first samples are its ramp-up and not the tone.
        constexpr std::size_t kSkip   = 2000UZ;
        constexpr std::size_t kWindow = 9600UZ; // 200 cycles of the tone at the audio rate
        expect(ge(sink._samples.size(), kSkip + kWindow)) << std::format("audio samples produced: {}", sink._samples.size()) << boost::ut::fatal;

        const auto reading = readTone(std::span<const float>(sink._samples.data() + kSkip, kWindow), kTone, kAudioRate);
        // The one-pole de-emphasis gain at the tone, 1 / sqrt(1 + (2 pi f tau)^2) = 0.9046 at 1 kHz. The digital
        // filter departs from the analog pole by well under the 2 percent tolerance at 1 kHz out of 48 kHz.
        const double wt       = 2.0 * std::numbers::pi * kTone * kTau;
        const auto   expected = (kDeviation / kReference) / std::sqrt(1.0 + wt * wt);
        expect(lt(std::abs(reading.amplitude - expected), 0.02 * expected)) << std::format("tone amplitude {:.5f}, expected {:.5f}", reading.amplitude, expected);
        expect(gt(reading.powerShare, 0.999)) << std::format("the tone accounts for {:.4f} of the audio's power", reading.powerShare);
    };

    "NbfmTransmit into NbfmDemod returns a 3 kHz tone at its own level"_test = [] {
        // NbfmTransmit pre-emphasizes at the channel rate, and NbfmDemod de-emphasizes there. At one rate and one tau
        // the pair cancels to a lowpass at the pre-emphasis high corner. The recipe states it flat within 0.01 dB to
        // 3.4 kHz at 48 kHz. RationalResampler adds its 0.1 dB ripple target.
        constexpr double kAudioRate   = 8000.0;
        constexpr double kChannelRate = 48000.0;
        constexpr double kDeviation   = 2500.0;
        constexpr double kTone        = 3000.0; // inside the resampler's passband, 0.8 of the audio rate's Nyquist frequency
        constexpr double kAmplitude   = 0.5;
        constexpr double kRippleDb    = 0.1;  // RationalResampler's default max_ripple_db
        constexpr double kPairDb      = 0.01; // the pair's flatness the recipe states

        const std::vector<float> audio    = sineTone(4000UZ, kAmplitude, kTone, kAudioRate); // half a second
        const std::vector<float> received = runLoopback<gr::recipes::NbfmTransmit, gr::recipes::NbfmDemod>(gr::recipes::NbfmTransmit::Parameters(static_cast<float>(kChannelRate), static_cast<float>(kAudioRate), static_cast<float>(kDeviation)), gr::recipes::NbfmDemod::Parameters(static_cast<float>(kChannelRate), static_cast<float>(kDeviation)), audio);

        constexpr std::size_t kSkip   = 2000UZ; // the resampler's and the emphasis pair's ramp-up
        constexpr std::size_t kWindow = 9600UZ; // 600 cycles of the tone at the channel rate
        expect(ge(received.size(), kSkip + kWindow)) << std::format("audio samples produced: {}", received.size()) << boost::ut::fatal;

        const double margin  = kAmplitude * (1.0 - std::pow(10.0, -(kRippleDb + kPairDb) / 20.0));
        const auto   reading = readTone(std::span<const float>(received).subspan(kSkip, kWindow), kTone, kChannelRate);
        expect(le(std::abs(reading.amplitude - kAmplitude), margin)) << std::format("tone amplitude {:.5f}, sent {:.5f}", reading.amplitude, kAmplitude);
        expect(gt(reading.powerShare, 0.999)) << std::format("the tone accounts for {:.4f} of the audio's power", reading.powerShare);
    };

    "WbfmTransmit into WbfmMonoDemod returns a 10 kHz tone on the 75 us curve times the receiver's de-emphasis"_test = [] {
        // Both recipes run at their defaults: 75 kHz deviation, 75 us emphasis and 48 kHz audio, with a 240 kHz
        // channel. WbfmTransmit pre-emphasizes at the channel rate. The recipe states its section within 0.05 dB of
        // the analog curve |1 + j*f/f_c| to 10 kHz. WbfmMonoDemod de-emphasizes at the audio rate with its own section.
        // The tone returns at the analog curve's gain times that section's gain. Each resampler adds its 0.1 dB
        // ripple target.
        constexpr double kAudioRate   = 48000.0;
        constexpr double kChannelRate = 240000.0;
        constexpr double kTone        = 10000.0;
        constexpr double kAmplitude   = 0.1; // the pre-emphasized peak swings the carrier by about 36 kHz
        constexpr double kTau         = 75e-6;
        constexpr double kCurveDb     = 0.05; // the pre-emphasis section's distance from the analog curve the recipe states
        constexpr double kRippleDb    = 0.1;  // RationalResampler's and ArbitraryRateResampler's default max_ripple_db

        const gr::recipes::WbfmTransmit::Parameters  transmit(static_cast<float>(kChannelRate));
        const gr::recipes::WbfmMonoDemod::Parameters receive(static_cast<float>(kChannelRate));
        expect(eq(static_cast<double>(transmit.audio_rate), kAudioRate) && eq(static_cast<double>(receive.audio_rate), kAudioRate));
        expect(eq(transmit.tau, kTau) && eq(receive.tau, kTau));
        expect(eq(transmit.deviation, receive.deviation)) << "both sides default to the same deviation";

        const std::vector<float> audio    = sineTone(16000UZ, kAmplitude, kTone, kAudioRate); // a third of a second
        const std::vector<float> received = runLoopback<gr::recipes::WbfmTransmit, gr::recipes::WbfmMonoDemod>(transmit, receive, audio);

        constexpr std::size_t kSkip   = 2000UZ; // the two resamplers' and the emphasis pair's ramp-up
        constexpr std::size_t kWindow = 9600UZ; // 2000 cycles of the tone at the audio rate
        expect(ge(received.size(), kSkip + kWindow)) << std::format("audio samples produced: {}", received.size()) << boost::ut::fatal;

        const double corner   = 1.0 / (2.0 * std::numbers::pi * kTau);
        const double analog   = std::hypot(1.0, kTone / corner);
        const double expected = kAmplitude * analog * sectionGain(gr::blocks::analog::detail::designDeemphasis(kAudioRate, kTau), kTone, kAudioRate);
        const double margin   = expected * (1.0 - std::pow(10.0, -(kCurveDb + 2.0 * kRippleDb) / 20.0));
        const auto   reading  = readTone(std::span<const float>(received).subspan(kSkip, kWindow), kTone, kAudioRate);
        expect(le(std::abs(reading.amplitude - expected), margin)) << std::format("tone amplitude {:.5f}, expected {:.5f}", reading.amplitude, expected);
        expect(gt(reading.powerShare, 0.999)) << std::format("the tone accounts for {:.4f} of the audio's power", reading.powerShare);
    };

    "AfskDemod recovers Bell 202 from real audio, the mark positive"_test = [] {
        constexpr double      kSampleRate = 48000.0;
        constexpr double      kSymbolRate = 1200.0;
        constexpr double      kMark       = 1200.0;
        constexpr double      kSpace      = 2200.0;
        constexpr std::size_t kBits       = 400UZ;

        const std::vector<int>   bits  = sourceBits(kBits);
        const std::vector<float> audio = afskAudio(std::span<const int>(bits), kSampleRate, kSymbolRate, kMark, kSpace);

        gr::property_map parameters;
        parameters["sample_rate"] = static_cast<float>(kSampleRate);
        parameters["symbol_rate"] = static_cast<float>(kSymbolRate);
        parameters["mark_hz"]     = kMark;
        parameters["space_hz"]    = kSpace;
        parameters["decimation"]  = static_cast<gr::Size_t>(5);

        const std::vector<float> soft = runRecipe<float, float>("gr::recipes::AfskDemod", parameters, audio);
        expect(ge(soft.size(), kBits - 40UZ)) << std::format("one soft symbol per symbol: {} out of {}", soft.size(), kBits) << boost::ut::fatal;

        // The mark carries a one and is the lower tone. The polarity is right only if the deviation's sign reached the
        // discriminator. The test asserts an uninverted match. A wrong sign gives the inverted match.
        const Agreement upright  = bestAgreement(std::span<const float>(soft), std::span<const int>(bits), 8UZ, 40UZ, false);
        const Agreement anyPhase = bestAgreement(std::span<const float>(soft), std::span<const int>(bits), 8UZ, 40UZ, true);
        expect(ge(upright.fraction, 0.99)) << std::format("{:.4f} of symbols recovered at lag {}", upright.fraction, upright.lag);
        expect(that % (!anyPhase.inverted)) << "the best alignment is the uninverted one, which is the deviation-sign polarity rule end to end";
    };

    "BpskFrontEnd levels its input and takes the residual carrier frequency out"_test = [] {
        constexpr double      kSampleRate = 200000.0;
        constexpr double      kSymbolRate = 12500.0;
        constexpr std::size_t kDecimation = 4UZ;
        constexpr std::size_t kSymbols    = 3000UZ;
        constexpr double      kOffsetHz   = 400.0;
        constexpr double      kAmplitude  = 0.05; // well away from unity, so the AGC has something to do

        const std::vector<int>           symbols = sourceBits(kSymbols);
        std::vector<std::complex<float>> wave    = bpskBaseband(std::span<const int>(symbols), static_cast<std::size_t>(kSampleRate / kSymbolRate), 0.35, kOffsetHz / kSampleRate, 0.7);
        for (std::complex<float>& sample : wave) {
            sample *= static_cast<float>(kAmplitude);
        }

        gr::property_map parameters;
        parameters["sample_rate"] = static_cast<float>(kSampleRate);
        parameters["symbol_rate"] = static_cast<float>(kSymbolRate);
        parameters["decimation"]  = static_cast<gr::Size_t>(kDecimation);

        const std::vector<std::complex<float>> out = runRecipe<std::complex<float>, std::complex<float>>("gr::recipes::BpskFrontEnd", parameters, wave);
        expect(ge(out.size(), kSymbols / 2UZ)) << std::format("one complex sample per symbol: {}", out.size()) << boost::ut::fatal;

        // Squaring removes the BPSK modulation. The per-symbol phase advance of z^2 is then twice the residual carrier.
        const std::size_t settled = out.size() / 2UZ;
        double            level   = 0.0;
        double            advance = 0.0;
        std::size_t       counted = 0UZ;
        for (std::size_t k = settled + 1UZ; k < out.size(); ++k) {
            level += static_cast<double>(std::abs(out[k]));
            const std::complex<double> now{out[k]};
            const std::complex<double> before{out[k - 1UZ]};
            advance += std::arg(now * now * std::conj(before * before));
            ++counted;
        }
        level /= static_cast<double>(counted);
        const double residualHz = (advance / static_cast<double>(counted)) * 0.5 * kSymbolRate / (2.0 * std::numbers::pi);

        // The AGC levels the mean magnitude of the sample stream to one. The test reads the magnitude at the symbol
        // instants after the matched filter. For a shaped signal that magnitude lies above the mean. 1.216 is the
        // measured figure, and the bound is around it and not around one.
        expect(that % (std::abs(level - 1.0) < 0.3)) << std::format("the AGC delivers unit amplitude for the loops downstream: measured {:.4f}", level);
        expect(that % (std::abs(residualHz) < 0.1 * kOffsetHz)) << std::format("the frequency-locked loop leaves {:.2f} Hz of a {:.0f} Hz offset", residualHz, kOffsetHz);
    };

    "BpskDemod decides on the axis the Costas loop finds"_test = [] {
        constexpr double      kSampleRate = 200000.0;
        constexpr double      kSymbolRate = 12500.0;
        constexpr std::size_t kDecimation = 4UZ;
        constexpr std::size_t kSymbols    = 3000UZ;

        const std::vector<int>                 bits = sourceBits(kSymbols);
        const std::vector<std::complex<float>> wave = bpskBaseband(std::span<const int>(bits), static_cast<std::size_t>(kSampleRate / kSymbolRate), 0.35, 200.0 / kSampleRate, 1.1);

        gr::property_map parameters;
        parameters["sample_rate"] = static_cast<float>(kSampleRate);
        parameters["symbol_rate"] = static_cast<float>(kSymbolRate);
        parameters["decimation"]  = static_cast<gr::Size_t>(kDecimation);

        const std::vector<float> soft = runRecipe<std::complex<float>, float>("gr::recipes::BpskDemod", parameters, wave);
        expect(ge(soft.size(), kSymbols / 2UZ)) << std::format("soft symbols: {}", soft.size()) << boost::ut::fatal;

        // An order-2 Costas loop has a 180-degree ambiguity. The recovered stream may be the transmitted one inverted.
        // Resolving that belongs to the framing and not to this recipe.
        const std::size_t nSkip = soft.size() / 4UZ;
        const Agreement   found = bestAgreement(std::span<const float>(soft).subspan(nSkip), std::span<const int>(bits).subspan(nSkip), 0UZ, 40UZ, true);
        expect(ge(found.fraction, 0.99)) << std::format("{:.4f} of symbols recovered at lag {}, {}", found.fraction, found.lag, found.inverted ? "inverted" : "upright");
    };

    "DbpskDemod needs no phase at all, which is the whole of the differential arm"_test = [] {
        constexpr double      kSampleRate = 200000.0;
        constexpr double      kSymbolRate = 12500.0;
        constexpr std::size_t kDecimation = 4UZ;
        constexpr std::size_t kSymbols    = 1500UZ;

        // Differentially encoded. The transmitted symbol is the running product. The receiver's decision on adjacent
        // pairs returns the source bits with no estimate of the carrier phase.
        const std::vector<int> bits = sourceBits(kSymbols);
        std::vector<int>       encoded(bits.size());
        int                    running = 1;
        for (std::size_t k = 0UZ; k < bits.size(); ++k) {
            running    = bits[k] == 1 ? running : -running;
            encoded[k] = running > 0 ? 1 : 0;
        }

        gr::property_map parameters;
        parameters["sample_rate"] = static_cast<float>(kSampleRate);
        parameters["symbol_rate"] = static_cast<float>(kSymbolRate);
        parameters["decimation"]  = static_cast<gr::Size_t>(kDecimation);

        std::vector<double> fractions;
        for (const double phase0 : {0.0, std::numbers::pi / 2.0, std::numbers::pi, 3.0 * std::numbers::pi / 4.0}) {
            const std::vector<std::complex<float>> wave = bpskBaseband(std::span<const int>(encoded), static_cast<std::size_t>(kSampleRate / kSymbolRate), 0.35, 0.0, phase0);
            const std::vector<float>               soft = runRecipe<std::complex<float>, float>("gr::recipes::DbpskDemod", parameters, wave);
            expect(ge(soft.size(), kSymbols / 2UZ)) << std::format("phase {:.3f}: soft symbols {}", phase0, soft.size()) << boost::ut::fatal;

            const std::size_t nSkip = soft.size() / 4UZ;
            const Agreement   found = bestAgreement(std::span<const float>(soft).subspan(nSkip), std::span<const int>(bits).subspan(nSkip), 0UZ, 40UZ, false);
            expect(ge(found.fraction, 0.99)) << std::format("phase {:.3f}: {:.4f} recovered at lag {}", phase0, found.fraction, found.lag);
            fractions.push_back(found.fraction);
        }
        const auto [worst, best] = std::ranges::minmax(fractions);
        expect(that % (best - worst < 0.01)) << std::format("a carrier phase rotation costs the differential arm nothing: {:.4f} to {:.4f} across four rotations", worst, best);
    };

    "PskModulate's differential BPSK through DbpskDemod returns the bytes exactly"_test = [] {
        constexpr double      kSampleRate = 200000.0;
        constexpr double      kSymbolRate = 12500.0;
        constexpr std::size_t kSps        = 16UZ;
        const auto            bytes       = sourceBytes(300UZ, 0x2545f4914f6cdd1dULL);

        gr::property_map transmit;
        transmit["samples_per_symbol"] = static_cast<gr::Size_t>(kSps);
        transmit["arity"]              = gr::Size_t{2U};
        transmit["phase_offset"]       = 0.0f;
        transmit["label_xor"]          = gr::Size_t{1U};
        transmit["differential"]       = true;
        gr::property_map receive;
        receive["sample_rate"] = static_cast<float>(kSampleRate);
        receive["symbol_rate"] = static_cast<float>(kSymbolRate);
        receive["decimation"]  = gr::Size_t{4U};

        const std::vector<float> soft = runChain<std::uint8_t, float>({{"gr::recipes::PskModulate", transmit}, {"gr::recipes::DbpskDemod", receive}}, bytes);
        // the product of adjacent points is positive where the symbol's label is 1, which is the data bit
        std::vector<std::uint8_t> decided(soft.size());
        std::ranges::transform(soft, decided.begin(), [](float value) { return static_cast<std::uint8_t>(value > 0.f ? 1U : 0U); });
        const ByteRecovery found = recoverBytes(decided, bytes, 1UZ, 800UZ, 40UZ);
        expect(ge(found.compared, 150UZ) && eq(found.wrong, 0UZ)) << std::format("{} of {} bytes wrong at lag {}", found.wrong, found.compared, found.lag);
    };

    "PskModulate's differential QPSK through BpskFrontEnd, a Costas loop and the decoder returns the bytes exactly"_test = [] {
        constexpr double      kSampleRate = 200000.0;
        constexpr double      kSymbolRate = 12500.0;
        constexpr std::size_t kSps        = 16UZ;
        const auto            bytes       = sourceBytes(400UZ, 0x6a09e667f3bcc909ULL);

        gr::property_map transmit;
        transmit["samples_per_symbol"] = static_cast<gr::Size_t>(kSps);
        transmit["differential"]       = true;
        gr::property_map frontEnd;
        frontEnd["sample_rate"] = static_cast<float>(kSampleRate);
        frontEnd["symbol_rate"] = static_cast<float>(kSymbolRate);
        frontEnd["decimation"]  = gr::Size_t{4U};
        // the order-4 detector's slope at the unit amplitude the front end delivers
        const gr::property_map costas{{"order", gr::Size_t{4U}}, {"detector_gain", 1.41421356}, {"noise_bandwidth", 0.01}};
        const gr::property_map decoder{{"constellation", std::string("qpsk")}, {"differential", true}};

        const std::vector<std::uint8_t> decided = runChain<std::uint8_t, std::uint8_t>({{"gr::recipes::PskModulate", transmit}, {"gr::recipes::BpskFrontEnd", frontEnd}, {"gr::blocks::sync::CostasLoop", costas}, {"gr::blocks::digital::ConstellationDecoder<float32>", decoder}}, bytes);
        const ByteRecovery              found   = recoverBytes(decided, bytes, 2UZ, 800UZ, 40UZ);
        expect(ge(found.compared, 150UZ) && eq(found.wrong, 0UZ)) << std::format("{} of {} bytes wrong at lag {}", found.wrong, found.compared, found.lag);
    };

    "QamModulate's arity sets the bits per symbol, and the shaper's samples per symbol"_test = [] {
        auto        loader = makeRecipeLoader();
        std::string failures;
        for (const gr::Size_t arity : {4U, 16U, 64U, 256U}) {
            gr::property_map parameters;
            parameters["arity"]              = arity;
            parameters["samples_per_symbol"] = gr::Size_t{8U};
            const auto composite             = loader.instantiate("gr::recipes::QamModulate", parameters);
            const auto symbols               = interiorByName(composite, "symbols");
            const auto shaper                = interiorByName(composite, "shaper");
            if (symbols == nullptr || shaper == nullptr) {
                failures += std::format("arity {}: interior missing; ", arity);
                continue;
            }
            const double bits = numericOf(settingOf(symbols, "bits_out").value_or(gr::pmt::Value{}));
            const double sps  = numericOf(settingOf(shaper, "samples_per_symbol").value_or(gr::pmt::Value{}));
            if (bits != std::log2(static_cast<double>(arity)) || sps != 8.0) {
                failures += std::format("arity {}: bits_out {}, samples_per_symbol {}; ", arity, bits, sps);
            }
        }
        expect(failures.empty()) << failures;
    };

    "FskDemodDcBlock removes the offset FskDemod has no answer to"_test = [] {
        // A discriminator turns a frequency offset into a DC offset. Past half a level every symbol is decided wrong.
        // The strict comparison justifies the extra block.
        constexpr double      kSampleRate = 96000.0;
        constexpr double      kSymbolRate = 9600.0;
        constexpr double      kIndex      = 0.5;
        constexpr std::size_t kBits       = 600UZ;
        const double          kDeviation  = kIndex * kSymbolRate / 2.0; // 2400 Hz
        const double          kOffset     = 0.45 * kDeviation;          // just under half a level

        const std::vector<int>           bits      = sourceBits(kBits);
        const auto                       perSymbol = static_cast<std::size_t>(kSampleRate / kSymbolRate);
        std::vector<std::complex<float>> wave;
        wave.reserve(bits.size() * perSymbol);
        double phase = 0.0;
        for (const int bit : bits) {
            const double tone = (bit == 1 ? kDeviation : -kDeviation) + kOffset;
            for (std::size_t n = 0UZ; n < perSymbol; ++n) {
                wave.emplace_back(static_cast<float>(std::cos(phase)), static_cast<float>(std::sin(phase)));
                phase += 2.0 * std::numbers::pi * tone / kSampleRate;
            }
        }

        gr::property_map parameters;
        parameters["sample_rate"]      = static_cast<float>(kSampleRate);
        parameters["symbol_rate"]      = static_cast<float>(kSymbolRate);
        parameters["modulation_index"] = kIndex;

        const std::vector<std::uint8_t> plain = runRecipe<std::complex<float>, std::uint8_t>("gr::recipes::FskDemod", parameters, wave);
        const std::vector<float>        fixed = runRecipe<std::complex<float>, float>("gr::recipes::FskDemodDcBlock", parameters, wave);
        expect(ge(plain.size(), kBits / 2UZ) && ge(fixed.size(), kBits / 2UZ)) << boost::ut::fatal;

        std::vector<float> plainSoft(plain.size());
        for (std::size_t k = 0UZ; k < plain.size(); ++k) {
            plainSoft[k] = plain[k] != 0U ? 1.f : -1.f;
        }

        const std::size_t nSkip     = 40UZ;
        const Agreement   withoutDc = bestAgreement(std::span<const float>(plainSoft), std::span<const int>(bits), nSkip, 40UZ, true);
        const Agreement   withDc    = bestAgreement(std::span<const float>(fixed), std::span<const int>(bits), nSkip, 40UZ, true);
        expect(ge(withDc.fraction, 0.99)) << std::format("with the blocker: {:.4f} recovered", withDc.fraction);
        expect(gt(withDc.fraction, withoutDc.fraction + 0.05)) << std::format("without it: {:.4f}; the offset is {:.0f} Hz against a {:.0f} Hz deviation", withoutDc.fraction, kOffset, kDeviation);
    };

    "CcsdsRsFrames recovers the transfer frame, both bases, interleaved and not"_test = [] {
        using Record = gr::DataSet<std::uint8_t>;

        struct Arm {
            const char*   basis;
            std::uint32_t e;
            std::uint32_t depth;
            std::uint32_t frameLength;
            const char*   codeName;
        };
        constexpr Arm kArms[] = {
            {"conventional", 16U, 1U, 223U, "ccsds_255_223"},
            {"dual", 16U, 5U, 1115U, "ccsds_255_223"},
            {"dual", 8U, 1U, 239U, "ccsds_255_239"},
        };

        for (const Arm& arm : kArms) {
            const std::size_t info = 255UZ - 2UZ * arm.e;
            const std::size_t wire = 255UZ;
            expect(eq(static_cast<std::size_t>(arm.frameLength), info * arm.depth)) << "the arm's frame is whole codewords at pad 0";

            std::uint64_t lcg  = 0x9E3779B97F4A7C15ULL + arm.depth;
            const auto    draw = [&lcg] {
                lcg = lcg * 6364136223846793005ULL + 1442695040888963407ULL;
                return static_cast<std::uint8_t>(lcg >> 56U);
            };
            std::vector<std::uint8_t> frame(arm.frameLength);
            for (std::uint8_t& b : frame) {
                b = draw();
            }

            // The transmit side uses the gr::fec kernels. The frame's octets are wire-domain strings. A dual-basis link
            // maps them to field elements, encodes, and maps the whole codeblock back.
            const bool                dual = std::string_view(arm.basis) == "dual";
            std::vector<std::uint8_t> infoWords(frame);
            if (dual) {
                for (std::uint8_t& b : infoWords) {
                    b = gr::fec::CcsdsDualBasis::fromDual(b);
                }
            }
            std::vector<std::uint8_t> plainWords(infoWords.size());
            gr::fec::deinterleaveCodewords(infoWords, plainWords, info, arm.depth);

            std::vector<std::uint8_t> wireWords(wire * arm.depth);
            for (std::size_t w = 0UZ; w < arm.depth; ++w) {
                if (arm.e == 16U) {
                    gr::fec::ReedSolomonCcsds255_223::Block block{};
                    std::copy_n(plainWords.begin() + static_cast<std::ptrdiff_t>(w * info), info, block.begin());
                    expect(gr::fec::ReedSolomonCcsds255_223::encode(block, 0UZ)) << "the E=16 codeword encodes";
                    std::copy_n(block.begin(), wire, wireWords.begin() + static_cast<std::ptrdiff_t>(w * wire));
                } else {
                    gr::fec::ReedSolomonCcsds255_239::Block block{};
                    std::copy_n(plainWords.begin() + static_cast<std::ptrdiff_t>(w * info), info, block.begin());
                    expect(gr::fec::ReedSolomonCcsds255_239::encode(block, 0UZ)) << "the E=8 codeword encodes";
                    std::copy_n(block.begin(), wire, wireWords.begin() + static_cast<std::ptrdiff_t>(w * wire));
                }
            }
            std::vector<std::uint8_t> codeblock(wire * arm.depth);
            gr::fec::interleaveCodewords(wireWords, codeblock, wire, arm.depth);
            if (dual) {
                for (std::uint8_t& b : codeblock) {
                    b = gr::fec::CcsdsDualBasis::toDual(b);
                }
            }

            // The randomizer, byte for byte. XORing the sequence's bytes MSB first XORs its bits in order.
            gr::digital::ScramblerConfig randomizer{};
            expect(gr::digital::configureScrambler(randomizer, gr::digital::standard::ccsds131, gr::digital::seedFromBitString("11111111", 8U).value(), gr::digital::ScramblerMode::Additive, 8U, gr::math::BitOrder::msb_first).has_value()) << boost::ut::fatal;
            std::vector<std::uint8_t> randomized(codeblock.size());
            gr::digital::scramble(randomizer, std::span<const std::uint8_t>(codeblock), std::span<std::uint8_t>(randomized));

            // The stream is garbage, the marker, the codeblock's bits and garbage, as soft values. Two of the marker's
            // bits are flipped to use the stated error budget.
            constexpr std::string_view kAsm = "00011010110011111111110000011101";
            std::vector<float>         soft;
            for (std::size_t i = 0UZ; i < 41UZ; ++i) {
                soft.push_back((draw() & 1U) != 0U ? 0.9f : -0.9f);
            }
            const std::size_t asmAt = soft.size();
            for (const char bit : kAsm) {
                soft.push_back(bit == '1' ? 0.9f : -0.9f);
            }
            for (const std::uint8_t byte : randomized) {
                for (unsigned j = 8U; j-- > 0U;) {
                    soft.push_back(((byte >> j) & 1U) != 0U ? 0.9f : -0.9f);
                }
            }
            for (std::size_t i = 0UZ; i < 29UZ; ++i) {
                soft.push_back((draw() & 1U) != 0U ? 0.9f : -0.9f);
            }
            soft[asmAt + 3UZ] *= -1.0f;
            soft[asmAt + 20UZ] *= -1.0f;

            const gr::property_map parameters{{"frame_length", arm.frameLength}, {"error_capability", arm.e}, {"code", std::string(arm.codeName)}, //
                {"basis", std::string(arm.basis)}, {"sync_errors", gr::Size_t{2U}}, {"interleave", arm.depth}};

            auto loader    = makeRecipeLoader();
            auto composite = loader.instantiate("gr::recipes::CcsdsRsFrames", parameters);
            expect(composite != nullptr) << boost::ut::fatal;

            gr::Graph         graph;
            gr::Tensor<float> values(soft.begin(), soft.end());
            auto&             source = graph.emplaceBlock<gr::blocks::testing::TagSource<float, gr::blocks::testing::ProcessFunction::USE_PROCESS_BULK>>({{"n_samples_max", static_cast<gr::Size_t>(soft.size())}, {"values", values}, {"mark_tag", false}});
            auto&             sink   = graph.emplaceBlock<CcsdsRecordSink>();
            const auto        chain  = graph.addBlock(std::move(composite));

            const auto sourceModel = gr::graph::findBlock(graph, source);
            const auto sinkModel   = gr::graph::findBlock(graph, sink);
            expect(sourceModel.has_value() && sinkModel.has_value()) << boost::ut::fatal;
            expect(graph.connect(*sourceModel, gr::PortDefinition{"out"}, chain, gr::PortDefinition{"in"}).has_value());
            expect(graph.connect(chain, gr::PortDefinition{"out"}, *sinkModel, gr::PortDefinition{"in"}).has_value());

            gr::scheduler::Simple scheduler;
            expect(scheduler.exchange(std::move(graph)).has_value()) << boost::ut::fatal;
            expect(runToEnd(scheduler).has_value());

            expect(eq(sink._records.size(), 1UZ)) << std::format("{} E={} I={}: one marker, one frame", arm.basis, arm.e, arm.depth);
            if (sink._records.size() != 1UZ) {
                continue;
            }
            const Record& seen = sink._records[0UZ];
            expect(std::ranges::equal(seen.signal_values, frame)) << std::format("{} E={} I={}: the transfer frame, byte for byte", arm.basis, arm.e, arm.depth);
            const auto& map       = seen.meta_information[0UZ];
            const auto  corrected = map.find(gr::property_map::key_type("corrected_errors"));
            expect(that % (corrected != map.end() && corrected->second.value_or(gr::Size_t{1U}) == gr::Size_t{0U})) << "a clean codeblock costs the decoder nothing";
            const auto uncorrectable = map.find(gr::property_map::key_type("uncorrectable_errors"));
            expect(that % (uncorrectable != map.end() && uncorrectable->second.value_or(gr::Size_t{1U}) == gr::Size_t{0U}));
        }
    };

    "CcsdsConcatenatedFrames self-aligns: either input offset decodes through one instance"_test = [] {
        using Record = gr::DataSet<std::uint8_t>;

        constexpr std::uint32_t kE           = 16U;
        constexpr std::uint32_t kDepth       = 1U;
        constexpr std::uint32_t kFrameLength = 223U;
        const std::size_t       wireBytes    = 255UZ;

        std::uint64_t lcg  = 0x2545F4914F6CDD1DULL;
        const auto    draw = [&lcg] {
            lcg = lcg * 6364136223846793005ULL + 1442695040888963407ULL;
            return static_cast<std::uint8_t>(lcg >> 56U);
        };

        std::vector<std::uint8_t> frame(kFrameLength);
        for (std::uint8_t& b : frame) {
            b = draw();
        }

        // outer code, conventional basis, then the randomizer, byte for byte
        gr::fec::ReedSolomonCcsds255_223::Block block{};
        std::copy_n(frame.begin(), 223UZ, block.begin());
        expect(gr::fec::ReedSolomonCcsds255_223::encode(block, 0UZ)) << "the frame's codeword encodes";
        gr::digital::ScramblerConfig randomizer{};
        expect(gr::digital::configureScrambler(randomizer, gr::digital::standard::ccsds131, gr::digital::seedFromBitString("11111111", 8U).value(), gr::digital::ScramblerMode::Additive, 8U, gr::math::BitOrder::msb_first).has_value()) << boost::ut::fatal;
        std::vector<std::uint8_t> randomized(wireBytes);
        gr::digital::scramble(randomizer, std::span<const std::uint8_t>(block.data(), wireBytes), std::span<std::uint8_t>(randomized));

        // inner code over lead-in, marker, codeblock and margin, one terminated stretch of bits
        std::vector<std::uint8_t> txBits;
        for (std::size_t i = 0UZ; i < 23UZ; ++i) {
            txBits.push_back(static_cast<std::uint8_t>(draw() & 1U));
        }
        const std::size_t asmBitAt = txBits.size();
        for (const char bit : gr::blocks::digital::syncword::ccsds_asm) {
            txBits.push_back(bit == '1' ? 1U : 0U);
        }
        for (const std::uint8_t byte : randomized) {
            for (unsigned j = 8U; j-- > 0U;) {
                txBits.push_back(static_cast<std::uint8_t>((byte >> j) & 1U));
            }
        }
        for (std::size_t i = 0UZ; i < 20UZ; ++i) {
            txBits.push_back(static_cast<std::uint8_t>(draw() & 1U));
        }

        gr::fec::ConvolutionalCode inner;
        expect(gr::fec::configureConvention(inner, "ccsds"));
        std::vector<std::uint8_t> coded(gr::fec::convolutionalEncodedBits(inner, txBits.size()));
        expect(eq(gr::fec::convolutionalEncode(inner, txBits, coded), coded.size()));

        std::vector<float> soft;
        soft.reserve(coded.size() + 60UZ);
        for (const std::uint8_t symbol : coded) {
            soft.push_back((symbol & 1U) != 0U ? 0.9f : -0.9f);
        }
        for (std::size_t i = 0UZ; i < 60UZ; ++i) {
            // The code-start correlator delays its output by the marker's own length. The framer finishes the record 52
            // symbols after the stream's payload ends, and the tail supplies those symbols.
            soft.push_back((draw() & 1U) != 0U ? 0.9f : -0.9f);
        }

        const std::expected<std::string, gr::Error> encoded = gr::blocks::digital::syncword::ccsdsEncodedAsm("ccsds");
        expect(encoded.has_value()) << boost::ut::fatal;
        const std::string      marker = *encoded;
        const gr::property_map base{{"frame_length", kFrameLength}, {"error_capability", kE}, {"code", std::string("ccsds_255_223")}, {"basis", std::string("conventional")}, //
            {"convolutional", std::string("ccsds")}, {"encoded_marker", marker}, {"sync_errors", gr::Size_t{2U}}, {"interleave", kDepth}};

        // The pairing is recovered from the marker's own position. A one-symbol shift of the whole stream moves the tag
        // by one and changes nothing after it. One instance decodes at either offset. A parity-anchored chain would
        // need two instances for this ambiguity.
        std::ignore             = asmBitAt;
        std::size_t cleanFrames = 0UZ;
        for (const std::size_t offset : {0UZ, 1UZ}) {
            std::vector<float> stream;
            stream.reserve(soft.size() + offset);
            for (std::size_t i = 0UZ; i < offset; ++i) {
                stream.push_back(-0.9f);
            }
            stream.insert(stream.end(), soft.begin(), soft.end());

            auto loader    = makeRecipeLoader();
            auto composite = loader.instantiate("gr::recipes::CcsdsConcatenatedFrames", base);
            expect(composite != nullptr) << boost::ut::fatal;

            gr::Graph         graph;
            gr::Tensor<float> values(stream.begin(), stream.end());
            auto&             source = graph.emplaceBlock<gr::blocks::testing::TagSource<float, gr::blocks::testing::ProcessFunction::USE_PROCESS_BULK>>({{"n_samples_max", static_cast<gr::Size_t>(stream.size())}, {"values", values}, {"mark_tag", false}});
            auto&             sink   = graph.emplaceBlock<CcsdsRecordSink>();
            const auto        chain  = graph.addBlock(std::move(composite));

            const auto sourceModel = gr::graph::findBlock(graph, source);
            const auto sinkModel   = gr::graph::findBlock(graph, sink);
            expect(sourceModel.has_value() && sinkModel.has_value()) << boost::ut::fatal;
            expect(graph.connect(*sourceModel, gr::PortDefinition{"out"}, chain, gr::PortDefinition{"in"}).has_value());
            expect(graph.connect(chain, gr::PortDefinition{"out"}, *sinkModel, gr::PortDefinition{"in"}).has_value());

            gr::scheduler::Simple scheduler;
            expect(scheduler.exchange(std::move(graph)).has_value()) << boost::ut::fatal;
            expect(runToEnd(scheduler).has_value());

            expect(eq(sink._records.size(), 1UZ)) << std::format("offset {}: one marker, one frame", offset);
            for (const Record& seen : sink._records) {
                const auto& map           = seen.meta_information[0UZ];
                const auto  uncorrectable = map.find(gr::property_map::key_type("uncorrectable_errors"));
                const bool  clean         = uncorrectable != map.end() && uncorrectable->second.value_or(gr::Size_t{1U}) == gr::Size_t{0U} && std::ranges::equal(seen.signal_values, frame);
                expect(clean) << std::format("offset {}: the transfer frame, byte for byte, zero uncorrectable", offset);
                cleanFrames += clean ? 1UZ : 0UZ;
            }
        }
        expect(eq(cleanFrames, 2UZ)) << "one instance, both offsets: the marker's position is the pairing";
    };

    "KissFileWrite -> KissFileRead reproduces seeded frames over a temporary file, with kiss_port and timestamps"_test = [] {
        const std::string path = (std::filesystem::temp_directory_path() / "qa_recipes_kiss_write_read.bin").string();
        std::filesystem::remove(path);

        const std::vector<gr::DataSet<std::uint8_t>> seeded{
            kissPayload({0x01U, 0x02U, 0x03U}, 1'500'000'000'123'000'000LL),
            kissPayload({0xC0U, 0xDBU, 0xAAU}), // the two SLIP-significant bytes, and no timestamp
            kissPayload({0xFFU, 0x00U, 0x7EU}, 2'000'000'000'000'000'000LL),
        };

        {
            auto                   loader = makeRecipeLoader();
            const gr::property_map writeParams{{"file_name", path}, {"mode", std::string("overwrite")}, {"kiss_port", gr::Size_t{5U}}, {"emit_timestamp", true}};
            auto                   composite = loader.instantiate("gr::recipes::KissFileWrite", writeParams);
            expect(composite != nullptr) << boost::ut::fatal;

            gr::Graph graph;
            auto&     source = graph.emplaceBlock<KissRecordSource>();
            source._records  = seeded;
            const auto chain = graph.addBlock(std::move(composite));

            const auto sourceModel = gr::graph::findBlock(graph, source);
            expect(sourceModel.has_value()) << boost::ut::fatal;
            expect(graph.connect(*sourceModel, gr::PortDefinition{"out"}, chain, gr::PortDefinition{"in"}).has_value());

            gr::scheduler::Simple scheduler;
            expect(scheduler.exchange(std::move(graph)).has_value()) << boost::ut::fatal;
            expect(runToEnd(scheduler).has_value());
        }

        {
            auto                   loader = makeRecipeLoader();
            const gr::property_map readParams{{"file_name", path}, {"max_payload_items", gr::Size_t{4096U}}, {"read_timestamp", true}};
            auto                   composite = loader.instantiate("gr::recipes::KissFileRead", readParams);
            expect(composite != nullptr) << boost::ut::fatal;

            gr::Graph  graph;
            auto&      sink  = graph.emplaceBlock<CcsdsRecordSink>();
            const auto chain = graph.addBlock(std::move(composite));

            const auto sinkModel = gr::graph::findBlock(graph, sink);
            expect(sinkModel.has_value()) << boost::ut::fatal;
            expect(graph.connect(chain, gr::PortDefinition{"out"}, *sinkModel, gr::PortDefinition{"in"}).has_value());

            gr::scheduler::Simple scheduler;
            expect(scheduler.exchange(std::move(graph)).has_value()) << boost::ut::fatal;
            expect(runToEnd(scheduler).has_value());

            expect(eq(sink._records.size(), seeded.size())) << "KissFileWrite -> KissFileRead: frame count";
            if (sink._records.size() == seeded.size()) {
                for (std::size_t i = 0UZ; i < seeded.size(); ++i) {
                    expect(std::ranges::equal(sink._records[i].signal_values, seeded[i].signal_values)) << std::format("frame {}: payload byte for byte", i);
                    const auto& map       = sink._records[i].meta_information[0UZ];
                    const auto  portEntry = map.find(gr::property_map::key_type("kiss_port"));
                    expect(that % (portEntry != map.end() && portEntry->second.value_or(gr::Size_t{0xFFFFU}) == gr::Size_t{5U})) << std::format("frame {}: kiss_port", i);
                    if (seeded[i].timestamp != 0) {
                        expect(eq(sink._records[i].timestamp, (seeded[i].timestamp / 1'000'000LL) * 1'000'000LL)) << std::format("frame {}: timestamp truncated to the millisecond", i);
                    } else {
                        expect(eq(sink._records[i].timestamp, std::int64_t{0LL})) << std::format("frame {}: no timestamp, none invented", i);
                    }
                }
            }
        }
        std::filesystem::remove(path);
    };

#ifdef GNURADIO4_HAVE_NETWORK_BLOCKS
    "KissServe puts KissFileWrite's own bytes on a socket, and KissFileRead reads them back with their timestamps"_test = [] {
        const std::vector<gr::DataSet<std::uint8_t>> seeded{
            kissPayload({0x66U, 0xC0U, 0x77U}, 1'500'000'000'123'000'000LL), // a SLIP-significant byte, and a stamp
            kissPayload({0xDBU, 0x88U}),                                     // the escape introducer, and no stamp
        };
        const gr::property_map encodeParams{{"kiss_port", gr::Size_t{7U}}, {"emit_timestamp", true}};

        // `KissServe` is `KissFileWrite` with the file replaced by a socket. The socket must carry exactly what the
        // file holds. The reference is the sibling recipe's own output and not a wire form written out here.
        const std::vector<std::uint8_t> wire = kissWireForm(seeded, encodeParams, (std::filesystem::temp_directory_path() / "qa_recipes_kiss_serve_reference.bin").string());
        expect(that % (wire.size() > 4UZ)) << boost::ut::fatal;

        const std::uint16_t port     = reserveKissPort();
        const std::string   endpoint = std::format("127.0.0.1:{}", port);

        auto             loader      = makeRecipeLoader();
        gr::property_map serveParams = encodeParams;
        serveParams["endpoint"]      = std::pmr::string(endpoint);
        serveParams["bind"]          = true;
        serveParams["overflow"]      = std::pmr::string("backpressure");
        serveParams["queue_bytes"]   = gr::Size_t{65536U};
        auto composite               = loader.instantiate("gr::recipes::KissServe", serveParams);
        expect(composite != nullptr) << boost::ut::fatal;

        gr::Graph serverGraph;
        auto&     source       = serverGraph.emplaceBlock<KissRecordSource>();
        source._records        = seeded;
        source._neverDone      = true; // the test performs the teardown, and DONE here would stop the sink before a peer connects
        const auto chain       = serverGraph.addBlock(std::move(composite));
        const auto sourceModel = gr::graph::findBlock(serverGraph, source);
        expect(sourceModel.has_value()) << boost::ut::fatal;
        expect(serverGraph.connect(*sourceModel, gr::PortDefinition{"out"}, chain, gr::PortDefinition{"in"}).has_value());

        gr::Graph tailGraph;
        auto&     tcp      = tailGraph.emplaceBlock<gr::blocks::network::TcpByteSource>({{"endpoint", endpoint}, {"bind", false}, {"overflow", std::string("backpressure")}, {"queue_bytes", gr::Size_t{65536U}}});
        auto&     tailSink = tailGraph.emplaceBlock<KissByteSink>();
        expect(tailGraph.connect<"out", "in">(tcp, tailSink).has_value());

        KissGraphRunner server(std::move(serverGraph));
        KissGraphRunner tail(std::move(tailGraph));
        expect(kissWaitUntil([&tailSink, &wire] { return tailSink.count() >= wire.size(); })) << std::format("only {} of {} bytes crossed the loopback link", tailSink.count(), wire.size());
        server.stop();
        tail.stop();

        const std::vector<std::uint8_t> carried = tailSink.take();
        expect(that % (carried == wire)) << "the socket carried the file recipe's bytes, byte for byte";

        // the decode is `KissFileRead` itself, given the bytes the socket delivered
        const std::vector<gr::DataSet<std::uint8_t>> decoded = kissReadBack(carried, {{"max_payload_items", gr::Size_t{4096U}}, {"read_timestamp", true}}, (std::filesystem::temp_directory_path() / "qa_recipes_kiss_serve_through.bin").string());

        expect(eq(decoded.size(), seeded.size())) << "KissServe -> KissFileRead: frame count";
        if (decoded.size() == seeded.size()) {
            for (std::size_t i = 0UZ; i < seeded.size(); ++i) {
                expect(std::ranges::equal(decoded[i].signal_values, seeded[i].signal_values)) << std::format("frame {}: payload byte for byte, SLIP-significant bytes included", i);
                const auto& map       = decoded[i].meta_information[0UZ];
                const auto  portEntry = map.find(gr::property_map::key_type("kiss_port"));
                expect(that % (portEntry != map.end() && portEntry->second.value_or(gr::Size_t{0xFFFFU}) == gr::Size_t{7U})) << std::format("frame {}: kiss_port", i);
                expect(eq(decoded[i].timestamp, seeded[i].timestamp)) << std::format("frame {}: the stamp the record carried, or none invented for the record that had none", i);
            }
        }
    };
#endif // GNURADIO4_HAVE_NETWORK_BLOCKS

    "KissStreamDecode reassembles a KISS stream split mid-frame, mid-escape and between frames"_test = [] {
        // frameA's payload contains both SLIP-significant bytes on purpose, and the wire form needs escaping. A split
        // at an escape must not desynchronize DelimiterExtractor's machine.
        const gr::DataSet<std::uint8_t> frameA = kissPayload({0x11U, 0xC0U, 0x22U, 0xDBU, 0x33U});
        const gr::DataSet<std::uint8_t> frameB = kissPayload({0x44U, 0x55U});

        const std::vector<std::uint8_t> wire = kissWireForm({frameA, frameB}, {{"kiss_port", gr::Size_t{3U}}}, (std::filesystem::temp_directory_path() / "qa_recipes_kiss_stream_decode.bin").string());
        expect(that % (wire.size() > 4UZ)) << boost::ut::fatal;
        expect(that % (std::ranges::count(wire, std::uint8_t{0xDBU}) >= 2)) << "the wire form carries escape pairs, so a split can land inside one";

        auto                   loader = makeRecipeLoader();
        const gr::property_map readParams{{"drop_head", gr::Size_t{0U}}, {"max_payload_items", gr::Size_t{4096U}}};

        // Three strides: one byte per record, one that puts a record boundary between the first escape introducer and
        // the byte it escapes, and one that puts it between the two frames. A record-domain decoder gets those splits
        // wrong, and this recipe exists for them.
        const auto        escapeAt  = static_cast<std::size_t>(std::ranges::find(wire, std::uint8_t{0xDBU}) - wire.begin());
        const auto        frameAEnd = static_cast<std::size_t>(std::ranges::find(wire.begin() + 1, wire.end(), std::uint8_t{0xC0U}) - wire.begin());
        const std::size_t strides[] = {1UZ, escapeAt + 1UZ, frameAEnd + 1UZ};
        for (const std::size_t stride : strides) {
            std::vector<gr::DataSet<std::uint8_t>> fragments;
            for (std::size_t at = 0UZ; at < wire.size(); at += stride) {
                const std::size_t take = std::min(stride, wire.size() - at);
                fragments.push_back(kissPayload(std::vector<std::uint8_t>(wire.begin() + static_cast<std::ptrdiff_t>(at), wire.begin() + static_cast<std::ptrdiff_t>(at + take))));
            }

            auto composite = loader.instantiate("gr::recipes::KissStreamDecode", readParams);
            expect(composite != nullptr) << boost::ut::fatal;

            gr::Graph graph;
            auto&     source       = graph.emplaceBlock<KissRecordSource>();
            source._records        = fragments;
            auto&      sink        = graph.emplaceBlock<CcsdsRecordSink>();
            const auto chain       = graph.addBlock(std::move(composite));
            const auto sourceModel = gr::graph::findBlock(graph, source);
            const auto sinkModel   = gr::graph::findBlock(graph, sink);
            expect(sourceModel.has_value() && sinkModel.has_value()) << boost::ut::fatal;
            expect(graph.connect(*sourceModel, gr::PortDefinition{"out"}, chain, gr::PortDefinition{"in"}).has_value());
            expect(graph.connect(chain, gr::PortDefinition{"out"}, *sinkModel, gr::PortDefinition{"in"}).has_value());

            gr::scheduler::Simple scheduler;
            expect(scheduler.exchange(std::move(graph)).has_value()) << boost::ut::fatal;
            expect(runToEnd(scheduler).has_value());

            expect(eq(sink._records.size(), 2UZ)) << std::format("stride {}: both frames, reassembled across the record boundaries it makes", stride);
            if (sink._records.size() == 2UZ) {
                expect(std::ranges::equal(sink._records[0UZ].signal_values, frameA.signal_values)) << std::format("stride {}: frame A, its escaped bytes included", stride);
                expect(std::ranges::equal(sink._records[1UZ].signal_values, frameB.signal_values)) << std::format("stride {}: frame B", stride);
                for (std::size_t i = 0UZ; i < sink._records.size(); ++i) {
                    const auto& map       = sink._records[i].meta_information[0UZ];
                    const auto  portEntry = map.find(gr::property_map::key_type("kiss_port"));
                    expect(that % (portEntry != map.end() && portEntry->second.value_or(gr::Size_t{0xFFFFU}) == gr::Size_t{3U})) << std::format("stride {}, frame {}", stride, i);
                }
            }
        }
    };

    "the committed typed headers match a fresh emission byte for byte"_test = [] {
        auto        loader = makeRecipeLoader();
        const auto& defs   = loader.definitionForBlockName();
        expect(!defs.empty());
        for (const auto& [name, definition] : defs) {
            const auto lastColon  = name.rfind("::");
            const auto structName = lastColon == std::string::npos ? name : name.substr(lastColon + 2);
            const auto emitted    = gr::recipe::emitter::emitRecipeHeader(definition, structName + ".yaml");
            expect(emitted.has_value()) << name << (emitted.has_value() ? "" : emitted.error().message);
            if (!emitted.has_value()) {
                continue;
            }
            std::ifstream committed(recipesSourcePath() + "/include/gnuradio-4.0/recipes/" + structName + ".hpp", std::ios::binary);
            expect(bool(committed)) << structName << ".hpp is not committed — run gr4-recipe-gen";
            if (!committed) {
                continue;
            }
            std::ostringstream content;
            content << committed.rdbuf();
            expect(content.str() == *emitted) << structName << ".hpp drifted from its recipe — regenerate and commit";
        }
    };
};

int main() { return boost::ut::cfg<boost::ut::override>.run(); }
