#include <boost/ut.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <limits>
#include <numbers>
#include <print>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/PluginLoader.hpp>
#include <gnuradio-4.0/Scheduler.hpp>

#include <gnuradio-4.0/GrAnalogBlocks.hpp>
#include <gnuradio-4.0/GrAx25Blocks.hpp>
#include <gnuradio-4.0/GrBasicBlocks.hpp>
#include <gnuradio-4.0/GrChannelBlocks.hpp>
#include <gnuradio-4.0/GrDigitalBlocks.hpp>
#include <gnuradio-4.0/GrFilterBlocks.hpp>
#include <gnuradio-4.0/GrSyncBlocks.hpp>

#include <gnuradio-4.0/algorithm/channel/NoisePower.hpp>
#include <gnuradio-4.0/algorithm/digital/Crc.hpp>

#include <gnuradio-4.0/ax25/Ax25.hpp>
#include <gnuradio-4.0/basic/DataSetSource.hpp>
#include <gnuradio-4.0/basic/DataSetToStream.hpp>
#include <gnuradio-4.0/channel/Awgn.hpp>
#include <gnuradio-4.0/digital/CpmModulate.hpp>
#include <gnuradio-4.0/digital/CrcBlocks.hpp>
#include <gnuradio-4.0/digital/DelimiterExtractor.hpp>
#include <gnuradio-4.0/digital/DelimiterFramer.hpp>
#include <gnuradio-4.0/digital/DifferentialCoding.hpp>
#include <gnuradio-4.0/sync/PreambleTiming.hpp>
#include <gnuradio-4.0/sync/SymbolSync.hpp>
#include <gnuradio-4.0/testing/TagMonitors.hpp>

namespace qa_hdlc_bursts {

using gr::blocks::ax25::Ax25Decode;
using gr::blocks::ax25::Ax25Encode;
using gr::blocks::basic::DataSetToStream;
using gr::blocks::channel::AwgnChannel;
using gr::blocks::digital::CpmModulate;
using gr::blocks::digital::CrcAppend;
using gr::blocks::digital::DelimiterFramer;
using gr::blocks::digital::DifferentialEncoder;
using gr::blocks::testing::ProcessFunction;
using gr::blocks::testing::TagSource;

using CF     = std::complex<float>;
using Record = gr::DataSet<std::uint8_t>;

/// ITU-R M.1371 Annex 2 section 3: 9600 bit/s GMSK at BT 0.4, modulation index 0.5, NRZI, HDLC framing.
constexpr float       kSampleRate    = 48000.F; // an integer five samples a symbol, and a rate a discriminator is delivered at
constexpr float       kSymbolRate    = 9600.F;
constexpr double      kModIndex      = 0.5;
constexpr double      kBt            = 0.4;
constexpr std::size_t kSps           = 5UZ;
constexpr std::size_t kTraining      = 24UZ; ///< alternating symbols, a tone at half the bit rate, for the loop to settle on
constexpr std::size_t kPayloadOctets = 21UZ; ///< 168 bits, the default AIS message length

/// The 16-bit frame check of ISO/IEC 13239, which is the AX.25 FCS and the AIS FCS alike.
[[nodiscard]] const gr::digital::Crc& frameCheck() {
    static const gr::digital::Crc crc(16U, 0x1021ULL, 0xFFFFULL, 0xFFFFULL, true, true);
    return crc;
}

struct Rng {
    std::uint64_t state = 0x9e3779b97f4a7c15ULL;

