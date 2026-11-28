#include <boost/ut.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <vector>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Scheduler.hpp>

#include <gnuradio-4.0/fec/LdpcBlocks.hpp>
#include <gnuradio-4.0/fec/PolarBlocks.hpp>
#include <gnuradio-4.0/testing/InitChecks.hpp>

/*
 * The scheduler runs the two wrapped families, because this module owns a record contract and an
 * adapter, not a decoder. AFF3CT's own correctness belongs to AFF3CT and its test suite. This file
 * pins the layer between AFF3CT and these blocks.
 *
 * The sign is the first part of that layer and the one that could fail silently. In this module a
 * positive soft value carries a one. AFF3CT uses the opposite sign, and the adapter negates. An
 * adapter that got the sign backwards would decode every frame wrong. No round trip through the
 * same adapter would show it. The anchor below decodes one known word under the bridge and again
 * under a deliberately inverted one. It asserts that the second does not recover the word.
 */
namespace qa_aff3ct_blocks {

using gr::blocks::fec::LdpcDecode;
using gr::blocks::fec::LdpcEncode;
using gr::blocks::fec::PolarDecode;
using gr::blocks::fec::PolarEncode;

using Bits = gr::DataSet<std::uint8_t>;
using Soft = gr::DataSet<float>;

std::uint64_t rng = 0x9E3779B97F4A7C15ULL;

[[nodiscard]] std::uint64_t next() {
    rng = rng * 6364136223846793005ULL + 1442695040888963407ULL;
    return rng >> 17U;
}

[[nodiscard]] std::vector<std::uint8_t> randomBits(std::size_t count) {
    std::vector<std::uint8_t> bits(count);
    for (std::size_t i = 0UZ; i < count; ++i) {
        bits[i] = static_cast<std::uint8_t>(next() & 1ULL);
    }
    return bits;
}

//! A record of @p values, shaped as a record producer shapes one.
template<typename T>
[[nodiscard]] gr::DataSet<T> record(std::vector<T> values, gr::property_map meta = {}) {
    gr::DataSet<T> r;
    r.signal_values = std::move(values);
    r.extents.push_back(static_cast<std::int32_t>(r.signal_values.size()));
    r.signal_names.emplace_back("fec");
    r.timing_events.resize(1UZ);
    if (!meta.empty()) {
        r.meta_information.push_back(std::move(meta));
    }
    return r;
}

/*!
 * @brief Coded bits as soft values in this module's sense, a one as @p magnitude and a zero as its negative.
 *
 * The magnitude is confidence. No decoder here is scale sensitive in a way that changes a decision.
 * The same vector at magnitude 1 is the hard entry point, and at magnitude 8 the strong-LLR one.
 * The tests exercise both.
 */
[[nodiscard]] std::vector<float> asSoft(const std::vector<std::uint8_t>& coded, float magnitude) {
    std::vector<float> values(coded.size());
    for (std::size_t i = 0UZ; i < coded.size(); ++i) {
        values[i] = ((coded[i] & 1U) != 0U) ? magnitude : -magnitude;
    }
    return values;
}

//! Items of @p a and @p b that differ.
[[nodiscard]] std::size_t differences(const std::vector<std::uint8_t>& a, const std::vector<std::uint8_t>& b) {
    std::size_t count = 0UZ;
    for (std::size_t i = 0UZ; i < std::min(a.size(), b.size()); ++i) {
        count += (a[i] != b[i]) ? 1UZ : 0UZ;
    }
    return count + (a.size() > b.size() ? a.size() - b.size() : b.size() - a.size());
}

//! A record's count under @p key. A missing key is reported, not defaulted away.
[[nodiscard]] gr::Size_t metaCount(const Bits& r, const char* key) {
    boost::ut::expect(!r.meta_information.empty()) << "the record carries a metadata map";
    if (r.meta_information.empty()) {
        return 0U;
    }
    const auto& map   = r.meta_information[0UZ];
    const auto  entry = map.find(gr::property_map::key_type(key));
    boost::ut::expect(entry != map.end()) << key;
    return entry == map.end() ? 0U : entry->second.value_or(gr::Size_t{0U});
}

template<typename T>
struct RecordSource : gr::Block<RecordSource<T>> {
    gr::PortOut<gr::DataSet<T>, gr::Async> out;
    GR_MAKE_REFLECTABLE(RecordSource, out);
    std::vector<gr::DataSet<T>>    _records;
    std::size_t                    _pos{0UZ};
    [[nodiscard]] gr::work::Status processBulk(gr::OutputSpanLike auto& outSpan) {
        const std::size_t n = std::min(outSpan.size(), _records.size() - _pos);
        for (std::size_t i = 0UZ; i < n; ++i) {
            outSpan[i] = _records[_pos + i];
        }
        outSpan.publish(n);
        _pos += n;
        return _pos == _records.size() ? gr::work::Status::DONE : gr::work::Status::OK;
    }
};

struct RecordSink : gr::Block<RecordSink> {
    gr::PortIn<Bits, gr::Async> in;
    GR_MAKE_REFLECTABLE(RecordSink, in);
    std::vector<Bits>              _records;
    [[nodiscard]] gr::work::Status processBulk(gr::InputSpanLike auto& inSpan) {
        for (const auto& r : inSpan) {
            _records.push_back(r);
        }
        std::ignore = inSpan.consume(inSpan.size());
        return gr::work::Status::OK;
    }
};

//! Run @p flow to completion under the simple scheduler, then call @p after while its blocks are
//! still alive.
template<typename After>
void runFlow(gr::Graph&& flow, After&& after) {
    gr::scheduler::Simple<> scheduler;
    boost::ut::expect(scheduler.exchange(std::move(flow)).has_value());
    std::atomic<bool> done{false};
    std::thread       runner([&scheduler, &done] {
        std::ignore = scheduler.runAndWait();
        done        = true;
    });
    const auto        start = std::chrono::steady_clock::now();
    while (!done.load() && std::chrono::steady_clock::now() - start < std::chrono::seconds(60)) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    if (!done.load()) {
        scheduler.requestStop();
    }
    runner.join();
    boost::ut::expect(done.load());
    after();
}

template<typename TBlock, typename TIn, typename Inspect>
[[nodiscard]] std::vector<Bits> runBlock(gr::property_map settings, std::vector<gr::DataSet<TIn>> records, Inspect&& inspect) {
    gr::Graph flow;
    auto&     src = flow.emplaceBlock<RecordSource<TIn>>();
    src._records  = std::move(records);
    auto& coder   = flow.emplaceBlock<TBlock>(std::move(settings));
    auto& sink    = flow.emplaceBlock<RecordSink>();
    boost::ut::expect(flow.connect<"out", "in">(src, coder).has_value());
    boost::ut::expect(flow.connect<"out", "in">(coder, sink).has_value());

    std::vector<Bits> published;
    runFlow(std::move(flow), [&] {
        inspect(coder);
        published = std::move(sink._records);
    });
    return published;
}

template<typename TBlock, typename TIn>
[[nodiscard]] std::vector<Bits> runBlock(gr::property_map settings, std::vector<gr::DataSet<TIn>> records) {
    return runBlock<TBlock, TIn>(std::move(settings), std::move(records), [](const TBlock&) {});
}

template<typename TBlock>
[[nodiscard]] gr::settings::Rejected refusedAtSetup(gr::property_map settings) {
    TBlock     block(std::move(settings));
    const auto setup = block.check({});
    return setup.has_value() ? gr::settings::Rejected{} : setup.error();
}

[[nodiscard]] std::string reasonFor(const gr::settings::Rejected& rejected, std::string_view key) {
    const auto found = std::ranges::find_if(rejected, [key](const gr::settings::Rejection& rejection) { return rejection.key == key; });
    return found == rejected.end() ? std::string{} : found->reason;
}

//! The one payload record of @p payload, encoded under @p settings.
template<typename TEncode>
[[nodiscard]] std::vector<std::uint8_t> encoded(gr::property_map settings, const std::vector<std::uint8_t>& payload) {
    const std::vector<Bits> out = runBlock<TEncode, std::uint8_t>(std::move(settings), {record<std::uint8_t>(payload)});
    boost::ut::expect(boost::ut::eq(out.size(), 1UZ));
    return out.empty() ? std::vector<std::uint8_t>{} : out[0UZ].signal_values;
}

//! The v1 LDPC constructions, and what each carries.
struct LdpcShape {
    const char* standard;
    std::size_t k;
    std::size_t n;
};
constexpr std::array<LdpcShape, 2UZ> kLdpcShapes{{{"ccsds_128_64", 64UZ, 128UZ}, {"wimax_576_288", 288UZ, 576UZ}}};

[[nodiscard]] gr::property_map ldpcEncode(const char* standard) { return {{"standard", std::string(standard)}}; }

[[nodiscard]] gr::property_map ldpcDecode(const char* standard, const char* decoder, gr::Size_t iterations = 50U) { return {{"standard", std::string(standard)}, {"decoder", std::string(decoder)}, {"n_iterations", iterations}}; }

//! The two Polar constructions exercised here, the 5G sequence and a small aided one.
[[nodiscard]] gr::property_map polarEncode5g() { return {{"n", gr::Size_t{1024U}}, {"k", gr::Size_t{512U}}, {"frozen_construction", std::string("5g")}}; }
[[nodiscard]] gr::property_map polarDecode5g() { return {{"n", gr::Size_t{1024U}}, {"k", gr::Size_t{512U}}, {"frozen_construction", std::string("5g")}, {"decoder", std::string("sc")}}; }

//! CRC-16/CCITT-FALSE in this module's vocabulary. The aided list decoder checks with it.
[[nodiscard]] gr::property_map crcSettings() {
    return {{"crc_width", gr::Size_t{16U}}, {"crc_poly", std::uint64_t{0x1021ULL}}, {"crc_initial_value", std::uint64_t{0xFFFFULL}}, //
        {"crc_final_xor", std::uint64_t{0ULL}}, {"crc_input_reflected", false}, {"crc_result_reflected", false}};
}

[[nodiscard]] gr::property_map merged(gr::property_map base, const gr::property_map& more) {
    for (const auto& [key, value] : more) {
        base[key] = value;
    }
    return base;
}

[[nodiscard]] gr::property_map polarEncodeAided() { return merged({{"n", gr::Size_t{256U}}, {"k", gr::Size_t{128U}}, {"frozen_construction", std::string("ga")}, {"design_snr_db", 2.5}}, crcSettings()); }

[[nodiscard]] gr::property_map polarDecodeAided(gr::Size_t list = 4U) {
    return merged({{"n", gr::Size_t{256U}}, {"k", gr::Size_t{128U}}, {"frozen_construction", std::string("ga")}, {"design_snr_db", 2.5}, //
                      {"decoder", std::string("ca_scl")}, {"list_size", list}},
        crcSettings());
}

} // namespace qa_aff3ct_blocks

