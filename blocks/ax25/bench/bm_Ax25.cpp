#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <gnuradio-4.0/DataSet.hpp>
#include <gnuradio-4.0/ax25/Ax25.hpp>
#include <gnuradio-4.0/ax25/Kiss.hpp>
#include <gnuradio-4.0/testing/BenchInterleaved.hpp>
#include <gnuradio-4.0/testing/TestSpans.hpp>

/*
 * These benchmarks guard the module against regressions. They set no budget. The address arithmetic costs a few shifts
 * per byte, over frames of tens of bytes, at kilobit link rates. No figure here gates anything. A change that turns a
 * per-frame cost into a per-byte cost shows up as a figure that moved.
 *
 * The unit is one frame, because these blocks process frames. A record is one frame of any length. A per-byte figure
 * would average the fixed address work over an arbitrary payload size.
 */
namespace {

using gr::blocks::ax25::Ax25Decode;
using gr::blocks::ax25::Ax25Encode;
using gr::blocks::ax25::KissDecode;
using gr::blocks::ax25::KissEncode;

using Record = gr::DataSet<std::uint8_t>;
using gr::blocks::testing::bench::Arm;
using ReaderSpan = gr::blocks::testing::span::InputSpan<Record>;
using WriterSpan = gr::blocks::testing::span::OutputSpan<Record>;

constexpr std::size_t kFramesPerCall = 4096UZ;
constexpr std::size_t kRepeats       = 9UZ;

template<typename TBlock>
[[nodiscard]] TBlock make(gr::property_map settings) {
    TBlock block(std::move(settings));
    if (const std::expected<void, gr::settings::Rejected> ready = block.check({}); !ready.has_value()) {
        std::string reasons;
        for (const gr::settings::Rejection& entry : ready.error()) {
            reasons += std::format(" '{}': {}", entry.key, entry.reason);
        }
        throw gr::exception(std::format("refused:{}", reasons));
    }
    return block;
}

struct Rng {
    std::uint64_t state = 0x9e3779b97f4a7c15ULL;

    [[nodiscard]] std::uint64_t next() noexcept {
        state ^= state << 13U;
        state ^= state >> 7U;
        state ^= state << 17U;
        return state;
    }
};

/// One call's worth of information fields, each of @p infoBytes seeded bytes.
[[nodiscard]] std::vector<Record> payloads(std::size_t infoBytes) {
    Rng                 rng;
    std::vector<Record> batch(kFramesPerCall);
    for (Record& record : batch) {
        record.signal_values.resize(infoBytes);
        for (std::uint8_t& byte : record.signal_values) {
            byte = static_cast<std::uint8_t>(rng.next() & 0xFFULL);
        }
        record.extents.push_back(static_cast<std::int32_t>(infoBytes));
        record.signal_names.emplace_back("payload");
        record.meta_information.emplace_back();
        record.timing_events.emplace_back();
    }
    return batch;
}

/// The same payloads as assembled frames. The decode arms read these.
[[nodiscard]] std::vector<Record> frames(const gr::property_map& settings, std::size_t infoBytes) {
    Ax25Encode          block  = make<Ax25Encode>(settings);
    std::vector<Record> source = payloads(infoBytes);
    std::vector<Record> built(kFramesPerCall);

    ReaderSpan inSpan{std::span<const Record>(source)};
    WriterSpan outSpan{std::span<Record>(built)};
    std::ignore = block.processBulk(inSpan, outSpan);
    built.resize(outSpan.count);
    return built;
}

/// The same frames with a KISS data command byte in front. `KissDecode` reads these.
[[nodiscard]] std::vector<Record> kissFrames(const gr::property_map& settings, std::size_t infoBytes) {
    KissEncode          block  = make<KissEncode>({{"kiss_port", gr::Size_t{2}}});
    std::vector<Record> source = frames(settings, infoBytes);
    std::vector<Record> built(kFramesPerCall);

    ReaderSpan inSpan{std::span<const Record>(source)};
    WriterSpan outSpan{std::span<Record>(built)};
    std::ignore = block.processBulk(inSpan, outSpan);
    built.resize(outSpan.count);
    return built;
}

} // namespace

int main() {
    const gr::property_map kSettings{{"destination", std::string("APRS")}, {"source", std::string("N0CALL")}, {"via", std::string("WIDE1-1,WIDE2-2")}};
    const std::size_t      kInfoBytes = 64UZ;

    std::vector<Record> produced(kFramesPerCall);

    const std::vector<Record> info       = payloads(kInfoBytes);
    const std::vector<Record> assembled  = frames(kSettings, kInfoBytes);
    const std::vector<Record> kissFramed = kissFrames(kSettings, kInfoBytes);

    Ax25Encode encode = make<Ax25Encode>(kSettings);
    Ax25Decode decode;
    KissEncode kissEncode = make<KissEncode>({{"kiss_port", gr::Size_t{2}}});
    KissDecode kissDecode;

    const auto drive = [&produced](auto& block, const std::vector<Record>& source) {
        ReaderSpan inSpan{std::span<const Record>(source)};
        WriterSpan outSpan{std::span<Record>(produced)};
        std::ignore = block.processBulk(inSpan, outSpan);
        return static_cast<double>(outSpan.count);
    };

    std::vector<Arm> arms;
    arms.push_back({"Ax25Encode, two hops, 64 info bytes", [&] { return drive(encode, info); }});
    arms.push_back({"Ax25Decode, two hops, 64 info bytes", [&] { return drive(decode, assembled); }});
    arms.push_back({"KissEncode", [&] { return drive(kissEncode, assembled); }});
    arms.push_back({"KissDecode", [&] { return drive(kissDecode, kissFramed); }});

    gr::blocks::testing::bench::report(std::span<Arm>(arms), kFramesPerCall, kRepeats);
}