    [[nodiscard]] std::uint64_t next() noexcept {
        state ^= state << 13U;
        state ^= state >> 7U;
        state ^= state << 17U;
        return state;
    }
    [[nodiscard]] std::size_t below(std::size_t bound) noexcept { return next() % bound; }
};

[[nodiscard]] std::vector<std::uint8_t> flagBits() { return {0U, 1U, 1U, 1U, 1U, 1U, 1U, 0U}; }

/// @brief One slot's HDLC bit stream, the stuffed octets least significant bit first between two flags.
[[nodiscard]] std::vector<std::uint8_t> hdlcBits(std::span<const std::uint8_t> payload) {
    std::vector<std::uint8_t> octets(payload.begin(), payload.end());
    const auto                fcs = static_cast<std::uint16_t>(frameCheck().compute(payload));
    octets.push_back(static_cast<std::uint8_t>(fcs & 0xFFU)); // the check sequence travels least significant octet first
    octets.push_back(static_cast<std::uint8_t>(fcs >> 8U));

    std::vector<std::uint8_t> wire = flagBits();
    unsigned                  ones = 0U;
    for (const std::uint8_t octet : octets) {
        for (unsigned bit = 0U; bit < 8U; ++bit) {
            const std::uint8_t value = (octet >> bit) & 1U;
            wire.push_back(value);
            if (value != 0U) {
                if (++ones == 5U) { // a zero after five ones keeps the flag pattern out of the payload
                    wire.push_back(0U);
                    ones = 0U;
                }
            } else {
                ones = 0U;
            }
        }
    }
    const std::vector<std::uint8_t> closing = flagBits();
    wire.insert(wire.end(), closing.begin(), closing.end());
    return wire;
}

/**
 * @brief One slot as channel bits, the training tone followed by the NRZI-coded frame.
 *
 * NRZI holds the level on a one and transitions on a zero. The encoder's state entering the flag decides whether the
 * alternation breaks there. The encoder starts at the training sequence's last symbol. The flag's leading zero is then
 * one more transition, and the tone runs unbroken into the frame.
 */
[[nodiscard]] std::vector<std::uint8_t> slotBits(std::span<const std::uint8_t> payload) {
    std::vector<std::uint8_t> channel;
    std::uint8_t              level = 0U;
    for (std::size_t k = 0UZ; k < kTraining; ++k) {
        channel.push_back(level);
        level = static_cast<std::uint8_t>(level ^ 1U);
    }
    std::uint8_t previous = channel.back();
    for (const std::uint8_t bit : hdlcBits(payload)) {
        previous = static_cast<std::uint8_t>(bit != 0U ? previous : (previous ^ 1U));
        channel.push_back(previous);
    }
    return channel;
}

/// @brief The two-level PAM grid the modulator reads, with one as +1 and zero as -1.
[[nodiscard]] std::vector<float> symbolsOf(std::span<const std::uint8_t> bits) {
    std::vector<float> symbols(bits.size());
    std::ranges::transform(bits, symbols.begin(), [](std::uint8_t bit) { return bit != 0U ? 1.F : -1.F; });
    return symbols;
}

template<typename TBlock>
[[nodiscard]] TBlock make(gr::property_map settings) {
    TBlock block(std::move(settings));
    boost::ut::expect(block.check({}).has_value()) << "the block accepts its settings" << boost::ut::fatal;
    return block;
}

/// @brief Runs @p symbols through `CpmModulate` at the AIS constants and returns the complex baseband.
///
/// The test drives the modulator directly and not under a scheduler. One burst is a few hundred symbols. Building a
/// graph for each of two hundred bursts takes far longer than the modulation.
[[nodiscard]] std::vector<CF> modulate(std::span<const float> symbols) {
    CpmModulate<float> shaper = make<CpmModulate<float>>({{"pulse", std::string("gaussian")}, {"bt", kBt}, {"modulation_index", kModIndex}, {"samples_per_symbol", static_cast<gr::Size_t>(kSps)}});
    shaper.start();
    std::vector<CF> baseband(symbols.size() * kSps);
    std::ignore = shaper.processBulk(symbols, std::span<CF>(baseband));
    return baseband;
}

/// @brief Enters the blocks the burst recipes name into the global registry.
///
/// A shared library registers nothing unless the binary takes a symbol from it, and an as-needed link drops a library
/// that supplies none. The init call for each linked family takes such a symbol and registers the family's blocks. A
/// family left out leaves the burst recipes unable to load. A repeated registration keeps one entry.
void registerLinkedFamilies() {
    gr::BlockRegistry& registry = gr::globalBlockRegistry();
    std::size_t        failed   = 0UZ;
    failed += gr::blocklib::initGrAnalogBlocks(registry);
    failed += gr::blocklib::initGrAx25Blocks(registry);
    failed += gr::blocklib::initGrBasicBlocks(registry);
    failed += gr::blocklib::initGrChannelBlocks(registry);
    failed += gr::blocklib::initGrDigitalBlocks(registry);
    failed += gr::blocklib::initGrFilterBlocks(registry);
    failed += gr::blocklib::initGrSyncBlocks(registry);
    if (failed) {
        std::print("Warning: Failed to init {} blocks\n", failed);
    }
}

/// The directory that holds the recipes, read from the environment of the test run.
[[nodiscard]] std::string recipesSourcePath() {
    const char* path = std::getenv("RECIPES_SOURCE_PATH");
    boost::ut::expect(path != nullptr && *path != '\0') << "RECIPES_SOURCE_PATH is not set" << boost::ut::fatal;
    return path;
}

[[nodiscard]] gr::PluginLoader recipeLoader() {
    static gr::SchedulerRegistry          schedulerRegistry;
    static const std::vector<std::string> paths{recipesSourcePath()};
    return gr::PluginLoader(gr::globalBlockRegistry(), schedulerRegistry, paths);
}

struct RecordSink : gr::Block<RecordSink> {
    gr::PortIn<Record, gr::Async> in;
    GR_MAKE_REFLECTABLE(RecordSink, in);
    std::vector<Record> _records{};