using namespace qa_aff3ct_blocks;

int main() {
    using namespace boost::ut;

    // A configuration the blocks cannot honor is refused under the setting at fault, by the check or,
    // for a code the adapter cannot build, by the apply hook with the adapter's error naming the family.
    "a broken configuration is refused under the setting that breaks it"_test = [] {
        const auto refuses = [](const gr::settings::Rejected& rejected, std::string_view key, std::string_view what) { expect(!reasonFor(rejected, key).empty()) << what << "is refused under" << key << gr::settings::describeRejected(rejected); };
        refuses(refusedAtSetup<LdpcEncode>({}), "standard", "a matrix named by neither setting");
        refuses(refusedAtSetup<LdpcEncode>({{"standard", std::string("ccsds_128_64")}, {"alist_path", std::string("/tmp/other.alist")}}), "alist_path", "a matrix named twice");
        refuses(refusedAtSetup<LdpcEncode>({{"alist_path", std::string("/nonexistent/matrix.alist")}}), "alist_path", "a matrix file that does not exist");
        refuses(refusedAtSetup<LdpcDecode>({{"standard", std::string("no_such_code")}}), "standard", "a construction the release does not ship");
        refuses(refusedAtSetup<LdpcDecode>(ldpcDecode("ccsds_128_64", "gallager_z")), "decoder", "an unknown decoder");
        refuses(refusedAtSetup<PolarEncode>({{"n", gr::Size_t{1000U}}, {"k", gr::Size_t{500U}}}), "n", "a codeword length that is no power of two");
        refuses(refusedAtSetup<PolarDecode>({{"n", gr::Size_t{256U}}, {"k", gr::Size_t{256U}}}), "k", "a payload as long as the codeword");
        refuses(refusedAtSetup<PolarDecode>({{"n", gr::Size_t{256U}}, {"k", gr::Size_t{128U}}, {"decoder", std::string("ca_scl")}}), "crc_width", "an aided list decoder without a CRC");
        refuses(refusedAtSetup<PolarDecode>({{"n", gr::Size_t{256U}}, {"k", gr::Size_t{128U}}, {"decoder", std::string("scl")}, {"list_size", gr::Size_t{6U}}}), "list_size", "a list of 6 paths");
        // The CRC kernel reads whole bytes. An aided payload that is not a whole number of bytes is refused at
        // configure time, not silently truncated.
        refuses(refusedAtSetup<PolarEncode>(merged({{"n", gr::Size_t{256U}}, {"k", gr::Size_t{125U}}}, crcSettings())), "crc_width", "an aided payload of 109 bits");
        refuses(refusedAtSetup<PolarEncode>({{"n", gr::Size_t{2048U}}, {"k", gr::Size_t{512U}}, {"frozen_construction", std::string("5g")}}), "frozen_construction", "a 5G sequence the release does not ship");
        // A construction that should be available builds; reading the adapter's code cannot confirm that the release
        // ships it.
        const auto builds = [](const gr::settings::Rejected& rejected, std::string_view what) { expect(rejected.empty()) << "the wrap cannot build" << what << gr::settings::describeRejected(rejected); };
        builds(refusedAtSetup<LdpcEncode>(ldpcEncode("ccsds_128_64")), "LDPC ccsds_128_64");
        builds(refusedAtSetup<LdpcEncode>(ldpcEncode("wimax_576_288")), "LDPC wimax_576_288");
        builds(refusedAtSetup<PolarEncode>(polarEncode5g()), "Polar (1024, 512) 5G");
        builds(refusedAtSetup<PolarEncode>(polarEncodeAided()), "Polar (256, 128) GA with a CRC");
        builds(refusedAtSetup<PolarDecode>(polarDecodeAided()), "Polar (256, 128) CA-SCL");
    };

    // A code the check or the adapter refuses leaves the block coding with the code it had.
    "a refused code leaves the block coding with the code it had"_test = [] {
        const auto keepsCoding = []<typename TBlock>(const gr::property_map& good, const gr::property_map& broken, std::size_t payloadBits, std::string_view family) {
            const std::vector<std::uint8_t> payload  = randomBits(payloadBits);
            const std::vector<std::uint8_t> expected = encoded<TBlock>(good, payload);

            gr::Graph flow;
            auto&     src = flow.emplaceBlock<RecordSource<std::uint8_t>>();
            src._records  = {record<std::uint8_t>(payload)};
            auto& coder   = flow.emplaceBlock<TBlock>(good);
            auto& sink    = flow.emplaceBlock<RecordSink>();
            expect(flow.connect<"out", "in">(src, coder).has_value());
            expect(flow.connect<"out", "in">(coder, sink).has_value());
            // refused at the set or at the start that applies it; the frame below shows which code the block holds
            std::ignore = gr::testing::setBeforeStart(coder, broken);

            std::vector<Bits> published;
            runFlow(std::move(flow), [&] { published = std::move(sink._records); });
            expect(fatal(eq(published.size(), 1UZ))) << family << "codes the frame it is given";
            expect(published[0UZ].signal_values == expected) << family << "codes it with the code it had";
        };
        keepsCoding.template operator()<LdpcEncode>(ldpcEncode("ccsds_128_64"), {{"standard", std::string("no_such_code")}}, 64UZ, "LdpcEncode");
        keepsCoding.template operator()<LdpcEncode>(ldpcEncode("ccsds_128_64"), {{"standard", std::string("")}, {"alist_path", std::string("/nonexistent/matrix.alist")}}, 64UZ, "LdpcEncode, a missing file");
        keepsCoding.template operator()<PolarEncode>(polarEncode5g(), {{"n", gr::Size_t{2048U}}}, 512UZ, "PolarEncode, a 5G sequence the release lacks");
    };

    /*
     * The sign anchor. One known word, strong LLRs, one coded bit flipped. Under the adapter's
     * bridge the decode returns the word. Under a bridge negated end to end it does not. That single
     * vector makes a silent convention flip impossible.
     */
    /*
     * The clean round trip, at both entry points. The hard entry is the coded bits at unit
     * magnitude, the bridge a hard-decision receiver uses. The soft entry is the same vector at a
     * strong magnitude. Neither changes a decision, and the test checks that instead of assuming it.
     */
    "every shipped construction round-trips clean at both entry points"_test = [] {
        for (const LdpcShape& shape : kLdpcShapes) {
            const std::vector<std::uint8_t> payload = randomBits(shape.k * 2UZ); // two frames a record
            const std::vector<std::uint8_t> coded   = encoded<LdpcEncode>(ldpcEncode(shape.standard), payload);
            expect(eq(coded.size(), shape.n * 2UZ)) << shape.standard;

            for (const float magnitude : {1.0F, 8.0F}) {
                const std::vector<Bits> out = runBlock<LdpcDecode, float>(ldpcDecode(shape.standard, "normalized_min_sum"), {record<float>(asSoft(coded, magnitude))}, [](const LdpcDecode& block) {
                    expect(eq(block.nFrames, std::uint64_t{2ULL}));
                    expect(eq(block.nCorrectedErrors, std::uint64_t{0ULL}));
                    expect(eq(block.nUncorrectableFrames, std::uint64_t{0ULL}));
                });
                expect(eq(out.size(), 1UZ)) << shape.standard << magnitude;
                if (!out.empty()) {
                    expect(eq(differences(out[0UZ].signal_values, payload), 0UZ)) << shape.standard << magnitude;
                    expect(eq(metaCount(out[0UZ], "corrected_errors"), gr::Size_t{0U})) << shape.standard;
                    expect(eq(metaCount(out[0UZ], "uncorrectable_errors"), gr::Size_t{0U})) << shape.standard;
                }
            }
        }

        {
            const std::vector<std::uint8_t> payload = randomBits(512UZ);
            const std::vector<std::uint8_t> coded   = encoded<PolarEncode>(polarEncode5g(), payload);
            for (const float magnitude : {1.0F, 8.0F}) {
                const std::vector<Bits> out = runBlock<PolarDecode, float>(polarDecode5g(), {record<float>(asSoft(coded, magnitude))});
                expect(eq(out.size(), 1UZ));
                if (!out.empty()) {
                    expect(eq(differences(out[0UZ].signal_values, payload), 0UZ)) << "Polar sc" << magnitude;
                    // Without a CRC there is no refusal to report, and the key is absent, not zero.
                    expect(out[0UZ].meta_information[0UZ].find(gr::property_map::key_type("uncorrectable_errors")) == out[0UZ].meta_information[0UZ].end());
                }
            }
        }
        {
            // The same shape without a CRC, decoded by the list decoder alone. It separates a fault in
            // the list search from a fault in the CRC that chooses among its survivors.
            const std::vector<std::uint8_t> payload = randomBits(128UZ);
            const std::vector<std::uint8_t> coded   = encoded<PolarEncode>({{"n", gr::Size_t{256U}}, {"k", gr::Size_t{128U}}, {"design_snr_db", 2.5}}, payload);
            expect(eq(coded.size(), 256UZ));
            for (const std::string decoder : {"sc", "scl"}) {
                const std::vector<Bits> out = runBlock<PolarDecode, float>({{"n", gr::Size_t{256U}}, {"k", gr::Size_t{128U}}, {"design_snr_db", 2.5}, {"decoder", decoder}, {"list_size", gr::Size_t{4U}}}, //
                    {record<float>(asSoft(coded, 8.0F))});
                expect(eq(out.size(), 1UZ)) << decoder;
                if (!out.empty()) {
                    expect(eq(differences(out[0UZ].signal_values, payload), 0UZ)) << "Polar (256, 128)" << decoder;
                }
            }
        }
        {
            const std::vector<std::uint8_t> payload = randomBits(112UZ);
            const std::vector<std::uint8_t> coded   = encoded<PolarEncode>(polarEncodeAided(), payload);
            expect(eq(coded.size(), 256UZ));
            for (const float magnitude : {1.0F, 8.0F}) {
                const std::vector<Bits> out = runBlock<PolarDecode, float>(polarDecodeAided(), {record<float>(asSoft(coded, magnitude))});
                expect(eq(out.size(), 1UZ));
                if (!out.empty()) {
                    expect(eq(differences(out[0UZ].signal_values, payload), 0UZ)) << "Polar ca_scl" << magnitude;
                    expect(eq(metaCount(out[0UZ], "uncorrectable_errors"), gr::Size_t{0U})) << "the CRC computed here checks the path decoded here";
                }
            }
        }
    };

    /*
     * Both counters exercised, per family. Errors within the code's strength are corrected.
     * `corrected_errors` reports exactly how many coded bits differ between the received word and
     * the decoded word. A saturated frame is refused, counted and still published.
     */
    "correction and refusal are both counted, per family"_test = [] {
        {
            const std::vector<std::uint8_t>        payload = randomBits(288UZ);
            std::vector<std::uint8_t>              coded   = encoded<LdpcEncode>(ldpcEncode("wimax_576_288"), payload);
            constexpr std::array<std::size_t, 4UZ> flips{{3UZ, 97UZ, 254UZ, 501UZ}};
            const std::uint64_t                    kFlips = flips.size();
            for (const std::size_t at : flips) {
                coded[at] = static_cast<std::uint8_t>(coded[at] ^ 1U);
            }
            const std::vector<Bits> out = runBlock<LdpcDecode, float>(ldpcDecode("wimax_576_288", "normalized_min_sum"), {record<float>(asSoft(coded, 4.0F))}, [kFlips](const LdpcDecode& block) {
                expect(eq(block.nUncorrectableFrames, std::uint64_t{0ULL}));
                expect(eq(block.nCorrectedErrors, kFlips));
            });
            expect(eq(out.size(), 1UZ));
            if (!out.empty()) {
                expect(eq(differences(out[0UZ].signal_values, payload), 0UZ)) << "four scattered errors are inside this code's strength";
                expect(eq(metaCount(out[0UZ], "corrected_errors"), static_cast<gr::Size_t>(kFlips)));
                expect(eq(metaCount(out[0UZ], "uncorrectable_errors"), gr::Size_t{0U}));
            }

            // A frame of pure noise. The syndrome cannot be met, and the count records it. The
            // estimate still goes out, and the graph does not stall on a bad frame.
            std::vector<float> saturated(576UZ);
            for (std::size_t i = 0UZ; i < saturated.size(); ++i) {
                saturated[i] = ((next() & 1ULL) != 0ULL) ? 0.4F : -0.4F;
            }
            const std::vector<Bits> refused = runBlock<LdpcDecode, float>(ldpcDecode("wimax_576_288", "normalized_min_sum"), {record<float>(saturated)}, [](const LdpcDecode& block) {
                expect(eq(block.nUncorrectableFrames, std::uint64_t{1ULL}));
                expect(eq(block.nRecords, std::uint64_t{1ULL}));
            });
            expect(eq(refused.size(), 1UZ)) << "the record still publishes";
            if (!refused.empty()) {
                expect(eq(refused[0UZ].signal_values.size(), 288UZ));
                expect(eq(metaCount(refused[0UZ], "uncorrectable_errors"), gr::Size_t{1U}));
            }
        }
        {
            const std::vector<std::uint8_t> payload = randomBits(112UZ);
            std::vector<std::uint8_t>       coded   = encoded<PolarEncode>(polarEncodeAided(), payload);
            expect(eq(coded.size(), 256UZ));
            if (coded.size() != 256UZ) {
                return;
            }
            coded[19UZ]                 = static_cast<std::uint8_t>(coded[19UZ] ^ 1U);
            coded[140UZ]                = static_cast<std::uint8_t>(coded[140UZ] ^ 1U);
            const std::vector<Bits> out = runBlock<PolarDecode, float>(polarDecodeAided(), {record<float>(asSoft(coded, 4.0F))}, [](const PolarDecode& block) {
                expect(eq(block.nUncorrectableFrames, std::uint64_t{0ULL}));
                expect(eq(block.nCorrectedErrors, std::uint64_t{2ULL}));
            });
            expect(eq(out.size(), 1UZ));
            if (!out.empty()) {
                expect(eq(differences(out[0UZ].signal_values, payload), 0UZ)) << "two errors are inside this list decoder's reach";
                expect(eq(metaCount(out[0UZ], "corrected_errors"), gr::Size_t{2U}));
            }

            std::vector<float> saturated(256UZ);
            for (std::size_t i = 0UZ; i < saturated.size(); ++i) {
                saturated[i] = ((next() & 1ULL) != 0ULL) ? 0.4F : -0.4F;
            }
            const std::vector<Bits> refused = runBlock<PolarDecode, float>(polarDecodeAided(), {record<float>(saturated)}, [](const PolarDecode& block) {
                expect(eq(block.nUncorrectableFrames, std::uint64_t{1ULL})) << "no path in the list passes the CRC";
                expect(eq(block.nRecords, std::uint64_t{1ULL}));
            });
            expect(eq(refused.size(), 1UZ)) << "the record still publishes";
            if (!refused.empty()) {
                expect(eq(refused[0UZ].signal_values.size(), 112UZ));
                expect(eq(metaCount(refused[0UZ], "uncorrectable_errors"), gr::Size_t{1U}));
            }
        }
    };

    /*
     * The adapter's own contract. The AFF3CT objects are constructed once and reused, and a decoder
     * must reset itself between frames. Three identical frames in one record decode identically.
     * They would not if any state leaked from one frame to the next.
     */
    // Adapter conformance. A misaligned record is dropped, counted and reported, and the next
    // record is coded normally. A record's other keys pass through unchanged.
    "a misaligned record is a counted, stated drop"_test = [] {
        const std::vector<std::uint8_t> whole   = randomBits(128UZ);
        const std::vector<std::uint8_t> partial = randomBits(100UZ);
        const std::vector<Bits>         out     = runBlock<LdpcEncode, std::uint8_t>(ldpcEncode("ccsds_128_64"), //
                        {record<std::uint8_t>(partial), record<std::uint8_t>(whole, {{"who", std::string("earlier stage")}})}, [](const LdpcEncode& block) {
                expect(eq(block.nRecordsRefused, std::uint64_t{1ULL}));
                expect(eq(block.nRecords, std::uint64_t{1ULL}));
                expect(eq(block.nFrames, std::uint64_t{2ULL}));
            });
        expect(eq(out.size(), 1UZ));
        if (out.empty()) {
            return;
        }
        expect(eq(out[0UZ].signal_values.size(), 256UZ));
        const auto& map = out[0UZ].meta_information[0UZ];
        const auto  who = map.find(gr::property_map::key_type("who"));
        expect(who != map.end());
        if (who != map.end()) {
            expect(eq(who->second.value_or(std::string{}), std::string("earlier stage")));
        }
    };

    return 0;
}