    [[nodiscard]] gr::work::Status processBulk(gr::InputSpanLike auto& inSpan) {
        if (inSpan.size() == 0UZ) { // an empty call is not progress, and reporting that lets the graph finish
            std::ignore = inSpan.consume(0UZ);
            return gr::work::Status::INSUFFICIENT_INPUT_ITEMS;
        }
        for (const auto& record : inSpan) {
            _records.push_back(record);
        }
        std::ignore = inSpan.consume(inSpan.size());
        return gr::work::Status::OK;
    }
};

/// What one receive run left on each of the composite's three record ports, and what its extractor counted.
struct Received {
    std::vector<Record> ok{};
    std::vector<Record> fail{};
    std::vector<Record> reject{};
    std::uint64_t       aborts = ~0ULL;
};

/**
 * @brief The abort runs counted by the composite's own extractor, read from the interior block the recipe names.
 *
 * An abort abandons the frame in progress and produces no record. It leaves by no port, and the counter alone records
 * it. The function reaches the counter through the subgraph the composite holds. It matches the recipe's own block
 * name and checks the erased type before the cast. A run that finds neither returns a value no run can produce. A
 * failure to reach the block then fails the assertion and does not pass it.
 */
[[nodiscard]] std::uint64_t abortsOf(const std::shared_ptr<gr::BlockModel>& composite) {
    using Extractor = gr::blocks::digital::DelimiterExtractor<std::uint8_t>;
    if (composite == nullptr || composite->graph() == nullptr) {
        return ~0ULL;
    }
    for (const auto& child : composite->graph()->blocks()) {
        if (child != nullptr && child->name() == "extractor" && child->typeName() == gr::meta::type_name<Extractor>()) {
            return static_cast<Extractor*>(child->raw())->nAborts;
        }
    }
    return ~0ULL;
}

/**
 * @brief `FskDemod` into `HdlcDeframe` over @p stream, with white Gaussian noise added at @p esN0_db.
 *
 * The noise is added to the whole stream. The silence on either side of a burst is noise. The receiver must find the
 * burst in it and is not told where it is.
 */
[[nodiscard]] Received receive(std::span<const CF> stream, double noiseBandwidth, double esN0_db, std::uint64_t seed, std::uint32_t preambleSymbols = 0U) {
    auto loader = recipeLoader();
    auto demod  = loader.instantiate("gr::recipes::FskDemod", {{"sample_rate", kSampleRate}, {"symbol_rate", kSymbolRate}, {"modulation_index", kModIndex}, {"noise_bandwidth", noiseBandwidth}, {"preamble_symbols", preambleSymbols}});
    boost::ut::expect(demod != nullptr) << "gr::recipes::FskDemod" << boost::ut::fatal;
    auto deframe = loader.instantiate("gr::recipes::HdlcDeframe", {{"max_payload_items", std::uint32_t{64U}}});
    boost::ut::expect(deframe != nullptr) << "gr::recipes::HdlcDeframe" << boost::ut::fatal;

    gr::Graph  graph;
    const auto values  = gr::Tensor<CF>(stream.begin(), stream.end());
    auto&      source  = graph.emplaceBlock<TagSource<CF, ProcessFunction::USE_PROCESS_BULK>>({{"n_samples_max", static_cast<gr::Size_t>(stream.size())}, {"values", values}, {"mark_tag", false}});
    auto&      channel = graph.emplaceBlock<AwgnChannel<CF>>({{"noise_power", static_cast<double>(gr::channel::noisePowerFor(static_cast<float>(esN0_db), 1.F, static_cast<float>(kSps)))}, {"seed", seed}});
    const auto front   = graph.addBlock(std::move(demod));
    const auto framing = graph.addBlock(std::move(deframe));
    auto&      good    = graph.emplaceBlock<RecordSink>();
    auto&      bad     = graph.emplaceBlock<RecordSink>();
    auto&      refused = graph.emplaceBlock<RecordSink>();

    const auto sourceModel  = gr::graph::findBlock(graph, source);
    const auto channelModel = gr::graph::findBlock(graph, channel);
    const auto goodModel    = gr::graph::findBlock(graph, good);
    const auto badModel     = gr::graph::findBlock(graph, bad);
    const auto refusedModel = gr::graph::findBlock(graph, refused);
    boost::ut::expect(sourceModel.has_value() && channelModel.has_value() && goodModel.has_value() && badModel.has_value() && refusedModel.has_value()) << boost::ut::fatal;

    boost::ut::expect(graph.connect(*sourceModel, gr::PortDefinition{"out"}, *channelModel, gr::PortDefinition{"in"}).has_value());
    boost::ut::expect(graph.connect(*channelModel, gr::PortDefinition{"out"}, front, gr::PortDefinition{"in"}).has_value());
    boost::ut::expect(graph.connect(front, gr::PortDefinition{"out"}, framing, gr::PortDefinition{"in"}).has_value());
    boost::ut::expect(graph.connect(framing, gr::PortDefinition{"out"}, *goodModel, gr::PortDefinition{"in"}).has_value());
    boost::ut::expect(graph.connect(framing, gr::PortDefinition{"fail"}, *badModel, gr::PortDefinition{"in"}).has_value());
    boost::ut::expect(graph.connect(framing, gr::PortDefinition{"reject"}, *refusedModel, gr::PortDefinition{"in"}).has_value());

    Received              result;
    gr::scheduler::Simple scheduler;
    boost::ut::expect(scheduler.exchange(std::move(graph)).has_value());
    const auto finished = scheduler.runAndWait();
    boost::ut::expect(finished.has_value()) << (finished.has_value() ? std::string{} : finished.error().message);
    result.ok     = good._records;
    result.fail   = bad._records;
    result.reject = refused._records;
    result.aborts = abortsOf(framing);
    return result;
}

/// @brief A stream of @p count seeded slots, each starting at a random symbol phase inside a noise-only gap.
struct Scene {
    std::vector<CF>                        stream{};
    std::vector<std::vector<std::uint8_t>> payloads{};
    std::vector<std::size_t>               starts{};
};

[[nodiscard]] Scene bursts(std::size_t count, std::uint64_t seed, std::size_t gapSymbols = 40UZ) {
    Rng   rng{seed};
    Scene scene;
    scene.stream.insert(scene.stream.end(), gapSymbols * kSps, CF{});
    for (std::size_t k = 0UZ; k < count; ++k) {
        std::vector<std::uint8_t> payload(kPayloadOctets);
        for (std::uint8_t& octet : payload) {
            octet = static_cast<std::uint8_t>(rng.next() & 0xFFULL);
        }
        const std::vector<CF> burst = modulate(std::span<const float>(symbolsOf(std::span<const std::uint8_t>(slotBits(std::span<const std::uint8_t>(payload))))));
        scene.stream.insert(scene.stream.end(), rng.below(kSps), CF{}); // the burst starts at a random symbol phase
        scene.starts.push_back(scene.stream.size());
        scene.stream.insert(scene.stream.end(), burst.begin(), burst.end());
        scene.stream.insert(scene.stream.end(), gapSymbols * kSps, CF{});
        scene.payloads.push_back(std::move(payload));
    }
    return scene;
}

/// @brief How many of @p expected payloads appear among @p received, each counted once.
[[nodiscard]] std::size_t matched(std::span<const std::vector<std::uint8_t>> expected, std::span<const Record> received) {
    std::set<std::vector<std::uint8_t>> seen;
    for (const Record& record : received) {
        seen.insert(record.signal_values);
    }
    std::size_t hits = 0UZ;
    for (const std::vector<std::uint8_t>& payload : expected) {
        hits += seen.contains(payload) ? 1UZ : 0UZ;
    }
    return hits;
}

[[nodiscard]] std::vector<std::string> exportedNames(const gr::property_map& portsMap) {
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

[[nodiscard]] std::string metaString(const Record& record, std::string_view key) {
    if (record.meta_information.empty()) {
        return {};
    }
    const auto& map   = record.meta_information.front();
    const auto  entry = map.find(gr::property_map::key_type(key));
    return entry == map.end() ? std::string{} : std::string(entry->second.value_or(std::string_view{}));
}

/// The AX.25 anchor's information field, and the addressing that frames it.
constexpr std::array<std::uint8_t, 5UZ> kInfo{{0x3AU, 0x54U, 0x45U, 0x53U, 0x54U}};

} // namespace qa_hdlc_bursts

using namespace qa_hdlc_bursts;

const boost::ut::suite<"hdlc bursts"> hdlcBurstTests = [] {
    using namespace boost::ut;

    registerLinkedFamilies();

    "HdlcDeframe demands its bound and exports both failure ports"_test = [] {
        auto loader = recipeLoader();
        expect(loader.instantiate("gr::recipes::HdlcDeframe") == nullptr) << "the extractor's bound has no default, and the recipe inherits the clause";

        auto composite = loader.instantiate("gr::recipes::HdlcDeframe", {{"max_payload_items", std::uint32_t{64U}}});
        expect(composite != nullptr) << fatal;

        const auto inputs  = exportedNames(composite->exportedInputPorts());
        const auto outputs = exportedNames(composite->exportedOutputPorts());
        expect(eq(inputs.size(), 1UZ));
        expect(std::ranges::find(inputs, "in") != inputs.end());
        expect(eq(outputs.size(), 3UZ)) << "a discard leaves by a port with its reason, so neither failure port is hidden";
        for (const std::string_view name : {"out", "fail", "reject"}) {
            expect(std::ranges::find(outputs, name) != outputs.end()) << name;
        }
    };

    "the AX.25 chain reproduces its result with HdlcDeframe in place of its three blocks"_test = [] {
        const gr::property_map addressing{{"destination", std::string("APRS")}, {"source", std::string("N0CALL")}, {"control_type", std::string("ui")}, //
            {"pid", gr::Size_t{0xF0}}, {"command", true}, {"poll_final", false}};
        const gr::property_map fcs{{"width", gr::Size_t{16}}, {"poly", std::uint64_t{0x1021}}, {"initial_value", std::uint64_t{0xFFFF}}, {"final_xor", std::uint64_t{0xFFFF}}, //
            {"input_reflected", true}, {"result_reflected", true}, {"crc_byte_order", std::string("little")}};
        const gr::property_map framing{{"end_delimiter", std::string("01111110")}, {"transparency", std::string("bit_stuffing")}, {"bits_per_item", gr::Size_t{1}}, //
            {"max_payload_items", gr::Size_t{8192}}, {"payload_pack_bits", gr::Size_t{8}}, {"payload_bit_order", std::string("lsb_first")}};

        auto loader  = recipeLoader();
        auto deframe = loader.instantiate("gr::recipes::HdlcDeframe", {{"max_payload_items", std::uint32_t{1024U}}});
        expect(deframe != nullptr) << fatal;

        gr::Graph  flow;
        auto&      source   = flow.emplaceBlock<gr::blocks::basic::DataSetSource<std::uint8_t>>({{"records", gr::property_map{{"0", gr::property_map{{"signal_values", std::vector<std::uint8_t>(kInfo.begin(), kInfo.end())}, //
                                                                                                                                        {"signal_names", std::vector<std::string>{"payload"}}, {"meta_information", gr::property_map{}}}}}}});
        auto&      encode   = flow.emplaceBlock<Ax25Encode>(addressing);
        auto&      append   = flow.emplaceBlock<CrcAppend>(fcs);
        auto&      framer   = flow.emplaceBlock<DelimiterFramer>(framing);
        auto&      wire     = flow.emplaceBlock<DataSetToStream<std::uint8_t>>({{"boundary_label", std::string("")}});
        auto&      line     = flow.emplaceBlock<DifferentialEncoder<std::uint8_t>>({{"coding", std::string("nrzi")}});
        const auto framing_ = flow.addBlock(std::move(deframe));
        auto&      decode   = flow.emplaceBlock<Ax25Decode>();
        auto&      passed   = flow.emplaceBlock<RecordSink>();

        expect(flow.connect<"out", "in">(source, encode).has_value());
        expect(flow.connect<"out", "in">(encode, append).has_value());
        expect(flow.connect<"out", "in">(append, framer).has_value());
        expect(flow.connect<"out", "in">(framer, wire).has_value());
        expect(flow.connect<"out", "in">(wire, line).has_value());
        const auto lineModel   = gr::graph::findBlock(flow, line);
        const auto decodeModel = gr::graph::findBlock(flow, decode);
        expect(lineModel.has_value() && decodeModel.has_value()) << fatal;
        expect(flow.connect(*lineModel, gr::PortDefinition{"out"}, framing_, gr::PortDefinition{"in"}).has_value());
        expect(flow.connect(framing_, gr::PortDefinition{"out"}, *decodeModel, gr::PortDefinition{"in"}).has_value());
        expect(flow.connect<"out", "in">(decode, passed).has_value());

        std::vector<Record>   received;
        gr::scheduler::Simple scheduler;
        expect(scheduler.exchange(std::move(flow)).has_value());
        const auto finished = scheduler.runAndWait();
        expect(finished.has_value()) << (finished.has_value() ? std::string{} : finished.error().message);
        received = passed._records;

        expect(eq(received.size(), 1UZ)) << "the anchor survives NRZI coding, the flag framing and the frame check";
        if (received.size() == 1UZ) {
            expect(that % (received[0UZ].signal_values == std::vector<std::uint8_t>(kInfo.begin(), kInfo.end())));
            expect(eq(metaString(received[0UZ], "ax25_destination"), std::string("APRS")));
            expect(eq(metaString(received[0UZ], "ax25_source"), std::string("N0CALL")));
            expect(eq(metaString(received[0UZ], "ax25_type"), std::string("UI")));
        }
    };

    "two slots back to back both decode, and a truncated slot leaves nothing on out"_test = [] {
        Rng                                    rng{0x5107ULL};
        std::vector<std::vector<std::uint8_t>> payloads;
        std::vector<std::uint8_t>              adjacentBits;
        for (std::size_t k = 0UZ; k < 2UZ; ++k) {
            std::vector<std::uint8_t> payload(kPayloadOctets);
            for (std::uint8_t& octet : payload) {
                octet = static_cast<std::uint8_t>(rng.next() & 0xFFULL);
            }
            const std::vector<std::uint8_t> bits = slotBits(std::span<const std::uint8_t>(payload));
            adjacentBits.insert(adjacentBits.end(), bits.begin(), bits.end()); // the second slot opens where the first closed
            payloads.push_back(std::move(payload));
        }

        std::vector<CF>       stream(40UZ * kSps, CF{});
        const std::vector<CF> pair = modulate(std::span<const float>(symbolsOf(std::span<const std::uint8_t>(adjacentBits))));
        stream.insert(stream.end(), pair.begin(), pair.end());
        stream.insert(stream.end(), 40UZ * kSps, CF{});

        // The control is the same two slots with a slot's worth of silence between them. At 20 dB the loop decides
        // whether a slot decodes, and the noise does not. "Both decode" means something only against the result with a
        // gap.
        std::vector<CF> spaced(40UZ * kSps, CF{});
        for (std::size_t k = 0UZ; k < 2UZ; ++k) {
            const std::vector<CF> burst = modulate(std::span<const float>(symbolsOf(std::span<const std::uint8_t>(slotBits(std::span<const std::uint8_t>(payloads[k]))))));
            spaced.insert(spaced.end(), burst.begin(), burst.end());
            spaced.insert(spaced.end(), 40UZ * kSps, CF{});
        }

        const Received    back      = receive(std::span<const CF>(stream), 0.05, 20.0, 0xC0FFEEULL);
        const Received    apart     = receive(std::span<const CF>(spaced), 0.05, 20.0, 0xC0FFEEULL);
        const std::size_t adjacent  = matched(std::span<const std::vector<std::uint8_t>>(payloads), std::span<const Record>(back.ok));
        const std::size_t separated = matched(std::span<const std::vector<std::uint8_t>>(payloads), std::span<const Record>(apart.ok));
        std::println("[record] two slots at noise_bandwidth 0.050, Es/N0 20 dB: {} of 2 back to back, {} of 2 with a slot of silence between them", adjacent, separated);
        expect(eq(adjacent, 2UZ)) << "a slot that opens where the last one closed is not hidden by it";
        expect(ge(adjacent, separated));

        // The transmitter stops after 100 bits of data. No closing flag arrives, and nothing may reach `out`.
        std::vector<std::uint8_t> payload(kPayloadOctets);
        for (std::uint8_t& octet : payload) {
            octet = static_cast<std::uint8_t>(rng.next() & 0xFFULL);
        }
        std::vector<std::uint8_t> bits = slotBits(std::span<const std::uint8_t>(payload));
        bits.resize(kTraining + 8UZ + 100UZ);
        std::vector<CF>       cut(40UZ * kSps, CF{});
        const std::vector<CF> burst = modulate(std::span<const float>(symbolsOf(std::span<const std::uint8_t>(bits))));
        cut.insert(cut.end(), burst.begin(), burst.end());
        cut.insert(cut.end(), 200UZ * kSps, CF{});

        const Received truncated = receive(std::span<const CF>(cut), 0.05, 20.0, 0xC0FFEEULL);
        expect(eq(matched(std::span<const std::vector<std::uint8_t>>(std::span(&payload, 1UZ)), std::span<const Record>(truncated.ok)), 0UZ)) << "an unclosed frame is not a frame";
        std::println("[record] a slot cut after 100 data bits: {} on out, {} failed the check, {} refused by the extractor, {} aborts counted", truncated.ok.size(), truncated.fail.size(), truncated.reject.size(), truncated.aborts);
        expect(gt(truncated.reject.size() + truncated.fail.size(), 0UZ)) << "the region the abandoned frame left reaches a failure port";
        expect(eq(truncated.aborts, 1ULL)) << "the abort itself leaves by no port, so the extractor's own counter is where the reason is stated";
    };

    "the burst timing preset takes the loop bandwidth out of the decision"_test = [] {
        // The same 200 slots and the same seeds as the leg above. That leg is the negative control. It runs the chain
        // with the preset stage passing samples through, and this arm is read against its counts. The preset does not
        // promise a better best case. It promises a flat table, where the bandwidth does not decide whether a burst
        // acquires. The test therefore asserts the spread across the sweep as well as the counts.
        constexpr std::size_t kBursts = 200UZ;
        const Scene           scene   = bursts(kBursts, 0xA15ULL);

        const Received    reference = receive(std::span<const CF>(scene.stream), 0.05, 20.0, 0xC0FFEEULL);
        const std::size_t control   = matched(std::span<const std::vector<std::uint8_t>>(scene.payloads), std::span<const Record>(reference.ok));
        std::println("[record] the control's best bandwidth, noise_bandwidth 0.050 with the stage a wire: {} of {} payloads", control, kBursts);

        std::size_t fewest = kBursts;
        std::size_t most   = 0UZ;
        for (const double width : {0.002, 0.01, 0.02, 0.05}) {
            const Received    run  = receive(std::span<const CF>(scene.stream), width, 20.0, 0xC0FFEEULL, static_cast<std::uint32_t>(kTraining));
            const std::size_t hits = matched(std::span<const std::vector<std::uint8_t>>(scene.payloads), std::span<const Record>(run.ok));
            std::println("[record] preamble_symbols {}, noise_bandwidth {:.3f}: {} of {} payloads, {} failed, {} refused, {} aborts", kTraining, width, hits, kBursts, run.fail.size(), run.reject.size(), run.aborts);
            fewest = std::min(fewest, hits);
            most   = std::max(most, hits);
            expect(ge(hits, control)) << "every bandwidth decodes at least what the best one does without the preset, at " << width;
        }
        std::println("[record] preamble_symbols {} over the four narrow bandwidths: {} to {} of {}, a spread of {}", kTraining, fewest, most, kBursts, most - fewest);
        expect(lt(most - fewest, kBursts / 16UZ)) << "and the sweep is flat, against the 42 slots the control spreads over";
    };
};

int main() { return boost::ut::cfg<boost::ut::override>.run(); }
